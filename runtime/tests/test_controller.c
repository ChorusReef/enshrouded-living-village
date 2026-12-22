/* Integrated offline bridge harness. No game process, live saves or input calls.
 * Real controller, target model, content parser, UI and assignment-pool code;
 * native worker completion and the EMF ECS boundary are explicitly simulated. */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include "../native/runtime_api.h"
#include "../native/engine_build.h"
#include "world_fixture.h"
#include "../world_binding.h"
#include "../target_model.h"
#include "../ui/preset_dialog.h"
#include "../music/shared-source/audio_settings.h"

static unsigned checks;
#define CHECK(x) do { ++checks; if(!(x)){fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#x);exit(1);} } while(0)
#define NPC_A 2051296717u
#define NPC_B 974506154u
#define ENTITY_A 101u
#define ENTITY_B 102u
#define PLAYER 1u
#define CHAIR_A 201u
#define CHAIR_B 202u
#define CHAIR_C 203u
#define WORLD ((EmfWorld*)(uintptr_t)0x1234)

typedef struct {uint32_t entity;int64_t stamp;uint8_t setup[SOF_CHAIR_TEMPLATE_SIZE],transform[SOF_CURRENT_TRANSFORM_SIZE],dynamic[SOF_CHAIR_DYNAMIC_SIZE];} MockChair;
static struct {
 EmfApi api;
 unsigned rename_slot;bool rename_save,rename_cancelled;
 SofAssignmentPool pool;
 SofResidentView residents[2];
 MockChair chairs[4];size_t chair_count;
 uint8_t player_transform[56],header[28];
 uint8_t guest_transform[56],guest_home[48],guest_state[136],guest_common[1688],guest_identity[456];
 uint8_t guest_dialog[96],guest_group[168];
 SofFestivalMark last_mark;
 EmfTeleport last_turn;
 unsigned turns,finishes;
 bool guest_snapshot_available;
 bool barrel_alive,barrel_foreign;uint8_t barrel_effect[20],barrel_tag;unsigned barrel_spawns,barrel_shots,barrel_confetti,barrel_removals;
 unsigned guest_moves;
 SofGuestMove last_guest_move;
 bool aiming,confirm_auto,f8,menu_letter,menu_control,menu_alt;
 SofPoint aim_center;
 unsigned entity_scans;
 uint64_t now;
 uint64_t load_generation;
 uint64_t manual_generation;
 unsigned departure_calls,cancel_departure_calls;bool departure_refuse,departure_none,native_seat_not_ready;
 unsigned stale_calls;bool stale_refuse;
 uint32_t departures[SOF_MAX_ASSIGNMENTS];
 uint32_t departure_chairs[SOF_MAX_ASSIGNMENTS];
 double day_hour;
 int64_t ecs_now;
 bool authorized,header_present,foreground,staff_active,cursor_target,menu_pointer,cursor_read_fails;uint16_t configured_slot;
 char hud[5][161];unsigned hud_calls;
 unsigned seat_calls,release_calls,arm_calls,select_calls,authorize_calls,header_reads,fail_seat_call,extra_enumerations;
 uint32_t authorized_session;uint16_t authorized_slot;bool authorized_value;
 unsigned window_opens,window_updates,window_closes;
 uint32_t marked_chair;
 unsigned audio_duration,audio_plays,audio_stops,audio_gain_updates;bool audio_ok,audio_gain_ok,audio_active,player_position_missing;float audio_gain;
 unsigned song_durations[15],stars_ms[5];wchar_t last_audio_path[260];
 unsigned stem_checks;
 bool missing_stem,refuse_cue;
 int64_t festival_version,stars_version;
 uint32_t festival_tick;
 char festival_message[65];
 unsigned song_cues,stop_cues,bow_cues;
 SofAudioLevels audio_levels;bool audio_settings_ok;
 char last_log[512],last_reply[512],directory[MAX_PATH];
} mock;

static bool mock_world_load(const wchar_t*directory,uint16_t slot,SofWorldSetup*out){
 (void)directory;memset(out,0,sizeof *out);if(slot!=mock.configured_slot||!slot||slot>255)return false;
 out->configured=true;out->slot=slot;snprintf(out->identity,sizeof out->identity,"%s",SOF_BOUND_IDENTITY);snprintf(out->label,sizeof out->label,"Local world fixture");
 snprintf(out->content_file,sizeof out->content_file,"%s/residents.json",mock.directory);
 CHECK(MultiByteToWideChar(CP_UTF8,0,out->content_file,-1,out->content_file_w,SOF_WORLD_PATH)>0);
 return true;
}
static bool mock_world_header(const SofWorldSetup*world){
 if(!world||!world->configured||!mock.header_present)return false;mock.header_reads++;
 return sof_world_header_matches(mock.header,sizeof mock.header,world->identity);
}
static ULONGLONG WINAPI mock_ticks(void){return mock.now;}
static HWND WINAPI mock_foreground(void){return NULL;}
static DWORD WINAPI mock_window_process(HWND window,LPDWORD process){(void)window;*process=mock.foreground?1:2;return 0;}
static DWORD WINAPI mock_current_process(void){return 1;}
static SHORT WINAPI mock_async_key(int key){
 return ((key==VK_F9&&mock.confirm_auto)||(key==VK_F8&&mock.f8)||
         (key=='M'&&mock.menu_letter)||(key==VK_CONTROL&&mock.menu_control)||
         (key==VK_LMENU&&mock.menu_alt))?(SHORT)0x8000:0;
}
static BOOL WINAPI mock_cursor_info(PCURSORINFO cursor){
 CHECK(cursor&&cursor->cbSize==sizeof *cursor);
 if(mock.cursor_read_fails)return FALSE;
 cursor->flags=mock.menu_pointer?CURSOR_SHOWING:0;return TRUE;
}

/* Redirect only this included translation unit's platform boundary. content.c
 * stays separate, so its file roundtrips still exercise the real atomic writer. */
#define sof_world_load mock_world_load
#define sof_world_verify_header mock_world_header
#define GetTickCount64 mock_ticks
#define GetForegroundWindow mock_foreground
#define GetWindowThreadProcessId mock_window_process
#define GetCurrentProcessId mock_current_process
#define GetAsyncKeyState mock_async_key
#define GetCursorInfo mock_cursor_info
static bool mock_prompt_open(unsigned slot,const char*name){
 if(mock.rename_slot||!name)return false;mock.rename_slot=slot;mock.rename_save=mock.rename_cancelled=false;return true;
}
static bool mock_prompt_active(void){return mock.rename_slot!=0;}
static void mock_prompt_cancel(void){mock.rename_cancelled=true;}
static int mock_prompt_poll(unsigned*slot,char name[SOF_UI_PRESET_NAME_BYTES]){
 if(mock.rename_cancelled){mock.rename_slot=0;return 0;}
 if(!mock.rename_save)return 0;
 *slot=mock.rename_slot;mock.rename_slot=0;snprintf(name,SOF_UI_PRESET_NAME_BYTES,"Winter feast");return 1;
}
#define sof_preset_dialog_open mock_prompt_open
#define sof_preset_dialog_active mock_prompt_active
#define sof_preset_dialog_cancel mock_prompt_cancel
#define sof_preset_dialog_poll mock_prompt_poll
#define SOF_AUDIENCE_MOCK 1
#include "../controller.c"
#undef sof_world_load
#undef sof_world_verify_header
#undef GetTickCount64
#undef GetForegroundWindow
#undef GetWindowThreadProcessId
#undef GetCurrentProcessId
#undef GetAsyncKeyState
#undef GetCursorInfo

static MockChair *mock_chair(uint32_t entity){for(size_t i=0;i<mock.chair_count;i++)if(mock.chairs[i].entity==entity)return &mock.chairs[i];return NULL;}
static uint32_t chair_owner(uint32_t chair){uint32_t owner=0;MockChair *c=mock_chair(chair);if(c)memcpy(&owner,c->dynamic+24,4);return owner;}
static void set_owner(uint32_t chair,uint32_t owner){MockChair *c=mock_chair(chair);CHECK(c!=NULL);memcpy(c->dynamic+24,&owner,4);}
static void set_position(uint8_t transform[56],double x,double y,double z){int64_t p[3]={(int64_t)(x*4294967296.0),(int64_t)(y*4294967296.0),(int64_t)(z*4294967296.0)};float q[4]={0,0,0,1};memset(transform,0,56);memcpy(transform,p,24);memcpy(transform+24,q,16);}
static void mock_log(const char *mod,const char *fmt,...){(void)mod;va_list ap;va_start(ap,fmt);vsnprintf(mock.last_log,sizeof mock.last_log,fmt,ap);va_end(ap);}
static void mock_reply(const char *fmt,...){va_list ap;va_start(ap,fmt);vsnprintf(mock.last_reply,sizeof mock.last_reply,fmt,ap);va_end(ap);}
static uint32_t mock_player(void){return PLAYER;}
static uint8_t mock_world_kind(EmfWorld*w){CHECK(w==WORLD);return EMF_WORLD_SERVER;}
static int64_t mock_ecs_time(EmfWorld*w){CHECK(w==WORLD);return mock.ecs_now;}
static void *mock_component(EmfWorld *w,uint32_t hash,uint32_t entity,uint64_t *size){
 CHECK(w==WORLD);*size=0;if(entity==PLAYER&&hash==SOF_CURRENT_TRANSFORM_HASH){if(mock.player_position_missing)return NULL;*size=56;return mock.player_transform;}
 if(entity==6029&&hash==0x6f47ade9u){*size=sizeof mock.guest_group;return mock.guest_group;}
 if(entity==7001&&mock.barrel_alive){
  if(hash==0x84b628aeu){*size=20;return mock.barrel_effect;}
  if(hash==1105623274u&&!mock.barrel_foreign){*size=1;return &mock.barrel_tag;}
  if(hash==SOF_CURRENT_TRANSFORM_HASH){*size=56;return mock.player_transform;}
 }
 if(entity==ENTITY_A&&mock.guest_snapshot_available){
  if(hash==SOF_CURRENT_TRANSFORM_HASH){*size=sizeof mock.guest_transform;return mock.guest_transform;}
  if(hash==SOF_NPC_SAVED_HASH){*size=sizeof mock.guest_home;return mock.guest_home;}
  if(hash==SOF_NPC_DYNAMIC_HASH){*size=sizeof mock.guest_state;return mock.guest_state;}
  if(hash==SOF_NPC_COMMON_HASH){*size=sizeof mock.guest_common;return mock.guest_common;}
  if(hash==645485508u){*size=sizeof mock.guest_dialog;return mock.guest_dialog;}
 }
 MockChair *c=mock_chair(entity);if(!c)return NULL;
 if(hash==1480156067u&&c->stamp){*size=sizeof c->stamp;return &c->stamp;}
 if(hash==SOF_CURRENT_TRANSFORM_HASH){*size=56;return c->transform;}if(hash==SOF_CHAIR_DYNAMIC_HASH){*size=SOF_CHAIR_DYNAMIC_SIZE;return c->dynamic;}return NULL;
}
static void *mock_template(EmfWorld *w,uint32_t hash,uint32_t entity,uint64_t *size){CHECK(w==WORLD);*size=0;MockChair *c=mock_chair(entity);
 if(c&&entity==mock.marked_chair&&hash==1507595773u){
  static uint8_t tag[]={0xd6,0x04,0x7c,0x03,0xf8,0x6e,0x97,0x4e,0x95,0xb9,0x64,0xe0,0x5e,0x23,0x6a,0x04};
  *size=sizeof tag;return tag;
 }
 if(c&&hash==SOF_CHAIR_TEMPLATE_HASH){*size=68;return c->setup;}if(entity==ENTITY_A&&hash==SOF_NPC_TEMPLATE_HASH&&mock.guest_snapshot_available){*size=sizeof mock.guest_identity;return mock.guest_identity;}return NULL;}
static void mock_each(EmfWorld *w,EmfEntityCallback cb,void *user){CHECK(w==WORLD);mock.entity_scans++;for(size_t i=0;i<mock.chair_count;i++)cb(mock.chairs[i].entity,user);for(unsigned i=0;i<mock.extra_enumerations;i++)cb(CHAIR_A,user);}
static bool mock_register(const char *name,const char *help,EmfCommandCallback cb,void *user){(void)name;(void)help;(void)cb;(void)user;return true;}
static EmfWindowDef opened_window;
static bool mock_open_window(const EmfWindowDef *def){CHECK(def&&def->size==sizeof *def);opened_window=*def;mock.window_opens++;return true;}
static bool mock_update_window(const EmfWindowDef *def){CHECK(def&&def->size==sizeof *def);mock.window_updates++;return true;}
static bool mock_close_window(const char *id){CHECK(id&&*id);mock.window_closes++;return true;}
static bool mock_hud(const char *id,const char *text,uint32_t place,uint32_t rgba){(void)rgba;if(!strcmp(id,"resident_controls.auto_seat"))return true;unsigned i=99;CHECK(sscanf(id,"resident_controls.hint.%u",&i)==1&&i<5);CHECK(place==EMF_HUD_BOTTOM_LEFT);snprintf(mock.hud[i],sizeof mock.hud[i],"%s",text);mock.hud_calls++;return true;}

const EmfApi *sof_native_api(void){return &mock.api;}
void sof_native_authorize(uint32_t session,uint16_t slot,bool allowed){mock.authorize_calls++;mock.authorized_session=session;mock.authorized_slot=slot;mock.authorized_value=allowed;mock.authorized=allowed&&session==mock.pool.session&&slot==mock.pool.slot&&slot>0&&slot<=255;if(mock.authorized)mock.pool.bound_slot=slot;if(!mock.authorized){mock.pool.armed=false;sof_pool_release_all(&mock.pool);}}
void sof_native_gathering_bedtime(bool ignore){mock.pool.ignore_gathering_bedtime=ignore;}
void sof_native_mark_gathering(uint32_t npc,uint32_t chair,uint64_t origin,bool invite_from_bed){
 SofAssignment*a=sof_pool_find(&mock.pool,npc);if(a&&a->request.chair==chair&&a->origin_tag==origin){a->gathering_member=true;a->invite_from_bed=invite_from_bed;}
}
bool sof_native_arm(bool on){mock.arm_calls++;if(on&&(!mock.authorized||mock.pool.slot!=mock.pool.bound_slot||!mock.pool.slot||mock.pool.slot>255||!mock.pool.session))return false;if(!on)sof_pool_release_all(&mock.pool);mock.pool.armed=on;return true;}
bool sof_native_select(uint32_t npc){mock.select_calls++;if(!mock.authorized||!sof_pool_allowed(&mock.pool)||(npc!=NPC_A&&npc!=NPC_B))return false;return true;}
bool sof_native_seat_tagged(uint32_t npc,uint32_t chair,uint64_t tag,unsigned recall_metres){mock.seat_calls++;if(mock.seat_calls==mock.fail_seat_call||!mock.authorized)return false;return sof_pool_request_tagged(&mock.pool,npc,chair,mock.now,tag,recall_metres)==SOF_POOL_OK;}
bool sof_native_audience_seat(uint32_t npc,uint32_t actor,uint32_t chair,uint64_t tag,unsigned range,bool overnight){
 if(!sof_native_seat_tagged(npc,chair,tag,range))return false;
 sof_native_mark_gathering(npc,chair,tag,overnight);
 sof_pool_find(&mock.pool,npc)->audience_actor=actor;
 return true;
}
void sof_native_festival_mark(const SofFestivalMark*mark){
 mock.last_mark=mark?*mark:(SofFestivalMark){0};
 if(mark&&mark->prepare)mock.finishes++;
}
bool sof_native_stage_seat(uint32_t npc,uint32_t actor,uint32_t chair,uint64_t tag,unsigned range){
 if(!sof_native_seat_tagged(npc,chair,tag,range))return false;
 sof_pool_find(&mock.pool,npc)->stage_actor=actor;
 return true;
}
bool sof_native_seat(uint32_t npc,uint32_t chair){return sof_native_seat_tagged(npc,chair,0,0);}
bool sof_native_move_guest(const SofGuestMove*move){mock.last_guest_move=*move;mock.guest_moves++;return true;}
void sof_native_end_visit(uint32_t npc){CHECK(npc==NPC_A);}
bool sof_native_aim_floor(SofPoint*out){*out=mock.aim_center;return mock.aiming;}
void sof_native_release(uint32_t npc){mock.release_calls++;sof_pool_release(&mock.pool,npc,false);}
void sof_native_release_all(void){mock.release_calls++;sof_pool_release_all(&mock.pool);}
bool sof_native_is_seated_in_chair(uint32_t npc,uint32_t chair){(void)npc;(void)chair;return !mock.native_seat_not_ready;}
bool sof_native_observe_seated_in_chair(uint32_t npc,uint32_t chair){return sof_native_is_seated_in_chair(npc,chair);}
SofCurrentSeatReleaseResult sof_native_release_current_seat(uint32_t npc){CHECK(mock.departure_calls<SOF_MAX_ASSIGNMENTS);mock.departures[mock.departure_calls++]=npc;return mock.departure_refuse?SOF_CURRENT_SEAT_REFUSED:mock.departure_none?SOF_CURRENT_SEAT_NONE:SOF_CURRENT_SEAT_QUEUED;}
SofCurrentSeatReleaseResult sof_native_release_chair_lease(uint32_t npc,uint32_t chair){CHECK(mock.departure_calls<SOF_MAX_ASSIGNMENTS);mock.departure_chairs[mock.departure_calls]=chair;return sof_native_release_current_seat(npc);}
void sof_native_cancel_current_seat_releases(void){mock.cancel_departure_calls++;}
SofStaleSeatResult sof_native_release_stale_seat(uint32_t chair){(void)chair;mock.stale_calls++;return mock.stale_refuse?SOF_STALE_SEAT_REFUSED:SOF_STALE_SEAT_QUEUED;}
size_t sof_native_assignments(SofAssignmentView *out,size_t capacity){
 size_t count=0;for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){const SofAssignment *a=&mock.pool.items[i];if(!a->used)continue;if(out&&count<capacity){SofAssignmentView *v=&out[count];memset(v,0,sizeof *v);v->npc_id=a->npc_id;v->entity=a->request.npc;v->chair=a->request.chair;v->status=a->status;v->kind=a->kind;v->gathering_member=a->gathering_member;v->origin_tag=a->origin_tag;v->failure_reason=a->failure_reason;v->x=a->position.x;v->y=a->position.y;v->z=a->position.z;snprintf(v->name,sizeof v->name,"%s",sof_native_resident_name(a->npc_id));v->sleep_hour=22;v->wake_hour=6;}count++;}return count;
}
SofNativeStatus sof_native_status(void){SofNativeStatus s={.session=mock.pool.session,.slot=mock.pool.slot,.load_generation=mock.load_generation,.manual_generation=mock.manual_generation,.armed=mock.pool.armed,.authorized=mock.authorized,.day_hour=mock.day_hour,.selected_npc_id=NPC_A};for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++)if(sof_assignment_live(&mock.pool.items[i]))s.live_count++;return s;}
size_t sof_native_residents(SofResidentView *out,size_t capacity){size_t count=capacity<2?capacity:2;if(out)memcpy(out,mock.residents,count*sizeof *out);return 2;}
bool sof_native_target_at_cursor(SofTargetView *out){if(!out||!mock.cursor_target)return false;*out=(SofTargetView){.entity=CHAIR_A,.owner=chair_owner(CHAIR_A),.available=true};return true;}
bool sof_native_seat_at_cursor(uint32_t npc){return sof_native_seat(npc,CHAIR_A);}
bool sof_native_hovered_chair(SofTargetView *out){return sof_native_target_at_cursor(out);}
uint32_t sof_native_staff_choice(void){return mock.staff_active?NPC_A:0;}
const char *sof_native_failure_reason(uint32_t reason){(void)reason;return "Native chair diagnostic";}
size_t sof_native_resident_count(void){return 2;}
uint32_t sof_native_resident_id(size_t i){return i==0?NPC_A:i==1?NPC_B:0;}
const char *sof_native_resident_name(uint32_t npc){return npc==NPC_A?"Gabrielle Fairburn":npc==NPC_B?"Emily Fray":npc==SOF_VALORY_ID?"Valory":"unknown";}
SofAudioPartState sof_audio_part_state(const wchar_t*path,unsigned duration_ms){
 static const wchar_t*const names[]={L"lute-16.wav",L"lute-16-Flute.wav",L"lute-16-Hangdrum.wav",
                                     L"lute-16-DounDoun.wav",L"lute-16-Harp.wav"};
 const wchar_t*name=wcsrchr(path,L'\\');
 CHECK(name&&duration_ms==60000);
 for(unsigned i=0;i<5;i++)if(!wcscmp(name+1,names[i]))
  return !mock.stars_ms[i]?SOF_PART_MISSING:mock.stars_ms[i]==duration_ms?SOF_PART_READY:SOF_PART_INVALID;
 CHECK(false);return SOF_PART_INVALID;
}
unsigned sof_audio_preview_duration_ms(const wchar_t*path){
 CHECK(path&&*path);
 unsigned id=0;const wchar_t*name=wcsrchr(path,L'\\');
 if(name&&!wcscmp(name,L"\\lute-16.wav"))return mock.stars_ms[0];
 if(name&&swscanf(name,L"\\lute-%u",&id)==1&&id>=1&&id<=15){
  if(name[8]==L'-'){
   static const wchar_t*const ends[]={L"-Flute.wav",L"-Hangdrum.wav",L"-DounDoun.wav",L"-Harp.wav"};
   unsigned slot=0;while(slot<4&&wcscmp(name+8,ends[slot]))slot++;
   CHECK(slot<4);mock.stem_checks++;
   if(mock.missing_stem&&id==15&&slot==3)return 0;
  }
  return mock.song_durations[id-1];
 }
 return name&&!wcscmp(name,L"\\lute-preview.wav")?mock.audio_duration:0;
}
bool sof_audio_settings_current(uint64_t now,bool force,SofAudioLevels*out){(void)now;(void)force;*out=mock.audio_settings_ok?mock.audio_levels:(SofAudioLevels){0};return mock.audio_settings_ok;}
bool sof_audio_preview_play(const wchar_t*path,float gain){CHECK(path&&*path&&isfinite(gain)&&gain>=0&&gain<=.30f);mock.audio_plays++;mock.audio_gain=gain;mock.audio_active=mock.audio_ok;wcscpy(mock.last_audio_path,path);return mock.audio_ok;}
bool sof_audio_preview_set_gain(float gain){CHECK(isfinite(gain)&&gain>=0&&gain<=.30f);mock.audio_gain_updates++;if(!mock.audio_gain_ok)return false;mock.audio_gain=gain;return true;}
bool sof_audio_band_gain(unsigned slot,const wchar_t*path,float gain){CHECK(slot<4&&path&&gain>=0);return true;}
uint32_t sof_audio_preview_error(void){return 0x80004005u;}
void sof_audio_preview_stop(void){if(mock.audio_active)mock.audio_stops++;mock.audio_active=false;}

static void set_hour(double hour){mock.day_hour=hour;}
static SofAssignment *held(uint32_t npc,uint32_t chair,uint64_t tag){
 CHECK(sof_native_seat_tagged(npc,chair,tag,0));SofAssignment *a=sof_pool_find(&mock.pool,npc);CHECK(a!=NULL);a->request.npc=npc==NPC_A?ENTITY_A:ENTITY_B;a->status=SOF_STATUS_HOLDING;a->action=SOF_ACTION_NONE;set_owner(chair,a->request.npc);return a;
}
static void promote(uint32_t npc){SofAssignment *a=sof_pool_find(&mock.pool,npc);CHECK(a&&sof_assignment_live(a));a->request.npc=npc==NPC_A?ENTITY_A:ENTITY_B;a->status=SOF_STATUS_HOLDING;a->action=SOF_ACTION_NONE;set_owner(a->request.chair,a->request.npc);}
static void finish_release(uint32_t npc){SofAssignment *a=sof_pool_find(&mock.pool,npc);CHECK(a!=NULL);CHECK(a->status==SOF_STATUS_RELEASE_PENDING||a->status==SOF_STATUS_RELEASED);set_owner(a->request.chair,0);sof_pool_finish(a,SOF_STATUS_RELEASED);}
static SofScene make_scene(const char *key,uint32_t npc,uint32_t chair){
 SofScene s={0};snprintf(s.id,sizeof s.id,"%s",key);snprintf(s.name,sizeof s.name,"%s",key);s.assignment_count=1;s.assignments[0].npc_id=npc;SofTargetCandidate d;CHECK(describe_chair(WORLD,chair,&d));s.assignments[0].target=d.saved;return s;
}
static void add_scene(const SofScene *s){char error[256];CHECK(sof_scene_put(&ctl.content,s,error,sizeof error));}
static void clear_call_counts(void){mock.seat_calls=mock.release_calls=mock.arm_calls=mock.select_calls=0;mock.fail_seat_call=0;}
static void reset(void){
 char directory[MAX_PATH];snprintf(directory,sizeof directory,"%s",mock.directory);music_stop();sof_ui_close();memset(&mock,0,sizeof mock);snprintf(mock.directory,sizeof mock.directory,"%s",directory);memset(&ctl,0,sizeof ctl);
 mock.api.size=sizeof mock.api;mock.api.version=EMF_API_VERSION;mock.api.log=mock_log;mock.api.command_reply=mock_reply;mock.api.local_player=mock_player;mock.api.get_component=mock_component;mock.api.get_template_component=mock_template;mock.api.for_each_entity=mock_each;mock.api.register_command=mock_register;mock.api.window_open=mock_open_window;mock.api.window_update=mock_update_window;mock.api.window_close=mock_close_window;mock.api.hud_set=mock_hud;
 mock.api.ecs_time_ns=mock_ecs_time;mock.ecs_now=120000000000LL;
 mock.api.world_kind=mock_world_kind;
 mock.configured_slot=8;mock.now=100000;mock.authorized=true;mock.header_present=true;mock.cursor_target=true;sof_pool_reset(&mock.pool,17,8,8,true);mock.chair_count=3;
 mock.audio_duration=15000;mock.audio_ok=mock.audio_gain_ok=true;mock.audio_settings_ok=true;mock.audio_levels=(SofAudioLevels){1,1,1};sof_music_catalogue_load(&ctl.songs,L"private");
 for(size_t i=0;i<mock.chair_count;i++){mock.chairs[i].entity=CHAIR_A+(uint32_t)i;mock.chairs[i].setup[3]=1;mock.chairs[i].dynamic[0]=1;set_position(mock.chairs[i].transform,1+2*(double)i,0,0);}set_position(mock.player_transform,0,0,0);
 for(size_t i=0;i<2;i++){mock.residents[i]=(SofResidentView){.npc_id=i?NPC_B:NPC_A,.entity=i?ENTITY_B:ENTITY_A,.spawned=true,.sleep_hour=22,.wake_hour=6};snprintf(mock.residents[i].name,sizeof mock.residents[i].name,"%s",sof_native_resident_name(mock.residents[i].npc_id));}set_hour(8);
 const char *identity=SOF_BOUND_IDENTITY;memcpy(mock.header,"SV2C",4);for(size_t i=0;i<16;i++){unsigned byte=0;CHECK(sscanf(&identity[i*2],"%2x",&byte)==1);mock.header[12+i]=(uint8_t)byte;}
 ctl.api=&mock.api;ctl.initialized=true;ctl.bound=true;ctl.session=17;ctl.slot=8;sof_content_init(&ctl.content);snprintf(ctl.content.world.provider,sizeof ctl.content.world.provider,"%s",SOF_BOUND_PROVIDER);ctl.content.world.slot=8;snprintf(ctl.content.world.identity,sizeof ctl.content.world.identity,"%s",SOF_BOUND_IDENTITY);snprintf(ctl.config_path,sizeof ctl.config_path,"%s/residents.json",mock.directory);mock_world_load(L"",8,&ctl.world);
 char setup_error[256]={0};bool saved=sof_content_save(&ctl.content,ctl.config_path,setup_error,sizeof setup_error);
 if(!saved)fprintf(stderr,"Fixture write failed at %s (%s)\n",ctl.config_path,setup_error);
 CHECK(saved);
 SofUiHost host={.dispatch=dispatch,.status=status_text,.window_id="resident_controls.test",.close_key=VK_F8,.player_closed=player_closed_menu};ctl.ui_ready=sof_ui_init(&mock.api,&host);CHECK(ctl.ui_ready);
 ctl.guests.all=true;ctl.guest_list_valid=true;
 mock.aim_center=(SofPoint){3,0,0};
}
static void configure_schedule(void){
 SofScene a=make_scene("breakfast",NPC_A,CHAIR_A),b=make_scene("lunch",NPC_A,CHAIR_B);add_scene(&a);add_scene(&b);ctl.content.schedule_count=2;ctl.content.schedule[0]=(SofSchedule){.id="breakfast-time",.scene_id="breakfast",.start_hour=8,.end_hour=9};ctl.content.schedule[1]=(SofSchedule){.id="lunch-time",.scene_id="lunch",.start_hour=12,.end_hour=13};ctl.content.schedule_enabled=true;ctl.routines=true;
}
static void test_scene_preflight(void){
 reset();SofScene scene=make_scene("pair",NPC_A,CHAIR_A);SofScene second=make_scene("second",NPC_B,CHAIR_B);scene.assignments[1]=second.assignments[0];scene.assignment_count=2;
 for(unsigned mode=0;mode<6;mode++){
  reset();SofScene saved=scene;
  switch(mode){
  case 0:set_owner(CHAIR_B,999);break;
  case 1:mock.chairs[1].dynamic[0]=0;break;
  case 2:mock.residents[1].spawned=false;break;
  case 3:mock.chair_count=4;mock.chairs[3]=mock.chairs[1];mock.chairs[3].entity=204;break;
 case 4:scene.assignments[1].target.position[0]=30;break;
 case 5:scene.assignments[1].target.radius=0;break;
  }
  SofScene before=scene;CHECK(recall_scene(WORLD,&scene,0,0));CHECK(mock.seat_calls==1&&!mock.release_calls&&!mock.departure_calls);
  CHECK(!sof_pool_find(&mock.pool,NPC_B)&&strstr(ctl.recall_report.text,"1 unsuccessful"));
  CHECK(ctl.recall_report.rows[1].outcome==RECALL_FAILED&&memcmp(&scene,&before,sizeof scene)==0);
  if(mode==4)CHECK(strstr(ctl.recall_report.text,"outside the distance limit"));
  if(mode==5)CHECK(strstr(ctl.recall_report.text,"saved chair information is invalid"));
  scene=saved;
 }
 reset();
 mock.extra_enumerations=NEAR_CHAIRS;CHECK(!recall_scene(WORLD,&scene,0,0));CHECK(mock.seat_calls==0);mock.extra_enumerations=0;
 CHECK(strstr(ctl.recall_report.text,"Too many nearby chairs"));
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(mock.seat_calls==2);CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_A);CHECK(sof_pool_find(&mock.pool,NPC_B)->request.chair==CHAIR_B);
 promote(NPC_A);promote(NPC_B);clear_call_counts();CHECK(recall_scene(WORLD,&scene,0,0));CHECK(mock.seat_calls==0);
 sof_native_release(NPC_A);CHECK(sof_pool_find(&mock.pool,NPC_A)->status==SOF_STATUS_RELEASE_PENDING);CHECK(!recall_scene(WORLD,&scene,NPC_A,0));CHECK(mock.seat_calls==0);CHECK(strstr(ctl.status,"finish releasing")!=NULL);
 reset();held(NPC_B,CHAIR_C,0);clear_call_counts();CHECK(recall_scene(WORLD,&scene,0,0));CHECK(mock.seat_calls==1&&!mock.release_calls);CHECK(sof_pool_find(&mock.pool,NPC_B)->request.chair==CHAIR_C);
 reset();mock.fail_seat_call=2;CHECK(recall_scene(WORLD,&scene,0,0));CHECK(mock.seat_calls==2);CHECK(sof_assignment_live(sof_pool_find(&mock.pool,NPC_A))&&!mock.release_calls);
 reset();mock.fail_seat_call=1;CHECK(recall_scene(WORLD,&scene,0,0));
 CHECK(mock.seat_calls==2&&!sof_pool_find(&mock.pool,NPC_A)&&sof_assignment_live(sof_pool_find(&mock.pool,NPC_B))&&!mock.release_calls);
 CHECK(strstr(ctl.recall_report.text,"Gabrielle Fairburn: seat request refused"));
 promote(NPC_B);clear_call_counts();CHECK(recall_scene(WORLD,&scene,0,0));
 CHECK(mock.seat_calls==1&&!mock.release_calls&&sof_pool_find(&mock.pool,NPC_B)->status==SOF_STATUS_HOLDING);
 /* Different saved positions can still resolve to the same physical chair. */
 reset();scene.assignments[1].target=scene.assignments[0].target;scene.assignments[1].target.position[0]+=.05;
 CHECK(!recall_scene(WORLD,&scene,0,0));CHECK(!mock.seat_calls&&!mock.departure_calls);
 CHECK(strstr(ctl.recall_report.text,"2 unsuccessful")&&strstr(ctl.recall_report.text,"another saved seat"));
}
static void test_recall_feedback(void){
 reset();SofScene scene=make_scene("pair",NPC_A,CHAIR_A),other=make_scene("other",NPC_B,CHAIR_B);
 scene.assignments[1]=other.assignments[0];scene.assignment_count=2;
 mock.residents[1].sleep_hour=7;mock.residents[1].wake_hour=9;
 add_scene(&scene);SofUiRequest recall={.action=SOF_UI_SCENE_RECALL,.key="pair"};
 CHECK(dispatch(WORLD,&recall,NULL));execute(WORLD,&ctl.intents[0]);
 CHECK(strstr(ctl.recall_report.text,"0 seated, 1 skipped for bedtime, 0 unsuccessful, 1 waiting"));
 promote(NPC_A);SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);
 observe_recall_report(&ctl.recall_report,a,na,mock.residents,2,mock.day_hour);
 CHECK(!strcmp(ctl.recall_report.text,"Recall: 1 seated, 1 skipped for bedtime, 0 unsuccessful"));
 CHECK(sof_scene_find(&ctl.content,"pair")->assignment_count==2);
 reset();CHECK(recall_scene(WORLD,&scene,0,0));promote(NPC_A);
 SofAssignment *failed=sof_pool_find(&mock.pool,NPC_B);failed->failure_reason=SOF_REASON_SUMMON_TIMEOUT;sof_pool_finish(failed,SOF_STATUS_FAILED);
 na=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);observe_recall_report(&ctl.recall_report,a,na,mock.residents,2,mock.day_hour);
 CHECK(strstr(ctl.recall_report.text,"1 seated, 0 skipped for bedtime, 1 unsuccessful")&&strstr(ctl.recall_report.text,"Emily Fray"));
}
static void test_gathering_range(void){
 const struct {unsigned choice;double x,y;bool in_range;} cases[]={
  {0,15,20,true},{0,15,20.25,false},
  {10,6,8,true},{10,6,8.25,false},
  {25,15,20,true},{25,15,20.25,false}
 };
 for(size_t i=0;i<sizeof cases/sizeof cases[0];i++){
  reset();set_position(mock.chairs[0].transform,cases[i].x,cases[i].y,0);
  SofScene scene=make_scene("range",NPC_A,CHAIR_A);add_scene(&scene);
  if(cases[i].choice){
   SofUiRequest setting={.action=SOF_UI_SET_RECALL_RANGE,.recall_metres=cases[i].choice};
   CHECK(dispatch(WORLD,&setting,NULL));execute(WORLD,&ctl.intents[--ctl.pending]);
  }
  const unsigned range=cases[i].choice?cases[i].choice:25;
  CHECK(gathering_range()==range);
  CHECK(recall_scene(WORLD,&scene,0,0)==cases[i].in_range);
  SofAssignment *a=sof_pool_find(&mock.pool,NPC_A);
  if(cases[i].in_range)CHECK(a&&a->recall_metres==range);
  else CHECK(!a&&strstr(ctl.recall_report.text,"outside the distance limit"));
 }

 reset();ctl.recall_metres=50;set_position(mock.chairs[0].transform,15,20,0);
 CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));execute(WORLD,&ctl.intents[--ctl.pending]);
 CHECK(!mock.seat_calls&&strstr(ctl.status,"outside the distance limit"));
 SofScene scene=make_scene("range",NPC_A,CHAIR_A);
 CHECK(!recall_scene(WORLD,&scene,NPC_A,123)&&!mock.seat_calls);
 SofUiRequest invalid={.action=SOF_UI_SET_RECALL_RANGE,.recall_metres=50};
 CHECK(!dispatch(WORLD,&invalid,NULL)&&gathering_range()==50);

 for(unsigned missing_resident=0;missing_resident<2;missing_resident++){
  reset();ctl.recall_metres=50;set_position(mock.chairs[2].transform,30,30,0);
  SofScene wide=make_scene("wide",NPC_A,CHAIR_C),nearby=make_scene("near",NPC_B,CHAIR_B);
  wide.assignments[1]=nearby.assignments[0];wide.assignment_count=2;
  if(missing_resident)mock.residents[0].spawned=false;else mock.chair_count=2;
  CHECK(recall_scene(WORLD,&wide,0,0)&&mock.seat_calls==1);
  CHECK(!sof_pool_find(&mock.pool,NPC_A)&&sof_pool_find(&mock.pool,NPC_B)->request.chair==CHAIR_B);
  CHECK(strstr(ctl.recall_report.text,missing_resident?"resident is not loaded or active":"saved chair missing, moved, unloaded"));
 }

 /* Preserve the choice that started a handoff and limit repeated wide scans. */
 reset();ctl.recall_metres=50;set_position(mock.chairs[0].transform,30,30,0);
 scene=make_scene("wide",NPC_A,CHAIR_A);SofScene nearby=make_scene("near",NPC_B,CHAIR_B);
 scene.assignments[1]=nearby.assignments[0];scene.assignment_count=2;
 set_owner(CHAIR_A,ENTITY_B);set_owner(CHAIR_B,ENTITY_A);
 CHECK(recall_scene(WORLD,&scene,0,0)&&ctl.recall.active&&ctl.recall.recall_metres==50);
 ctl.recall_metres=10;set_owner(CHAIR_A,0);set_owner(CHAIR_B,0);
 mock.now+=100;recall_tick(WORLD,sof_native_status(),mock.now);CHECK(ctl.recall.active&&!mock.seat_calls);
 mock.now+=150;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==2&&sof_pool_find(&mock.pool,NPC_A)->recall_metres==50);
 bind_loaded_world(sof_native_status());CHECK(gathering_range()==25);
}
static void test_keys_capture_and_reload(void){
 reset();held(NPC_A,CHAIR_A,0);clear_call_counts();char key[80];memset(key,'a',47);key[47]=0;SofScene original=make_scene(key,NPC_B,CHAIR_B);snprintf(original.name,sizeof original.name,"Original long key");add_scene(&original);strcat(key,"-different");
 SofContent *before=(SofContent*)malloc(sizeof *before);CHECK(before!=NULL);*before=ctl.content;CHECK(!capture_scene(WORLD,key));CHECK(memcmp(before,&ctl.content,sizeof *before)==0);SofUiRequest q={.action=SOF_UI_SCENE_CAPTURE,.key=key};CHECK(!dispatch(WORLD,&q,NULL));CHECK(ctl.pending==0);q.key="bad key";CHECK(!dispatch(WORLD,&q,NULL));CHECK(ctl.pending==0);
 CHECK(capture_scene(WORLD,"quick"));CHECK(ctl.content.scene_count==2);const SofScene *saved=sof_scene_find(&ctl.content,"quick");CHECK(saved&&saved->assignment_count==1);CHECK(saved->assignments[0].npc_id==NPC_A);CHECK(!strcmp(saved->assignments[0].target.template_id,SOF_CHAIR_DESCRIPTOR));
 SofContent *disk=(SofContent*)malloc(sizeof *disk);CHECK(disk!=NULL);sof_content_init(disk);char error[256];CHECK(sof_content_load(disk,ctl.config_path,error,sizeof error));CHECK(sof_content_world_matches(disk,"local",8,SOF_BOUND_IDENTITY));CHECK(disk->scene_count==2);
 *before=ctl.content;FILE *f=fopen(ctl.config_path,"wb");CHECK(f!=NULL);CHECK(fwrite("{\"version\":",1,11,f)==11);CHECK(fclose(f)==0);ctl.routines=true;reload_config();CHECK(memcmp(before,&ctl.content,sizeof *before)==0);CHECK(ctl.routines);CHECK(strstr(ctl.status,"last good")!=NULL);
 strcpy(disk->world.identity,"another-world");CHECK(sof_content_save(disk,ctl.config_path,error,sizeof error));reload_config();CHECK(memcmp(before,&ctl.content,sizeof *before)==0);CHECK(strstr(ctl.status,"World binding")!=NULL);
 *disk=*before;disk->schedule_enabled=true;CHECK(sof_content_save(disk,ctl.config_path,error,sizeof error));reload_config();CHECK(!ctl.routines);CHECK(!ctl.content.schedule_enabled);CHECK(sof_pool_find(&mock.pool,NPC_A)->status==SOF_STATUS_HOLDING);
 free(disk);free(before);
}
static void test_preset_switch(void){
 reset();
 SofScene swap=make_scene("preset-2",NPC_A,CHAIR_B);
 SofScene other=make_scene("preset-1",NPC_B,CHAIR_A);
 swap.assignments[1]=other.assignments[0];swap.assignment_count=2;
 held(NPC_A,CHAIR_A,31);held(NPC_B,CHAIR_B,32);clear_call_counts();
 CHECK(recall_scene(WORLD,&swap,0,0)&&ctl.recall.active);
 CHECK(mock.release_calls==2&&!mock.seat_calls&&!mock.departure_calls);
 mock.now+=300;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.recall.active&&mock.release_calls==2&&!mock.seat_calls);
 finish_release(NPC_A);finish_release(NPC_B);
 mock.now+=300;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==2);
 CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_B);
 CHECK(sof_pool_find(&mock.pool,NPC_B)->request.chair==CHAIR_A);

 /* A skipped participant must not lose a seat to a dependent row. */
 reset();held(NPC_A,CHAIR_A,31);held(NPC_B,CHAIR_B,32);clear_call_counts();
 SofScene unavailable=swap;
 unavailable.assignments[1].target.position[0]=2000;
 CHECK(!recall_scene(WORLD,&unavailable,0,0));
 CHECK(!mock.release_calls&&!mock.departure_calls&&!mock.seat_calls);
 swap.assignment_count=1;
 CHECK(!recall_scene(WORLD,&swap,0,0));
 CHECK(!mock.release_calls&&!mock.departure_calls&&!mock.seat_calls);
 /* A stale second lease cannot cost either resident their current seat. */
 reset();held(NPC_A,CHAIR_A,31);held(NPC_B,CHAIR_C,32);clear_call_counts();
 set_owner(CHAIR_B,ENTITY_B);CHECK(!recall_scene(WORLD,&swap,0,0));
 CHECK(!mock.release_calls&&!mock.departure_calls&&!mock.seat_calls);
 set_owner(CHAIR_B,ENTITY_A);CHECK(!recall_scene(WORLD,&swap,0,0));
 CHECK(!mock.release_calls&&!mock.departure_calls&&!mock.seat_calls);
 reset();held(NPC_A,CHAIR_A,31);clear_call_counts();
 CHECK(recall_scene(WORLD,&swap,0,0)&&mock.release_calls==1);
 finish_release(NPC_A);
 held(NPC_A,CHAIR_C,99);clear_call_counts();
 mock.now+=300;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&!mock.seat_calls&&!mock.release_calls);
 CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_C);
}
static void test_numbered_presets(void){
 test_preset_switch();
 reset();
 SofScene quick=make_scene("quick",NPC_B,CHAIR_B),legacy=make_scene("manual",NPC_A,CHAIR_C);
 add_scene(&quick);add_scene(&legacy);
 for(size_t i=ctl.content.scene_count;i<SOF_CONTENT_LEGACY_SCENES;i++){
  snprintf(legacy.id,sizeof legacy.id,"manual-%zu",i);add_scene(&legacy);
 }
 CHECK(!sof_preset_number("preset-0")&&!sof_preset_number("preset-01")&&!sof_preset_number("preset-11"));
 CHECK(choose_auto_venue("preset-10")&&!strcmp(ctl.auto_scene.name,"Preset 10")&&!ctl.auto_scene.assignment_count);
 CHECK(!choose_auto_venue(""));
 mock.pool.armed=false;
 const char *args[]={"sof.preset.rename","10","Reading","Room"};
 preset_rename_command(WORLD,4,args,NULL);
 CHECK(ctl.pending==1);
 execute(WORLD,&ctl.intents[0]);ctl.pending=0;
 const SofScene *tenth=sof_scene_find(&ctl.content,"preset-10");
 CHECK(tenth&&!strcmp(tenth->name,"Reading Room")&&!tenth->assignment_count);
 CHECK(!strcmp(ctl.auto_scene.name,"Reading Room"));
 CHECK(!mock.seat_calls&&!mock.release_calls);
 char config[sizeof ctl.config_path];snprintf(config,sizeof config,"%s",ctl.config_path);
 snprintf(ctl.config_path,sizeof ctl.config_path,"%s/nonexistent-preset-fixture/residents.json",mock.directory);
 SofUiRequest failed_rename={.action=SOF_UI_SCENE_RENAME,.key="preset-10",.name="Rename Failure"};
 CHECK(dispatch(WORLD,&failed_rename,NULL));execute(WORLD,&ctl.intents[0]);ctl.pending=0;
 CHECK(strstr(ctl.status,"Preset name not saved")&&!strcmp(tenth->name,"Reading Room"));
 snprintf(ctl.config_path,sizeof ctl.config_path,"%s",config);
 SofUiRequest rename={.action=SOF_UI_SCENE_RENAME,.key="preset-1",.name="Dining Room"};
 CHECK(dispatch(WORLD,&rename,NULL));execute(WORLD,&ctl.intents[0]);ctl.pending=0;
 rename.name="  ";CHECK(!dispatch(WORLD,&rename,NULL));
 rename.name="A\nB";CHECK(!dispatch(WORLD,&rename,NULL));
 rename.key="quick";rename.name="Other";CHECK(!dispatch(WORLD,&rename,NULL));
 CHECK(sof_native_arm(true));
 held(NPC_A,CHAIR_A,0);clear_call_counts();
 CHECK(capture_scene(WORLD,"preset-1"));
 CHECK(save_resident_seat(WORLD,"preset-2",NPC_A));
 for(unsigned n=3;n<10;n++){
  char key[16],name[32];
  snprintf(key,sizeof key,"preset-%u",n);
  snprintf(name,sizeof name,"Named Slot %u",n);
  rename.key=key;rename.name=name;
  CHECK(dispatch(WORLD,&rename,NULL));execute(WORLD,&ctl.intents[0]);ctl.pending=0;
 }
 CHECK(ctl.content.scene_count==SOF_CONTENT_SCENES);
 strcpy(legacy.id,"one-too-many");char error[256];
 CHECK(!sof_scene_put(&ctl.content,&legacy,error,sizeof error));
 reload_config();
 const SofScene *first=sof_scene_find(&ctl.content,"preset-1"),*second=sof_scene_find(&ctl.content,"preset-2");
 tenth=sof_scene_find(&ctl.content,"preset-10");
 CHECK(first&&!strcmp(first->name,"Dining Room")&&first->assignment_count==1&&first->assignments[0].npc_id==NPC_A);
 CHECK(second&&!strcmp(second->name,"Preset 2")&&second->assignment_count==1);
 CHECK(tenth&&!strcmp(tenth->name,"Reading Room")&&!tenth->assignment_count);
 CHECK(ctl.content.scene_count==SOF_CONTENT_SCENES);
 CHECK(sof_scene_legacy_count(&ctl.content)==SOF_CONTENT_LEGACY_SCENES);
 CHECK(!memcmp(sof_scene_find(&ctl.content,"quick"),&quick,sizeof quick));
 CHECK(sof_scene_find(&ctl.content,"manual"));
 CHECK(!mock.seat_calls&&!mock.release_calls);
 sof_native_release(NPC_A);finish_release(NPC_A);clear_call_counts();
 CHECK(recall_scene(WORLD,first,0,0)&&mock.seat_calls==1);
}
static void test_save_resident_seat(void){
 reset();SofScene scene=make_scene("banquet",NPC_A,CHAIR_A),second=make_scene("other",NPC_B,CHAIR_B);
 scene.assignments[1]=second.assignments[0];scene.assignment_count=2;add_scene(&scene);add_scene(&second);
 SofUiRequest save={.action=SOF_UI_SCENE_SAVE_SEAT,.npc_id=NPC_A,.key="banquet"};
 CHECK(!save_resident_seat(WORLD,save.key,save.npc_id));
 CHECK(strstr(ctl.status,"Seat Gabrielle Fairburn with F7"));
 held(NPC_A,CHAIR_C,0);clear_call_counts();
 CHECK(dispatch(WORLD,&save,NULL));execute(WORLD,&ctl.intents[0]);
 const SofScene *updated=sof_scene_find(&ctl.content,"banquet");SofTargetCandidate candidate;uint32_t target;
 CHECK(updated&&updated->assignment_count==2);
 CHECK(!memcmp(&updated->assignments[1],&scene.assignments[1],sizeof scene.assignments[1]));
 CHECK(describe_chair(WORLD,CHAIR_C,&candidate)&&sof_target_locate(&updated->assignments[0].target,&candidate,1,&target)==SOF_TARGET_OK&&target==CHAIR_C);
 CHECK(!mock.seat_calls&&!mock.release_calls&&strstr(ctl.recall_report.text,"Saved Gabrielle Fairburn's chair"));
 CHECK(!memcmp(sof_scene_find(&ctl.content,"other"),&second,sizeof second));

 /* Re-read the saved file and resolve the updated chair with a new entity ID. */
 sof_native_release(NPC_A);finish_release(NPC_A);clear_call_counts();
 uint32_t reloaded_chair=205;mock.chairs[2].entity=reloaded_chair;
 reload_config();updated=sof_scene_find(&ctl.content,"banquet");
 CHECK(updated&&updated->assignment_count==2);
 CHECK(describe_chair(WORLD,reloaded_chair,&candidate)&&sof_target_locate(&updated->assignments[0].target,&candidate,1,&target)==SOF_TARGET_OK&&target==reloaded_chair);
 CHECK(recall_scene(WORLD,updated,0,0)&&mock.seat_calls==2);
 CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==reloaded_chair);
 CHECK(sof_pool_find(&mock.pool,NPC_B)->request.chair==CHAIR_B);

 /* A conflict or a failed disk save preserves the previous arrangement. */
 sof_native_release(NPC_A);finish_release(NPC_A);sof_native_release(NPC_B);
 held(NPC_A,CHAIR_B,0);uint64_t revision=ctl.content_revision;
 CHECK(!save_resident_seat(WORLD,"banquet",NPC_A)&&strstr(ctl.status,"already saved for Emily Fray"));
 CHECK(ctl.content_revision==revision);
 sof_native_release(NPC_A);finish_release(NPC_A);held(NPC_A,CHAIR_A,0);
 char config[sizeof ctl.config_path];snprintf(config,sizeof config,"%s",ctl.config_path);
 snprintf(ctl.config_path,sizeof ctl.config_path,"%s/nonexistent-seat-fixture/residents.json",mock.directory);
 CHECK(!save_resident_seat(WORLD,"banquet",NPC_A)&&ctl.content_revision==revision);
 snprintf(ctl.config_path,sizeof ctl.config_path,"%s",config);reload_config();
 updated=sof_scene_find(&ctl.content,"banquet");CHECK(updated&&updated->assignment_count==2);
 CHECK(sof_target_locate(&updated->assignments[0].target,&candidate,1,&target)==SOF_TARGET_OK&&target==reloaded_chair);

 /* The same button can add a resident to an existing arrangement. */
 CHECK(save_resident_seat(WORLD,"other",NPC_A));updated=sof_scene_find(&ctl.content,"other");
 CHECK(updated&&updated->assignment_count==2&&updated->assignments[0].npc_id==NPC_B&&updated->assignments[1].npc_id==NPC_A);
}
static void test_session_and_authorization(void){
 reset();SofUiRequest q={.action=SOF_UI_SEAT_AT_TARGET,.npc_id=NPC_A};CHECK(dispatch(WORLD,&q,NULL));CHECK(ctl.pending==1);Intent stale=ctl.intents[0];mock.pool.session=18;execute(WORLD,&stale);CHECK(mock.seat_calls==0);CHECK(strstr(ctl.status,"not bound")!=NULL);
 mock.pool.armed=false;mock.authorized=false;ctl.routines=true;sof_native_external_tick(WORLD);CHECK(ctl.pending==0);CHECK(!ctl.routines);CHECK(mock.authorize_calls==1);CHECK(mock.authorized_session==18);CHECK(mock.authorized_slot==8);CHECK(mock.authorized_value);CHECK(mock.authorized);CHECK(!mock.pool.armed);CHECK(mock.seat_calls==0);CHECK(mock.header_reads==1);
 reset();ctl.session=0;mock.pool.slot=0x108;mock.pool.armed=false;mock.authorized=false;sof_native_external_tick(WORLD);CHECK(!ctl.bound);CHECK(mock.authorize_calls==1);CHECK(!mock.authorized_value);CHECK(mock.header_reads==0);
 reset();ctl.session=0;mock.pool.slot=9;mock.pool.armed=false;mock.authorized=false;sof_native_external_tick(WORLD);CHECK(!ctl.bound);CHECK(!mock.authorized_value);CHECK(mock.header_reads==0);
 reset();ctl.session=0;mock.header[12]^=0xff;mock.pool.armed=false;mock.authorized=false;sof_native_external_tick(WORLD);CHECK(!ctl.bound);CHECK(!mock.authorized_value);CHECK(mock.header_reads==1);
 reset();ctl.session=0;mock.header_present=false;mock.pool.armed=false;mock.authorized=false;sof_native_external_tick(WORLD);CHECK(!ctl.bound);CHECK(!mock.authorized_value);CHECK(mock.header_reads==0);
 reset();held(NPC_A,CHAIR_A,0);clear_call_counts();ctl.session=0;mock.header[12]^=0xff;sof_native_external_tick(WORLD);CHECK(!mock.authorized);CHECK(!mock.pool.armed);CHECK(mock.seat_calls==0);CHECK(sof_pool_find(&mock.pool,NPC_A)->status==SOF_STATUS_RELEASE_PENDING);
}
static void test_same_session_reload(void){
 reset();SofUiRequest request={.action=SOF_UI_SEAT_AT_TARGET,.npc_id=NPC_A};CHECK(dispatch(WORLD,&request,NULL));CHECK(ctl.pending==1);
 ctl.routines=true;ctl.content.schedule_enabled=true;
 /* Native on_load revokes permission even when EMF reuses session and slot. */
 mock.load_generation++;mock.authorized=false;mock.pool.armed=false;
 sof_native_external_tick(WORLD);
 CHECK(mock.authorize_calls==1&&mock.header_reads==1&&mock.authorized);
 CHECK(ctl.load_generation==mock.load_generation&&ctl.pending==0);
 CHECK(!ctl.routines&&!ctl.content.schedule_enabled&&!mock.pool.armed&&mock.seat_calls==0);
 CHECK(sof_native_arm(true));
 /* Replacing the file at the same slot must trigger a new identity check. */
 mock.load_generation++;mock.authorized=false;mock.pool.armed=false;mock.header[12]^=0xff;
 sof_native_external_tick(WORLD);CHECK(!ctl.bound&&!mock.authorized&&!mock.pool.armed);
 CHECK(mock.header_reads==2&&mock.authorize_calls==2);
 mock.load_generation++;mock.header[12]^=0xff;sof_native_external_tick(WORLD);
 CHECK(ctl.bound&&mock.authorized&&!mock.pool.armed&&mock.header_reads==3);
 reset();sof_native_external_tick(WORLD);CHECK(sof_ui_toggle(WORLD));CHECK(sof_ui_is_open());
 uint64_t old_epoch=ctl.ui_epoch;mock.load_generation++;mock.authorized=false;mock.pool.armed=false;sof_native_external_tick(WORLD);
 CHECK(!sof_ui_is_open()&&mock.window_closes==1&&ctl.ui_epoch!=old_epoch);
}
static void test_configured_local_worlds(void){
 reset();SofScene old=make_scene("old-world",NPC_A,CHAIR_A);add_scene(&old);
 SofUiRequest pending={.action=SOF_UI_SEAT_AT_TARGET,.npc_id=NPC_A};CHECK(dispatch(WORLD,&pending,NULL));
 /* A configured different slot loads only its profile and starts disarmed. */
 mock.configured_slot=9;ctl.content.world.slot=9;ctl.content.scene_count=0;
 char error[256];CHECK(sof_content_save(&ctl.content,ctl.config_path,error,sizeof error));
 sof_pool_reset(&mock.pool,18,9,0,false);mock.authorized=false;mock.load_generation++;
 sof_native_external_tick(WORLD);
 CHECK(ctl.bound&&mock.authorized&&!mock.pool.armed&&!ctl.pending&&!ctl.content.scene_count);
 CHECK(ctl.world.slot==9&&ctl.content.world.slot==9&&mock.pool.bound_slot==9);
 CHECK(sof_native_arm(true));CHECK(sof_native_seat(NPC_A,CHAIR_A));
 /* Removing the setup mapping on reload revokes controls. */
 mock.configured_slot=8;mock.load_generation++;sof_native_external_tick(WORLD);
 CHECK(!ctl.bound&&!mock.authorized&&!mock.pool.armed);
 /* A matching slot/header never authorizes a foreign content identity. */
 reset();strcpy(ctl.content.world.identity,"foreign-world");CHECK(sof_content_save(&ctl.content,ctl.config_path,error,sizeof error));
 mock.load_generation++;sof_native_external_tick(WORLD);CHECK(!ctl.bound&&!mock.authorized&&!mock.pool.armed);
 /* Steam storage is refused even if its numeric index was configured. */
 reset();mock.configured_slot=0x108;mock.pool.slot=0x108;mock.load_generation++;
 sof_native_external_tick(WORLD);CHECK(!ctl.bound&&!mock.authorized&&!mock.header_reads);
}
static void test_schedule_transition(void){
 reset();configure_schedule();routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==1);SofAssignment *a=sof_pool_find(&mock.pool,NPC_A);CHECK(a&&a->origin_tag);uint64_t first=a->origin_tag;promote(NPC_A);set_hour(8.5);routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==1);CHECK(mock.release_calls==0);
 set_hour(12);routine_tick(WORLD,sof_native_status());CHECK(mock.release_calls==1);CHECK(mock.seat_calls==1);CHECK(a->status==SOF_STATUS_RELEASE_PENDING);routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==1);CHECK(mock.release_calls==1);
 finish_release(NPC_A);routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==2);a=sof_pool_find(&mock.pool,NPC_A);CHECK(a->request.chair==CHAIR_B);CHECK(a->origin_tag&&a->origin_tag!=first);promote(NPC_A);
 set_hour(22);routine_tick(WORLD,sof_native_status());CHECK(mock.release_calls==2);CHECK(mock.seat_calls==2);CHECK(a->status==SOF_STATUS_RELEASE_PENDING);finish_release(NPC_A);set_hour(23);routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==2);CHECK(ctl.routine[0].origin==0);
 reset();configure_schedule();mock.chairs[0].dynamic[0]=0;routine_tick(WORLD,sof_native_status());CHECK(ctl.routine[0].attempted);CHECK(mock.seat_calls==0);mock.chairs[0].dynamic[0]=1;routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==0);set_hour(12);routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==1);
 reset();configure_schedule();set_hour(22);routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==0);mock.residents[0].sleep_hour=mock.residents[0].wake_hour=6;set_hour(8);routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==0);
}
static void test_manual_overrides(void){
 reset();configure_schedule();routine_tick(WORLD,sof_native_status());promote(NPC_A);uint64_t old=sof_pool_find(&mock.pool,NPC_A)->origin_tag;CHECK(old!=0);
 /* F6 followed by F7 in the same chair between scheduler observations. */
 sof_native_release(NPC_A);finish_release(NPC_A);held(NPC_A,CHAIR_A,0);clear_call_counts();set_hour(12);routine_tick(WORLD,sof_native_status());CHECK(mock.release_calls==0);CHECK(mock.seat_calls==0);CHECK(sof_pool_find(&mock.pool,NPC_A)->origin_tag==0);CHECK(ctl.routine[0].origin==0);set_hour(14);routine_tick(WORLD,sof_native_status());CHECK(mock.release_calls==0);
 reset();configure_schedule();held(NPC_A,CHAIR_C,0);clear_call_counts();routine_tick(WORLD,sof_native_status());CHECK(mock.seat_calls==0);CHECK(mock.release_calls==0);CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_C);
 /* A foreign/nonzero origin is another temporary controller, never ours. */
 reset();configure_schedule();held(NPC_A,CHAIR_C,999);clear_call_counts();routine_tick(WORLD,sof_native_status());CHECK(mock.release_calls==0);CHECK(mock.seat_calls==0);
 reset();configure_schedule();routine_tick(WORLD,sof_native_status());promote(NPC_A);SofUiRequest q={.action=SOF_UI_RELEASE_ALL};CHECK(dispatch(WORLD,&q,NULL));execute(WORLD,&ctl.intents[0]);CHECK(!ctl.routines);CHECK(mock.release_calls==1);CHECK(ctl.routine[0].origin==0);
}
static void test_readonly_scene_inspection(void){
 reset();SofScene scene=make_scene("banquet",NPC_A,CHAIR_A);add_scene(&scene);clear_call_counts();
 int64_t offset_stamp=mock.ecs_now-5000000000LL;memcpy(mock.chairs[0].dynamic+8,&offset_stamp,8);
 const char*args[]={"sof.scene.inspect","banquet"};
 inspect_scene_command(WORLD,2,args,NULL);CHECK(strstr(mock.last_log,"target=ready")!=NULL);CHECK(strstr(mock.last_log,"distance=0.0000")!=NULL);
 CHECK(strstr(mock.last_log,"offsetAgeSec=5.000")&&strstr(mock.last_log,"offsetMask=0"));
 offset_stamp=INT64_MAX;memcpy(mock.chairs[0].dynamic+8,&offset_stamp,8);inspect_scene_command(WORLD,2,args,NULL);CHECK(strstr(mock.last_log,"offsetAgeSec=nan"));
 mock.api.ecs_time_ns=NULL;inspect_scene_command(WORLD,2,args,NULL);CHECK(strstr(mock.last_log,"ecsNs=-1")&&strstr(mock.last_log,"offsetAgeSec=nan"));mock.api.ecs_time_ns=mock_ecs_time;
 set_owner(CHAIR_A,ENTITY_B);inspect_scene_command(WORLD,2,args,NULL);CHECK(strstr(mock.last_log,"target=claimed")!=NULL);
 set_owner(CHAIR_A,0);mock.chairs[0].setup[4]^=1;inspect_scene_command(WORLD,2,args,NULL);CHECK(strstr(mock.last_log,"target=missing-or-changed")!=NULL);CHECK(strstr(mock.last_log,"distance=0.0000")!=NULL);
 mock.residents[0].spawned=false;inspect_scene_command(WORLD,2,args,NULL);CHECK(strstr(mock.last_log,"actor=0")!=NULL);
 ctl.bound=false;inspect_scene_command(WORLD,2,args,NULL);CHECK(strstr(mock.last_reply,"not bound")!=NULL);
 CHECK(mock.seat_calls==0&&mock.release_calls==0&&mock.arm_calls==0&&ctl.pending==0);
 CHECK(ctl.content.scene_count==1&&!strcmp(ctl.content.scenes[0].assignments[0].target.fingerprint,scene.assignments[0].target.fingerprint));
}
static SofScene pair_scene(void){
 SofScene scene=make_scene("pair",NPC_A,CHAIR_A),second=make_scene("second",NPC_B,CHAIR_B);
 scene.assignments[1]=second.assignments[0];scene.assignment_count=2;return scene;
}
static void test_group_handoff(void){
 reset();set_owner(CHAIR_A,ENTITY_A);capture_ui_target(WORLD);SofUiRequest own={.action=SOF_UI_SEAT_AT_TARGET,.npc_id=NPC_A};CHECK(dispatch(WORLD,&own,NULL));execute(WORLD,&ctl.intents[0]);CHECK(mock.seat_calls==1);
 reset();set_owner(CHAIR_A,ENTITY_B);capture_ui_target(WORLD);CHECK(dispatch(WORLD,&own,NULL));execute(WORLD,&ctl.intents[0]);CHECK(mock.seat_calls==0);
 reset();SofScene scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);set_owner(CHAIR_B,ENTITY_A);
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(ctl.recall.active&&mock.seat_calls==0&&mock.departure_calls==2);
 CHECK(mock.departures[0]!=mock.departures[1]);
 /* The caller's stack copy can disappear; the pending request owns its data. */
 scene.assignments[0].target.position[0]=99;set_owner(CHAIR_A,0);set_owner(CHAIR_B,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);
 recall_tick(WORLD,sof_native_status(),mock.now);CHECK(!ctl.recall.active&&mock.seat_calls==2);CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_A);
 /* Late structural failures must cause zero departures, including duplicates. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);scene.assignments[1].target.position[0]=99;
 CHECK(!recall_scene(WORLD,&scene,0,0));CHECK(!mock.seat_calls&&!mock.departure_calls);
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);set_owner(CHAIR_B,999);
 CHECK(!recall_scene(WORLD,&scene,0,0));CHECK(!mock.seat_calls&&!mock.departure_calls);
 CHECK(strstr(ctl.recall_report.text,"2 unsuccessful"));
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);scene.assignments[1]=scene.assignments[0];
 CHECK(!recall_scene(WORLD,&scene,0,0));CHECK(!mock.departure_calls);
 reset();scene=pair_scene();set_owner(CHAIR_A,999);CHECK(recall_scene(WORLD,&scene,0,0));CHECK(!mock.departure_calls&&mock.seat_calls==1);
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);CHECK(!recall_scene(WORLD,&scene,NPC_A,0));CHECK(!mock.departure_calls);
 mock.residents[1].sleep_hour=7;mock.residents[1].wake_hour=9;CHECK(!recall_scene(WORLD,&scene,0,0));CHECK(!mock.departure_calls);
 for(unsigned mode=0;mode<7;mode++){
  reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);CHECK(recall_scene(WORLD,&scene,0,0));CHECK(mock.departure_calls==1);
  switch(mode){case 0:mock.manual_generation++;break;case 1:mock.load_generation++;break;case 2:ctl.content_revision++;break;
   case 3:mock.pool.armed=false;break;case 4:mock.pool.session++;break;case 5:mock.residents[1].entity++;break;case 6:mock.now=ctl.recall.deadline;break;}
  mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
  CHECK(!ctl.recall.active&&mock.seat_calls==(mode==6?1u:0u)&&mock.departure_calls==1&&mock.cancel_departure_calls==1);
 }
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);CHECK(recall_scene(WORLD,&scene,0,0));
 for(unsigned i=0;i<5;i++){mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);}CHECK(ctl.recall.active&&mock.departure_calls==1&&!mock.seat_calls);
 SofUiRequest release={.action=SOF_UI_RELEASE_ALL};CHECK(dispatch(WORLD,&release,NULL));execute(WORLD,&ctl.intents[0]);CHECK(!ctl.recall.active&&mock.cancel_departure_calls==1);
 /* A transient native refusal stays within the original preparation deadline.
  * Neither a refusal nor a queued departure permits new seating early. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);mock.departure_refuse=true;
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(ctl.recall.active&&ctl.recall.waiting_npc==NPC_B&&!ctl.recall.departed_count&&!mock.seat_calls);
 uint64_t original_deadline=ctl.recall.deadline;
 for(unsigned i=0;i<2;i++){mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);}
 CHECK(ctl.recall.active&&mock.departure_calls==3&&ctl.recall.deadline==original_deadline&&!mock.seat_calls);
 CHECK(chair_owner(CHAIR_A)==ENTITY_B&&strstr(ctl.status,"Emily Fray"));
 mock.departure_refuse=false;mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.recall.active&&!ctl.recall.waiting_npc&&ctl.recall.departed_count==1&&mock.departure_calls==4&&!mock.seat_calls);
 mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.departure_calls==4&&!mock.seat_calls);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==2);
 /* A permanent refusal expires without changing the occupied chair. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);mock.departure_refuse=true;
 CHECK(recall_scene(WORLD,&scene,0,0));original_deadline=ctl.recall.deadline;
 for(unsigned i=0;i<4;i++){mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);}
 CHECK(ctl.recall.active&&ctl.recall.deadline==original_deadline&&!mock.seat_calls);
 mock.now=original_deadline;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1&&mock.cancel_departure_calls==1&&chair_owner(CHAIR_A)==ENTITY_B);
 CHECK(strstr(ctl.recall_report.text,"Gabrielle Fairburn")&&strstr(ctl.recall_report.text,"3 seconds"));
 /* Cancellation and identity validation still beat the retry window. */
 for(unsigned mode=0;mode<3;mode++){
  reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);mock.departure_refuse=true;
  CHECK(recall_scene(WORLD,&scene,0,0));
  if(mode==0)mock.manual_generation++;else if(mode==1)mock.load_generation++;else mock.residents[1].entity++;
  mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
  CHECK(!ctl.recall.active&&mock.departure_calls==1&&!mock.seat_calls&&mock.cancel_departure_calls==1);
 }
 /* An outsider held in a different chair need not be moved to reclaim its
  * redundant lease. The native layer must independently verify this proof. */
 reset();scene=make_scene("one",NPC_A,CHAIR_A);held(NPC_B,CHAIR_C,0);clear_call_counts();set_owner(CHAIR_A,ENTITY_B);
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(ctl.recall.active&&mock.stale_calls==1&&!mock.departure_calls&&!mock.release_calls);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1);CHECK(sof_pool_find(&mock.pool,NPC_B)->status==SOF_STATUS_HOLDING);
 reset();scene=make_scene("one",NPC_A,CHAIR_A);held(NPC_B,CHAIR_C,0);clear_call_counts();set_owner(CHAIR_A,ENTITY_B);mock.stale_refuse=true;
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(ctl.recall.active&&!mock.seat_calls&&!mock.departure_calls);
 mock.now=ctl.recall.deadline;recall_tick(WORLD,sof_native_status(),mock.now);CHECK(!ctl.recall.active&&!mock.seat_calls);
}
static void test_handoff_rechecks(void){
 /* No seated task is not proof that a reservation cleared. If native AI
  * sits before the next poll, ask again rather than marking departure done. */
 reset();SofScene scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);mock.departure_none=true;
 CHECK(recall_scene(WORLD,&scene,0,0));uint64_t deadline=ctl.recall.deadline;
 CHECK(ctl.recall.active&&!was_departed(NPC_B)&&!mock.seat_calls&&mock.departure_calls==1);
 CHECK(mock.departure_chairs[0]==CHAIR_A); /* exact blocked lease, not actor's current target */
 mock.departure_none=false;mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.recall.active&&was_departed(NPC_B)&&mock.departure_calls==2&&!mock.seat_calls&&ctl.recall.deadline==deadline);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==2);
 /* A queued release is not repeated while it is pending. Once it has
  * completed, another native chair choice must not be skipped forever. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);CHECK(recall_scene(WORLD,&scene,0,0));deadline=ctl.recall.deadline;
 CHECK(sof_pool_request(&mock.pool,NPC_B,CHAIR_C,mock.now)==SOF_POOL_OK);
 SofAssignment*a=sof_pool_find(&mock.pool,NPC_B);CHECK(sof_pool_bind(&mock.pool,a,ENTITY_B,NPC_B,mock.now));
 a->status=SOF_STATUS_RELEASE_PENDING;a->action=SOF_ACTION_RELEASE;
 mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.departure_calls==1&&!mock.seat_calls);
 sof_pool_finish(a,SOF_STATUS_RELEASED);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.recall.active&&mock.departure_calls==2&&ctl.recall.departed_count==1&&!mock.seat_calls&&ctl.recall.deadline==deadline);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);CHECK(!ctl.recall.active&&mock.seat_calls==2);
 /* A lease that never clears still expires at the original deadline,
  * without changing ownership or attempting a new group seat. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);mock.departure_none=true;
 CHECK(recall_scene(WORLD,&scene,0,0));deadline=ctl.recall.deadline;
 for(unsigned i=0;i<3;i++){mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);}
 CHECK(mock.departure_calls==4&&!mock.seat_calls&&!ctl.recall.departed_count&&ctl.recall.deadline==deadline);
 mock.now=deadline;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1&&chair_owner(CHAIR_A)==ENTITY_B&&strstr(ctl.recall_report.text,"3 seconds"));
 /* A swap names the exact blocked chair for each of its two owners. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);set_owner(CHAIR_B,ENTITY_A);
 CHECK(recall_scene(WORLD,&scene,0,0));deadline=ctl.recall.deadline;
 CHECK(mock.departure_calls==2&&mock.departure_chairs[0]==CHAIR_A&&mock.departure_chairs[1]==CHAIR_B);
 set_owner(CHAIR_A,0);set_owner(CHAIR_B,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==2&&mock.now<deadline);
 /* At the preflight-plan boundary, one participant can own two redundant
  * leases. After the first worker completes, select only the remaining one. */
 reset();ctl.recall.active=true;ctl.recall.deadline=mock.now+3000;deadline=ctl.recall.deadline;
 RecallPlan plan={.count=3,.blocker_count=1,.blockers={NPC_B},.rows={
  {.npc=NPC_A,.entity=ENTITY_A,.chair=CHAIR_A,.owner=ENTITY_B,.blocker=NPC_B},
  {.npc=NPC_B,.entity=ENTITY_B,.chair=CHAIR_B},
  {.npc=SOF_VALORY_ID,.entity=103,.chair=CHAIR_C,.owner=ENTITY_B,.blocker=NPC_B}}};
 CHECK(request_departures(&plan));CHECK(mock.departure_calls==1&&mock.departure_chairs[0]==CHAIR_A);
 CHECK(sof_pool_request(&mock.pool,NPC_B,CHAIR_A,mock.now)==SOF_POOL_OK);a=sof_pool_find(&mock.pool,NPC_B);
 CHECK(sof_pool_bind(&mock.pool,a,ENTITY_B,NPC_B,mock.now));a->status=SOF_STATUS_RELEASE_PENDING;a->action=SOF_ACTION_RELEASE;
 CHECK(request_departures(&plan)&&mock.departure_calls==1);
 sof_pool_finish(a,SOF_STATUS_RELEASED);plan.rows[0].owner=plan.rows[0].blocker=0;mock.now+=100;
 CHECK(request_departures(&plan));CHECK(mock.departure_calls==2&&mock.departure_chairs[1]==CHAIR_C);
 CHECK(ctl.recall.departed_count==1&&ctl.recall.deadline==deadline&&!mock.seat_calls);
}
static void test_staff_hint_context(void){
 reset();mock.foreground=true;mock.staff_active=true;mock.cursor_target=false;
 const SofResidentView *residents=mock.residents;size_t nr=sizeof mock.residents/sizeof mock.residents[0];
 clear_call_counts();SofAssignmentView rows[SOF_MAX_ASSIGNMENTS];size_t count=sof_native_assignments(rows,SOF_MAX_ASSIGNMENTS);
 update_staff_hint(sof_native_status(),rows,count,residents,nr);
 CHECK(strstr(mock.hud[0],"Gabrielle")&&strstr(mock.hud[1],"[F7]")&&strstr(mock.hud[2],"[F6]")&&strstr(mock.hud[3],"[F8]"));
 CHECK(!mock.seat_calls&&!mock.release_calls&&!mock.arm_calls);
 mock.pool.armed=false;update_staff_hint(sof_native_status(),rows,count,residents,nr);for(unsigned line=0;line<5;line++)CHECK(!*mock.hud[line]);CHECK(!mock.arm_calls);
 mock.pool.armed=true;mock.cursor_target=true;held(NPC_B,CHAIR_A,0);count=sof_native_assignments(rows,SOF_MAX_ASSIGNMENTS);
 SofAssignmentPool before=mock.pool;clear_call_counts();update_staff_hint(sof_native_status(),rows,count,residents,nr);
 CHECK(!strcmp(mock.hud[1],"Assigned: Emily Fray")&&strstr(mock.hud[3],"Replace with Gabrielle")&&!*mock.hud[4]);
 SofNativeStatus selected=sof_native_status();selected.selected_npc_id=NPC_B;
 update_staff_hint(selected,rows,count,residents,nr);
 CHECK(strstr(mock.hud[2],"Selected: Emily Fray")&&strstr(mock.hud[4],"Release Emily Fray"));
 set_owner(CHAIR_A,ENTITY_A);update_staff_hint(selected,rows,count,residents,nr);
 CHECK(!strcmp(mock.hud[0],"Chair occupied by: Gabrielle Fairburn"));
 set_owner(CHAIR_A,999);update_staff_hint(selected,rows,count,residents,nr);
 CHECK(!strcmp(mock.hud[0],"Chair in use")&&!strcmp(mock.hud[3],"Choose another chair"));
 set_owner(CHAIR_A,ENTITY_B);update_staff_hint(selected,rows,0,residents,nr);
 CHECK(!strcmp(mock.hud[0],"Chair occupied by: Emily Fray")&&!strcmp(mock.hud[1],"Assigned: None"));
 mock.native_seat_not_ready=true;update_staff_hint(selected,rows,0,residents,nr);
 CHECK(!strcmp(mock.hud[0],"Chair reserved by: Emily Fray"));mock.native_seat_not_ready=false;
 rows[0].status=SOF_STATUS_RELEASE_PENDING;update_staff_hint(selected,rows,count,residents,nr);
 CHECK(strstr(mock.hud[1],"Emily Fray (getting up)")&&strstr(mock.hud[3],"[F7]")&&!*mock.hud[4]);
 rows[0].status=SOF_STATUS_SEAT_PENDING;update_staff_hint(selected,rows,count,residents,nr);
 CHECK(strstr(mock.hud[1],"Emily Fray (taking a seat)")&&strstr(mock.hud[4],"Cancel seating for Emily"));rows[0].status=SOF_STATUS_HOLDING;
 CHECK(memcmp(&before,&mock.pool,sizeof before)==0);CHECK(!mock.seat_calls&&!mock.release_calls&&!mock.select_calls);
 /* A native menu pointer hides the passive hints without changing held seats.
  * No Escape edge is used, so mouse/controller menu entry can use this signal. */
 mock.menu_pointer=true;clear_call_counts();update_staff_hint(sof_native_status(),rows,count,residents,nr);
 for(unsigned i=0;i<5;i++)CHECK(!*mock.hud[i]);
 CHECK(memcmp(&before,&mock.pool,sizeof before)==0);CHECK(!mock.seat_calls&&!mock.release_calls&&!mock.arm_calls);
 unsigned hidden_calls=mock.hud_calls;update_staff_hint(sof_native_status(),rows,count,residents,nr);CHECK(mock.hud_calls==hidden_calls);
 mock.menu_pointer=false;update_staff_hint(sof_native_status(),rows,count,residents,nr);CHECK(strstr(mock.hud[3],"[F7]")&&!*mock.hud[4]);
 mock.cursor_read_fails=true;update_staff_hint(sof_native_status(),rows,count,residents,nr);for(unsigned i=0;i<5;i++)CHECK(!*mock.hud[i]);
 mock.cursor_read_fails=false;update_staff_hint(sof_native_status(),rows,count,residents,nr);CHECK(strstr(mock.hud[3],"Replace with Gabrielle")&&!*mock.hud[4]);
 mock.foreground=false;update_staff_hint(sof_native_status(),rows,count,residents,nr);for(unsigned i=0;i<5;i++)CHECK(!*mock.hud[i]);
 mock.foreground=true;mock.staff_active=false;mock.cursor_target=true;update_staff_hint(sof_native_status(),rows,count,residents,nr);CHECK(!*mock.hud[0]); /* no seating tutorial with another tool, even on a chair */
 mock.staff_active=true;mock.authorized=false;update_staff_hint(sof_native_status(),rows,count,residents,nr);CHECK(!*mock.hud[0]);
 mock.authorized=true;ctl.bound=false;update_staff_hint(sof_native_status(),rows,count,residents,nr);CHECK(!*mock.hud[0]);
 CHECK(!strcmp(friendly_seat_status(SOF_STATUS_QUEUED),"Taking a seat"));CHECK(!strcmp(friendly_seat_status(SOF_STATUS_HOLDING),"Seated"));CHECK(strstr(friendly_seat_status(SOF_STATUS_FAILED),"F8 for details"));
}
static void test_manual_bedtime_feedback(void){
 reset();set_hour(23);
 CHECK(sof_native_external_request_seat(WORLD,NPC_B,CHAIR_A));
 execute(WORLD,&ctl.intents[--ctl.pending]);
 CHECK(strstr(ctl.status,"Emily Fray is at bedtime")&&strstr(ctl.status,"06:00")&&!mock.seat_calls);
}
static void test_native_fault_closes_controls(void){
 reset();sof_native_external_tick(WORLD);CHECK(sof_ui_toggle(WORLD));
 SofScene scene=pair_scene();set_owner(CHAIR_A,ENTITY_B);
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(ctl.recall.active&&mock.departure_calls==1);
 ctl.routines=true;ctl.content.schedule_enabled=true;
 SofUiRequest request={.action=SOF_UI_SCENE_RECALL,.key="banquet"};CHECK(dispatch(WORLD,&request,NULL));CHECK(ctl.pending==1);
 uint64_t epoch=ctl.ui_epoch;mock.authorized=false;mock.pool.armed=false;
 sof_native_external_fault(WORLD,0xe1234567u,"resident scan");
 CHECK(!ctl.bound&&!ctl.routines&&!ctl.content.schedule_enabled&&!ctl.pending&&!sof_ui_is_open());
 CHECK(!ctl.recall.active&&mock.cancel_departure_calls==1);
 CHECK(ctl.ui_epoch!=epoch&&strstr(ctl.status,"resident scan"));
 CHECK(!controls(sof_native_status()));
 sof_native_external_tick(WORLD);CHECK(!ctl.bound&&!mock.authorized&&!mock.seat_calls);
 mock.load_generation++;sof_native_external_tick(WORLD);CHECK(ctl.bound&&mock.authorized&&!mock.pool.armed);
}
static void music_fixture(void){
 reset();mock.residents[1].npc_id=SOF_VALORY_ID;snprintf(mock.residents[1].name,sizeof mock.residents[1].name,"Valory");
 held(SOF_VALORY_ID,CHAIR_B,0);clear_call_counts();
}
static unsigned party_placements;
static uint32_t mock_party_prop(EmfWorld*w,const uint8_t*guid,double x,double y,double z){
 CHECK(w==WORLD&&isfinite(x)&&isfinite(y)&&isfinite(z));
 CHECK(fabs(x)<=3&&fabs(z)<=3&&fabs(y-.15)<.001);
 unsigned first=(party_placements%2)*2;
 CHECK(!memcmp(guid,party_props[first],16)||!memcmp(guid,party_props[first+1],16));
 return 6000+(++party_placements);
}
static uint32_t spawn_test_barrel(EmfWorld*w,const uint8_t*guid,double x,double y,double z,const EmfComponentInit*parts,uint32_t count){
 CHECK(w==WORLD&&!memcmp(guid,red_barrel,16)&&isfinite(x)&&isfinite(y)&&isfinite(z));
 CHECK(count==1&&parts->hash==1105623274u&&parts->size==1);
 memcpy(mock.barrel_effect,barrel_destroy_effect,16);
 mock.barrel_spawns++;mock.barrel_alive=true;return 7001;
}
static uint32_t launch_test_firework(EmfWorld*w,const uint8_t*guid,double x,double y,double z){
 CHECK(w==WORLD&&x==0&&fabs(y-1.05)<.001&&z==0);
 if(!memcmp(guid,party_props[2],16)||!memcmp(guid,party_props[3],16)){
  CHECK(!memcmp(guid,party_props[2+mock.barrel_confetti%2],16));
  return 9000+(++mock.barrel_confetti);
 }
 CHECK(!memcmp(guid,party_props[0],16)||!memcmp(guid,party_props[1],16));
 return 8000+(++mock.barrel_shots);
}
static bool destroy_test_barrel(EmfWorld*w,uint32_t id){
 CHECK(w==WORLD&&id==7001&&mock.barrel_alive);mock.barrel_alive=false;mock.barrel_removals++;return true;
}
static uint32_t check_test_site(EmfWorld*w,const EmfPathQuery*q,EmfPathCallback cb,void*user){
 CHECK(w==WORLD&&q->width>=.5f&&q->height==2&&cb==barrel_site_result&&!user);return 17;
}
static unsigned show_spawns;
static uint32_t test_show_spawn(EmfWorld*w,const uint8_t*guid,double x,double y,double z){
 CHECK(w==WORLD&&isfinite(x)&&isfinite(y)&&isfinite(z));
 bool known=false;for(size_t i=0;i<sizeof show_effects/sizeof show_effects[0];i++)if(!memcmp(guid,show_effects[i],16))known=true;
 CHECK(known);return 9000+(++show_spawns);
}
static bool stage_test_wall(EmfWorld*w,const float from[3],const float to[3],EmfBlockInfo*out){
 CHECK(w==WORLD&&from[1]>to[1]);
 if(from[0]>2)return false;
 out->kind=EMF_BLOCK_BUILDING;out->y=10.25f;return true;
}
static bool stage_test_clearance(EmfWorld*w,float x,float y,float z,EmfBlockInfo*out){
 (void)x;CHECK(w==WORLD&&y>10.5f);
 out->kind=z<0?EMF_BLOCK_BUILDING:EMF_BLOCK_EMPTY;return true;
}
static void test_overnight_and_show(void){
 reset();mock.api.find_wall=stage_test_wall;mock.api.block_at=stage_test_clearance;
 double floor_y=0;
 CHECK(festival_floor(WORLD,1,0,10.5,&floor_y)&&floor_y==10.5);
 CHECK(!festival_floor(WORLD,3,0,10.5,&floor_y)); /* Over the edge of the stage. */
 CHECK(!festival_floor(WORLD,1,-1,10.5,&floor_y)); /* Occupied voxel above the support. */
 reset();mock.guest_snapshot_available=true;memcpy(mock.guest_identity,&(uint32_t){NPC_A},4);
 CHECK(band_member(1)==3865858997u&&band_member(3)==1551167056u&&floor_part(2797365275u)<0);
 CHECK(floor_part(band_member(0))<0&&floor_part(band_member(4))==3);
 float normal[]={22,6},reverse[]={6,22};memcpy(mock.guest_common+80,normal,8);
 PartyGuest guest={.actor=ENTITY_A,.npc=NPC_A};
 party_sleep_hours(WORLD,&guest,23,true);CHECK(guest.hours_changed&&!memcmp(mock.guest_common+80,reverse,8));
 party_sleep_hours(WORLD,&guest,3,true);CHECK(guest.hours_changed);
 party_sleep_hours(WORLD,&guest,6,true);CHECK(!guest.hours_changed&&!memcmp(mock.guest_common+80,normal,8));
 party_sleep_hours(WORLD,&guest,23,true);party_sleep_hours(WORLD,&guest,23,false);CHECK(!memcmp(mock.guest_common+80,normal,8));
 party_sleep_hours(WORLD,&guest,23,true);mock.guest_common[80]^=1;party_sleep_hours(WORLD,&guest,23,false);
 CHECK(guest.hours_superseded&&memcmp(mock.guest_common+80,normal,8));
 mock.api.spawn=test_show_spawn;show_spawns=0;
 for(unsigned ms=0;ms<=70000;ms+=250){
  unsigned before=show_spawns;grand_show_tick(WORLD,&ctl.party,(SofPoint){0},ms);
  if(ms>56500&&ms<58000)CHECK(before==show_spawns);
 }
 unsigned expected=0;for(size_t i=0;i<sizeof grand_celebration/sizeof grand_celebration[0];i++)expected+=grand_celebration[i].count;
 CHECK(show_spawns==expected);CHECK(ctl.party.intensity==BARREL_OFF);
}
static void test_party_barrel(void){
 test_overnight_and_show();
 reset();mock.api.spawn_ex=spawn_test_barrel;mock.api.spawn=launch_test_firework;mock.api.destroy=destroy_test_barrel;
 Intent start={.action=SOF_UI_PARTY_START,.session=mock.pool.session};
 execute(WORLD,&start);CHECK(ctl.party.directed);
 uint64_t first=ctl.party.next_cue;mock.api.path_find=check_test_site;
 barrel_tick(WORLD,mock.now);CHECK(ctl.party.site_query==17&&!mock.barrel_spawns);
 EmfPathResult route={.size=sizeof route,.status=EMF_PATH_FOUND,.reaches=1,.count=1};
 EmfPathPoint point={.x=3};
 barrel_site_result(WORLD,18,&route,&point,NULL);CHECK(!ctl.party.site_ready);
 barrel_site_result(WORLD,17,NULL,NULL,NULL);CHECK(!ctl.party.site_ready&&!ctl.party.site_query);
 barrel_tick(WORLD,mock.now+1000);barrel_site_result(WORLD,17,&route,&point,NULL);
 barrel_tick(WORLD,mock.now+1250);CHECK(mock.barrel_spawns==1);
 CHECK(ctl.party.intensity==BARREL_CONFETTI);
 barrel_tick(WORLD,first-1);CHECK(!mock.barrel_confetti&&!mock.barrel_shots);
 barrel_tick(WORLD,first);barrel_tick(WORLD,first+29999);CHECK(mock.barrel_confetti==1&&!mock.barrel_shots);
 barrel_tick(WORLD,first+30000);CHECK(mock.barrel_confetti==2&&!mock.barrel_shots&&mock.barrel_spawns==1);
 choose_barrel_intensity(WORLD,3,(void*)(uintptr_t)7001);
 uint64_t finale=ctl.party.next_cue;
 barrel_tick(WORLD,finale);barrel_tick(WORLD,finale+3999);
 CHECK(mock.barrel_shots==1&&mock.barrel_confetti==3);
 barrel_tick(WORLD,finale+4000);CHECK(mock.barrel_shots==2&&mock.barrel_confetti==3);
 choose_barrel_intensity(WORLD,BARREL_CONFETTI,(void*)(uintptr_t)7001);
 barrel_tick(WORLD,ctl.party.next_cue);CHECK(mock.barrel_shots==2&&mock.barrel_confetti==4);
 choose_barrel_intensity(WORLD,0,(void*)(uintptr_t)7001);
 barrel_tick(WORLD,finale+60000);CHECK(mock.barrel_shots==2&&mock.barrel_confetti==4);
 mock.barrel_foreign=true;CHECK(!own_barrel(WORLD,7001));mock.barrel_foreign=false;
 mock.barrel_effect[0]^=1;CHECK(!own_barrel(WORLD,7001));mock.barrel_effect[0]^=1;
 end_party(WORLD);CHECK(!ctl.party.active&&!mock.barrel_alive&&mock.barrel_removals==1);
 party_tick(WORLD,sof_native_status(),first+60000);CHECK(mock.barrel_shots==2&&mock.barrel_confetti==4&&mock.barrel_spawns==1);
}
static void test_party(void){
 reset();sof_native_arm(false);mock.api.spawn=mock_party_prop;party_placements=0;
 Intent start={.action=SOF_UI_BANQUET,.session=mock.pool.session};
 mock.residents[1].npc_id=SOF_VALORY_ID;
 execute(WORLD,&start);
 CHECK(ctl.party.active&&mock.pool.armed&&ctl.party.count==2&&mock.seat_calls==2);
 CHECK(ctl.content.scene_count==0&&!ctl.auto_aim&&!ctl.auto_pending);
 execute(WORLD,&start);CHECK(mock.seat_calls==2);
 party_tick(WORLD,sof_native_status(),mock.now);CHECK(!party_placements&&!mock.audio_plays);
 promote(NPC_A);promote(SOF_VALORY_ID);
 for(unsigned i=0;i<6;i++){mock.now+=2000;party_tick(WORLD,sof_native_status(),mock.now);}
 CHECK(party_placements==4&&mock.audio_plays==1);
 end_party(WORLD);CHECK(!ctl.party.active&&mock.release_calls==2&&!ctl.music.active);
 end_party(WORLD);CHECK(mock.release_calls==2);
 reset();held(NPC_A,CHAIR_A,71);clear_call_counts();execute(WORLD,&start);
 CHECK(ctl.party.active);end_party(WORLD);CHECK(sof_pool_find(&mock.pool,NPC_A)->status==SOF_STATUS_HOLDING);
 reset();mock.chair_count=0;sof_native_arm(false);execute(WORLD,&start);
 CHECK(!ctl.party.active&&!mock.pool.armed&&!mock.seat_calls);
 reset();execute(WORLD,&start);CHECK(ctl.party.active);sof_native_external_load();CHECK(!ctl.party.active);
}
static void music_start_request(void){Intent i={.action=SOF_ACTION_MUSIC_START,.session=mock.pool.session};execute(WORLD,&i);}
static void test_gathering_bedtime(void){
 music_fixture();held(NPC_A,CHAIR_A,0);
 wchar_t path[SOF_WORLD_PATH];CHECK(bedtime_path(path));
 DeleteFileW(path);load_gathering_bedtime();CHECK(ctl.ignore_bedtimes);
 Intent toggle={.action=SOF_UI_GATHERING_BEDTIME,.session=mock.pool.session,.enabled=true};
 execute(WORLD,&toggle);CHECK(ctl.ignore_bedtimes&&mock.pool.ignore_gathering_bedtime);
 ctl.ignore_bedtimes=false;load_gathering_bedtime();CHECK(ctl.ignore_bedtimes);
 SofScene banquet=make_scene("evening",SOF_VALORY_ID,CHAIR_B);
 CHECK(recall_scene(WORLD,&banquet,0,0));
 SofAssignment *bard=sof_pool_find(&mock.pool,SOF_VALORY_ID),*ordinary=sof_pool_find(&mock.pool,NPC_A);
 CHECK(bard->gathering_member&&!ordinary->gathering_member);
 set_hour(23);music_start_request();CHECK(ctl.music.active);
 sof_pool_observe(&mock.pool,bard,ENTITY_B,SOF_VALORY_ID,mock.now,true,CHAIR_B,9,22,6,23);
 sof_pool_observe(&mock.pool,ordinary,ENTITY_A,NPC_A,mock.now,true,CHAIR_A,9,22,6,23);
 CHECK(bard->status==SOF_STATUS_HOLDING&&ordinary->status==SOF_STATUS_RELEASE_PENDING);
 CHECK(sof_assignment_at_bedtime(&mock.pool,bard,NAN,22,6));
 sof_pool_release_all(&mock.pool);music_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!bard->gathering_member&&!ctl.music.active);
 toggle.enabled=false;execute(WORLD,&toggle);load_gathering_bedtime();CHECK(!ctl.ignore_bedtimes);CHECK(DeleteFileW(path));
}
static bool occupied_floor_spot(EmfWorld*w,float x,float y,float z,EmfBlockInfo*block){
 (void)w;(void)x;(void)z;
 block->kind=y>.8f?EMF_BLOCK_BUILDING:EMF_BLOCK_EMPTY;return true;
}
static void test_musician_chair(void){
 music_fixture();
 Intent play={.action=SOF_UI_CHAIR_SOLO,.target=CHAIR_B,.session=mock.pool.session};
 CHECK(!find_musician_chair(WORLD));execute(WORLD,&play);CHECK(!ctl.solo_pending);
 mock.marked_chair=CHAIR_B;CHECK(find_musician_chair(WORLD)==CHAIR_B);
 set_position(mock.player_transform,20,0,0);execute(WORLD,&play);CHECK(!ctl.solo_pending&&!find_musician_chair(WORLD));
 set_position(mock.player_transform,0,0,0);execute(WORLD,&play);CHECK(ctl.solo_pending==CHAIR_B);
 sof_native_external_tick(WORLD);CHECK(ctl.music.active&&ctl.solo_playing==CHAIR_B&&mock.audio_plays==1);
 mock.now=ctl.music.deadline;sof_native_external_tick(WORLD);CHECK(ctl.music.active&&mock.audio_plays==2);
 music_user_stop();CHECK(!ctl.music.active&&!ctl.solo_playing&&!ctl.solo_pending);
 SofUiRequest invite={.action=SOF_UI_INVITE_BAND,.chair_entity=CHAIR_B,.key=ctl.songs.songs[0].id};
 CHECK(dispatch(WORLD,&invite,NULL)&&ctl.pending==1&&ctl.intents[0].target==CHAIR_B);
 execute(WORLD,&ctl.intents[0]);ctl.pending=0;
 CHECK(ctl.party.active&&ctl.party.band_only&&ctl.party.musician_chair==CHAIR_B);
 CHECK(ctl.party.count==1&&ctl.party.guests[0].npc==SOF_VALORY_ID);
 SofPoint spots[SOF_BAND_COUNT-1];
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++){
  float yaw;
  CHECK(musician_spot(WORLD,band_member(i+1),&spots[i],&yaw));
  CHECK(yaw*floor_parts[i].across<0&&fabs(yaw)<45);
  float rotated[4]={0,0.70710678f,0,0.70710678f};
  memcpy(mock_chair(CHAIR_B)->transform+24,rotated,sizeof rotated);
  SofPoint rotated_spot;float turned;
  CHECK(musician_spot(WORLD,band_member(i+1),&rotated_spot,&turned));
  CHECK(fabs(turned-yaw-90)<0.01);
  set_position(mock_chair(CHAIR_B)->transform,3,0,0);
  for(unsigned j=0;j<i;j++)CHECK(sof_distance_squared(spots[i],spots[j])>2.25);
 }
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.music.active&&!ctl.party.barrel&&!ctl.party.site_query);
 music_user_stop();party_tick(WORLD,sof_native_status(),mock.now+500);
 CHECK(!ctl.party.active&&!ctl.music.active);
 mock.residents[0].npc_id=band_member(3);ctl.guest_list_valid=false;
 mock.api.block_at=occupied_floor_spot;
 CHECK(dispatch(WORLD,&invite,NULL));execute(WORLD,&ctl.intents[0]);ctl.pending=0;
 CHECK(!ctl.party.active&&!ctl.recall.active&&strstr(ctl.status,"Not enough room"));
 mock.api.block_at=NULL;
 CHECK(dispatch(WORLD,&invite,NULL));execute(WORLD,&ctl.intents[0]);ctl.pending=0;
 CHECK(ctl.party.count==2&&ctl.party.guests[0].npc==band_member(3));
 end_party(WORLD);
 reset();mock.residents[1].npc_id=SOF_VALORY_ID;mock.marked_chair=CHAIR_B;mock.residents[0].npc_id=band_member(3);
 set_owner(CHAIR_B,ENTITY_A);
 start_party(WORLD,sof_native_status(),NULL,true,CHAIR_B);
 CHECK(ctl.recall.active&&mock.departure_calls==1&&mock.departures[0]==band_member(3));
 CHECK(mock.departure_chairs[0]==CHAIR_B&&!mock.seat_calls);
 set_owner(CHAIR_B,0);mock.now+=500;
 recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1);
 end_party(WORLD);
 reset();mock.residents[1].npc_id=SOF_VALORY_ID;mock.marked_chair=CHAIR_B;set_owner(CHAIR_B,ENTITY_A);
 start_party(WORLD,sof_native_status(),NULL,true,CHAIR_B);
 CHECK(!ctl.party.active&&!mock.departure_calls&&!mock.seat_calls);

}
static int64_t score_version(const char*mod,const char*key,int64_t fallback){
 if(!strcmp(key,"festival_borrowed_stars")){
  CHECK(!strcmp(mod,"band_reference"));
  return mock.stars_version?mock.stars_version:fallback;
 }
 CHECK(!strcmp(mod,"band_reference")&&!strcmp(key,"festival_score_version"));
 return mock.festival_version?mock.festival_version:fallback;
}
static uint32_t festival_world_tick(EmfWorld*w){
 CHECK(w==WORLD);
 return mock.festival_tick;
}
static bool save_cue(const char*mod,const char*key,const char*value){
 CHECK(!strcmp(mod,"band_reference")&&!strcmp(key,"festival_cue"));
 if(mock.refuse_cue)return false;
 CHECK(strlen(value)<sizeof mock.festival_message);
 strcpy(mock.festival_message,value);
 if(*value){
  if(!strcmp(value,"17 202 0 0 0"))mock.stop_cues++;
  else if(strstr(value," 0 5600 15 2 "))mock.bow_cues++;
  else mock.song_cues++;
 }
 return true;
}
static uint32_t read_cue(const char*mod,const char*key,char*value,uint32_t size){
 CHECK(!strcmp(mod,"band_reference")&&!strcmp(key,"festival_cue"));
 snprintf(value,size,"%s",mock.festival_message);
 return (uint32_t)strlen(mock.festival_message);
}
static void festival_setup(void){
 music_fixture();
 for(unsigned i=0;i<15;i++)mock.song_durations[i]=30000;
 sof_music_catalogue_load(&ctl.songs,L"private");
 mock.marked_chair=CHAIR_B;
 mock.festival_version=2;
 mock.api.setting_int=score_version;
 mock.api.setting_text=read_cue;
 mock.api.setting_set=save_cue;
 mock.api.spawn=test_show_spawn;
 show_spawns=0;
}
static void request_festival(void){
 Intent start={.action=SOF_UI_FESTIVAL_SHOW,.target=CHAIR_B,.session=mock.pool.session};
 execute(WORLD,&start);
}
static void stars_setup(void){
 festival_setup();
 mock.stars_version=1;
 for(unsigned i=0;i<5;i++)mock.stars_ms[i]=60000;
 sof_music_catalogue_load(&ctl.songs,L"private");
 CHECK(ctl.songs.count==16&&!strcmp(ctl.songs.songs[15].title,"The Borrowed Stars"));
 CHECK(!strcmp(sof_music_song(&ctl.songs,NULL)->id,"lute-09"));
}
static void test_borrowed_stars(void){
 /* A stale lead, orphaned stem or wrong-length part is not a legacy install. */
 for(unsigned i=0;i<5;i++){
  for(unsigned pass=0;pass<3;pass++){
   stars_setup();
   if(!pass)mock.stars_ms[i]=0;
   else if(pass==1)mock.stars_ms[i]=59999;
   else for(unsigned j=0;j<5;j++)if(j!=i)mock.stars_ms[j]=0;
   sof_music_catalogue_load(&ctl.songs,L"private");
   CHECK(ctl.songs.count==15&&!sof_music_song(&ctl.songs,"lute-16"));
   request_festival();
   CHECK(!ctl.party.active&&!mock.seat_calls&&!mock.audio_plays&&strstr(ctl.status,"music is incomplete"));
  }
 }
 stars_setup();mock.song_durations[1]=0;sof_music_catalogue_load(&ctl.songs,L"private");
 request_festival();
 CHECK(ctl.songs.count==14&&!ctl.party.active&&!mock.seat_calls);
 stars_setup();mock.stars_ms[3]=0;request_festival();
 CHECK(!ctl.party.active&&!mock.seat_calls&&strstr(ctl.status,"music is incomplete"));
 stars_setup();mock.stars_version=0;request_festival();
 CHECK(!ctl.party.active&&!mock.seat_calls&&strstr(ctl.status,"Borrowed Stars"));
 /* A clocked run keeps the original choreography IDs, with the new
  * movement in act two. Final applause and bow still belong to the Crown. */
 stars_setup();request_festival();
 CHECK(ctl.party.active&&ctl.party.festival_act==1&&mock.stem_checks==60);
 mock.now=ctl.party.festival_ready_deadline;
 ctl.party.center.y=10.5;
 mock.api.find_wall=stage_test_wall;
 mock.api.block_at=stage_test_clearance;
 mock.api.world_tick=festival_world_tick;mock.festival_tick=1000;
 static const unsigned order[]={1,2,3,4,5,6,7,8,9,10,11,12,13,16,14,15};
 unsigned start=1000;
 for(unsigned i=0;i<16;i++){
  unsigned track=order[i],duration=track==16?60000:30000;
  if(i)mock.festival_tick+=15;
  party_tick(WORLD,sof_native_status(),mock.now);
  CHECK(ctl.music.active&&ctl.party.owns_music&&mock.song_cues==i+1&&mock.audio_plays==i+1);
  CHECK(ctl.music.song==&ctl.songs.songs[track-1]&&ctl.music.start_tick==start);
  CHECK(ctl.music.deadline==mock.now+duration);
  char expected[65];
  snprintf(expected,sizeof expected,"17 202 %u %u %u 2 %u",track<=3?1:track==15?3:2,duration,track,start);
  CHECK(!strcmp(mock.festival_message,expected));
  if(track==15){ctl.party.audience.active=true;ctl.party.audience.count=1;}
  mock.now=ctl.music.deadline;
  start+=duration*60/1000;mock.festival_tick=start;
  music_tick(WORLD,sof_native_status(),mock.now);
 }
 CHECK(!ctl.music.active&&ctl.party.festival_bow&&mock.bow_cues==1&&!mock.stop_cues);
 CHECK(!strcmp(mock.festival_message,"17 202 0 5600 15 2 31600"));
 CHECK(ctl.party.audience.tail==mock.now+6000);
 mock.now+=6000;party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.party.active&&mock.stop_cues==1&&mock.audio_plays==16);
 /* A file replaced after preflight must not play against a stale cue. */
 stars_setup();request_festival();mock.now=ctl.party.festival_ready_deadline;
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.music.active);
 ctl.music.song=&ctl.songs.songs[12];ctl.party.festival_act=2;
 mock.stars_ms[0]=59000;mock.now=ctl.music.deadline;music_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.music.active&&!ctl.party.festival_act&&mock.audio_plays==1&&!mock.bow_cues&&mock.stop_cues==1);
 puts("PASS: The Borrowed Stars, five-part preflight, Lua capability, 13-16-14-15 cues, single bow and clean stop");
}
static void festival_fixture(void){
 festival_setup();
 request_festival();
 CHECK(ctl.party.active&&ctl.party.festival_act==1&&mock.stem_checks==60);
 mock.now=ctl.party.festival_ready_deadline;
 /* Synthetic ground on one side of the chair is clear for legacy launches. */
 ctl.party.center.y=10.5;
 mock.api.find_wall=stage_test_wall;
 mock.api.block_at=stage_test_clearance;
}
static bool unused_audience_teleport(EmfWorld*w,const EmfTeleport*q){
 (void)w;(void)q;CHECK(false);return false;
}
static bool capture_turn(EmfWorld*w,const EmfTeleport*q){
 CHECK(w==WORLD&&q->flags==EMF_TELEPORT_FACE_YAW&&q->entity==ENTITY_A&&q->user&&q->cb);
 mock.last_turn=*q;mock.turns++;return true;
}
static void turn_result(unsigned flags){
 EmfTeleportResult result={.size=sizeof result,.entity=ENTITY_A,.status=EMF_TELEPORT_MOVED,.flags=flags|EMF_TELEPORT_LAST};
 mock.last_turn.cb(WORLD,&result,mock.last_turn.user);
}
static void face_tick(unsigned ms){
 mock.now+=ms;
 CHECK(audience_tick(WORLD,sof_native_status(),mock.now,NULL,0));
}
static FestivalTrip*face_setup(void){
 reset();
 mock.api.teleport=capture_turn;mock.api.find_wall=stage_test_wall;mock.api.block_at=stage_test_clearance;
 ctl.party.band_only=ctl.ignore_bedtimes=ctl.guest_list_valid=ctl.guests.all=true;
 ctl.party.center=(SofPoint){1,10.5,2};
 set_position(mock.player_transform,1,10.5,13);
 set_position(mock.guest_transform,1,10.55,8);
 mock.guest_snapshot_available=true;
 memcpy(mock.guest_identity,&(uint32_t){NPC_A},4);
 memcpy(mock.guest_transform+24,(float[]){0,0,0,1},16);
 memcpy(mock.guest_home,(float[]){40,10,30},12);mock.guest_home[12]=1;
 memcpy(mock.guest_common+80,(float[]){22,6},8);
 mock.guest_state[0]=3;mock.guest_state[121]=1;
 SofResidentView*r=&mock.residents[0];r->x=1;r->y=10.55;r->z=8;
 FestivalAudience*a=&ctl.party.audience;
 *a=(FestivalAudience){.active=true,.count=1,.admit_after=UINT64_MAX,.scan_after=UINT64_MAX,.choose_after=UINT64_MAX};
 a->guest[0]=(PartyGuest){.actor=ENTITY_A,.npc=NPC_A};
 FestivalTrip*t=travel_register(WORLD,&a->guest[0],false);CHECK(t&&t->stationary);
 t->arrived=t->away=true;t->attempts=1;
 memcpy(t->mark.point,(float[]){1,10.5f,8},12);
 return t;
}
static void test_festival_facing(void){
 FestivalTrip*t=face_setup();
 /* A glance or an interrupted check does not start a move. */
 face_tick(0);CHECK(!mock.turns&&t->turned);
 memcpy(mock.guest_transform+24,(float[]){0,1,0,0},16);
 face_tick(2200);CHECK(!mock.turns&&!t->turned);
 memcpy(mock.guest_transform+24,(float[]){0,0,0,1},16);
 face_tick(2200);mock.guest_dialog[8]=1;face_tick(2200);
 CHECK(!mock.turns&&!t->turned);mock.guest_dialog[8]=0;
 for(unsigned i=1;i<=5;i++){
  face_tick(2200);CHECK(mock.turns==i-1);
  face_tick(2200);CHECK(mock.turns==i&&t->token);
  CHECK(fabs(mock.last_turn.yaw_deg-180)<.01&&mock.last_turn.x==1&&fabs(mock.last_turn.y-10.55)<1e-8&&mock.last_turn.z==8);
  face_tick(1000);CHECK(mock.turns==i);
  turn_result(i==1?EMF_TELEPORT_OFF_TARGET:0);
  CHECK(t->arrived&&t->away&&!t->token&&t->attempts==1&&t->yaw==0&&t->origin.x==40);
  memcpy(mock.guest_transform+24,(float[]){0,1,0,0},16);
  face_tick(8200);CHECK(!t->corrections);
  memcpy(mock.guest_transform+24,(float[]){0,0,0,1},16);
 }
 /* Persistent resistance backs off but cannot exhaust a lifetime quota. */
 for(unsigned i=0;i<5;i++){
  face_tick(2200);face_tick(2200);CHECK(mock.turns==6+i);
  turn_result(0);
  uint64_t wait=t->look_after-mock.now;
  CHECK(wait==(8000u<<(i>3?3:i)));
  face_tick((unsigned)wait-1000);CHECK(mock.turns==6+i&&!t->turned);
 }
 /* Observe the chair from the side as well as along the world Z axis. */
 ctl.party.center=(SofPoint){7,10.5,8};face_tick(2200);face_tick(2200);
 CHECK(mock.turns==11&&fabs(mock.last_turn.yaw_deg-90)<.01);
 turn_result(0);
 t=face_setup();set_position(mock.player_transform,1,10.5,8.5);
 face_tick(0);face_tick(2200);CHECK(!mock.turns);
 set_position(mock.player_transform,1,10.5,13);
 mock.residents[0].x=2;face_tick(2200);face_tick(2200);CHECK(!mock.turns);
 mock.residents[0].x=1;mock.guest_home[0]^=1;
 face_tick(2200);face_tick(2200);CHECK(!mock.turns);
 /* A clock jump can leave a bed approach even after gathering. Only a
  * deferred sleep window and the exact own-bed task allow a worker request. */
 t=face_setup();face_tick(0);
 CHECK(!memcmp(mock.guest_common+80,(float[]){23.999998f,0},8));
 set_hour(23);mock.guest_state[0]=6;mock.guest_state[2]=5;
 memcpy(mock.guest_common+64,&(uint32_t){75},4);
 memcpy(mock.guest_common+72,&(uint32_t){76},4);
 face_tick(2200);CHECK(!mock.finishes);
 memcpy(mock.guest_common+64,&(uint32_t){76},4);
 mock.guest_state[8]=4;face_tick(2200);CHECK(!mock.finishes);
 mock.guest_state[8]=0;mock.guest_dialog[73]=1;face_tick(2200);CHECK(!mock.finishes);
 mock.guest_dialog[73]=0;face_tick(2200);
 CHECK(mock.finishes==1&&mock.last_mark.prepare&&mock.last_mark.state==6&&mock.last_mark.decision==5);
 CHECK(mock.last_mark.target==76&&mock.last_mark.range==0&&!memcmp(mock.last_mark.point,t->mark.point,12));
 CHECK(!mock.turns&&!t->mark.prepare);
 face_tick(2200);CHECK(mock.finishes==1&&!mock.last_mark.prepare&&!mock.turns);
 /* Simulate native completion. Wait for two fresh, idle observations. */
 memset(mock.guest_common+64,0,4);mock.guest_state[0]=3;mock.guest_state[2]=0;
 face_tick(2200);CHECK(!mock.turns);face_tick(2200);CHECK(mock.turns==1);turn_result(0);
 audience_end(WORLD);travel_end(WORLD);
 CHECK(!memcmp(mock.guest_common+80,(float[]){22,6},8)&&!mock.last_mark.actor);
 CHECK(!memcmp(mock.guest_home,(float[]){40,10,30},12));
 t=face_setup();ctl.ignore_bedtimes=false;
 mock.guest_state[0]=13;mock.guest_state[2]=5;
 memcpy(mock.guest_common+64,&(uint32_t){76},4);
 memcpy(mock.guest_common+72,&(uint32_t){76},4);
 face_tick(0);face_tick(2200);CHECK(!mock.turns&&!mock.finishes&&!ctl.party.audience.guest[0].hours_changed);
 ctl.ignore_bedtimes=true;face_tick(2200);CHECK(mock.finishes==1);
 memcpy(mock.guest_common+80,(float[]){21,5},8);
 face_tick(22000);CHECK(mock.finishes==1&&ctl.party.audience.guest[0].hours_superseded);
 audience_end(WORLD);CHECK(!memcmp(mock.guest_common+80,(float[]){21,5},8));
 puts("Festival facing: repeat turns, backoff, chair direction, task guards and overnight restoration passed.");
}
static FestivalTrip*stage_identity(uint32_t npc,bool conductor){
 FestivalTrip*t=face_setup();
 mock.residents[0].npc_id=npc;
 memcpy(mock.guest_identity,&npc,4);t->mark.npc=npc;t->quiet=true;
 if(conductor){
  ctl.party.audience.count=0;
  ctl.party.musician_chair=CHAIR_A;
  ctl.party.center=(SofPoint){1,10.5,10};
  set_position(mock.chairs[0].transform,1,10.5,10);
 }else ctl.party.audience.guest[0].npc=npc;
 return t;
}
static void test_festival_principals(void){
 /* The chair faces -Z with Chester on a fallback row in front. Turning
  * toward the chair instead would produce exactly the opposite heading. */
 FestivalTrip*t=stage_identity(1640210983u,true);
 memcpy(mock.chairs[0].transform+24,(float[]){0,1,0,0},16);
 face_tick(0);CHECK(ctl.travel.conducting==1&&t->turned&&!mock.turns);
 face_tick(2200);CHECK(mock.turns==1&&fabs(fabs(mock.last_turn.yaw_deg)-180)<.01);
 turn_result(0);CHECK(t->arrived&&t->attempts==1&&t->origin.x==40);
 memcpy(mock.guest_transform+24,(float[]){0,1,0,0},16);
 face_tick(8200);CHECK(!t->corrections);
 t=stage_identity(2797365275u,true);
 memcpy(mock.chairs[0].transform+24,(float[]){0,.70710678f,0,.70710678f},16);
 mock.guest_dialog[8]=1;face_tick(0);face_tick(2200);CHECK(!mock.turns);
 mock.guest_dialog[8]=0;face_tick(2200);face_tick(2200);
 CHECK(mock.turns==1&&fabs(mock.last_turn.yaw_deg-90)<.01);
 turn_result(0);travel_end(WORLD);
 CHECK(!memcmp(mock.guest_common+80,(float[]){22,6},8));
 /* Replay Alden's observed targetless search with retained social fields.
  * Real group membership, a conversation, a sequence and movement veto it. */
 t=stage_identity(757847452u,false);
 mock.guest_state[0]=5;mock.guest_state[2]=3;mock.guest_state[12]=2;
 memcpy(mock.guest_state+8,&(uint32_t){6029},4);
 memcpy(mock.guest_group+40,&(uint32_t){ENTITY_A},4);
 face_tick(0);face_tick(2200);CHECK(!t->turned&&!mock.turns);
 memset(mock.guest_group,0,sizeof mock.guest_group);mock.guest_dialog[8]=1;
 face_tick(2200);face_tick(2200);CHECK(!t->turned&&!mock.turns);
 mock.guest_dialog[8]=0;mock.guest_state[121]=0;
 face_tick(2200);face_tick(2200);CHECK(!mock.turns&&!t->turned);
 mock.guest_state[121]=1;mock.guest_common[1675]=1;
 face_tick(2200);face_tick(2200);CHECK(!mock.turns&&!t->turned);
 mock.guest_common[1675]=0;face_tick(2200);CHECK(t->turned);
 set_position(mock.guest_transform,1.12,10.55,8);
 face_tick(2200);CHECK(!mock.turns&&t->turned);
 face_tick(2200);CHECK(mock.turns==1&&!mock.finishes&&fabs(mock.last_turn.x-1.12)<1e-8);
 turn_result(0);CHECK(t->attempts==1&&mock.guest_state[12]==2&&sof_reaction_id(mock.guest_state+8)==6029);
 /* A foreign target is never a reason to turn. A paused approach to
  * one's own bed can turn under borrowed hours without finishing a task. */
 t=stage_identity(757847452u,false);
 mock.guest_state[0]=6;mock.guest_state[2]=5;mock.guest_state[12]=3;
 memcpy(mock.guest_common+72,&(uint32_t){3161},4);
 memcpy(mock.guest_common+64,&(uint32_t){2108},4);
 face_tick(0);face_tick(2200);CHECK(!mock.turns&&!t->turned);
 memcpy(mock.guest_common+64,&(uint32_t){3161},4);
 ctl.ignore_bedtimes=false;face_tick(2200);face_tick(2200);CHECK(!mock.turns&&!t->turned);
 ctl.ignore_bedtimes=true;face_tick(2200);face_tick(2200);
 CHECK(mock.turns==1&&!mock.finishes&&sof_reaction_id(mock.guest_common+64)==3161);
 turn_result(0);audience_end(WORLD);travel_end(WORLD);
 CHECK(!memcmp(mock.guest_common+80,(float[]){22,6},8));
 puts("Festival direction: Chester, Mei-Yin, Alden, moving actors, active groups and borrowed hours passed.");
}
static void test_festival_observer(void){
 reset();mock.api.teleport=unused_audience_teleport;
 mock.guest_snapshot_available=true;
 memcpy(mock.guest_identity,&(uint32_t){NPC_A},4);
 FestivalAudience*a=&ctl.party.audience;
 *a=(FestivalAudience){.active=true,.count=1};
 a->guest[0]=(PartyGuest){.actor=ENTITY_A,.npc=NPC_A};
 AudienceSample sample={.ready=true,.on_mark=true};
 uint8_t*b=mock.guest_state;int64_t original=mock.ecs_now-1,observed;
 memcpy(b+32,&original,8);
 audience_watch(WORLD,a,&sample);
 memcpy(&observed,b+32,8);
 CHECK(a->history[0].watching&&a->guest[0].prior_check==original&&observed==mock.ecs_now+14000000000LL);
 mock.ecs_now+=10000000000LL;audience_watch(WORLD,a,&sample);
 CHECK(a->guest[0].prior_check==original&&a->guest[0].early_check==mock.ecs_now+14000000000LL);
 audience_watch(WORLD,a,NULL);memcpy(&observed,b+32,8);
 CHECK(original==observed&&!a->history[0].watching&&!a->guest[0].early_check);
 sample.on_mark=false;audience_watch(WORLD,a,&sample);CHECK(!a->history[0].watching);
 sample.on_mark=true;audience_watch(WORLD,a,&sample);CHECK(a->history[0].watching);
 int64_t changed=mock.ecs_now+2000000000LL;memcpy(b+32,&changed,8);
 audience_watch(WORLD,a,&sample);audience_watch(WORLD,a,&sample);
 CHECK(a->history[0].clock_changed&&!a->history[0].watching);
 audience_end(WORLD);memcpy(&observed,b+32,8);CHECK(observed==changed);
 a->active=true;CHECK(audience_music_gain(a,500)==1.f);
 a->answered_at=100;CHECK(audience_music_gain(a,500)==.76f);
 CHECK(audience_music_gain(a,2850)>.76f&&audience_music_gain(a,2850)<1.f);
 CHECK(audience_music_gain(a,3100)==1.f);
 a->away=true;CHECK(audience_music_gain(a,500)==1.f);
}
static void test_late_conductors(void){
 /* Replay late arrival at 106 s. Supply the last sampled marks between
  * observer ticks, just as in a normal 250 ms party update. */
 festival_fixture();mock.api.teleport=unused_audience_teleport;
 ctl.party.audience.observe_after=mock.now+130000;
 ctl.travel.conducting=1;
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.party.active&&!mock.audio_plays&&!mock.song_cues&&strstr(ctl.party.status,"Mei-Yin"));
 mock.now+=86000;ctl.travel.conducting=3;
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.music.active&&ctl.music.song==ctl.songs.songs&&mock.audio_plays==1&&mock.song_cues==1);
 mock.now+=300;party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(mock.audio_plays==1&&mock.song_cues==1);
 end_party(WORLD);
 festival_fixture();mock.api.teleport=unused_audience_teleport;
 ctl.party.audience.observe_after=mock.now+130000;
 ctl.travel.conducting=2;mock.now+=120000;
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.party.active&&!ctl.music.active&&!mock.audio_plays&&!mock.song_cues&&strstr(ctl.status,"Chester"));
 festival_setup();music_start(WORLD,sof_native_status(),mock.now,"lute-01");
 CHECK(ctl.music.active);request_festival();
 CHECK(ctl.party.active&&!ctl.party.attempted_music&&!ctl.music.active&&!mock.song_cues);
 end_party(WORLD);
 CHECK(!ctl.party.active&&!mock.song_cues);
 puts("PASS: late conductors, song one held, timeout, band upgrade and cancellation");
}
static void test_festival_score_owner(void){
 test_late_conductors();
 test_festival_facing();
 test_festival_principals();
 test_festival_observer();
 test_borrowed_stars();
 festival_setup();mock.festival_version=1;request_festival();
 CHECK(!ctl.party.active&&!mock.stem_checks&&!mock.seat_calls&&strstr(ctl.status,"Festival Lights"));
 festival_setup();ctl.songs.count=14;request_festival();
 CHECK(!ctl.party.active&&!mock.stem_checks&&!mock.seat_calls&&strstr(ctl.status,"music is incomplete"));
 festival_setup();mock.missing_stem=true;request_festival();
 CHECK(!ctl.party.active&&mock.stem_checks==60&&!mock.seat_calls&&strstr(ctl.status,"music is incomplete"));
 festival_fixture();mock.refuse_cue=true;party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.party.active&&!ctl.music.active&&strstr(ctl.status,"Festival stopped"));
 for(unsigned cancel=0;cancel<3;cancel++){
  festival_fixture();mock.api.world_tick=festival_world_tick;
  mock.festival_tick=4000;
  party_tick(WORLD,sof_native_status(),mock.now);
  ctl.music.song=&ctl.songs.songs[14];ctl.party.festival_act=3;
  ctl.party.audience.active=true;ctl.party.audience.count=1;
  mock.now=ctl.music.deadline;
  if(cancel==1)music_user_stop();
  else{
   ctl.party.audience.away=cancel==2;
   music_tick(WORLD,sof_native_status(),mock.now);
  }
  if(!cancel){
   CHECK(!strcmp(mock.festival_message,"17 202 0 5600 15 2 4000"));
   CHECK(mock.bow_cues==1&&!mock.stop_cues&&!ctl.music.active);
   CHECK(ctl.party.festival_bow&&ctl.party.audience.tail==mock.now+6000);
   music_user_stop();
   CHECK(!ctl.party.audience.tail&&!ctl.party.festival_bow);
  }else CHECK(!mock.bow_cues);
  CHECK(mock.stop_cues==1&&!strcmp(mock.festival_message,"17 202 0 0 0"));
 }
 {
  festival_fixture();
  mock.api.world_tick=festival_world_tick;
  mock.festival_tick=1000;
  mock.festival_version=1; /* No mid-show switch back to the old fireworks. */
  for(unsigned track=1;track<=15;track++){
   unsigned start=1000+(track-1)*1800;
   if(track>1)mock.festival_tick+=15; /* Delivery in a later party callback. */
   party_tick(WORLD,sof_native_status(),mock.now);
   CHECK(ctl.music.active&&ctl.party.owns_music&&mock.song_cues==track);
   char expected[65],suffix[24]="",song_id[16];
   snprintf(song_id,sizeof song_id,"lute-%02u",track);
   CHECK(!strcmp(ctl.music.song->id,song_id));
   CHECK(ctl.music.start_tick==start);
   snprintf(suffix,sizeof suffix," 2 %u",start);
   snprintf(expected,sizeof expected,"17 202 %u 30000 %u%s",track<=3?1:track<15?2:3,track,suffix);
   CHECK(!strcmp(mock.festival_message,expected));
   while(mock.now+250<ctl.music.deadline){
    mock.now+=250;
    party_tick(WORLD,sof_native_status(),mock.now);
   }
   CHECK(show_spawns==0&&mock.stem_checks==60);
   mock.now=ctl.music.deadline;
   mock.festival_tick=start+1800;
   music_tick(WORLD,sof_native_status(),mock.now);
  }
  CHECK(show_spawns==0);
  CHECK(mock.stop_cues==1&&!mock.bow_cues&&!ctl.music.active&&!ctl.party.festival_act);
  party_tick(WORLD,sof_native_status(),mock.now);
  CHECK(!ctl.party.active&&mock.stop_cues==1);
 }
 festival_fixture();
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!strcmp(mock.festival_message,"17 202 1 30000 1 2")); /* No world_tick service. */
 ctl.intents[ctl.pending++]=(Intent){.action=SOF_UI_FESTIVAL_SHOW};
 music_user_stop();
 CHECK(mock.stop_cues==1&&!ctl.pending&&!ctl.music.active);
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(mock.stop_cues==1&&!ctl.party.active);
 festival_fixture();
 mock.api.world_tick=festival_world_tick;
 party_tick(WORLD,sof_native_status(),mock.now);
 CHECK(mock.song_cues==1&&!strcmp(mock.festival_message,"17 202 1 30000 1 2")); /* Unknown tick. */
 sof_native_external_load();
 CHECK(!mock.festival_message[0]&&!ctl.party.active&&!ctl.music.active);
 festival_fixture();
 party_tick(WORLD,sof_native_status(),mock.now);
 mock.load_generation++;
 sof_native_external_tick(WORLD);
 CHECK(!mock.festival_message[0]&&!ctl.music.active&&!ctl.party.active);
}
static void test_music_lifecycle(void){
 test_festival_score_owner();
 music_fixture();
 for(unsigned i=0;i<15;i++)mock.song_durations[i]=24000+i*100;
 sof_music_catalogue_load(&ctl.songs,L"private");
 music_start(WORLD,sof_native_status(),mock.now,"lute-01");
 CHECK(ctl.music.active);
 ctl.party=(VillageParty){.active=true,.owns_music=true,.festival_act=1};
 mock.api.spawn=test_show_spawn;
 for(unsigned i=1;i<15;i++){
  mock.now=ctl.music.deadline;music_tick(WORLD,sof_native_status(),mock.now);
  CHECK(ctl.music.active&&ctl.music.song==&ctl.songs.songs[i]&&ctl.party.festival_act==(i==14?3:i<3?1:2));
 }
 mock.now=ctl.music.deadline;music_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.music.active&&!ctl.party.owns_music&&mock.audio_plays==15);
 reset();music_start_request();CHECK(!ctl.music.active&&!mock.audio_plays&&!mock.seat_calls&&!mock.release_calls);
 for(unsigned bad=0;bad<2;bad++){
  music_fixture();mock.audio_duration=bad?60001:0;SofAssignmentPool before=mock.pool;
  music_start_request();CHECK(!ctl.music.active&&!mock.audio_plays&&memcmp(&before,&mock.pool,sizeof before)==0);
 }
 music_fixture();mock.audio_ok=false;music_start_request();CHECK(!ctl.music.active&&mock.audio_plays==1&&!mock.audio_stops&&!mock.release_calls);
 music_fixture();music_start_request();CHECK(ctl.music.active&&mock.audio_plays==1&&!mock.audio_stops&&!mock.seat_calls&&!mock.release_calls);
 CHECK(ctl.music.entity==ENTITY_B&&ctl.music.chair==CHAIR_B&&ctl.music.deadline==mock.now+15000);
 mock.now+=14999;music_tick(WORLD,sof_native_status(),mock.now);CHECK(ctl.music.active&&!mock.audio_stops);
 mock.now++;music_tick(WORLD,sof_native_status(),mock.now);CHECK(!ctl.music.active&&mock.audio_stops==1);
 music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_plays==1&&mock.audio_stops==1); /* no automatic replay */
 music_fixture();music_start_request();
 Intent repeat={.action=SOF_UI_MUSIC_REPEAT,.enabled=true,.session=mock.pool.session};execute(WORLD,&repeat);
 for(unsigned pass=0;pass<3;pass++){
  mock.now=ctl.music.deadline;music_tick(WORLD,sof_native_status(),mock.now);
  CHECK(ctl.music.active&&mock.audio_plays==pass+2);
 }
 repeat.enabled=false;execute(WORLD,&repeat);
 mock.now=ctl.music.deadline;music_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.music.active&&mock.audio_plays==4);
 for(unsigned reason=0;reason<11;reason++){
  music_fixture();music_start_request();SofAssignment*a=sof_pool_find(&mock.pool,SOF_VALORY_ID);
  ctl.repeat_song=true;mock.now=ctl.music.deadline;
  switch(reason){
   case 0:sof_native_release(SOF_VALORY_ID);break;
   case 1:mock.pool.armed=false;break;
   case 2:mock.authorized=false;break;
   case 3:mock.pool.session++;break;
   case 4:mock.load_generation++;break;
   case 5:mock.residents[1].entity++;break;
   case 6:a->request.chair=CHAIR_C;break;
   case 7:mock.residents[1].spawned=false;break;
   case 8:mock.day_hour=23;break;
   case 9:mock.day_hour=NAN;break;
   case 10:mock.residents[1].wake_hour=NAN;break;
  }
  music_tick(WORLD,sof_native_status(),mock.now);CHECK(!ctl.music.active&&mock.audio_plays==1&&mock.audio_stops==1);
 }
 music_fixture();music_start_request();sof_native_external_load();CHECK(!ctl.music.active&&mock.audio_stops==1);
 music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_plays==1); /* load never resumes a song */
 music_fixture();music_start_request();sof_native_external_fault(WORLD,0xe1234567u,"resident scan");CHECK(!ctl.music.active&&mock.audio_stops==1&&!ctl.bound);
 music_fixture();music_start_request();ctl.bound=false;Intent stop={.action=SOF_ACTION_MUSIC_STOP};execute(WORLD,&stop);CHECK(!ctl.music.active&&mock.audio_stops==1);
 music_fixture();music_start_request();mock.now+=500;music_start_request();CHECK(ctl.music.active&&mock.audio_plays==2&&mock.audio_stops==1&&ctl.music.deadline==mock.now+15000);
 /* Releasing someone else must not stop Valory's performance. */
 held(NPC_A,CHAIR_A,0);sof_native_release(NPC_A);music_tick(WORLD,sof_native_status(),mock.now);CHECK(ctl.music.active&&mock.audio_plays==2&&mock.audio_stops==1);
 music_stop();CHECK(!ctl.music.active&&mock.audio_stops==2);
}
static void test_music_distance(void){
 CHECK(music_distance_gain(0)==.30f&&music_distance_gain(2)==.30f&&music_distance_gain(15)==0&&music_distance_gain(100)==0);
 CHECK(music_distance_gain(NAN)==0&&music_distance_gain(INFINITY)==0&&music_distance_gain(-1)==0);
 float previous=.30f;for(unsigned i=0;i<=300;i++){float gain=music_distance_gain(i/10.0);CHECK(gain>=0&&gain<=previous);previous=gain;}
 CHECK(fabsf(music_distance_gain(8.5)-.075f)<.00001f);
 CHECK(festival_distance_gain(0)==.30f&&festival_distance_gain(3)==.30f&&festival_distance_gain(12)==.255f);
 CHECK(!festival_distance_gain(NAN)&&!festival_distance_gain(INFINITY)&&!festival_distance_gain(-1));
 CHECK(festival_distance_gain(8.5)>.27f&&festival_distance_gain(15)>.21f&&!festival_distance_gain(25));
 previous=.30f;
 for(unsigned i=0;i<=3000;i++){float gain=festival_distance_gain(i/100.0);CHECK(gain>=0&&gain<=previous);previous=gain;}
 music_fixture();ctl.party.active=true;ctl.party.festival_act=1;
 set_position(mock.player_transform,12,0,0);music_start_request();
 CHECK(ctl.music.active&&mock.audio_gain==.255f);
 ctl.party.festival_act=3;set_position(mock.player_transform,20,0,0);
 music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==festival_distance_gain(20));
 mock.player_position_missing=true;music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==0);
 mock.player_position_missing=false;ctl.party.festival_act=0;
 music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==0&&mock.audio_plays==1);
 music_stop();
 music_fixture();set_position(mock.player_transform,5,0,0);music_start_request();
 CHECK(ctl.music.active&&fabs(ctl.music.distance-5)<.00001&&fabsf(mock.audio_gain-music_distance_gain(5))<.00001f);
 uint64_t deadline=ctl.music.deadline;music_tick(WORLD,sof_native_status(),mock.now);CHECK(!mock.audio_gain_updates);
 set_position(mock.player_transform,15,0,0);mock.now+=100;music_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.music.active&&mock.audio_gain==0&&mock.audio_plays==1&&ctl.music.deadline==deadline);
 set_position(mock.player_transform,1,0,0);mock.now+=100;music_tick(WORLD,sof_native_status(),mock.now);
 CHECK(mock.audio_gain==.30f&&mock.audio_plays==1&&ctl.music.deadline==deadline);
 mock.player_position_missing=true;music_tick(WORLD,sof_native_status(),mock.now);CHECK(ctl.music.active&&mock.audio_gain==0&&isnan(ctl.music.distance));
 mock.player_position_missing=false;music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==.30f&&mock.audio_plays==1);
 SofAssignment*a=sof_pool_find(&mock.pool,SOF_VALORY_ID);a->position=(SofPoint){100,0,0};set_position(mock.player_transform,105,0,0);
 music_tick(WORLD,sof_native_status(),mock.now);CHECK(fabs(ctl.music.distance-5)<.00001);
 a->position.y=12;music_tick(WORLD,sof_native_status(),mock.now);CHECK(fabs(ctl.music.distance-13)<.00001&&mock.audio_gain>0);
 a->position.x=NAN;music_tick(WORLD,sof_native_status(),mock.now);CHECK(ctl.music.active&&mock.audio_gain==0);
 music_fixture();mock.player_position_missing=true;music_start_request();CHECK(!ctl.music.active&&!mock.audio_plays);
 music_fixture();music_start_request();mock.audio_gain_ok=false;set_position(mock.player_transform,10,0,0);
 music_tick(WORLD,sof_native_status(),mock.now);CHECK(!ctl.music.active&&mock.audio_stops==1&&strstr(ctl.status,"audio error"));
 music_fixture();music_start_request();ctl.pending=INTENTS;const char*args[]={"sof.music.stop"};
 music_command(WORLD,1,args,(void*)(uintptr_t)SOF_ACTION_MUSIC_STOP);CHECK(!ctl.music.active&&mock.audio_stops==1); /* stop is not held up by a full intent queue */
 music_status_command(WORLD,1,args,NULL);CHECK(strstr(mock.last_reply,"stopped")&&strstr(mock.last_reply,"remaining=0"));
 music_fixture();music_start_request();ctl.pending=INTENTS;
 for(size_t i=0;i<INTENTS;i++)ctl.intents[i]=(Intent){.action=SOF_ACTION_MUSIC_START};
 ctl.intents[3]=(Intent){.action=SOF_UI_SELECT,.npc_id=NPC_A};
 SofUiRequest stop_request={.action=SOF_UI_MUSIC_STOP};CHECK(dispatch(WORLD,&stop_request,NULL));
 CHECK(!ctl.music.active&&mock.audio_stops==1&&ctl.pending==1&&ctl.intents[0].action==SOF_UI_SELECT&&ctl.intents[0].npc_id==NPC_A);
 CHECK(sof_pool_find(&mock.pool,SOF_VALORY_ID)->status==SOF_STATUS_HOLDING&&!mock.seat_calls&&!mock.release_calls);
 reset();mock.audio_active=true;CHECK(!ctl.music.active);sof_native_external_fault(WORLD,0xe1234567u,"controller bridge");
 CHECK(!mock.audio_active&&mock.audio_stops==1); /* cleanup covers an interrupted backend startup */
}
static void test_music_saved_levels(void){
 music_fixture();mock.audio_levels=(SofAudioLevels){.5f,.5f,.5f};music_start_request();
 CHECK(ctl.music.active&&fabsf(mock.audio_gain-.0375f)<.000001f&&mock.audio_plays==1);
 uint64_t deadline=ctl.music.deadline;SofAssignmentPool before=mock.pool;
 mock.audio_levels.effects=0;mock.now+=1000;music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==0&&ctl.music.active);
 mock.audio_levels=(SofAudioLevels){1,1,0};mock.now+=1000;music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==0&&ctl.music.active);
 mock.audio_levels=(SofAudioLevels){0,1,1};mock.now+=1000;music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==0&&ctl.music.active);
 mock.audio_levels=(SofAudioLevels){1,1,1};mock.audio_settings_ok=false;mock.now+=1000;music_tick(WORLD,sof_native_status(),mock.now);CHECK(mock.audio_gain==0&&ctl.music.active);
 mock.audio_settings_ok=true;mock.now+=1000;music_tick(WORLD,sof_native_status(),mock.now);
 CHECK(mock.audio_gain==.30f&&mock.audio_plays==1&&ctl.music.deadline==deadline&&memcmp(&before,&mock.pool,sizeof before)==0);
 music_fixture();mock.audio_settings_ok=false;music_start_request();CHECK(!ctl.music.active&&!mock.audio_plays&&strstr(ctl.status,"audio settings"));
 CHECK(!mock.seat_calls&&!mock.release_calls);
}
static void test_music_catalogue(void){
 reset();CHECK(ctl.songs.count==1&&!strcmp(sof_music_song(&ctl.songs,"")->id,"preview"));
 for(unsigned i=0;i<15;i++)mock.song_durations[i]=24000+i*100;
 sof_music_catalogue_load(&ctl.songs,L"private");CHECK(ctl.songs.count==15&&!strcmp(sof_music_song(&ctl.songs,NULL)->id,"lute-09"));
 CHECK(!sof_music_song(&ctl.songs,"preview")&&!sof_music_song(&ctl.songs,"..\\other.wav"));
 mock.song_durations[0]=0;mock.song_durations[8]=60001;sof_music_catalogue_load(&ctl.songs,L"private");
 CHECK(ctl.songs.count==13&&!strcmp(sof_music_song(&ctl.songs,"")->id,"lute-02"));
 memset(mock.song_durations,0,sizeof mock.song_durations);mock.audio_duration=0;sof_music_catalogue_load(&ctl.songs,L"private");CHECK(!ctl.songs.count&&!sof_music_song(&ctl.songs,""));
 wchar_t too_long[256];for(unsigned i=0;i<255;i++)too_long[i]=L'x';too_long[255]=0;
 sof_music_catalogue_load(&ctl.songs,too_long);CHECK(!ctl.songs.count);sof_music_catalogue_load(&ctl.songs,NULL);CHECK(!ctl.songs.count);
 music_fixture();mock.song_durations[0]=25000;mock.song_durations[8]=31509;sof_music_catalogue_load(&ctl.songs,L"private");
 music_start_request();CHECK(ctl.music.active&&!strcmp(ctl.music.song->id,"lute-09")&&ctl.music.deadline==mock.now+31509&&wcsstr(mock.last_audio_path,L"lute-09.wav"));
 SofAssignmentPool before=mock.pool;Intent start={.action=SOF_ACTION_MUSIC_START,.session=mock.pool.session};snprintf(start.key,sizeof start.key,"..\\other.wav");
 execute(WORLD,&start);CHECK(mock.audio_plays==1&&!mock.audio_stops&&ctl.music.active&&memcmp(&before,&mock.pool,sizeof before)==0);
 const char*bad[]={"sof.music.start","missing"};music_command(WORLD,2,bad,(void*)(uintptr_t)SOF_ACTION_MUSIC_START);CHECK(!ctl.pending&&strstr(mock.last_reply,"Unknown"));
 char key[]="lute-01";SofUiRequest request={.action=SOF_UI_MUSIC_START,.key=key};CHECK(dispatch(WORLD,&request,NULL));key[5]='9';
 CHECK(ctl.pending==1&&!strcmp(ctl.intents[0].key,"lute-01"));start=ctl.intents[0];ctl.pending=0;mock.now+=1000;execute(WORLD,&start);
 CHECK(mock.audio_plays==2&&mock.audio_stops==1&&ctl.music.deadline==mock.now+25000&&!strcmp(ctl.music.song->id,"lute-01")&&wcsstr(mock.last_audio_path,L"lute-01.wav"));
 /* A removed/invalid alternative must not silence the current song. */
 mock.song_durations[8]=0;snprintf(start.key,sizeof start.key,"lute-09");execute(WORLD,&start);
 CHECK(mock.audio_plays==2&&mock.audio_stops==1&&ctl.music.active&&!strcmp(ctl.music.song->id,"lute-01")&&memcmp(&before,&mock.pool,sizeof before)==0);
 music_stop();
}
static void test_manual_reservation_handoff(void){
 /* Native command/F7 bridge copies the target and defers all seating work. */
 reset();CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));
 CHECK(ctl.pending==1&&!mock.seat_calls&&!mock.departure_calls);
 CHECK(ctl.intents[0].target==CHAIR_A&&ctl.intents[0].npc_id==NPC_A);
 mock.chairs[0].setup[4]^=1;execute(WORLD,&ctl.intents[0]);
 CHECK(!mock.seat_calls&&!ctl.recall.active);
 reset();mock.pool.armed=false;CHECK(!sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));
 CHECK(!ctl.pending);mock.pool.armed=true;ctl.pending=INTENTS;
 CHECK(!sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));
 reset();CHECK(!sof_native_external_request_seat(NULL,NPC_A,CHAIR_A));
 CHECK(!sof_native_external_request_seat(WORLD,NPC_A,0));
 mock.pool.session++;CHECK(!sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));
 CHECK(!ctl.pending&&!mock.seat_calls);
 /* Emily's quarantine failure: desired chair owned by self, but the native
  * actor is doing a different task. Manual seating needs the guarded handoff. */
 reset();set_owner(CHAIR_A,ENTITY_A);mock.native_seat_not_ready=true;
 capture_ui_target(WORLD);SofUiRequest request={.action=SOF_UI_SEAT_AT_TARGET,.npc_id=NPC_A};
 CHECK(dispatch(WORLD,&request,NULL));execute(WORLD,&ctl.intents[0]);
 CHECK(ctl.recall.active&&!mock.seat_calls);
 CHECK(mock.departure_calls==1&&mock.departures[0]==NPC_A&&mock.departure_chairs[0]==CHAIR_A);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1);
 CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_A);
 /* Correct native Sitting keeps its pose; an explicit request can replace
  * another known resident's native lease on the exact aimed chair. */
 reset();set_owner(CHAIR_A,ENTITY_A);capture_ui_target(WORLD);
 CHECK(dispatch(WORLD,&request,NULL));execute(WORLD,&ctl.intents[0]);
 CHECK(mock.seat_calls==1&&!mock.departure_calls);
 reset();set_owner(CHAIR_A,ENTITY_B);capture_ui_target(WORLD);
 CHECK(dispatch(WORLD,&request,NULL));execute(WORLD,&ctl.intents[0]);
 CHECK(!mock.seat_calls&&mock.departure_calls==1&&ctl.recall.active);
 CHECK(mock.departures[0]==NPC_B&&mock.departure_chairs[0]==CHAIR_A);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1);
 /* Refusal remains bounded; a later manual release cancels preparation. */
 reset();set_owner(CHAIR_A,ENTITY_A);mock.native_seat_not_ready=true;mock.departure_refuse=true;
 capture_ui_target(WORLD);CHECK(dispatch(WORLD,&request,NULL));execute(WORLD,&ctl.intents[0]);
 CHECK(ctl.recall.active&&!mock.seat_calls);mock.now+=3000;
 recall_tick(WORLD,sof_native_status(),mock.now);CHECK(!ctl.recall.active&&!mock.seat_calls);
 reset();set_owner(CHAIR_A,ENTITY_A);mock.native_seat_not_ready=true;capture_ui_target(WORLD);
 CHECK(dispatch(WORLD,&request,NULL));execute(WORLD,&ctl.intents[0]);CHECK(ctl.recall.active);
 Intent release={.action=SOF_UI_RELEASE,.npc_id=NPC_A,.session=mock.pool.session};execute(WORLD,&release);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&!mock.seat_calls&&mock.release_calls==1);
 /* Captured chair identity must still match when the intent executes. */
 reset();capture_ui_target(WORLD);CHECK(dispatch(WORLD,&request,NULL));
 mock.chairs[0].setup[4]^=1;execute(WORLD,&ctl.intents[0]);
 CHECK(!mock.seat_calls&&!mock.departure_calls&&!ctl.recall.active);
}
static void test_same_resident_reseat(void){
 reset();held(NPC_A,CHAIR_A,0);sof_native_release(NPC_A);clear_call_counts();
 CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));execute(WORLD,&ctl.intents[0]);
 CHECK(ctl.recall.active&&!mock.release_calls&&!mock.departure_calls&&!mock.seat_calls);
 mock.now+=150;recall_tick(WORLD,sof_native_status(),mock.now);CHECK(ctl.recall.active&&!mock.seat_calls);
 finish_release(NPC_A);mock.now+=150;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1&&!mock.departure_calls);
}
static void test_f8_edges(void){
 reset();mock.foreground=true;
 for(unsigned i=0;i<4;i++){
  mock.f8=true;
  if(i%2){
   CHECK(opened_window.close_key==VK_F8);
   EmfUiEvent close={.kind=EMF_UI_CLOSED,.reason=EMF_UI_BY_PLAYER};
   opened_window.cb(WORLD,&close,opened_window.user);
  }
  sof_native_external_tick(WORLD);CHECK(!sof_ui_is_open());
  sof_native_external_tick(WORLD);CHECK(!sof_ui_is_open());
  mock.f8=false;sof_native_external_tick(WORLD);CHECK(sof_ui_is_open()==(i%2==0));
 }
 CHECK(mock.window_opens==2&&mock.window_closes==0);
}
static void test_alternate_menu_edges(void){
 reset();
 mock.menu_control=mock.menu_alt=mock.menu_letter=true;
 sof_native_external_tick(WORLD);CHECK(!sof_ui_is_open()); /* background */
 mock.foreground=true;
 sof_native_external_tick(WORLD);CHECK(!sof_ui_is_open()); /* still held */
 mock.menu_letter=false;sof_native_external_tick(WORLD);
 mock.menu_alt=false;mock.menu_letter=true;
 sof_native_external_tick(WORLD);CHECK(!sof_ui_is_open()); /* plain Ctrl+M */
 mock.menu_alt=true;sof_native_external_tick(WORLD);CHECK(!sof_ui_is_open()); /* M already down */
 mock.menu_letter=false;sof_native_external_tick(WORLD);
 mock.menu_letter=true;sof_native_external_tick(WORLD);CHECK(sof_ui_is_open());
 sof_native_external_tick(WORLD);CHECK(sof_ui_is_open());
 CHECK(open_rename_prompt(3,"Preset 3",NULL));
 mock.menu_letter=false;sof_native_external_tick(WORLD);
 mock.menu_letter=true;sof_native_external_tick(WORLD);CHECK(sof_ui_is_open());
 mock.rename_save=true;sof_native_external_tick(WORLD);CHECK(sof_ui_is_open());
 mock.menu_letter=false;sof_native_external_tick(WORLD);
 mock.menu_letter=mock.f8=true;
 sof_native_external_tick(WORLD);CHECK(!sof_ui_is_open()); /* both shortcuts toggle once */
 CHECK(mock.window_opens==1&&mock.window_closes==1);
}
static void test_rename_dialog_lifetime(void){
 CHECK(FindResourceW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(SOF_PRESET_DIALOG_ID),MAKEINTRESOURCEW(5))!=NULL);
 reset();mock.foreground=true;sof_native_external_tick(WORLD);CHECK(sof_ui_toggle(WORLD));
 CHECK(open_rename_prompt(3,"Preset 3",NULL)&&!open_rename_prompt(4,"Preset 4",NULL));
 mock.f8=true;sof_native_external_tick(WORLD);CHECK(sof_ui_is_open()&&sof_native_external_text_entry());
 mock.f8=false;mock.rename_save=true;sof_native_external_tick(WORLD);
 const SofScene *saved=sof_scene_find(&ctl.content,"preset-3");CHECK(saved&&!strcmp(saved->name,"Winter feast"));
 CHECK(open_rename_prompt(4,"Preset 4",NULL));sof_ui_close();CHECK(sof_ui_toggle(WORLD));
 mock.rename_save=true;sof_native_external_tick(WORLD);
 CHECK(mock.rename_cancelled&&!sof_scene_find(&ctl.content,"preset-4"));
 CHECK(open_rename_prompt(5,"Preset 5",NULL));ctl.ui_epoch++;mock.rename_save=true;
 sof_native_external_tick(WORLD);CHECK(mock.rename_cancelled&&!sof_scene_find(&ctl.content,"preset-5"));sof_ui_close();
}
static void test_manual_replacement(void){
 /* The F7 bridge captures one chair. It waits for an owned seat to release
  * before queuing the selected resident, without reissuing the release. */
 reset();held(NPC_B,CHAIR_A,0);clear_call_counts();
 CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));execute(WORLD,&ctl.intents[0]);
 CHECK(ctl.recall.active&&mock.release_calls==1&&!mock.seat_calls&&!mock.departure_calls);
 CHECK(sof_pool_find(&mock.pool,NPC_B)->status==SOF_STATUS_RELEASE_PENDING);
 mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(ctl.recall.active&&mock.release_calls==1&&!mock.seat_calls);
 finish_release(NPC_B);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1&&sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_A);

 /* Cancel a queued ticket before reuse, even when native ownership is zero. */
 reset();CHECK(sof_native_seat(NPC_B,CHAIR_A));clear_call_counts();
 CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));execute(WORLD,&ctl.intents[0]);
 CHECK(!sof_assignment_live(sof_pool_find(&mock.pool,NPC_B))&&mock.release_calls==1&&!mock.seat_calls);
 mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1);

 /* A leftover reservation on the old chair preserves the resident's new chair. */
 reset();held(NPC_B,CHAIR_B,0);set_owner(CHAIR_A,ENTITY_B);clear_call_counts();
 CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));execute(WORLD,&ctl.intents[0]);
 CHECK(ctl.recall.active&&mock.stale_calls==1&&!mock.release_calls&&!mock.departure_calls&&!mock.seat_calls);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1&&sof_pool_find(&mock.pool,NPC_B)->status==SOF_STATUS_HOLDING);

 /* Unverified owners, bedtime, and a changed reservation block the request. */
 for(unsigned mode=0;mode<3;mode++){
  reset();set_owner(CHAIR_A,mode==0?999:ENTITY_B);
  if(mode!=0){SofResidentView*sleeping=&mock.residents[mode-1];sleeping->sleep_hour=7;sleeping->wake_hour=9;}
  CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));execute(WORLD,&ctl.intents[0]);
  CHECK(!ctl.recall.active&&!mock.seat_calls&&!mock.departure_calls&&!mock.release_calls);
 }
 reset();set_owner(CHAIR_A,ENTITY_A);mock.native_seat_not_ready=true;
 CHECK(sof_native_external_request_seat(WORLD,NPC_A,CHAIR_A));execute(WORLD,&ctl.intents[0]);
 CHECK(ctl.recall.active&&mock.departure_calls==1);
 set_owner(CHAIR_A,ENTITY_B);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.departure_calls==1&&!mock.seat_calls);
}
static void test_own_reservation_handoff(void){
 /* A native actor can reserve its own desired seat while still approaching
  * or targeting another activity. Do not queue it into the self-owner wait. */
 reset();SofScene scene=pair_scene();set_owner(CHAIR_A,ENTITY_A);mock.native_seat_not_ready=true;
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(ctl.recall.active&&!mock.seat_calls);
 CHECK(mock.departure_calls==1&&mock.departures[0]==NPC_A&&mock.departure_chairs[0]==CHAIR_A);
 set_owner(CHAIR_A,0);mock.now+=recall_poll_ms(ctl.recall.recall_metres);recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==2);
 /* Already seated correctly: preserve the native pose, use adoption. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_A);
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(!ctl.recall.active&&mock.seat_calls==2&&!mock.departure_calls);
 /* A held mod assignment remains untouched even if a later read is unsure. */
 reset();scene=pair_scene();held(NPC_A,CHAIR_A,0);clear_call_counts();mock.native_seat_not_ready=true;
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(mock.seat_calls==1&&!mock.departure_calls);
 /* A refused departure stays bounded. Its timeout leaves the other seat usable. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_A);mock.native_seat_not_ready=true;mock.departure_refuse=true;
 CHECK(recall_scene(WORLD,&scene,0,0));CHECK(ctl.recall.active&&!mock.seat_calls);
 mock.now+=3000;recall_tick(WORLD,sof_native_status(),mock.now);
 CHECK(!ctl.recall.active&&mock.seat_calls==1&&!sof_pool_find(&mock.pool,NPC_A));
 /* Scheduled single-resident routines must not perform a handoff. */
 reset();scene=pair_scene();set_owner(CHAIR_A,ENTITY_A);mock.native_seat_not_ready=true;
 CHECK(!recall_scene(WORLD,&scene,NPC_A,55));CHECK(!mock.seat_calls&&!mock.departure_calls);
}
static void test_excluded_visits(void){
 reset();
 SofUiRequest action={.action=SOF_UI_VISIT_HERE,.npc_id=NPC_A};
 CHECK(!dispatch(WORLD,&action,NULL));
 action.action=SOF_UI_RETURN_GUEST;CHECK(!dispatch(WORLD,&action,NULL));
 CHECK(!mock.guest_moves && !ctl.pending);
}
static void start_auto_seat(const char *key){
 SofUiRequest ask={.action=SOF_UI_AUTO_SEAT,.key=key};
 CHECK(dispatch(WORLD,&ask,NULL));execute(WORLD,&ctl.intents[--ctl.pending]);
}
static void observe_auto_seats(void){
 SofAssignmentView a[SOF_MAX_ASSIGNMENTS];size_t n=sof_native_assignments(a,SOF_MAX_ASSIGNMENTS);
 observe_recall_report(&ctl.recall_report,a,n,mock.residents,2,mock.day_hour);
 finish_auto_seats();
}
static void test_auto_seat(void){
 reset();mock.foreground=true;mock.aiming=true;
 set_position(mock.chairs[1].transform,3,3,0); /* Directly above the aim point, on another floor. */
 held(NPC_A,CHAIR_A,0);clear_call_counts();
 start_auto_seat(NULL);
 auto_seat_tick(WORLD,sof_native_status(),false);CHECK(ctl.auto_aim&&strstr(ctl.auto_hint,"2 usable chairs, 2 matched guests")&&!mock.seat_calls);
 mock.confirm_auto=true;auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(ctl.auto_pending&&!ctl.auto_aim&&mock.seat_calls==1);
 CHECK(sof_pool_find(&mock.pool,NPC_A)->request.chair==CHAIR_A&&sof_pool_find(&mock.pool,NPC_B)->request.chair==CHAIR_C);
 observe_auto_seats();CHECK(ctl.auto_pending);
 SofAssignment *failed=sof_pool_find(&mock.pool,NPC_B);sof_pool_finish(failed,SOF_STATUS_FAILED);
 observe_auto_seats();
 const SofScene*saved=sof_scene_find(&ctl.content,"auto-banquet-1");
 CHECK(!ctl.auto_pending&&saved&&saved->assignment_count==1&&saved->assignments[0].npc_id==NPC_A);
 CHECK(strstr(ctl.status,"2 attempted, 2 accepted, 1 seated"));
 reload_config();saved=sof_scene_find(&ctl.content,"auto-banquet-1");CHECK(saved&&saved->assignment_count==1);
}
static void test_auto_venues(void){
 reset();mock.foreground=true;mock.aiming=true;
 SofScene legacy=make_scene("auto-banquet",NPC_A,CHAIR_A);
 SofScene manual=make_scene("manual",NPC_A,CHAIR_B);
 char error[256];CHECK(persist_scene(&legacy,error,sizeof error));CHECK(persist_scene(&manual,error,sizeof error));
 SofScene first=make_scene("auto-banquet-1",NPC_A,CHAIR_A);
 CHECK(persist_scene(&first,error,sizeof error));

 /* A second room gets its own slot. Origination room and manual plans survive a reload. */
 set_position(mock.chairs[1].transform,19,0,0);
 set_position(mock.chairs[2].transform,21,0,0);
 set_position(mock.player_transform,20,0,0);
 mock.aim_center=(SofPoint){20,0,0};
 start_auto_seat(NULL);CHECK(ctl.auto_aim&&!strcmp(ctl.auto_scene.id,"auto-banquet-2"));
 auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(strstr(ctl.auto_hint,"Auto Banquet 2")&&strstr(ctl.auto_hint,"2 usable chairs"));
 mock.confirm_auto=true;auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(ctl.auto_pending&&mock.seat_calls==2);
 promote(NPC_A);promote(NPC_B);observe_auto_seats();
 CHECK(strstr(ctl.status,"Saved Auto Banquet 2 (2 seats)"));
 reload_config();
 const SofScene *room=sof_scene_find(&ctl.content,"auto-banquet-2");
 CHECK(room&&room->assignment_count==2&&room->assignments[0].target.position[0]==19&&room->assignments[1].target.position[0]==21);
 const SofScene *earlier=sof_scene_find(&ctl.content,"auto-banquet-1");
 CHECK(earlier&&earlier->assignment_count==1&&earlier->assignments[0].target.position[0]==1);
 CHECK(sof_scene_find(&ctl.content,"auto-banquet")&&sof_scene_find(&ctl.content,"manual"));

 /* Reopen venue 2 while one resident is unloaded. Both saved seats survive. */
 mock.confirm_auto=false;mock.residents[1].spawned=false;
 start_auto_seat("auto-banquet-2");auto_seat_tick(WORLD,sof_native_status(),false);
 mock.confirm_auto=true;auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(ctl.auto_pending);observe_auto_seats();
 room=sof_scene_find(&ctl.content,"auto-banquet-2");
 CHECK(room&&room->assignment_count==2&&room->assignments[1].npc_id==NPC_B);
 CHECK(strstr(ctl.status,"1 seated")&&strstr(ctl.status,"(2 seats)"));

 /* The explicit update of a legacy slot can transfer a chair to a new guest. */
 mock.confirm_auto=false;
 sof_native_release(NPC_A);finish_release(NPC_A);
 sof_native_release(NPC_B);finish_release(NPC_B);
 set_position(mock.player_transform,0,0,0);mock.aim_center=(SofPoint){3,0,0};
 legacy=make_scene("auto-banquet",NPC_B,CHAIR_A);CHECK(persist_scene(&legacy,error,sizeof error));
 start_auto_seat("auto-banquet");auto_seat_tick(WORLD,sof_native_status(),false);
 mock.confirm_auto=true;auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(ctl.auto_pending);promote(NPC_A);observe_auto_seats();
 earlier=sof_scene_find(&ctl.content,"auto-banquet");
 CHECK(earlier&&earlier->assignment_count==1&&earlier->assignments[0].npc_id==NPC_A);
 room=sof_scene_find(&ctl.content,"auto-banquet-2");
 CHECK(room&&room->assignment_count==2);

 start_auto_seat("manual");CHECK(!ctl.auto_aim&&strstr(ctl.status,"Choose a saved Auto-Seat venue"));
 for(size_t i=ctl.content.scene_count;i<SOF_CONTENT_LEGACY_SCENES;i++){
  snprintf(manual.id,sizeof manual.id,"manual-%zu",i);add_scene(&manual);
 }
 start_auto_seat(NULL);CHECK(!ctl.auto_aim&&strstr(ctl.status,"Arrangement slots are full"));
 start_auto_seat("auto-banquet-2");CHECK(ctl.auto_aim);
 ctl.content_revision++;mock.confirm_auto=false;
 auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(!ctl.auto_aim&&strstr(ctl.status,"Saved arrangements changed"));
}
static void test_auto_guest_list(void){
 reset();wchar_t path[SOF_WORLD_PATH];CHECK(auto_guest_path(path));
 if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)CHECK(DeleteFileW(path));
 load_auto_guests();CHECK(ctl.guest_list_valid&&ctl.guests.all&&auto_guest_included(NPC_A)&&auto_guest_included(NPC_B));
 SofUiRequest uninvite={.action=SOF_UI_SET_AUTO_GUEST,.npc_id=NPC_B,.enabled=false};
 CHECK(dispatch(WORLD,&uninvite,NULL));execute(WORLD,&ctl.intents[--ctl.pending]);
 CHECK(!ctl.guests.all&&ctl.guests.count==1&&auto_guest_included(NPC_A)&&!auto_guest_included(NPC_B));
 bind_loaded_world(sof_native_status());CHECK(ctl.bound&&auto_guest_included(NPC_A)&&!auto_guest_included(NPC_B));
 SofScene plan;size_t chairs=0;CHECK(plan_auto_seats(WORLD,(SofPoint){3,0,0},NULL,&plan,&chairs,false));
 CHECK(plan.assignment_count==1&&plan.assignments[0].npc_id==NPC_A&&!mock.seat_calls);
 mock.residents[0].spawned=false;CHECK(plan_auto_seats(WORLD,(SofPoint){3,0,0},NULL,&plan,&chairs,false));CHECK(!plan.assignment_count);
 mock.residents[0].spawned=true;

 HANDLE held_file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 CHECK(held_file!=INVALID_HANDLE_VALUE);set_auto_guest(0,false);
 CHECK(strstr(ctl.status,"previous selection")&&auto_guest_included(NPC_A));CHECK(CloseHandle(held_file));
 set_auto_guest(0,false);load_auto_guests();
 CHECK(ctl.guest_list_valid&&!ctl.guests.all&&!ctl.guests.count);
 CHECK(plan_auto_seats(WORLD,(SofPoint){3,0,0},NULL,&plan,&chairs,false));CHECK(!plan.assignment_count);
 set_auto_guest(0,true);load_auto_guests();CHECK(ctl.guest_list_valid&&ctl.guests.all);

 const char malformed[]="{\"version\":1,\"all\":false,\"ids\":[1,1]}";
 CHECK(write_profile_bytes(path,malformed,sizeof malformed-1,true)==ERROR_SUCCESS);load_auto_guests();
 CHECK(!ctl.guest_list_valid&&!auto_guest_included(NPC_A));
 CHECK(plan_auto_seats(WORLD,(SofPoint){3,0,0},NULL,&plan,&chairs,false));CHECK(!plan.assignment_count);
 CHECK(DeleteFileW(path));
}
static void test_auto_seat_preview(void){
 reset();mock.foreground=true;mock.aiming=true;start_auto_seat(NULL);
 auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(ctl.auto_preview_ready&&strstr(ctl.auto_hint,"3 usable chairs, 2 matched guests")&&!mock.seat_calls);
 unsigned scans=mock.entity_scans;
 for(unsigned i=0;i<12;i++)auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(mock.entity_scans==scans&&!mock.seat_calls);
 mock.aiming=false;auto_seat_tick(WORLD,sof_native_status(),false);
 mock.aiming=true;auto_seat_tick(WORLD,sof_native_status(),false);CHECK(mock.entity_scans==scans);
 mock.now+=500;auto_seat_tick(WORLD,sof_native_status(),false);CHECK(mock.entity_scans==scans+1);

 set_position(mock.chairs[0].transform,4,0,0);mock.confirm_auto=true;
 auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(strstr(ctl.auto_hint,"3 usable chairs, 2 matched guests")&&strstr(ctl.auto_hint,"Preview changed")&&!mock.seat_calls);
 auto_seat_tick(WORLD,sof_native_status(),false);CHECK(!mock.seat_calls);
 mock.confirm_auto=false;auto_seat_tick(WORLD,sof_native_status(),false);
 mock.confirm_auto=true;auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(!ctl.auto_aim&&!ctl.auto_hint[0]&&ctl.auto_pending&&mock.seat_calls==2);

 reset();mock.foreground=true;mock.aiming=true;start_auto_seat(NULL);
 CHECK(sof_native_seat(NPC_B,CHAIR_B)&&chair_owner(CHAIR_B)==0);clear_call_counts();
 auto_seat_tick(WORLD,sof_native_status(),false);
 CHECK(strstr(ctl.auto_hint,"2 usable chairs, 1 matched guest")&&!mock.seat_calls);
 auto_seat_tick(WORLD,sof_native_status(),true);
 CHECK(!ctl.auto_aim&&!ctl.auto_preview_ready&&!ctl.auto_hint[0]&&!mock.seat_calls);
}
/* The render attachment and spawn-time ownership live in different worlds. */
static struct {
 uint8_t link[8],slot[48],graph[40],tag[16];
 int64_t stamp;
 unsigned destroy_calls;
 bool can_destroy;
} pan_fixture;

static void *pan_component(EmfWorld *w,uint32_t hash,uint32_t entity,uint64_t *size){
 CHECK(w==WORLD);
 *size=0;
 if(entity!=7002)return NULL;
 if(hash==2047873679u){*size=sizeof pan_fixture.link;return pan_fixture.link;}
 if(hash==156636214u){*size=sizeof pan_fixture.slot;return pan_fixture.slot;}
 if(hash==1480156067u){*size=sizeof pan_fixture.stamp;return &pan_fixture.stamp;}
 return NULL;
}
static void *pan_template(EmfWorld *w,uint32_t hash,uint32_t entity,uint64_t *size){
 CHECK(w==WORLD);
 *size=0;
 if(entity==ENTITY_A&&hash==3770689054u){*size=sizeof pan_fixture.graph;return pan_fixture.graph;}
 if(entity==7002&&hash==1507595773u){*size=sizeof pan_fixture.tag;return pan_fixture.tag;}
 return NULL;
}
static uint8_t pan_client(EmfWorld *w){CHECK(w==WORLD);return EMF_WORLD_CLIENT;}
static bool pan_destroy(EmfWorld *w,uint32_t prop){
 CHECK(w==WORLD&&prop==7002);
 pan_fixture.destroy_calls++;
 return pan_fixture.can_destroy;
}
static void test_handpan_attachment_and_release(void){
 reset();
 mock.api.get_component=pan_component;
 mock.api.get_template_component=pan_template;
 mock.api.destroy=pan_destroy;
 band_set_u32(pan_fixture.link,0,ENTITY_A);
 pan_fixture.link[4]=1;
 pan_fixture.slot[41]=8;
 memcpy(pan_fixture.graph,floor_parts[1].graph,sizeof floor_parts[1].graph);
 InterlockedExchange64(&performances[1].render_pair,((uint64_t)ENTITY_A<<32)|7002u);
 band_render(WORLD,NULL);
 CHECK(!band_u32(pan_fixture.slot,44));
 mock.api.world_kind=pan_client;
 band_render(WORLD,NULL);
 CHECK(!band_u32(pan_fixture.slot,44));
 memcpy(pan_fixture.tag,floor_parts[1].tag,sizeof floor_parts[1].tag);
 band_render(WORLD,NULL);
 CHECK(band_u32(pan_fixture.slot,44)==ENTITY_A);
 band_set_u32(pan_fixture.slot,44,ENTITY_B);
 band_render(WORLD,NULL);
 CHECK(band_u32(pan_fixture.slot,44)==ENTITY_B);
 InterlockedExchange64(&performances[1].render_pair,0);

 mock.api.world_kind=mock_world_kind;
 performances[1].actor=ENTITY_A;
 performances[1].prop=7002;
 performances[1].prop_spawn_time=12345;
 pan_fixture.stamp=24680;
 CHECK(remove_instrument(WORLD,&performances[1])&&!pan_fixture.destroy_calls&&!performances[1].prop);
 performances[1].prop=7002;
 pan_fixture.stamp=performances[1].prop_spawn_time;
 CHECK(!remove_instrument(WORLD,&performances[1])&&pan_fixture.destroy_calls==1&&performances[1].prop==7002);
 pan_fixture.can_destroy=true;
 CHECK(remove_instrument(WORLD,&performances[1])&&pan_fixture.destroy_calls==2&&!performances[1].prop);
 CHECK(remove_instrument(WORLD,&performances[1])&&pan_fixture.destroy_calls==2);
 reset_band_session();
}
static bool destroy_floor_fixture(EmfWorld*w,uint32_t entity){
 CHECK(w==WORLD&&entity==CHAIR_A);
 mock_chair(entity)->stamp=0;
 return true;
}
static void test_floor_marks(void){
 reset();
 CHECK(can_route_guest((PartyObservation){.state=14},true));
 CHECK(!can_route_guest((PartyObservation){.state=14},false));
 CHECK(!can_route_guest((PartyObservation){.state=14,.target=77},true));
 CHECK(!can_route_guest((PartyObservation){.state=11},true));
 mock.api.destroy=destroy_floor_fixture;
 MockChair*c=mock_chair(CHAIR_A);
 c->stamp=12345;
 FloorMark*m=&floor_marks[0];
 *m=(FloorMark){.entity=CHAIR_A,.stamp=c->stamp,.retiring=true};
 SofTargetCandidate seat;
 CHECK(!describe_chair(WORLD,CHAIR_A,&seat));
 set_owner(CHAIR_A,ENTITY_A);
 retire_floor_marks(WORLD);
 CHECK(m->entity==CHAIR_A&&c->stamp);
 set_owner(CHAIR_A,0);
 retire_floor_marks(WORLD);
 CHECK(!m->entity&&!c->stamp);
 /* A reused ID belongs to the replacement, even if the old mark was retiring. */
 c->stamp=23456;
 *m=(FloorMark){.entity=CHAIR_A,.stamp=12345,.retiring=true};
 retire_floor_marks(WORLD);
 CHECK(!m->entity&&c->stamp==23456);
}

int main(int argc,char **argv){
 if(argc!=2){fprintf(stderr,"Usage: test_controller <owned-build-directory>\n");return 2;}snprintf(mock.directory,sizeof mock.directory,"%s",argv[1]);
 test_party_barrel();test_party();test_scene_preflight();test_recall_feedback();test_gathering_range();test_keys_capture_and_reload();test_numbered_presets();test_save_resident_seat();test_session_and_authorization();test_same_session_reload();test_configured_local_worlds();test_schedule_transition();test_manual_overrides();test_readonly_scene_inspection();test_group_handoff();test_handoff_rechecks();test_manual_reservation_handoff();test_manual_replacement();test_same_resident_reseat();test_f8_edges();test_alternate_menu_edges();test_rename_dialog_lifetime();test_own_reservation_handoff();test_staff_hint_context();test_manual_bedtime_feedback();test_native_fault_closes_controls();test_gathering_bedtime();test_musician_chair();test_music_lifecycle();test_music_distance();test_music_saved_levels();test_music_catalogue();test_excluded_visits();test_auto_seat();test_auto_venues();test_auto_guest_list();test_auto_seat_preview();sof_ui_close();
 test_handpan_attachment_and_release();
 test_floor_marks();
 printf("PASS %u integrated bridge checks (real controller/content/targets/UI/pool; mocked EMF and native completion)\n",checks);return 0;
}

void sof_native_refresh_inspection(EmfWorld *w){(void)w;}
