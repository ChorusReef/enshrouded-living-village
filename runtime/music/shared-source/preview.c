/* Bounded external audio check. Does not launch, inject into or control a game. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include "audio.h"
int wmain(int argc,wchar_t **argv){
 if(argc<2||argc>3||(argc==3&&wcscmp(argv[2],L"--validate-only"))){fputs("Usage: lute_preview <private.wav> [--validate-only]\n",stderr);return 2;}
 unsigned duration=sof_audio_preview_duration_ms(argv[1]);
 if(!duration){fputs("Rejected invalid or overlong PCM WAV\n",stderr);return 1;}
 printf("Validated bounded PCM: %u ms\n",duration);fflush(stdout);
 if(argc==3)return 0;
 if(!sof_audio_preview_play(argv[1],.30f)){fprintf(stderr,"Audio failed: 0x%08x\n",sof_audio_preview_error());return 1;}
 puts("Playback request accepted; audible output requires the listener's confirmation.");fflush(stdout);
 Sleep(duration+250);sof_audio_preview_stop();puts("Preview finished; playback stopped.");return 0;
}
