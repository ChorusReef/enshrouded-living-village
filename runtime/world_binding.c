/* Read-only selection and identity validation. No game/save/config writes. */
#include "world_binding.h"
#include "target_model.h"
#include <shlobj.h>
#include <knownfolders.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

bool sof_world_local_slot(uint16_t slot){return slot>0&&slot<=255;}
bool sof_world_identity_valid(const char *identity){
 if(!identity||strlen(identity)!=32)return false;bool nonzero=false;
 for(size_t i=0;i<32;i++){char c=identity[i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;nonzero|=c!='0';}
 return nonzero;
}
bool sof_world_saved_games(wchar_t *out,size_t capacity){
 if(!out||!capacity)return false;out[0]=0;PWSTR directory=NULL;
 HRESULT result=SHGetKnownFolderPath(&FOLDERID_SavedGames,0,NULL,&directory);
 bool ok=SUCCEEDED(result)&&directory&&wcslen(directory)<capacity;
 if(ok)wcscpy(out,directory);if(directory)CoTaskMemFree(directory);return ok;
}
bool sof_world_load(const wchar_t *module_directory,uint16_t slot,SofWorldSetup *out){
 if(!out)return false;memset(out,0,sizeof *out);
 if(!module_directory||!*module_directory||!sof_world_local_slot(slot))return false;
 wchar_t ini[SOF_WORLD_PATH],section[32],identity[64],label[96],saved[SOF_WORLD_PATH];
 if(wcslen(module_directory)+64>=SOF_WORLD_PATH)return false;
 swprintf(ini,SOF_WORLD_PATH,L"%ls\\worlds.ini",module_directory);
 if(GetPrivateProfileIntW(L"OnlyStaffFans",L"version",0,ini)!=1)return false;
 swprintf(section,32,L"local%u",slot);
 DWORD n=GetPrivateProfileStringW(section,L"identity",L"",identity,64,ini);if(n!=32)return false;
 for(size_t i=0;i<32;i++){if(identity[i]>127)return false;out->identity[i]=(char)identity[i];}
 if(!sof_world_identity_valid(out->identity)||!sof_world_saved_games(saved,SOF_WORLD_PATH))return false;
 if(wcslen(saved)+80>=SOF_WORLD_PATH)return false;
 swprintf(out->save_file,SOF_WORLD_PATH,L"%ls\\keen games\\Enshrouded\\default\\world%u.ksd",saved,(unsigned)slot-1);
 swprintf(out->content_file_w,SOF_WORLD_PATH,L"%ls\\worlds\\local%u-%ls\\residents.json",module_directory,slot,identity);
 if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,out->content_file_w,-1,out->content_file,SOF_WORLD_PATH,NULL,NULL))return false;
 GetPrivateProfileStringW(section,L"name",L"",label,96,ini);
 if(!label[0]||!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,label,-1,out->label,sizeof out->label,NULL,NULL))
  snprintf(out->label,sizeof out->label,"Local world %u",slot);
 out->slot=slot;out->configured=true;return true;
}
bool sof_world_verify_header(const SofWorldSetup *world){
 if(!world||!world->configured||!sof_world_local_slot(world->slot)||!sof_world_identity_valid(world->identity))return false;
 HANDLE file=CreateFileW(world->save_file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(file==INVALID_HANDLE_VALUE)return false;
 uint8_t header[28];DWORD bytes=0;bool ok=ReadFile(file,header,sizeof header,&bytes,NULL)&&bytes==sizeof header;
 CloseHandle(file);return ok&&sof_world_header_matches(header,sizeof header,world->identity);
}
