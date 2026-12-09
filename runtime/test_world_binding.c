/* Offline Windows metadata and policy checks; no save or game writes. */
#include "world_binding.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
static void write_bytes(const wchar_t *path,const void *bytes,DWORD size){
 HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);assert(f!=INVALID_HANDLE_VALUE);
 DWORD done=0;assert(WriteFile(f,bytes,size,&done,NULL)&&done==size);assert(CloseHandle(f));
}
static void test_profile_files(void){
 wchar_t temporary[SOF_WORLD_PATH],directory[SOF_WORLD_PATH],ini[SOF_WORLD_PATH],header_file[SOF_WORLD_PATH];
 assert(GetTempPathW(SOF_WORLD_PATH,temporary));assert(GetTempFileNameW(temporary,L"sof",0,directory));
 assert(DeleteFileW(directory));assert(CreateDirectoryW(directory,NULL));
 swprintf(ini,SOF_WORLD_PATH,L"%ls\\worlds.ini",directory);swprintf(header_file,SOF_WORLD_PATH,L"%ls\\fixture.ksd",directory);
 const wchar_t text[]=L"\xfeff[OnlyStaffFans]\r\nversion=1\r\n[local9]\r\nidentity=0123456789abcdef0123456789abcdef\r\nname=Villag\u00e9\r\n[local10]\r\nidentity=abcdef0123456789abcdef0123456789\r\nname=Other world\r\n";
 write_bytes(ini,text,sizeof text-sizeof(wchar_t));
 SofWorldSetup w;assert(sof_world_load(directory,9,&w));assert(w.configured&&w.slot==9);
 assert(!strcmp(w.label,"Villag\xc3\xa9"));assert(strstr(w.content_file,"local9-0123456789abcdef0123456789abcdef\\residents.json"));
 assert(wcsstr(w.save_file,L"\\default\\world8.ksd"));
 uint8_t header[28]={0};memcpy(header,"SV2C",4);for(unsigned i=0;i<16;i++)assert(sscanf(w.identity+i*2,"%2hhx",header+12+i)==1);
 write_bytes(header_file,header,sizeof header);wcscpy(w.save_file,header_file);assert(sof_world_verify_header(&w));
 header[12]^=1;write_bytes(header_file,header,sizeof header);assert(!sof_world_verify_header(&w));
 write_bytes(header_file,header,12);assert(!sof_world_verify_header(&w));
 assert(sof_world_load(directory,10,&w));assert(w.slot==10&&strstr(w.content_file,"local10-abcdef0123456789abcdef0123456789"));
 assert(!sof_world_load(directory,8,&w)&&!w.configured);assert(!sof_world_load(directory,0x109,&w));
 assert(WritePrivateProfileStringW(L"local9",L"identity",L"00000000000000000000000000000000",ini));
 assert(!sof_world_load(directory,9,&w));
 assert(WritePrivateProfileStringW(L"OnlyStaffFans",L"version",L"2",ini));assert(!sof_world_load(directory,10,&w));
 /* Delete only the two explicit fixture files and their newly created folder. */
 assert(DeleteFileW(header_file));assert(DeleteFileW(ini));assert(RemoveDirectoryW(directory));
}
int main(void){
 assert(!sof_world_local_slot(0));assert(sof_world_local_slot(8));assert(sof_world_local_slot(9));assert(sof_world_local_slot(255));
 assert(!sof_world_local_slot(0x108));assert(!sof_world_local_slot(0x109));assert(!sof_world_local_slot(256));
 assert(sof_world_identity_valid("0123456789abcdef0123456789abcdef"));
 assert(!sof_world_identity_valid("UNBOUND"));assert(!sof_world_identity_valid("00000000000000000000000000000000"));
 assert(!sof_world_identity_valid("0123456789ABCDEF0123456789abcdef"));
 assert(!sof_world_identity_valid("0123456789abcdef0123456789abcdeg"));
 SofWorldSetup world={0};assert(!sof_world_verify_header(&world));
 assert(!sof_world_load(L".",0x108,&world));assert(!world.configured);
 wchar_t folder[SOF_WORLD_PATH];assert(sof_world_saved_games(folder,SOF_WORLD_PATH));assert(folder[0]);
 assert(!sof_world_saved_games(folder,1));
 test_profile_files();
 puts("PASS: Local/Steam policy, Unicode INI, separate slot profiles, actual header checks and Saved Games lookup; only temporary fixture writes");
 return 0;
}
