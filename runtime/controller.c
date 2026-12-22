/* General resident controls. Temporary performance effects, no binary save writes.
 * Only explicitly configured Local worlds pass slot/session/header validation. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "native/runtime_api.h"
#include "native/engine_build.h"
#include "content/content.h"
#include "ui/ui.h"
#include "ui/preset_dialog.h"
#include "target_model.h"
#include "recall_range.h"
#include "world_binding.h"
#include "music/shared-source/audio.h"
#include "music/shared-source/catalogue.h"
#include "music/shared-source/audio_settings.h"

_Static_assert(SOF_UI_PRESET_COUNT==SOF_PRESET_COUNT,"Numbered slot counts must agree");
_Static_assert(SOF_UI_MAX_SCENES==SOF_CONTENT_LEGACY_SCENES,"Legacy scene display capacity must match storage");
_Static_assert(SOF_UI_MAX_SONGS>=SOF_MUSIC_MAX_SONGS,"The music page must hold the entire catalogue");

#define INTENTS 32u
#define NEAR_CHAIRS 256u
#define SOF_UI_ACTION_MENU ((SofUiAction)1000)
#define SOF_ACTION_MUSIC_START SOF_UI_MUSIC_START
#define SOF_ACTION_MUSIC_STOP SOF_UI_MUSIC_STOP
#include "band.h"
#define SOF_VALORY_ID 218342694u
typedef struct {bool active;uint32_t session,entity,chair,start_tick;uint64_t load_generation,deadline;float gain,part_gains[4];bool part_failed[4];double distance;const SofMusicSong *song;} MusicPreview;
typedef struct { SofUiAction action;uint32_t npc_id;char key[64],name[SOF_UI_PRESET_NAME_BYTES];bool enabled;uint32_t session,target;SofSavedTarget expected;unsigned recall_metres; } Intent;
typedef struct {uint32_t npc_id;uint64_t origin;char desired[48];bool attempted;} RoutineState;
typedef enum {RECALL_CHECKING,RECALL_WAITING,RECALL_SEATED,RECALL_BEDTIME,RECALL_FAILED} RecallOutcome;
typedef struct {uint32_t npc,chair;uint64_t origin;RecallOutcome outcome;const char *reason;} RecallResult;
typedef struct {uint32_t npc,chair;uint64_t origin;bool recruited;
 uint32_t actor,move,social,partner,path;uint64_t due,social_until;
 int64_t prior_check,early_check;uint8_t last_phase;
 bool hours_changed,hours_superseded,at_music_spot;
 float normal_hours[2],lent_hours[2];
 bool forecast_wake;
} PartyGuest;
#include "native/audience_reaction.h"
#include "audience_state.h"
#include "celebration_show.h"
enum { BARREL_OFF, BARREL_OCCASIONAL, BARREL_LIVELY, BARREL_FINALE, BARREL_CONFETTI, BARREL_DESPAWN, BARREL_GRAND };
typedef struct {
 bool active,attempted_music,owns_music,directed,band_only;
 unsigned festival_act;
 FestivalAudience audience;
 bool festival_cued,festival_bow;
 uint64_t festival_ready_deadline,festival_retry,conductor_notice;
 SofScene venue;
 uint64_t next_change,report_after,edge_until;
 SofPoint edge,station;uint32_t barrel,site_query;unsigned intensity,site_attempt;
 bool site_ready,placed,offered;uint64_t next_site_check;
 SofPoint center;
 uint32_t musician_chair;
 PartyGuest guests[SOF_SCENE_ASSIGNMENTS];
 size_t count;
 unsigned cues,spawned,confetti_count;
 uint64_t show_start;
 unsigned show_next[sizeof grand_celebration/sizeof grand_celebration[0]],show_effect_count;
 uint32_t random;
 uint64_t next_cue,after;
 char song[64],status[160];
} VillageParty;
typedef struct {char key[48],text[257],brief[128];RecallResult rows[SOF_SCENE_ASSIGNMENTS];size_t count;const char *group_error;} RecallReport;
typedef struct {uint32_t npc,entity,chair,owner,blocker,prior_chair;uint64_t origin;bool existing,waiting,stale;} RecallRow;
typedef struct {RecallRow rows[SOF_SCENE_ASSIGNMENTS];size_t count,asleep,new_count;uint32_t blockers[SOF_SCENE_ASSIGNMENTS],stale_chairs[SOF_SCENE_ASSIGNMENTS];size_t blocker_count,stale_count;uint32_t replacement_npc,release_assignment;bool waiting;} RecallPlan;
typedef struct {
 bool active,replace_seat,partial;SofScene scene;uint32_t session,only_npc,replacement_npc;uint16_t slot;unsigned recall_metres;
 uint64_t load_generation,manual_generation,revision,deadline,next_poll,origin;
 uint32_t departed[SOF_SCENE_ASSIGNMENTS];size_t departed_count;uint32_t waiting_npc;
 RecallRow participants[SOF_SCENE_ASSIGNMENTS];size_t participant_count;
} RecallJob;
static struct {
 const EmfApi *api;
 bool initialized,ui_ready,bound,routines,menu_down,menu_open_pending,menu_letter_down,paused_staff_notice;
 uint32_t session;uint16_t slot;
 uint64_t load_generation;
 uint64_t content_revision,ui_epoch;
 unsigned recall_metres;
 RecallJob recall;
 RecallReport recall_report;
 SofAutoGuests guests;
 bool guest_list_valid;
 bool auto_aim,auto_key_down,auto_pending;
 bool auto_preview_ready;
 size_t auto_preview_chairs;
 uint64_t auto_preview_after,auto_revision;
 char auto_hint[161];
 SofScene auto_scene;
 PartyGuest solo_guest;
 uint32_t nearby_chair,offered_chair,solo_pending,solo_playing;
 uint64_t chair_scan_after,solo_deadline;
 char solo_song[64];
 MusicPreview music;
 VillageParty party;
 FestivalTravel travel,returning;
 uint32_t stage_blocker;
 bool repeat_song,ignore_bedtimes;
 SofMusicCatalogue songs;
 uint64_t ui_after,routine_after;
 wchar_t module_directory[SOF_WORLD_PATH];SofWorldSetup world;
 char config_path[SOF_WORLD_PATH],status[384];
 SofTargetCandidate ui_target;
 SofContent content;
 Intent intents[INTENTS];size_t pending;
 RoutineState routine[SOF_UI_MAX_RESIDENTS];uint32_t origin_sequence;
} ctl;

static void feedback(const char*fmt,...){
 va_list ap;va_start(ap,fmt);vsnprintf(ctl.status,sizeof ctl.status,fmt,ap);va_end(ap);
 if(ctl.api&&ctl.api->log)ctl.api->log("resident_controls","%s",ctl.status);
}
static bool header_bound(void){
 return sof_world_verify_header(&ctl.world);
}
static bool world_bound(SofNativeStatus s){
 return ctl.bound&&ctl.world.configured&&s.slot==ctl.world.slot&&s.session==ctl.session&&s.load_generation==ctl.load_generation&&
  sof_content_world_matches(&ctl.content,"local",ctl.world.slot,ctl.world.identity);
}
static bool controls(SofNativeStatus s){return world_bound(s)&&s.authorized&&s.armed;}
static unsigned gathering_range(void){return ctl.recall_metres?ctl.recall_metres:SOF_RECALL_DEFAULT_METRES;}
static bool live_status(unsigned s){return s>=SOF_STATUS_QUEUED&&s<=SOF_STATUS_RELEASE_PENDING;}
static void *read_component(EmfWorld*w,uint32_t hash,uint32_t id,size_t expected,bool tpl){
 uint64_t size=0;void*p=tpl?ctl.api->get_template_component(w,hash,id,&size):ctl.api->get_component(w,hash,id,&size);
 return p&&size==expected?p:NULL;
}
static SofPoint fixed_position(const int64_t p[3]){
 return (SofPoint){p[0]/4294967296.0,p[1]/4294967296.0,p[2]/4294967296.0};
}
#include "floor_performance.h"
typedef struct {uint32_t entity;int64_t stamp;bool retiring;} FloorMark;
static FloorMark floor_marks[SOF_BAND_COUNT-1];
static bool is_floor_mark(uint32_t entity){
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++)if(entity&&floor_marks[i].entity==entity)return true;
 return false;
}
static bool describe_chair_in_range(EmfWorld*w,uint32_t entity,SofTargetCandidate*out,const SofPoint*player,double max_distance_squared){
 if(is_floor_mark(entity))return false;
 const uint8_t*t=read_component(w,SOF_CHAIR_TEMPLATE_HASH,entity,SOF_CHAIR_TEMPLATE_SIZE,true);
 if(!t||!t[3])return false;
 const uint8_t*x=read_component(w,SOF_CURRENT_TRANSFORM_HASH,entity,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!x)return false;
 int64_t p[3];memcpy(p,x,24);
 if(player&&sof_distance_squared(*player,fixed_position(p))>max_distance_squared)return false;
 const uint8_t*d=read_component(w,SOF_CHAIR_DYNAMIC_HASH,entity,SOF_CHAIR_DYNAMIC_SIZE,false);
 if(!d)return false;
 float q[4];memcpy(q,x+24,16);
 memset(out,0,sizeof *out);if(!sof_chair_candidate(out,t,p,q))return false;
 out->entity=entity;out->available=d[0]!=0;memcpy(&out->owner,d+24,4);return true;
}
static bool describe_chair(EmfWorld*w,uint32_t entity,SofTargetCandidate*out){return describe_chair_in_range(w,entity,out,NULL,0);}
static const SofResidentView*resident(const SofResidentView*r,size_t n,uint32_t npc){for(size_t i=0;i<n;i++)if(r[i].npc_id==npc&&r[i].spawned)return &r[i];return NULL;}
static const SofResidentView*resident_by_entity(const SofResidentView*r,size_t n,uint32_t entity){for(size_t i=0;i<n;i++)if(r[i].spawned&&r[i].entity==entity)return &r[i];return NULL;}
static const SofAssignmentView*assignment(const SofAssignmentView*r,size_t n,uint32_t npc){for(size_t i=0;i<n;i++)if(r[i].npc_id==npc&&live_status(r[i].status))return &r[i];return NULL;}

static uint32_t band_member(unsigned slot){return sof_band_defaults[slot].resident;}
static bool band_seat(uint32_t npc){for(unsigned i=0;i<SOF_BAND_COUNT;i++)if(band_member(i)==npc)return true;return false;}
static uint32_t lead_musician(void){return ctl.party.directed?band_member(0):SOF_VALORY_ID;}
static void party_sleep_hours(EmfWorld*,PartyGuest*,double,bool);
static void music_stop(void){
 memset(&ctl.music,0,sizeof ctl.music);
 /* The backend owns its graph, so cleanup is safe even if a native fault
  * interrupted startup before the controller marked playback active. */
 sof_audio_preview_stop();
}
static bool festival_message(unsigned act,unsigned duration,uint32_t bow_tick){
 if(!ctl.api||!ctl.api->setting_set)return false;
 unsigned track=act&&ctl.music.song?(unsigned)(ctl.music.song-ctl.songs.songs)+1:0;
 char version[24]="";
 /* A zero act remains a stop to older conductors. Only a natural finish
  * can supply a timed curtain call, never cancellation or a lost performer. */
 if(bow_tick){
  track=15;
  snprintf(version,sizeof version," 2 %u",bow_tick);
 }else if(act){
  if(ctl.music.start_tick)snprintf(version,sizeof version," 2 %u",ctl.music.start_tick);
  else strcpy(version," 2");
 }
 char msg[96];int n=snprintf(msg,sizeof msg,"%u %u %u %u %u%s",ctl.session,ctl.party.musician_chair,act,duration,track,version);
 if(n>0&&(size_t)n<sizeof msg&&ctl.api->setting_set("band_reference","festival_cue",msg))return true;
 if(ctl.api->log)ctl.api->log("resident_controls","Festival conductor cue %u was not delivered",act);
 return false;
}
static void close_score(uint32_t bow_tick){
 if(!ctl.party.festival_act&&!ctl.party.festival_bow)return;
 festival_message(0,bow_tick?5600:0,bow_tick);
 ctl.party.festival_bow=bow_tick!=0;
 ctl.party.festival_act=0;
 ctl.party.festival_cued=false;
 ctl.party.after=0;
}
static void stop_festival_score(void){close_score(0);}
static void clear_saved_festival_cue(void){
 /* EMF persists live settings. A fresh session can reuse both the session
  * number and the chair ID, so never leave a prior run's first cue armed. */
 char prior[2];
 if(ctl.api&&ctl.api->setting_text&&ctl.api->setting_set&&
    ctl.api->setting_text("band_reference","festival_cue",prior,sizeof prior))
  ctl.api->setting_set("band_reference","festival_cue","");
}
static void finish_music(uint32_t bow_tick){
 ctl.party.audience.tail=0;
 close_score(bow_tick);
 ctl.solo_pending=ctl.solo_playing=0;
 if(ctl.party.active){ctl.party.attempted_music=true;ctl.party.owns_music=false;}
 music_stop();size_t keep=0;
 for(size_t i=0;i<ctl.pending;i++){
  SofUiAction action=ctl.intents[i].action;
  if(action!=SOF_ACTION_MUSIC_START&&action!=SOF_ACTION_MUSIC_STOP&&action!=SOF_UI_FESTIVAL_SHOW)ctl.intents[keep++]=ctl.intents[i];
 }
 ctl.pending=keep;feedback("Music stopped.");
}
static DWORD write_profile_bytes(const wchar_t*,const char*,size_t,bool);
#include "wardrobe/wardrobe_links.h"
#include "wardrobe/wardrobe_talk.h"
static void music_user_stop(void){finish_music(0);}
void sof_native_external_load(void){
 talk_reset();lv_reset();
 ctl.travel=ctl.returning=(FestivalTravel){0};sof_native_festival_mark(NULL);
 clear_saved_festival_cue();
 reset_band_session();memset(floor_marks,0,sizeof floor_marks);memset(&ctl.solo_guest,0,sizeof ctl.solo_guest);
 ctl.offered_chair=ctl.nearby_chair=ctl.solo_pending=ctl.solo_playing=0;ctl.chair_scan_after=0;
 memset(&ctl.party,0,sizeof ctl.party);sof_preset_dialog_cancel();music_stop();
}
static bool music_performer(SofNativeStatus s,SofAssignmentView*out){
 if(!controls(s)||!isfinite(s.day_hour)||s.day_hour<0||s.day_hour>=24)return false;
 SofResidentView r[SOF_UI_MAX_RESIDENTS];size_t nr=sof_native_residents(r,SOF_UI_MAX_RESIDENTS);
 if(nr>SOF_UI_MAX_RESIDENTS)nr=SOF_UI_MAX_RESIDENTS;
 const SofResidentView*valory=resident(r,nr,lead_musician());
 if(!valory||!isfinite(valory->sleep_hour)||!isfinite(valory->wake_hour)||valory->sleep_hour<0||valory->sleep_hour>=24||valory->wake_hour<0||valory->wake_hour>=24||valory->sleep_hour==valory->wake_hour)return false;
 SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);
 if(na>SOF_MAX_ASSIGNMENTS)na=SOF_MAX_ASSIGNMENTS;
 const SofAssignmentView*held=assignment(a,na,lead_musician());
 if(!held||held->status!=SOF_STATUS_HOLDING||!held->entity||!held->chair||held->entity!=valory->entity)return false;
 if(sof_content_is_bedtime(s.day_hour,valory->sleep_hour,valory->wake_hour)&&!(ctl.ignore_bedtimes&&held->gathering_member))return false;
 *out=*held;return true;
}
static float music_distance_gain(double distance){
 if(!isfinite(distance)||distance<0||distance>=15)return 0;
 if(distance<=2)return .30f;
 double fade=(15-distance)/13;return (float)(.30*fade*fade);
}
/* All five voices share the lead chair. Keep the existing front-row
 * ceiling, a shallow slope across the audience and a local fade outside. */
static float festival_distance_gain(double distance){
 if(!isfinite(distance)||distance<0||distance>=25)return 0;
 if(distance<=3)return .30f;
 bool near_stage=distance<=12;
 double t=near_stage?(distance-3)/9:(distance-12)/13;
 double fade=t*t*(3-2*t);
 return (float)(near_stage?.30-.045*fade:.255*(1-fade));
}
static bool music_listener_gain(EmfWorld*w,const SofAssignmentView*held,float*gain,double*distance){
 if(!w||!isfinite(held->x)||!isfinite(held->y)||!isfinite(held->z))return false;
 const uint8_t*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.api->local_player(),SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!t)return false;int64_t p[3];memcpy(p,t,sizeof p);
 double x=p[0]/4294967296.0-held->x,y=p[1]/4294967296.0-held->y,z=p[2]/4294967296.0-held->z;
 *distance=sqrt(x*x+y*y+z*z);if(!isfinite(*distance))return false;
 *gain=ctl.party.active&&ctl.party.festival_act?festival_distance_gain(*distance):music_distance_gain(*distance);
 return true;
}
/* Check headers once per start, before taking the chair or moving anyone.
 * A solo-only installation can contain 15 lead files and no accompaniment. */
static bool festival_audio_ready(void){
 if(ctl.songs.count!=SOF_MUSIC_STOCK_SONGS&&ctl.songs.count!=SOF_MUSIC_MAX_SONGS)return false;
 SofAudioPartState expected=ctl.songs.count==SOF_MUSIC_MAX_SONGS?SOF_PART_READY:SOF_PART_MISSING;
 if(borrowed_stars_state(&ctl.songs.songs[SOF_MUSIC_STOCK_SONGS])!=expected)return false;
 for(size_t i=0;i<SOF_MUSIC_STOCK_SONGS;i++){
  const SofMusicSong*song=&ctl.songs.songs[i];
  if(sof_audio_preview_duration_ms(song->path)!=song->duration_ms)return false;
  for(unsigned slot=0;slot<SOF_BAND_COUNT-1;slot++){
   wchar_t path[260];
   if(!band_part_path(path,song,slot)||!sof_audio_preview_duration_ms(path))return false;
  }
 }
 return true;
}
static void music_start(EmfWorld*w,SofNativeStatus s,uint64_t now,const char*song_id){
 SofAssignmentView held;
 if(!music_performer(s,&held)){feedback("Music: enable controls and seat Valory first. No seating was changed.");return;}
 const SofMusicSong*song=sof_music_song(&ctl.songs,song_id);
 if(!song){feedback("Music unavailable: choose an installed lute song. No seating was changed.");return;}
 if(song==&ctl.songs.songs[SOF_MUSIC_STOCK_SONGS]&&borrowed_stars_state(song)!=SOF_PART_READY){
  feedback("The Borrowed Stars music changed. Prepare the music again and restart the game.");return;
 }
 float gain;double distance;if(!music_listener_gain(w,&held,&gain,&distance)){feedback("Music: player or Valory position is unavailable.");return;}
 SofAudioLevels levels;if(!sof_audio_settings_current(now,true,&levels)){feedback("Music unavailable: saved game audio settings couldn't be read. Seating is unchanged.");return;}
 gain*=sof_audio_levels_gain(&levels);
 unsigned ms=sof_audio_preview_duration_ms(song->path);
 if(!ms||ms>SOF_AUDIO_MAX_MS){feedback("Music unavailable: the selected local song is missing, invalid or over 60 seconds.");return;}
 music_stop();
 if(!sof_audio_preview_play(song->path,gain)){feedback("Music couldn't start (audio error 0x%08x). Seating is unchanged.",sof_audio_preview_error());return;}
 ctl.music=(MusicPreview){.active=true,.session=s.session,.entity=held.entity,.chair=held.chair,.load_generation=s.load_generation,.deadline=now+ms,.gain=gain,.distance=distance,.song=song};
 /* The party loop may publish up to 250 ms later. Anchor choreography to
  * successful audio playback, even when a new song follows a slow step. */
 if(ctl.party.festival_act&&ctl.api->world_tick)
  ctl.music.start_tick=ctl.api->world_tick(w);
 feedback("%s is playing %s (%u seconds).",sof_native_resident_name(lead_musician()),song->title,(ms+999)/1000);
}
static void audience_applause(FestivalAudience*,uint64_t,unsigned);
/* A small, bounded dip in our own five tracks only after the native action
 * starts. Never change the player's mixer or raise the volume of a voice. */
static float audience_music_gain(const FestivalAudience*a,uint64_t now){
 if(!a->active||a->away||!a->answered_at||now<a->answered_at)return 1.f;
 uint64_t ms=now-a->answered_at;
 if(ms<150)return .92f-.08f*(float)(ms/50);
 if(ms<2400)return .76f;
 if(ms<3000)return .76f+.04f*(float)((ms-2400)/100);
 return 1.f;
}
static void music_tick(EmfWorld*w,SofNativeStatus s,uint64_t now){
 if(!ctl.music.active)return;
 SofAssignmentView held;

 if(s.session!=ctl.music.session||s.load_generation!=ctl.music.load_generation||!music_performer(s,&held)||held.entity!=ctl.music.entity||held.chair!=ctl.music.chair){
  music_stop();feedback("Music stopped: Valory's held seat or this session changed.");return;
 }
 if(now>=ctl.music.deadline){
  const SofMusicSong *song=ctl.music.song;
  if(ctl.party.festival_act){
   VillageParty*p=&ctl.party;
   unsigned track=(unsigned)(song-ctl.songs.songs)+1;
   audience_applause(&p->audience,now,track);
   /* Track IDs belong to the choreography. Insert 16 between 13 and 14
    * so the last pair, Crown and bow always close the performance. */
   unsigned next=track+1;
   if(track==13&&ctl.songs.count==SOF_MUSIC_MAX_SONGS)next=16;
   if(track==16)next=14;
   if(track==15||next>ctl.songs.count){
    bool applause=p->audience.active&&p->audience.count;
    bool bow=applause&&!p->audience.away&&p->festival_cued&&
             p->festival_act==3&&track==15&&ctl.api->world_tick;
    finish_music(bow?ctl.api->world_tick(w):0);
    /* Keep the existing audience deadline. Never extend the song or the seats. */
    if(applause)p->audience.tail=now+6000;
    return;
   }
   song=&ctl.songs.songs[next-1];
   p->festival_act=next==15?3:next<=3?1:2;
   p->cues=0;p->festival_cued=false;
   music_stop();
   music_start(w,s,now,song->id);
   if(!ctl.music.active)music_user_stop();
   return;
  }
  music_stop();
  if(ctl.repeat_song||ctl.solo_playing==held.chair||(ctl.party.active&&ctl.party.owns_music))music_start(w,s,now,song->id);
  else feedback("Music finished.");
  return;
 }
 float gain=0;double distance=NAN;music_listener_gain(w,&held,&gain,&distance);
 SofAudioLevels levels;if(sof_audio_settings_current(now,false,&levels))gain*=sof_audio_levels_gain(&levels);else gain=0;
 if(ctl.party.festival_act&&ctl.party.owns_music)gain*=audience_music_gain(&ctl.party.audience,now);
 /* Missing listener data mutes the owned source until it returns. Playback
  * continues on its original timeline, without restarting the song. */
 if(gain!=ctl.music.gain&&!sof_audio_preview_set_gain(gain)){uint32_t error=sof_audio_preview_error();music_stop();feedback("Music stopped after audio error 0x%08x.",error);return;}
 if(ctl.party.directed&&ctl.party.owns_music){
  for(unsigned slot=0;slot<4;slot++){
   uint32_t npc=band_member(slot+1);
   bool performing=false;
   for(size_t j=0;j<ctl.party.count;j++){
    const PartyGuest*g=&ctl.party.guests[j];if(g->npc!=npc)continue;
    performing=g->at_music_spot&&performances[slot].actor==g->actor&&performances[slot].prop&&!performances[slot].leaving;
    break;
   }
   float volume=performing?gain:0;
   if(ctl.music.part_failed[slot]||volume==ctl.music.part_gains[slot])continue;
   wchar_t path[260];
   if(!band_part_path(path,ctl.music.song,slot))continue;
   if(sof_audio_band_gain(slot,path,volume)){
    if(ctl.music.part_gains[slot]==0&&volume>0&&ctl.api->log)ctl.api->log("resident_controls","Band joined npc=%u part=%u song=%s",npc,slot+1,ctl.music.song->id);
    ctl.music.part_gains[slot]=volume;
   }else ctl.music.part_failed[slot]=true;
  }
 }
 ctl.music.gain=gain;ctl.music.distance=distance;
}

typedef struct { EmfWorld*w;SofPoint player;double max_distance_squared;SofTargetCandidate rows[NEAR_CHAIRS];size_t count;bool overflow; } ChairScan;
static void scan_chair(uint32_t entity,void*user){
 ChairScan*s=user;SofTargetCandidate row;
 if(s->overflow||!describe_chair_in_range(s->w,entity,&row,&s->player,s->max_distance_squared))return;
 if(s->count>=NEAR_CHAIRS){s->overflow=true;return;}s->rows[s->count++]=row;
}
static bool chairs_near_player(EmfWorld*w,ChairScan*s,unsigned metres){
 memset(s,0,sizeof *s);s->w=w;s->max_distance_squared=metres*metres;
 const void*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.api->local_player(),SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!t)return false;int64_t p[3];memcpy(p,t,24);s->player=fixed_position(p);
 ctl.api->for_each_entity(w,scan_chair,s);return !s->overflow;
}
/* LocaTagComponent holds the Musician's Chair label GUID in Windows byte order. */
static bool musician_marker(EmfWorld*w,uint32_t entity){
 static const uint8_t tag[]={0xd6,0x04,0x7c,0x03,0xf8,0x6e,0x97,0x4e,0x95,0xb9,0x64,0xe0,0x5e,0x23,0x6a,0x04};
 const uint32_t*placed=entity?read_component(w,184694301u,entity,4,false):NULL;
 if(placed&&*placed==0x9474e24du)return true;
 const void*value=entity?read_component(w,1507595773u,entity,sizeof tag,true):NULL;
 return value && !memcmp(value,tag,sizeof tag);
}
static bool near_musician_chair(EmfWorld*w,uint32_t entity){
 if(!musician_marker(w,entity))return false;
 const int64_t*pos=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.api->local_player(),SOF_CURRENT_TRANSFORM_SIZE,false);
 SofTargetCandidate row;
 if(!pos)return false;
 SofPoint player=fixed_position(pos);
 return describe_chair_in_range(w,entity,&row,&player,36);
}
static uint32_t find_musician_chair(EmfWorld*w){
 ChairScan scan;if(!chairs_near_player(w,&scan,6))return 0;
 uint32_t chosen=0;double best=37;
 for(size_t i=0;i<scan.count;i++){
  SofTargetCandidate*r=&scan.rows[i];if(!musician_marker(w,r->entity))continue;
  const double*p=r->saved.position;
  double distance=sof_distance_squared(scan.player,(SofPoint){p[0],p[1],p[2]});
  if(distance<best||(distance==best&&r->entity<chosen)){best=distance;chosen=r->entity;}
 }
 return chosen;
}
static void use_musician_chair(EmfWorld*w,uint32_t player,uint32_t chair,void*user){
 (void)user;
 if(player!=ctl.api->local_player()||!world_bound(sof_native_status())||!near_musician_chair(w,chair))return;
 ctl.nearby_chair=chair;
 sof_ui_open_chair(w,chair);
}
static bool was_departed(uint32_t npc){
 for(size_t i=0;i<ctl.recall.departed_count;i++)if(ctl.recall.departed[i]==npc)return true;return false;
}
static RecallResult *recall_result(RecallReport *report,uint32_t npc){
 if(report)for(size_t i=0;i<report->count;i++)if(report->rows[i].npc==npc)return &report->rows[i];
 return NULL;
}
static void format_recall_report(RecallReport *report){
 if(!report->count)return;
 size_t seated=0,bedtime=0,failed=0,waiting=0;
 const RecallResult *first_failure=NULL;
 for(size_t i=0;i<report->count;i++){
  const RecallResult *result=&report->rows[i];
  switch(result->outcome){
  case RECALL_SEATED:seated++;break;
  case RECALL_BEDTIME:bedtime++;break;
  case RECALL_FAILED:failed++;if(!first_failure)first_failure=result;break;
  default:waiting++;break;
  }
 }
 int shown=snprintf(report->brief,sizeof report->brief,"%zu of %zu seated",seated,report->count);
 if(bedtime)shown+=snprintf(report->brief+shown,sizeof report->brief-shown,"  /  %zu at bedtime",bedtime);
 if(failed)shown+=snprintf(report->brief+shown,sizeof report->brief-shown,"  /  %zu unavailable",failed);
 if(waiting)snprintf(report->brief+shown,sizeof report->brief-shown,"  /  %zu waiting",waiting);
 int used=snprintf(report->text,sizeof report->text,"Recall: %zu seated, %zu skipped for bedtime, %zu unsuccessful",seated,bedtime,failed);
 if(waiting&&used>0&&(size_t)used<sizeof report->text)used+=snprintf(report->text+used,sizeof report->text-(size_t)used,", %zu waiting",waiting);
 if(report->group_error&&used>0&&(size_t)used<sizeof report->text)
  snprintf(report->text+used,sizeof report->text-(size_t)used,". %s",report->group_error);
 else if(first_failure&&used>0&&(size_t)used<sizeof report->text)
  snprintf(report->text+used,sizeof report->text-(size_t)used,". %s: %s.",sof_native_resident_name(first_failure->npc),first_failure->reason);
}
static void observe_recall_report(RecallReport *report,const SofAssignmentView *a,size_t na,
                                  const SofResidentView*r,size_t nr,double hour){
 for(size_t i=0;i<report->count;i++){
  RecallResult *result=&report->rows[i];if(result->outcome!=RECALL_WAITING)continue;
  const SofAssignmentView *current=NULL;
  for(size_t j=0;j<na;j++)if(a[j].npc_id==result->npc&&a[j].chair==result->chair&&a[j].origin_tag==result->origin){current=&a[j];break;}
  const SofResidentView *actor=resident(r,nr,result->npc);
  if(current&&current->status==SOF_STATUS_HOLDING)result->outcome=RECALL_SEATED;
  else if(current&&current->status==SOF_STATUS_BEDTIME&&actor&&sof_content_is_bedtime(hour,actor->sleep_hour,actor->wake_hour))result->outcome=RECALL_BEDTIME;
  else if(!current||!live_status(current->status)||current->status==SOF_STATUS_RELEASE_PENDING){
   result->outcome=RECALL_FAILED;
   result->reason=current&&current->failure_reason?sof_native_failure_reason(current->failure_reason):"seat request interrupted";
  }
 }
 format_recall_report(report);
}
static FestivalTrip*travel_find(const PartyGuest*);
static bool travel_restart(void);
static bool quiet_spectator(uint32_t npc);
static bool auto_guest_included(uint32_t npc);
static bool festival_chair_guest(EmfWorld*w,const SofResidentView*r,size_t n,const SofResidentView*guest,uint32_t chair){
 if(!guest->spawned||!guest->entity||!auto_guest_included(guest->npc_id)||band_seat(guest->npc_id)||
    (!sof_audience_supported(guest->npc_id)&&!quiet_spectator(guest->npc_id)))return false;
 for(size_t j=0;j<n;j++)if(&r[j]!=guest&&r[j].spawned&&r[j].npc_id==guest->npc_id)return false;
 const uint8_t*t=read_component(w,SOF_NPC_TEMPLATE_HASH,guest->entity,SOF_NPC_TEMPLATE_SIZE,true);
 const uint8_t*d=read_component(w,SOF_NPC_DYNAMIC_HASH,guest->entity,SOF_NPC_DYNAMIC_SIZE,false);
 const uint8_t*c=read_component(w,SOF_NPC_COMMON_HASH,guest->entity,SOF_NPC_COMMON_SIZE,false);
 return t&&sof_reaction_id(t)==guest->npc_id&&d&&d[0]==9&&d[2]==2&&!sof_reaction_id(d+8)&&
        c&&sof_reaction_id(c+64)==chair;
}
static bool skip_recall_seat(RecallReport *report,uint32_t npc,const char *reason){
 RecallResult *result=recall_result(report,npc);
 if(!result){feedback("Recall stopped for %s: %s.",sof_native_resident_name(npc),reason);return false;}
 result->outcome=RECALL_FAILED;result->reason=reason;
 if(ctl.api&&ctl.api->log)ctl.api->log("resident_controls","Recall skipped %s: %s.",sof_native_resident_name(npc),reason);
 return true;
}
static void stop_unqueued_recall(RecallReport *report,const char *reason){
 for(size_t i=0;i<report->count;i++)if(report->rows[i].outcome==RECALL_CHECKING){
  report->rows[i].outcome=RECALL_FAILED;report->rows[i].reason=reason;
 }
 format_recall_report(report);
}
static void cancel_recall(void){
 if(ctl.recall.active){
  sof_native_cancel_current_seat_releases();
  if(ctl.recall.partial)stop_unqueued_recall(&ctl.recall_report,"recall cancelled");
 }
 memset(&ctl.recall,0,sizeof ctl.recall);
}
static void add_blocker(RecallPlan*plan,RecallRow*row,uint32_t npc){
 row->blocker=npc;
 for(size_t i=0;i<plan->blocker_count;i++)if(plan->blockers[i]==npc)return;
 plan->blockers[plan->blocker_count++]=npc;
}
static bool plan_recall(EmfWorld*w,const SofScene*scene,uint32_t only_npc,bool replace_seat,
                        unsigned recall_metres,RecallReport*report,bool allow_handoffs,RecallPlan*plan){
 memset(plan,0,sizeof *plan);
 if(!scene||!scene->assignment_count){feedback("No saved seating in this arrangement.");return false;}
 /* Only an explicit, numbered layout can change an existing staff seat.
  * Never extend a release to a newly acquired seat during a later poll. */
 bool switching=report&&sof_preset_number(scene->id)&&!ctl.recall.active&&allow_handoffs&&!only_npc&&!replace_seat;
 SofResidentView r[SOF_UI_MAX_RESIDENTS];size_t nr=sof_native_residents(r,SOF_UI_MAX_RESIDENTS);if(nr>SOF_UI_MAX_RESIDENTS)nr=SOF_UI_MAX_RESIDENTS;
 SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);if(na>SOF_MAX_ASSIGNMENTS)na=SOF_MAX_ASSIGNMENTS;
 unsigned range=recall_metres?recall_metres:SOF_F7_RANGE_METRES;
 ChairScan chairs;if(!chairs_near_player(w,&chairs,range)){
  const char *reason=chairs.overflow?(range>SOF_F7_RANGE_METRES?
   "Too many nearby chairs. Try a shorter Recall distance.":"Too many nearby chairs to check safely."):
   "Player position is unavailable.";
  if(report)report->group_error=reason;
  feedback("Cannot check chairs within %u m. %s",range,reason);
  return false;
 }
 SofNativeStatus status=sof_native_status();
 /* Inspect the entire awake subset before releasing or summoning anyone. */
 for(size_t i=0;i<scene->assignment_count;i++){
  const SofSavedAssignment*saved=&scene->assignments[i];if(only_npc&&saved->npc_id!=only_npc)continue;
  RecallResult *outcome=recall_result(report,saved->npc_id);
  if(outcome&&outcome->outcome!=RECALL_CHECKING)continue;
  const SofResidentView*actor=resident(r,nr,saved->npc_id);
  if(!actor){if(skip_recall_seat(report,saved->npc_id,"resident is not loaded or active"))continue;return false;}
  if(!isfinite(status.day_hour)||status.day_hour<0||status.day_hour>=24||!isfinite(actor->sleep_hour)||!isfinite(actor->wake_hour)||actor->sleep_hour<0||actor->sleep_hour>=24||actor->wake_hour<0||actor->wake_hour>=24||actor->sleep_hour==actor->wake_hour){
   if(skip_recall_seat(report,saved->npc_id,"bedtime schedule is unverified"))continue;return false;
  }
  bool night_invitation=ctl.ignore_bedtimes&&
   ((!strcmp(scene->id,"music.solo")&&actor->npc_id==SOF_VALORY_ID)||
    (!strcmp(scene->id,"party.here")&&ctl.party.directed));
  if(sof_content_is_bedtime(status.day_hour,actor->sleep_hour,actor->wake_hour)&&!night_invitation){
   if(replace_seat&&scene->assignment_count==1){
    feedback("%s is at bedtime. Try again after %02u:%02u in-game.",actor->name,(unsigned)actor->wake_hour,(unsigned)(actor->wake_hour*60)%60);
    if(ctl.api->notify)ctl.api->notify("%s",ctl.status);
    return false;
   }
   plan->asleep++;if(outcome)outcome->outcome=RECALL_BEDTIME;continue;
  }
  uint32_t target=0;SofTargetResult result=sof_target_locate(&saved->target,chairs.rows,chairs.count,&target);
  if(result!=SOF_TARGET_OK){
   SofPoint saved_position={saved->target.position[0],saved->target.position[1],saved->target.position[2]};
   double radius=range+saved->target.radius;
   const char *reason=result==SOF_TARGET_INVALID?"saved chair information is invalid":
    result==SOF_TARGET_AMBIGUOUS?"more than one chair matches":
    sof_distance_squared(saved_position,chairs.player)>radius*radius?"saved chair is outside the distance limit":
    "saved chair missing, moved, unloaded, or outside range";
   if(skip_recall_seat(report,saved->npc_id,reason))continue;return false;
  }
  if(report&&ctl.recall.active){
   bool same=false;for(size_t j=0;j<ctl.recall.participant_count;j++){
    const RecallRow *prior=&ctl.recall.participants[j];
    if(prior->npc==saved->npc_id&&prior->entity==actor->entity&&prior->chair==target){same=true;break;}
   }
   if(!same){skip_recall_seat(report,saved->npc_id,"resident or chair changed during recall");continue;}
  }
  const SofTargetCandidate*chair=NULL;for(size_t j=0;j<chairs.count;j++)if(chairs.rows[j].entity==target){chair=&chairs.rows[j];break;}
  if(!chair||!chair->available){if(skip_recall_seat(report,saved->npc_id,"chair unavailable"))continue;return false;}
  bool duplicate_chair=false;
  for(size_t j=0;j<plan->count;j++){
   const RecallRow *prior=&plan->rows[j];
   if(prior->npc==saved->npc_id){feedback("Recall refused: duplicate resident in the saved arrangement.");return false;}
   if(prior->chair==target){
    if(!skip_recall_seat(report,saved->npc_id,"chair matches another saved seat"))return false;
    skip_recall_seat(report,prior->npc,"chair matches another saved seat");
    duplicate_chair=true;break;
   }
  }
  if(duplicate_chair)continue;
  const SofAssignmentView*existing=assignment(a,na,saved->npc_id);bool keep=false,waiting=false;
  uint32_t prior_chair=0;
  if(existing){
   if(existing->status==SOF_STATUS_RELEASE_PENDING){
    if(allow_handoffs&&((replace_seat&&existing->entity==actor->entity&&existing->chair==target)||
                         (ctl.recall.active&&was_departed(saved->npc_id))))waiting=true;
    else{if(skip_recall_seat(report,saved->npc_id,"wait for the resident to finish releasing"))continue;return false;}
   }else if(existing->chair!=target){
    if(switching&&existing->status==SOF_STATUS_HOLDING&&existing->entity==actor->entity&&
       sof_native_observe_seated_in_chair(saved->npc_id,existing->chair)){
     prior_chair=existing->chair;waiting=true;
    }else{if(skip_recall_seat(report,saved->npc_id,"resident already assigned to a different chair"))continue;return false;}
   }
   else keep=true;
  }
  bool occupied=false;
  for(size_t j=0;j<na;j++)if(live_status(a[j].status)&&a[j].chair==target&&a[j].npc_id!=saved->npc_id){
   if(replace_seat){
    const SofResidentView*assigned=resident(r,nr,a[j].npc_id);
    if(chair->owner&&chair->owner!=actor->entity&&chair->owner!=a[j].entity&&(!assigned||chair->owner!=assigned->entity)){
     feedback("Seat unchanged: the chair's reservation and assignment disagree.");return false;
    }
    plan->replacement_npc=a[j].npc_id;
    if(a[j].status!=SOF_STATUS_RELEASE_PENDING)plan->release_assignment=a[j].npc_id;
   }else if(switching&&a[j].status==SOF_STATUS_HOLDING&&chair->owner&&a[j].entity==chair->owner){
    /* The owner must itself have a verified move in this same layout.
     * Check dependencies after every destination has been resolved. */
    const RecallResult*other=recall_result(report,a[j].npc_id);
    if(!other){occupied=true;break;}
   }else if(!(allow_handoffs&&ctl.recall.active&&was_departed(a[j].npc_id)&&a[j].status==SOF_STATUS_RELEASE_PENDING)){
    occupied=true;break;
   }
   waiting=true;
  }
  if(occupied){if(skip_recall_seat(report,saved->npc_id,"chair already assigned to another resident"))continue;return false;}
  plan->rows[plan->count++]=(RecallRow){.npc=saved->npc_id,.entity=actor->entity,.chair=target,.owner=chair->owner,.existing=keep,
   .waiting=waiting,.prior_chair=prior_chair,.origin=keep?existing->origin_tag:0};
 }
 if(!plan->count&&!report){feedback("No seats requested: %zu residents at bedtime. Recall during daytime.",plan->asleep);return false;}
 /* Gatherings can move only their own participants. An explicit single-seat
  * request may instead hand off the one chair the player aimed at. */
 for(size_t i=0;i<plan->count;i++){
  RecallRow*row=&plan->rows[i];RecallResult *result=recall_result(report,row->npc);
  if(!row->owner||(result&&result->outcome==RECALL_FAILED))continue;
  if(row->prior_chair){
   /* Leave a known seat only for a free chair or a verified swap.
    * A stale or duplicate lease cannot justify releasing the first seat. */
   for(size_t j=0;j<plan->count;j++){
    const RecallRow*other=&plan->rows[j];
    if(other->entity==row->owner&&other->prior_chair==row->chair&&other->npc!=row->npc){
     row->blocker=other->npc;break;
    }
   }
   if(!row->blocker)skip_recall_seat(report,row->npc,"destination still claimed, kept current seat");
   continue;
  }
  if(row->owner==row->entity){
   /* owner=self can mean an approach or a leftover lease on another activity.
    * Preserve genuine native Sitting/adoption and already-owned mod seats. */
   if((replace_seat&&row->waiting)||row->existing||sof_native_is_seated_in_chair(row->npc,row->chair))continue;
   if(!allow_handoffs){skip_recall_seat(report,row->npc,"chair handoff did not finish within 3 seconds");continue;}
   row->blocker=row->npc;
   continue;
  }
  if(replace_seat&&plan->replacement_npc)continue; /* the existing assignment releases its own chair */
  if(!allow_handoffs){skip_recall_seat(report,row->npc,"chair handoff did not finish within 3 seconds");continue;}
  const SofAssignmentView*holder=NULL;for(size_t j=0;j<na;j++)if(a[j].status==SOF_STATUS_HOLDING&&a[j].entity==row->owner&&a[j].chair!=row->chair){holder=&a[j];break;}
  if(holder){if(replace_seat)plan->replacement_npc=holder->npc_id;row->stale=true;continue;}
  const RecallRow*blocker=NULL;for(size_t j=0;j<plan->count;j++)if(plan->rows[j].entity==row->owner){blocker=&plan->rows[j];break;}
  if(!blocker||blocker->existing){
   const SofResidentView*occupant=resident_by_entity(r,nr,row->owner);
   /* Share only an unassigned natural seat with an invited guest. The existing
    * lease check revalidates both the actor and the exact chair before release. */
   if(ctl.party.band_only&&row->chair==ctl.party.musician_chair&&occupant)
    ctl.stage_blocker=occupant->npc_id;
   if(ctl.party.band_only&&row->chair==ctl.party.musician_chair&&row->npc==SOF_VALORY_ID&&
      !strcmp(scene->id,"party.here")&&occupant&&!assignment(a,na,occupant->npc_id)){
    for(size_t k=0;k<ctl.party.count;k++){
     const PartyGuest*g=&ctl.party.guests[k];
     if(g->npc==occupant->npc_id&&g->actor==row->owner)row->blocker=g->npc;
    }
    if(festival_chair_guest(w,r,nr,occupant,row->chair)&&
       status.guest_pending!=occupant->npc_id&&status.guest_visiting!=occupant->npc_id&&
       (ctl.ignore_bedtimes||!sof_sleep_window(status.day_hour,occupant->sleep_hour,occupant->wake_hour)))
     row->blocker=occupant->npc_id;
    if(row->blocker)continue;
   }
   if(replace_seat&&occupant&&!sof_sleep_window(status.day_hour,occupant->sleep_hour,occupant->wake_hour)){
    plan->replacement_npc=occupant->npc_id;row->blocker=occupant->npc_id;continue;
   }
   if(skip_recall_seat(report,row->npc,"chair occupied by another resident"))continue;return false;
  }
  row->blocker=blocker->npc;
 }
 /* A skipped participant keeps their current seat. Drop any dependent row,
  * including chains where more than one planned chair depends on that seat. */
 if(report){
  bool changed;
  do{
   changed=false;
   for(size_t i=0;i<plan->count;i++){
    const RecallRow *row=&plan->rows[i];
    RecallResult *result=recall_result(report,row->npc),*owner=recall_result(report,row->blocker);
    if(result&&result->outcome==RECALL_CHECKING&&owner&&owner->outcome==RECALL_FAILED){
     skip_recall_seat(report,row->npc,"chair occupied by a skipped resident");changed=true;
    }
   }
  }while(changed);
 }
 size_t keep=0;
 for(size_t i=0;i<plan->count;i++){
  RecallRow row=plan->rows[i];RecallResult *result=recall_result(report,row.npc);
  if(result&&result->outcome==RECALL_FAILED)continue;
  plan->rows[keep++]=row;
  if(row.blocker){
   bool staff_release=false;
   for(size_t j=0;j<plan->count;j++)
    if(plan->rows[j].npc==row.blocker&&plan->rows[j].prior_chair==row.chair)staff_release=true;
   if(!staff_release)add_blocker(plan,&plan->rows[keep-1],row.blocker);
  }
  if(row.stale)plan->stale_chairs[plan->stale_count++]=row.chair;
  plan->waiting|=row.waiting;
  if(!row.existing)plan->new_count++;
 }
 plan->count=keep;
 size_t active=0;for(size_t i=0;i<na;i++)if(live_status(a[i].status)){
  if(replace_seat&&a[i].npc_id==plan->replacement_npc&&a[i].chair==plan->rows[0].chair)continue;
  if(ctl.recall.active&&was_departed(a[i].npc_id)&&a[i].status==SOF_STATUS_RELEASE_PENDING)continue;
  active++;
 }
 if(!report&&active+plan->new_count>SOF_MAX_ASSIGNMENTS){feedback("Recall refused: assignment capacity exceeded.");return false;}
 return true;
}
static bool queue_recall(const SofScene*scene,const RecallPlan*plan,uint64_t origin,unsigned recall_metres,RecallReport*report){
 if(report){
  origin=((uint64_t)ctl.session<<32)|++ctl.origin_sequence;
  if(!origin)origin=++ctl.origin_sequence;
 }
 size_t queued=0;uint32_t npc[SOF_SCENE_ASSIGNMENTS];
 for(size_t i=0;i<plan->count;i++){
  const RecallRow *row=&plan->rows[i];
  RecallResult *result=recall_result(report,row->npc);
  bool stage=ctl.party.band_only&&row->npc==SOF_VALORY_ID&&!strcmp(scene->id,"party.here");
  if(!row->existing&&!(stage?sof_native_stage_seat(row->npc,row->entity,row->chair,origin,recall_metres)
                              :sof_native_seat_tagged(row->npc,row->chair,origin,recall_metres))){
   if(skip_recall_seat(report,row->npc,"seat request refused"))continue;
   for(size_t j=0;j<queued;j++)sof_native_release(npc[j]);
   feedback("Recall stopped; queued requests cancelled. Existing assignments retained.");return false;
  }
  if(!strcmp(scene->id,"music.solo")&&row->npc==SOF_VALORY_ID)
   sof_native_mark_gathering(row->npc,row->chair,row->existing?row->origin:origin,ctl.solo_guest.hours_changed);
  if(report){
   bool wake=false;
   if(ctl.party.directed&&ctl.ignore_bedtimes&&!strcmp(scene->id,"party.here"))
    for(size_t k=0;k<ctl.party.count;k++)if(ctl.party.guests[k].npc==row->npc&&ctl.party.guests[k].actor==row->entity)wake=ctl.party.guests[k].hours_changed;
   sof_native_mark_gathering(row->npc,row->chair,row->existing?row->origin:origin,wake);
  }
  if(ctl.party.directed&&report&&!strcmp(scene->id,"party.here")){
   for(size_t k=0;k<ctl.party.count;k++)if(ctl.party.guests[k].npc==row->npc){
    PartyGuest*g=&ctl.party.guests[k];g->chair=row->chair;g->origin=row->existing?row->origin:origin;g->recruited=!row->existing;
    FestivalTrip*trip=travel_find(g);if(trip&&g->recruited)trip->away=true;
    break;
   }
  }else if(ctl.party.active&&report&&!strcmp(scene->id,"party.here")&&ctl.party.count<SOF_SCENE_ASSIGNMENTS)
   ctl.party.guests[ctl.party.count++]=(PartyGuest){.npc=row->npc,.chair=row->chair,.origin=row->existing?row->origin:origin,.recruited=!row->existing};
  if(!row->existing)npc[queued++]=row->npc;
  if(result){result->chair=row->chair;result->origin=row->existing?row->origin:origin;result->outcome=RECALL_WAITING;}
 }
 if(report){
  format_recall_report(report);feedback("%s: %s",scene->name,report->text);
  return plan->count>plan->new_count||queued>0;
 }
 feedback("%s: %zu summon-and-sit requests queued; %zu skipped for bedtime. Sitting not yet confirmed.",scene->name,queued,plan->asleep);return true;
}
static bool request_departures(const RecallPlan*plan){
 /* plan_recall already omitted unavailable residents and dependent seats.
  * Validate every outgoing chair again before releasing any of them. */
 if(sof_preset_number(ctl.recall.scene.id)){
  for(size_t i=0;i<plan->count;i++){
   const RecallRow*row=&plan->rows[i];
   if(!row->prior_chair)continue;
   if(ctl.recall.departed_count>=SOF_SCENE_ASSIGNMENTS||
      !sof_native_observe_seated_in_chair(row->npc,row->prior_chair)){
    cancel_recall();feedback("A seat changed. Load the layout again.");return false;
   }
  }
  for(size_t i=0;i<plan->count;i++){
   const RecallRow*row=&plan->rows[i];
   if(!row->prior_chair||was_departed(row->npc))continue;
   ctl.recall.departed[ctl.recall.departed_count++]=row->npc;
   sof_native_release(row->npc);
  }
 }
 if(plan->release_assignment)sof_native_release(plan->release_assignment);
 for(size_t i=0;i<plan->stale_count;i++)if(sof_native_release_stale_seat(plan->stale_chairs[i])==SOF_STALE_SEAT_REFUSED&&!ctl.recall.partial){
  feedback("Recall stopped: an occupied chair could not be verified as unused.");cancel_recall();return false;
 }
 SofAssignmentView assignments[SOF_MAX_ASSIGNMENTS];size_t count=sof_native_assignments(assignments,SOF_MAX_ASSIGNMENTS);
 if(count>SOF_MAX_ASSIGNMENTS)count=SOF_MAX_ASSIGNMENTS;
 uint32_t waiting_none=0;
 for(size_t i=0;i<plan->blocker_count;i++){
  uint32_t npc=plan->blockers[i];bool departed=was_departed(npc);
  if(departed){
   const SofAssignmentView*last=NULL;for(size_t j=0;j<count;j++)if(assignments[j].npc_id==npc){last=&assignments[j];break;}
   /* Never duplicate a pending native departure. A terminal result can be
    * followed by another native chair choice; revalidate that new activity
    * within the original deadline instead of skipping this actor forever. */
   if(!last||live_status(last->status))continue;
  }
  if(!departed&&ctl.recall.departed_count>=SOF_SCENE_ASSIGNMENTS){
   feedback("Recall stopped: chair handoff capacity exceeded.");cancel_recall();return false;
  }
  uint32_t blocked_chair=0;
  for(size_t j=0;j<plan->count;j++)if(plan->rows[j].blocker==npc){blocked_chair=plan->rows[j].chair;break;}
  if(!blocked_chair){feedback("Recall stopped: the blocking chair owner changed.");cancel_recall();return false;}
  SofCurrentSeatReleaseResult result=sof_native_release_chair_lease(npc,blocked_chair);
  if(result==SOF_CURRENT_SEAT_REFUSED){
   /* Native state and leases may be between transitions. Keep the guarded
    * request pending within the ORIGINAL deadline; never treat refusal as
    * permission, mark this actor departed, or queue the new seats yet. */
   if(!ctl.recall.partial){
    if(ctl.recall.waiting_npc!=npc)feedback("Preparing gathering: waiting for %s's chair reservation to clear (up to 3 seconds).",sof_native_resident_name(npc));
    ctl.recall.waiting_npc=npc;return true;
   }
   if(!waiting_none)waiting_none=npc;continue;
  }
  if(result==SOF_CURRENT_SEAT_NONE){
   /* Idle/roaming does not prove the observed chair lease has cleared.
    * Do not remember a completed departure: native AI may sit before the
    * next poll, which must be eligible for a fresh guarded request. */
   if(!waiting_none)waiting_none=npc;continue;
  }
  if(!departed)ctl.recall.departed[ctl.recall.departed_count++]=npc;
 }
 if(waiting_none&&ctl.recall.waiting_npc!=waiting_none)
  feedback("Preparing gathering: waiting for %s's chair reservation to clear (up to 3 seconds).",sof_native_resident_name(waiting_none));
 else if(!waiting_none&&ctl.recall.waiting_npc)feedback("Preparing gathering: waiting for the current chairs to clear.");
 ctl.recall.waiting_npc=waiting_none;
 return true;
}
static unsigned recall_poll_ms(unsigned recall_metres){return recall_metres>SOF_F7_RANGE_METRES?250u:100u;}
static bool begin_recall(EmfWorld*w,const SofScene*scene,uint32_t only_npc,uint64_t origin,bool replace_seat){
 if(ctl.recall.active){feedback("A gathering is preparing. Dismiss or disable controls to cancel it.");return false;}
 RecallReport *report=NULL;
 if(!only_npc&&!origin&&!replace_seat&&scene){
  report=&ctl.recall_report;memset(report,0,sizeof *report);
  snprintf(report->key,sizeof report->key,"%s",scene->id);
  report->count=scene->assignment_count;
  for(size_t i=0;i<report->count;i++)report->rows[i].npc=scene->assignments[i].npc_id;
 }
 unsigned recall_metres=(report||!strcmp(scene->id,"music.solo"))?gathering_range():0;
 RecallPlan plan;if(!plan_recall(w,scene,only_npc,replace_seat,recall_metres,report,true,&plan)){
  if(report)stop_unqueued_recall(report,"arrangement could not be checked safely");return false;
 }
 if(!plan.blocker_count&&!plan.stale_count&&!plan.waiting)return queue_recall(scene,&plan,origin,recall_metres,report);
 /* Automatic single-resident routines do not dislodge other scene members. */
 if(only_npc||origin){feedback("Routine recall waits for a free chair; no other resident was moved.");return false;}
 SofNativeStatus status=sof_native_status();uint64_t now=GetTickCount64();
 ctl.recall=(RecallJob){.active=true,.replace_seat=replace_seat,.partial=report!=NULL,.replacement_npc=plan.replacement_npc,.scene=*scene,.session=status.session,.slot=status.slot,.load_generation=status.load_generation,
  .manual_generation=status.manual_generation,.revision=ctl.content_revision,.deadline=now+3000,.next_poll=now+recall_poll_ms(recall_metres),.origin=origin,.only_npc=only_npc,.recall_metres=recall_metres};
 memcpy(ctl.recall.participants,plan.rows,plan.count*sizeof plan.rows[0]);ctl.recall.participant_count=plan.count;
 if(!request_departures(&plan))return false;
 if(report)format_recall_report(report);
 if(!ctl.recall.waiting_npc){
  if(replace_seat&&plan.replacement_npc)feedback("Freeing %s's chair before seating %s.",sof_native_resident_name(plan.replacement_npc),sof_native_resident_name(plan.rows[0].npc));
  else feedback("Preparing %s: allowing seated participants to finish their current chairs.",scene->name);
 }return true;
}
static bool recall_scene(EmfWorld*w,const SofScene*scene,uint32_t only_npc,uint64_t origin){return begin_recall(w,scene,only_npc,origin,false);}
static void recall_tick(EmfWorld*w,SofNativeStatus status,uint64_t now){
 if(!ctl.recall.active)return;
 if(!controls(status)||status.session!=ctl.recall.session||status.slot!=ctl.recall.slot||status.load_generation!=ctl.recall.load_generation||
    status.manual_generation!=ctl.recall.manual_generation||ctl.content_revision!=ctl.recall.revision){
  cancel_recall();feedback("Pending gathering cancelled; manual control retained.");return;
 }
 RecallReport*report=ctl.recall.partial?&ctl.recall_report:NULL;
 bool expired=now>=ctl.recall.deadline;
 if(expired&&!report){uint32_t waiting=ctl.recall.waiting_npc?ctl.recall.waiting_npc:ctl.recall.replacement_npc;cancel_recall();
  if(waiting)feedback("Recall stopped: %s's chair handoff did not finish within 3 seconds. No new seats requested.",sof_native_resident_name(waiting));
  else feedback("Recall stopped: chair handoff timed out. No new seats requested.");return;
 }
 if(!expired&&now<ctl.recall.next_poll)return;ctl.recall.next_poll=now+recall_poll_ms(ctl.recall.recall_metres);
 RecallPlan plan;if(!plan_recall(w,&ctl.recall.scene,ctl.recall.only_npc,ctl.recall.replace_seat,ctl.recall.recall_metres,report,!expired,&plan)){
  if(report)stop_unqueued_recall(report,"arrangement could not be checked safely");cancel_recall();return;
 }
 bool changed=plan.count!=ctl.recall.participant_count;
 for(size_t i=0;!changed&&i<plan.count;i++)changed=plan.rows[i].npc!=ctl.recall.participants[i].npc||plan.rows[i].entity!=ctl.recall.participants[i].entity||plan.rows[i].chair!=ctl.recall.participants[i].chair;
 if(changed&&!report){cancel_recall();feedback("Recall stopped: participants or chairs changed during preparation.");return;}
 if(ctl.recall.replace_seat&&plan.replacement_npc&&plan.replacement_npc!=ctl.recall.replacement_npc){
  cancel_recall();feedback("Seat unchanged: the chair acquired a new reservation during the request.");return;
 }
 if(plan.blocker_count||plan.stale_count||plan.waiting){request_departures(&plan);if(report)format_recall_report(report);return;}
 queue_recall(&ctl.recall.scene,&plan,ctl.recall.origin,ctl.recall.recall_metres,report);cancel_recall();
}
static bool valid_key(const char*key){
 if(!key||!*key||strlen(key)>=48)return false;
 for(const unsigned char*p=(const unsigned char*)key;*p;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'||*p=='.'))return false;
 return true;
}
static bool write_scene(const SofScene*scene,char*error,size_t cap){
 SofContent*next=malloc(sizeof *next);
 if(!next){snprintf(error,cap,"Cannot allocate arrangement buffer.");return false;}
 *next=ctl.content;
 bool ok=sof_scene_put(next,scene,error,cap)&&sof_content_save(next,ctl.config_path,error,cap);
 if(ok)ctl.content=*next;
 free(next);return ok;
}
static bool persist_scene(const SofScene*scene,char*error,size_t cap){
 bool ok=write_scene(scene,error,cap);
 if(ok){
  cancel_recall();
  if(!strcmp(scene->id,ctl.recall_report.key))memset(&ctl.recall_report,0,sizeof ctl.recall_report);
  ctl.content_revision++;
 }
 return ok;
}
static void scene_copy_or_default(SofScene*scene,const char*key){
 const SofScene*saved=sof_scene_find(&ctl.content,key);
 if(saved){*scene=*saved;return;}
 *scene=(SofScene){0};
 snprintf(scene->id,sizeof scene->id,"%s",key);
 unsigned preset=sof_preset_number(key);
 if(preset)snprintf(scene->name,sizeof scene->name,"Preset %u",preset);
 else snprintf(scene->name,sizeof scene->name,"%s",!strcmp(key,"quick")?"My seating":key);
}
static bool valid_preset_name(const char*name){
 if(!name||!*name||strlen(name)>=SOF_UI_PRESET_NAME_BYTES)return false;
 wchar_t wide[SOF_UI_PRESET_NAME_BYTES];
 int length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,wide,SOF_UI_PRESET_NAME_BYTES);
 if(!length)return false;
 bool visible=false;
 for(int i=0;i<length-1;i++){
  wchar_t c=wide[i];
  if(c<32||(c>=127&&c<=159)||c==0x2028||c==0x2029)return false;
  if(c!=L' ')visible=true;
 }
 return visible;
}
static void rename_preset(const char*key,const char*name){
 SofScene edited;scene_copy_or_default(&edited,key);
 snprintf(edited.name,sizeof edited.name,"%s",name);
 char error[256];
 if(!write_scene(&edited,error,sizeof error)){feedback("Preset name not saved: %s",error);return;}
 if(!strcmp(ctl.auto_scene.id,key))snprintf(ctl.auto_scene.name,sizeof ctl.auto_scene.name,"%s",name);
 if(ctl.recall.active&&!strcmp(ctl.recall.scene.id,key))snprintf(ctl.recall.scene.name,sizeof ctl.recall.scene.name,"%s",name);
 feedback("Preset %u named %s.",sof_preset_number(key),name);
}
static bool capture_scene(EmfWorld*w,const char*key){
 if(!valid_key(key)){feedback("Arrangement keys must be 1-47 letters, digits, dots, hyphens or underscores.");return false;}
 SofScene scene;scene_copy_or_default(&scene,key);scene.assignment_count=0;
 SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t n=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);if(n>SOF_MAX_ASSIGNMENTS)n=SOF_MAX_ASSIGNMENTS;
 for(size_t i=0;i<n;i++)if(a[i].status==SOF_STATUS_HOLDING){
  SofTargetCandidate chair;if(scene.assignment_count>=SOF_SCENE_ASSIGNMENTS||!describe_chair(w,a[i].chair,&chair)||chair.owner!=a[i].entity){feedback("Save refused: seating ownership changed or arrangement is too large.");return false;}
  scene.assignments[scene.assignment_count++]=(SofSavedAssignment){a[i].npc_id,chair.saved};
 }
 if(!scene.assignment_count){feedback("Seat at least one resident before saving an arrangement.");return false;}
 char error[256];bool ok=persist_scene(&scene,error,sizeof error);
 if(ok)feedback("Saved %s (%zu seats). Recall is manual; nothing resumes on load.",scene.name,scene.assignment_count);else feedback("Arrangement not saved: %s",error);
 return ok;
}
static bool save_resident_seat(EmfWorld*w,const char*key,uint32_t npc){
 const SofScene*saved=valid_key(key)?sof_scene_find(&ctl.content,key):NULL;
 if(!saved&&!sof_preset_number(key)){feedback("Select a saved arrangement first.");return false;}
 SofScene edited;scene_copy_or_default(&edited,key);
 SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);
 if(na>SOF_MAX_ASSIGNMENTS)na=SOF_MAX_ASSIGNMENTS;
 const SofAssignmentView*held=assignment(a,na,npc);SofTargetCandidate chair;
 const char*name=sof_native_resident_name(npc);
 if(!held||held->status!=SOF_STATUS_HOLDING||!held->entity||!describe_chair(w,held->chair,&chair)||
    chair.owner!=held->entity||!sof_native_is_seated_in_chair(npc,held->chair)){
  feedback("Seat %s with F7 before saving their chair.",name);return false;
 }
 size_t slot=edited.assignment_count;
 for(size_t i=0;i<edited.assignment_count;i++){
  const SofSavedAssignment*other=&edited.assignments[i];
  if(other->npc_id==npc){slot=i;continue;}
  uint32_t target;
  if(sof_target_locate(&other->target,&chair,1,&target)==SOF_TARGET_OK){
   feedback("Chair already saved for %s in this arrangement.",sof_native_resident_name(other->npc_id));return false;
  }
 }
 if(slot==SOF_SCENE_ASSIGNMENTS){feedback("This arrangement has reached its saved seat limit.");return false;}
 edited.assignments[slot]=(SofSavedAssignment){npc,chair.saved};
 if(slot==edited.assignment_count)edited.assignment_count++;
 char error[256];
 if(!persist_scene(&edited,error,sizeof error)){feedback("Seat not saved: %s",error);return false;}
 feedback("Saved %s's chair in %s (%zu saved seats).",name,edited.name,edited.assignment_count);
 return true;
}
static void reset_routine_history(void){memset(ctl.routine,0,sizeof ctl.routine);}
static void reload_config(void){
 char error[256]={0};SofContent*next=malloc(sizeof *next);if(!next){feedback("Cannot allocate reload buffer.");return;}*next=ctl.content;
 bool ok=ctl.world.configured&&sof_content_load(next,ctl.config_path,error,sizeof error)&&sof_content_world_matches(next,"local",ctl.world.slot,ctl.world.identity);
 if(ok){cancel_recall();memset(&ctl.recall_report,0,sizeof ctl.recall_report);ctl.content_revision++;ctl.content=*next;ctl.content.schedule_enabled=false;ctl.routines=false;reset_routine_history();feedback("Resident settings reloaded; daily routines remain off until enabled this session.");}
 else feedback("Reload refused; last good settings retained. %s",error[0]?error:"World binding does not match.");free(next);
}
static bool dispatch(EmfWorld*w,const SofUiRequest*q,void*user){
 (void)w;(void)user;if(q&&q->action==SOF_ACTION_MUSIC_STOP){music_user_stop();return true;}
 if(q&&(q->action==SOF_UI_VISIT_HERE||q->action==SOF_UI_RETURN_GUEST))return false;
 if(!q||ctl.pending>=INTENTS||!ctl.session)return false;
 if(q->key&&strlen(q->key)>=sizeof ctl.intents[0].key)return false;
 if((q->action==SOF_UI_SCENE_CAPTURE||q->action==SOF_UI_SCENE_RECALL||q->action==SOF_UI_SCENE_SAVE_SEAT)&&!valid_key(q->key)){feedback("Invalid arrangement key; no command queued.");return false;}
 if(q->action==SOF_UI_SCENE_RENAME&&(!sof_preset_number(q->key)||!valid_preset_name(q->name))){
  feedback("Choose a numbered preset and enter a name up to 63 bytes.");return false;
 }
 if(q->action==SOF_UI_SET_RECALL_RANGE&&(q->recall_metres>SOF_RECALL_DEFAULT_METRES||!sof_recall_range_valid(q->recall_metres)))return false;
 Intent*i=&ctl.intents[ctl.pending++];*i=(Intent){.action=q->action,.npc_id=q->npc_id,.enabled=q->enabled,.session=ctl.session,.recall_metres=q->recall_metres};
 if(q->action==SOF_UI_CHAIR_SOLO||q->action==SOF_UI_INVITE_BAND||q->action==SOF_UI_FESTIVAL_SHOW)i->target=q->chair_entity;
 if(q->action==SOF_UI_SEAT_AT_TARGET){i->target=ctl.ui_target.entity;i->expected=ctl.ui_target.saved;}
 if(q->action==SOF_UI_SCENE_RENAME)snprintf(i->name,sizeof i->name,"%s",q->name);
 snprintf(i->key,sizeof i->key,"%s",q->key?q->key:"");feedback("Command queued.");return true;
}
static const char*status_text(void*user){(void)user;return ctl.status;}
static uintptr_t rename_window;
static uint64_t rename_world;
static bool open_rename_prompt(unsigned slot,const char *name,void *user){
 (void)user;
 if(!ctl.bound||!sof_ui_is_open()||!sof_preset_dialog_open(slot,name))return false;
 rename_window=sof_ui_open_generation();rename_world=ctl.ui_epoch;return true;
}
bool sof_native_external_text_entry(void){return sof_preset_dialog_active();}
static void poll_rename_prompt(EmfWorld*w){
 if(!sof_preset_dialog_active())return;
 if(!ctl.bound||rename_window!=sof_ui_open_generation()||rename_world!=ctl.ui_epoch)
  sof_preset_dialog_cancel();
 char name[SOF_UI_PRESET_NAME_BYTES],key[16];unsigned slot=0;
 int result=sof_preset_dialog_poll(&slot,name);
 if(result<0){feedback("Could not open the preset name window.");return;}
 if(result==1){
  snprintf(key,sizeof key,"preset-%u",slot);
  SofUiRequest q={.action=SOF_UI_SCENE_RENAME,.key=key,.name=name};
  if(!dispatch(w,&q,NULL))feedback("Preset name could not be saved. Try a short name.");
 }
}
static void set_auto_guest(uint32_t npc,bool included);
static void set_gathering_bedtime(bool ignore);
static bool foreground(void);
static bool menu_pointer_visible(void);
static bool choose_auto_venue(const char *key){
 if(*key){
  if(sof_preset_number(key)){scene_copy_or_default(&ctl.auto_scene,key);return true;}
  const SofScene *venue=sof_scene_find(&ctl.content,key);
  if(!venue||!sof_auto_venue_key(key)){feedback("Choose a saved Auto-Seat venue to update.");return false;}
  ctl.auto_scene=*venue;
  return true;
 }
 if(sof_scene_legacy_count(&ctl.content)>=SOF_CONTENT_LEGACY_SCENES){
  feedback("Arrangement slots are full. Choose a saved Auto-Seat venue to update.");return false;
 }
 ctl.auto_scene=(SofScene){0};
 for(unsigned number=1;number<=SOF_CONTENT_LEGACY_SCENES;number++){
  snprintf(ctl.auto_scene.id,sizeof ctl.auto_scene.id,SOF_AUTO_VENUE_KEY "-%u",number);
  if(sof_scene_find(&ctl.content,ctl.auto_scene.id))continue;
  snprintf(ctl.auto_scene.name,sizeof ctl.auto_scene.name,"Auto Banquet %u",number);
  return true;
 }
 return false;
}
bool sof_native_external_request_seat(EmfWorld*w,uint32_t npc,uint32_t chair){
 /* Native F7 and explicit commands use the same captured-target intent as UI
  * seating. Worker/pool APIs stay low-level so recall cannot recurse here. */
 if(!w||!ctl.initialized||ctl.pending>=INTENTS||!npc||!chair)return false;
 SofNativeStatus s=sof_native_status();if(!controls(s))return false;
 SofTargetCandidate target;if(!describe_chair(w,chair,&target))return false;
 Intent*i=&ctl.intents[ctl.pending++];
 *i=(Intent){.action=SOF_UI_SEAT_AT_TARGET,.npc_id=npc,.session=s.session,.target=chair,.expected=target.saved};
 return true;
}
static void start_party(EmfWorld*w,SofNativeStatus s,const char*song,bool directed,uint32_t stage_chair);
static void end_party(EmfWorld*w);
static void open_barrel_wheel(EmfWorld*w,uint32_t player,uint32_t entity,void*user);
static void execute(EmfWorld*w,const Intent*i){
 if(i->action==SOF_ACTION_MUSIC_STOP){music_user_stop();return;}
 SofNativeStatus s=sof_native_status();if(i->session!=s.session||!world_bound(s)){feedback("Command refused: this session/world is not bound to its configured profile.");return;}
 if(i->action==SOF_UI_CHAIR_SOLO){
  if(!s.authorized||ctl.party.active||!near_musician_chair(w,i->target)||!sof_music_song(&ctl.songs,i->key))return;
  SofResidentView roster[SOF_UI_MAX_RESIDENTS];size_t n=sof_native_residents(roster,SOF_UI_MAX_RESIDENTS);
  const SofResidentView*valory=resident(roster,n<SOF_UI_MAX_RESIDENTS?n:SOF_UI_MAX_RESIDENTS,SOF_VALORY_ID);
  SofTargetCandidate seat;
  if(!valory){feedback("Valory is away.");return;}
  if(!describe_chair(w,i->target,&seat)||(seat.owner&&seat.owner!=valory->entity)){feedback("The Musician's Chair is occupied.");return;}
  if(!controls(s)&&!sof_native_arm(true)){feedback("Chair controls could not be enabled.");return;}
  if(ctl.solo_guest.actor!=valory->entity){
   party_sleep_hours(w,&ctl.solo_guest,0,false);
   ctl.solo_guest=(PartyGuest){.npc=SOF_VALORY_ID,.actor=valory->entity};
  }
  party_sleep_hours(w,&ctl.solo_guest,s.day_hour,ctl.ignore_bedtimes);
  SofAssignmentView held;
  if(!music_performer(sof_native_status(),&held)||held.chair!=i->target){
   SofScene solo={.id="music.solo",.assignment_count=1};snprintf(solo.name,sizeof solo.name,"Musician's Chair");
   solo.assignments[0]=(SofSavedAssignment){SOF_VALORY_ID,seat.saved};
   if(!begin_recall(w,&solo,0,0,true)){if(!ctl.solo_playing&&!ctl.solo_pending)party_sleep_hours(w,&ctl.solo_guest,0,false);return;}
  }
  ctl.solo_pending=i->target;ctl.solo_deadline=GetTickCount64()+60000;
  snprintf(ctl.solo_song,sizeof ctl.solo_song,"%s",i->key);
  feedback("Waiting for Valory to take the Musician's Chair.");return;
 }
 if(i->action==SOF_UI_FESTIVAL_SHOW){
  if(!s.authorized||!near_musician_chair(w,i->target)||ctl.party.festival_act||ctl.party.audience.tail)return;
  if(!ctl.api->setting_int||!ctl.api->setting_set||
     ctl.api->setting_int("band_reference","festival_score_version",0)!=2){
   feedback("Enable Living Village - Festival Lights in EMF and restart the game.");return;
  }
  if(!festival_audio_ready()){
   feedback("Festival music is incomplete. Follow the music setup in START HERE.md, then restart the game.");return;
  }
  if(ctl.songs.count==SOF_MUSIC_MAX_SONGS&&ctl.api->setting_int("band_reference","festival_borrowed_stars",0)!=1){
   feedback("Update Living Village - Festival Lights for The Borrowed Stars and restart the game.");return;
  }
  const char*first=ctl.songs.songs[0].id;
  if(!ctl.party.active)start_party(w,s,first,true,i->target);
  if(ctl.party.band_only&&ctl.party.musician_chair==i->target){
   ctl.party.festival_act=1;ctl.party.festival_cued=false;
   ctl.party.audience=(FestivalAudience){.active=true,.seed=(uint32_t)GetTickCount64()^ctl.session^0x23dd8fe7u};
   ctl.party.festival_ready_deadline=GetTickCount64()+20000;
   snprintf(ctl.party.song,sizeof ctl.party.song,"%s",first);
   /* Upgrading Play Band must use the same opening gate as a fresh show. */
   if(ctl.music.active)music_stop();
   ctl.party.attempted_music=ctl.party.owns_music=false;
   ctl.travel.conducting=0;
   feedback("Festival Show: summoning %zu of 5 musicians. Clear the stage and put away the staff.",ctl.party.count);
  }
  return;
 }
 if(i->action==SOF_UI_INVITE_BAND){
  if(s.authorized&&near_musician_chair(w,i->target)&&sof_music_song(&ctl.songs,i->key))start_party(w,s,i->key,true,i->target);
  return;
 }
 if(i->action==SOF_UI_PARTY_START||i->action==SOF_UI_BANQUET){start_party(w,s,i->key,i->action==SOF_UI_PARTY_START,0);return;}
 if(i->action==SOF_UI_PARTY_END){end_party(w);return;}
 if(i->action==SOF_UI_PARTY_FIREWORKS){
  if(controls(s)&&ctl.party.directed&&ctl.party.barrel){
   sof_ui_close();open_barrel_wheel(w,ctl.api->local_player(),ctl.party.barrel,NULL);
  }
  return;
 }
 if(ctl.party.active&&(i->action==SOF_UI_RELEASE_ALL||i->action==SOF_UI_SCENE_RECALL||
    i->action==SOF_UI_AUTO_SEAT||i->action==SOF_UI_SET_ARMED))end_party(w);
 if(i->action==SOF_UI_SEAT_AT_TARGET||i->action==SOF_UI_RELEASE||i->action==SOF_UI_RELEASE_ALL||i->action==SOF_UI_SCENE_RECALL||i->action==SOF_UI_SET_ARMED)cancel_recall();
 if(i->action==SOF_UI_SET_ARMED){
  if(!i->enabled){ctl.routines=false;reset_routine_history();}
  bool ok=sof_native_arm(i->enabled);feedback(ok?(i->enabled?"Controls enabled. Staff list selects; F7 seats until bedtime; F6 releases selected.":"Controls disabled; owned residents released to native routines."):"Controls could not be enabled.");return;
 }
 if(i->action==SOF_UI_SET_RECALL_RANGE){ctl.recall_metres=i->recall_metres;return;}
 if(i->action==SOF_UI_SCENE_RENAME){rename_preset(i->key,i->name);return;}
 if(i->action==SOF_UI_SET_AUTO_GUEST){set_auto_guest(i->npc_id,i->enabled);return;}
 if(!controls(s)){feedback("Enable resident controls first.");return;}
 if(i->action==SOF_UI_WARDROBE_LINK||i->action==SOF_UI_WARDROBE_CLEAR){
  if(ctl.party.active||ctl.travel.deadline||ctl.returning.count){feedback("Change outfits after guests return.");return;}
  lv_action(w,s,i->npc_id,i->action==SOF_UI_WARDROBE_CLEAR);return;
 }
 if(i->action==SOF_UI_GATHERING_BEDTIME){set_gathering_bedtime(i->enabled);return;}
 if(i->action==SOF_UI_MUSIC_REPEAT){ctl.repeat_song=i->enabled;return;}
 if(i->action==SOF_ACTION_MUSIC_START){ctl.party.owns_music=false;ctl.party.attempted_music=true;music_start(w,s,GetTickCount64(),i->key);return;}
 switch(i->action){
 case SOF_UI_SELECT:feedback(sof_native_select(i->npc_id)?"Resident selected.":"Resident selection refused.");break;
 case SOF_UI_SEAT_AT_TARGET:{
  SofTargetCandidate current;uint32_t target=0;
  if(!i->target||!describe_chair(w,i->target,&current)||sof_target_locate(&i->expected,&current,1,&target)!=SOF_TARGET_OK){
   feedback("Chair changed or is unavailable. Aim at it again before seating.");break;
  }
  /* A deliberate one-chair request may replace a verified NPC assignment. */
  SofScene single={0};snprintf(single.name,sizeof single.name,"Selected companion");
  single.assignment_count=1;single.assignments[0]=(SofSavedAssignment){i->npc_id,i->expected};
  begin_recall(w,&single,0,0,true);break;
 }
 case SOF_UI_RELEASE:sof_native_release(i->npc_id);feedback("Selected resident released. Other assignments continue.");break;
 case SOF_UI_RELEASE_ALL:ctl.routines=false;reset_routine_history();sof_native_release_all();feedback("All owned residents released; daily routines off.");break;
 case SOF_UI_AUTO_SEAT:
  if(!ctl.guest_list_valid||(!ctl.guests.all&&!ctl.guests.count)){feedback("Choose guests before using Auto-Seat.");break;}
  if(ctl.auto_pending){feedback("Auto-Seat is still checking this gathering.");break;}
  if(!choose_auto_venue(i->key))break;
  ctl.auto_revision=ctl.content_revision;
  ctl.auto_aim=true;ctl.auto_preview_ready=false;ctl.auto_preview_after=0;
  feedback("Aim down at the floor and press F9 to seat guests for %s.",ctl.auto_scene.name);break;
 case SOF_UI_SCENE_CAPTURE:
  if(ctl.party.festival_act||ctl.party.audience.tail){feedback("End the Festival before saving a layout.");break;}
  capture_scene(w,i->key);break;
 case SOF_UI_SCENE_SAVE_SEAT:
  if(ctl.party.festival_act||ctl.party.audience.tail){feedback("End the Festival before updating a seat.");break;}
  save_resident_seat(w,i->key,i->npc_id);
  if(!ctl.recall.active){
   memset(&ctl.recall_report,0,sizeof ctl.recall_report);
   snprintf(ctl.recall_report.key,sizeof ctl.recall_report.key,"%.47s",i->key);
   snprintf(ctl.recall_report.text,sizeof ctl.recall_report.text,"%.256s",ctl.status);
  }
  break;
 case SOF_UI_SCENE_RECALL:
  if(ctl.auto_pending)feedback("Auto-Seat is still checking this gathering.");
  else recall_scene(w,sof_scene_find(&ctl.content,i->key),0,0);
  break;
 case SOF_UI_SET_SCHEDULES:
  if(i->enabled&&!ctl.content.schedule_count){feedback("No daily schedule configured yet. Saved arrangements can be recalled manually.");break;}
  ctl.routines=i->enabled;ctl.content.schedule_enabled=i->enabled;reset_routine_history();feedback(i->enabled?"Daily schedules enabled for this session. Native bedtime takes priority.":"Daily schedules paused. Current seats remain until released or bedtime.");break;
 default:feedback("That feature is not included in this candidate.");break;
 }
}
static void capture_ui_target(EmfWorld*w){SofTargetView target;memset(&ctl.ui_target,0,sizeof ctl.ui_target);if(sof_native_target_at_cursor(&target))describe_chair(w,target.entity,&ctl.ui_target);}
static void menu_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 (void)argc;(void)argv;(void)user;
 /* Actual opening is deferred into the native callback where cursor reads are valid. */
 SofUiRequest q={.action=SOF_UI_ACTION_MENU};ctl.api->command_reply(dispatch(w,&q,NULL)?"Management panel queued.":"Management panel unavailable.");
}
static void scene_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 if(argc!=2){ctl.api->command_reply("Usage: %s <arrangement-key>",argv[0]);return;}
 SofUiRequest q={.action=(SofUiAction)(uintptr_t)user,.key=argv[1]};bool ok=dispatch(w,&q,NULL);ctl.api->command_reply(ok?"Arrangement command queued.":"Command queue full or no session.");
}
static void preset_rename_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 (void)user;
 char key[48],name[SOF_UI_PRESET_NAME_BYTES];
 if(argc<3||snprintf(key,sizeof key,"preset-%s",argv[1])>=(int)sizeof key||!sof_preset_number(key)){
  ctl.api->command_reply("Usage: sof.preset.rename <1-10> <name>");return;
 }
 size_t used=0;
 for(int i=2;i<argc;i++){
  int length=snprintf(name+used,sizeof name-used,"%s%s",i==2?"":" ",argv[i]);
  if(length<0||(size_t)length>=sizeof name-used){ctl.api->command_reply("Preset names must fit in 63 bytes.");return;}
  used+=(size_t)length;
 }
 SofUiRequest q={.action=SOF_UI_SCENE_RENAME,.key=key,.name=name};
 bool ok=dispatch(w,&q,NULL);ctl.api->command_reply(ok?"Preset rename queued.":"Use a valid preset name in a configured world.");
}
/* This checkpoint is separate from the arrangements file. Publishing a complete
 * file without replacement prevents a second capture from losing the origin. */
static DWORD write_profile_bytes(const wchar_t*path,const char*json,size_t bytes,bool replace){
 wchar_t tmp[SOF_WORLD_PATH];
 int n=swprintf(tmp,SOF_WORLD_PATH,L"%ls.tmp.%lu.%llu",path,(unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64());
 if(n<0||(size_t)n>=SOF_WORLD_PATH)return ERROR_INVALID_NAME;
 HANDLE file=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
 if(file==INVALID_HANDLE_VALUE)return GetLastError();
 DWORD written=0,error=ERROR_SUCCESS;
 if(!WriteFile(file,json,(DWORD)bytes,&written,NULL))error=GetLastError();
 else if(written!=bytes)error=ERROR_WRITE_FAULT;
 else if(!FlushFileBuffers(file))error=GetLastError();
 if(!CloseHandle(file)&&!error)error=GetLastError();
 if(!error&&!MoveFileExW(tmp,path,MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0)))error=GetLastError();
 if(error)DeleteFileW(tmp);
 return error;
}
static bool bedtime_path(wchar_t path[SOF_WORLD_PATH]){
 int n=swprintf(path,SOF_WORLD_PATH,L"%ls.gathering-bedtime-%hs.txt",ctl.world.content_file_w,ctl.world.identity);
 return ctl.world.content_file_w[0]&&n>0&&(size_t)n<SOF_WORLD_PATH;
}
static void load_gathering_bedtime(void){
 wchar_t path[SOF_WORLD_PATH];char bytes[2];DWORD count;
 ctl.ignore_bedtimes=false;
 if(bedtime_path(path)){
  HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if(f!=INVALID_HANDLE_VALUE){
   ctl.ignore_bedtimes=ReadFile(f,bytes,sizeof bytes,&count,NULL)&&count==1&&bytes[0]=='1';
   CloseHandle(f);
  }else if(GetLastError()==ERROR_FILE_NOT_FOUND)ctl.ignore_bedtimes=true;
 }
 sof_native_gathering_bedtime(ctl.ignore_bedtimes);
}
static void set_gathering_bedtime(bool ignore){
 wchar_t path[SOF_WORLD_PATH];
 if(!header_bound()||!bedtime_path(path)||write_profile_bytes(path,ignore?"1":"0",1,true)!=ERROR_SUCCESS){
  feedback("Could not save this world's bedtime setting.");return;
 }
 ctl.ignore_bedtimes=ignore;sof_native_gathering_bedtime(ignore);
 feedback(ignore?"Invited guests can wake and stay up during gatherings.":"Guests follow normal bedtimes.");
}
static bool auto_guest_path(wchar_t path[SOF_WORLD_PATH]){
 int n=swprintf(path,SOF_WORLD_PATH,L"%ls.auto-guests-%hs.json",ctl.world.content_file_w,ctl.world.identity);
 return ctl.world.content_file_w[0]&&n>0&&(size_t)n<SOF_WORLD_PATH;
}
static bool auto_guest_included(uint32_t npc){
 if(!ctl.guest_list_valid)return false;
 if(ctl.guests.all)return true;
 for(size_t i=0;i<ctl.guests.count;i++)if(ctl.guests.ids[i]==npc)return true;
 return false;
}
static void load_auto_guests(void){
 ctl.guests=(SofAutoGuests){0};ctl.guest_list_valid=false;
 wchar_t path[SOF_WORLD_PATH];if(!auto_guest_path(path))return;
 HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE){
  if(GetLastError()==ERROR_FILE_NOT_FOUND){ctl.guests.all=true;ctl.guest_list_valid=true;}
  return;
 }
 char json[1024];DWORD n=0;bool read=ReadFile(f,json,sizeof json,&n,NULL)!=0;CloseHandle(f);
 if(read)ctl.guest_list_valid=sof_auto_guests_parse(&ctl.guests,json,n);
}
static void set_auto_guest(uint32_t npc,bool included){
 if(!header_bound()){feedback("The selected world could not be verified.");return;}
 SofAutoGuests next={.all=included};
 if(npc){
  if(!ctl.guest_list_valid){feedback("Choose Select all or Clear all to replace the unreadable guest list.");return;}
  size_t roster=sof_native_resident_count(),index=0;
  while(index<roster&&sof_native_resident_id(index)!=npc)index++;
  if(index==roster){feedback("That resident is unavailable in the guest roster.");return;}
  if(auto_guest_included(npc)==included)return;
  next=ctl.guests;
  if(next.all){
   if(roster>SOF_MAX_AUTO_GUESTS){feedback("The guest roster is larger than this feature supports.");return;}
   next=(SofAutoGuests){0};
   for(size_t i=0;i<roster;i++){uint32_t id=sof_native_resident_id(i);if(id!=npc)next.ids[next.count++]=id;}
  }else if(included){
   if(next.count>=SOF_MAX_AUTO_GUESTS){feedback("The guest list is full.");return;}
   next.ids[next.count++]=npc;
  }else for(size_t i=0;i<next.count;i++)if(next.ids[i]==npc){
   memmove(&next.ids[i],&next.ids[i+1],(--next.count-i)*sizeof next.ids[0]);break;
  }
 }
 wchar_t path[SOF_WORLD_PATH];if(!auto_guest_path(path)){feedback("The guest list path is unavailable.");return;}
 char json[1024];size_t used=(size_t)snprintf(json,sizeof json,"{\"version\":1,\"all\":%s,\"ids\":[",next.all?"true":"false");
 for(size_t i=0;i<next.count;i++)used+=(size_t)snprintf(json+used,sizeof json-used,"%s%u",i?",":"",next.ids[i]);
 memcpy(json+used,"]}\n",3);used+=3;
 if(write_profile_bytes(path,json,used,true)!=ERROR_SUCCESS){feedback("The guest list could not be saved. The previous selection remains active.");return;}
 ctl.guests=next;ctl.guest_list_valid=true;
 feedback("Auto-Seat guest list saved.");
}
enum { AUTO_SEAT_RADIUS=6 };
static bool in_banquet_area(const SofTargetCandidate*c,SofPoint center){
 double dx=c->saved.position[0]-center.x,dz=c->saved.position[2]-center.z;
 return c->available&&fabs(c->saved.position[1]-center.y)<=1.25&&dx*dx+dz*dz<=AUTO_SEAT_RADIUS*AUTO_SEAT_RADIUS;
}
static bool chair_before(const SofTargetCandidate*a,const SofTargetCandidate*b,SofPoint center){
 if(!b)return true;
 SofPoint pa={a->saved.position[0],a->saved.position[1],a->saved.position[2]};
 SofPoint pb={b->saved.position[0],b->saved.position[1],b->saved.position[2]};
 double da=sof_distance_squared(pa,center),db=sof_distance_squared(pb,center);
 if(da!=db)return da<db;
 if(pa.x!=pb.x)return pa.x<pb.x;
 if(pa.z!=pb.z)return pa.z<pb.z;
 if(pa.y!=pb.y)return pa.y<pb.y;
 return strcmp(a->saved.fingerprint,b->saved.fingerprint)<0;
}
static bool plan_auto_seats(EmfWorld*w,SofPoint center,const SofScene*destination,SofScene*scene,size_t*usable,bool overnight){
 *scene=(SofScene){0};
 if(destination){
  snprintf(scene->id,sizeof scene->id,"%s",destination->id);
  snprintf(scene->name,sizeof scene->name,"%s",destination->name);
 }
 *usable=0;
 ChairScan chairs;if(!chairs_near_player(w,&chairs,gathering_range()))return false;
 bool eligible[NEAR_CHAIRS]={0};
 for(size_t i=0;i<chairs.count;i++)if(in_banquet_area(&chairs.rows[i],center)){
  uint32_t entity=0;
  eligible[i]=sof_target_locate(&chairs.rows[i].saved,chairs.rows,chairs.count,&entity)==SOF_TARGET_OK&&entity==chairs.rows[i].entity;
 }
 SofResidentView r[SOF_UI_MAX_RESIDENTS];size_t nr=sof_native_residents(r,SOF_UI_MAX_RESIDENTS);
 if(nr>SOF_UI_MAX_RESIDENTS)nr=SOF_UI_MAX_RESIDENTS;
 SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);
 if(na>SOF_MAX_ASSIGNMENTS)na=SOF_MAX_ASSIGNMENTS;
 bool free_chairs[NEAR_CHAIRS]={0};
 for(size_t i=0;i<chairs.count;i++)if(eligible[i]&&!chairs.rows[i].owner){
  bool reserved=false;
  for(size_t j=0;j<na;j++)if(a[j].chair==chairs.rows[i].entity&&live_status(a[j].status)){reserved=true;break;}
  if(!reserved){free_chairs[i]=true;(*usable)++;}
 }
 double hour=sof_native_status().day_hour;
 const SofScene*previous=destination?sof_scene_find(&ctl.content,destination->id):NULL;
 uint32_t free_npcs[SOF_UI_MAX_RESIDENTS];size_t free_count=0;
 for(size_t i=0;i<nr&&scene->assignment_count<SOF_SCENE_ASSIGNMENTS;i++){
  if(!r[i].spawned||!auto_guest_included(r[i].npc_id)||(!overnight&&sof_sleep_window(hour,r[i].sleep_hour,r[i].wake_hour)))continue;
  const SofAssignmentView*held=assignment(a,na,r[i].npc_id);
  if(held){
   if(held->status==SOF_STATUS_HOLDING)for(size_t j=0;j<chairs.count;j++){
    if(eligible[j]&&chairs.rows[j].entity==held->chair&&sof_native_is_seated_in_chair(r[i].npc_id,held->chair)){
     scene->assignments[scene->assignment_count++]=(SofSavedAssignment){r[i].npc_id,chairs.rows[j].saved};eligible[j]=false;(*usable)++;break;
    }
   }
   continue;
  }
  uint32_t former=0;
  if(previous)for(size_t j=0;j<previous->assignment_count;j++)if(previous->assignments[j].npc_id==r[i].npc_id){
   if(sof_target_locate(&previous->assignments[j].target,chairs.rows,chairs.count,&former)!=SOF_TARGET_OK)former=0;
   break;
  }
  if(former)for(size_t j=0;j<chairs.count;j++)if(free_chairs[j]&&chairs.rows[j].entity==former){
   scene->assignments[scene->assignment_count++]=(SofSavedAssignment){r[i].npc_id,chairs.rows[j].saved};free_chairs[j]=false;break;
  }
  if(scene->assignment_count&&scene->assignments[scene->assignment_count-1].npc_id==r[i].npc_id)continue;
  size_t j=free_count;
  while(j&&free_npcs[j-1]>r[i].npc_id){free_npcs[j]=free_npcs[j-1];j--;}
  free_npcs[j]=r[i].npc_id;free_count++;
 }
 for(size_t i=0;i<free_count&&scene->assignment_count<SOF_SCENE_ASSIGNMENTS;i++){
  size_t best=chairs.count;
  for(size_t j=0;j<chairs.count;j++)if(free_chairs[j]&&
     chair_before(&chairs.rows[j],best==chairs.count?NULL:&chairs.rows[best],center))best=j;
  if(best==chairs.count)break;
  scene->assignments[scene->assignment_count++]=(SofSavedAssignment){free_npcs[i],chairs.rows[best].saved};free_chairs[best]=false;
 }
 return true;
}
static void return_social_clock(EmfWorld*w,PartyGuest*g){
 if(!g->early_check)return;
 const uint8_t*t=read_component(w,SOF_NPC_TEMPLATE_HASH,g->actor,SOF_NPC_TEMPLATE_SIZE,true);
 uint32_t npc=0;if(t)memcpy(&npc,t,4);
 if(npc==g->npc){
  uint8_t*b=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
  int64_t current=0;if(b)memcpy(&current,b+32,8);
  if(b&&current==g->early_check)memcpy(b+32,&g->prior_check,8);
 }
 g->early_check=0;
}
/* Prop_Explosive_Barrel01 and its server SpawnEntityOnDestroy.spawnEntity on build 1317040. */
static const uint8_t red_barrel[]={0xd4,0x79,0x53,0xe9,0xa5,0x82,0xee,0x47,0x8a,0x95,0xa5,0x2f,0xda,0xc8,0xf2,0xa0};
static const uint8_t barrel_destroy_effect[]={0x37,0x54,0x50,0x4e,0xc0,0xb9,0xe8,0x49,0x94,0x50,0x4c,0x7b,0x10,0xd6,0x04,0xc1};
static bool own_barrel(EmfWorld*w,uint32_t id){
 if(!id)return false;
 const uint8_t*on_destroy=read_component(w,0x84b628aeu,id,20,false);
 return on_destroy&&!memcmp(on_destroy,barrel_destroy_effect,16)&&read_component(w,1105623274u,id,1,false);
}
static void remove_barrel(EmfWorld*w){
 VillageParty*p=&ctl.party;
 if(own_barrel(w,p->barrel)){
  if(p->offered&&ctl.api->offer_remove)ctl.api->offer_remove(w,p->barrel);
  if(ctl.api->destroy)ctl.api->destroy(w,p->barrel);
  if(ctl.api->log)ctl.api->log("resident_controls","Party barrel removed id=%u",p->barrel);
 }
 p->barrel=0;p->offered=false;
}
/* 1317040 ActiveNpcState.sleepSetup holds two FloatRanges. Sleep exit
 * can happen entirely between controller samples. Require both clocks to
 * have been rolled by a floor performer, within its own authored bounds. */
static bool stage_schedule_roll(const uint8_t*t,const PartyGuest*g,const float hours[2]){
 if(!ctl.party.festival_act||!g->actor||g->npc==SOF_VALORY_ID||!band_seat(g->npc))return false;
 float ranges[4];memcpy(ranges,t+0xa8,sizeof ranges);
 for(unsigned i=0;i<2;i++){
  float low=ranges[2*i],high=ranges[2*i+1];
  if(!(low>=0&&low<high&&high<=24&&hours[i]>=low&&hours[i]<=high&&hours[i]<24)||
     hours[i]==g->normal_hours[i]||hours[i]==g->lent_hours[i])return false;
 }
 return ranges[0]>ranges[3];
}
/* NpcCommon is per-actor, server-only and do_not_save on 1317040.
 * During the resident's normal sleep window, lend it the opposite window so
 * the native worker itself can finish sleeping and choose its next activity. */
static void party_sleep_schedule(EmfWorld*w,PartyGuest*g,double hour,bool overnight,bool on_stage){
 if(g->hours_superseded||(!overnight&&!g->hours_changed))return;
 const uint8_t*t=read_component(w,SOF_NPC_TEMPLATE_HASH,g->actor,SOF_NPC_TEMPLATE_SIZE,true);
 uint32_t npc=0;if(t)memcpy(&npc,t,sizeof npc);
 if(!npc||npc!=g->npc)return;
 uint8_t*c=read_component(w,SOF_NPC_COMMON_HASH,g->actor,SOF_NPC_COMMON_SIZE,false);
 if(!c)return;
 float current[2];memcpy(current,c+80,sizeof current);
 bool festival=ctl.api->teleport&&ctl.party.band_only;
 if(g->hours_changed&&memcmp(current,g->lent_hours,sizeof current)){
  g->hours_changed=false;
  bool observed=g->forecast_wake&&current[0]>=18&&current[0]<24&&current[1]>=3&&current[1]<=11;
  if(!festival||!overnight||(!observed&&!stage_schedule_roll(t,g,current))){
   g->hours_superseded=true;return;
  }
  if(ctl.api->log)ctl.api->log("resident_controls","Festival wake schedule npc=%u actor=%u hours=%.2f/%.2f",npc,g->actor,current[0],current[1]);
 }
 if(festival&&overnight){
  const uint8_t*d=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
  g->forecast_wake=d&&d[0]==8;
 }
 const float*normal=g->hours_changed?g->normal_hours:current;
 bool valid=hour>=0&&hour<24&&normal[0]>=0&&normal[0]<24&&normal[1]>=0&&normal[1]<24&&normal[0]!=normal[1];
 /* A clock jump can queue a bed path before the next audience sample.
  * Only a verified stationary spectator borrows the window ahead of dusk. */
 bool adjust=overnight&&valid&&((festival&&on_stage)||sof_sleep_window(hour,normal[0],normal[1]));
 if(adjust==g->hours_changed)return;
 if(adjust){
  memcpy(g->normal_hours,current,sizeof current);
  /* The stock overnight check can still send a reversed schedule to
   * bed. Keep sleep later than the current hour and wake at midnight. */
  g->lent_hours[0]=festival?23.999998f:current[1];
  g->lent_hours[1]=festival?0.f:current[0];
  memcpy(c+80,g->lent_hours,sizeof current);
 }else memcpy(c+80,g->normal_hours,sizeof current);
 g->hours_changed=adjust;
 if(ctl.api->log)ctl.api->log("resident_controls","Gather bedtime npc=%u actor=%u %s hours=%.2f/%.2f",npc,g->actor,adjust?"deferred":"restored",g->normal_hours[0],g->normal_hours[1]);
}
static void party_sleep_hours(EmfWorld*w,PartyGuest*g,double hour,bool overnight){
 party_sleep_schedule(w,g,hour,overnight,false);
}
static void audience_end(EmfWorld*w);
static FestivalTrip*travel_register(EmfWorld*,const PartyGuest*,bool);
static void travel_end(EmfWorld*);
static bool travel_ready(EmfWorld*,FestivalTrip*,const SofResidentView*,uint64_t,bool,bool);
static void end_party(EmfWorld*w){
 if(!ctl.party.active)return;
 stop_festival_score();
 travel_end(w);
 audience_end(w);
 stop_band(w);
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++)if(floor_marks[i].entity)floor_marks[i].retiring=true;
 if(ctl.recall.active&&!strcmp(ctl.recall.scene.id,"party.here"))cancel_recall();
 SofAssignmentView live[SOF_MAX_ASSIGNMENTS];
 size_t count=sof_native_assignments(live,SOF_MAX_ASSIGNMENTS);
 if(count>SOF_MAX_ASSIGNMENTS)count=SOF_MAX_ASSIGNMENTS;
 for(size_t i=0;i<ctl.party.count;i++){
  PartyGuest*g=&ctl.party.guests[i];
  party_sleep_hours(w,g,0,false);
  return_social_clock(w,g);
  if(g->path&&ctl.api->path_cancel)ctl.api->path_cancel(g->path);
  const SofAssignmentView*a=assignment(live,count,g->npc);
  if(g->move&&ctl.api->villager_move_cancel)ctl.api->villager_move_cancel(g->move);
  if(g->recruited&&a&&a->origin_tag==g->origin&&a->chair==g->chair)sof_native_release(g->npc);
 }
 if(ctl.party.site_query&&ctl.api->path_cancel)ctl.api->path_cancel(ctl.party.site_query);
 remove_barrel(w);
 if(ctl.party.owns_music)music_stop();
 memset(&ctl.party,0,sizeof ctl.party);
 feedback(ctl.travel.deadline?"Show ended. Guests are heading home.":"The party has ended.");
}

static uint32_t party_random(void);
static bool band_has_room(EmfWorld*w,uint32_t chair,bool overnight,double hour);
static bool musician_in_range(EmfWorld*w,const SofResidentView*r,SofPoint center,double range){
 if(sof_distance_squared(center,(SofPoint){r->x,r->y,r->z})<=range*range)return true;
 const uint8_t*t=read_component(w,SOF_NPC_TEMPLATE_HASH,r->entity,SOF_NPC_TEMPLATE_SIZE,true);
 uint32_t npc=0;if(t)memcpy(&npc,t,sizeof npc);
 if(npc!=r->npc_id)return false;
 const void*saved=read_component(w,SOF_NPC_SAVED_HASH,r->entity,SOF_NPC_SAVED_SIZE,false);
 if(!saved)return false;
 float home[3];memcpy(home,saved,sizeof home);
 return sof_distance_squared(center,(SofPoint){home[0],home[1],home[2]})<=range*range;
}
static void start_party(EmfWorld*w,SofNativeStatus s,const char*song,bool directed,uint32_t stage_chair){
 if(ctl.party.active)return;
 if(ctl.auto_aim||ctl.auto_pending||ctl.recall.active){feedback("Finish the current gathering first.");return;}
 if(!stage_chair&&(!ctl.guest_list_valid||(!ctl.guests.all&&!ctl.guests.count))){feedback("Choose party participants first.");return;}
 const void*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.api->local_player(),SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!t){feedback("Your position is unavailable.");return;}
 int64_t pos[3];memcpy(pos,t,sizeof pos);SofPoint center=fixed_position(pos);
 SofScene scene={0};size_t usable=0;
 bool overnight=directed&&ctl.ignore_bedtimes;
 if(stage_chair){
  SofTargetCandidate seat;
  if(!describe_chair(w,stage_chair,&seat))return;
  center=(SofPoint){seat.saved.position[0],seat.saved.position[1],seat.saved.position[2]};
  if(!band_has_room(w,stage_chair,overnight,s.day_hour)){
   feedback("Not enough room for the band. Clear the floor spots around the Musician's Chair.");return;
  }
  scene.assignment_count=1;scene.assignments[0]=(SofSavedAssignment){SOF_VALORY_ID,seat.saved};
 }else if(!plan_auto_seats(w,center,NULL,&scene,&usable,overnight)||!scene.assignment_count){
  feedback("Stand within six metres of free chairs with eligible guests available.");return;
 }
 if((ctl.travel.deadline&&!stage_chair)||(stage_chair&&!travel_restart())){
  feedback("A guest is still in transit. Try again in a moment.");return;
 }
 if(!controls(s)&&(!s.authorized||!sof_native_arm(true))){feedback("Party controls are unavailable in this world.");return;}
 snprintf(scene.id,sizeof scene.id,"party.here");
 snprintf(scene.name,sizeof scene.name,"Village party");
 uint64_t now=GetTickCount64();
 ctl.solo_pending=ctl.solo_playing=0;
 ctl.party=(VillageParty){.active=true,.center=center,.random=(uint32_t)(now^s.session)^0x734f91bdu};
 snprintf(ctl.party.song,sizeof ctl.party.song,"%s",song?song:"");
 snprintf(ctl.party.status,sizeof ctl.party.status,"Gathering %zu guests at nearby chairs.",scene.assignment_count);
 if(directed){
  VillageParty*p=&ctl.party;p->directed=true;p->venue=scene;p->band_only=stage_chair!=0;p->musician_chair=stage_chair?stage_chair:find_musician_chair(w);p->intensity=BARREL_CONFETTI;p->next_cue=now+30000;
  /* The same-floor aim used by Auto-Seat, bounded to the party the player started. */
  SofPoint aim;if(sof_native_aim_floor(&aim)&&sof_distance_squared(aim,center)>=4&&sof_distance_squared(aim,center)<=49)p->station=aim;
  else{
   float rotation[4];memcpy(rotation,(const uint8_t*)t+24,sizeof rotation);
   double dx=2*(rotation[0]*rotation[2]+rotation[1]*rotation[3]),dz=1-2*(rotation[0]*rotation[0]+rotation[1]*rotation[1]);
   double length=hypot(dx,dz);if(!isfinite(length)||length<.1){dx=0;dz=1;length=1;}
   p->station=(SofPoint){center.x+4*dx/length,center.y,center.z+4*dz/length};
  }
  SofResidentView roster[SOF_UI_MAX_RESIDENTS];size_t n=sof_native_residents(roster,SOF_UI_MAX_RESIDENTS);
  for(size_t i=0;i<n&&i<SOF_UI_MAX_RESIDENTS&&p->count<SOF_SCENE_ASSIGNMENTS;i++){
   const SofResidentView*r=&roster[i];
   if(!r->spawned||(stage_chair?!band_seat(r->npc_id):!auto_guest_included(r->npc_id))||(!overnight&&sof_sleep_window(s.day_hour,r->sleep_hour,r->wake_hour)))continue;
   /* The chair invites the named cast across the loaded world. The range
    * still limits ordinary gatherings and chair searches. */
   if(!r->entity||(!stage_chair&&sof_distance_squared(center,(SofPoint){r->x,r->y,r->z})>pow(gathering_range(),2)))continue;
   PartyGuest*g=&p->guests[p->count++];
   *g=(PartyGuest){.npc=r->npc_id,.actor=r->entity,.due=now+party_random()%2500};
   if(stage_chair)travel_register(w,g,false);
   if(overnight)party_sleep_hours(w,g,s.day_hour,true);
  }
  if(stage_chair){
   bool lead=false;for(size_t i=0;i<p->count;i++)if(p->guests[i].npc==SOF_VALORY_ID)lead=true;
   if(!lead){end_party(w);feedback(overnight?"Valory is unavailable in this world.":"Check Valory's availability and the guest bedtime setting.");return;}
   p->festival_ready_deadline=now+20000;p->festival_retry=now+3500;
   SofAssignmentView held;
   if(!music_performer(sof_native_status(),&held)||held.chair!=stage_chair){
    ctl.stage_blocker=0;
    if(!recall_scene(w,&scene,0,0)){
     const char*reason=ctl.recall_report.count?ctl.recall_report.rows[0].reason:NULL;
     end_party(w);
     if(ctl.stage_blocker)feedback("%s has the Musician's Chair. Free it for Valory and start again.",sof_native_resident_name(ctl.stage_blocker));
     else feedback("Valory needs the Musician's Chair. %s",reason?reason:"Check her seat assignment.");
     return;
    }
   }
   feedback("Invited %zu of 5 musicians. Put away building tools and leave the stage clear.",p->count);return;
  }
  if(p->count){feedback("Party started with %zu guests.",p->count);return;}
 }
 if(directed||!recall_scene(w,&scene,0,0)){
  memset(&ctl.party,0,sizeof ctl.party);
  if(!s.armed)sof_native_arm(false);
 }
}

/* Native, short-lived placement items. The byte order matches the game's Windows GUID layout. */
static const uint8_t party_props[][16]={
 {0x60,0xca,0xd1,0xe0,0xed,0x11,0x4e,0x4a,0x9b,0x42,0x18,0xf0,0x28,0xae,0x0f,0xa4}, /* blue firework */
 {0xf7,0x5f,0x10,0xd7,0x9f,0x66,0x14,0x45,0x91,0x01,0xc8,0xb9,0x9a,0x9f,0x27,0xfc}, /* green firework */
 {0x56,0x7d,0xd1,0x7e,0x2f,0x01,0xd9,0x43,0xa3,0xfb,0xe2,0xb2,0x95,0x4e,0x8b,0x98}, /* blue confetti */
 {0xcc,0x32,0xe6,0x08,0xcc,0x60,0xd3,0x42,0x8c,0x4d,0xc0,0x6f,0x66,0x30,0x0f,0x77}  /* red confetti */
};
static uint32_t party_random(void){
 ctl.party.random=ctl.party.random*1664525u+1013904223u;
 return ctl.party.random>>8;
}
/* The retained build's reflected DynamicActiveNpcState and DynamicNpcSocializing.
 * Observe both ends of an encounter; a reservation or a greeting alone is ambiguous. */
typedef struct {uint8_t state,decision,phase;uint32_t target;} PartyObservation;
static PartyObservation observe_party_actor(EmfWorld*w,uint32_t actor){
 PartyObservation o={0};
 const uint8_t*b=read_component(w,SOF_NPC_DYNAMIC_HASH,actor,SOF_NPC_DYNAMIC_SIZE,false);
 if(b){o.state=b[0];o.decision=b[2];o.phase=b[12];memcpy(&o.target,b+8,4);}
 return o;
}
static bool conversation_member(const uint8_t*group,uint32_t actor){
 for(unsigned i=0;i<8;i++){uint32_t slot;memcpy(&slot,group+40+i*16,4);if(slot==actor)return true;}
 return false;
}
static uint32_t party_partner(EmfWorld*w,size_t index,const PartyObservation observations[]){
 VillageParty*p=&ctl.party;PartyObservation o=observations[index];
 if(o.state!=11||!o.target)return 0;
 const uint8_t*group=read_component(w,0x6f47ade9u,o.target,168,false);
 if(!group||!conversation_member(group,p->guests[index].actor))return 0;
 for(size_t j=0;j<p->count;j++)
  if(j!=index&&observations[j].state==11&&observations[j].target==o.target&&conversation_member(group,p->guests[j].actor))return p->guests[j].npc;
 return 0;
}
static bool party_available(PartyObservation o){return (o.state==3||o.state==7)&&o.decision!=4;}
/* The native direct-seat invitation also accepts AvoidBuildingCursor (14).
 * A player can keep the staff equipped while inviting musicians. */
static bool can_route_guest(PartyObservation o,bool stage){
 return !o.target&&(party_available(o)||o.state==13||(stage&&o.state==14));
}
static bool party_on_floor(const SofResidentView*r,SofPoint center,double radius){
 double dx=r->x-center.x,dz=r->z-center.z;
 return fabs(r->y-center.y)<=1.6&&dx*dx+dz*dz<=radius*radius;
}
static int floor_part(uint32_t npc){
 for(unsigned slot=1;slot<SOF_BAND_COUNT;slot++)if(band_member(slot)==npc)return (int)slot-1;
 return -1;
}
static bool chair_floor_spot(EmfWorld*w,uint32_t chair,uint32_t npc,SofPoint*out,float*yaw){
 int index=floor_part(npc);if(index<0)return false;
 const FloorPart*part=&floor_parts[index];
 if(!chair||!musician_marker(w,chair))return false;
 const uint8_t*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,chair,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!t)return false;
 int64_t xyz[3];float q[4];memcpy(xyz,t,sizeof xyz);memcpy(q,t+24,sizeof q);
 double dx=1-2*(q[1]*q[1]+q[2]*q[2]),dz=2*(q[0]*q[2]-q[3]*q[1]);
 double len=hypot(dx,dz);if(!isfinite(len)||len<.5)return false;
 *out=fixed_position(xyz);
 out->x+=(part->across*dx-part->forward*dz)/len;
 out->z+=(part->across*dz+part->forward*dx)/len;
 /* Face a listener six metres in front of the chair, including when it is rotated. */
 if(yaw)*yaw=(float)((atan2(-dz,dx)+atan2(-part->across,6.0-part->forward))*180.0/acos(-1.0));
 return true;
}
static bool musician_spot(EmfWorld*w,uint32_t npc,SofPoint*out,float*yaw){
 return chair_floor_spot(w,ctl.party.musician_chair,npc,out,yaw);
}
static bool band_has_room(EmfWorld*w,uint32_t chair,bool overnight,double hour){
 if(!ctl.api->block_at)return true;
 SofResidentView roster[SOF_UI_MAX_RESIDENTS];
 size_t count=sof_native_residents(roster,SOF_UI_MAX_RESIDENTS);
 /* Include distant performers in the same clearance check. */
 /* Check body clearance before touching a chair assignment. The route callback
    separately checks reachable ground before creating an actual floor mark. */
 static const float footprint[][2]={{0,0},{-.32f,-.32f},{-.32f,.32f},{.32f,-.32f},{.32f,.32f}};
 static const float heights[]={.45f,.95f,1.45f};
 for(size_t i=0;i<count&&i<SOF_UI_MAX_RESIDENTS;i++){
  const SofResidentView*r=&roster[i];
  if(!r->spawned||floor_part(r->npc_id)<0||(!overnight&&sof_sleep_window(hour,r->sleep_hour,r->wake_hour)))continue;
  if(!r->entity)continue;
  SofPoint spot;
  if(!chair_floor_spot(w,chair,r->npc_id,&spot,NULL))return false;
  for(size_t j=0;j<sizeof footprint/sizeof footprint[0];j++){
   for(size_t k=0;k<sizeof heights/sizeof heights[0];k++){
    EmfBlockInfo block={.size=sizeof block};
    if(ctl.api->block_at(w,(float)spot.x+footprint[j][0],(float)spot.y+heights[k],(float)spot.z+footprint[j][1],&block)
       &&(block.kind==EMF_BLOCK_BUILDING||block.kind==EMF_BLOCK_TERRAIN))return false;
   }
  }
 }
 return true;
}
static bool owned_floor_mark(EmfWorld*w,const FloorMark*m){
 const void*stamp=m->entity?read_component(w,1480156067u,m->entity,8,false):NULL;
 return stamp&&m->stamp>0&&!memcmp(stamp,&m->stamp,8);
}
static void retire_floor_marks(EmfWorld*w){
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++){
  FloorMark*m=&floor_marks[i];if(!m->retiring)continue;
  if(owned_floor_mark(w,m)){
   const uint8_t*d=read_component(w,SOF_CHAIR_DYNAMIC_HASH,m->entity,SOF_CHAIR_DYNAMIC_SIZE,false);
   if(d&&band_u32(d,24))continue;
   SofAssignmentView rows[SOF_MAX_ASSIGNMENTS];size_t n=sof_native_assignments(rows,SOF_MAX_ASSIGNMENTS);
   const SofAssignmentView*a=assignment(rows,n>SOF_MAX_ASSIGNMENTS?SOF_MAX_ASSIGNMENTS:n,band_member(i+1));
   if(a&&a->chair==m->entity)continue;
   if(!ctl.api->destroy(w,m->entity))continue;
   if(ctl.api->log)ctl.api->log("resident_controls","Released floor mark %u",m->entity);
  }
  *m=(FloorMark){0};
 }
}
static void seat_floor_performer(EmfWorld*w,PartyGuest*g,const EmfPathPoint*point,float yaw){
 static const uint8_t guid[]={0xd6,4,0x7c,3,0xf8,0x6e,0x97,0x4e,0x95,0xb9,0x64,0xe0,0x5e,0x23,0x6a,0x31};
 int index=floor_part(g->npc);
 if(index<0||ctl.api->size<offsetof(EmfApi,spawn_facing)+sizeof ctl.api->spawn_facing||
    !ctl.api->spawn_facing||!ctl.api->destroy||!ctl.api->ecs_time_ns)return;
 FloorMark*m=&floor_marks[index];if(m->retiring)return;
 if(!owned_floor_mark(w,m)){
  int64_t stamp=ctl.api->ecs_time_ns(w);if(stamp<=0)return;
  EmfComponentInit init={1480156067u,sizeof stamp,&stamp};
  uint32_t id=ctl.api->spawn_facing(w,guid,point->x,point->y,point->z,yaw,&init,1);
  if(!id)return;
  *m=(FloorMark){.entity=id,.stamp=stamp};
 }
 if(ctl.party.band_only){
  if(!sof_native_stage_seat(g->npc,g->actor,m->entity,(uint64_t)m->stamp,gathering_range()))return;
 }else if(!sof_native_seat_tagged(g->npc,m->entity,(uint64_t)m->stamp,gathering_range()))return;
 g->chair=m->entity;g->origin=(uint64_t)m->stamp;g->recruited=true;
 FestivalTrip*trip=travel_find(g);if(trip)trip->away=true;
 sof_native_mark_gathering(g->npc,g->chair,g->origin,g->hours_changed);
 if(ctl.api->log)ctl.api->log("resident_controls","Floor invitation npc=%u mark=%u",g->npc,m->entity);
}
static bool party_actor_free(EmfWorld*w,PartyGuest*g){
 const uint8_t*t=read_component(w,SOF_NPC_TEMPLATE_HASH,g->actor,SOF_NPC_TEMPLATE_SIZE,true);uint32_t npc=0;
 if(t)memcpy(&npc,t,4);if(npc!=g->npc)return false;
 SofAssignmentView rows[SOF_MAX_ASSIGNMENTS];size_t n=sof_native_assignments(rows,SOF_MAX_ASSIGNMENTS);
 return !assignment(rows,n>SOF_MAX_ASSIGNMENTS?SOF_MAX_ASSIGNMENTS:n,npc);
}
/* o.target is the social group, not the furniture entity. A Reset while
 * approaching the assigned bed moves the actor but preserves its task. Let
 * travel_ready request FinishTask and wait for the native worker to finish. */
static bool stage_waiting_for_bed(EmfWorld*w,const PartyGuest*g,PartyObservation o){
 if(!ctl.party.festival_act||!ctl.api->teleport||o.decision!=5||
    (o.state!=6&&o.state!=8&&o.state!=13)||!travel_find(g))return false;
 const uint8_t*c=read_component(w,SOF_NPC_COMMON_HASH,g->actor,SOF_NPC_COMMON_SIZE,false);
 return !c||(sof_reaction_id(c+72)&&sof_reaction_id(c+64)==sof_reaction_id(c+72));
}
static bool stage_approach(PartyObservation o){
 /* A native approach to furniture can be superseded by a chair invitation.
  * A current or approaching conversation always keeps its own turn. */
 return o.state==6&&!o.target&&o.phase<=1&&(o.decision==2||o.decision==5);
}
static void party_route(EmfWorld*w,uint32_t id,const EmfPathResult*result,const EmfPathPoint*points,void*user){
 VillageParty*p=&ctl.party;
 if(!w||!p->directed||!controls(sof_native_status()))return;
 for(size_t i=0;i<p->count;i++){
  PartyGuest*g=&p->guests[i];if(g->npc!=(uint32_t)(uintptr_t)user||g->path!=id)continue;
  g->path=0;
  if(!result||result->status!=EMF_PATH_FOUND||!result->reaches||!result->count||!points||!party_actor_free(w,g))return;
  PartyObservation o=observe_party_actor(w,g->actor);
  if(ctl.api->villager_moving(w,g->actor)||(p->festival_act&&o.target))return;
  const EmfPathPoint*last=&points[result->count-1];
  if(fabs(last->y-p->center.y)>1.6)return;

  SofPoint spot;float yaw=0;bool to_stage=musician_spot(w,g->npc,&spot,&yaw);
  if(to_stage&&stage_waiting_for_bed(w,g,o))return;
  bool redirected=to_stage&&p->band_only&&stage_approach(o)&&(o.decision!=5||ctl.ignore_bedtimes);
  if(!can_route_guest(o,to_stage)&&!redirected&&!(to_stage&&o.state==8&&ctl.ignore_bedtimes&&(g->hours_changed||p->festival_act)))return;
  if(to_stage&&hypot(last->x-spot.x,last->z-spot.z)>.85)return;
  if(to_stage){seat_floor_performer(w,g,last,yaw);return;}
  EmfMoveOrder order={.size=sizeof order,.enemy=g->actor,.count=1,.points=last,.arrive=1.15f,.seconds=13,.stuck_seconds=4};
  g->move=ctl.api->villager_move(w,&order,NULL,NULL);
  return;
 }
}
static void party_walk(EmfWorld*w,PartyGuest*g,const SofResidentView*r,uint64_t now){
 VillageParty*p=&ctl.party;
 if(ctl.api->version<48||!ctl.api->path_find||!ctl.api->villager_move||!ctl.api->villager_moving||g->path||ctl.api->villager_moving(w,g->actor))return;
 if(now>=p->edge_until){
  double angle=party_random()%360*(3.141592653589793/180.0);
  p->edge=(SofPoint){p->center.x+5.5*cos(angle),p->center.y,p->center.z+5.5*sin(angle)};
  p->edge_until=now+25000;
 }
 SofPoint goal=p->edge;
 /* Keep enough room around the listener for native attention to pass back to other guests. */
 const uint8_t*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.api->local_player(),SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!t)return;int64_t xyz[3];memcpy(xyz,t,sizeof xyz);SofPoint player=fixed_position(xyz);
 if(sof_distance_squared(goal,player)<16){p->edge_until=0;return;}
 if(sof_distance_squared(goal,(SofPoint){r->x,r->y,r->z})<2.25)return;
 EmfPathQuery q={.size=sizeof q,.owner=g->actor,.as_entity=g->actor,
  .from={(float)r->x,(float)r->y,(float)r->z},.to={(float)goal.x,(float)goal.y,(float)goal.z},.max_nodes=700};
 g->path=ctl.api->path_find(w,&q,party_route,(void*)(uintptr_t)g->npc);
}
static void invite_social(EmfWorld*w,PartyGuest*g,uint64_t now){
 uint8_t*b=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
 if(!b||!ctl.api->ecs_time_ns)return;
 int64_t clock=ctl.api->ecs_time_ns(w),next;memcpy(&next,b+32,8);
 if(clock<=1)return;
 /* A temporary chance to find company. The game owns readiness, partner, dialogue and finish. */
 if(next>clock&&next-clock<=600000000000LL&&!g->early_check){
  g->prior_check=next;g->early_check=clock-1;memcpy(b+32,&g->early_check,8);
 }
 g->social_until=now+24000+party_random()%15000;g->due=g->social_until;
}
static bool party_offer_chair(EmfWorld*w,PartyGuest*g){
 VillageParty*p=&ctl.party;ChairScan scan;
 if(ctl.recall.active||!chairs_near_player(w,&scan,gathering_range()))return false;
 SofSavedAssignment chosen={0};unsigned choices=0;
 if(p->musician_chair && g->npc==lead_musician() && musician_marker(w,p->musician_chair)){
  for(size_t i=0;i<scan.count;i++){
   SofTargetCandidate*chair=&scan.rows[i];
   if(chair->entity!=p->musician_chair||!in_banquet_area(chair,p->center)||chair->owner)continue;
   SofScene stage={.id="party.here",.name="Musician's Chair",.assignment_count=1};
   stage.assignments[0]=(SofSavedAssignment){g->npc,chair->saved};
   return recall_scene(w,&stage,0,0);
  }
 }
 bool performer=band_seat(g->npc);SofPoint anchor=p->center;double nearest=HUGE_VAL;
 if(performer)for(size_t i=0;i<p->count;i++)if(p->guests[i].npc==lead_musician())
  for(size_t j=0;j<scan.count;j++)if(scan.rows[j].entity==p->guests[i].chair){
   const double*pos=scan.rows[j].saved.position;anchor=(SofPoint){pos[0],pos[1],pos[2]};break;
  }
 for(size_t j=0;j<p->venue.assignment_count;j++){
  const SofSavedTarget*target=&p->venue.assignments[j].target;uint32_t entity;
  if(sof_target_locate(target,scan.rows,scan.count,&entity)!=SOF_TARGET_OK)continue;
  bool reserved=entity==p->musician_chair && g->npc!=lead_musician() && musician_marker(w,entity);
  for(size_t k=0;k<p->count;k++)if(p->guests[k].recruited&&p->guests[k].chair==entity){reserved=true;break;}
  if(reserved)continue;
  for(size_t k=0;k<scan.count;k++)if(scan.rows[k].entity==entity&&scan.rows[k].available&&!scan.rows[k].owner){
   choices++;
   if(performer){
    const double*pos=target->position;
    double distance=sof_distance_squared(anchor,(SofPoint){pos[0],pos[1],pos[2]});
    if(distance<nearest){chosen=(SofSavedAssignment){g->npc,*target};nearest=distance;}
   }else if(party_random()%choices==0)chosen=(SofSavedAssignment){g->npc,*target};
   break;
  }
 }
 if(!choices)return false;
 SofScene offer={.id="party.here",.name="Party chair",.assignment_count=1};
 offer.assignments[0]=chosen;
 return recall_scene(w,&offer,0,0);
}
static void direct_party(EmfWorld*w,SofNativeStatus status,uint64_t now,const SofAssignmentView*live,size_t count){
 VillageParty*p=&ctl.party;SofResidentView roster[SOF_UI_MAX_RESIDENTS];PartyObservation obs[SOF_SCENE_ASSIGNMENTS]={0};
 size_t n=sof_native_residents(roster,SOF_UI_MAX_RESIDENTS);if(n>SOF_UI_MAX_RESIDENTS)n=SOF_UI_MAX_RESIDENTS;
 unsigned present=0,held=0,arriving=0,talking=0,free_on_foot=0,invited=0;

 for(size_t i=0;i<p->count;i++){
  PartyGuest*g=&p->guests[i];const SofResidentView*r=resident(roster,n,g->npc);
  g->at_music_spot=false;
  if(r&&r->entity==g->actor)party_sleep_hours(w,g,status.day_hour,ctl.ignore_bedtimes);
  if(g->social_until&&now>=g->social_until){return_social_clock(w,g);g->social_until=0;}
  if(g->social_until)invited++;
  if(!r||r->entity!=g->actor)continue;
  const SofAssignmentView*a=assignment(live,count,g->npc);
  int part=floor_part(g->npc);
  if(part>=0&&g->recruited&&a&&a->origin_tag==g->origin&&a->entity==g->actor&&a->chair==g->chair&&
     a->status==SOF_STATUS_HOLDING&&floor_marks[part].entity==g->chair&&owned_floor_mark(w,&floor_marks[part])){
   g->at_music_spot=sof_native_observe_seated_in_chair(g->npc,g->chair);
  }
  if(!g->at_music_spot&&!g->hours_changed&&!(p->band_only&&ctl.ignore_bedtimes)&&sof_sleep_window(status.day_hour,r->sleep_hour,r->wake_hour))continue;
  obs[i]=observe_party_actor(w,r->entity);if(!obs[i].state)continue;
  if(p->band_only&&(!a||(g->recruited&&a->origin_tag==g->origin&&a->status==SOF_STATUS_SUMMONED))){
   FestivalTrip*trip=travel_find(g);
   if(trip)travel_ready(w,trip,r,now,ctl.ignore_bedtimes,true);
  }
  present++;
  if(a&&a->status!=SOF_STATUS_RELEASE_PENDING){if(a->status==SOF_STATUS_HOLDING)held++;else arriving++;}
  else if(obs[i].state==9)held++;
  else if(party_available(obs[i]))free_on_foot++;
 }
 for(size_t i=0;i<p->count;i++){
  PartyGuest*g=&p->guests[i];uint32_t partner=party_partner(w,i,obs);
  if(partner){
   talking++;
   if(g->last_phase!=obs[i].phase&&ctl.api->log)ctl.api->log("resident_controls","Party dialogue npc=%u partner=%u phase=%u",g->npc,partner,(unsigned)obs[i].phase);
   g->last_phase=obs[i].phase;
  }else g->last_phase=0;
  if(g->partner!=partner|| (partner&&g->social!=obs[i].target)){
   if(ctl.api->log)ctl.api->log("resident_controls","Party social npc=%u previous=%u partner=%u encounter=%u phase=%u",g->npc,g->partner,partner,obs[i].target,(unsigned)obs[i].phase);
   g->partner=partner;g->social=obs[i].target;
   g->due=now+10000+party_random()%8000;
  }
 }
 if(now>=p->next_change&&!ctl.recall.active){
  /* Only one director decision per beat. Native conversations can start/end at any time. */
  size_t first=party_random()%p->count;
  for(size_t k=0;k<p->count;k++){
   size_t i=(first+k)%p->count;PartyGuest*g=&p->guests[i];
   const SofResidentView*r=resident(roster,n,g->npc);PartyObservation o=obs[i];
   if(p->band_only&&r&&r->entity==g->actor&&floor_part(g->npc)>=0&&stage_waiting_for_bed(w,g,o))continue;
   if(p->band_only&&r&&r->entity==g->actor&&floor_part(g->npc)>=0&&!assignment(live,count,g->npc)&&!g->path&&
      now>=g->due&&stage_approach(o)&&(o.decision!=5||ctl.ignore_bedtimes)&&ctl.api->version>=48&&
      ctl.api->villager_moving&&!ctl.api->villager_moving(w,g->actor)&&ctl.api->path_find){
    SofPoint spot;
    if(musician_spot(w,g->npc,&spot,NULL)){
     EmfPathQuery q={.size=sizeof q,.owner=g->actor,.as_entity=g->actor,
      .from={(float)p->center.x,(float)p->center.y,(float)p->center.z},
      .to={(float)spot.x,(float)spot.y,(float)spot.z},.max_nodes=700};
     g->path=ctl.api->path_find(w,&q,party_route,(void*)(uintptr_t)g->npc);
     g->due=now+2000;continue;
    }
   }
   if(o.state==8&&ctl.ignore_bedtimes&&(g->hours_changed||p->festival_act)&&now>=g->due&&!assignment(live,count,g->npc)){
    /* A resident already lying in bed can keep its old native sleep task after
     * the effective schedule changes. Use the normal home-preserving staff invitation. */
    g->due=now+10000;
    SofPoint spot;
    if(!g->path&&r&&musician_spot(w,g->npc,&spot,NULL)&&ctl.api->version>=48&&ctl.api->path_find){
     EmfPathQuery q={.size=sizeof q,.owner=g->actor,.as_entity=g->actor,
      .from={(float)p->center.x,(float)p->center.y,(float)p->center.z},.to={(float)spot.x,(float)spot.y,(float)spot.z},.max_nodes=700};
     g->path=ctl.api->path_find(w,&q,party_route,(void*)(uintptr_t)g->npc);
     continue;
    }
    if(party_offer_chair(w,g)){p->next_change=now+750;break;}
   }
   if(r&&o.state==9&&p->musician_chair&&floor_part(g->npc)>=0&&!g->at_music_spot&&now>=g->due){
    const SofAssignmentView*seat=assignment(live,count,g->npc);
    if(!seat)sof_native_release_current_seat(g->npc);
    else if(g->recruited&&!is_floor_mark(seat->chair)&&seat->origin_tag==g->origin)sof_native_release(g->npc);
    g->due=now+3000;continue;
   }
   if(!o.state||!r||now<g->due||g->partner||o.state==11||o.decision==4||o.target||g->path)continue;
   const SofAssignmentView*a=assignment(live,count,g->npc);
   if(g->move&&ctl.api->villager_moving&&ctl.api->villager_moving(w,g->actor)!=g->move)g->move=0;
   if(a&&(!g->recruited||a->origin_tag!=g->origin||a->chair!=g->chair))continue;
   if(a){
    if(a->status!=SOF_STATUS_HOLDING||band_seat(g->npc)||2*held<present)continue;
    sof_native_release(g->npc);g->due=now+18000+party_random()%26000;
    if(ctl.api->log)ctl.api->log("resident_controls","Party leaves chair npc=%u chair=%u",g->npc,g->chair);
   }else{
    g->recruited=false;
    if(ctl.api->version>=46&&ctl.api->villager_moving&&ctl.api->villager_moving(w,g->actor))continue;
    SofPoint spot;
    if(musician_spot(w,g->npc,&spot,NULL)){
     if(!g->at_music_spot&&can_route_guest(o,true)&&ctl.api->version>=48&&ctl.api->path_find&&ctl.api->villager_move&&ctl.api->villager_moving){
      EmfPathQuery q={.size=sizeof q,.owner=g->actor,.as_entity=g->actor,
       .from={(float)r->x,(float)r->y,(float)r->z},.to={(float)spot.x,(float)spot.y,(float)spot.z},.max_nodes=700};
      /* Prove only the short on-deck route. Getting here is a tagged native
       * summon, so neither a zero walk radius nor a missing stairway matters. */
      if(p->band_only){
       q.from[0]=(float)p->center.x;q.from[1]=(float)p->center.y;q.from[2]=(float)p->center.z;
      }
      g->path=ctl.api->path_find(w,&q,party_route,(void*)(uintptr_t)g->npc);
     }
     g->due=now+3000;continue;
    }
    if(!band_seat(g->npc)&&party_available(o)&&party_on_floor(r,p->center,9)&&invited<(present+3)/4&&present>=2){
     invite_social(w,g,now);p->next_change=now+500;break;
    }
    bool want_seat=(band_seat(g->npc)||((held+arriving)*100<present*(51+party_random()%22)&&
       (present<3||free_on_foot>2||o.state==9)));
    if(want_seat&&(party_available(o)||o.state==9)&&party_offer_chair(w,g)){
     g->due=now+21000+party_random()%26000;
    }else{
     if(party_available(o)||o.state==13)party_walk(w,g,r,now);
     else if(o.state==9&&sof_distance_squared((SofPoint){r->x,r->y,r->z},p->center)<=64&&held*100>present*68)
      sof_native_release_current_seat(g->npc);
     g->due=now+8000+party_random()%16000;
    }
   }
   p->next_change=now+650+party_random()%650;break;
  }
 }
 if(p->audience.active){
  const FestivalAudience*a=&p->audience;
  snprintf(p->status,sizeof p->status,"Band %u/%zu ready. Audience %u/%zu here, %u seated, %u socializing. Song cheers %u.",
           held,p->count,a->present,a->count,a->held,a->talking,a->cheers);
 }else snprintf(p->status,sizeof p->status,"%u seated, %u arriving, %u in native conversation, %u free on foot.",held,arriving,talking,free_on_foot);
 if(now>=p->report_after){if(ctl.api->log)ctl.api->log("resident_controls","Party: %s",p->status);p->report_after=now+5000;}
}
static uint64_t barrel_interval(unsigned intensity){
 static const unsigned period[]={0,20000,10000,4000,30000};
 return intensity<BARREL_DESPAWN?period[intensity]:0;
}
static void choose_barrel_intensity(EmfWorld*w,int choice,void*user){
 VillageParty*p=&ctl.party;
 if(!p->directed||!controls(sof_native_status())||p->barrel!=(uint32_t)(uintptr_t)user||!own_barrel(w,p->barrel))return;
 if(choice==BARREL_DESPAWN){remove_barrel(w);return;}
 if(choice==BARREL_GRAND){
  if(p->intensity==BARREL_GRAND)return;
  p->intensity=BARREL_GRAND;p->show_start=GetTickCount64();p->show_effect_count=0;
  memset(p->show_next,0,sizeof p->show_next);
  feedback("Grand Celebration started.");return;
 }
 if(choice<0||choice>BARREL_CONFETTI)return;
 p->intensity=(unsigned)choice;p->next_cue=GetTickCount64()+(choice==BARREL_CONFETTI?barrel_interval(p->intensity):1500);
 if(ctl.api->log)ctl.api->log("resident_controls","Party barrel intensity=%d",choice);
}
static void open_barrel_wheel(EmfWorld*w,uint32_t player,uint32_t entity,void*user){
 (void)user;
 if(!ctl.party.directed||!controls(sof_native_status())||entity!=ctl.party.barrel||player!=ctl.api->local_player()||!own_barrel(w,entity)||!ctl.api->wheel_open)return;
 static const char*const items[]={"Off","Occasional rockets (20 seconds)","Lively rockets (10 seconds)","Finale (4 seconds)","Confetti only (30 seconds)","Despawn barrel","Grand Celebration (70 seconds)"};
 EmfWheel wheel={.size=sizeof wheel,.title="Celebration barrel",.items=items,.count=sizeof items/sizeof items[0],.world_kind=EMF_WORLD_SERVER,.cb=choose_barrel_intensity,.user=(void*)(uintptr_t)entity};
 ctl.api->wheel_open(&wheel);
}
static void barrel_site_result(EmfWorld*w,uint32_t id,const EmfPathResult*result,const EmfPathPoint*points,void*user){
 (void)user;VillageParty*p=&ctl.party;
 if(!w||!p->directed||p->site_query!=id)return;
 p->site_query=0;
 if(!result||result->status!=EMF_PATH_FOUND||!result->reaches||!result->count||!points)return;
 const EmfPathPoint*last=&points[result->count-1];
 if(fabs(last->y-p->center.y)>1.8)return;
 p->station=(SofPoint){last->x,last->y,last->z};p->site_ready=true;
}
static void find_barrel_site(EmfWorld*w,uint64_t now){
 VillageParty*p=&ctl.party;
 if(p->site_query||now<p->next_site_check||!ctl.api->path_find)return;
 /* Test a short approach at the destination. The player may be standing on a table.
  * Try open spaces around the same venue if the first spot is under furniture. */
 unsigned attempt=p->site_attempt++;
 double dx=p->station.x-p->center.x,dz=p->station.z-p->center.z;
 double radius=hypot(dx,dz);if(radius<3)radius=3;
 double a=atan2(dz,dx)+attempt*2.399963229728653;
 float x=(float)(p->center.x+radius*cos(a)),z=(float)(p->center.z+radius*sin(a)),y=(float)p->center.y;
 float top[]={x,y+.45f,z},bottom[]={x,y-2.0f,z};
 EmfBlockInfo floor={.size=sizeof floor};
 if(ctl.api->find_wall&&ctl.api->find_wall(w,top,bottom,&floor))y=floor.y+.25f;
 EmfPathQuery q={.size=sizeof q,.owner=ctl.api->local_player(),.width=.7f,.height=2,.max_nodes=800,
  .from={x+.85f,y,z},.to={x,y,z}};
 p->next_site_check=now+(attempt%12==11?5000:250);
 p->site_query=ctl.api->path_find(w,&q,barrel_site_result,NULL);
}
static bool festival_floor(EmfWorld*w,double x,double z,double stage_y,double*y){
 if(!ctl.api->find_wall||!ctl.api->block_at)return false;
 float top[]={(float)x,(float)(stage_y+.6),(float)z},bottom[]={(float)x,(float)(stage_y-1.5),(float)z};
 EmfBlockInfo floor={.size=sizeof floor},above={.size=sizeof above};
 if(!ctl.api->find_wall(w,top,bottom,&floor)||(floor.kind!=EMF_BLOCK_BUILDING&&floor.kind!=EMF_BLOCK_TERRAIN))return false;
 *y=floor.y+.25;
 return isfinite(*y)&&ctl.api->block_at(w,(float)x,(float)(*y+.15),(float)z,&above)&&above.kind==EMF_BLOCK_EMPTY;
}
static void grand_show_tick(EmfWorld*w,VillageParty*p,SofPoint origin,uint64_t elapsed){
 for(size_t row=0;row<sizeof grand_celebration/sizeof grand_celebration[0];row++){
  const ShowCue*c=&grand_celebration[row];
  while(p->show_next[row]<c->count){
   unsigned i=p->show_next[row],due=c->at+i*c->step;
   if(elapsed<due)break;
   p->show_next[row]++;
   if(elapsed-due>550)continue; /* A paused or stalled client skips expired cues. */
   unsigned effect=c->effect;
   if(effect==FIVE_BURSTS)effect=BURST_BLUE+i%5;
   else if(effect==THREE_ROCKETS)effect=ROCKET_BLUE+i%3;
   else if(effect==THREE_CONFETTI)effect=CONFETTI_BLUE+i%3;
   else if(effect==TWO_FOUNTAINS)effect=FOUNTAIN_RED+i%2;
   double angle=c->angle+c->turn*i,radius=c->radius;
   if(c->pattern==FAN){angle=(c->angle+c->turn*(i/2))*(i%2?1:-1);radius+=.65*(i/2);}
   if(c->pattern==CROSS){angle+=i%2?90:0;radius*=1.-2.*(i/2)/((c->count-1)/2);}
   angle*=3.141592653589793/180.;
   radius+=c->jitter*((int)(party_random()%201)-100)/100.;
   double x=origin.x+radius*cos(angle),y=origin.y+1.05+c->height+c->rise*(i%5),z=origin.z+radius*sin(angle);
   if(p->festival_act&&effect<BURST_BLUE&&!festival_floor(w,x,z,origin.y,&y))continue;
   uint32_t entity=0;
   if(effect<=ROCKET_PURPLE&&ctl.api->spawn_ex&&(c->pattern==FAN||c->pattern==CROSS)){
    double horizontal=c->pattern==CROSS?-2*radius:radius;
    float velocity[]={(float)(horizontal*cos(angle)),12.f,(float)(horizontal*sin(angle))};
    EmfComponentInit motion={.hash=4214432000u,.size=sizeof velocity,.data=velocity};
    entity=ctl.api->spawn_ex(w,show_rockets[effect],x,y,z,&motion,1);
   }
   if(!entity)entity=ctl.api->spawn(w,show_effects[effect],x,y,z);
   if(entity)p->show_effect_count++;
  }
 }
 if(elapsed>=70000){
  if(ctl.api->log)ctl.api->log("resident_controls","Grand Celebration finished barrel=%u effects=%u",p->barrel,p->show_effect_count);
  remove_barrel(w);p->intensity=BARREL_OFF;
 }
}
static void barrel_tick(EmfWorld*w,uint64_t now){
 VillageParty*p=&ctl.party;
 if(!p->placed){
  if(!p->site_ready){find_barrel_site(w,now);return;}
  p->placed=true;
  uint8_t tag=0;EmfComponentInit transient={.hash=1105623274u,.size=1,.data=&tag};
  if(ctl.api->spawn_ex)p->barrel=ctl.api->spawn_ex(w,red_barrel,p->station.x,p->station.y,p->station.z,&transient,1);
  if(ctl.api->log)ctl.api->log("resident_controls","Party red barrel id=%u",p->barrel);
  return;
 }
 if(!p->barrel||!own_barrel(w,p->barrel))return;
 if(!p->offered&&ctl.api->offer){
  EmfOffer offer={.size=sizeof offer,.verb=EMF_VERB_INSPECT,.range_m=4};
  p->offered=ctl.api->offer(w,p->barrel,&offer,open_barrel_wheel,NULL);
 }
 if(!p->intensity||(p->intensity!=BARREL_GRAND&&now<p->next_cue))return;
 const uint8_t*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,p->barrel,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!t||!ctl.api->spawn)return;
 int64_t xyz[3];memcpy(xyz,t,sizeof xyz);SofPoint pos=fixed_position(xyz);
 if(p->intensity==BARREL_GRAND){if(now>=p->show_start)grand_show_tick(w,p,pos,now-p->show_start);return;}
 p->next_cue=now+barrel_interval(p->intensity);
 if(p->intensity!=BARREL_CONFETTI){
  uint32_t entity=ctl.api->spawn(w,party_props[party_random()%2],pos.x,pos.y+1.05,pos.z);
  if(entity)p->spawned++;
  if(ctl.api->log)ctl.api->log("resident_controls","Party barrel=%u firework=%u total=%u",p->barrel,entity,p->spawned);
  if(!entity||p->spawned%2==0)return;
 }
 unsigned color=2+(p->confetti_count%2);
 uint32_t confetti=ctl.api->spawn(w,party_props[color],pos.x,pos.y+1.05,pos.z);
 if(confetti)p->confetti_count++;
 if(ctl.api->log)ctl.api->log("resident_controls","Party barrel=%u %s confetti=%u",p->barrel,color==2?"blue":"red",confetti);
}
#include "festival_audience.h"
static void party_tick(EmfWorld*w,SofNativeStatus s,uint64_t now){
 VillageParty*p=&ctl.party;
 if(!p->active||now<p->after)return;
 p->after=now+250;
 if(!controls(s)||(p->audience.tail?now>=p->audience.tail:
       (p->band_only&&p->attempted_music&&(!p->owns_music||!ctl.music.active)))){end_party(w);return;}
 SofAssignmentView live[SOF_MAX_ASSIGNMENTS];
 size_t count=sof_native_assignments(live,SOF_MAX_ASSIGNMENTS),seated=0,coming=0;
 if(count>SOF_MAX_ASSIGNMENTS)count=SOF_MAX_ASSIGNMENTS;
 if(p->audience.active&&!audience_tick(w,s,now,live,count)){end_party(w);return;}
 if(p->audience.tail){
  snprintf(p->status,sizeof p->status,"Final applause. Song cheers %u of %zu.",p->audience.cheers,ctl.songs.count);
  return;
 }
 bool bard=false;
 const SofAssignmentView*lead=assignment(live,count,lead_musician());
 if(p->band_only&&!lead&&!ctl.recall.active&&!p->attempted_music){
  if(now>=p->festival_ready_deadline+25000){
   end_party(w);feedback("Valory couldn't settle. Clear the chair, put away the staff and try again.");return;
  }
  if(now>=p->festival_retry){
   p->festival_retry=now+3500;
   recall_scene(w,&p->venue,0,0);
  }
 }
 if(p->directed&&p->musician_chair&&lead&&lead->chair==p->musician_chair&&lead->status==SOF_STATUS_HOLDING)
  for(size_t i=0;i<p->count;i++)if(p->guests[i].npc==lead->npc_id&&p->guests[i].actor==lead->entity)bard=true;
 for(size_t i=0;i<p->count;i++){
  const PartyGuest*g=&p->guests[i];
  const SofAssignmentView*a=assignment(live,count,g->npc);
  if(!a||a->chair!=g->chair||a->origin_tag!=g->origin||a->status==SOF_STATUS_RELEASE_PENDING)continue;
  if(a->status!=SOF_STATUS_HOLDING){coming++;continue;}
  seated++;if(g->npc==lead_musician())bard=true;
 }
 if(p->directed){if(!p->band_only)barrel_tick(w,now);direct_party(w,s,now,live,count);}
 if(!p->directed&&!seated&&!coming&&!ctl.recall.active){end_party(w);return;}
 /* Give backing players 20 seconds. The lights need BOTH conductors.
  * Keep gathering without consuming the score while a late guest wakes. */
 if(p->festival_act&&!p->attempted_music&&ctl.api->teleport&&ctl.travel.conducting!=3){
  const char*who=ctl.travel.conducting==1?"Mei-Yin":ctl.travel.conducting==2?"Chester":"Chester and Mei-Yin";
  if(now>=p->festival_ready_deadline+120000){
   end_party(w);feedback("Festival stopped. Summon %s near the chair and try again.",who);return;
  }
  snprintf(p->status,sizeof p->status,"Waiting for %s before song one. Keep the stage clear.",who);
  if(now>=p->festival_ready_deadline&&now>=p->conductor_notice){
   feedback("%s",p->status);p->conductor_notice=now+15000;
  }
  return;
 }
 if(bard&&!p->attempted_music&&(!p->festival_act||seated==p->count||now>=p->festival_ready_deadline)){
  p->attempted_music=true;
  if(!ctl.music.active){music_start(w,s,now,p->song);p->owns_music=ctl.music.active;}
  else if(p->directed&&lead&&lead->entity==ctl.music.entity&&lead->chair==ctl.music.chair)p->owns_music=true;
 }
 if(p->festival_act&&p->owns_music&&ctl.music.active){
  unsigned duration=ctl.music.song->duration_ms;
  if(!p->festival_cued){
   if(!festival_message(p->festival_act,duration,0)){
    end_party(w);feedback("Festival stopped. Check that Living Village - Festival Lights is enabled in EMF.");return;
   }
   p->festival_cued=true;
   if(ctl.api->log)ctl.api->log("resident_controls","Festival act %u song=%s duration=%u",p->festival_act,ctl.music.song->id,duration);
  }
 }
 if(!p->directed&&seated&&p->cues<4&&now>=p->next_cue){
  double angle=party_random()%360*(3.141592653589793/180.0);
  double radius=1.5+(party_random()%150)/100.0;
  unsigned type=(p->cues%2)*2+party_random()%2;
  uint32_t entity=ctl.api->spawn?ctl.api->spawn(w,party_props[type],p->center.x+cos(angle)*radius,p->center.y+.15,p->center.z+sin(angle)*radius):0;
  if(entity)p->spawned++;
  if(ctl.api->log)ctl.api->log("resident_controls","Party %s placement %u",type<2?"firework":"confetti",entity);
  p->cues++;p->next_cue=now+2000;
 }
 if(!p->directed)snprintf(p->status,sizeof p->status,"%zu seated, %zu arriving. %u of 4 celebration items placed.%s",
          seated,coming,p->spawned,ctl.music.active?" Valory is playing.":"");
}
static bool same_auto_plan(const SofScene*a,const SofScene*b){
 if(a->assignment_count!=b->assignment_count)return false;
 for(size_t i=0;i<a->assignment_count;i++){
  const SofSavedAssignment*x=&a->assignments[i],*y=&b->assignments[i];
  if(x->npc_id!=y->npc_id||strcmp(x->target.fingerprint,y->target.fingerprint)||
     memcmp(x->target.position,y->target.position,sizeof x->target.position))return false;
 }
 return true;
}
static bool auto_seat_hint(const char*text){
 if(!strcmp(ctl.auto_hint,text))return true;
 if(!ctl.api->hud_set||!ctl.api->hud_set("resident_controls.auto_seat",text,EMF_HUD_BOTTOM_RIGHT,0xE9DFC9FFu))return false;
 snprintf(ctl.auto_hint,sizeof ctl.auto_hint,"%s",text);return true;
}
static void clear_auto_preview(const char*hint){
 ctl.auto_preview_ready=false;auto_seat_hint(hint);
}
static void auto_seat_tick(EmfWorld*w,SofNativeStatus s,bool menu){
 bool key=foreground()&&(GetAsyncKeyState(VK_F9)&0x8000)!=0;
 bool confirm=key&&!ctl.auto_key_down;ctl.auto_key_down=key;
 if(!ctl.auto_aim||!controls(s)||menu||sof_ui_is_open()){
  ctl.auto_aim=false;clear_auto_preview("");return;
 }
 if(!foreground()||menu_pointer_visible()){clear_auto_preview("");return;}
 if(ctl.auto_revision!=ctl.content_revision){
  ctl.auto_aim=false;clear_auto_preview("");
  feedback("Saved arrangements changed. Start Auto-Seat again.");return;
 }
 if(ctl.recall.active||ctl.auto_pending){clear_auto_preview("Wait for the current gathering. F8 cancels.");return;}
 SofPoint center;
 if(!sof_native_aim_floor(&center)){clear_auto_preview("Auto-Seat: aim down at your floor (6 m radius). F8 cancels.");return;}
 uint64_t now=GetTickCount64();
 if(!confirm&&now<ctl.auto_preview_after)return;
 ctl.auto_preview_after=now+500;
 SofScene candidate;size_t chairs=0;
 if(!plan_auto_seats(w,center,&ctl.auto_scene,&candidate,&chairs,false)){
  ctl.auto_preview_ready=false;
  auto_seat_hint("Could not check chairs in range. Move closer or lower Recall distance. F8 cancels.");return;
 }
 bool same=ctl.auto_preview_ready&&chairs==ctl.auto_preview_chairs&&same_auto_plan(&candidate,&ctl.auto_scene);
 ctl.auto_scene=candidate;ctl.auto_preview_chairs=chairs;ctl.auto_preview_ready=true;
 if(!confirm||!same||!candidate.assignment_count){
  char text[161];snprintf(text,sizeof text,"%.36s (6 m): %zu usable chair%s, %zu matched guest%s. %s F8 cancels.",
    candidate.name,chairs,chairs==1?"":"s",candidate.assignment_count,candidate.assignment_count==1?"":"s",
    !candidate.assignment_count?"Aim at another area.":confirm&&!same?"Preview changed. F9 confirms.":"F9 confirms.");
  ctl.auto_preview_ready=auto_seat_hint(text);return;
 }
 ctl.auto_aim=false;clear_auto_preview("");
 ctl.auto_pending=recall_scene(w,&ctl.auto_scene,0,0);
 if(ctl.auto_pending&&ctl.api->notify)ctl.api->notify("Auto-Seat is checking %zu assignments.",ctl.auto_scene.assignment_count);
}
static bool keep_previous_auto_seats(SofScene*saved,size_t confirmed){
 const SofScene *previous=sof_scene_find(&ctl.content,saved->id);
 if(!previous)return true;
 for(size_t i=0;i<previous->assignment_count;i++){
  const SofSavedAssignment *old=&previous->assignments[i];
  bool replaced=false;
  for(size_t j=0;j<confirmed&&!replaced;j++){
   const SofSavedAssignment *current=&saved->assignments[j];
   SofTargetCandidate occupied={.entity=1,.saved=current->target};uint32_t match;
   replaced=old->npc_id==current->npc_id||sof_target_locate(&old->target,&occupied,1,&match)==SOF_TARGET_OK;
  }
  if(replaced)continue;
  if(saved->assignment_count==SOF_SCENE_ASSIGNMENTS)return false;
  saved->assignments[saved->assignment_count++]=*old;
 }
 return true;
}
static void finish_auto_seats(void){
 if(!ctl.auto_pending)return;
 RecallReport*report=&ctl.recall_report;
 if(strcmp(report->key,ctl.auto_scene.id)){ctl.auto_pending=false;return;}
 size_t accepted=0;SofScene saved=ctl.auto_scene;saved.assignment_count=0;
 for(size_t i=0;i<report->count;i++){
  RecallResult*r=&report->rows[i];
  if(r->outcome==RECALL_CHECKING||r->outcome==RECALL_WAITING)return;
  if(r->chair)accepted++;
  if(r->outcome==RECALL_SEATED)saved.assignments[saved.assignment_count++]=ctl.auto_scene.assignments[i];
 }
 ctl.auto_pending=false;
 size_t confirmed=saved.assignment_count;
 char result[160]="No seats confirmed. Saved venues unchanged.";
 if(confirmed){
  char error[256];
  if(ctl.auto_revision!=ctl.content_revision)
   snprintf(result,sizeof result,"Saved venues changed during seating. Their latest versions were kept.");
  else if(!keep_previous_auto_seats(&saved,confirmed))
   snprintf(result,sizeof result,"The venue would exceed %u saved seats. Its previous arrangement was kept.",(unsigned)SOF_SCENE_ASSIGNMENTS);
  else if(persist_scene(&saved,error,sizeof error))
   snprintf(result,sizeof result,"Saved %s (%zu seats).",saved.name,saved.assignment_count);
  else snprintf(result,sizeof result,"Could not save %s: %.48s",saved.name,error);
 }
 feedback("Auto-Seat: %zu attempted, %zu accepted, %zu seated. %s",ctl.auto_scene.assignment_count,accepted,confirmed,result);
 if(ctl.api->notify)ctl.api->notify("%s",ctl.status);
}
/* Read-only scene diagnosis: never arms, summons, releases or rewrites a scene. */
static void inspect_scene_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 (void)user;
 if(argc!=2||!valid_key(argv[1])){ctl.api->command_reply("Usage: sof.scene.inspect <arrangement-key>");return;}
 SofNativeStatus status=sof_native_status();
 if(!world_bound(status)){ctl.api->command_reply("Inspection refused: this session is not bound to its configured world.");return;}
 const SofScene*scene=sof_scene_find(&ctl.content,argv[1]);
 if(!scene){ctl.api->command_reply("No saved arrangement with that key.");return;}
 sof_native_refresh_inspection(w);
 unsigned range=gathering_range();
 ChairScan chairs;if(!chairs_near_player(w,&chairs,range)){ctl.api->command_reply("Cannot safely inspect chairs within %u m.",range);return;}
 SofResidentView residents[SOF_UI_MAX_RESIDENTS];size_t nr=sof_native_residents(residents,SOF_UI_MAX_RESIDENTS);if(nr>SOF_UI_MAX_RESIDENTS)nr=SOF_UI_MAX_RESIDENTS;
 SofAssignmentView owned[SOF_MAX_ASSIGNMENTS];size_t no=sof_native_assignments(owned,SOF_MAX_ASSIGNMENTS);if(no>SOF_MAX_ASSIGNMENTS)no=SOF_MAX_ASSIGNMENTS;
 static const char*const results[]={"ready","invalid","missing-or-changed","ambiguous","unavailable","claimed"};
 int64_t ecs_ns=ctl.api->ecs_time_ns?ctl.api->ecs_time_ns(w):-1;
 ctl.api->command_reply("Inspect %s: seats=%zu nearbyChairs=%zu hour=%.3f range=%u m (read-only)",scene->name,scene->assignment_count,chairs.count,status.day_hour,range);
 for(size_t i=0;i<scene->assignment_count;i++){
  const SofSavedAssignment*saved=&scene->assignments[i];const SofResidentView*actor=resident(residents,nr,saved->npc_id);
  const SofAssignmentView*held=assignment(owned,no,saved->npc_id);
  uint32_t target=0;SofTargetResult result=sof_target_check(&saved->target,chairs.rows,chairs.count,actor?actor->entity:0,&target);
  const SofTargetCandidate*nearest=NULL;double distance2=HUGE_VAL;
  for(size_t j=0;j<chairs.count;j++){
   double d2=0;for(size_t k=0;k<3;k++){double d=chairs.rows[j].saved.position[k]-saved->target.position[k];d2+=d*d;}
   if(d2<distance2){distance2=d2;nearest=&chairs.rows[j];}
  }
  int64_t offset_ns=-1;uint64_t offsets=0;
  const uint8_t*dynamic=nearest?read_component(w,SOF_CHAIR_DYNAMIC_HASH,nearest->entity,SOF_CHAIR_DYNAMIC_SIZE,false):NULL;
  if(dynamic){memcpy(&offset_ns,dynamic+8,8);memcpy(&offsets,dynamic+16,8);}
  double offset_age=offset_ns>=0&&ecs_ns>=offset_ns?(double)(ecs_ns-offset_ns)/1e9:NAN;
  ctl.api->log("resident_controls","Seat %zu %s npc=%u actor=%u state=%s sleep=%.3f wake=%.3f target=%s resolved=%u nearest=%u distance=%.4f available=%u owner=%u saved=%s current=%s offsetStampNs=%lld ecsNs=%lld offsetAgeSec=%.3f offsetMask=%llu",
   i+1,sof_native_resident_name(saved->npc_id),saved->npc_id,actor?actor->entity:0,held?sof_status_name(held->status):"native",actor?actor->sleep_hour:NAN,actor?actor->wake_hour:NAN,
   results[result],target,nearest?nearest->entity:0,nearest?sqrt(distance2):-1.,nearest?(unsigned)nearest->available:0,nearest?nearest->owner:0,
   saved->target.fingerprint,nearest?nearest->saved.fingerprint:"none",(long long)offset_ns,(long long)ecs_ns,offset_age,(unsigned long long)offsets);
 }
}
static void reload_command(EmfWorld*w,int argc,const char*const*argv,void*user){(void)w;(void)argc;(void)argv;(void)user;reload_config();ctl.api->command_reply("%s",ctl.status);}
static inline __attribute__((unused)) void routines_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 (void)user;if(argc!=2||(strcmp(argv[1],"on")&&strcmp(argv[1],"off"))){ctl.api->command_reply("Usage: sof.routines on|off");return;}
 SofUiRequest q={.action=SOF_UI_SET_SCHEDULES,.enabled=!strcmp(argv[1],"on")};ctl.api->command_reply(dispatch(w,&q,NULL)?"Routine command queued.":"Command refused.");
}
static void music_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 if(argc<1||argc>2||((SofUiAction)(uintptr_t)user==SOF_ACTION_MUSIC_STOP&&argc!=1)){ctl.api->command_reply("Usage: sof.music.start [song-id] | sof.music.stop");return;}
 if((SofUiAction)(uintptr_t)user==SOF_ACTION_MUSIC_STOP){music_user_stop();ctl.api->command_reply("%s",ctl.status);return;}
 if(argc==2&&!sof_music_song(&ctl.songs,argv[1])){ctl.api->command_reply("Unknown/unavailable song; use sof.music.list.");return;}
 SofUiRequest q={.action=(SofUiAction)(uintptr_t)user,.key=argc==2?argv[1]:""};
 ctl.api->command_reply(dispatch(w,&q,NULL)?"Music command queued.":"Music command unavailable.");
}
static void festival_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 (void)user;
 if(argc!=2||(strcmp(argv[1],"start")&&strcmp(argv[1],"stop"))){ctl.api->command_reply("Use sof.festival start or stop");return;}
 bool start=!strcmp(argv[1],"start");
 if(!start&&!ctl.party.audience.active){ctl.api->command_reply("No Festival running");return;}
 uint32_t chair=start?find_musician_chair(w):0;
 if(start&&!chair){ctl.api->command_reply("No Musician's Chair within six metres");return;}
 SofUiRequest q={.action=start?SOF_UI_FESTIVAL_SHOW:SOF_UI_PARTY_END,.chair_entity=chair};
 ctl.api->command_reply(dispatch(w,&q,NULL)?"Festival request queued":"Festival request unavailable");
}
static void music_status_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 (void)w;(void)argc;(void)argv;(void)user;uint64_t now=GetTickCount64();
 ctl.api->command_reply("Music %s; song=%s; remaining=%llu ms; distance=%.2f m; gain=%.3f; performer=%u chair=%u",ctl.music.active?"playing":"stopped",ctl.music.song?ctl.music.song->id:"none",(unsigned long long)(ctl.music.active&&ctl.music.deadline>now?ctl.music.deadline-now:0),ctl.music.active?ctl.music.distance:NAN,(double)ctl.music.gain,ctl.music.active?lead_musician():0,ctl.music.chair);
}
static void music_list_command(EmfWorld*w,int argc,const char*const*argv,void*user){
 (void)w;(void)argc;(void)argv;(void)user;ctl.api->command_reply("%zu local lute songs; selection does not change seating.",ctl.songs.count);
 for(size_t i=0;i<ctl.songs.count;i++)ctl.api->command_reply("%s: %s (%u ms)",ctl.songs.songs[i].id,ctl.songs.songs[i].title,ctl.songs.songs[i].duration_ms);
}
static void player_closed_menu(void){
 /* The overlay consumed the close press. Require a release before reopening. */
 ctl.menu_open_pending=false;ctl.menu_down=true;
}
bool sof_native_external_needs_roster(void){
 return sof_ui_is_open()||ctl.travel.deadline||(ctl.returning.count&&GetTickCount64()>=ctl.returning.next)||
        ctl.party.directed||ctl.pending||ctl.recall.active||ctl.auto_aim||ctl.auto_pending||ctl.routines;
}
void sof_native_external_prepare(void){
 const EmfApi*api=sof_native_api();if(api&&api->on_tick)api->on_tick(band_render,NULL);
 lv_prepare(api);
 talk_prepare();
 HMODULE module=NULL;
 if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCSTR)(uintptr_t)sof_native_external_prepare,&module)){
  DWORD n=GetModuleFileNameW(module,ctl.module_directory,SOF_WORLD_PATH);
  if(!n||n>=SOF_WORLD_PATH)ctl.module_directory[0]=0;
 }
 wchar_t*slash=wcsrchr(ctl.module_directory,L'\\');if(slash)*slash=0;else ctl.module_directory[0]=0;
 sof_music_catalogue_load(&ctl.songs,ctl.module_directory);
}
static void initialize(void){
 ctl.api=sof_native_api();if(!ctl.api)return;
 sof_content_init(&ctl.content);
 feedback("Choose a Local world in setup, then load it and enable controls in F8.");
 SofUiHost host={.dispatch=dispatch,.status=status_text,.rename_prompt=open_rename_prompt,.window_id="resident_controls.menu",.close_key=VK_F8,.player_closed=player_closed_menu,.window_features=0};ctl.ui_ready=sof_ui_init(ctl.api,&host);
 ctl.api->register_command("sof.menu",": open resident management (F8)",menu_command,NULL);
 ctl.api->register_command("sof.scene.save"," <key>: save current owned chairs to external JSON",scene_command,(void*)(uintptr_t)SOF_UI_SCENE_CAPTURE);
 ctl.api->register_command("sof.scene.recall"," <key>: manually recall nearby saved chairs",scene_command,(void*)(uintptr_t)SOF_UI_SCENE_RECALL);
 ctl.api->register_command("sof.scene.inspect"," <key>: diagnose all saved seats without moving residents",inspect_scene_command,NULL);
 ctl.api->register_command("sof.preset.rename"," <1-10> <name>: rename a numbered seating preset",preset_rename_command,NULL);
 ctl.api->register_command("sof.reload",": reload resident arrangement/schedule file",reload_command,NULL);
 ctl.api->register_command("sof.music.start"," [song-id]: play one lute tune while Valory is held seated",music_command,(void*)(uintptr_t)SOF_ACTION_MUSIC_START);
 ctl.api->register_command("sof.music.stop",": stop this module's shared music",music_command,(void*)(uintptr_t)SOF_ACTION_MUSIC_STOP);
 ctl.api->register_command("sof.music.status",": current song, distance and source gain (read-only)",music_status_command,NULL);
 ctl.api->register_command("sof.music.list",": installed local lute tunes (read-only)",music_list_command,NULL);
 ctl.api->register_command("sof.festival"," start|stop: run the nearby chair's show or end the current Festival",festival_command,NULL);
 ctl.initialized=true;
}
static void bind_loaded_world(SofNativeStatus s){

 ctl.ignore_bedtimes=false;sof_native_gathering_bedtime(false);
 ctl.bound=false;memset(&ctl.world,0,sizeof ctl.world);ctl.config_path[0]=0;sof_content_init(&ctl.content);
 ctl.guests=(SofAutoGuests){0};ctl.guest_list_valid=false;
 ctl.recall_metres=SOF_RECALL_DEFAULT_METRES;
 if(!sof_world_load(ctl.module_directory,s.slot,&ctl.world)){
  feedback("Controls paused: choose this Local world in setup, then reload it.");return;
 }
 if(!header_bound()){feedback("Controls paused: this saved world's identity does not match its setup.");return;}
 snprintf(ctl.config_path,sizeof ctl.config_path,"%s",ctl.world.content_file);
 char error[256]={0};SofContent*next=malloc(sizeof *next);
 if(!next){feedback("Cannot allocate the world arrangement profile.");return;}
 sof_content_init(next);
 bool ok=sof_content_load(next,ctl.config_path,error,sizeof error)&&
  sof_content_world_matches(next,"local",ctl.world.slot,ctl.world.identity);
 if(ok){ctl.content=*next;ctl.content.schedule_enabled=false;ctl.bound=true;ctl.content_revision++;load_auto_guests();load_gathering_bedtime();}
 free(next);
 if(ok)feedback("World verified. Open F8 to enable resident controls.");
 else feedback("World profile refused; controls remain paused. %s",error[0]?error:"Profile identity does not match.");
}
static void routine_tick(EmfWorld*w,SofNativeStatus s){
 if(ctl.party.active||ctl.recall.active||!ctl.routines||!controls(s)||!isfinite(s.day_hour))return;
 SofResidentView r[SOF_UI_MAX_RESIDENTS];size_t n=sof_native_residents(r,SOF_UI_MAX_RESIDENTS);if(n>SOF_UI_MAX_RESIDENTS)n=SOF_UI_MAX_RESIDENTS;
 SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);if(na>SOF_MAX_ASSIGNMENTS)na=SOF_MAX_ASSIGNMENTS;
 for(size_t i=0;i<n;i++){
  RoutineState*state=&ctl.routine[i];if(state->npc_id!=r[i].npc_id){memset(state,0,sizeof *state);state->npc_id=r[i].npc_id;}
  const SofScene*scene=r[i].spawned?sof_schedule_scene(&ctl.content,s.day_hour,r[i].sleep_hour,r[i].wake_hour):NULL;
  if(scene){bool included=false;for(size_t j=0;j<scene->assignment_count;j++)included|=scene->assignments[j].npc_id==r[i].npc_id;if(!included)scene=NULL;}
  const char*key=scene?scene->id:"";const SofAssignmentView*current=assignment(a,na,r[i].npc_id);
  if(current&&(!state->origin||current->origin_tag!=state->origin)){
   /* Manual staff commands and temporary scenes override the base routine,
    * including a manual re-seat in exactly the same chair. */
   state->origin=0;state->desired[0]=0;state->attempted=false;continue;
  }
  bool changed=strcmp(state->desired,key)!=0;
  if(changed){snprintf(state->desired,sizeof state->desired,"%s",key);state->attempted=false;}
  if(current){
   if(changed||!scene)sof_native_release(r[i].npc_id);
   /* Native release is asynchronous. Never issue the new seat in this tick. */
   continue;
  }
  if(!scene){state->origin=0;continue;}
  if(!state->attempted){
   state->attempted=true;uint64_t token=((uint64_t)s.session<<32)|++ctl.origin_sequence;
   if(!token)token=++ctl.origin_sequence;
   state->origin=recall_scene(w,scene,r[i].npc_id,token)?token:0;
  }
 }
}
static bool foreground(void){DWORD id=0;GetWindowThreadProcessId(GetForegroundWindow(),&id);return id==GetCurrentProcessId();}
/* Presentation only: reuse the native Windows menu-pointer signal already used
 * by the companion input policy. This also quiets the hint over inventory UI.
 * Unknown pointer state hides the optional text; no key or game input is taken. */
static bool menu_pointer_visible(void){
 CURSORINFO cursor={0};cursor.cbSize=sizeof cursor;
 return !GetCursorInfo(&cursor)||(cursor.flags&CURSOR_SHOWING)!=0;
}
void sof_native_external_fault(EmfWorld*w,uint32_t code,const char *stage){
 talk_reset();lv_reset();
 ctl.travel=ctl.returning=(FestivalTravel){0};sof_native_festival_mark(NULL);
 stop_festival_score();
 if(w&&world_bound(sof_native_status()))audience_end(w);
 if(w)stop_band(w);
 if(w&&world_bound(sof_native_status()))party_sleep_hours(w,&ctl.solo_guest,0,false);
 ctl.solo_pending=ctl.solo_playing=0;memset(&ctl.solo_guest,0,sizeof ctl.solo_guest);
 if(w&&ctl.party.directed&&world_bound(sof_native_status()))for(size_t i=0;i<ctl.party.count;i++)party_sleep_hours(w,&ctl.party.guests[i],0,false);
 memset(&ctl.party,0,sizeof ctl.party);
 sof_preset_dialog_cancel();
 ctl.bound=false;ctl.routines=false;ctl.content.schedule_enabled=false;ctl.pending=0;
 music_stop();
 cancel_recall();reset_routine_history();memset(&ctl.ui_target,0,sizeof ctl.ui_target);
 memset(&ctl.recall_report,0,sizeof ctl.recall_report);
 ctl.auto_aim=ctl.auto_pending=false;clear_auto_preview("");
 ctl.paused_staff_notice=false;ctl.ui_epoch++;ctl.ui_after=0;sof_ui_update(NULL,0,NULL);
 feedback("Resident controls paused after native fault 0x%08x at %s. Reload the world before enabling controls again.",code,stage?stage:"unknown");
}
static const char *friendly_seat_status(unsigned status){
 switch(status){
 case SOF_STATUS_QUEUED:case SOF_STATUS_SUMMON_PENDING:case SOF_STATUS_SUMMONED:case SOF_STATUS_SEAT_PENDING:return "Taking a seat";
 case SOF_STATUS_HOLDING:return "Seated";
 case SOF_STATUS_RELEASE_PENDING:return "Releasing";
 case SOF_STATUS_RELEASED:return "Released";
 case SOF_STATUS_BEDTIME:return "Bedtime";
 case SOF_STATUS_FAILED:case SOF_STATUS_STALE:return "Could not sit - F8 for details";
 default:return "Ready";
 }
}
/* Presentation only. Reuse the checked native staff/cursor observations and
 * live assignment snapshot; no ownership, seating or AI writes here. */
static void update_staff_hint(SofNativeStatus s,const SofAssignmentView *a,size_t na,
                              const SofResidentView *r,size_t nr){
 if(!world_bound(s)||!s.authorized||!foreground()||menu_pointer_visible()){sof_ui_hint(NULL);return;}
 uint32_t choice=sof_native_staff_choice();
 if(!controls(s)){
  if(choice&&!ctl.paused_staff_notice&&ctl.api->notify)ctl.api->notify("Chair controls are off. Open F8 to enable them.");
  ctl.paused_staff_notice=choice!=0;
  sof_ui_hint(NULL);return;
 }
 ctl.paused_staff_notice=false;
 if(!choice){sof_ui_hint(NULL);return;}
 SofTargetView chair={0};bool targeted=sof_native_hovered_chair(&chair);
 uint32_t selected=controls(s)&&s.selected_npc_id?s.selected_npc_id:choice;
 const SofAssignmentView *current=NULL;for(size_t i=0;i<na;i++)if(a[i].npc_id==selected){current=&a[i];break;}
 bool replace=false, already_held=false, owner_unknown=false, at_bedtime=false;
 char label[160]={0}, assigned[120]={0};
 if(targeted){
  const SofAssignmentView *occupant=NULL;
  for(size_t i=0;i<na;i++)if(live_status(a[i].status)&&a[i].chair==chair.entity){occupant=&a[i];break;}
  const SofResidentView *picked=resident(r,nr,selected);
  at_bedtime=picked&&sof_sleep_window(s.day_hour,picked->sleep_hour,picked->wake_hour);
  replace=(occupant&&occupant->npc_id!=selected)||(chair.owner&&(!picked||picked->entity!=chair.owner));
  already_held=!replace&&occupant&&occupant->status==SOF_STATUS_HOLDING;
  if(occupant)snprintf(assigned,sizeof assigned,"%.64s%s",sof_native_resident_name(occupant->npc_id),
    occupant->status==SOF_STATUS_RELEASE_PENDING?" (getting up)":occupant->status==SOF_STATUS_HOLDING?"":" (taking a seat)");
  else snprintf(assigned,sizeof assigned,"None");
  if(chair.owner){
   const SofResidentView *owner=resident_by_entity(r,nr,chair.owner);
   if(owner)snprintf(label,sizeof label,"%s: %.64s",sof_native_observe_seated_in_chair(owner->npc_id,chair.entity)?"Chair occupied by":"Chair reserved by",owner->name);
   else {owner_unknown=true;snprintf(label,sizeof label,"Chair in use");}
  }else snprintf(label,sizeof label,"%s",chair.available?"Empty chair":"Chair unavailable");
 }
 SofUiHint hint={.visible=true,.enabled=controls(s),
  .resident_name=selected?sof_native_resident_name(selected):NULL,
  .state=current?friendly_seat_status(current->status):"Ready",
  .warning=current&&(current->status==SOF_STATUS_FAILED||current->status==SOF_STATUS_STALE),.chair=label,.assignment=targeted?assigned:NULL,.replace=replace,.already_held=already_held,.available=chair.available,
  .selected_elsewhere=current&&live_status(current->status)&&current->chair!=chair.entity,
  .taking_seat=current&&live_status(current->status)&&current->status!=SOF_STATUS_RELEASE_PENDING&&current->status!=SOF_STATUS_HOLDING,
  .getting_up=current&&current->status==SOF_STATUS_RELEASE_PENDING,.at_bedtime=at_bedtime,.owner_unknown=owner_unknown,
  .can_release=current&&live_status(current->status)&&current->status!=SOF_STATUS_RELEASE_PENDING};
 sof_ui_hint(&hint);
}
void sof_native_external_tick(EmfWorld*w){
 if(!ctl.initialized)initialize();if(!ctl.initialized)return;
 SofNativeStatus s=sof_native_status();uint64_t now=GetTickCount64();
 if(s.session!=ctl.session||s.slot!=ctl.slot||s.load_generation!=ctl.load_generation){
  talk_reset();lv_reset();
  clear_saved_festival_cue();
  ctl.travel=ctl.returning=(FestivalTravel){0};sof_native_festival_mark(NULL);
  reset_band_session();memset(floor_marks,0,sizeof floor_marks);
  memset(&ctl.party,0,sizeof ctl.party);
  memset(&ctl.solo_guest,0,sizeof ctl.solo_guest);
  ctl.offered_chair=ctl.nearby_chair=ctl.solo_pending=ctl.solo_playing=0;ctl.chair_scan_after=0;
  music_stop();
  cancel_recall();sof_ui_close();ctl.ui_epoch++;ctl.ui_after=0;
  memset(&ctl.recall_report,0,sizeof ctl.recall_report);
  ctl.auto_aim=ctl.auto_pending=false;clear_auto_preview("");
  ctl.session=s.session;ctl.slot=s.slot;ctl.load_generation=s.load_generation;ctl.routines=false;ctl.content.schedule_enabled=false;ctl.pending=0;memset(&ctl.ui_target,0,sizeof ctl.ui_target);reset_routine_history();
  bind_loaded_world(s);
  sof_native_authorize(s.session,s.slot,world_bound(s));
 }
 if(!world_bound(s)&&s.armed)sof_native_arm(false);
 bool rename_active=sof_preset_dialog_active();
 poll_rename_prompt(w);
 size_t count=ctl.pending;ctl.pending=0;for(size_t i=0;i<count;i++)if(ctl.intents[i].action==SOF_UI_ACTION_MENU){capture_ui_target(w);sof_ui_toggle(w);}else execute(w,&ctl.intents[i]);
 recall_tick(w,sof_native_status(),now);
 retire_floor_marks(w);
 party_tick(w,sof_native_status(),now);
 travel_return_tick(w,sof_native_status(),now);
 talk_update(w,sof_native_status(),now);
 lv_host_tick(w,sof_native_status(),now);
 uint32_t players[SOF_BAND_COUNT-1]={0};
 if(ctl.party.directed&&ctl.party.owns_music&&ctl.music.active){
  for(size_t j=0;j<ctl.party.count;j++){
   const PartyGuest*g=&ctl.party.guests[j];int index=floor_part(g->npc);
   if(index>=0&&g->at_music_spot)players[index]=g->actor;
  }
 }
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++)tick_performance(w,i,players[i],now);
 if(now>=ctl.routine_after){ctl.routine_after=now+1000;routine_tick(w,sof_native_status());}
 if(ctl.solo_pending){
  SofNativeStatus current=sof_native_status();SofAssignmentView held;
  if(!controls(current)||now>=ctl.solo_deadline||!musician_marker(w,ctl.solo_pending)){
   ctl.solo_pending=0;feedback("Valory could not take the Musician's Chair.");
  }else if(music_performer(current,&held)&&held.chair==ctl.solo_pending){
   uint32_t chair=ctl.solo_pending;ctl.solo_pending=ctl.solo_playing=0;
   music_start(w,current,now,ctl.solo_song);
   if(ctl.music.active&&ctl.music.chair==chair)ctl.solo_playing=chair;
  }
 }
 music_tick(w,sof_native_status(),now);
 if(!ctl.music.active)ctl.solo_playing=0;
 if(ctl.solo_guest.actor){
  bool active=controls(sof_native_status())&&(ctl.solo_pending||ctl.solo_playing);
  party_sleep_hours(w,&ctl.solo_guest,s.day_hour,active&&ctl.ignore_bedtimes);
  if(!active)memset(&ctl.solo_guest,0,sizeof ctl.solo_guest);
 }
 bool focused=foreground();
 bool menu=focused&&(GetAsyncKeyState(VK_F8)&0x8000)!=0;
 /* Latch the letter itself even while unfocused or editing. A held M must
  * never become a fresh press when the game regains focus. */
 bool letter_down=(GetAsyncKeyState('M')&0x8000)!=0;
 bool alternate_menu=letter_down&&!ctl.menu_letter_down&&focused&&!rename_active&&
    (GetAsyncKeyState(VK_CONTROL)&0x8000)!=0&&(GetAsyncKeyState(VK_LMENU)&0x8000)!=0;
 ctl.menu_letter_down=letter_down;
 /* Open on release so the opening press cannot also close the stock EMF window. */
 if(!focused||rename_active||alternate_menu||sof_ui_is_open()||panel.visible)ctl.menu_open_pending=false;
 else if(menu&&!ctl.menu_down)ctl.menu_open_pending=true;
 bool open_from_f8=!menu&&ctl.menu_open_pending;
 if(!menu)ctl.menu_open_pending=false;
 s=sof_native_status();auto_seat_tick(w,s,menu||alternate_menu);
 if(now>=ctl.ui_after||menu!=ctl.menu_down||alternate_menu){
  ctl.ui_after=now+250;s=sof_native_status();SofResidentView r[SOF_UI_MAX_RESIDENTS];size_t nr=sof_native_residents(r,SOF_UI_MAX_RESIDENTS);if(nr>SOF_UI_MAX_RESIDENTS)nr=SOF_UI_MAX_RESIDENTS;
  SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);if(na>SOF_MAX_ASSIGNMENTS)na=SOF_MAX_ASSIGNMENTS;
  observe_recall_report(&ctl.recall_report,a,na,r,nr,s.day_hour);
  finish_auto_seats();
  SofUiResident rows[SOF_UI_MAX_RESIDENTS];size_t shown=0;for(size_t i=0;i<nr;i++)if(r[i].spawned){
   const SofAssignmentView*owned=assignment(a,na,r[i].npc_id),*latest=NULL;
   for(size_t j=0;j<na;j++)if(a[j].npc_id==r[i].npc_id){latest=&a[j];break;}
   const char *detail=latest?(latest->status==SOF_STATUS_FAILED?sof_native_failure_reason(latest->failure_reason):friendly_seat_status(latest->status)):"Free";
   rows[shown++]=(SofUiResident){r[i].npc_id,r[i].name,detail,owned!=NULL};
  }
  SofUiScene scenes[SOF_UI_MAX_SCENES],presets[SOF_UI_PRESET_COUNT];
  char preset_keys[SOF_UI_PRESET_COUNT][16],preset_names[SOF_UI_PRESET_COUNT][16];
  size_t ns=0;
  for(size_t i=0;i<SOF_UI_PRESET_COUNT;i++){
   snprintf(preset_keys[i],sizeof preset_keys[i],"preset-%u",(unsigned)i+1);
   snprintf(preset_names[i],sizeof preset_names[i],"Preset %u",(unsigned)i+1);
   presets[i]=(SofUiScene){preset_keys[i],preset_names[i],0};
  }
  for(size_t i=0;i<ctl.content.scene_count;i++){
   const SofScene*scene=&ctl.content.scenes[i];
   unsigned preset=sof_preset_number(scene->id);
   SofUiScene row={scene->id,scene->name,scene->assignment_count};
   if(preset)presets[preset-1]=row;
   else scenes[ns++]=row;
  }
  SofAssignmentView performer;bool music_ready=music_performer(s,&performer);
  SofUiSong songs[SOF_UI_MAX_SONGS];for(size_t i=0;i<ctl.songs.count;i++)songs[i]=(SofUiSong){ctl.songs.songs[i].id,ctl.songs.songs[i].title,ctl.songs.songs[i].duration_ms};
  const SofMusicSong*default_song=sof_music_song(&ctl.songs,"");
  SofUiSummary summary={.session=ctl.ui_epoch,.world_label=ctl.world.configured?ctl.world.label:"World setup needed",.status=ctl.status,.capabilities=SOF_UI_CAP_SEAT|SOF_UI_CAP_RELEASE|SOF_UI_CAP_SCENES|SOF_UI_CAP_ARM|SOF_UI_CAP_MUSIC|SOF_UI_CAP_AUTO_SEAT,.controls_enabled=controls(s),.schedules_enabled=ctl.routines,.arm_available=world_bound(s),.armed=s.armed,.residents=rows,.resident_count=shown,.scenes=scenes,.scene_count=ns,.music_artist=sof_native_resident_name(lead_musician()),.music_ready=music_ready,.music_playing=ctl.music.active,.repeat_song=ctl.repeat_song,.songs=songs,.song_count=ctl.songs.count,.music_default_id=default_song?default_song->id:"",.music_now_playing=ctl.music.song?ctl.music.song->title:""};
  summary.band_only=ctl.party.band_only;
  summary.festival_show=ctl.party.festival_act!=0||ctl.party.audience.tail!=0;
  summary.ignore_bedtimes=ctl.ignore_bedtimes;
  summary.presets=presets;summary.preset_count=SOF_UI_PRESET_COUNT;
  summary.capabilities|=SOF_UI_CAP_PARTY;
  if(world_bound(s)&&s.authorized&&
     (now>=ctl.chair_scan_after||menu!=ctl.menu_down||alternate_menu)){
   ctl.chair_scan_after=now+1500;
   SofTargetView hover;
   if(sof_native_hovered_chair(&hover)&&near_musician_chair(w,hover.entity))ctl.nearby_chair=hover.entity;
   else ctl.nearby_chair=find_musician_chair(w);
  }
  if(ctl.offered_chair!=ctl.nearby_chair){
   if(ctl.offered_chair&&ctl.api->offer_remove)ctl.api->offer_remove(w,ctl.offered_chair);
   ctl.offered_chair=ctl.nearby_chair;
   if(ctl.offered_chair&&ctl.api->offer){
    EmfOffer offer={.size=sizeof offer,.verb=EMF_VERB_INSPECT,.range_m=4};
    bool ok=ctl.api->offer(w,ctl.offered_chair,&offer,use_musician_chair,NULL);
    if(ctl.api->log)ctl.api->log("resident_controls","Musician's Chair entity=%u inspect=%u",ctl.offered_chair,ok);
   }
  }
  summary.musician_chair=ctl.nearby_chair;
  summary.party_active=ctl.party.active;
  summary.fireworks_available=ctl.party.directed&&own_barrel(w,ctl.party.barrel);
  summary.party_status=ctl.party.status;
  summary.recall_key=ctl.recall_report.key;summary.recall_status=ctl.recall_report.text;summary.recall_short=ctl.recall_report.brief;summary.recall_metres=gathering_range();
  SofUiGuest guests[SOF_UI_MAX_RESIDENTS];size_t roster=sof_native_resident_count();
  if(roster>SOF_UI_MAX_RESIDENTS)roster=SOF_UI_MAX_RESIDENTS;
  for(size_t i=0;i<roster;i++){
   uint32_t npc=sof_native_resident_id(i);
   guests[i]=(SofUiGuest){npc,sof_native_resident_name(npc),auto_guest_included(npc),resident(r,nr,npc)!=NULL};
  }
  summary.guests=guests;summary.guest_count=roster;summary.guest_list_valid=ctl.guest_list_valid;
  lv_summary(&summary,s.selected_npc_id);
  if(ctl.travel.deadline||ctl.returning.count)summary.wardrobe_busy=true;
  sof_ui_update(w,s.selected_npc_id,&summary);
  update_staff_hint(s,a,na,r,nr);
 }
 if((open_from_f8||alternate_menu)&&!panel.visible&&ctl.ui_ready&&!sof_preset_dialog_active()){SofTargetView hover;
  bool at_chair=open_from_f8&&!sof_ui_is_open()&&world_bound(s)&&s.authorized&&sof_native_hovered_chair(&hover)&&near_musician_chair(w,hover.entity);
  if(!sof_ui_is_open())capture_ui_target(w);
  if(!at_chair||!sof_ui_open_chair(w,hover.entity))sof_ui_toggle(w);
 }
 ctl.menu_down=menu;
}
