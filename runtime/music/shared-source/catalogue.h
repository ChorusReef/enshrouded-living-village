/* Fixed local filenames, never user-supplied paths. Generated game audio is
 * private; the catalogue stores only original labels and validated durations.
 * Load once before callbacks. Play revalidates the selected file. */
#ifndef SOF_MUSIC_CATALOGUE_H
#define SOF_MUSIC_CATALOGUE_H
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "audio.h"
#define SOF_MUSIC_STOCK_SONGS 15u
#define SOF_MUSIC_MAX_SONGS 16u
#define SOF_BORROWED_STARS_MS 60000u
typedef struct {char id[16],title[80];wchar_t path[260];unsigned duration_ms;} SofMusicSong;
typedef struct {SofMusicSong songs[SOF_MUSIC_MAX_SONGS];size_t count;} SofMusicCatalogue;
static bool band_part_path(wchar_t path[260],const SofMusicSong*song,unsigned slot){
 static const wchar_t*const parts[]={L"Flute",L"Hangdrum",L"DounDoun",L"Harp"};
 size_t len=wcslen(song->path);
 if(slot>=sizeof parts/sizeof parts[0]||len<4)return false;
 int n=swprintf(path,260,L"%.*ls-%ls.wav",(int)(len-4),song->path,parts[slot]);
 return n>0&&n<256;
}
static SofAudioPartState borrowed_stars_state(const SofMusicSong*song){
 SofAudioPartState lead=sof_audio_part_state(song->path,SOF_BORROWED_STARS_MS);
 for(unsigned slot=0;slot<4;slot++){
  wchar_t path[260];
  if(!band_part_path(path,song,slot)||sof_audio_part_state(path,SOF_BORROWED_STARS_MS)!=lead)return SOF_PART_INVALID;
 }
 return lead;
}
static void sof_music_catalogue_load(SofMusicCatalogue*out,const wchar_t*directory){
 memset(out,0,sizeof *out);
 /* Leave room for the longest fixed suffix, including NUL. */
 if(!directory||!*directory||wcslen(directory)+32>=256)return;
 for(unsigned i=1;i<=SOF_MUSIC_STOCK_SONGS;i++){
  SofMusicSong song={0};snprintf(song.id,sizeof song.id,"lute-%02u",i);
  snprintf(song.title,sizeof song.title,"Lute tune %02u%s",i,i==9?" (default)":"");
  swprintf(song.path,260,L"%ls\\music\\lute-%02u.wav",directory,i);
  song.duration_ms=sof_audio_preview_duration_ms(song.path);
  if(song.duration_ms&&song.duration_ms<=SOF_AUDIO_MAX_MS)out->songs[out->count++]=song;
 }
 /* Keep the fixed path for a second header check on Festival start. A
  * partial extra song must never stand in for a missing original tune. */
 if(out->count==SOF_MUSIC_STOCK_SONGS){
  SofMusicSong*song=&out->songs[SOF_MUSIC_STOCK_SONGS];
  strcpy(song->id,"lute-16");
  strcpy(song->title,"The Borrowed Stars");
  swprintf(song->path,260,L"%ls\\music\\lute-16.wav",directory);
  if(borrowed_stars_state(song)==SOF_PART_READY){
   song->duration_ms=SOF_BORROWED_STARS_MS;
   out->count++;
  }
 }
 /* Keep the previous one-song installation usable until the catalogue exists. */
 if(!out->count){
  SofMusicSong song={0};snprintf(song.id,sizeof song.id,"preview");snprintf(song.title,sizeof song.title,"Default lute preview");
  swprintf(song.path,260,L"%ls\\music\\lute-preview.wav",directory);
  song.duration_ms=sof_audio_preview_duration_ms(song.path);
  if(song.duration_ms&&song.duration_ms<=SOF_AUDIO_MAX_MS)out->songs[out->count++]=song;
 }
}
static const SofMusicSong*sof_music_song(const SofMusicCatalogue*catalogue,const char*id){
 if(!id||!*id){
  for(size_t i=0;i<catalogue->count;i++)if(!strcmp(catalogue->songs[i].id,"lute-09"))return &catalogue->songs[i];
  return catalogue->count?&catalogue->songs[0]:NULL;
 }
 for(size_t i=0;i<catalogue->count;i++)if(!strcmp(catalogue->songs[i].id,id))return &catalogue->songs[i];
 return NULL;
}
#endif
