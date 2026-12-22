/* Offline multi-resident successor to the user-verified 0.0.10 adapter.
 * Exact executable only; explicitly authorized Local worlds. No save I/O.
 * Engine layout and adapter provenance retained in vendor/ and README.md. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "runtime_api.h"
#include "engine_build.h"
#include "audience_reaction.h"
#include "../band.h"
#include "resident_names.h"
#include "home_guard.h"
#include "../recall_range.h"

static const EmfApi *g;
static const SofEngineProfile *engine;
static SRWLOCK lock=SRWLOCK_INIT;
static SofAssignmentPool pool;
static uint32_t staff_npc_id;
static uint32_t observed_staff_npc;
static bool authorized;
/* Server posts one request for the very next resident step only. All access
 * shares the existing worker lock. No ECS pointers cross callback boundaries. */
static SofAudienceReaction audience_request;
static uint64_t load_generation;
static uint64_t manual_generation;
static bool key_was_down,release_was_down;
static double day_hour=NAN;
/* Valid only on the owning world callback stack; no worker uses this pointer. */
static __declspec(thread) EmfWorld *callback_world;
static SofResidentView residents[SOF_STAFF_NPC_COUNT];
static unsigned resident_counts[SOF_STAFF_NPC_COUNT];
static uint64_t resident_cache_ms;
static uint64_t roster_scan_count,roster_scan_ticks,roster_longest_scan;
typedef struct {SofHomeGuard guard;bool ready;uint64_t checked_ms;unsigned report;} HomeEntry;
static HomeEntry home_entries[SOF_STAFF_NPC_COUNT];
static struct {SofGuestMove pending,visiting;uint64_t deadline;} guest_move;
/* Stable storage avoids handing native code a pointer into a returned stack.
 * Each known resident gets its own copy. Never clear this storage on reload;
 * the original radius and context pointer are restored after every call. */
typedef struct {__declspec(align(16)) uint8_t bytes[SOF_NPC_TEMPLATE_SIZE];bool busy;} SeatTemplateSlot;
static SeatTemplateSlot seat_template_slots[SOF_STAFF_NPC_COUNT];
typedef struct {
 SofFestivalMark mark;uint64_t expires;bool busy;
 _Alignas(16) uint8_t copy[SOF_NPC_SAVED_SIZE];
} FestivalSlot;
static FestivalSlot festival_slots[SOF_STAFF_NPC_COUNT];
static unsigned festival_marks;
static void clear_marks_locked(void){
 if(!festival_marks)return;
 for(unsigned i=0;i<SOF_STAFF_NPC_COUNT;i++)festival_slots[i].expires=0;
 festival_marks=0;
}
static const SofResidentView* resident_cached(uint32_t npc);
static SofAssignment* actor_assignment(void*ctx);
static HomeEntry* home_entry(uint32_t npc){for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(sof_staff_npcs[i].npc==npc)return &home_entries[i];return NULL;}
static void clear_home_guards(void){memset(home_entries,0,sizeof home_entries);memset(&guest_move,0,sizeof guest_move);resident_cache_ms=0;audience_request=(SofAudienceReaction){0};clear_marks_locked();}
static unsigned long adapter_fault;
static bool server_tick_faulted;
static __declspec(thread) const char *tick_stage;
static __declspec(thread) uint32_t tick_exception_code;
static __declspec(thread) uintptr_t tick_exception_address;
typedef void (*Worker)(void*);
typedef uint32_t* (*CurrentEntity)(void*,uint32_t*);
typedef void* (*Registry)(void*);
typedef void (*FieldWrite)(void*,uint64_t,uint32_t,const void*);
typedef bool (*EnqueueWrite)(void*,uint32_t,const void*);
typedef void* (*EntityReference)(void*,uint32_t);
typedef bool (*NativeAvailable)(void*,const void*);
typedef bool (*NativeCacheCurrent)(void*,const void*);
typedef bool (*NativeAlignment)(const void*,const void*,void*,const void*);
typedef void* (*WriteComponent)(void*);
typedef void* (*ReadOther)(void*,const void*,const void*);
typedef bool (*CursorNear)(void*);
static Worker original_worker;
static CurrentEntity current_entity_fn;
static Registry registry_fn;
static FieldWrite field_write_fn;
static EnqueueWrite enqueue_fn;
static EntityReference entity_reference_fn;
static NativeAvailable availability_fn;
static NativeCacheCurrent cache_current_fn;
static NativeAlignment original_alignment;
static uint32_t alignment_trial_npc;
typedef struct {void*ctx;SofSeatRequest request;uint64_t epoch;SofAlignmentTrace trace;} AlignmentScope;
static __declspec(thread) AlignmentScope*alignment_scope;
static WriteComponent write_common_fn;
static ReadOther read_other_fn;
static CursorNear original_cursor_near,original_player_wait;
/* One actor on one worker call on one thread. Restored even on an exception. */
static __declspec(thread) const void* cursor_override_helper;
static SofNative native;

static void *ptr(const void*p,size_t at){void*v=0;memcpy(&v,(const uint8_t*)p+at,sizeof v);return v;}
static uint32_t u32(const void*p,size_t at){uint32_t v;memcpy(&v,(const uint8_t*)p+at,4);return v;}
static uint64_t u64(const void*p,size_t at){uint64_t v;memcpy(&v,(const uint8_t*)p+at,8);return v;}
static void *component(EmfWorld*w,uint32_t hash,uint32_t entity,uint64_t expected,bool tpl){
 uint64_t size=0;void*p=tpl?g->get_template_component(w,hash,entity,&size):g->get_component(w,hash,entity,&size);return p&&size==expected?p:0;
}
static bool position(EmfWorld*w,uint32_t entity,SofPoint*out){
 const void*t=component(w,SOF_CURRENT_TRANSFORM_HASH,entity,SOF_CURRENT_TRANSFORM_SIZE,false);if(!t)return false;
 int64_t p[3];memcpy(p,t,24);*out=(SofPoint){p[0]/4294967296.0,p[1]/4294967296.0,p[2]/4294967296.0};return true;
}
static void note(const char*s){g->notify("%s",s);}
static bool foreground(void){DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);return pid==GetCurrentProcessId();}

static void cancel_departures_locked(void){
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){SofAssignment*a=&pool.items[i];
  if(a->former_cleanup_external){a->former_cleanup_pending=false;a->former_cleanup_external=false;a->former_cleanup_deadline_ms=0;}
  if(a->current_seat_release&&a->status==SOF_STATUS_RELEASE_PENDING&&a->action==SOF_ACTION_RELEASE)sof_pool_finish(a,SOF_STATUS_RELEASED);
 }
}
void sof_native_cancel_current_seat_releases(void){AcquireSRWLockExclusive(&lock);cancel_departures_locked();ReleaseSRWLockExclusive(&lock);}
static void manual_action(void){AcquireSRWLockExclusive(&lock);manual_generation++;audience_request=(SofAudienceReaction){0};cancel_departures_locked();ReleaseSRWLockExclusive(&lock);}
const EmfApi* sof_native_api(void){return g;}
size_t sof_native_resident_count(void){return SOF_STAFF_NPC_COUNT;}
uint32_t sof_native_resident_id(size_t i){return i<SOF_STAFF_NPC_COUNT?sof_staff_npcs[i].npc:0;}
const char* sof_native_resident_name(uint32_t npc){for(size_t i=0;i<sizeof sof_resident_names/sizeof sof_resident_names[0];i++)if(sof_resident_names[i].npc_id==npc)return sof_resident_names[i].name;for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(sof_staff_npcs[i].npc==npc)return sof_staff_npcs[i].name;return "unknown";}
const char* sof_native_failure_reason(uint32_t reason){
 static const char*const names[]={"","Chair has no NPC seating template","Target is not an NPC seat","Chair has no native seating data","Chair position is unavailable","Player position is unavailable","Chair is outside the request's distance limit","The game marks this chair unavailable","The game has reserved this chair for a resident","Resident is not currently available","More than one matching resident was found","Resident is at bedtime, or its schedule is invalid","Chair transform is invalid","Summon-to-chair request timed out","Seat request expired before the native worker consumed it","Native seating check refused the request","Native seat handoff expired before its worker consumed it","Resident home could not be preserved; no summon was emitted"};
 return reason<sizeof names/sizeof names[0]?names[reason]:"Unknown seating refusal";
}
static bool known_npc(uint32_t npc){for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(sof_staff_npcs[i].npc==npc)return true;return false;}
void sof_native_authorize(uint32_t current_session,uint16_t slot,bool allowed){
 AcquireSRWLockExclusive(&lock);
 bool ok=allowed&&!server_tick_faulted&&slot>0&&slot<=255&&pool.slot==slot&&current_session!=0&&pool.session==current_session;
 if(!ok){clear_marks_locked();audience_request=(SofAudienceReaction){0};cancel_departures_locked();sof_pool_release_all(&pool);memset(&guest_move,0,sizeof guest_move);pool.armed=false;}else pool.bound_slot=slot;authorized=ok;
 ReleaseSRWLockExclusive(&lock);
}
void sof_native_gathering_bedtime(bool ignore){
 AcquireSRWLockExclusive(&lock);pool.ignore_gathering_bedtime=ignore;ReleaseSRWLockExclusive(&lock);
}
void sof_native_mark_gathering(uint32_t npc,uint32_t chair,uint64_t origin,bool invite_from_bed){
 AcquireSRWLockExclusive(&lock);
 SofAssignment*a=sof_pool_find(&pool,npc);
 if(sof_pool_allowed(&pool)&&sof_assignment_live(a)&&a->status!=SOF_STATUS_RELEASE_PENDING&&a->request.chair==chair&&a->origin_tag==origin){a->gathering_member=true;a->invite_from_bed=invite_from_bed;}
 ReleaseSRWLockExclusive(&lock);
}
bool sof_native_arm(bool enabled){
 AcquireSRWLockExclusive(&lock);bool ok=authorized&&!server_tick_faulted&&pool.slot>0&&pool.slot<=255&&pool.slot==pool.bound_slot&&pool.session!=0;
 if(!enabled)clear_marks_locked();
 if(!enabled){alignment_trial_npc=0;audience_request=(SofAudienceReaction){0};cancel_departures_locked();sof_pool_release_all(&pool);memset(&guest_move,0,sizeof guest_move);pool.armed=false;}else if(ok)pool.armed=true;
 ReleaseSRWLockExclusive(&lock);return !enabled||ok;
}
bool sof_native_select(uint32_t npc){
 if(!known_npc(npc))return false;AcquireSRWLockExclusive(&lock);bool ok=authorized&&sof_pool_allowed(&pool);if(ok){staff_npc_id=npc;}ReleaseSRWLockExclusive(&lock);return ok;
}
bool sof_native_seat(uint32_t npc,uint32_t chair){
 return sof_native_seat_tagged(npc,chair,0,0);
}
bool sof_native_seat_tagged(uint32_t npc,uint32_t chair,uint64_t tag,unsigned recall_metres){
 if(!known_npc(npc))return false;AcquireSRWLockExclusive(&lock);enum SofPoolResult r=authorized?sof_pool_request_tagged(&pool,npc,chair,GetTickCount64(),tag,recall_metres):SOF_POOL_GUARD;ReleaseSRWLockExclusive(&lock);
 return r==SOF_POOL_OK;
}
/* The named musicians use Reset with the existing HomeGuard. Never give
 * a player-stationed musician a walk order or edit their roaming range. */
bool sof_native_stage_seat(uint32_t npc,uint32_t actor,uint32_t chair,uint64_t tag,unsigned range){
 bool member=false;
 for(unsigned i=0;i<SOF_BAND_COUNT;i++)if(sof_band_defaults[i].resident==npc)member=true;
 if(!actor||!member||!tag||!range)return false;
 AcquireSRWLockExclusive(&lock);
 const SofResidentView*r=resident_cached(npc);
 bool ok=authorized&&r&&r->spawned&&r->entity==actor&&!sof_assignment_live(sof_pool_find(&pool,npc))&&
         guest_move.pending.npc!=npc&&guest_move.visiting.npc!=npc&&
         sof_pool_request_tagged(&pool,npc,chair,GetTickCount64(),tag,range)==SOF_POOL_OK;
 if(ok)sof_pool_find(&pool,npc)->stage_actor=actor;
 ReleaseSRWLockExclusive(&lock);
 return ok;
}
bool sof_native_audience_seat(uint32_t npc,uint32_t actor,uint32_t chair,uint64_t tag,unsigned range,bool overnight){
 if(!actor||!tag||!known_npc(npc)||!sof_audience_supported(npc))return false;
 AcquireSRWLockExclusive(&lock);
 const SofResidentView*r=resident_cached(npc);
 bool ok=authorized&&r&&r->spawned&&r->entity==actor&&!sof_assignment_live(sof_pool_find(&pool,npc))&&
         guest_move.pending.npc!=npc&&guest_move.visiting.npc!=npc&&
         sof_pool_request_tagged(&pool,npc,chair,GetTickCount64(),tag,range)==SOF_POOL_OK;
 if(ok){
  SofAssignment*a=sof_pool_find(&pool,npc);
  a->audience_actor=actor;a->gathering_member=true;a->invite_from_bed=overnight;
 }
 ReleaseSRWLockExclusive(&lock);return ok;
}
bool sof_native_move_guest(const SofGuestMove*move){
 if(!move||!callback_world||!known_npc(move->npc))return false;
 AcquireSRWLockExclusive(&lock);
 uint64_t now=GetTickCount64();const SofResidentView*r=resident_cached(move->npc);
 HomeEntry*h=home_entry(move->npc);
 bool ok=authorized&&sof_pool_allowed(&pool)&&move->session==pool.session&&pool.session==g->server_session()&&
  (!guest_move.pending.npc||now>=guest_move.deadline)&&(!guest_move.visiting.npc||guest_move.visiting.npc==move->npc)&&
  r&&r->spawned&&r->entity==move->entity&&h&&!h->guard.active&&!sof_assignment_live(sof_pool_find(&pool,move->npc));
 if(ok){guest_move.pending=*move;guest_move.deadline=now+1500;}
 ReleaseSRWLockExclusive(&lock);return ok;
}
void sof_native_end_visit(uint32_t npc){
 AcquireSRWLockExclusive(&lock);
 if(guest_move.visiting.npc==npc)guest_move.visiting=(SofGuestMove){0};
 ReleaseSRWLockExclusive(&lock);
}
void sof_native_release(uint32_t npc){AcquireSRWLockExclusive(&lock);sof_pool_release(&pool,npc,false);ReleaseSRWLockExclusive(&lock);}
void sof_native_release_all(void){AcquireSRWLockExclusive(&lock);sof_pool_release_all(&pool);ReleaseSRWLockExclusive(&lock);}
SofNativeStatus sof_native_status(void){
 SofNativeStatus s={0};AcquireSRWLockShared(&lock);s.session=pool.session;s.slot=pool.slot;s.load_generation=load_generation;s.manual_generation=manual_generation;s.armed=pool.armed;s.authorized=authorized;s.selected_npc_id=staff_npc_id;s.day_hour=day_hour;
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++)if(sof_assignment_live(&pool.items[i]))s.live_count++;
 for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(home_entries[i].guard.active)s.home_pending_count++;
 if(GetTickCount64()<guest_move.deadline)s.guest_pending=guest_move.pending.npc;
 s.guest_visiting=guest_move.visiting.npc;
 ReleaseSRWLockShared(&lock);return s;
}
size_t sof_native_assignments(SofAssignmentView*out,size_t capacity){
 size_t n=0;AcquireSRWLockShared(&lock);
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){SofAssignment*a=&pool.items[i];if(!a->used)continue;
  if(out&&n<capacity){SofAssignmentView*v=&out[n];memset(v,0,sizeof *v);v->npc_id=a->npc_id;v->entity=a->request.npc;v->chair=a->request.chair;v->kind=a->kind;v->status=a->status;
   v->gathering_member=a->gathering_member;v->origin_tag=a->origin_tag;v->result=a->result>=0?a->result:a->last_result;v->failure_reason=a->failure_reason;snprintf(v->name,sizeof v->name,"%s",sof_native_resident_name(a->npc_id));v->x=a->position.x;v->y=a->position.y;v->z=a->position.z;v->sleep_hour=a->sleep_hour;v->wake_hour=a->wake_hour;}
  n++;
 }ReleaseSRWLockShared(&lock);return n;
}
size_t sof_native_residents(SofResidentView*out,size_t capacity){
 AcquireSRWLockShared(&lock);if(out){size_t count=capacity<SOF_STAFF_NPC_COUNT?capacity:SOF_STAFF_NPC_COUNT;memcpy(out,residents,count*sizeof *out);}ReleaseSRWLockShared(&lock);return SOF_STAFF_NPC_COUNT;
}
static uint32_t current_entity(void*ctx){uint32_t id=0;current_entity_fn(ptr(ctx,0),&id);return id;}
static SofAvailabilitySnapshot availability_snapshot(void*ctx,const void*ref){
 SofAvailabilitySnapshot out={0};const void*program=ptr(ctx,0),*template_access=ptr(ctx,0x498),*dynamic_access=ptr(ctx,0x478);
 if(!ref||!program||!template_access||!dynamic_access||!read_other_fn||!cache_current_fn)return out;
 const void*slot[4]={0};read_other_fn(slot,ref,template_access);
 if(slot[0]){out.template_present=true;out.template_enabled=((const uint8_t*)slot[0])[0x2d];}
 memset(slot,0,sizeof slot);read_other_fn(slot,ref,dynamic_access);
 if(slot[0]){out.dynamic_present=true;out.available=((const uint8_t*)slot[0])[0];out.owner=u32(slot[0],24);out.offsets=u64(slot[0],16);memcpy(&out.offset_stamp_ns,(const uint8_t*)slot[0]+8,8);out.cache_current=cache_current_fn((void*)program,slot[0]);}
 out.observed=true;return out;
}
static bool native_available(void*ctx,const uint32_t*chair){
 const void*ref=entity_reference_fn(ptr(ctx,0),*chair);SofAssignment*a=actor_assignment(ctx);
 bool capture=a&&a->status==SOF_STATUS_SEAT_PENDING&&a->request.chair==*chair;
 SofAvailabilityTrace trace={.actor=current_entity(ctx),.called=ref!=NULL};
 if(capture)trace.before=availability_snapshot(ctx,ref);
 bool accepted=ref&&availability_fn(ctx,ref);
 if(capture){trace.accepted=accepted;trace.after=availability_snapshot(ctx,ref);a->availability_trace=trace;}
 return accepted;
}
static bool queue_owner(void*ctx,uint32_t npc,uint32_t chair,uint32_t owner){
 uint8_t descriptor[0x70]={0};uint16_t type=0;const void*accessor=ptr(ctx,0x4c0);void*registry=registry_fn(ptr(ctx,0));if(!accessor||!registry)return false;
 memcpy(&type,accessor,2);memcpy(descriptor,&chair,4);memcpy(descriptor+4,&type,2);field_write_fn(descriptor,0x18,4,&owner);if(descriptor[0x68]!=1)return false;
 return enqueue_fn(ptr(registry,0x30),npc,descriptor);
}
static bool reserve_chair(void*ctx,uint32_t npc,uint32_t chair){return queue_owner(ctx,npc,chair,npc);}
static void clear_own_reservation(void*ctx,const SofSeatRequest*r){
 const void*identity=ptr(ctx,0x450);if(!identity||current_entity(ctx)!=r->npc||u32(identity,0)!=r->npc_id)return;
 const void*ref=entity_reference_fn(ptr(ctx,0),r->chair);const void*data[4]={0};if(!ref)return;read_other_fn(data,ref,ptr(ctx,0x478));
 if(data[0]&&u32(data[0],24)==r->npc)queue_owner(ctx,r->npc,r->chair,0);
}
static void clear_former_seat(void*ctx,SofAssignment*a,uint64_t now){
 if(!a||!a->former_cleanup_pending)return;
 const SofSeatRequest*old=&a->former_seat;
 if(!pool.armed||!authorized||a->status!=SOF_STATUS_HOLDING||a->action||
    !a->former_cleanup_deadline_ms||now>=a->former_cleanup_deadline_ms||
    old->session!=pool.session||old->session!=g->server_session()||a->session!=old->session||
    old->npc!=a->request.npc||old->npc_id!=a->npc_id||!old->chair||old->chair==a->request.chair){
  a->former_cleanup_pending=false;return;
 }
 const uint8_t*identity=ptr(ctx,0x450),*common=ptr(ctx,0x300),*state=ptr(ctx,0x1b0);
 if(!identity||!common||!state||current_entity(ctx)!=old->npc||u32(identity,0)!=old->npc_id){a->former_cleanup_pending=false;return;}
 /* Do not release a seat while the native actor still targets it, or while
  * some unrelated activity has replaced our new held interaction. */
 if(state[0]!=9||u32(common,64)!=a->request.chair)return;
 const void*ref=entity_reference_fn(ptr(ctx,0),old->chair);const void*data[4]={0};
 if(!ref){a->former_cleanup_pending=false;return;}
 read_other_fn(data,ref,ptr(ctx,0x478));
 if(!data[0]||u32(data[0],24)!=old->npc){a->former_cleanup_pending=false;return;}
 if(queue_owner(ctx,old->npc,old->chair,0))a->former_cleanup_pending=false;
}
static void refresh_sit_timer(void*ctx){uint8_t*c=write_common_fn((uint8_t*)ctx+0x300);if(!c)return;int64_t timer;memcpy(&timer,c+16,8);if(timer<2000000000LL){timer=2000000000LL;memcpy(c+16,&timer,8);}}
static SofAssignment* actor_assignment(void*ctx){if(pool.session!=g->server_session())return 0;const void*identity=ptr(ctx,0x450);return identity?sof_pool_actor(&pool,current_entity(ctx),u32(identity,0)):0;}
static bool worker_bedtime(void*ctx,const SofAssignment*a){const uint8_t*c=ptr(ctx,0x300);if(!c)return true;float sleep,wake;memcpy(&sleep,c+80,4);memcpy(&wake,c+84,4);return sof_assignment_at_bedtime(&pool,a,day_hour,sleep,wake);}
static void worker_step(void*ctx){
 AcquireSRWLockExclusive(&lock);
 __try{SofAssignment*a=actor_assignment(ctx);
  if(a&&a->action&&g->server_session()==a->session){unsigned requested=a->action;a->action=SOF_ACTION_NONE;
   if(requested==SOF_ACTION_RELEASE&&a->current_seat_release&&
      (!a->current_seat_release_deadline_ms||GetTickCount64()>=a->current_seat_release_deadline_ms)){
    a->result=SOF_STALE;a->failure_reason=SOF_REASON_RELEASE_TIMEOUT;sof_pool_finish(a,SOF_STATUS_FAILED);
   }else
   if(requested==SOF_ACTION_SEAT&&pool.armed&&authorized){
    if(worker_bedtime(ctx,a)){a->result=SOF_BUSY;a->failure_reason=SOF_REASON_BEDTIME;sof_pool_finish(a,SOF_STATUS_BEDTIME);}
    else if(a->audience_actor&&(a->audience_actor!=a->request.npc||
            !sof_audience_unoccupied(ptr(ctx,0x1b0),ptr(ctx,0x300),ptr(ctx,0x330),ptr(ctx,0x210),false))){
     a->result=SOF_BUSY;a->failure_reason=SOF_REASON_NATIVE_REFUSED;sof_pool_finish(a,SOF_STATUS_FAILED);
    }
    else{a->result=(int)sof_begin_seat(ctx,&a->request,pool.session,GetTickCount64(),&native);
    if(a->result==SOF_OK){a->status=SOF_STATUS_HOLDING;a->since_ms=GetTickCount64();a->last_seen_ms=a->since_ms;
     if(a->former_cleanup_pending&&a->former_cleanup_deadline_ms>a->since_ms+2000)a->former_cleanup_deadline_ms=a->since_ms+2000;
     clear_former_seat(ctx,a,a->since_ms);}
    else if(a->stage_actor&&a->stage_actor==a->request.npc&&a->result==SOF_BUSY&&
            a->deadline_ms&&GetTickCount64()<a->deadline_ms){
     /* Native AI changed task between the server sample and this worker.
      * Recheck position, chair and actor on a subsequent server tick.
      * Do not send another Reset or extend the original summon deadline. */
     a->status=SOF_STATUS_SUMMONED;a->result=-1;
    }
    else{a->failure_reason=SOF_REASON_NATIVE_REFUSED;sof_pool_finish(a,SOF_STATUS_FAILED);}}
   }else{bool released=sof_release_seat_traced(ctx,&a->request,pool.session,&native,&a->release_trace);clear_own_reservation(ctx,&a->request);a->result=released?100:101;sof_pool_finish(a,a->bedtime_release?SOF_STATUS_BEDTIME:SOF_STATUS_RELEASED);}
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){adapter_fault=GetExceptionCode();pool.armed=false;sof_pool_release_all(&pool);}
 ReleaseSRWLockExclusive(&lock);
}
static SofWorkerSnapshot worker_snapshot(const void*ctx){
 SofWorkerSnapshot out={0};
 const uint8_t*s=ptr(ctx,0x1b0),*c=ptr(ctx,0x300),*t=ptr(ctx,0x168),*saved=ptr(ctx,SOF_WORKER_SAVED_CONTEXT);
 if(!s||!c||!t||!saved)return out;
 out.state=s[0];out.target=u32(c,64);out.common_flags=c[0];
 /* Exact-build Sitting/align code checks this optional pointer before its
  * alignment call. Copy presence only; never dereference or retain it. */
 out.alignment_pending=ptr(ctx,0x1a0)!=NULL;
 memcpy(out.saved_home_bits,saved,12);
 memcpy(out.position,t,24);out.observed=true;return out;
}
static bool prepare_seat_template(void*ctx,uint32_t npc,SeatTemplateSlot**slot_out,void**original,float*radius,float*old_bed){
 SeatTemplateSlot*slot=NULL;for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(sof_staff_npcs[i].npc==npc){slot=&seat_template_slots[i];break;}
 if(!slot||slot->busy)return false;
 const uint8_t*tpl=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT),*saved=ptr(ctx,SOF_WORKER_SAVED_CONTEXT),*t=ptr(ctx,0x168);
 if(!tpl||!saved||!t)return false;
 float home[3],target,bed;int64_t fixed[3];memcpy(home,saved,12);memcpy(fixed,t,24);
 memcpy(&target,tpl+SOF_NPC_TARGET_RADIUS_OFFSET,4);memcpy(&bed,tpl+SOF_NPC_BED_RADIUS_OFFSET,4);
 SofPoint position={(double)fixed[0]/4294967296.0,(double)fixed[1]/4294967296.0,(double)fixed[2]/4294967296.0};
 if(!sof_seat_leash_radius(position,(SofPoint){home[0],home[1],home[2]},target,bed,radius))return false;
 memcpy(slot->bytes,tpl,SOF_NPC_TEMPLATE_SIZE);memcpy(slot->bytes+SOF_NPC_BED_RADIUS_OFFSET,radius,4);
 *old_bed=bed;*original=(void*)tpl;*slot_out=slot;slot->busy=true;return true;
}
static bool alignment_detour(const void*current,const void*target,void*program,const void*options){
 AlignmentScope*s=alignment_scope;uint8_t copy[12];bool change=false;float replacement=0;
 if(s&&current&&target&&options&&program==ptr(s->ctx,0)&&current==ptr(s->ctx,0x168)){
  if(s->trace.calls<UINT64_MAX)s->trace.calls++;
  memcpy(s->trace.current,current,24);memcpy(s->trace.target,target,24);memcpy(copy,options,sizeof copy);
  memcpy(&s->trace.original,copy,4);s->trace.observed=true;s->trace.changed=false;s->trace.replacement=s->trace.original;
  AcquireSRWLockShared(&lock);
  __try{const SofAssignment*a=sof_pool_find(&pool,s->request.npc_id);
   if(alignment_trial_npc==s->request.npc_id&&a&&pool.armed&&authorized&&!server_tick_faulted&&
      a->status==SOF_STATUS_HOLDING&&!a->action&&a->request.posted_ms==s->request.posted_ms&&
      a->worker_observation_epoch==s->epoch&&a->request.chair==s->request.chair&&
      sof_cursor_override(s->ctx,&s->request,g->server_session(),pool.slot,pool.bound_slot,true,&native)&&
      ((const uint8_t*)ptr(s->ctx,0x1b0))[0]==9&&copy[4]==1&&copy[8]==1){
    const void*ref=entity_reference_fn(program,s->request.chair);const void*data[4]={0};
    const void*access=ptr(s->ctx,0x478);if(ref&&access)read_other_fn(data,ref,access);
    if(data[0]&&u32(data[0],24)==s->request.npc){
     SofPoint cp={s->trace.current[0]/4294967296.0,s->trace.current[1]/4294967296.0,s->trace.current[2]/4294967296.0};
     SofPoint tp={s->trace.target[0]/4294967296.0,s->trace.target[1]/4294967296.0,s->trace.target[2]/4294967296.0};
     change=sof_alignment_trial_tolerance(cp,tp,s->trace.original,&replacement);
    }
   }
  }__finally{ReleaseSRWLockShared(&lock);}
  if(change){memcpy(copy,&replacement,4);s->trace.changed=true;s->trace.replacement=replacement;if(s->trace.changes<UINT64_MAX)s->trace.changes++;}
 }
 return original_alignment(current,target,program,change?copy:options);
}
/* Restrict the temporary saved view and per-actor trigger to exact profiles
 * with matching worker and ActorInput layouts. A future seating port alone
 * does not opt a new build into these operations. */
static bool festival_worker_profile(void){return engine==&sof_1317040||engine==&sof_1326332;}
static bool audience_allowed_locked(const SofAudienceReaction*t){
 return festival_worker_profile()&&authorized&&!server_tick_faulted&&sof_pool_allowed(&pool)&&
        pool.session==t->session&&pool.session==g->server_session()&&!sof_assignment_live(sof_pool_find(&pool,t->npc))&&
        guest_move.pending.npc!=t->npc&&guest_move.visiting.npc!=t->npc;
}
bool sof_native_audience_queue(EmfWorld*w,const SofAudienceReaction*t,bool cancel){
 if(!t||!t->actor)return false;
 bool ok=false;
 AcquireSRWLockExclusive(&lock);
 __try{
  if(cancel){
   if(audience_request.actor==t->actor&&audience_request.npc==t->npc&&
      audience_request.session==t->session&&audience_request.stamp==t->stamp&&audience_request.start==t->start)
    audience_request=(SofAudienceReaction){0};
   ok=true;
  }else if(w&&w==callback_world&&!audience_request.actor&&t->key&&
           t->key==sof_audience_happy(t->npc)&&audience_allowed_locked(t)){
   audience_request=*t;ok=true;
  }
 }__finally{ReleaseSRWLockExclusive(&lock);}
 return ok;
}
/* The NPC worker has just made its native choices. Yield if anything changed.
 * Write only the existing, empty per-actor trigger context. Playback belongs
 * to the normal simulation. Never reserve a common sequence or social slot. */
static void audience_after_worker(void*ctx,uint32_t actor,const FestivalSlot*visit){
 AcquireSRWLockExclusive(&lock);
 __try{
  if(audience_request.actor==actor){
   const SofAudienceReaction t=audience_request;
   audience_request=(SofAudienceReaction){0};
   const uint8_t*identity=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT);
   uint8_t*input=ptr(ctx,0x240);
   bool mark=visit&&visit->busy&&visit->expires>GetTickCount64()&&
    visit->mark.actor==actor&&visit->mark.npc==t.npc&&visit->mark.session==t.session&&
    !visit->mark.prepare&&visit->mark.range==0&&ptr(ctx,SOF_WORKER_SAVED_CONTEXT)==visit->copy;
   if((!t.stationary||mark)&&identity&&u32(identity,0)==t.npc&&identity[52]==1&&audience_allowed_locked(&t)&&
      !worker_bedtime(ctx,NULL)&&sof_reaction_free(ptr(ctx,0x1b0),ptr(ctx,0x300),ptr(ctx,0x330),ptr(ctx,0x210),input,t.stationary)&&
      input[376]==t.call)
    sof_reaction_bytes(&t,input+8);
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){
  adapter_fault=GetExceptionCode();pool.armed=false;sof_pool_release_all(&pool);
 }
 ReleaseSRWLockExclusive(&lock);
}
void sof_native_festival_mark(const SofFestivalMark*m){
 AcquireSRWLockExclusive(&lock);
 if(!m)clear_marks_locked();
 else if(festival_worker_profile()&&authorized&&!server_tick_faulted&&sof_pool_allowed(&pool)&&m->session==pool.session){
  for(unsigned i=0;i<SOF_STAFF_NPC_COUNT;i++)if(sof_staff_npcs[i].npc==m->npc){
   FestivalSlot*s=&festival_slots[i];
   if(s->expires)festival_marks--;
   s->expires=0;
   if(m->actor&&m->range>=0&&m->range<=6&&isfinite(m->point[0])&&isfinite(m->point[1])&&isfinite(m->point[2])){
    s->mark=*m;s->expires=GetTickCount64()+(m->prepare?1800:3500);festival_marks++;
   }
   break;
  }
 }
 ReleaseSRWLockExclusive(&lock);
}
/* Worker-local view only. Never write through an ECS saved pointer. A new
 * placement, external task or lost heartbeat immediately retires the view. */
static FestivalSlot*festival_view(void*ctx,void**saved){
 if(!festival_marks||!authorized||server_tick_faulted||!sof_pool_allowed(&pool)||pool.session!=g->server_session())return NULL;
 const uint8_t*t=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT);
 if(!t)return NULL;
 uint32_t npc=u32(t,0);
 for(unsigned i=0;i<SOF_STAFF_NPC_COUNT;i++){
  FestivalSlot*s=&festival_slots[i];const SofFestivalMark*m=&s->mark;
  if(!s->expires||m->npc!=npc)continue;
  if(s->busy||m->session!=pool.session||m->actor!=native.current_entity(ctx)||
     guest_move.pending.npc==npc||guest_move.visiting.npc==npc||GetTickCount64()>=s->expires)return NULL;
  *saved=ptr(ctx,SOF_WORKER_SAVED_CONTEXT);
  if(!*saved||memcmp(*saved,m->original,13)||memcmp((uint8_t*)*saved+16,m->original+16,4))return NULL;
  memcpy(s->copy,*saved,sizeof s->copy);
  memcpy(s->copy,m->point,12);s->copy[12]=1;memcpy(s->copy+16,&m->range,4);
  s->busy=true;return s;
 }
 return NULL;
}
/* The stock Reset relocates the actor but can leave the old bed approach
 * alive indefinitely. Finish precisely the furniture task sampled on the
 * server, once, via the native state transition. Never edit a lease or bed. */
static void festival_finish(void*ctx,FestivalSlot*s){
 const SofFestivalMark*m=&s->mark;
 if(!m->prepare||!native.set_state)return;
 const uint8_t*d=ptr(ctx,0x1b0),*c=ptr(ctx,0x300),*dialog=ptr(ctx,0x330);
 if(!d||!c||d[0]!=m->state||d[2]!=m->decision||u32(c,64)!=m->target||
    u32(d,8)||d[12]>1||!dialog||dialog[8]||dialog[73]||u32(dialog,4))return;
 if(!m->target){
  /* A paused 0m resident may stay in FindTarget forever, without a lease.
   * Retire just this sampled search. The stock worker owns the next task. */
  if(d[0]==5&&(d[2]==2||d[2]==3)&&m->original[12]&&!u32(m->original,16)){
   s->mark.prepare=false;native.set_state(ctx,3);
  }
  return;
 }
 bool bed=m->decision==5&&u32(c,72)==m->target&&(d[0]==6||d[0]==8||d[0]==13);
 bool chair=m->decision==2&&(d[0]==6||d[0]==9||d[0]==13);
 if(!bed&&!chair)return;
 s->mark.target=0;
 native.set_state(ctx,17);
}
static void worker_detour(void*ctx){
 FestivalSlot*visit=NULL;void*saved=NULL;
 uint32_t audience_actor=0;
 bool allow=false,widen=false,template_attached=false;void*original_template=NULL;float temporary_radius=0,original_bed=0;SeatTemplateSlot*template_slot=NULL;
 SofSeatRequest observed_request={0};SofWorkerSnapshot before={0};uint64_t observed_epoch=0;AcquireSRWLockExclusive(&lock);
 __try{SofAssignment*a=actor_assignment(ctx);
  if(!a&&audience_request.actor&&native.current_entity&&native.current_entity(ctx)==audience_request.actor)
   audience_actor=audience_request.actor;
  if(a&&a->status==SOF_STATUS_HOLDING&&!a->action&&pool.armed&&authorized){
   if(worker_bedtime(ctx,a))sof_pool_release(&pool,a->npc_id,true);
   else{sof_hold_seat(ctx,&a->request,pool.session,false,&native);clear_former_seat(ctx,a,GetTickCount64());}
  }
  /* Releasing withdraws our cursor override before the native update below.
   * Native AI can complete the old interaction before worker_step checks it.
   * Copy that boundary so result 101 is not mistaken for a failed FinishTask. */
  if(a&&a->action==SOF_ACTION_RELEASE){
   a->release_before_worker=(SofReleaseTrace){.state=255};
   const uint8_t*s=ptr(ctx,0x1b0),*c=ptr(ctx,0x300);
   if(s&&c){a->release_before_worker.observed=true;a->release_before_worker.state=s[0];a->release_before_worker.target=u32(c,64);}
  }
  if(a)allow=sof_cursor_override(ctx,&a->request,g->server_session(),pool.slot,pool.bound_slot,a->status==SOF_STATUS_HOLDING&&pool.armed&&authorized&&!a->action,&native);
  if(allow){observed_request=a->request;observed_epoch=a->worker_observation_epoch;before=worker_snapshot(ctx);if(before.observed&&before.state==9)widen=prepare_seat_template(ctx,a->npc_id,&template_slot,&original_template,&temporary_radius,&original_bed);}
  if(festival_marks&&(!a||(a->stage_actor&&a->status==SOF_STATUS_SUMMONED))){
   visit=festival_view(ctx,&saved);
   if(visit&&a&&!visit->mark.prepare){visit->busy=false;visit=NULL;}
   if(visit)festival_finish(ctx,visit);
  }
  const SofGuestMove*v=&guest_move.visiting;
  if(!widen&&v->npc&&pool.armed&&authorized&&v->session==pool.session&&pool.session==g->server_session()&&v->entity==native.current_entity(ctx)){
   const uint8_t*t=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT),*position=ptr(ctx,0x168);
   if(t&&u32(t,0)==v->npc&&position&&!worker_bedtime(ctx,NULL)){
    int64_t here[3],venue[3];memcpy(here,position,24);memcpy(venue,v->transform,24);
    SofPoint point={here[0]/4294967296.0,here[1]/4294967296.0,here[2]/4294967296.0};
    SofPoint center={venue[0]/4294967296.0,venue[1]/4294967296.0,venue[2]/4294967296.0};
    if(sof_distance_squared(point,center)<=625.)widen=prepare_seat_template(ctx,v->npc,&template_slot,&original_template,&temporary_radius,&original_bed);
   }
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){allow=widen=false;adapter_fault=GetExceptionCode();pool.armed=false;sof_pool_release_all(&pool);}
 ReleaseSRWLockExclusive(&lock);
 const void*previous=cursor_override_helper;cursor_override_helper=allow?(const uint8_t*)ctx+8:0;
 AlignmentScope scope={.ctx=ctx,.request=observed_request,.epoch=observed_epoch};AlignmentScope*previous_alignment=alignment_scope;alignment_scope=allow?&scope:NULL;
 __try{
  /* This pointer belongs to the per-entity callback context, not ECS data. The
   * native update sees an aligned private template copy; its saved component and
   * the shared template remain original. The copy has process lifetime in case
   * native code retains a reference; its radius also returns to normal below. */
  if(widen&&ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT)==original_template){void*p=template_slot->bytes;memcpy((uint8_t*)ctx+SOF_WORKER_TEMPLATE_CONTEXT,&p,sizeof p);template_attached=true;}
  if(visit&&ptr(ctx,SOF_WORKER_SAVED_CONTEXT)==saved){void*p=visit->copy;memcpy((uint8_t*)ctx+SOF_WORKER_SAVED_CONTEXT,&p,sizeof p);}
  original_worker(ctx);
  if(audience_actor)audience_after_worker(ctx,audience_actor,visit);
 }__finally{
  if(visit){
   __try{if(ptr(ctx,SOF_WORKER_SAVED_CONTEXT)==visit->copy)memcpy((uint8_t*)ctx+SOF_WORKER_SAVED_CONTEXT,&saved,sizeof saved);}
   __finally{AcquireSRWLockExclusive(&lock);visit->busy=false;ReleaseSRWLockExclusive(&lock);}
  }
  __try{if(template_attached&&ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT)==template_slot->bytes)memcpy((uint8_t*)ctx+SOF_WORKER_TEMPLATE_CONTEXT,&original_template,sizeof original_template);}
  __finally{
   if(template_slot){memcpy(template_slot->bytes+SOF_NPC_BED_RADIUS_OFFSET,&original_bed,4);AcquireSRWLockExclusive(&lock);template_slot->busy=false;ReleaseSRWLockExclusive(&lock);}
   cursor_override_helper=previous;alignment_scope=previous_alignment;
  }
 }
 if(allow){
  AcquireSRWLockExclusive(&lock);
  __try{
   SofAssignment*a=sof_pool_find(&pool,observed_request.npc_id);
   if(a&&pool.session==observed_request.session&&a->request.session==observed_request.session&&
      a->request.npc==observed_request.npc&&a->request.chair==observed_request.chair&&a->request.posted_ms==observed_request.posted_ms&&a->worker_observation_epoch==observed_epoch){
    const uint8_t*identity=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT);SofWorkerSnapshot after={0};
    if(identity&&u32(identity,0)==observed_request.npc_id&&native.current_entity&&native.current_entity(ctx)==observed_request.npc)after=worker_snapshot(ctx);
    a->worker_sample=(SofWorkerSample){.before=before,.after=after,.sampled_ms=GetTickCount64(),.radius_override=template_attached,.temporary_bed_radius=template_attached?temporary_radius:0};
    sof_worker_motion_record(&a->worker_motion,&a->worker_sample,observed_request.chair);
    if(scope.trace.observed){SofAlignmentTrace old=a->alignment_trace;a->alignment_trace=scope.trace;
     a->alignment_trace.calls=UINT64_MAX-old.calls<scope.trace.calls?UINT64_MAX:old.calls+scope.trace.calls;
     a->alignment_trace.changes=UINT64_MAX-old.changes<scope.trace.changes?UINT64_MAX:old.changes+scope.trace.changes;}
   }
  }__except(EXCEPTION_EXECUTE_HANDLER){adapter_fault=GetExceptionCode();pool.armed=false;sof_pool_release_all(&pool);}
  ReleaseSRWLockExclusive(&lock);
 }
 /* All world/component enumeration stays on the general server tick. */
 worker_step(ctx);
}
static bool cursor_near_detour(void*helper){return helper&&helper==cursor_override_helper?false:original_cursor_near(helper);}
static bool player_wait_detour(void*ctx){return ctx&&cursor_override_helper==(const uint8_t*)ctx+8?false:original_player_wait(ctx);}
static void log_worker_sample(uint32_t npc,uint32_t entity,uint32_t chair,const SofWorkerSample*s,uint64_t epoch){
 const SofWorkerSnapshot*b=&s->before,*a=&s->after;
 g->log("staff_only_fans","Worker sample npcId=%u entity=%u chair=%u sampledMs=%llu beforeObserved=%u beforeState=%u beforeTarget=%u savedHomeBeforeBits=%08x/%08x/%08x positionBeforeFixed=%lld/%lld/%lld afterObserved=%u afterState=%u afterTarget=%u savedHomeAfterBits=%08x/%08x/%08x positionAfterFixed=%lld/%lld/%lld radiusOverride=%u temporaryBedRadius=%.9g beforeCommonFlags=%u afterCommonFlags=%u beforeAlignmentPending=%u afterAlignmentPending=%u windowEpoch=%llu",
  npc,entity,chair,(unsigned long long)s->sampled_ms,(unsigned)b->observed,(unsigned)b->state,b->target,b->saved_home_bits[0],b->saved_home_bits[1],b->saved_home_bits[2],(long long)b->position[0],(long long)b->position[1],(long long)b->position[2],
  (unsigned)a->observed,(unsigned)a->state,a->target,a->saved_home_bits[0],a->saved_home_bits[1],a->saved_home_bits[2],(long long)a->position[0],(long long)a->position[1],(long long)a->position[2],(unsigned)s->radius_override,(double)s->temporary_bed_radius,(unsigned)b->common_flags,(unsigned)a->common_flags,(unsigned)b->alignment_pending,(unsigned)a->alignment_pending,(unsigned long long)epoch);
}
static void log_worker_motion(uint32_t npc,uint32_t entity,uint32_t chair,const SofWorkerSample*s,const SofWorkerMotion*m,uint64_t epoch){
 log_worker_sample(npc,entity,chair,s,epoch);
 g->log("staff_only_fans","Worker range npcId=%u entity=%u chair=%u calls=%llu seatedPairs=%llu missingPairs=%llu offSeatPairs=%llu firstMs=%llu lastMs=%llu hasPosition=%u minimumFixed=%lld/%lld/%lld maximumFixed=%lld/%lld/%lld firstExcursionMs=%llu windowEpoch=%llu",
  npc,entity,chair,(unsigned long long)m->calls,(unsigned long long)m->seated_pairs,(unsigned long long)m->missing_pairs,(unsigned long long)m->off_seat_pairs,
  (unsigned long long)m->first_ms,(unsigned long long)m->last_ms,(unsigned)m->has_position,
  (long long)m->minimum[0],(long long)m->minimum[1],(long long)m->minimum[2],(long long)m->maximum[0],(long long)m->maximum[1],(long long)m->maximum[2],
  (unsigned long long)(m->has_excursion?m->first_excursion.sampled_ms:0),(unsigned long long)epoch);
 /* Logging remains on the command/general callback. The worker only copies. */
 if(m->has_excursion&&m->first_excursion.sampled_ms!=s->sampled_ms)
  log_worker_sample(npc,entity,chair,&m->first_excursion,epoch);
}
/* Runs only in our registered ECS program. The general callback supplies a
 * fresh identity latch, and writeOther tracks precisely the twelve bytes changed.
 * A later home change wins; never copy the whole saved component or move an actor. */
static void preserve_homes_program(void*ctx,uint64_t now){
 for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++){
  HomeEntry*h=&home_entries[i];SofHomeGuard*claim=&h->guard;
  if(!claim->active||!h->ready||now<h->checked_ms||now-h->checked_ms>250)continue;
  const void*saved=g->program_read_other(ctx,"ActiveNpcStateSaved",claim->entity,SOF_NPC_SAVED_SIZE);
  enum SofHomeResult result=sof_home_check(claim,saved,SOF_NPC_SAVED_SIZE,pool.session,claim->entity,claim->npc_id,now);
  if(result==SOF_HOME_READY){
   void*write=g->program_write_other(ctx,"ActiveNpcStateSaved",claim->entity,SOF_NPC_SAVED_SIZE);
   if(!write)continue;
   result=sof_home_apply(claim,write,SOF_NPC_SAVED_SIZE,pool.session,claim->entity,claim->npc_id,now);
  }else if(result!=SOF_HOME_WAIT)claim->active=false;
  if(result!=SOF_HOME_WAIT){h->report=result;h->ready=false;}
 }
}
static void guest_program(void*ctx,uint64_t now){
 SofGuestMove*v=&guest_move.pending;if(!v->npc)return;
 if(now>=guest_move.deadline||v->session!=pool.session){v->npc=0;return;}
 const SofResidentView*r=resident_cached(v->npc);HomeEntry*h=home_entry(v->npc);
 if(!r||!r->spawned||r->entity!=v->entity||now<resident_cache_ms||now-resident_cache_ms>250||
    !h||h->guard.active||sof_sleep_window(day_hour,r->sleep_hour,r->wake_hour)||sof_assignment_live(sof_pool_find(&pool,v->npc)))return;
 const void*saved=g->program_read_other(ctx,"ActiveNpcStateSaved",v->entity,SOF_NPC_SAVED_SIZE);SofHomeGuard claim={0};
 if(!sof_home_capture(&claim,saved,SOF_NPC_SAVED_SIZE,v->transform,sizeof v->transform,pool.session,v->entity,v->npc,now)){v->npc=0;return;}
 if(memcmp(claim.original,v->original_home,12)&&(!v->returning||
    (memcmp(claim.original,v->venue_home,12)&&memcmp(claim.original,claim.summoned,12)))){v->npc=0;return;}
 memcpy(claim.original,v->original_home,12);
 uint8_t*event=g->emit_event(ctx,"NpcCommandEvent",72);if(!event)return;
 h->guard=claim;h->ready=false;h->checked_ms=0;h->report=0;
 event[8]=0;memcpy(event+12,&v->npc,4);memcpy(event+16,v->transform,56);
 guest_move.visiting=v->returning?(SofGuestMove){0}:*v;
 v->npc=0;
}
static void summon_program(void*ctx,void*user){
 (void)user;AcquireSRWLockExclusive(&lock);
 __try{uint64_t now=GetTickCount64();
 if(authorized&&!server_tick_faulted&&pool.session&&pool.slot>0&&pool.slot<=255&&pool.slot==pool.bound_slot&&pool.session==g->server_session())preserve_homes_program(ctx,now);
 if(authorized&&!server_tick_faulted&&sof_pool_allowed(&pool)&&pool.session==g->server_session()){guest_program(ctx,now);}
 if(authorized&&sof_pool_allowed(&pool)&&pool.session==g->server_session())for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){
  SofAssignment*a=&pool.items[i];if(a->status!=SOF_STATUS_SUMMON_PENDING||now>=a->deadline_ms)continue;
  const SofResidentView*r=resident_cached(a->npc_id);HomeEntry*h=home_entry(a->npc_id);
  if(!r||!r->spawned||r->entity!=a->summon_entity||now<resident_cache_ms||now-resident_cache_ms>250||!h||h->guard.active)continue;
  if(a->recall_metres&&sof_assignment_at_bedtime(&pool,a,day_hour,r->sleep_hour,r->wake_hour)){
   a->failure_reason=SOF_REASON_BEDTIME;sof_pool_finish(a,SOF_STATUS_BEDTIME);continue;
  }
  const void*saved=g->program_read_other(ctx,"ActiveNpcStateSaved",r->entity,SOF_NPC_SAVED_SIZE);SofHomeGuard claim={0};
  if(!sof_home_capture(&claim,saved,SOF_NPC_SAVED_SIZE,a->transform,sizeof a->transform,pool.session,r->entity,a->npc_id,now)){
   a->result=SOF_INVALID;a->failure_reason=SOF_REASON_HOME_UNAVAILABLE;sof_pool_finish(a,SOF_STATUS_FAILED);continue;
  }
  uint8_t*event=g->emit_event(ctx,"NpcCommandEvent",72);if(!event)continue;
  h->guard=claim;h->ready=false;h->checked_ms=0;h->report=0;
  event[8]=0;memcpy(event+12,&a->npc_id,4);memcpy(event+16,a->transform,56);a->status=SOF_STATUS_SUMMONED;
  a->result=102; /* General server tick logs the emitted summon; no log API here. */
 }
 }__finally{ReleaseSRWLockExclusive(&lock);}
}

static bool is_chair(EmfWorld*w,uint32_t id){
 const uint8_t*t=component(w,SOF_CHAIR_TEMPLATE_HASH,id,SOF_CHAIR_TEMPLATE_SIZE,true);SofPoint player,chair;
 return t&&t[3]&&position(w,g->local_player(),&player)&&position(w,id,&chair)&&sof_distance_squared(player,chair)<=SOF_F7_RANGE_METRES*SOF_F7_RANGE_METRES;
}
static uint32_t hovered_chair(EmfWorld*w){
 const uint8_t*c=component(w,SOF_SERVER_CURSOR_HASH,g->local_player(),SOF_SERVER_CURSOR_SIZE,false);if(!c)return 0;
 const uint32_t targets[]={c[80]==0?u32(c,72):0,c[96]==0?u32(c,88):0};
 for(size_t i=0;i<2;i++)if(targets[i]&&is_chair(w,targets[i]))return targets[i];
 /* The resident can hide the chair from the cursor. Use the chair only when
  * the hovered actor is sitting and owns that exact target. */
 for(size_t i=0;i<2;i++){
  uint32_t actor=targets[i];if(!actor)continue;
  const uint8_t*state=component(w,SOF_NPC_DYNAMIC_HASH,actor,SOF_NPC_DYNAMIC_SIZE,false);
  if(!state||state[0]!=9)continue;
  const uint8_t*common=component(w,SOF_NPC_COMMON_HASH,actor,SOF_NPC_COMMON_SIZE,false);
  uint32_t chair=common?u32(common,64):0;
  if(!chair||!is_chair(w,chair))continue;
  const uint8_t*data=component(w,SOF_CHAIR_DYNAMIC_HASH,chair,SOF_CHAIR_DYNAMIC_SIZE,false);
  if(data&&u32(data,24)==actor)return chair;
 }
 return 0;
}
typedef struct {EmfWorld*w;SofPoint player,origin,dir;uint32_t best;double perp,along;bool ambiguous;} Pick;
static void pick_one(uint32_t entity,void*user){
 Pick*p=user;SofPoint point;const uint8_t*t=component(p->w,SOF_CHAIR_TEMPLATE_HASH,entity,SOF_CHAIR_TEMPLATE_SIZE,true);
 if(!t||!t[3]||!component(p->w,SOF_CHAIR_DYNAMIC_HASH,entity,SOF_CHAIR_DYNAMIC_SIZE,false)||!position(p->w,entity,&point)||sof_distance_squared(point,p->player)>SOF_F7_RANGE_METRES*SOF_F7_RANGE_METRES)return;
 point.y+=0.75;SofPoint v={point.x-p->origin.x,point.y-p->origin.y,point.z-p->origin.z};double along=v.x*p->dir.x+v.y*p->dir.y+v.z*p->dir.z;if(along<=0)return;
 SofPoint delta={v.x-along*p->dir.x,v.y-along*p->dir.y,v.z-along*p->dir.z};double perp=sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z);if(perp>0.9)return;
 if(p->best&&fabs(perp-p->perp)<0.1&&fabs(along-p->along)<0.6){p->ambiguous=true;return;}
 if(!p->best||perp<p->perp-0.1||(fabs(perp-p->perp)<=0.1&&along<p->along)){p->best=entity;p->perp=perp;p->along=along;p->ambiguous=false;}
}
static bool camera_ray(EmfWorld*w,Pick*p){
 uint32_t player=g->local_player();const uint8_t*input=component(w,SOF_PLAYER_INPUT_HASH,player,engine->player_input_size,false);
 if(!input||!position(w,player,&p->player))return false;
 int64_t xyz[3];float q[4];memcpy(xyz,input+40,24);memcpy(q,input+64,16);p->w=w;
 p->origin=(SofPoint){xyz[0]/4294967296.0,xyz[1]/4294967296.0,xyz[2]/4294967296.0};p->dir=(SofPoint){2.0*(q[0]*q[2]+q[3]*q[1]),2.0*(q[1]*q[2]-q[3]*q[0]),1.0-2.0*(q[0]*q[0]+q[1]*q[1])};
 double len=sqrt(p->dir.x*p->dir.x+p->dir.y*p->dir.y+p->dir.z*p->dir.z);if(!isfinite(len)||len<0.01)return false;
 p->dir.x/=len;p->dir.y/=len;p->dir.z/=len;return true;
}
static uint32_t pick_chair(EmfWorld*w){
 uint32_t id=hovered_chair(w);if(id)return id;Pick p={0};if(!camera_ray(w,&p))return 0;
 g->for_each_entity(w,pick_one,&p);return p.ambiguous?0:p.best;
}
bool sof_native_aim_floor(SofPoint*out){
 Pick ray={0};if(!out||!callback_world||!camera_ray(callback_world,&ray)||ray.dir.y>=-.05)return false;
 double metres=(ray.player.y-ray.origin.y)/ray.dir.y;
 if(metres<=0||metres>25)return false;
 SofPoint point={ray.origin.x+ray.dir.x*metres,ray.player.y,ray.origin.z+ray.dir.z*metres};
 if(sof_distance_squared(point,ray.player)>225)return false;
 *out=point;return true;
}
bool sof_native_target_at_cursor(SofTargetView*out){
 if(!callback_world||!out)return false;SofNativeStatus s=sof_native_status();if(!s.slot||s.slot>255||!s.armed||!s.authorized)return false;
 uint32_t id=pick_chair(callback_world);if(!id)return false;const uint8_t*d=component(callback_world,SOF_CHAIR_DYNAMIC_HASH,id,SOF_CHAIR_DYNAMIC_SIZE,false);SofPoint p;
 if(!d||!position(callback_world,id,&p))return false;*out=(SofTargetView){id,u32(d,24),p.x,p.y,p.z,d[0]!=0};return true;
}
bool sof_native_seat_at_cursor(uint32_t npc){SofTargetView target;return sof_native_target_at_cursor(&target)&&sof_native_external_request_seat(callback_world,npc,target.entity);}
uint32_t sof_native_staff_choice(void){
 if(!callback_world)return 0;
 const uint8_t*c=component(callback_world,SOF_SERVER_CURSOR_HASH,g->local_player(),SOF_SERVER_CURSOR_SIZE,false);if(!c)return 0;
 const uint32_t ids[]={u32(c,48),u32(c,28)};
 for(size_t j=0;j<2;j++)for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(ids[j]==sof_staff_npcs[i].item)return sof_staff_npcs[i].npc;
 return 0;
}
bool sof_native_hovered_chair(SofTargetView*out){
 if(!callback_world||!out)return false;SofNativeStatus s=sof_native_status();if(!s.slot||s.slot>255||!s.authorized)return false;
 uint32_t id=hovered_chair(callback_world);if(!id)return false;
 const uint8_t*d=component(callback_world,SOF_CHAIR_DYNAMIC_HASH,id,SOF_CHAIR_DYNAMIC_SIZE,false);SofPoint p;
 if(!d||!position(callback_world,id,&p))return false;
 *out=(SofTargetView){id,u32(d,24),p.x,p.y,p.z,d[0]!=0};return true;
}
static void watch_staff(EmfWorld*w){
 const uint8_t*c=component(w,SOF_SERVER_CURSOR_HASH,g->local_player(),SOF_SERVER_CURSOR_SIZE,false);if(!c)return;const uint32_t ids[]={u32(c,48),u32(c,28)};
 for(size_t j=0;j<2;j++){
  for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(ids[j]==sof_staff_npcs[i].item){
   uint32_t npc=sof_staff_npcs[i].npc;
   AcquireSRWLockExclusive(&lock);
   bool changed=observed_staff_npc!=npc;
   if(changed)staff_npc_id=npc;
   observed_staff_npc=npc;
   ReleaseSRWLockExclusive(&lock);
   if(changed)note("Resident selected. Aim at a chair and press F7.");
   return;
  }
 }
 AcquireSRWLockExclusive(&lock);observed_staff_npc=0;ReleaseSRWLockExclusive(&lock);
}
typedef struct {
 EmfWorld *world;
 SofResidentView rows[SOF_STAFF_NPC_COUNT];
 unsigned counts[SOF_STAFF_NPC_COUNT];
} ResidentScan;
static void scan_resident(uint32_t entity,void*user){
 ResidentScan *scan=user;EmfWorld*w=scan->world;const uint8_t*t=component(w,SOF_NPC_TEMPLATE_HASH,entity,SOF_NPC_TEMPLATE_SIZE,true);if(!t)return;uint32_t npc=u32(t,0);
 for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(npc==sof_staff_npcs[i].npc){
  const uint8_t*d=component(w,SOF_NPC_DYNAMIC_HASH,entity,SOF_NPC_DYNAMIC_SIZE,false),*c=component(w,SOF_NPC_COMMON_HASH,entity,SOF_NPC_COMMON_SIZE,false);SofPoint p;
  if(!d||!c||!position(w,entity,&p))return;SofResidentView*r=&scan->rows[i];
  /* Duplicate persistent ids are ambiguous. Do not bind either entity. */
  if(++scan->counts[i]>1){r->entity=0;r->spawned=false;return;}
  r->entity=entity;r->spawned=true;r->x=p.x;r->y=p.y;r->z=p.z;float sleep,wake;memcpy(&sleep,c+80,4);memcpy(&wake,c+84,4);r->sleep_hour=sleep;r->wake_hour=wake;return;
 }
}
static const SofResidentView* resident_cached(uint32_t npc){for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(residents[i].npc_id==npc)return &residents[i];return 0;}
static void refresh_residents(EmfWorld*w){
 ResidentScan scan={.world=w};
 AcquireSRWLockShared(&lock);
 uint64_t generation=load_generation;
 uint32_t session=pool.session;
 uint16_t slot=pool.slot;
 ReleaseSRWLockShared(&lock);
 for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++){
  SofResidentView *row=&scan.rows[i];
  row->npc_id=sof_staff_npcs[i].npc;
  snprintf(row->name,sizeof row->name,"%s",sof_native_resident_name(row->npc_id));
  row->sleep_hour=row->wake_hour=NAN;
 }
 LARGE_INTEGER start,end;
 QueryPerformanceCounter(&start);
 g->for_each_entity(w,scan_resident,&scan);
 QueryPerformanceCounter(&end);
 uint64_t elapsed=(uint64_t)(end.QuadPart-start.QuadPart);
 AcquireSRWLockExclusive(&lock);
 roster_scan_count++;roster_scan_ticks+=elapsed;
 if(elapsed>roster_longest_scan)roster_longest_scan=elapsed;
 if(load_generation==generation&&pool.session==session&&pool.slot==slot){
  memcpy(residents,scan.rows,sizeof residents);
  memcpy(resident_counts,scan.counts,sizeof resident_counts);
  resident_cache_ms=GetTickCount64();
 }
 ReleaseSRWLockExclusive(&lock);
}
void sof_native_refresh_inspection(EmfWorld *w){
 if(!w||g->world_kind(w)!=EMF_WORLD_SERVER)return;
 AcquireSRWLockShared(&lock);
 bool eligible=authorized&&pool.slot>0&&pool.slot<=255&&pool.slot==pool.bound_slot&&pool.session==g->server_session();
 ReleaseSRWLockShared(&lock);
 if(eligible)refresh_residents(w);
}
static SofStaleSeatResult stale_seat_locked(EmfWorld*w,uint32_t chair,uint64_t now){
 if(!authorized||!sof_pool_allowed(&pool)||pool.session!=g->server_session())return SOF_STALE_SEAT_REFUSED;
 const uint8_t*seat=component(w,SOF_CHAIR_TEMPLATE_HASH,chair,SOF_CHAIR_TEMPLATE_SIZE,true);
 const uint8_t*data=component(w,SOF_CHAIR_DYNAMIC_HASH,chair,SOF_CHAIR_DYNAMIC_SIZE,false);
 if(!seat||!seat[3]||!data)return SOF_STALE_SEAT_REFUSED;
 uint32_t owner=u32(data,24);if(!owner)return SOF_STALE_SEAT_CLEAR;
 SofAssignment*held=NULL;for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){
  SofAssignment*a=&pool.items[i];if(a->used&&a->status==SOF_STATUS_HOLDING&&a->request.npc==owner&&a->session==pool.session){if(held)return SOF_STALE_SEAT_REFUSED;held=a;}
 }
 if(!held||held->action||held->request.chair==chair)return SOF_STALE_SEAT_REFUSED;
 const SofResidentView*r=resident_cached(held->npc_id);
 const uint8_t*identity=component(w,SOF_NPC_TEMPLATE_HASH,owner,SOF_NPC_TEMPLATE_SIZE,true);
 const uint8_t*state=component(w,SOF_NPC_DYNAMIC_HASH,owner,SOF_NPC_DYNAMIC_SIZE,false);
 const uint8_t*common=component(w,SOF_NPC_COMMON_HASH,owner,SOF_NPC_COMMON_SIZE,false);
 const uint8_t*current=component(w,SOF_CHAIR_DYNAMIC_HASH,held->request.chair,SOF_CHAIR_DYNAMIC_SIZE,false);
 if(!r||!r->spawned||r->entity!=owner||!identity||u32(identity,0)!=held->npc_id||!state||state[0]!=9||!common||u32(common,64)!=held->request.chair||!current||u32(current,24)!=owner)return SOF_STALE_SEAT_REFUSED;
 if(held->former_cleanup_pending&&now<held->former_cleanup_deadline_ms)return held->former_seat.chair==chair?SOF_STALE_SEAT_QUEUED:SOF_STALE_SEAT_BUSY;
 held->former_seat=(SofSeatRequest){.session=pool.session,.npc=owner,.npc_id=held->npc_id,.chair=chair};
 held->former_cleanup_deadline_ms=now+2000;held->former_cleanup_pending=true;held->former_cleanup_external=true;
 return SOF_STALE_SEAT_QUEUED;
}
SofStaleSeatResult sof_native_release_stale_seat(uint32_t chair){
 if(!callback_world)return SOF_STALE_SEAT_REFUSED;AcquireSRWLockExclusive(&lock);
 SofStaleSeatResult result=SOF_STALE_SEAT_REFUSED;
 __try{result=stale_seat_locked(callback_world,chair,GetTickCount64());}
 __finally{ReleaseSRWLockExclusive(&lock);}return result;
}
/* Check again while the invitation waits for a home guard or a batch slot.
 * Only the original free actor can receive a Festival chair invitation. */
static bool audience_chair_ready(EmfWorld*w,SofAssignment*a){
 uint32_t e=a->audience_actor;
 const SofResidentView*r=resident_cached(a->npc_id);
 const uint8_t*t=component(w,SOF_NPC_TEMPLATE_HASH,e,SOF_NPC_TEMPLATE_SIZE,true);
 if(!r||!r->spawned||r->entity!=e||!t||u32(t,0)!=a->npc_id||t[52]!=1||
    guest_move.pending.npc==a->npc_id||guest_move.visiting.npc==a->npc_id||
    (g->villager_moving&&g->villager_moving(w,e)))return false;
 return sof_audience_unoccupied(component(w,SOF_NPC_DYNAMIC_HASH,e,SOF_NPC_DYNAMIC_SIZE,false),
        component(w,SOF_NPC_COMMON_HASH,e,SOF_NPC_COMMON_SIZE,false),component(w,645485508u,e,96,false),
        component(w,10390324u,e,3832,false),a->invite_from_bed&&pool.ignore_gathering_bedtime);
}
static void prepare_assignment(EmfWorld*w,SofAssignment*a,uint64_t now){
 if(a->status!=SOF_STATUS_QUEUED||!pool.armed||!authorized)return;uint32_t id=a->request.chair;
 const uint8_t*seat=component(w,SOF_CHAIR_TEMPLATE_HASH,id,SOF_CHAIR_TEMPLATE_SIZE,true);
 const uint8_t*d=component(w,SOF_CHAIR_DYNAMIC_HASH,id,SOF_CHAIR_DYNAMIC_SIZE,false),*t=component(w,SOF_CURRENT_TRANSFORM_HASH,id,SOF_CURRENT_TRANSFORM_SIZE,false);
 SofPoint p={0},player={0};SofSeatDiagnostic*diag=&a->diagnostic;memset(diag,0,sizeof *diag);
 diag->template_present=seat!=0;diag->seating=seat&&seat[3];diag->dynamic_present=d!=0;diag->transform_present=t!=0;
 diag->available=d?d[0]:0;diag->owner=d?u32(d,24):0;diag->offsets=d?u64(d,16):0;
 diag->player_position_valid=position(w,g->local_player(),&player);diag->chair_position_valid=position(w,id,&p);
 double distance_squared=diag->player_position_valid&&diag->chair_position_valid?sof_distance_squared(player,p):NAN;
 diag->player_distance=sqrt(distance_squared);
 unsigned range=a->recall_metres?a->recall_metres:SOF_F7_RANGE_METRES;
 uint32_t reason=!seat?SOF_REASON_CHAIR_TEMPLATE_MISSING:!seat[3]?SOF_REASON_NOT_SEATING:!d?SOF_REASON_CHAIR_DATA_MISSING:
  !t||!diag->chair_position_valid?SOF_REASON_CHAIR_TRANSFORM_MISSING:!diag->player_position_valid?SOF_REASON_PLAYER_POSITION_MISSING:
  !(distance_squared<=range*range)?SOF_REASON_CHAIR_OUT_OF_RANGE:!diag->available?SOF_REASON_CHAIR_UNAVAILABLE:SOF_REASON_NONE;
 if(reason){a->result=SOF_NATIVE_UNAVAILABLE;a->failure_reason=reason;sof_pool_finish(a,SOF_STATUS_FAILED);return;}
 const SofResidentView*r=resident_cached(a->npc_id);
 /* Refuse disruptive staff resets during sleep; unknown schedules also refuse. */
 if(!r||!r->spawned){a->result=SOF_INVALID;size_t count=0;for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++)if(sof_staff_npcs[i].npc==a->npc_id)count=resident_counts[i];a->failure_reason=count>1?SOF_REASON_RESIDENT_AMBIGUOUS:SOF_REASON_RESIDENT_MISSING;sof_pool_finish(a,SOF_STATUS_FAILED);return;}
 if(sof_assignment_at_bedtime(&pool,a,day_hour,r->sleep_hour,r->wake_hour)){a->result=SOF_BUSY;a->failure_reason=SOF_REASON_BEDTIME;sof_pool_finish(a,SOF_STATUS_BEDTIME);return;}
 a->sleep_hour=r->sleep_hour;a->wake_hour=r->wake_hour;a->position=(SofPoint){r->x,r->y,r->z};memcpy(a->transform,t,56);a->request.chair_position=p;
 const uint8_t*state=component(w,SOF_NPC_DYNAMIC_HASH,r->entity,SOF_NPC_DYNAMIC_SIZE,false);
 const uint8_t*common=component(w,SOF_NPC_COMMON_HASH,r->entity,SOF_NPC_COMMON_SIZE,false);
 const uint8_t*identity=component(w,SOF_NPC_TEMPLATE_HASH,r->entity,SOF_NPC_TEMPLATE_SIZE,true);
 if(identity&&u32(identity,0)==a->npc_id&&state&&common){diag->actor_observed=true;diag->actor_state=state[0];diag->actor_target=u32(common,64);}
 if(a->recall_metres&&(!state||(state[0]==8&&!(a->invite_from_bed&&a->gathering_member&&pool.ignore_gathering_bedtime)))){a->failure_reason=SOF_REASON_BEDTIME;sof_pool_finish(a,SOF_STATUS_BEDTIME);return;}
 if(diag->owner){
  if(diag->owner!=r->entity){
   SofStaleSeatResult stale=stale_seat_locked(w,id,now);
   if(stale!=SOF_STALE_SEAT_REFUSED){if(a->deadline_ms>a->created_ms+3000)a->deadline_ms=a->created_ms+3000;return;}
  }
  /* Adopt an actor already natively seated in its own intended chair. Do not
   * Reset it, disturb the pose, claim a foreign lease or change its home. */
  if(diag->owner!=r->entity||!identity||u32(identity,0)!=a->npc_id||!state||!common){
   a->result=SOF_NATIVE_UNAVAILABLE;a->failure_reason=SOF_REASON_CHAIR_CLAIMED;sof_pool_finish(a,SOF_STATUS_FAILED);return;
  }
  /* FinishTask/walking can briefly retain our actor's lease. Wait for its
   * native seated pose or lease cleanup rather than refusing a valid handoff. */
  if(state[0]!=9||u32(common,64)!=id){if(a->deadline_ms>a->created_ms+3000)a->deadline_ms=a->created_ms+3000;return;}
  if(!sof_pool_bind(&pool,a,r->entity,a->npc_id,now)){a->result=SOF_INVALID;sof_pool_finish(a,SOF_STATUS_STALE);return;}
  a->request=(SofSeatRequest){.session=pool.session,.npc=r->entity,.npc_id=a->npc_id,.chair=id,.posted_ms=now,.chair_position=p,.seating=true,.available=diag->available!=0,.direct_sit=true,.valid_offsets=diag->offsets,.owner=diag->owner};
  a->status=SOF_STATUS_HOLDING;a->since_ms=a->last_seen_ms=now;a->native_state=9;a->result=SOF_OK;return;
 }
 float q[4];int64_t xyz[3];memcpy(q,t+24,16);memcpy(xyz,t,24);double norm=0;
 for(size_t j=0;j<4;j++)norm+=(double)q[j]*q[j];
 if(!isfinite(norm)||norm<0.9||norm>1.1){a->result=SOF_INVALID;a->failure_reason=SOF_REASON_TRANSFORM_INVALID;sof_pool_finish(a,SOF_STATUS_FAILED);return;}
 double dx=2.0*((double)q[0]*q[2]+(double)q[3]*q[1]),dz=1.0-2.0*((double)q[0]*q[0]+(double)q[1]*q[1]);
 long double x=(long double)xyz[0]+dx*0.8*4294967296.0,z=(long double)xyz[2]+dz*0.8*4294967296.0;
 if(x<INT64_MIN||x>INT64_MAX||z<INT64_MIN||z>INT64_MAX){a->result=SOF_INVALID;a->failure_reason=SOF_REASON_TRANSFORM_INVALID;sof_pool_finish(a,SOF_STATUS_FAILED);return;}
 xyz[0]=(int64_t)x;xyz[2]=(int64_t)z;memcpy(a->transform,xyz,24);
 /* Native target cleanup only drops a former seat while its actor is idle or
  * roaming. A rapid Reset->new held seat can otherwise retain the old lease.
  * Capture this specific native seat now, never scan/clear arbitrary leases. */
 if(identity&&u32(identity,0)==a->npc_id&&state&&(state[0]==6||state[0]==9)&&common){
  uint32_t old_id=u32(common,64);
  const uint8_t*old_seat=old_id&&old_id!=id?component(w,SOF_CHAIR_TEMPLATE_HASH,old_id,SOF_CHAIR_TEMPLATE_SIZE,true):NULL;
  const uint8_t*old_data=old_seat&&old_seat[3]?component(w,SOF_CHAIR_DYNAMIC_HASH,old_id,SOF_CHAIR_DYNAMIC_SIZE,false):NULL;
  if(old_data&&u32(old_data,24)==r->entity){
   a->former_seat=(SofSeatRequest){.session=pool.session,.npc=r->entity,.npc_id=a->npc_id,.chair=old_id};
   a->former_cleanup_deadline_ms=now+8000;a->former_cleanup_pending=true;
  }
 }
 /* Native Reset is used only as this explicitly requested staff summon. */
 HomeEntry*home=home_entry(a->npc_id);if(!home||home->guard.active)return;
 a->summon_entity=r->entity;
 a->status=SOF_STATUS_SUMMON_PENDING;a->deadline_ms=now+6000;
}
static bool read_seated_in_chair(uint32_t npc,uint32_t chair,bool action_check){
 if(!callback_world||!chair||!known_npc(npc))return false;bool seated=false;
 AcquireSRWLockShared(&lock);
 __try{
  if(authorized&&!server_tick_faulted&&sof_pool_world_bound(&pool)&&(!action_check||pool.armed)&&pool.session==g->server_session()){
   const SofResidentView*r=resident_cached(npc);
   if(r&&r->spawned&&(!action_check||!sof_sleep_window(day_hour,r->sleep_hour,r->wake_hour))){
    const uint8_t*identity=component(callback_world,SOF_NPC_TEMPLATE_HASH,r->entity,SOF_NPC_TEMPLATE_SIZE,true);
    const uint8_t*state=component(callback_world,SOF_NPC_DYNAMIC_HASH,r->entity,SOF_NPC_DYNAMIC_SIZE,false);
    const uint8_t*common=component(callback_world,SOF_NPC_COMMON_HASH,r->entity,SOF_NPC_COMMON_SIZE,false);
    const uint8_t*seat=component(callback_world,SOF_CHAIR_TEMPLATE_HASH,chair,SOF_CHAIR_TEMPLATE_SIZE,true);
    const uint8_t*data=seat&&seat[3]?component(callback_world,SOF_CHAIR_DYNAMIC_HASH,chair,SOF_CHAIR_DYNAMIC_SIZE,false):NULL;
    seated=identity&&u32(identity,0)==npc&&state&&state[0]==9&&common&&u32(common,64)==chair&&data&&data[0]&&u32(data,24)==r->entity;
   }
  }
 }__finally{ReleaseSRWLockShared(&lock);}return seated;
}
bool sof_native_is_seated_in_chair(uint32_t npc,uint32_t chair){return read_seated_in_chair(npc,chair,true);}
/* A physically occupied chair remains occupied when controls pause or bedtime starts. */
bool sof_native_observe_seated_in_chair(uint32_t npc,uint32_t chair){return read_seated_in_chair(npc,chair,false);}
static SofCurrentSeatReleaseResult release_native_lease(uint32_t npc,uint32_t captured_chair,bool captured){
 if(!callback_world||!known_npc(npc)||(captured&&!captured_chair))return SOF_CURRENT_SEAT_REFUSED;
 SofCurrentSeatReleaseResult result=SOF_CURRENT_SEAT_REFUSED;
 AcquireSRWLockExclusive(&lock);
 __try{
 if(authorized&&sof_pool_allowed(&pool)&&pool.session==g->server_session()){
  const SofResidentView*r=resident_cached(npc);
  if(r&&r->spawned&&!sof_sleep_window(day_hour,r->sleep_hour,r->wake_hour)){
   const uint8_t*identity=component(callback_world,SOF_NPC_TEMPLATE_HASH,r->entity,SOF_NPC_TEMPLATE_SIZE,true);
   const uint8_t*state=component(callback_world,SOF_NPC_DYNAMIC_HASH,r->entity,SOF_NPC_DYNAMIC_SIZE,false);
   const uint8_t*common=component(callback_world,SOF_NPC_COMMON_HASH,r->entity,SOF_NPC_COMMON_SIZE,false);
   if(identity&&u32(identity,0)==npc&&state&&common){
    if(!captured&&(state[0]==3||state[0]==7||state[0]==13))result=SOF_CURRENT_SEAT_NONE;
    else if(captured||state[0]==6||state[0]==9){
     uint32_t current=u32(common,64),chair=captured?captured_chair:current;
     const uint8_t*seat=chair?component(callback_world,SOF_CHAIR_TEMPLATE_HASH,chair,SOF_CHAIR_TEMPLATE_SIZE,true):NULL;
     const uint8_t*data=seat&&seat[3]?component(callback_world,SOF_CHAIR_DYNAMIC_HASH,chair,SOF_CHAIR_DYNAMIC_SIZE,false):NULL;
     if(captured&&data&&!u32(data,24))result=SOF_CURRENT_SEAT_NONE;
     else if(data&&u32(data,24)==r->entity&&
       (chair!=current||state[0]==3||state[0]==6||state[0]==7||state[0]==9||state[0]==13||state[0]==17)){
      /* The recorded lease can differ from the actor's current task. Reuse
       * the worker release path: sof_release_seat changes state only when
       * that exact chair is still its active seat; otherwise only the
       * captured owner=self reservation is cleared. No other task is reset. */
      uint64_t now=GetTickCount64();SofAssignment*a=sof_pool_find(&pool,npc);
      if(a&&a->status==SOF_STATUS_RELEASE_PENDING&&a->current_seat_release&&
         a->request.npc==r->entity&&a->request.chair==chair&&now<a->current_seat_release_deadline_ms)result=SOF_CURRENT_SEAT_QUEUED;
      else if((!a||!sof_assignment_live(a))&&sof_pool_request(&pool,npc,chair,now)==SOF_POOL_OK){
       a=sof_pool_find(&pool,npc);
       if(a&&sof_pool_bind(&pool,a,r->entity,npc,now)){
        a->request=(SofSeatRequest){.session=pool.session,.npc=r->entity,.npc_id=npc,.chair=chair,.posted_ms=now,.seating=true,.available=data[0]!=0,.owner=r->entity};
        a->status=SOF_STATUS_HOLDING;a->position=(SofPoint){r->x,r->y,r->z};a->sleep_hour=r->sleep_hour;a->wake_hour=r->wake_hour;
        sof_pool_release(&pool,npc,false);a->current_seat_release=true;a->current_seat_release_deadline_ms=now+3000;result=SOF_CURRENT_SEAT_QUEUED;
       }
      }
     }
    }
   }
  }
 }
 }__finally{ReleaseSRWLockExclusive(&lock);}return result;
}
SofCurrentSeatReleaseResult sof_native_release_current_seat(uint32_t npc){return release_native_lease(npc,0,false);}
SofCurrentSeatReleaseResult sof_native_release_chair_lease(uint32_t npc,uint32_t chair){return release_native_lease(npc,chair,true);}
static void check_home_guards(EmfWorld*w,uint64_t now){
 static const char*const outcomes[]={"none","waiting","ready","restored","unchanged","changed elsewhere; retained newer home","expired or identity changed; no write","invalid data; no write"};
 for(size_t i=0;i<SOF_STAFF_NPC_COUNT;i++){
  HomeEntry*h=&home_entries[i];SofHomeGuard*claim=&h->guard;h->ready=false;
  if(claim->active){
   const SofResidentView*r=resident_cached(claim->npc_id);
   const uint8_t*identity=r&&r->spawned&&r->entity==claim->entity?component(w,SOF_NPC_TEMPLATE_HASH,r->entity,SOF_NPC_TEMPLATE_SIZE,true):NULL;
   if(!identity||u32(identity,0)!=claim->npc_id||claim->session!=pool.session||pool.session!=g->server_session()){
    claim->active=false;h->report=SOF_HOME_STALE;
   }else{
    const void*saved=component(w,SOF_NPC_SAVED_HASH,r->entity,SOF_NPC_SAVED_SIZE,false);
    enum SofHomeResult result=sof_home_check(claim,saved,SOF_NPC_SAVED_SIZE,pool.session,r->entity,claim->npc_id,now);
    if(result==SOF_HOME_READY){h->ready=true;h->checked_ms=now;}
    else if(result!=SOF_HOME_WAIT){claim->active=false;h->report=result;}
   }
  }
  if(h->report){g->log("staff_only_fans","Home anchor %s npcId=%u entity=%u (coordinates only; no teleport)",h->report<sizeof outcomes/sizeof outcomes[0]?outcomes[h->report]:"unknown",claim->npc_id,claim->entity);h->report=0;}
 }
}
/* Bound the batch even if the summon program has not consumed the last one. */
enum { MAX_PENDING_GATHERING_SUMMONS = 4 };
static void progress_assignments(EmfWorld*w,uint64_t now){
 AcquireSRWLockExclusive(&lock);
 __try{sof_pool_expire(&pool,now);
 unsigned pending_summons=0;
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++)
  if(pool.items[i].recall_metres&&pool.items[i].status==SOF_STATUS_SUMMON_PENDING)pending_summons++;
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){
  SofAssignment*a=&pool.items[i];if(!sof_assignment_live(a))continue;
  if(a->stage_actor&&a->status<=SOF_STATUS_SEAT_PENDING){
   const SofResidentView*musician=resident_cached(a->npc_id);
   if(!musician||!musician->spawned||musician->entity!=a->stage_actor){
    a->result=SOF_STALE;a->failure_reason=SOF_REASON_REQUEST_STALE;sof_pool_finish(a,SOF_STATUS_STALE);continue;
   }
   const uint8_t*d=component(w,SOF_NPC_DYNAMIC_HASH,a->stage_actor,SOF_NPC_DYNAMIC_SIZE,false);
   const uint8_t*dialog=component(w,645485508u,a->stage_actor,96,false);
   if(!d||d[0]==11||d[2]==4||u32(d,8)||d[12]>1||
      (dialog&&(dialog[8]||dialog[73]||u32(dialog,4)))||
      (g->villager_moving&&g->villager_moving(w,a->stage_actor))){
    a->result=SOF_BUSY;a->failure_reason=SOF_REASON_NATIVE_REFUSED;sof_pool_finish(a,SOF_STATUS_FAILED);continue;
   }
  }
  if(a->audience_actor&&(a->status==SOF_STATUS_QUEUED||a->status==SOF_STATUS_SUMMON_PENDING)&&!audience_chair_ready(w,a)){
   a->result=SOF_BUSY;a->failure_reason=SOF_REASON_NATIVE_REFUSED;sof_pool_finish(a,SOF_STATUS_FAILED);continue;
  }
  bool gathering_queued=a->recall_metres&&a->status==SOF_STATUS_QUEUED;
  if(gathering_queued&&pending_summons>=MAX_PENDING_GATHERING_SUMMONS)continue;
  prepare_assignment(w,a,now);if(!sof_assignment_live(a))continue;
  if(gathering_queued&&a->status==SOF_STATUS_SUMMON_PENDING)pending_summons++;
  const SofResidentView*r=resident_cached(a->npc_id);uint32_t entity=r&&r->spawned?r->entity:0;
  if(a->status==SOF_STATUS_SUMMONED&&entity){
   const uint8_t*d=component(w,SOF_NPC_DYNAMIC_HASH,entity,SOF_NPC_DYNAMIC_SIZE,false),*chair=component(w,SOF_CHAIR_DYNAMIC_HASH,a->request.chair,SOF_CHAIR_DYNAMIC_SIZE,false);SofPoint p,np;
   if(d&&chair&&(d[0]==3||d[0]==7||d[0]==13||d[0]==14)&&position(w,a->request.chair,&p)&&position(w,entity,&np)&&sof_distance_squared(p,np)<9&&sof_pool_bind(&pool,a,entity,a->npc_id,now)){
    a->request=(SofSeatRequest){.session=pool.session,.npc=entity,.npc_id=a->npc_id,.chair=a->request.chair,.posted_ms=now,.chair_position=p,.seating=true,.available=chair[0]!=0,.direct_sit=true,.valid_offsets=u64(chair,16),.owner=u32(chair,24)};
    a->status=SOF_STATUS_SEAT_PENDING;a->action=SOF_ACTION_SEAT;
   }
  }
  if(a->status==SOF_STATUS_HOLDING||a->status==SOF_STATUS_RELEASE_PENDING){
   const uint8_t*t=entity?component(w,SOF_NPC_TEMPLATE_HASH,entity,SOF_NPC_TEMPLATE_SIZE,true):0;
   const uint8_t*d=entity?component(w,SOF_NPC_DYNAMIC_HASH,entity,SOF_NPC_DYNAMIC_SIZE,false):0,*c=entity?component(w,SOF_NPC_COMMON_HASH,entity,SOF_NPC_COMMON_SIZE,false):0;
   const uint8_t*chair=component(w,SOF_CHAIR_DYNAMIC_HASH,a->request.chair,SOF_CHAIR_DYNAMIC_SIZE,false);
   if(r&&r->spawned)a->position=(SofPoint){r->x,r->y,r->z};
   sof_pool_observe(&pool,a,entity,t?u32(t,0):0,now,d&&c&&chair,c?u32(c,64):0,d?d[0]:255,r?r->sleep_hour:NAN,r?r->wake_hour:NAN,day_hour);
   if(a->status==SOF_STATUS_HOLDING&&chair&&u32(chair,24)!=a->request.npc&&now>=a->since_ms&&now-a->since_ms>250){sof_pool_release(&pool,a->npc_id,false);a->release_trigger=SOF_RELEASE_TRIGGER_OWNER;}
  }
 }
 check_home_guards(w,now);
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){SofAssignment*a=&pool.items[i];if(a->used&&a->result>=0){
  SofSeatDiagnostic*d=&a->diagnostic;a->last_result=a->result;
  g->log("staff_only_fans","Assignment npcId=%u entity=%u chair=%u status=%s result=%d reason=%u (%s) seatTemplate=%u seating=%u dynamic=%u transform=%u available=%u owner=%u offsets=%llu playerPosition=%u chairPosition=%u playerDistance=%.3f releaseTrigger=%s releaseObserved=%u releaseState=%u releaseTarget=%u releaseCheck=%s beforeNativeObserved=%u beforeNativeState=%u beforeNativeTarget=%u pendingActorObserved=%u pendingActorState=%u pendingActorTarget=%u",a->npc_id,a->request.npc,a->request.chair,sof_status_name(a->status),a->result,a->failure_reason,sof_native_failure_reason(a->failure_reason),(unsigned)d->template_present,(unsigned)d->seating,(unsigned)d->dynamic_present,(unsigned)d->transform_present,(unsigned)d->available,d->owner,(unsigned long long)d->offsets,(unsigned)d->player_position_valid,(unsigned)d->chair_position_valid,d->player_distance,sof_release_trigger_name(a->release_trigger),(unsigned)a->release_trace.observed,(unsigned)a->release_trace.state,a->release_trace.target,sof_release_check_name(a->release_trace.reason),(unsigned)a->release_before_worker.observed,(unsigned)a->release_before_worker.state,a->release_before_worker.target,(unsigned)d->actor_observed,(unsigned)d->actor_state,d->actor_target);a->result=-1;
  if(a->worker_sample.sampled_ms&&a->status!=SOF_STATUS_HOLDING)log_worker_motion(a->npc_id,a->request.npc,a->request.chair,&a->worker_sample,&a->worker_motion,a->worker_observation_epoch);
  if(a->availability_trace.called){const SofAvailabilityTrace*v=&a->availability_trace;const SofAvailabilitySnapshot*b=&v->before,*after=&v->after;
   g->log("staff_only_fans","Availability attempt npcId=%u entity=%u chair=%u accepted=%u reason=%s beforeObserved=%u beforeTemplate=%u beforeGate=%u beforeDynamic=%u beforeAvailable=%u beforeOwner=%u beforeStampNs=%lld beforeMask=%llu beforeCacheCurrent=%u afterObserved=%u afterTemplate=%u afterGate=%u afterDynamic=%u afterAvailable=%u afterOwner=%u afterStampNs=%lld afterMask=%llu afterCacheCurrent=%u",
    a->npc_id,v->actor,a->request.chair,(unsigned)v->accepted,sof_availability_reason_name(sof_availability_reason(v)),
    (unsigned)b->observed,(unsigned)b->template_present,(unsigned)b->template_enabled,(unsigned)b->dynamic_present,(unsigned)b->available,b->owner,(long long)b->offset_stamp_ns,(unsigned long long)b->offsets,(unsigned)b->cache_current,
    (unsigned)after->observed,(unsigned)after->template_present,(unsigned)after->template_enabled,(unsigned)after->dynamic_present,(unsigned)after->available,after->owner,(long long)after->offset_stamp_ns,(unsigned long long)after->offsets,(unsigned)after->cache_current);
   /* Consume the copied event once; a later release result is not a new call. */
   a->availability_trace.called=false;
  }
 }}
 if(adapter_fault){g->log("staff_only_fans","Native adapter fault 0x%08lx; controls disarmed and native release requested",adapter_fault);adapter_fault=0;}
 }__finally{ReleaseSRWLockExclusive(&lock);}
}
static bool parse_id(const char*s,uint32_t*out){if(!s||!*s||*s=='-')return false;char*end=0;errno=0;unsigned long long v=strtoull(s,&end,0);if(errno||*end||!v||v>UINT32_MAX)return false;*out=(uint32_t)v;return true;}
/* Reads our copied sample only, not the worker stack or a live component. */
static void command_worker_inspect(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)u;uint32_t npc=0;if(argc!=2||!parse_id(argv[1],&npc)||!known_npc(npc)){g->command_reply("Usage: sof.worker.inspect <persistent npcId>");return;}
 SofWorkerSample sample={0};SofWorkerMotion motion={0};uint32_t entity=0,chair=0;uint64_t epoch=0;bool found=false;
 if(w&&g->world_kind(w)==EMF_WORLD_SERVER){
  AcquireSRWLockShared(&lock);
  if(authorized&&pool.slot&&pool.slot<=255&&pool.slot==pool.bound_slot&&pool.session&&pool.session==g->server_session()){
   const SofAssignment*a=sof_pool_find(&pool,npc);
   if(a&&a->worker_sample.sampled_ms){sample=a->worker_sample;motion=a->worker_motion;epoch=a->worker_observation_epoch;entity=a->request.npc;chair=a->request.chair;found=true;}
  }
  ReleaseSRWLockShared(&lock);
 }
 if(!found){g->command_reply("No copied worker sample in this authorized session. No state changed.");return;}
 log_worker_motion(npc,entity,chair,&sample,&motion,epoch);
 uint64_t now=GetTickCount64();g->command_reply("Last copied worker sample logged; age=%llu ms. Radius override=%u; saved homes and shared templates are not written.",(unsigned long long)(now>=sample.sampled_ms?now-sample.sampled_ms:0),(unsigned)sample.radius_override);
}
/* Start a diagnostic window only. Epoch fencing excludes any worker whose
 * before-snapshot predates this command; no native state/task/transform writes. */
static void command_alignment_inspect(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)u;uint32_t npc=0;SofAlignmentTrace t={0};uint32_t selected=0;bool valid=false;
 if(argc!=2||!parse_id(argv[1],&npc)||!known_npc(npc)){g->command_reply("Usage: sof.align.inspect <persistent npcId>");return;}
 if(w&&g->world_kind(w)==EMF_WORLD_SERVER){AcquireSRWLockShared(&lock);
  if(authorized&&pool.session==g->server_session()&&pool.slot==pool.bound_slot){const SofAssignment*a=sof_pool_find(&pool,npc);if(a){t=a->alignment_trace;selected=alignment_trial_npc;valid=true;}}
  ReleaseSRWLockShared(&lock);}
 if(!valid){g->command_reply("Alignment inspection refused: no assignment in this verified Local session.");return;}
 g->command_reply("Alignment npcId=%u trialEnabled=%u observed=%u calls=%llu changes=%llu lastChanged=%u original=%.9g replacement=%.9g currentFixed=%lld/%lld/%lld targetFixed=%lld/%lld/%lld; copied values only",
  npc,(unsigned)(selected==npc),(unsigned)t.observed,(unsigned long long)t.calls,(unsigned long long)t.changes,(unsigned)t.changed,(double)t.original,(double)t.replacement,
  (long long)t.current[0],(long long)t.current[1],(long long)t.current[2],(long long)t.target[0],(long long)t.target[1],(long long)t.target[2]);
}
static inline __attribute__((unused)) void command_alignment_trial(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)u;if(argc==2&&!strcmp(argv[1],"off")){AcquireSRWLockExclusive(&lock);alignment_trial_npc=0;ReleaseSRWLockExclusive(&lock);g->command_reply("Alignment trial OFF; original native options restored for subsequent calls.");return;}
 uint32_t npc=0;bool allowed=false;
 if(argc!=2||!parse_id(argv[1],&npc)||!known_npc(npc)){g->command_reply("Usage: sof.align.trial <persistent npcId|off>; diagnostic experiment, default OFF");return;}
 if(w&&g->world_kind(w)==EMF_WORLD_SERVER){AcquireSRWLockExclusive(&lock);
  const SofAssignment*a=sof_pool_find(&pool,npc);uint64_t now=GetTickCount64();
  if(authorized&&!server_tick_faulted&&sof_pool_allowed(&pool)&&pool.session==g->server_session()&&a&&a->status==SOF_STATUS_HOLDING&&!a->action&&
     a->worker_sample.sampled_ms&&now>=a->worker_sample.sampled_ms&&now-a->worker_sample.sampled_ms<=1000&&
     a->worker_sample.before.observed&&a->worker_sample.after.observed&&a->worker_sample.before.state==9&&a->worker_sample.after.state==9&&
     a->worker_sample.before.target==a->request.chair&&a->worker_sample.after.target==a->request.chair){alignment_trial_npc=npc;allowed=true;}
  ReleaseSRWLockExclusive(&lock);}
 g->command_reply(allowed?"Alignment trial ON for npcId=%u only; small vertical arrival boundary, call-local options, no collision/home/transform writes.":"Alignment trial refused for npcId=%u; need fresh owned Sitting evidence in armed configured Local session.",npc);
}
static void command_worker_begin(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)u;uint32_t npc=0;
 if(argc!=2||!parse_id(argv[1],&npc)||!known_npc(npc)){g->command_reply("Usage: sof.worker.begin <persistent npcId>");return;}
 SofWorkerSample previous={0};SofWorkerMotion motion={0};uint32_t entity=0,chair=0;uint64_t epoch=0;bool begun=false;
 if(w&&g->world_kind(w)==EMF_WORLD_SERVER){
  AcquireSRWLockExclusive(&lock);
  __try{
   if(authorized&&sof_pool_allowed(&pool)&&pool.session==g->server_session()){
    SofAssignment*a=sof_pool_find(&pool,npc);uint64_t now=GetTickCount64();
    if(a&&a->session==pool.session&&a->request.session==pool.session&&a->request.npc&&a->request.chair&&
       a->status==SOF_STATUS_HOLDING&&!a->action&&a->worker_observation_epoch<UINT64_MAX&&
       a->worker_sample.sampled_ms&&now>=a->worker_sample.sampled_ms&&now-a->worker_sample.sampled_ms<=1000&&
       a->worker_sample.before.observed&&a->worker_sample.after.observed&&
       a->worker_sample.before.state==9&&a->worker_sample.after.state==9&&
       a->worker_sample.before.target==a->request.chair&&a->worker_sample.after.target==a->request.chair){
     previous=a->worker_sample;motion=a->worker_motion;entity=a->request.npc;chair=a->request.chair;epoch=a->worker_observation_epoch;
     a->worker_observation_epoch++;a->worker_sample=(SofWorkerSample){0};a->worker_motion=(SofWorkerMotion){0};begun=true;
    }
   }
  }__finally{ReleaseSRWLockExclusive(&lock);}
 }
 if(!begun){g->command_reply("Worker window refused: need fresh owned Sitting evidence in an armed configured Local session. No game state changed.");return;}
 log_worker_motion(npc,entity,chair,&previous,&motion,epoch);
 g->command_reply("Worker window begun npcId=%u entity=%u chair=%u windowEpoch=%llu; previous observations logged; no game state changed.",npc,entity,chair,(unsigned long long)(epoch+1));
}
/* Explicit read-only diagnosis on the server callback. Copy scalar values only;
 * never expose component pointers or alter a task/lease while inspecting it. */
static void command_handoff_inspect(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)u;uint32_t npc=0;
 if(argc!=2||!parse_id(argv[1],&npc)||!known_npc(npc)){g->command_reply("Usage: sof.handoff.inspect <persistent npcId>");return;}
 SofNativeStatus s=sof_native_status();
 if(!w||g->world_kind(w)!=EMF_WORLD_SERVER||!s.authorized||!s.session||!s.slot||s.slot>255){
  g->command_reply("Handoff inspection refused: load a verified configured Local world.");return;
 }
 sof_native_refresh_inspection(w);
 uint32_t entity=0,target=0,owner=0,status=0;unsigned state=255;bool valid=false,seating=false,pending=false;
 AcquireSRWLockShared(&lock);
 __try{
  if(authorized&&pool.session==s.session&&pool.session==g->server_session()&&pool.slot==s.slot&&pool.bound_slot==s.slot){
   const SofResidentView*r=resident_cached(npc);
   if(r&&r->spawned){
    entity=r->entity;
    const uint8_t*identity=component(w,SOF_NPC_TEMPLATE_HASH,entity,SOF_NPC_TEMPLATE_SIZE,true);
    const uint8_t*dynamic=component(w,SOF_NPC_DYNAMIC_HASH,entity,SOF_NPC_DYNAMIC_SIZE,false);
    const uint8_t*common=component(w,SOF_NPC_COMMON_HASH,entity,SOF_NPC_COMMON_SIZE,false);
    if(identity&&u32(identity,0)==npc&&dynamic&&common){
     valid=true;state=dynamic[0];target=u32(common,64);
     const uint8_t*seat=target?component(w,SOF_CHAIR_TEMPLATE_HASH,target,SOF_CHAIR_TEMPLATE_SIZE,true):NULL;
     const uint8_t*data=seat&&seat[3]?component(w,SOF_CHAIR_DYNAMIC_HASH,target,SOF_CHAIR_DYNAMIC_SIZE,false):NULL;
     seating=seat&&seat[3];if(data)owner=u32(data,24);
    }
   }
   const SofAssignment*a=sof_pool_find(&pool,npc);if(a){status=a->status;pending=a->current_seat_release&&a->status==SOF_STATUS_RELEASE_PENDING;}
  }
 }__finally{ReleaseSRWLockShared(&lock);}
 g->command_reply("Handoff %s npcId=%u entity=%u valid=%u nativeState=%u currentTarget=%u seating=%u currentOwner=%u assignment=%s releasePending=%u",sof_native_resident_name(npc),npc,entity,valid,state,target,seating,owner,sof_status_name(status),pending);
}
/* A summon can update saved spawnPosition. Observe it without introducing any
 * restoration writes: native behavior, user placement and bedtime stay intact.
 * Layout checked against the pinned build: float3 at 0, bool at 12, float at 16.
 * Print exact field bits as well as readable metres for before/after comparison. */
static void command_home_inspect(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)u;uint32_t npc=0;
 if(argc!=2||!parse_id(argv[1],&npc)||!known_npc(npc)){g->command_reply("Usage: sof.home.inspect <persistent npcId>");return;}
 SofNativeStatus s=sof_native_status();
 if(!w||g->world_kind(w)!=EMF_WORLD_SERVER||!s.authorized||!s.session||!s.slot||s.slot>255){
  g->command_reply("Home inspection refused: load a verified configured Local world.");return;
 }
 sof_native_refresh_inspection(w);
 uint32_t entity=0,bits[4]={0};float home[3]={0},range=0;unsigned override_range=0;bool valid=false;
 AcquireSRWLockShared(&lock);
 __try{
  if(authorized&&pool.session==s.session&&pool.session==g->server_session()&&pool.slot==s.slot&&pool.bound_slot==s.slot){
   const SofResidentView*r=resident_cached(npc);
   if(r&&r->spawned){
    entity=r->entity;
    const uint8_t*identity=component(w,SOF_NPC_TEMPLATE_HASH,entity,SOF_NPC_TEMPLATE_SIZE,true);
    const uint8_t*saved=identity&&u32(identity,0)==npc?component(w,SOF_NPC_SAVED_HASH,entity,SOF_NPC_SAVED_SIZE,false):NULL;
    if(saved){
     memcpy(home,saved,sizeof home);memcpy(&range,saved+16,sizeof range);
     memcpy(bits,saved,sizeof home);memcpy(&bits[3],saved+16,sizeof range);override_range=saved[12];
     valid=isfinite(home[0])&&isfinite(home[1])&&isfinite(home[2])&&isfinite(range)&&range>=0&&override_range<=1;
    }
   }
  }
 }__finally{ReleaseSRWLockShared(&lock);}
 if(!valid){g->command_reply("Home %s npcId=%u entity=%u valid=0; no verified saved-home snapshot available",sof_native_resident_name(npc),npc,entity);return;}
 g->command_reply("Home %s npcId=%u entity=%u valid=1 position=(%.9g,%.9g,%.9g) roamingRange=%.9g overrideRange=%u homeBits=%08x/%08x/%08x rangeBits=%08x",sof_native_resident_name(npc),npc,entity,(double)home[0],(double)home[1],(double)home[2],(double)range,override_range,bits[0],bits[1],bits[2],bits[3]);
}
static void command_roster_perf(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)w;(void)argc;(void)argv;(void)u;
 LARGE_INTEGER frequency;QueryPerformanceFrequency(&frequency);
 AcquireSRWLockShared(&lock);
 uint64_t count=roster_scan_count,total=roster_scan_ticks,longest=roster_longest_scan;
 ReleaseSRWLockShared(&lock);
 g->command_reply("Resident roster since launch: %llu scans, %.2f ms total, %.2f ms longest.",
  (unsigned long long)count,1000.0*total/frequency.QuadPart,1000.0*longest/frequency.QuadPart);
}
static void command_status(EmfWorld*w,int argc,const char*const*argv,void*u){(void)w;(void)argc;(void)argv;(void)u;SofNativeStatus s=sof_native_status();g->command_reply("Staff Only Fans: configured Local worlds; slot=%u session=%u authorized=%d armed=%d selected=%u assignments=%zu hour=%.3f foreground=%u homePending=%zu",s.slot,s.session,s.authorized,s.armed,s.selected_npc_id,s.live_count,s.day_hour,(unsigned)foreground(),s.home_pending_count);}
static void command_list(EmfWorld*w,int argc,const char*const*argv,void*u){
 (void)w;(void)argc;(void)argv;(void)u;SofAssignmentView rows[SOF_MAX_ASSIGNMENTS];size_t n=sof_native_assignments(rows,SOF_MAX_ASSIGNMENTS);if(!n)g->command_reply("No chair assignments.");
 for(size_t i=0;i<n&&i<SOF_MAX_ASSIGNMENTS;i++)g->command_reply("npcId=%u entity=%u chair=%u status=%s result=%d reason=%s sleep=%.2f wake=%.2f %s",rows[i].npc_id,rows[i].entity,rows[i].chair,sof_status_name(rows[i].status),rows[i].result,sof_native_failure_reason(rows[i].failure_reason),rows[i].sleep_hour,rows[i].wake_hour,rows[i].name);
}
static void command_select(EmfWorld*w,int argc,const char*const*argv,void*u){(void)w;(void)u;uint32_t id;if(argc!=2||!parse_id(argv[1],&id)){g->command_reply("Usage: sof.select <persistent npcId>");return;}g->command_reply(sof_native_select(id)?"Selected npcId=%u":"Selection refused (unknown NPC or blocked world). npcId=%u",id);}
static void command_seat(EmfWorld*w,int argc,const char*const*argv,void*u){(void)u;uint32_t npc,chair;if(argc!=3||!parse_id(argv[1],&npc)||!parse_id(argv[2],&chair)){g->command_reply("Usage: sof.seat <persistent npcId> <transient chair entity>");return;}manual_action();g->command_reply(sof_native_external_request_seat(w,npc,chair)?"Seat intent accepted npcId=%u chair=%u":"Seat intent refused npcId=%u chair=%u",npc,chair);}
static void command_release(EmfWorld*w,int argc,const char*const*argv,void*u){(void)w;(void)u;uint32_t id=sof_native_status().selected_npc_id;if(argc==2&&!strcmp(argv[1],"all")){manual_action();sof_native_release_all();g->command_reply("Release requested for all owned residents.");return;}if(argc>2||(argc==2&&!parse_id(argv[1],&id))||!id){g->command_reply("Usage: sof.release [persistent npcId|all]");return;}manual_action();sof_native_release(id);g->command_reply("Release requested npcId=%u",id);}
static void command_release_all(EmfWorld*w,int argc,const char*const*argv,void*u){(void)w;(void)argc;(void)argv;(void)u;manual_action();sof_native_release_all();g->command_reply("Release requested for all owned residents.");}
static void command_off(EmfWorld*w,int argc,const char*const*argv,void*u){(void)w;(void)argc;(void)argv;(void)u;manual_action();sof_native_arm(false);note("Staff chair controls paused; owned residents released through their native workers.");}
static void command_arm(EmfWorld*w,int argc,const char*const*argv,void*u){(void)argc;(void)argv;(void)u;manual_action();bool ok=w&&g->world_kind(w)==EMF_WORLD_SERVER&&sof_native_arm(true);g->command_reply(ok?"World controls armed. Choose a resident in the staff NPC list; F7 chair; F6 selected resident release.":"Blocked: this Local world needs verified setup and explicit enabling.");}
static void loaded(uint16_t slot,void*u){(void)u;AcquireSRWLockExclusive(&lock);load_generation++;clear_home_guards();sof_pool_reset(&pool,0,slot,0,false);authorized=false;server_tick_faulted=false;alignment_trial_npc=0;staff_npc_id=observed_staff_npc=0;day_hour=NAN;key_was_down=release_was_down=false;memset(residents,0,sizeof residents);ReleaseSRWLockExclusive(&lock);sof_native_external_load();g->log("staff_only_fans","World slot=%u: %s",slot,"DISARMED pending configured-world verification and explicit arm");}
static void server_tick(EmfWorld*w){
 tick_stage="world kind";if(g->world_kind(w)!=EMF_WORLD_SERVER)return;
 tick_stage="session";uint32_t now_session=g->server_session();
 /* Expire the prior server step's request even if the recipient did not run. */
 AcquireSRWLockExclusive(&lock);audience_request=(SofAudienceReaction){0};if(pool.session!=now_session){uint16_t slot=pool.slot;clear_home_guards();sof_pool_reset(&pool,now_session,slot,0,false);authorized=false;server_tick_faulted=false;staff_npc_id=observed_staff_npc=0;day_hour=NAN;}uint16_t slot=pool.slot;bool faulted=server_tick_faulted;bool eligible=authorized&&slot>0&&slot<=255&&slot==pool.bound_slot;ReleaseSRWLockExclusive(&lock);
 if(faulted)return;
 callback_world=w;
  
  if(eligible){tick_stage="clock";uint64_t now=GetTickCount64();const uint8_t*clock=g->singleton(w,"g38_daytime::Daytime");int64_t ns=-1;if(clock)memcpy(&ns,clock+0x48,8);
   AcquireSRWLockExclusive(&lock);day_hour=ns>=0&&ns<86400000000000LL?ns/3600e9:NAN;bool armed=pool.armed&&authorized;ReleaseSRWLockExclusive(&lock);
   tick_stage="resident scan";
   SofNativeStatus roster=sof_native_status();
   AcquireSRWLockShared(&lock);uint64_t last_scan=resident_cache_ms;ReleaseSRWLockShared(&lock);
   /* An active seat or home repair still gets authoritative identity checks every step. */
   bool active_work=roster.live_count||roster.home_pending_count||roster.guest_pending;
   bool display_due=!last_scan||now<last_scan||now-last_scan>=250;
   if(active_work||(display_due&&(sof_native_external_needs_roster()||(armed&&sof_native_staff_choice()))))
    refresh_residents(w);
   tick_stage="staff selection";if(armed)watch_staff(w);
   tick_stage="assignment progress";progress_assignments(w,now);
   tick_stage="hotkeys";
   if(armed&&foreground()){
    bool release=(GetAsyncKeyState(VK_F6)&0x8000)!=0,down=(GetAsyncKeyState(VK_F7)&0x8000)!=0;SofNativeStatus s=sof_native_status();
    if(release&&!release_was_down&&!sof_native_external_text_entry()){manual_action();if(s.selected_npc_id){sof_native_release(s.selected_npc_id);note("Selected resident released. Other chair assignments continue.");}else note("Choose a staff resident to release, or use sof.release-all.");}
    if(down&&!key_was_down&&!sof_native_external_text_entry()){manual_action();if(!s.selected_npc_id)note("Choose a resident in the staff NPC list first.");else if(!sof_native_seat_at_cursor(s.selected_npc_id))note("Aim at a nearby chair. F6 releases the selected resident.");else note("Chair request queued for selected resident.");}
    release_was_down=release;key_was_down=down;
   }else key_was_down=release_was_down=false;
  }
  tick_stage="controller bridge";sof_native_external_tick(w);
}
static int tick_exception_filter(EXCEPTION_POINTERS *info){
 uint32_t code=info->ExceptionRecord->ExceptionCode;
 /* Handling a stack overflow requires a separate stack-recovery policy. */
 if(code==EXCEPTION_STACK_OVERFLOW)return EXCEPTION_CONTINUE_SEARCH;
 tick_exception_code=code;tick_exception_address=(uintptr_t)info->ExceptionRecord->ExceptionAddress;
 return EXCEPTION_EXECUTE_HANDLER;
}
static void tick(EmfWorld*w,void*u){
 (void)u;tick_stage="entry";
 __try{
  __try{server_tick(w);}
  __except(tick_exception_filter(GetExceptionInformation())){
   /* All ECS-owning lock scopes above unwind BEFORE this handler. Otherwise
    * even disarming here would wait forever on a leaked lock. */
   AcquireSRWLockExclusive(&lock);
   server_tick_faulted=true;authorized=false;pool.armed=false;key_was_down=release_was_down=false;
   clear_marks_locked();audience_request=(SofAudienceReaction){0};
   sof_pool_release_all(&pool);uint16_t slot=pool.slot;uint32_t session=pool.session;
   ReleaseSRWLockExclusive(&lock);
   __try{sof_native_external_fault(w,tick_exception_code,tick_stage);}
   __except(EXCEPTION_EXECUTE_HANDLER){} /* UI/log cleanup may also lack memory. */
   __try{g->log("staff_only_fans","Server tick fault code=0x%08x pc=%p stage=%s slot=%u session=%u; controls paused until next load/session",tick_exception_code,(void*)tick_exception_address,tick_stage?tick_stage:"unknown",slot,session);}
   __except(EXCEPTION_EXECUTE_HANDLER){}
  }
 }__finally{callback_world=0;tick_stage=0;}
}
__declspec(dllexport) bool emf_mod_load(const EmfApi *api){
 const size_t minimum=offsetof(EmfApi,program_write_other)+sizeof(api->program_write_other);
 if(!api||api->size<minimum||api->version<49)return false;
 EmfGameBuild b={0};b.size=sizeof b;
 if(!api->game_build||!api->game_build(&b))return false;
 const SofEngineProfile *profile=sof_engine_profile(&b);
 if(!profile){
  if(api->log)api->log("sof_seat","Unsupported game executable %.64s; native seating is inactive.",b.sha256);
  return false;
 }
 if(!api->resolve||!api->hook||!api->hook_address||!api->get_template_component||!api->get_component||!api->on_tick||!api->server_session||!api->on_load||!api->notify||!api->register_command||!api->command_reply||!api->for_each_entity||!api->local_player||!api->world_kind||!api->register_program_def||!api->emit_event||!api->hud_set||!api->singleton||!api->program_read_other||!api->program_write_other){
  if(api->log)api->log("sof_seat","Required EMF APIs are unavailable; native seating is inactive.");
  return false;
 }
 uintptr_t base=(uintptr_t)GetModuleHandleW(NULL);
 /* write_common and current_entity bound the checked RVAs in both profiles. */
 if(!base||base!=b.module_base||b.text_rva>profile->write_common||
    (uint64_t)b.text_rva+b.text_size<=profile->current_entity)return false;
 engine=profile;
 native.current_entity=current_entity;native.reserve=reserve_chair;
 native.set_state=(void(*)(void*,uint8_t))api->resolve("NpcSetState");
 native.set_decision=(void(*)(void*,uint8_t))(base+engine->set_decision);
 current_entity_fn=(CurrentEntity)api->resolve("CurrentEntityId");
 if((uintptr_t)native.set_state!=base+engine->set_state||(uintptr_t)current_entity_fn!=base+engine->current_entity||(uintptr_t)api->resolve("NpcWorker")!=base+engine->worker){
  if(api->log)api->log("sof_seat","EMF resolution disagrees with the checked NpcSetState, CurrentEntityId or NpcWorker address.");
  return false;
 }
 native.set_target=(void(*)(void*,const uint32_t*))(base+engine->set_target);
 availability_fn=(NativeAvailable)(base+engine->availability);
 cache_current_fn=(NativeCacheCurrent)(base+engine->cache_current);
 entity_reference_fn=(EntityReference)(base+engine->entity_reference);
 native.is_available=native_available;
 native.refresh_sit_timer=refresh_sit_timer;
 write_common_fn=(WriteComponent)(base+engine->write_common);
 read_other_fn=(ReadOther)(base+engine->read_other);
 field_write_fn=(FieldWrite)(base+engine->field_write);enqueue_fn=(EnqueueWrite)(base+engine->enqueue);registry_fn=(Registry)(base+engine->registry);
 /* Exact executable hash plus mapped function-byte checks; no blind offsets. */
 const unsigned char leaf[]={0x48,0x8b,0x01,0x48,0x8b,0x40,0x08,0xc3};
 if(memcmp((const void*)registry_fn,leaf,sizeof leaf))return false;
 const unsigned char set_decision[]={0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x30,0x48,0x8b,0xd9,0x0f,0xb6,0xfa};
 if(memcmp((const void*)native.set_decision,set_decision,sizeof set_decision))return false;
 const unsigned char availability[]={0x48,0x89,0x5c,0x24,0x10,0x57,0x48,0x83,0xec,0x30,0x4c,0x8b,0x81,0x98,0x04,0x00,0x00};
 if(memcmp((const void*)availability_fn,availability,sizeof availability))return false;
 const unsigned char cache_prefix[]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x42,0x08,0x48,0xbb,0xff,0xff,0xff,0xff};
 if(memcmp((const void*)cache_current_fn,cache_prefix,sizeof cache_prefix))return false;
 const unsigned char alignment_prefix[]={0x40,0x57,0x48,0x81,0xec,0xb0,0x00,0x00,0x00,0x41,0x80,0x79,0x04,0x00};
 if(memcmp((const void*)(base+engine->alignment),alignment_prefix,sizeof alignment_prefix))return false;
 /* CheckInterrupts passes worker ctx+8 to this bool predicate, then requests
  * state14 when it returns true. Evidence: interrupt-callsites.json. */
 const unsigned char cursor_prefix[]={0x48,0x83,0xec,0x38,0x48,0x8b,0xd1,0x48,0x8d,0x4c,0x24,0x20,0xe8,0x7f,0xfd,0xff,0xff};
 if(memcmp((const void*)(base+engine->cursor_near),cursor_prefix,sizeof cursor_prefix))return false;
 const unsigned char wait_prefix[]={0x48,0x89,0x5c,0x24,0x18,0x57,0x48,0x83,0xec,0x40,0x48,0x8b,0xf9,0x48,0x8b,0x89,0x28,0x03,0x00,0x00};
 if(memcmp((const void*)(base+engine->player_wait),wait_prefix,sizeof wait_prefix))return false;
 g=api;
 if(!g->hook_address("staff_only_fans.cursor_near",(void*)(base+engine->cursor_near),(void*)cursor_near_detour,(void**)&original_cursor_near))return false;
 if(!g->hook_address("staff_only_fans.player_wait",(void*)(base+engine->player_wait),(void*)player_wait_detour,(void**)&original_player_wait))return false;
 if(!g->hook_address("staff_only_fans.alignment_trial",(void*)(base+engine->alignment),(void*)alignment_detour,(void**)&original_alignment))return false;
 if(!g->hook("NpcWorker",(void*)worker_detour,(void**)&original_worker))return false;
 static const char*const events[]={"NpcCommandEvent",0};
 static const char*const home_components[]={"ActiveNpcStateSaved",0};
 EmfProgramDef program={0};program.size=sizeof program;program.name="staff_only_fans_native_summon";program.world_kind=EMF_WORLD_SERVER;program.fn=summon_program;program.events_out=events;
 program.other_read=home_components;program.other_write=home_components;
 if(!g->register_program_def(&program)){g->log("sof_seat","Native summon program unavailable; seat commands remain unarmed.");return false;}
 sof_native_external_prepare();
 g->on_load(loaded,0);g->on_tick(tick,0);
 g->register_command("sof.arm",": enable chair controls in the verified configured Local world",command_arm,0);
 g->register_command("sof.off",": release this experiment's actor and disarm",command_off,0);
 g->register_command("sof.roster.perf",": cumulative roster enumeration timing",command_roster_perf,0);
 g->register_command("sof.status",": chair experiment status",command_status,0);
 g->register_command("sof.select"," <persistent npcId>: select staff resident",command_select,0);
 g->register_command("sof.seat"," <persistent npcId> <chair entity>: explicit native summon and seat",command_seat,0);
 g->register_command("sof.release"," [persistent npcId|all]: release selected or specified resident",command_release,0);
 g->register_command("sof.release-all",": release all owned residents",command_release_all,0);
 g->register_command("sof.list",": list independent chair assignments",command_list,0);
 g->register_command("sof.handoff.inspect"," <persistent npcId>: read native activity, target and chair ownership without changes",command_handoff_inspect,0);
 g->register_command("sof.home.inspect"," <persistent npcId>: read saved home and roaming range without changes",command_home_inspect,0);
 g->register_command("sof.worker.inspect"," <persistent npcId>: read copied before/after worker observations",command_worker_inspect,0);
 g->register_command("sof.worker.begin"," <persistent npcId>: begin a fresh diagnostic range without changing the native task",command_worker_begin,0);
 g->register_command("sof.align.inspect"," <persistent npcId>: copied native arrival-call diagnostics",command_alignment_inspect,0);
 g->log("sof_seat","Living Village 1.1.0 standalone EMF API 49. Controls start paused. F7 seat, F6 release, F8 manager and Festival.");
 return true;
}

