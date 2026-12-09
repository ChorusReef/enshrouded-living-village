/* Saved user preferences only: no game hooks, mixer writes or settings edits. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "audio_settings.h"

#define SETTINGS_PATH 2048u
static struct {bool checked,valid;uint64_t at;wchar_t path[SETTINGS_PATH];BY_HANDLE_FILE_INFORMATION info;SofAudioLevels levels;} cache;
static wchar_t current_path[SETTINGS_PATH];

void sof_audio_settings_reset(void){memset(&cache,0,sizeof cache);current_path[0]=0;}
bool sof_audio_settings_path(const wchar_t*root,uint32_t account,wchar_t*out,size_t cap){
 if(out&&cap)out[0]=0;
 if(!root||!out||!cap||!account)return false;
 size_t n=wcsnlen(root,SETTINGS_PATH);if(!n||n>=SETTINGS_PATH)return false;
 while(n&&(root[n-1]==L'/'||root[n-1]==L'\\'))n--;
 /* Steam's registry value is an absolute path. Never resolve relative data
  * against a game's working directory or guess a different Steam account. */
 if(n<3||!((root[1]==L':'&&(root[2]==L'/'||root[2]==L'\\'))||(root[0]==L'\\'&&root[1]==L'\\')))return false;
 int used=swprintf(out,cap,L"%.*ls\\userdata\\%u\\1203620\\remote\\user_settings.json",(int)n,root,account);
 if(used<0||(size_t)used>=cap){out[0]=0;return false;}return true;
}
static bool same_file(const BY_HANDLE_FILE_INFORMATION*a,const BY_HANDLE_FILE_INFORMATION*b){
 return a->dwVolumeSerialNumber==b->dwVolumeSerialNumber&&a->nFileIndexHigh==b->nFileIndexHigh&&a->nFileIndexLow==b->nFileIndexLow&&
  a->nFileSizeHigh==b->nFileSizeHigh&&a->nFileSizeLow==b->nFileSizeLow&&CompareFileTime(&a->ftLastWriteTime,&b->ftLastWriteTime)==0;
}
bool sof_audio_settings_from_path(const wchar_t*file,uint64_t now,bool force,SofAudioLevels*out){
 if(out)memset(out,0,sizeof *out);
 if(!file||!out||!file[0]||wcsnlen(file,SETTINGS_PATH)>=SETTINGS_PATH)return false;
 bool same_path=!wcscmp(cache.path,file);
 if(!force&&same_path&&cache.checked&&now>=cache.at&&now-cache.at<1000){if(cache.valid)*out=cache.levels;return cache.valid;}
 if(!same_path){cache.valid=false;wcscpy(cache.path,file);}
 cache.checked=true;cache.at=now;
 HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(h==INVALID_HANDLE_VALUE){cache.valid=false;return false;}
 BY_HANDLE_FILE_INFORMATION before,after;bool ok=GetFileInformationByHandle(h,&before)&&!(before.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!before.nFileSizeHigh&&before.nFileSizeLow&&before.nFileSizeLow<=SOF_AUDIO_PREFERENCES_MAX_BYTES;
 if(ok&&!force&&same_path&&cache.valid&&same_file(&before,&cache.info)){CloseHandle(h);*out=cache.levels;return true;}
 char*json=ok?malloc(before.nFileSizeLow):NULL;DWORD got=0;
 if(!json)ok=false;
 if(ok)ok=ReadFile(h,json,before.nFileSizeLow,&got,NULL)&&got==before.nFileSizeLow&&GetFileInformationByHandle(h,&after)&&same_file(&before,&after);
 CloseHandle(h);SofAudioLevels levels={0};
 if(ok)ok=sof_audio_levels_parse(&levels,json,got,NULL,0);free(json);
 cache.valid=ok;
 if(ok){wcscpy(cache.path,file);cache.info=after;cache.levels=levels;*out=levels;}
 return ok;
}
static bool resolve_current(void){
 wchar_t root[SETTINGS_PATH];DWORD size=sizeof root,type=0,account=0,account_size=sizeof account;
 LONG result=RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath",RRF_RT_REG_SZ,&type,root,&size);
 if(result!=ERROR_SUCCESS||type!=REG_SZ||size<sizeof(wchar_t)||size>sizeof root||size%sizeof(wchar_t)||root[size/sizeof(wchar_t)-1])return false;
 result=RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam\\ActiveProcess",L"ActiveUser",RRF_RT_REG_DWORD,&type,&account,&account_size);
 return result==ERROR_SUCCESS&&type==REG_DWORD&&account_size==sizeof account&&sof_audio_settings_path(root,account,current_path,SETTINGS_PATH);
}
bool sof_audio_settings_current(uint64_t now,bool force,SofAudioLevels*out){
 if(out)memset(out,0,sizeof *out);if(!out)return false;
 if((force||!current_path[0])&&!resolve_current()){current_path[0]=0;cache.valid=false;return false;}
 return sof_audio_settings_from_path(current_path,now,force,out);
}
