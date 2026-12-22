/* Actual Windows endpoint check using ONLY generated zero-valued PCM. */
#include "audio.c"
#include "test_wave.h"
static DWORD WINAPI stop_on_worker(void*user){(void)user;sof_audio_preview_stop();return 0;}
int wmain(int argc,wchar_t**argv){
 assert(argc==2);wchar_t wav[256];assert(swprintf(wav,256,L"%ls\\device-silence.wav",argv[1])>0);test_silence(wav,1000);
 if(!sof_audio_preview_play(wav,0)){fprintf(stderr,"Silent device check could not start: 0x%08x\n",sof_audio_preview_error());return 1;}
 float volume=-1;IXAudio2SourceVoice_GetVolume(player.voice,&volume);assert(volume==0);
 assert(sof_audio_preview_set_gain(.30f));IXAudio2SourceVoice_GetVolume(player.voice,&volume);assert(volume==.30f);
 XAUDIO2_VOICE_STATE state={0};for(unsigned i=0;i<20&&!state.SamplesPlayed;i++){Sleep(50);IXAudio2SourceVoice_GetState(player.voice,&state,0);}
 assert(state.SamplesPlayed>0&&state.BuffersQueued<=1);assert(sof_audio_preview_set_gain(0));IXAudio2SourceVoice_GetVolume(player.voice,&volume);assert(volume==0);
 for(unsigned i=0;i<4;i++){assert(sof_audio_band_gain(i,wav,.1f));assert(band[i].voice&&band[i].pcm);assert(sof_audio_band_gain(i,wav,0));}
 HANDLE thread=CreateThread(NULL,0,stop_on_worker,NULL,0,NULL);assert(thread);assert(WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);CloseHandle(thread);
 assert(!player.pcm&&!player.voice&&!player.master&&!player.engine&&!player.mta);
 for(unsigned i=0;i<4;i++)assert(!band[i].pcm&&!band[i].voice);
 puts("PASS: actual XAudio2 engine, zero PCM playback, source gain 0 -> 0.30 -> 0, processed samples and cross-thread cleanup; no audible signal generated");return 0;
}
