#include "assignment_pool.h"
#include "../recall_range.h"
#include <math.h>
#include <string.h>

void sof_worker_motion_record(SofWorkerMotion*m,const SofWorkerSample*s,uint32_t chair){
 if(!m||!s||!chair||!s->sampled_ms||m->calls==UINT64_MAX||
    (m->calls&&s->sampled_ms<m->last_ms))return;
 if(!m->calls)m->first_ms=s->sampled_ms;
 m->calls++;m->last_ms=s->sampled_ms;
 if(!s->before.observed||!s->after.observed){m->missing_pairs++;return;}
 if(s->before.state!=9||s->after.state!=9||s->before.target!=chair||s->after.target!=chair){m->off_seat_pairs++;return;}
 m->seated_pairs++;
 const SofWorkerSnapshot*points[2]={&s->before,&s->after};
 for(unsigned p=0;p<2;p++){
  if(!m->has_position){memcpy(m->minimum,points[p]->position,sizeof m->minimum);memcpy(m->maximum,points[p]->position,sizeof m->maximum);m->has_position=true;}
  bool changed=false;
  for(unsigned axis=0;axis<3;axis++){
   int64_t value=points[p]->position[axis];
   if(value<m->minimum[axis]){m->minimum[axis]=value;changed=true;}
   if(value>m->maximum[axis]){m->maximum[axis]=value;changed=true;}
  }
  if(changed&&!m->has_excursion){m->first_excursion=*s;m->has_excursion=true;}
 }
}

bool sof_pool_world_bound(const SofAssignmentPool*p){return p&&p->session&&p->slot>0&&p->slot<=255&&p->slot==p->bound_slot;}
void sof_pool_reset(SofAssignmentPool*p,uint32_t session,uint16_t slot,uint16_t bound_slot,bool armed){
 memset(p,0,sizeof *p);p->session=session;p->slot=slot;p->bound_slot=bound_slot;p->armed=armed&&sof_pool_world_bound(p);
}
bool sof_pool_allowed(const SofAssignmentPool*p){return sof_pool_world_bound(p)&&p->armed;}
bool sof_assignment_live(const SofAssignment*a){return a&&a->used&&a->status>=SOF_STATUS_QUEUED&&a->status<=SOF_STATUS_RELEASE_PENDING;}
SofAssignment* sof_pool_find(SofAssignmentPool*p,uint32_t npc){
 if(!p||!npc)return 0;for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++)if(p->items[i].used&&p->items[i].npc_id==npc)return &p->items[i];return 0;
}
SofAssignment* sof_pool_actor(SofAssignmentPool*p,uint32_t entity,uint32_t identity){
 if(!sof_pool_world_bound(p)||!entity||!identity)return 0;
 SofAssignment*a=sof_pool_find(p,identity);
 return a&&sof_assignment_live(a)&&a->session==p->session&&a->request.npc==entity&&(p->armed||a->action==SOF_ACTION_RELEASE)?a:0;
}
enum SofPoolResult sof_pool_request(SofAssignmentPool*p,uint32_t npc,uint32_t chair,uint64_t now){
 return sof_pool_request_tagged(p,npc,chair,now,0,0);
}
enum SofPoolResult sof_pool_request_tagged(SofAssignmentPool*p,uint32_t npc,uint32_t chair,uint64_t now,uint64_t origin_tag,unsigned recall_metres){
 if(!sof_pool_allowed(p))return SOF_POOL_GUARD;
 if(!npc||!chair||(recall_metres&&!sof_recall_range_valid(recall_metres)))return SOF_POOL_INVALID;
 SofAssignment*a=sof_pool_find(p,npc),*free_entry=0;
 if(a&&sof_assignment_live(a))return a->request.chair==chair&&a->status!=SOF_STATUS_RELEASE_PENDING?SOF_POOL_OK:SOF_POOL_NPC_BUSY;
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){
  SofAssignment*b=&p->items[i];
  if(sof_assignment_live(b)&&b->request.chair==chair)return SOF_POOL_CHAIR_BUSY;
  if(!free_entry&&(!b->used||!sof_assignment_live(b)))free_entry=b;
 }
 if(!a)a=free_entry;if(!a)return SOF_POOL_FULL;
 memset(a,0,sizeof *a);a->used=true;a->npc_id=npc;a->session=p->session;a->origin_tag=origin_tag;a->recall_metres=recall_metres;a->kind=SOF_KIND_SEAT;a->status=SOF_STATUS_QUEUED;
 a->created_ms=a->since_ms=a->last_seen_ms=now;a->deadline_ms=now+6000;a->result=a->last_result=-1;a->trace_state=255;a->diagnostic.player_distance=NAN;
 a->sleep_hour=a->wake_hour=NAN;a->request.session=p->session;a->request.npc_id=npc;a->request.chair=chair;
 return SOF_POOL_OK;
}
void sof_pool_finish(SofAssignment*a,unsigned status){
 if(!a)return;a->gathering_member=false;a->status=status;a->action=SOF_ACTION_NONE;a->deadline_ms=0;a->former_cleanup_pending=false;a->former_cleanup_external=false;a->former_cleanup_deadline_ms=0;a->current_seat_release=false;a->current_seat_release_deadline_ms=0;
}
void sof_pool_release(SofAssignmentPool*p,uint32_t npc,bool bedtime){
 SofAssignment*a=sof_pool_find(p,npc);if(!sof_assignment_live(a))return;
 if(a->status!=SOF_STATUS_RELEASE_PENDING)a->release_trigger=bedtime?SOF_RELEASE_TRIGGER_BEDTIME:SOF_RELEASE_TRIGGER_REQUESTED;
 a->former_cleanup_pending=false;a->former_cleanup_external=false;a->former_cleanup_deadline_ms=0;
 a->current_seat_release=false;a->current_seat_release_deadline_ms=0;
 a->gathering_member=false;
 a->bedtime_release=bedtime;
 if(a->request.npc&&(a->status==SOF_STATUS_HOLDING||a->status==SOF_STATUS_SEAT_PENDING||a->status==SOF_STATUS_RELEASE_PENDING)){
  a->status=SOF_STATUS_RELEASE_PENDING;a->action=SOF_ACTION_RELEASE;
 }else sof_pool_finish(a,bedtime?SOF_STATUS_BEDTIME:SOF_STATUS_RELEASED);
}
void sof_pool_release_all(SofAssignmentPool*p){if(p)for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++)if(sof_assignment_live(&p->items[i]))sof_pool_release(p,p->items[i].npc_id,false);}
bool sof_pool_bind(SofAssignmentPool*p,SofAssignment*a,uint32_t entity,uint32_t identity,uint64_t now){
 if(!sof_pool_world_bound(p)||!a||a->session!=p->session||!sof_assignment_live(a)||!entity||identity!=a->npc_id||(!p->armed&&a->action!=SOF_ACTION_RELEASE))return false;
 /* A changed entity after binding is reuse/despawn, never a reason to control a replacement. */
 if(a->request.npc&&a->request.npc!=entity){sof_pool_finish(a,SOF_STATUS_STALE);return false;}
 a->request.npc=entity;a->last_seen_ms=now;return true;
}
bool sof_assignment_at_bedtime(const SofAssignmentPool*p,const SofAssignment*a,double hour,double sleep,double wake){
 if(!sof_sleep_window(hour,sleep,wake))return false;
 bool valid=hour>=0&&hour<24&&sleep>=0&&sleep<24&&wake>=0&&wake<24&&sleep!=wake;
 return !(valid&&p->armed&&p->ignore_gathering_bedtime&&a&&a->gathering_member&&a->session==p->session&&
          a->status>=SOF_STATUS_QUEUED&&a->status<=SOF_STATUS_HOLDING);
}
void sof_pool_observe(SofAssignmentPool*p,SofAssignment*a,uint32_t entity,uint32_t identity,uint64_t now,
                     bool valid,uint32_t target,uint8_t state,double sleep,double wake,double hour){
 if(!p||!a||!sof_assignment_live(a))return;
 if(!sof_pool_world_bound(p)||a->session!=p->session){sof_pool_finish(a,SOF_STATUS_STALE);return;}
 if(entity&&identity!=a->npc_id){sof_pool_finish(a,SOF_STATUS_STALE);return;}
 if(!entity){if(now<a->last_seen_ms||now-a->last_seen_ms>2000)sof_pool_finish(a,SOF_STATUS_STALE);return;}
 if(!sof_pool_bind(p,a,entity,identity,now))return;
 a->sleep_hour=sleep;a->wake_hour=wake;a->native_state=state;
 if(a->status!=SOF_STATUS_HOLDING)return;
 if(sof_assignment_at_bedtime(p,a,hour,sleep,wake)){sof_pool_release(p,a->npc_id,true);return;}
 if(!valid||target!=a->request.chair||(state!=6&&state!=9&&state!=17)){
  sof_pool_release(p,a->npc_id,false);
  a->release_trigger=!valid?SOF_RELEASE_TRIGGER_UNAVAILABLE:target!=a->request.chair?SOF_RELEASE_TRIGGER_TARGET:SOF_RELEASE_TRIGGER_STATE;
 }
}
void sof_pool_expire(SofAssignmentPool*p,uint64_t now){
 if(!p)return;
 for(size_t i=0;i<SOF_MAX_ASSIGNMENTS;i++){
  SofAssignment*a=&p->items[i];if(!sof_assignment_live(a))continue;
  if(!sof_pool_world_bound(p)||a->session!=p->session){sof_pool_finish(a,SOF_STATUS_STALE);continue;}
  if(a->current_seat_release&&a->status==SOF_STATUS_RELEASE_PENDING&&
     (!a->current_seat_release_deadline_ms||now<a->created_ms||now>=a->current_seat_release_deadline_ms)){
   a->result=SOF_STALE;a->failure_reason=SOF_REASON_RELEASE_TIMEOUT;sof_pool_finish(a,SOF_STATUS_FAILED);continue;
  }
  if(a->status<=SOF_STATUS_SUMMONED&&(now<a->created_ms||(a->deadline_ms&&now>a->deadline_ms))){a->result=SOF_STALE;a->failure_reason=SOF_REASON_SUMMON_TIMEOUT;sof_pool_finish(a,SOF_STATUS_FAILED);}
  if(a->status==SOF_STATUS_SEAT_PENDING&&(now<a->request.posted_ms||now-a->request.posted_ms>250)){a->result=SOF_STALE;a->failure_reason=SOF_REASON_REQUEST_STALE;sof_pool_finish(a,SOF_STATUS_FAILED);}
 }
}
const char* sof_status_name(unsigned s){
 static const char*const names[]={"empty","queued","summon-pending","summoned","seat-pending","holding","release-pending","released","bedtime","failed","stale"};
 return s<sizeof names/sizeof names[0]?names[s]:"unknown";
}
const char* sof_release_trigger_name(unsigned trigger){
 static const char*const names[]={"none","requested","bedtime","target-changed","state-changed","target-unavailable","chair-owner-changed"};
 return trigger<sizeof names/sizeof names[0]?names[trigger]:"unknown";
}
