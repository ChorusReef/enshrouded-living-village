/* One lead and up to four accompaniment voices on the same XAudio2 engine.
 * Callers serialize operations on the game's server callback thread. */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define COBJMACROS
#include <windows.h>
#include <xaudio2.h>
#include <combaseapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "audio.h"
typedef struct {WAVEFORMATEX format;uint32_t bytes;unsigned duration;} WaveInfo;
static struct {CO_MTA_USAGE_COOKIE mta;IXAudio2 *engine;IXAudio2MasteringVoice *master;IXAudio2SourceVoice *voice;BYTE *pcm;float gain,rms;} player;
static HRESULT last_error;
static struct {IXAudio2SourceVoice *voice;BYTE *pcm;float trim;} band[4];
static uint16_t le16(const unsigned char*p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t le32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static bool valid_gain(float gain){return isfinite(gain)&&gain>=0&&gain<=1;}
static float pcm_rms(const BYTE*pcm,uint32_t bytes){
 const int16_t*samples=(const int16_t*)pcm;
 double sum=0;
 for(uint32_t i=0;i<bytes/2;i++)sum+=(double)samples[i]*samples[i];
 return (float)(sqrt(sum/(bytes/2))/32768.0);
}
/* Match the average level of each arrangement to just below its lead.
 * Cap boosts for sparse parts and preserve the dynamics within the song. */
static float accompaniment_trim(float lead,float part){
 if(lead<=0||part<=0)return 1;
 return fminf(3.0f,0.8f*lead/part);
}
static bool read_wave(const wchar_t*path,WaveInfo*info,BYTE**pcm){
 if(!path||!*path||wcslen(path)>=256){last_error=E_INVALIDARG;return false;}
 FILE*file=_wfopen(path,L"rb");if(!file){last_error=HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);return false;}
 unsigned char h[44];bool ok=fread(h,1,sizeof h,file)==sizeof h;
 long length=-1;if(ok&&fseek(file,0,SEEK_END)==0)length=ftell(file);
 if(!ok||length<44||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVEfmt ",8)||memcmp(h+36,"data",4)){fclose(file);last_error=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);return false;}
 uint32_t data=le32(h+40),rate=le32(h+24),bytes=le32(h+28);
 uint16_t channels=le16(h+22),align=le16(h+32);
 ok=le32(h+16)==16&&le16(h+20)==1&&(channels==1||channels==2)&&rate>=8000&&rate<=48000&&le16(h+34)==16&&align==channels*2&&bytes==rate*align&&data>0&&data%align==0&&(uint64_t)data+44==(uint64_t)length&&(uint64_t)le32(h+4)+8==(uint64_t)length&&(uint64_t)data*1000<=(uint64_t)bytes*SOF_AUDIO_MAX_MS;
 if(!ok){fclose(file);last_error=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);return false;}
 *info=(WaveInfo){.format={.wFormatTag=WAVE_FORMAT_PCM,.nChannels=channels,.nSamplesPerSec=rate,.nAvgBytesPerSec=bytes,.nBlockAlign=align,.wBitsPerSample=16,.cbSize=0},.bytes=data,.duration=(unsigned)(((uint64_t)data*1000+bytes-1)/bytes)};
 if(pcm){
  BYTE*copy=malloc(data);if(!copy){fclose(file);last_error=E_OUTOFMEMORY;return false;}
  if(fseek(file,44,SEEK_SET)||fread(copy,1,data,file)!=data){free(copy);fclose(file);last_error=HRESULT_FROM_WIN32(ERROR_READ_FAULT);return false;}
  *pcm=copy;
 }
 fclose(file);last_error=S_OK;return true;
}
unsigned sof_audio_preview_duration_ms(const wchar_t*path){WaveInfo info;return read_wave(path,&info,NULL)?info.duration:0;}
/* An optional arrangement is absent only if none of its files exist. Each
 * part must share the lead's exact sample clock for late XAudio2 joins. */
SofAudioPartState sof_audio_part_state(const wchar_t*path,unsigned duration_ms){
 if(!path||!*path||wcslen(path)>=256)return SOF_PART_INVALID;
 if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES){
  DWORD error=GetLastError();
  return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND?SOF_PART_MISSING:SOF_PART_INVALID;
 }
 WaveInfo info;
 if(!read_wave(path,&info,NULL)||info.format.nChannels!=1||info.format.nSamplesPerSec!=48000||
    info.bytes!=(uint64_t)duration_ms*96)return SOF_PART_INVALID;
 return SOF_PART_READY;
}
uint32_t sof_audio_preview_error(void){return (uint32_t)last_error;}
void sof_audio_preview_stop(void){
 for(unsigned i=0;i<4;i++){
  if(band[i].voice)IXAudio2SourceVoice_DestroyVoice(band[i].voice);
  free(band[i].pcm);band[i].voice=NULL;band[i].pcm=NULL;
 }
 if(player.voice){IXAudio2SourceVoice_Stop(player.voice,0,XAUDIO2_COMMIT_NOW);IXAudio2SourceVoice_DestroyVoice(player.voice);player.voice=NULL;}
 if(player.master){IXAudio2MasteringVoice_DestroyVoice(player.master);player.master=NULL;}
 if(player.engine){IXAudio2_StopEngine(player.engine);IXAudio2_Release(player.engine);player.engine=NULL;}
 /* DestroyVoice has finished reading this buffer before it returns. */
 free(player.pcm);player.pcm=NULL;player.gain=0;
 if(player.mta){CoDecrementMTAUsage(player.mta);player.mta=NULL;}
}
bool sof_audio_preview_play(const wchar_t*path,float gain){
 if(!valid_gain(gain)){last_error=E_INVALIDARG;return false;}
 WaveInfo info;BYTE*pcm=NULL;if(!read_wave(path,&info,&pcm))return false;
 sof_audio_preview_stop();player.pcm=pcm;
 /* Cookie lifetime permits load/fault cleanup on another host thread without
  * changing an existing apartment or mismatching CoUninitialize. */
 HRESULT hr=CoIncrementMTAUsage(&player.mta);
 if(SUCCEEDED(hr))hr=XAudio2Create(&player.engine,0,XAUDIO2_DEFAULT_PROCESSOR);
 if(SUCCEEDED(hr))hr=IXAudio2_CreateMasteringVoice(player.engine,&player.master,XAUDIO2_DEFAULT_CHANNELS,XAUDIO2_DEFAULT_SAMPLERATE,0,NULL,NULL,AudioCategory_GameMedia);
 if(SUCCEEDED(hr))hr=IXAudio2_CreateSourceVoice(player.engine,&player.voice,&info.format,XAUDIO2_VOICE_NOPITCH,1.0f,NULL,NULL,NULL);
 /* Attenuation is set BEFORE Start: no full-volume first frame. */
 if(SUCCEEDED(hr))hr=IXAudio2SourceVoice_SetVolume(player.voice,gain,XAUDIO2_COMMIT_NOW);
 XAUDIO2_BUFFER buffer={.Flags=XAUDIO2_END_OF_STREAM,.AudioBytes=info.bytes,.pAudioData=player.pcm};
 if(SUCCEEDED(hr))hr=IXAudio2SourceVoice_SubmitSourceBuffer(player.voice,&buffer,NULL);
 if(SUCCEEDED(hr))hr=IXAudio2SourceVoice_Start(player.voice,0,XAUDIO2_COMMIT_NOW);
 if(FAILED(hr)){last_error=hr;sof_audio_preview_stop();return false;}
 player.rms=pcm_rms(pcm,info.bytes);
 player.gain=gain;last_error=S_OK;return true;
}
bool sof_audio_preview_set_gain(float gain){
 if(!valid_gain(gain)){last_error=E_INVALIDARG;return false;}
 if(!player.voice){last_error=HRESULT_FROM_WIN32(ERROR_NOT_READY);return false;}
 HRESULT hr=IXAudio2SourceVoice_SetVolume(player.voice,gain,XAUDIO2_COMMIT_NOW);
 if(FAILED(hr)){last_error=hr;return false;}
 player.gain=gain;last_error=S_OK;return true;
}
bool sof_audio_band_gain(unsigned slot,const wchar_t *path,float gain){
 if(slot>=4||!player.voice||!valid_gain(gain))return false;
 if(band[slot].voice)return SUCCEEDED(IXAudio2SourceVoice_SetVolume(band[slot].voice,fminf(1,gain*band[slot].trim),XAUDIO2_COMMIT_NOW));
 if(!gain)return true;
 WaveInfo info;BYTE *pcm=NULL;
 if(!read_wave(path,&info,&pcm))return false;
 if(info.format.nSamplesPerSec!=48000){free(pcm);return false;}
 float trim=accompaniment_trim(player.rms,pcm_rms(pcm,info.bytes));
 IXAudio2SourceVoice *voice=NULL;
 HRESULT hr=IXAudio2_CreateSourceVoice(player.engine,&voice,&info.format,XAUDIO2_VOICE_NOPITCH,1,NULL,NULL,NULL);
 XAUDIO2_VOICE_STATE lead={0};IXAudio2SourceVoice_GetState(player.voice,&lead,0);
 if(lead.SamplesPlayed>=info.bytes/info.format.nBlockAlign)hr=E_FAIL;
 XAUDIO2_BUFFER buffer={.Flags=XAUDIO2_END_OF_STREAM,.AudioBytes=info.bytes,.pAudioData=pcm,.PlayBegin=(UINT32)lead.SamplesPlayed};
 if(SUCCEEDED(hr))hr=IXAudio2SourceVoice_SetVolume(voice,fminf(1,gain*trim),XAUDIO2_COMMIT_NOW);
 if(SUCCEEDED(hr))hr=IXAudio2SourceVoice_SubmitSourceBuffer(voice,&buffer,NULL);
 if(SUCCEEDED(hr))hr=IXAudio2SourceVoice_Start(voice,0,XAUDIO2_COMMIT_NOW);
 if(FAILED(hr)){if(voice)IXAudio2SourceVoice_DestroyVoice(voice);free(pcm);return false;}
 band[slot].voice=voice;band[slot].pcm=pcm;band[slot].trim=trim;return true;
}
