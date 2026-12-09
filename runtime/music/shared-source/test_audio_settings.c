#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "audio_settings.h"

static const char on[]="{\"version\":14,\"sound\":{\"masterVolume\":\"3f000000\",\"gameVolume\":\"1\",\"instrumentsVolume\":\"1\",\"musicVolume\":\"0\"}}";
static const char off[]="{\"version\":13,\"sound\":{\"masterVolume\":\"0\",\"gameVolume\":\"1\",\"instrumentsVolume\":\"1\",\"musicVolume\":\"0\"}}";
static void write_fixture(const wchar_t*file,const char*text){
 HANDLE h=CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);assert(h!=INVALID_HANDLE_VALUE);
 DWORD wrote=0;assert(WriteFile(h,text,(DWORD)strlen(text),&wrote,NULL)&&wrote==strlen(text));
 FILETIME stamp;GetSystemTimeAsFileTime(&stamp);ULARGE_INTEGER value;value.LowPart=stamp.dwLowDateTime;value.HighPart=stamp.dwHighDateTime;value.QuadPart+=10000000;
 stamp.dwLowDateTime=value.LowPart;stamp.dwHighDateTime=value.HighPart;assert(SetFileTime(h,NULL,NULL,&stamp));assert(CloseHandle(h));
}
int wmain(int argc,wchar_t**argv){
 if(argc==2&&!wcscmp(argv[1],L"--probe")){
  SofAudioLevels levels;if(!sof_audio_settings_current(GetTickCount64(),true,&levels)){puts("Saved audio preference probe could not resolve valid v13 or v14 preferences.");return 2;}
  printf("Read-only saved audio probe: master=%.6f effects=%.6f instruments=%.6f factor=%.6f\n",levels.master,levels.effects,levels.instruments,sof_audio_levels_gain(&levels));return 0;
 }
 assert(argc==2);wchar_t root[2048],file[2048],missing[2048],generated[2048];
 assert(swprintf(root,2048,L"%ls\\audio-preferences-%lu-%llu",argv[1],GetCurrentProcessId(),(unsigned long long)GetTickCount64())>0);
 assert(CreateDirectoryW(root,NULL));assert(swprintf(file,2048,L"%ls\\settings-\x00e9.json",root)>0);assert(swprintf(missing,2048,L"%ls\\missing.json",root)>0);
 assert(sof_audio_settings_path(L"C:\\Steam\\\x00e9\\",42,generated,2048));assert(wcsstr(generated,L"userdata\\42\\1203620\\remote\\user_settings.json"));
 assert(!sof_audio_settings_path(L"relative",42,generated,2048)&&!generated[0]);assert(!sof_audio_settings_path(L"C:\\Steam",0,generated,2048));
 assert(!sof_audio_settings_path(L"C:\\Steam",42,generated,8)&&!generated[0]);
 SofAudioLevels levels;sof_audio_settings_reset();write_fixture(file,on);
 assert(sof_audio_settings_from_path(file,1000,false,&levels)&&sof_audio_levels_gain(&levels)==.5f);
 write_fixture(file,off);assert(sof_audio_settings_from_path(file,1001,false,&levels)&&sof_audio_levels_gain(&levels)==.5f);
 assert(sof_audio_settings_from_path(file,2000,false,&levels)&&sof_audio_levels_gain(&levels)==0);
 write_fixture(file,on);assert(sof_audio_settings_from_path(file,2001,true,&levels)&&sof_audio_levels_gain(&levels)==.5f);
 write_fixture(file,"{");assert(!sof_audio_settings_from_path(file,3001,false,&levels)&&sof_audio_levels_gain(&levels)==0);
 write_fixture(file,on);assert(sof_audio_settings_from_path(file,4001,false,&levels)&&sof_audio_levels_gain(&levels)==.5f);
 assert(!sof_audio_settings_from_path(missing,4002,false,&levels)&&sof_audio_levels_gain(&levels)==0);
 assert(sof_audio_settings_from_path(file,4003,false,&levels)&&sof_audio_levels_gain(&levels)==.5f);
 assert(sof_audio_settings_from_path(file,1,false,&levels)); /* reversed clock must recheck */
 HANDLE h=CreateFileW(file,GENERIC_WRITE,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);assert(h!=INVALID_HANDLE_VALUE);
 LARGE_INTEGER size;size.QuadPart=SOF_AUDIO_PREFERENCES_MAX_BYTES+1;assert(SetFilePointerEx(h,size,NULL,FILE_BEGIN)&&SetEndOfFile(h));CloseHandle(h);
 assert(!sof_audio_settings_from_path(file,5000,true,&levels)&&sof_audio_levels_gain(&levels)==0);
 assert(!sof_audio_settings_from_path(NULL,5000,true,&levels));
 puts("Saved audio settings checks passed: owned Unicode files, bounded/invalid reads, independent paths, cached polling, forced refresh, volume/mute changes and clock reversal; no real preferences changed.");return 0;
}
