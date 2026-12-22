/* Real WAV/backend code; fake COM and XAudio2 boundary. No audio endpoint used. */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define COBJMACROS
#include <windows.h>
#include <xaudio2.h>
#include <combaseapi.h>
#include <stdlib.h>
#include <io.h>
#include <stdbool.h>
#include <math.h>
#include <wchar.h>
#include "test_wave.h"
static int failure,allocations,starts,stops,commits;
static bool mta_live,engine_live,master_live,source_live;
static float source_gain;
static const void*submitted;
static void*tracked_malloc(size_t n){if(failure==8)return NULL;void*p=malloc(n);if(p)allocations++;return p;}
static void tracked_free(void*p){if(p){if(p==submitted){assert(!source_live);submitted=NULL;}assert(allocations>0);allocations--;}free(p);}
static HRESULT WINAPI fake_mta_add(CO_MTA_USAGE_COOKIE*cookie);
static HRESULT WINAPI fake_mta_drop(CO_MTA_USAGE_COOKIE cookie);
static HRESULT WINAPI fake_create(IXAudio2**out,UINT32 flags,XAUDIO2_PROCESSOR processor);
#define CoIncrementMTAUsage fake_mta_add
#define CoDecrementMTAUsage fake_mta_drop
#define XAudio2Create fake_create
#define malloc tracked_malloc
#define free tracked_free
#include "audio.c"
#undef malloc
#undef free
#undef CoIncrementMTAUsage
#undef CoDecrementMTAUsage
#undef XAudio2Create
static IXAudio2 engine;
static IXAudio2MasteringVoice master;
static IXAudio2SourceVoice source;
static HRESULT WINAPI fake_mta_add(CO_MTA_USAGE_COOKIE*cookie){assert(!mta_live);if(failure==1)return E_FAIL;*cookie=(CO_MTA_USAGE_COOKIE)(uintptr_t)1;mta_live=true;return S_OK;}
static HRESULT WINAPI fake_mta_drop(CO_MTA_USAGE_COOKIE cookie){assert(cookie&&mta_live&&!engine_live&&!master_live&&!source_live);mta_live=false;return S_OK;}
static ULONG STDMETHODCALLTYPE fake_release(IXAudio2*this_){assert(this_==&engine&&engine_live&&!master_live&&!source_live);engine_live=false;return 0;}
static void STDMETHODCALLTYPE fake_engine_stop(IXAudio2*this_){assert(this_==&engine&&engine_live);}
static HRESULT STDMETHODCALLTYPE fake_master(IXAudio2*this_,IXAudio2MasteringVoice**out,UINT32 channels,UINT32 rate,UINT32 flags,LPCWSTR device,const XAUDIO2_EFFECT_CHAIN*fx,AUDIO_STREAM_CATEGORY category){
 assert(this_==&engine&&engine_live&&channels==0&&rate==0&&!flags&&!device&&!fx&&category==AudioCategory_GameMedia);if(failure==3)return E_FAIL;*out=&master;master_live=true;return S_OK;
}
static void STDMETHODCALLTYPE fake_master_destroy(IXAudio2MasteringVoice*this_){assert(this_==&master&&master_live&&!source_live);master_live=false;}
static HRESULT STDMETHODCALLTYPE fake_source(IXAudio2*this_,IXAudio2SourceVoice**out,const WAVEFORMATEX*format,UINT32 flags,float ratio,IXAudio2VoiceCallback*cb,const XAUDIO2_VOICE_SENDS*sends,const XAUDIO2_EFFECT_CHAIN*fx){
 assert(this_==&engine&&master_live&&format->wFormatTag==1&&format->nChannels==1&&format->nSamplesPerSec==48000&&format->wBitsPerSample==16&&flags==XAUDIO2_VOICE_NOPITCH&&ratio==1&&!cb&&!sends&&!fx);if(failure==4)return E_FAIL;*out=&source;source_live=true;source_gain=-1;return S_OK;
}
static HRESULT STDMETHODCALLTYPE fake_volume(IXAudio2SourceVoice*this_,float volume,UINT32 operation){assert(this_==&source&&source_live&&isfinite(volume)&&volume>=0&&volume<=1&&!operation);if(failure==5||failure==9)return E_FAIL;source_gain=volume;commits++;return S_OK;}
static HRESULT STDMETHODCALLTYPE fake_submit(IXAudio2SourceVoice*this_,const XAUDIO2_BUFFER*b,const XAUDIO2_BUFFER_WMA*wma){
 assert(this_==&source&&source_live&&b->AudioBytes==96000&&b->pAudioData&&b->Flags==XAUDIO2_END_OF_STREAM&&!b->LoopCount&&!wma);if(failure==6)return E_FAIL;submitted=b->pAudioData;return S_OK;
}
static HRESULT STDMETHODCALLTYPE fake_start(IXAudio2SourceVoice*this_,UINT32 flags,UINT32 operation){assert(this_==&source&&source_live&&submitted&&source_gain>=0&&source_gain<=.30f&&!flags&&!operation);if(failure==7)return E_FAIL;starts++;return S_OK;}
static HRESULT STDMETHODCALLTYPE fake_stop(IXAudio2SourceVoice*this_,UINT32 flags,UINT32 operation){assert(this_==&source&&source_live&&!flags&&!operation);stops++;return S_OK;}
static void STDMETHODCALLTYPE fake_source_destroy(IXAudio2SourceVoice*this_){assert(this_==&source&&source_live);source_live=false;}
static IXAudio2Vtbl engine_vtable={.Release=fake_release,.CreateMasteringVoice=fake_master,.CreateSourceVoice=fake_source,.StopEngine=fake_engine_stop};
static IXAudio2MasteringVoiceVtbl master_vtable={.DestroyVoice=fake_master_destroy};
static IXAudio2SourceVoiceVtbl source_vtable={.SetVolume=fake_volume,.SubmitSourceBuffer=fake_submit,.Start=fake_start,.Stop=fake_stop,.DestroyVoice=fake_source_destroy};
static HRESULT WINAPI fake_create(IXAudio2**out,UINT32 flags,XAUDIO2_PROCESSOR processor){assert(mta_live&&!flags&&processor==XAUDIO2_DEFAULT_PROCESSOR);if(failure==2)return E_FAIL;engine.lpVtbl=&engine_vtable;master.lpVtbl=&master_vtable;source.lpVtbl=&source_vtable;*out=&engine;engine_live=true;return S_OK;}
static void clean(void){assert(!allocations&&!player.pcm&&!player.voice&&!player.master&&!player.engine&&!player.mta&&!mta_live&&!engine_live&&!master_live&&!source_live);}
int wmain(int argc,wchar_t**argv){
 int16_t reference[]={4096,-4096,4096,-4096};
 float reference_rms=pcm_rms((const BYTE*)reference,sizeof reference);
 assert(reference_rms==.125f);
 assert(fabsf(accompaniment_trim(reference_rms,reference_rms/2)-1.6f)<1e-6f);
 assert(accompaniment_trim(reference_rms,.001f)==3&&accompaniment_trim(0,0)==1);
 assert(argc==2);wchar_t wav[256],long_wav[256],full_wav[256];assert(swprintf(wav,256,L"%ls\\silence.wav",argv[1])>0);assert(swprintf(long_wav,256,L"%ls\\overlong.wav",argv[1])>0);assert(swprintf(full_wav,256,L"%ls\\full-silence.wav",argv[1])>0);test_silence(wav,1000);test_silence(long_wav,60001);test_silence(full_wav,60000);
 assert(sof_audio_preview_duration_ms(full_wav)==60000); /* full-song upper bound */
 assert(sof_audio_part_state(full_wav,60000)==SOF_PART_READY);
 assert(sof_audio_part_state(wav,60000)==SOF_PART_INVALID);
 assert(sof_audio_part_state(long_wav,60000)==SOF_PART_INVALID);
 wchar_t absent[256];assert(swprintf(absent,256,L"%ls\\absent-optional-part.wav",argv[1])>0);
 assert(sof_audio_part_state(absent,60000)==SOF_PART_MISSING);
 /* A one-frame-short stream still rounds up to a 60,000 ms preview.
  * The Festival accompaniment check requires sample-exact timing. */
 FILE*part=_wfopen(full_wav,L"r+b");assert(part);
 unsigned char length[4];test_put32(length,36+60000*96-2);
 assert(!fseek(part,4,SEEK_SET)&&fwrite(length,1,4,part)==4);
 test_put32(length,60000*96-2);
 assert(!fseek(part,40,SEEK_SET)&&fwrite(length,1,4,part)==4);
 assert(!_chsize_s(_fileno(part),44+60000*96-2)&&!fclose(part));
 assert(sof_audio_preview_duration_ms(full_wav)==60000&&sof_audio_part_state(full_wav,60000)==SOF_PART_INVALID);
 assert(sof_audio_preview_duration_ms(wav)==1000&&!sof_audio_preview_duration_ms(long_wav));assert(!sof_audio_preview_play(long_wav,.3f));clean();
 for(failure=1;failure<=8;failure++){int before=starts;assert(!sof_audio_preview_play(wav,.3f));assert(sof_audio_preview_error()!=0&&starts==before);clean();}
 failure=0;assert(sof_audio_preview_play(wav,.3f)&&source_gain==.3f&&allocations==1);int before=starts;
 assert(sof_audio_preview_set_gain(0)&&source_gain==0);assert(sof_audio_preview_set_gain(.1f)&&source_gain==.1f&&starts==before);
 int previous=commits;assert(!sof_audio_preview_set_gain(NAN)&&!sof_audio_preview_set_gain(-1)&&!sof_audio_preview_set_gain(2)&&commits==previous&&source_gain==.1f);
 assert(!sof_audio_preview_play(wav,INFINITY)&&source_live&&starts==before);
 failure=9;assert(!sof_audio_preview_set_gain(.2f)&&source_gain==.1f);sof_audio_preview_stop();clean();
 failure=0;assert(sof_audio_preview_play(wav,.3f));assert(sof_audio_preview_play(wav,.1f)&&source_gain==.1f&&allocations==1);sof_audio_preview_stop();clean();before=stops;sof_audio_preview_stop();assert(stops==before);assert(!sof_audio_preview_set_gain(.1f));clean();
 puts("PASS: WAV bounds, initial gain before Start, live gain without restart, API failure cleanup, PCM lifetime, replacement and idempotent stop; no endpoint used");return 0;
}
