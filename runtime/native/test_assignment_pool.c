#include "assignment_pool.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static SofAssignment* holding(SofAssignmentPool*p,uint32_t npc,uint32_t entity,uint32_t chair,uint64_t now){
 CHECK(sof_pool_request(p,npc,chair,now)==SOF_POOL_OK);SofAssignment*a=sof_pool_find(p,npc);CHECK(a!=0);CHECK(sof_pool_bind(p,a,entity,npc,now));a->status=SOF_STATUS_HOLDING;a->since_ms=now;return a;
}
static void test_worker_motion(void){
 SofWorkerMotion m={0};SofWorkerSample s={.sampled_ms=100};
 s.before.observed=s.after.observed=true;s.before.state=s.after.state=9;s.before.target=s.after.target=201;
 s.before.position[1]=s.after.position[1]=INT64_MAX-1;
 const SofWorkerSample original=s;
 sof_worker_motion_record(&m,&s,201);CHECK(m.calls==1&&m.seated_pairs==1&&m.minimum[1]==INT64_MAX-1&&!m.has_excursion);
 /* A one-bit excursion returns before inspection; retain it without double
  * rounding through floating point or losing it to the newer stable sample. */
 s.sampled_ms=101;s.after.position[1]=INT64_MAX;sof_worker_motion_record(&m,&s,201);
 CHECK(m.has_excursion&&m.first_excursion.sampled_ms==101&&m.maximum[1]==INT64_MAX);
 s=original;s.sampled_ms=102;sof_worker_motion_record(&m,&s,201);
 CHECK(m.calls==3&&m.seated_pairs==3&&m.first_excursion.after.position[1]==INT64_MAX&&m.minimum[1]==INT64_MAX-1);
 CHECK(!memcmp(&original.before,&s.before,sizeof s.before));
 /* Native departure and missing data are counted but cannot manufacture a
  * range for sitting, even if their position values are very different. */
 s.sampled_ms=103;s.after.state=7;s.after.position[1]=INT64_MIN;sof_worker_motion_record(&m,&s,201);
 CHECK(m.off_seat_pairs==1&&m.minimum[1]==INT64_MAX-1);
 s.sampled_ms=104;s.after.observed=false;sof_worker_motion_record(&m,&s,201);
 CHECK(m.missing_pairs==1&&m.calls==5&&m.first_ms==100&&m.last_ms==104);
 const SofWorkerMotion retained=m;
 s.sampled_ms=99;sof_worker_motion_record(&m,&s,201);CHECK(!memcmp(&m,&retained,sizeof m));
 s.sampled_ms=105;sof_worker_motion_record(&m,&s,0);CHECK(!memcmp(&m,&retained,sizeof m));
 SofWorkerMotion other={0};s=original;s.before.target=s.after.target=202;sof_worker_motion_record(&other,&s,201);
 CHECK(other.calls==1&&other.off_seat_pairs==1&&!other.has_position&&!other.has_excursion);
 /* Equal millisecond timestamps can represent separate worker calls. */
 s=original;sof_worker_motion_record(&other,&s,201);sof_worker_motion_record(&other,&s,201);
 CHECK(other.calls==3&&other.seated_pairs==2&&!other.has_excursion);
 SofAssignmentPool p;sof_pool_reset(&p,7,8,8,true);SofAssignment*a=holding(&p,101,1001,201,1000);
 a->worker_motion=m;sof_pool_finish(a,SOF_STATUS_RELEASED);CHECK(a->worker_motion.has_excursion);
 CHECK(sof_pool_request(&p,101,201,1001)==SOF_POOL_OK);CHECK(!a->worker_motion.calls&&!a->worker_motion.has_excursion);
 a->worker_motion=m;sof_pool_reset(&p,8,8,8,true);CHECK(!p.items[0].worker_motion.calls);
}
int main(void){
 test_worker_motion();
 SofAssignmentPool p;sof_pool_reset(&p,7,8,8,true);CHECK(sof_pool_allowed(&p));
 SofAssignment*a=holding(&p,101,1001,201,1000),*b=holding(&p,102,1002,202,1000);
 CHECK(a!=b);CHECK(sof_pool_request(&p,103,201,1000)==SOF_POOL_CHAIR_BUSY);
 CHECK(sof_pool_request(&p,101,203,1000)==SOF_POOL_NPC_BUSY);CHECK(sof_pool_request(&p,101,201,1000)==SOF_POOL_OK);
 CHECK(sof_pool_actor(&p,1001,101)==a);CHECK(!sof_pool_actor(&p,1001,102));CHECK(!sof_pool_actor(&p,1002,101));
 sof_pool_release(&p,101,false);CHECK(a->status==SOF_STATUS_RELEASE_PENDING&&a->action==SOF_ACTION_RELEASE);
 CHECK(b->status==SOF_STATUS_HOLDING&&b->action==0);CHECK(sof_pool_request(&p,103,201,1000)==SOF_POOL_CHAIR_BUSY);
 CHECK(sof_pool_request(&p,101,201,1000)==SOF_POOL_NPC_BUSY);
 sof_pool_finish(a,SOF_STATUS_RELEASED);CHECK(!sof_assignment_live(a));CHECK(sof_pool_request(&p,103,201,1000)==SOF_POOL_OK);
 CHECK(b->status==SOF_STATUS_HOLDING);sof_pool_release_all(&p);CHECK(b->action==SOF_ACTION_RELEASE);
 SofAssignment*c=sof_pool_find(&p,103);CHECK(c->status==SOF_STATUS_RELEASED&&c->request.npc==0);
 sof_pool_reset(&p,8,8,8,true);a=holding(&p,101,1001,201,1000);b=holding(&p,102,1002,202,1000);
 sof_pool_observe(&p,a,1001,101,1001,true,201,9,21,6,22);
 sof_pool_observe(&p,b,1002,102,1001,true,202,9,23,7,22);
 CHECK(a->status==SOF_STATUS_RELEASE_PENDING&&a->bedtime_release);CHECK(b->status==SOF_STATUS_HOLDING);
 sof_pool_observe(&p,b,1002,102,1002,true,202,9,23,7,23);CHECK(b->status==SOF_STATUS_RELEASE_PENDING&&b->bedtime_release);
 sof_pool_reset(&p,9,8,8,true);a=holding(&p,101,1001,201,1000);
 sof_pool_observe(&p,a,1001,999,1010,true,201,9,23,7,12);CHECK(a->status==SOF_STATUS_STALE);CHECK(!sof_pool_actor(&p,1001,999));
 a=holding(&p,101,1001,201,1100);CHECK(!sof_pool_bind(&p,a,1009,101,1101));CHECK(a->status==SOF_STATUS_STALE);
 a=holding(&p,101,1001,201,1200);sof_pool_observe(&p,a,0,0,3200,false,0,0,NAN,NAN,12);CHECK(a->status==SOF_STATUS_HOLDING);
 sof_pool_observe(&p,a,0,0,3201,false,0,0,NAN,NAN,12);CHECK(a->status==SOF_STATUS_STALE);
 a=holding(&p,101,1001,201,4000);sof_pool_observe(&p,a,1001,101,4001,false,0,9,23,7,12);CHECK(a->action==SOF_ACTION_RELEASE);
 sof_pool_reset(&p,10,8,8,true);a=holding(&p,101,1001,201,1000);p.session=11;sof_pool_expire(&p,1001);CHECK(a->status==SOF_STATUS_STALE);CHECK(!sof_pool_actor(&p,1001,101));
 const uint16_t badslots[]={0,3,9,10,0x108,0x109};
 for(size_t i=0;i<sizeof badslots/sizeof badslots[0];i++){sof_pool_reset(&p,1,badslots[i],8,true);CHECK(!sof_pool_allowed(&p));CHECK(sof_pool_request(&p,1,2,0)==SOF_POOL_GUARD);}
 sof_pool_reset(&p,0,8,8,true);CHECK(sof_pool_request(&p,1,2,0)==SOF_POOL_GUARD);
 sof_pool_reset(&p,1,8,8,false);CHECK(sof_pool_request(&p,1,2,0)==SOF_POOL_GUARD);
 sof_pool_reset(&p,1,8,8,true);CHECK(sof_pool_request(&p,0,2,0)==SOF_POOL_INVALID);CHECK(sof_pool_request(&p,1,0,0)==SOF_POOL_INVALID);
 for(uint32_t i=0;i<SOF_MAX_ASSIGNMENTS;i++)CHECK(sof_pool_request(&p,100+i,1000+i,1000)==SOF_POOL_OK);
 CHECK(sof_pool_request(&p,999,9999,1000)==SOF_POOL_FULL);
 sof_pool_release(&p,125,false);CHECK(sof_pool_request(&p,999,9999,1000)==SOF_POOL_OK);CHECK(sof_pool_find(&p,124)->request.chair==1024);
 sof_pool_reset(&p,1,8,8,true);CHECK(sof_pool_request(&p,1,2,1000)==SOF_POOL_OK);a=sof_pool_find(&p,1);sof_pool_expire(&p,7001);CHECK(a->status==SOF_STATUS_FAILED);
 CHECK(sof_pool_request(&p,1,2,1000)==SOF_POOL_OK);a->status=SOF_STATUS_SEAT_PENDING;a->request.posted_ms=1000;a->action=SOF_ACTION_SEAT;sof_pool_expire(&p,1251);CHECK(a->status==SOF_STATUS_FAILED&&a->action==0&&a->result==SOF_STALE);
 CHECK(sof_pool_request(&p,1,2,2000)==SOF_POOL_OK);sof_pool_expire(&p,1999);CHECK(a->status==SOF_STATUS_FAILED);
 a=holding(&p,101,1001,201,3000);p.armed=false;sof_pool_release(&p,101,false);CHECK(sof_pool_actor(&p,1001,101)==a);CHECK(sof_pool_bind(&p,a,1001,101,3001));
 CHECK(!sof_pool_actor(&p,1001,102));CHECK(sof_pool_request(&p,105,205,3000)==SOF_POOL_GUARD);
 sof_pool_reset(&p,2,8,8,true);a=holding(&p,101,1001,201,1000);sof_pool_observe(&p,a,1001,101,1001,true,201,9,23,7,NAN);CHECK(a->bedtime_release);
 CHECK(sof_sleep_window(2,22,6));CHECK(!sof_sleep_window(12,22,6));CHECK(sof_sleep_window(13,12,14));CHECK(!sof_sleep_window(15,12,14));
 CHECK(sof_sleep_window(12,6,6));CHECK(sof_sleep_window(12,24,6));CHECK(sof_sleep_window(12,22,24));CHECK(sof_sleep_window(12,NAN,6));
 CHECK(sof_sleep_window(12,22,NAN));CHECK(sof_sleep_window(12,-1,6));CHECK(sof_sleep_window(12,22,-1));CHECK(sof_sleep_window(24,22,6));
 sof_pool_reset(&p,3,8,8,true);CHECK(sof_pool_request_tagged(&p,101,201,1000,123,30)==SOF_POOL_INVALID);
 CHECK(sof_pool_request_tagged(&p,101,201,1000,123,25)==SOF_POOL_OK);a=sof_pool_find(&p,101);CHECK(a->origin_tag==123&&a->recall_metres==25);
 CHECK(sof_pool_request_tagged(&p,101,201,1001,999,50)==SOF_POOL_OK);CHECK(a->origin_tag==123&&a->recall_metres==25);CHECK(sof_pool_request(&p,101,201,1002)==SOF_POOL_OK);CHECK(a->origin_tag==123);
 sof_pool_release(&p,101,false);CHECK(sof_pool_request_tagged(&p,101,201,1003,999,50)==SOF_POOL_OK);CHECK(a->origin_tag==999&&a->recall_metres==50);
 sof_pool_release(&p,101,false);CHECK(sof_pool_request(&p,101,201,1004)==SOF_POOL_OK);CHECK(a->origin_tag==0);
 CHECK(sof_pool_bind(&p,a,1001,101,1004));a->status=SOF_STATUS_HOLDING;sof_pool_release(&p,101,false);CHECK(sof_pool_request_tagged(&p,101,201,1005,123,25)==SOF_POOL_NPC_BUSY);CHECK(a->origin_tag==0);
 sof_pool_reset(&p,4,9,9,true);CHECK(sof_pool_allowed(&p));a=holding(&p,101,1001,201,1000);
 CHECK(sof_pool_actor(&p,1001,101)==a);p.armed=false;sof_pool_release_all(&p);CHECK(sof_pool_actor(&p,1001,101)==a);
 sof_pool_reset(&p,4,9,0,true);CHECK(!sof_pool_allowed(&p));CHECK(sof_pool_request(&p,1,2,1000)==SOF_POOL_GUARD);
 sof_pool_reset(&p,4,0x109,0x109,true);CHECK(!sof_pool_allowed(&p));CHECK(sof_pool_request(&p,1,2,1000)==SOF_POOL_GUARD);
 sof_pool_reset(&p,5,8,8,true);a=holding(&p,101,1001,201,1000);
 sof_pool_observe(&p,a,1001,101,1001,true,202,9,23,7,12);
 CHECK(a->status==SOF_STATUS_RELEASE_PENDING&&a->release_trigger==SOF_RELEASE_TRIGGER_TARGET);
 sof_pool_release(&p,101,false);CHECK(a->release_trigger==SOF_RELEASE_TRIGGER_TARGET);
 sof_pool_reset(&p,5,8,8,true);a=holding(&p,101,1001,201,1100);sof_pool_observe(&p,a,1001,101,1101,true,201,3,23,7,12);CHECK(a->release_trigger==SOF_RELEASE_TRIGGER_STATE);
 sof_pool_reset(&p,5,8,8,true);a=holding(&p,101,1001,201,1200);sof_pool_observe(&p,a,1001,101,1201,false,201,9,23,7,12);CHECK(a->release_trigger==SOF_RELEASE_TRIGGER_UNAVAILABLE);
 sof_pool_reset(&p,5,8,8,true);a=holding(&p,101,1001,201,1300);sof_pool_release(&p,101,true);CHECK(a->release_trigger==SOF_RELEASE_TRIGGER_BEDTIME);
 sof_pool_reset(&p,5,8,8,true);a=holding(&p,101,1001,201,1400);sof_pool_release(&p,101,false);CHECK(a->release_trigger==SOF_RELEASE_TRIGGER_REQUESTED);
 printf("%u assignment-pool checks passed. No game process used.\n",checks);return 0;
}
