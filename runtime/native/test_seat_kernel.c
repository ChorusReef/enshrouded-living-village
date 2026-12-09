#include "seat_kernel.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint8_t ctx[0x900],state[136],common[1688],identity[456],saved_canary[48];
static int64_t transform[7];static int calls[8],count;static bool can_reserve=true,native_available=true;
static uint32_t current(void *p){assert(p==ctx);return 42;}
static bool reserve(void *p,uint32_t npc,uint32_t chair){assert(p==ctx&&npc==42&&chair==77);calls[count++]=100;return can_reserve;}
static void target(void *p,const uint32_t *id){assert(p==ctx&&*id==77);calls[count++]=200;memcpy(common+0x40,id,4);}
static void decision(void *p,uint8_t d){assert(p==ctx);calls[count++]=300+d;}
static void transition(void *p,uint8_t s){assert(p==ctx);calls[count++]=400+s;state[0]=s;}
static bool available(void*p,const uint32_t*chair){assert(p==ctx&&*chair==77);return native_available;}
static void refresh(void*p){assert(p==ctx);calls[count++]=500;}
static const SofNative native={current,reserve,target,decision,transition,available,refresh};
static void ptr(size_t offset,void *value){memcpy(ctx+offset,&value,sizeof value);}
static SofSeatRequest fresh(void){
 memset(ctx,0,sizeof ctx);memset(state,0,sizeof state);memset(common,0,sizeof common);memset(identity,0,sizeof identity);memset(transform,0,sizeof transform);memset(saved_canary,0xa5,sizeof saved_canary);
 ptr(0x1b0,state);ptr(0x300,common);ptr(0x450,identity);ptr(0x168,transform);ptr(0x1e0,saved_canary);
 state[0]=3;uint32_t id=1234;memcpy(identity,&id,4);count=0;can_reserve=true;native_available=true;
 return (SofSeatRequest){.session=8,.npc=42,.npc_id=1234,.chair=77,.posted_ms=1000,.chair_position={0,0,8},.seating=true,.available=true,.valid_offsets=1};
}
static int test_availability_trace(void){
 int tests=0;SofAvailabilityTrace t={.actor=42,.called=true};
 t.before=(SofAvailabilitySnapshot){.observed=true,.template_present=true,.template_enabled=1,.dynamic_present=true,.available=1,.cache_current=true};t.after=t.before;
 assert(sof_availability_reason(&t)==SOF_AVAIL_EMPTY_CURRENT_CACHE);tests++;
 t.after.owner=99;assert(sof_availability_reason(&t)==SOF_AVAIL_CHANGED);tests++;t.after=t.before;
 t.before.owner=t.after.owner=99;assert(sof_availability_reason(&t)==SOF_AVAIL_FOREIGN_OWNER);tests++;
 t.before.owner=t.after.owner=42;assert(sof_availability_reason(&t)==SOF_AVAIL_EMPTY_CURRENT_CACHE);tests++;
 t.before.owner=t.after.owner=0;t.before.cache_current=t.after.cache_current=false;
 assert(sof_availability_reason(&t)==SOF_AVAIL_UNEXPLAINED);tests++;
 t.before.available=t.after.available=0;assert(sof_availability_reason(&t)==SOF_AVAIL_UNAVAILABLE);tests++;
 t.before.dynamic_present=t.after.dynamic_present=false;assert(sof_availability_reason(&t)==SOF_AVAIL_DYNAMIC_MISSING);tests++;
 t.before.template_enabled=t.after.template_enabled=0;assert(sof_availability_reason(&t)==SOF_AVAIL_TEMPLATE_DISABLED);tests++;
 t.after.observed=false;assert(sof_availability_reason(&t)==SOF_AVAIL_UNOBSERVED);tests++;
 t.accepted=true;assert(sof_availability_reason(&t)==SOF_AVAIL_ACCEPTED);tests++;
 t.called=false;assert(sof_availability_reason(&t)==SOF_AVAIL_UNOBSERVED);tests++;
 return tests;
}
int main(void){
 int tests=test_availability_trace();SofSeatRequest r=fresh();
 float trial=0;
 assert(sof_alignment_trial_tolerance((SofPoint){0,.100341796875,0},(SofPoint){0,0,0},.1f,&trial)&&trial==.15f);tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){0,.09,0},(SofPoint){0,0,0},.1f,&trial)&&trial==0);tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){0,.151,0},(SofPoint){0,0,0},.1f,&trial));tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){.03,.11,0},(SofPoint){0,0,0},.1f,&trial));tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){0,.11,0},(SofPoint){0,0,0},.2f,&trial));tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){NAN,.11,0},(SofPoint){0,0,0},.1f,&trial));tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){0,.11,0},(SofPoint){0,INFINITY,0},.1f,&trial));tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){0,.11,0},(SofPoint){0,0,0},NAN,&trial));tests++;
 assert(!sof_alignment_trial_tolerance((SofPoint){0,.11,0},(SofPoint){0,0,0},.1f,NULL));tests++;
 assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_OK);
 assert(count==4&&calls[0]==100&&calls[1]==200&&calls[2]==302&&calls[3]==406);
 for(size_t i=0;i<sizeof saved_canary;i++)assert(saved_canary[i]==0xa5);tests++;
 r=fresh();assert(sof_begin_seat(ctx,&r,9,1000,&native)==SOF_WRONG_SESSION&&count==0);tests++;
 r=fresh();assert(sof_begin_seat(ctx,&r,8,1251,&native)==SOF_STALE&&count==0);tests++;
 r=fresh();assert(sof_begin_seat(ctx,&r,8,999,&native)==SOF_STALE&&count==0);tests++;
 for(uint8_t s=0;s<18;s++){if(s==3||s==7||s==13)continue;r=fresh();state[0]=s;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_BUSY&&count==0);tests++;}
 r=fresh();r.chair_position.z=10.01;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_OUT_OF_RANGE&&count==0);tests++;
 r=fresh();r.owner=99;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_INVALID&&count==0);tests++;
 r=fresh();r.available=false;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_INVALID&&count==0);tests++;
 r=fresh();r.valid_offsets=0;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_OK&&count==4);tests++;
 r=fresh();r.valid_offsets=0;native_available=false;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_NATIVE_UNAVAILABLE&&count==0);tests++;
 r=fresh();native_available=false;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_NATIVE_UNAVAILABLE&&count==0);tests++;
 r=fresh();r.seating=false;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_INVALID&&count==0);tests++;
 r=fresh();r.chair_position.x=NAN;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_INVALID&&count==0);tests++;
 r=fresh();r.npc_id=999;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_INVALID&&count==0);tests++;
 r=fresh();ptr(0x1b0,0);assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_INVALID&&count==0);tests++;
 r=fresh();can_reserve=false;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_RESERVE_FAILED&&count==1);tests++;
 r=fresh();state[0]=9;uint32_t chair=77;memcpy(common+0x40,&chair,4);assert(sof_release_seat(ctx,&r,8,&native)&&count==1&&calls[0]==417);tests++;
 r=fresh();state[0]=9;chair=78;memcpy(common+0x40,&chair,4);assert(!sof_release_seat(ctx,&r,8,&native)&&count==0);tests++;
 SofReleaseTrace trace;
 r=fresh();state[0]=9;chair=77;memcpy(common+0x40,&chair,4);
 assert(sof_release_seat_traced(ctx,&r,8,&native,&trace)&&trace.observed&&trace.state==9&&trace.target==77&&trace.reason==SOF_RELEASE_FINISH_TASK&&state[0]==17&&count==1);tests++;
 r=fresh();state[0]=9;chair=78;memcpy(common+0x40,&chair,4);
 assert(!sof_release_seat_traced(ctx,&r,8,&native,&trace)&&trace.observed&&trace.state==9&&trace.target==78&&trace.reason==SOF_RELEASE_OTHER_TARGET&&state[0]==9&&count==0);tests++;
 r=fresh();chair=77;memcpy(common+0x40,&chair,4);
 assert(!sof_release_seat_traced(ctx,&r,8,&native,&trace)&&trace.observed&&trace.state==3&&trace.target==77&&trace.reason==SOF_RELEASE_OTHER_ACTIVITY&&count==0);tests++;
 r=fresh();assert(!sof_release_seat_traced(ctx,&r,9,&native,&trace)&&!trace.observed&&trace.state==255&&trace.reason==SOF_RELEASE_SESSION_CHANGED&&count==0);tests++;
 r=fresh();r.npc=43;assert(!sof_release_seat_traced(ctx,&r,8,&native,&trace)&&!trace.observed&&trace.reason==SOF_RELEASE_ACTOR_CHANGED&&count==0);tests++;
 r=fresh();ptr(0x300,0);assert(!sof_release_seat_traced(ctx,&r,8,&native,&trace)&&!trace.observed&&trace.reason==SOF_RELEASE_COMPONENT_MISSING&&count==0);tests++;
 r=fresh();r.npc_id=999;assert(!sof_release_seat_traced(ctx,&r,8,&native,&trace)&&!trace.observed&&trace.reason==SOF_RELEASE_IDENTITY_CHANGED&&count==0);tests++;
 assert(!sof_release_seat_traced(NULL,&r,8,&native,&trace)&&!trace.observed&&trace.reason==SOF_RELEASE_INVALID_CONTEXT);tests++;
 r=fresh();r.direct_sit=true;state[0]=14;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_OK&&calls[3]==409);tests++;
 r=fresh();r.direct_sit=true;state[0]=8;assert(sof_begin_seat(ctx,&r,8,1000,&native)==SOF_BUSY&&count==0);tests++;
 r=fresh();state[0]=9;chair=77;memcpy(common+0x40,&chair,4);assert(sof_hold_seat(ctx,&r,8,false,&native)&&count==1&&calls[0]==500);tests++;
 r=fresh();state[0]=9;chair=77;memcpy(common+0x40,&chair,4);assert(!sof_hold_seat(ctx,&r,8,true,&native)&&count==0);tests++;
 r=fresh();state[0]=9;chair=78;memcpy(common+0x40,&chair,4);assert(!sof_hold_seat(ctx,&r,8,false,&native)&&count==0);tests++;
 r=fresh();state[0]=8;chair=77;memcpy(common+0x40,&chair,4);assert(!sof_hold_seat(ctx,&r,8,false,&native)&&count==0);tests++;
 r=fresh();state[0]=9;chair=77;memcpy(common+0x40,&chair,4);assert(!sof_hold_seat(ctx,&r,9,false,&native)&&count==0);tests++;
 assert(!sof_sleep_window(12,22,6));tests++;
 assert(sof_sleep_window(22,22,6));tests++;
 assert(sof_sleep_window(1,22,6));tests++;
 assert(!sof_sleep_window(6,22,6));tests++;
 assert(sof_sleep_window(14,13,17));tests++;
 assert(!sof_sleep_window(18,13,17));tests++;
 assert(sof_sleep_window(NAN,22,6));tests++;
 assert(sof_sleep_window(12,NAN,6));tests++;
 r=fresh();state[0]=9;chair=77;memcpy(common+0x40,&chair,4);
 assert(sof_cursor_override(ctx,&r,8,8,8,true,&native));tests++;
 assert(!sof_cursor_override(ctx,&r,8,9,8,true,&native));tests++;
 assert(!sof_cursor_override(ctx,&r,8,10,8,true,&native));tests++;
 assert(!sof_cursor_override(ctx,&r,8,0x108,8,true,&native));tests++;
 assert(sof_cursor_override(ctx,&r,8,9,9,true,&native));tests++;
 assert(!sof_cursor_override(ctx,&r,8,9,0,true,&native));tests++;
 assert(!sof_cursor_override(ctx,&r,8,0x109,0x109,true,&native));tests++;
 assert(!sof_cursor_override(ctx,&r,8,8,8,false,&native));tests++;
 assert(!sof_cursor_override(ctx,&r,9,8,8,true,&native));tests++;
 r.npc=43;assert(!sof_cursor_override(ctx,&r,8,8,8,true,&native));tests++;r.npc=42;
 r.npc_id=999;assert(!sof_cursor_override(ctx,&r,8,8,8,true,&native));tests++;r.npc_id=1234;
 chair=78;memcpy(common+0x40,&chair,4);assert(!sof_cursor_override(ctx,&r,8,8,8,true,&native));tests++;chair=77;memcpy(common+0x40,&chair,4);
 for(uint8_t s=0;s<18;s++){state[0]=s;if(s==6||s==9)assert(sof_cursor_override(ctx,&r,8,8,8,true,&native));else assert(!sof_cursor_override(ctx,&r,8,8,8,true,&native));tests++;}
 float radius=-1;SofPoint zero={0,0,0};
 assert(!sof_seat_leash_radius((SofPoint){4,0,0},zero,5,2,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius((SofPoint){6,0,0},zero,5,2,&radius)&&radius==0);tests++;
 assert(sof_seat_leash_radius((SofPoint){110,0,0},zero,5,2,&radius)&&radius>=112);tests++;
 assert(sof_seat_leash_radius((SofPoint){0,110,0},zero,5,2,&radius)&&radius>=112);tests++;
 assert(sof_seat_leash_radius((SofPoint){0,0,110},zero,5,2,&radius)&&radius>=112);tests++;
 assert(!sof_seat_leash_radius((SofPoint){110,0,0},zero,200,2,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius((SofPoint){110,0,0},zero,2,200,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius((SofPoint){INFINITY,0,0},zero,2,5,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius(zero,(SofPoint){0,NAN,0},2,5,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius(zero,zero,NAN,5,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius(zero,zero,2,INFINITY,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius(zero,zero,-1,5,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius((SofPoint){2000000,0,0},zero,2,5,&radius)&&radius==0);tests++;
 assert(!sof_seat_leash_radius(zero,zero,2,5,NULL));tests++;
 printf("%d kernel checks passed. Native engine seating remains untested.\n",tests);return 0;
}
