/* Real native adapter included with fake native functions. No running game. */
#include "staff_runtime.c"
#include <assert.h>
#include <stdarg.h>
typedef struct {uint32_t entity;} FakeProgram;
static uint8_t actors[3][0x900],states[3][136],commons[3][1688],identities[3][456],transforms[3][56];
static uint8_t saved_homes[3][48];
static FakeProgram programs[3]={{42},{43},{44}};
static uint32_t npcids[3]={1234,5678,9999},chairs[3]={77,78,79};
static uint8_t target_data[3][32],registry_data[0x80],accessor_data[8];
static uint8_t availability_template[68];static int template_access_tag,dynamic_access_tag;
static bool cache_current_result=true;static uint32_t availability_mutate_owner;
static unsigned availability_calls,cache_calls;
static unsigned alignment_native_calls;static float alignment_received;
static bool fake_alignment(const void*current,const void*target,void*program,const void*options){
 assert(current&&target&&program&&options);alignment_native_calls++;memcpy(&alignment_received,options,4);return true;
}
static HANDLE a_entered,b_finished;
static int mode;
static LONG holds[3],native_calls,api_calls;
static bool a_result,b_result,a_wait,b_wait,nested_result,nested_wait,other_helper,other_wait,parallel_result,parallel_wait;
static unsigned shadow_seen[3];
static const void*retained_template[3];
static unsigned extern_ticks,emitted;
static unsigned seat_bridge_calls;static bool seat_bridge_accept;
static EmfWorld*seat_bridge_world;static uint32_t seat_bridge_npc,seat_bridge_chair;
static unsigned injected_fault,extern_faults;
static char fault_stage_seen[64];
static uint32_t fault_code_seen;
static uint32_t fake_session_id=7;
static unsigned enumerated_actors;
static uint8_t chair_template[68],chair_transform[56],player_transform[56];
static uint8_t staff_cursor[112];
static uint8_t station_inputs[3][456],station_transforms[2][56];
static uint32_t station_item=2123279413u;
static uint8_t player_input[1480];
static bool missing_chair_data,missing_chair_template,missing_chair_transform,missing_player_position,native_available_result=true;
static bool missing_saved_home,wrong_saved_size;
static unsigned component_reads;
static uint8_t fake_world_kind=EMF_WORLD_SERVER;
static unsigned tracked_home_reads,tracked_home_writes;
static bool deny_home_write,change_before_home_write,deny_emit;
static char inspection_reply[512];
static void fake_reply(const char*fmt,...){va_list ap;va_start(ap,fmt);vsnprintf(inspection_reply,sizeof inspection_reply,fmt,ap);va_end(ap);}
void sof_native_external_tick(EmfWorld*w){(void)w;extern_ticks++;if(injected_fault==4)RaiseException(0xe1234567,0,0,NULL);}
bool sof_native_external_text_entry(void){return false;}
bool sof_native_external_request_seat(EmfWorld*w,uint32_t npc,uint32_t chair){seat_bridge_calls++;seat_bridge_world=w;seat_bridge_npc=npc;seat_bridge_chair=chair;return seat_bridge_accept;}
void sof_native_external_fault(EmfWorld*w,uint32_t code,const char *stage){(void)w;extern_faults++;fault_code_seen=code;snprintf(fault_stage_seen,sizeof fault_stage_seen,"%s",stage);}
void sof_native_external_load(void){assert(TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);}
static uint8_t fake_kind(EmfWorld*w){(void)w;return fake_world_kind;}
static void* fake_clock(EmfWorld*w,const char *name){(void)w;(void)name;if(injected_fault==1)RaiseException(0xe1234567,0,0,NULL);static uint8_t clock[0x50];int64_t noon=43200000000000LL;memcpy(clock+0x48,&noon,8);return clock;}
static uint32_t fake_session(void){return fake_session_id;}
static void forbidden_log(const char*mod,const char*fmt,...){(void)mod;(void)fmt;InterlockedIncrement(&api_calls);}
static void fake_notify(const char*fmt,...){(void)fmt;}
static uint32_t* fake_current(void*program,uint32_t*out){*out=((FakeProgram*)program)->entity;return out;}
static uint32_t kernel_current(void*ctx){return ((FakeProgram*)ptr(ctx,0))->entity;}
static int actor_index(void*ctx){for(int i=0;i<3;i++)if(ctx==actors[i])return i;assert(0);return -1;}
static bool fake_cursor(void*helper){(void)helper;InterlockedIncrement(&native_calls);return true;}
static bool fake_reserve(void*ctx,uint32_t npc,uint32_t chair){(void)ctx;for(int i=0;i<3;i++)if(chairs[i]==chair){memcpy(target_data[i]+24,&npc,4);return true;}return false;}
static void fake_target(void*ctx,const uint32_t*chair){memcpy(commons[actor_index(ctx)]+64,chair,4);}
static void fake_decision(void*ctx,uint8_t d){(void)ctx;assert(d==2);}
static void fake_state(void*ctx,uint8_t s){states[actor_index(ctx)][0]=s;}
static bool fake_available(void*ctx,const uint32_t*chair){(void)ctx;(void)chair;return native_available_result;}
static void fake_hold(void*ctx){InterlockedIncrement(&holds[actor_index(ctx)]);}
static void* fake_reference(void*program,uint32_t chair){(void)program;for(int i=0;i<3;i++)if(chair==chairs[i])return target_data[i];return 0;}
static void* fake_read(void*out,const void*ref,const void*accessor){((const void**)out)[0]=accessor==&template_access_tag?availability_template:ref;return out;}
static bool fake_cache_current(void*program,const void*data){assert(program==&programs[0]&&data==target_data[0]);cache_calls++;return cache_current_result;}
static bool fake_native_availability(void*ctx,const void*ref){assert(ctx==actors[0]&&ref==target_data[0]);availability_calls++;if(availability_mutate_owner)memcpy(target_data[0]+24,&availability_mutate_owner,4);return native_available_result;}
static void* fake_registry(void*program){(void)program;return registry_data;}
static void fake_field(void*descriptor,uint64_t offset,uint32_t size,const void*value){assert(offset==0x18&&size==4);memcpy((uint8_t*)descriptor+8,value,4);((uint8_t*)descriptor)[0x68]=1;}
static bool fake_enqueue(void*queue,uint32_t caller,const void*descriptor){(void)queue;uint32_t chair=u32(descriptor,0),owner=u32(descriptor,8);for(int i=0;i<3;i++)if(chairs[i]==chair){assert(u32(target_data[i],24)==caller);memcpy(target_data[i]+24,&owner,4);return true;}return false;}
static uint32_t fake_player(void){return 900;}
static void* fake_component(EmfWorld*w,uint32_t hash,uint32_t entity,uint64_t*size){
 (void)w;*size=0;component_reads++;
 if(entity==501 || entity==502){
  if(hash==184694301u){*size=4;return &station_item;}
  if(hash==SOF_CURRENT_TRANSFORM_HASH){*size=56;return station_transforms[entity-501];}
 }
 for(int i=0;i<3;i++)if(entity==programs[i].entity && hash==1547464152u){*size=456;return station_inputs[i];}
 if(hash==SOF_NPC_SAVED_HASH&&injected_fault==6)RaiseException(0xe1234567,0,0,NULL);
 if((entity==77&&hash==SOF_CHAIR_DYNAMIC_HASH&&missing_chair_data)||(entity==77&&hash==SOF_CURRENT_TRANSFORM_HASH&&missing_chair_transform)||(entity==900&&hash==SOF_CURRENT_TRANSFORM_HASH&&missing_player_position))return 0;
 if(entity==900&&hash==SOF_SERVER_CURSOR_HASH){*size=112;return staff_cursor;}
 if(entity==900&&hash==SOF_PLAYER_INPUT_HASH){*size=sizeof player_input;return player_input;}
 if(hash==SOF_CURRENT_TRANSFORM_HASH){*size=56;if(entity==900)return player_transform;if(entity==77)return chair_transform;for(int i=0;i<3;i++)if(entity==programs[i].entity)return transforms[i];}
 for(int i=0;i<3;i++)if(entity==chairs[i]){if(hash==SOF_CHAIR_DYNAMIC_HASH){*size=32;return target_data[i];}if(hash==SOF_CURRENT_TRANSFORM_HASH){*size=56;return chair_transform;}}
 for(int i=0;i<3;i++)if(entity==programs[i].entity){if(hash==SOF_NPC_DYNAMIC_HASH){*size=136;return states[i];}if(hash==SOF_NPC_COMMON_HASH){*size=1688;return commons[i];}if(hash==SOF_NPC_SAVED_HASH&&!missing_saved_home){*size=wrong_saved_size?47:48;return saved_homes[i];}}
 return 0;
}
static void* fake_template(EmfWorld*w,uint32_t hash,uint32_t entity,uint64_t*size){
 component_reads++;
 if(injected_fault==3&&hash==SOF_CHAIR_TEMPLATE_HASH)RaiseException(0xe1234567,0,0,NULL);
 (void)w;*size=0;for(int i=0;i<3;i++)if(hash==SOF_CHAIR_TEMPLATE_HASH&&entity==chairs[i]){if(entity==77&&missing_chair_template)return 0;*size=68;return chair_template;}
 for(int i=0;i<3;i++)if(hash==SOF_NPC_TEMPLATE_HASH&&entity==programs[i].entity){*size=456;return identities[i];}return 0;
}
static unsigned roster_scans;
static bool roster_requested;
static void fake_enumerate(EmfWorld*w,EmfEntityCallback cb,void*user){(void)w;if(cb==scan_resident){
  roster_scans++;assert(TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);
 }if(injected_fault==2)RaiseException(0xe1234567,0,0,NULL);for(unsigned i=0;i<enumerated_actors;i++)cb(programs[i].entity,user);}
static uint8_t npc_event[72];
static void* fake_emit(void*ctx,const char*name,uint32_t size){(void)ctx;assert(!strcmp(name,"NpcCommandEvent")&&size==72);if(injected_fault==5)RaiseException(0xe1234567,0,0,NULL);if(deny_emit)return NULL;emitted++;return npc_event;}
static void* fake_home_read(void*ctx,const char*name,uint32_t entity,uint32_t size){
 (void)ctx;assert(!strcmp(name,"ActiveNpcStateSaved")&&size==48);tracked_home_reads++;
 if(injected_fault==6)RaiseException(0xe1234567,0,0,NULL);
 if(missing_saved_home||wrong_saved_size)return NULL;
 for(int i=0;i<3;i++)if(entity==programs[i].entity)return saved_homes[i];return NULL;
}
static void* fake_home_write(void*ctx,const char*name,uint32_t entity,uint32_t size){
 assert(!strcmp(name,"ActiveNpcStateSaved")&&size==48);tracked_home_writes++;
 if(deny_home_write)return NULL;void*p=fake_home_read(ctx,name,entity,size);
 if(p&&change_before_home_write){float newer[3]={30,40,50};memcpy(p,newer,12);}return p;
}
static void put_ptr(uint8_t*ctx,size_t at,void*value){memcpy(ctx+at,&value,sizeof value);}
static void setup(void){
 server_tick_faulted=false;
 alignment_trial_npc=0;
 clear_home_guards();deny_home_write=change_before_home_write=deny_emit=false;
 missing_saved_home=wrong_saved_size=false;fake_world_kind=EMF_WORLD_SERVER;
 sof_pool_reset(&pool,7,8,8,true);authorized=true;staff_npc_id=0;day_hour=12;adapter_fault=0;memset(holds,0,sizeof holds);memset(residents,0,sizeof residents);
 memset(shadow_seen,0,sizeof shadow_seen);memset(retained_template,0,sizeof retained_template);
 for(int i=0;i<3;i++){
  memset(actors[i],0,sizeof actors[i]);memset(states[i],0,136);memset(commons[i],0,1688);memset(identities[i],0,456);memset(transforms[i],0,56);memset(target_data[i],0,32);
  memset(saved_homes[i],0,48);float home[3]={-12.5f,0,2048},range=9.5f;memcpy(saved_homes[i],home,12);saved_homes[i][12]=1;memcpy(saved_homes[i]+16,&range,4);
  put_ptr(actors[i],0,&programs[i]);put_ptr(actors[i],0x1b0,states[i]);put_ptr(actors[i],0x300,commons[i]);put_ptr(actors[i],0x450,identities[i]);put_ptr(actors[i],0x168,transforms[i]);put_ptr(actors[i],0x4c0,accessor_data);
  put_ptr(actors[i],SOF_WORKER_SAVED_CONTEXT,saved_homes[i]);float radius=5000;memcpy(identities[i]+SOF_NPC_TARGET_RADIUS_OFFSET,&radius,4);memcpy(identities[i]+SOF_NPC_BED_RADIUS_OFFSET,&radius,4);
  states[i][0]=9;memcpy(identities[i],&npcids[i],4);memcpy(commons[i]+64,&chairs[i],4);memcpy(target_data[i]+24,&programs[i].entity,4);float sleep=22,wake=6;memcpy(commons[i]+80,&sleep,4);memcpy(commons[i]+84,&wake,4);
  if(i<2){assert(sof_pool_request(&pool,npcids[i],chairs[i],GetTickCount64())==SOF_POOL_OK);SofAssignment*a=sof_pool_find(&pool,npcids[i]);assert(sof_pool_bind(&pool,a,programs[i].entity,npcids[i],GetTickCount64()));a->status=SOF_STATUS_HOLDING;}
 }
}
static void fake_worker(void*ctx){
 for(unsigned i=0;i<3;i++)if(ctx==actors[i]&&ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT)!=identities[i]){shadow_seen[i]++;retained_template[i]=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT);}
 if(mode==7){ /* Native distance contract, independently simulated from fields. */
  const uint8_t*t=ptr(ctx,0x168),*home=ptr(ctx,SOF_WORKER_SAVED_CONTEXT),*tpl=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT);uint8_t*s=ptr(ctx,0x1b0),*c=ptr(ctx,0x300);
  if(t&&home&&tpl&&s&&c){int64_t pos[3];float h[3],target,bed;memcpy(pos,t,24);memcpy(h,home,12);memcpy(&target,tpl+SOF_NPC_TARGET_RADIUS_OFFSET,4);memcpy(&bed,tpl+SOF_NPC_BED_RADIUS_OFFSET,4);
   float distance=0;for(unsigned j=0;j<3;j++){float d=(float)((double)pos[j]/4294967296.0)-h[j];distance+=d*d;}float radius=fmaxf(target,bed)+1;
   if(distance>radius*radius){s[0]=7;uint32_t none=0;memcpy(c+64,&none,4);}
  }
 }
 if(ctx==actors[0]){
  a_result=cursor_near_detour(actors[0]+8);a_wait=player_wait_detour(actors[0]);other_helper=cursor_near_detour(actors[2]+8);other_wait=player_wait_detour(actors[2]);
  if(mode==1||mode==9){const void*outer=ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT);worker_detour(actors[1]);if(mode==9)assert(outer!=identities[0]&&ptr(ctx,SOF_WORKER_TEMPLATE_CONTEXT)==outer&&ptr(actors[1],SOF_WORKER_TEMPLATE_CONTEXT)==identities[1]);nested_result=cursor_near_detour(actors[0]+8);nested_wait=player_wait_detour(actors[0]);}
  if(mode==2||mode==10){SetEvent(a_entered);assert(WaitForSingleObject(b_finished,3000)==WAIT_OBJECT_0);}
  if(mode==3)RaiseException(0xe1234567,0,0,0);
  if(mode==4){states[0][0]=3;uint32_t none=0;memcpy(commons[0]+64,&none,4);}
  if(mode==5){
   const float origin[3]={101,202,303};const int64_t moved[3]={9LL*4294967296,10LL*4294967296,11LL*4294967296};
   memcpy(actors[0]+0x1c,origin,12);memcpy(transforms[0],moved,24);
   states[0][0]=7;uint32_t none=0;memcpy(commons[0]+64,&none,4);
  }
  if(mode==6){SofAssignment*a=sof_pool_find(&pool,npcids[0]);assert(a);a->request.posted_ms++;}
  if(mode==11)put_ptr(actors[0],SOF_WORKER_TEMPLATE_CONTEXT,identities[1]);
  if(mode==12){int64_t y;memcpy(&y,transforms[0]+8,8);y+=268435456;memcpy(transforms[0]+8,&y,8);}
  if(mode==13){char id[32];snprintf(id,sizeof id,"%u",npcids[0]);const char*args[]={"sof.worker.begin",id};command_worker_begin((EmfWorld*)(uintptr_t)1,2,args,NULL);}
 }else if(ctx==actors[1]){b_result=cursor_near_detour(actors[1]+8);b_wait=player_wait_detour(actors[1]);assert(cursor_near_detour(actors[0]+8)&&player_wait_detour(actors[0]));}
}
static DWORD WINAPI run_a(void*p){(void)p;worker_detour(actors[0]);return 0;}
static DWORD WINAPI run_b(void*p){(void)p;assert(WaitForSingleObject(a_entered,3000)==WAIT_OBJECT_0);parallel_result=cursor_near_detour(actors[0]+8);parallel_wait=player_wait_detour(actors[0]);worker_detour(actors[1]);SetEvent(b_finished);return 0;}
static void fixture_natural_seat(void){
 npcids[0]=sof_native_resident_id(0);setup();sof_pool_reset(&pool,7,8,8,true);
 authorized=true;fake_session_id=7;day_hour=12;enumerated_actors=1;callback_world=(EmfWorld*)(uintptr_t)1;
 memset(chair_template,0,sizeof chair_template);chair_template[3]=1;
 memset(chair_transform,0,sizeof chair_transform);float one=1;memcpy(chair_transform+36,&one,4);
 memset(player_transform,0,sizeof player_transform);target_data[0][0]=target_data[1][0]=target_data[2][0]=1;
 refresh_residents(callback_world);
}
static void test_own_reservation_inspection(void){
 uint32_t old_npc=npcids[0];
 for(unsigned mode=0;mode<19;mode++){
  fixture_natural_seat();missing_chair_template=missing_chair_data=false;uint32_t npc=npcids[0],chair=77;
  if(mode==1)states[0][0]=6;
  if(mode==2)states[0][0]=17;
  if(mode==3){uint32_t other=78;memcpy(commons[0]+64,&other,4);}
  if(mode==4){uint32_t other=99;memcpy(target_data[0]+24,&other,4);}
  if(mode==5){uint32_t other=99;memcpy(identities[0],&other,4);}
  if(mode==6)authorized=false;
  if(mode==7)pool.armed=false;
  if(mode==8)fake_session_id=8;
  if(mode==9)day_hour=23;
  if(mode==10)callback_world=NULL;
  if(mode==11)missing_chair_template=true;
  if(mode==12)missing_chair_data=true;
  if(mode==13)chair_template[3]=0;
  if(mode==14)residents[0].spawned=false;
  if(mode==15)npc=1;
  if(mode==16)server_tick_faulted=true;
  if(mode==17)pool.bound_slot=7;
  if(mode==18)chair=0;
  SofAssignmentPool before=pool;uint8_t state_before[sizeof states],homes_before[sizeof saved_homes],leases_before[sizeof target_data];
  memcpy(state_before,states,sizeof states);memcpy(homes_before,saved_homes,sizeof saved_homes);memcpy(leases_before,target_data,sizeof target_data);
  assert(sof_native_is_seated_in_chair(npc,chair)==(mode==0));
  assert(sof_native_observe_seated_in_chair(npc,chair)==(mode==0||mode==7||mode==9));
  assert(memcmp(&before,&pool,sizeof pool)==0&&memcmp(state_before,states,sizeof states)==0&&memcmp(homes_before,saved_homes,sizeof saved_homes)==0&&memcmp(leases_before,target_data,sizeof target_data)==0);
 }
 fixture_natural_seat();missing_chair_template=missing_chair_data=false;injected_fault=3;bool caught=false;
 __try{sof_native_is_seated_in_chair(npcids[0],77);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);injected_fault=0;
 /* Preserve the pending state in diagnostics instead of calling a self-owner
  * timeout proof of a failed summon. The controller clears this lease first. */
 fixture_natural_seat();states[0][0]=6;uint32_t other=900;memcpy(commons[0]+64,&other,4);
 uint64_t now=GetTickCount64();assert(sof_pool_request(&pool,npcids[0],77,now)==SOF_POOL_OK);
 SofAssignment*a=sof_pool_find(&pool,npcids[0]);prepare_assignment(callback_world,a,now);
 assert(a->status==SOF_STATUS_QUEUED&&a->diagnostic.actor_observed&&a->diagnostic.actor_state==6&&a->diagnostic.actor_target==900);
 sof_pool_expire(&pool,now+3001);assert(a->status==SOF_STATUS_FAILED&&a->request.npc==0);
 /* A same-target approach is handed off by the existing worker path too. */
 fixture_natural_seat();states[0][0]=6;assert(!sof_native_is_seated_in_chair(npcids[0],77));
 assert(sof_native_release_chair_lease(npcids[0],77)==SOF_CURRENT_SEAT_QUEUED);worker_step(actors[0]);
 assert(u32(target_data[0],24)==0&&sof_pool_find(&pool,npcids[0])->status==SOF_STATUS_RELEASED);
 npcids[0]=old_npc;fake_session_id=7;setup();
 puts("Own-reservation checks passed: exact read-only native seat, unchanged homes/leases/pool, invalid/session/bedtime/fault refusal, lock unwind, pending-state diagnostics and existing worker handoff. Live cause remains unverified.");
}
static void test_manual_seat_bridge(void){
 fixture_natural_seat();memset(staff_cursor,0,sizeof staff_cursor);
 uint32_t chair=77;memcpy(staff_cursor+72,&chair,4);seat_bridge_calls=0;seat_bridge_accept=true;
 SofAssignmentPool before=pool;
 assert(sof_native_seat_at_cursor(npcids[0]));
 assert(seat_bridge_calls==1&&seat_bridge_world==callback_world&&seat_bridge_npc==npcids[0]&&seat_bridge_chair==77);
 assert(!memcmp(&pool,&before,sizeof pool));
 char npc[16];snprintf(npc,sizeof npc,"%u",npcids[0]);const char*args[]={"sof.seat",npc,"77"};
 command_seat(callback_world,3,args,NULL);
 assert(seat_bridge_calls==2&&strstr(inspection_reply,"accepted"));
 assert(!memcmp(&pool,&before,sizeof pool));
 seat_bridge_accept=false;command_seat(callback_world,3,args,NULL);
 assert(seat_bridge_calls==3&&strstr(inspection_reply,"refused"));
 assert(!memcmp(&pool,&before,sizeof pool));
 pool.armed=false;assert(!sof_native_seat_at_cursor(npcids[0])&&seat_bridge_calls==3);
 seat_bridge_calls=0;memset(staff_cursor,0,sizeof staff_cursor);
 puts("Manual seating bridge checks passed: F7 and console defer into the controller; no direct pool requests.");
}
static void test_release_observation(void){
 setup();SofAssignment*a=sof_pool_find(&pool,npcids[0]);LONG calls=api_calls;
 sof_pool_release(&pool,npcids[0],false);worker_step(actors[0]);
 assert(a->result==100&&a->release_trigger==SOF_RELEASE_TRIGGER_REQUESTED&&a->release_trace.observed);
 assert(a->release_trace.state==9&&a->release_trace.target==77&&a->release_trace.reason==SOF_RELEASE_FINISH_TASK);
 assert(states[0][0]==17&&states[1][0]==9&&u32(target_data[1],24)==43&&api_calls==calls);
 /* A changed native target must be reported without interrupting that activity
  * or clearing another actor's lease. A later explicit release keeps the cause. */
 setup();a=sof_pool_find(&pool,npcids[0]);uint32_t other=78;memcpy(commons[0]+64,&other,4);
 uint8_t home[48];memcpy(home,saved_homes[0],48);calls=api_calls;
 sof_pool_observe(&pool,a,42,npcids[0],GetTickCount64(),true,other,9,22,6,12);
 sof_pool_release(&pool,npcids[0],false);worker_step(actors[0]);
 assert(a->result==101&&a->release_trigger==SOF_RELEASE_TRIGGER_TARGET&&a->release_trace.observed);
 assert(a->release_trace.state==9&&a->release_trace.target==78&&a->release_trace.reason==SOF_RELEASE_OTHER_TARGET);
 assert(states[0][0]==9&&u32(commons[0],64)==78&&u32(target_data[0],24)==0&&u32(target_data[1],24)==43);
 assert(memcmp(home,saved_homes[0],48)==0&&api_calls==calls);
 setup();a=sof_pool_find(&pool,npcids[0]);states[0][0]=3;
 sof_pool_observe(&pool,a,42,npcids[0],GetTickCount64(),true,77,3,22,6,12);worker_step(actors[0]);
 assert(a->result==101&&a->release_trigger==SOF_RELEASE_TRIGGER_STATE&&a->release_trace.reason==SOF_RELEASE_OTHER_ACTIVITY&&states[0][0]==3);
 /* Simulate native AI completing the old chair during original_worker, before
  * our release helper. The two snapshots must describe opposite boundaries. */
 setup();a=sof_pool_find(&pool,npcids[0]);mode=4;
 sof_pool_release(&pool,npcids[0],false);worker_detour(actors[0]);mode=0;
 assert(a->result==101&&a->release_trigger==SOF_RELEASE_TRIGGER_REQUESTED);
 assert(a->release_before_worker.observed&&a->release_before_worker.state==9&&a->release_before_worker.target==77);
 assert(a->release_trace.observed&&a->release_trace.state==3&&a->release_trace.target==0&&a->release_trace.reason==SOF_RELEASE_OTHER_ACTIVITY);
 assert(states[0][0]==3&&u32(target_data[0],24)==0&&u32(target_data[1],24)==43);
}
static void test_worker_observation(void){
 uint32_t original_npc=npcids[0];npcids[0]=sof_native_resident_id(0);setup();
 SofAssignment*a=sof_pool_find(&pool,npcids[0]);
 const float origin[3]={1.5f,-2,4096};const int64_t location[3]={-4294967296LL,2LL*4294967296,3LL*4294967296};
 memcpy(actors[0]+0x1c,origin,12);memcpy(saved_homes[0],origin,12);memcpy(transforms[0],location,24);
 commons[0][0]=0xa5;put_ptr(actors[0],0x1a0,(void*)(uintptr_t)1);
 uint8_t home[48],before_scratch[12];memcpy(home,saved_homes[0],48);memcpy(before_scratch,actors[0]+0x1c,12);
 LONG calls=api_calls;mode=0;worker_detour(actors[0]);
 assert(a->worker_sample.before.observed&&a->worker_sample.after.observed&&a->worker_sample.sampled_ms);
 assert(a->worker_sample.before.state==9&&a->worker_sample.after.state==9&&a->worker_sample.before.target==77&&a->worker_sample.after.target==77);
 assert(a->worker_sample.before.common_flags==0xa5&&a->worker_sample.after.common_flags==0xa5);
 assert(a->worker_sample.before.alignment_pending&&a->worker_sample.after.alignment_pending);
 assert(ptr(actors[0],0x1a0)==(void*)(uintptr_t)1&&commons[0][0]==0xa5);
 put_ptr(actors[0],0x1a0,NULL);commons[0][0]=0;
 worker_detour(actors[0]);assert(!a->worker_sample.before.alignment_pending&&!a->worker_sample.after.alignment_pending);
 assert(a->worker_motion.calls==2&&a->worker_motion.seated_pairs==2&&a->worker_motion.has_position&&!a->worker_motion.has_excursion);
 assert(!a->worker_sample.before.common_flags&&!a->worker_sample.after.common_flags);
 assert(!memcmp(a->worker_sample.before.saved_home_bits,origin,12)&&!memcmp(a->worker_sample.after.saved_home_bits,origin,12));
 assert(!memcmp(a->worker_sample.before.position,location,24)&&!memcmp(a->worker_sample.after.position,location,24));
 assert(!memcmp(before_scratch,actors[0]+0x1c,12)&&!memcmp(home,saved_homes[0],48)&&api_calls==calls);
 /* The native update moves while retaining Sitting, then the next update is
  * back at the start. Inspection must still report the intervening movement. */
 mode=12;worker_detour(actors[0]);mode=0;memcpy(transforms[0],location,24);worker_detour(actors[0]);
 assert(a->worker_motion.calls==4&&a->worker_motion.seated_pairs==4&&a->worker_motion.has_excursion);
 assert(a->worker_motion.minimum[1]==location[1]&&a->worker_motion.maximum[1]==location[1]+268435456);
 assert(a->worker_motion.first_excursion.after.position[1]==location[1]+268435456&&a->worker_sample.after.position[1]==location[1]);
 assert(!memcmp(home,saved_homes[0],48)&&api_calls==calls);
 /* Native movement is observed, not undone; permanent home is never touched. */
 mode=5;worker_detour(actors[0]);mode=0;
 const float changed[3]={101,202,303};const int64_t moved[3]={9LL*4294967296,10LL*4294967296,11LL*4294967296};
 assert(a->worker_sample.before.state==9&&a->worker_sample.before.target==77&&a->worker_sample.after.state==7&&!a->worker_sample.after.target);
 assert(!memcmp(a->worker_sample.before.saved_home_bits,origin,12)&&!memcmp(a->worker_sample.after.saved_home_bits,origin,12));
 assert(!memcmp(a->worker_sample.before.position,location,24)&&!memcmp(a->worker_sample.after.position,moved,24));
 assert(!memcmp(actors[0]+0x1c,changed,12)&&!memcmp(transforms[0],moved,24)&&!memcmp(home,saved_homes[0],48)&&api_calls==calls);
 assert(a->worker_motion.calls==5&&a->worker_motion.off_seat_pairs==1&&a->worker_motion.seated_pairs==4&&a->worker_motion.has_excursion);
 SofWorkerSample retained=a->worker_sample;
 sof_pool_observe(&pool,a,42,npcids[0],GetTickCount64(),true,0,7,22,6,12);worker_detour(actors[0]);
 assert(!memcmp(&a->worker_sample,&retained,sizeof retained)&&a->status==SOF_STATUS_RELEASED);
 char id[32];snprintf(id,sizeof id,"%u",npcids[0]);const char*args[]={"sof.worker.inspect",id};SofAssignmentPool before=pool;
 command_worker_inspect((EmfWorld*)(uintptr_t)1,2,args,NULL);
 assert(strstr(inspection_reply,"Last copied worker sample")&&!memcmp(&pool,&before,sizeof pool));
 for(unsigned reject=0;reject<4;reject++){
  authorized=reject!=0;pool.slot=reject==1?0x108:8;pool.bound_slot=pool.slot;fake_world_kind=reject==2?EMF_WORLD_CLIENT:EMF_WORLD_SERVER;fake_session_id=reject==3?8:7;
  calls=api_calls;command_worker_inspect((EmfWorld*)(uintptr_t)1,2,args,NULL);assert(strstr(inspection_reply,"No copied")&&api_calls==calls);
 }
 fake_world_kind=EMF_WORLD_SERVER;fake_session_id=7;setup();a=sof_pool_find(&pool,npcids[0]);
 mode=6;worker_detour(actors[0]);mode=0;assert(!a->worker_sample.sampled_ms&&!a->worker_motion.calls); /* different intent must not inherit the old sample */
 npcids[0]=original_npc;setup();puts("Worker observation checks passed: copied boundaries/saved-home bits/positions, no worker logging or home writes, native movement retained, request/session/world guards.");
}
static void test_worker_window(void){
 uint32_t original_npc=npcids[0];npcids[0]=sof_native_resident_id(0);setup();mode=0;worker_detour(actors[0]);
 SofAssignment*a=sof_pool_find(&pool,npcids[0]);char id[32];snprintf(id,sizeof id,"%u",npcids[0]);const char*args[]={"sof.worker.begin",id};
 SofAssignment expected=*a;expected.worker_sample=(SofWorkerSample){0};expected.worker_motion=(SofWorkerMotion){0};expected.worker_observation_epoch=1;
 uint8_t home[48],native_state[136],common[1688],transform[56];
 memcpy(home,saved_homes[0],sizeof home);memcpy(native_state,states[0],sizeof native_state);memcpy(common,commons[0],sizeof common);memcpy(transform,transforms[0],sizeof transform);
 unsigned reads=component_reads;
 command_worker_begin((EmfWorld*)(uintptr_t)1,2,args,NULL);
 assert(strstr(inspection_reply,"windowEpoch=1")&&!memcmp(a,&expected,sizeof expected));
 assert(component_reads==reads&&!memcmp(home,saved_homes[0],sizeof home)&&!memcmp(native_state,states[0],sizeof native_state)&&!memcmp(common,commons[0],sizeof common)&&!memcmp(transform,transforms[0],sizeof transform));
 command_worker_inspect((EmfWorld*)(uintptr_t)1,2,args,NULL);assert(strstr(inspection_reply,"No copied"));
 worker_detour(actors[0]);assert(a->worker_motion.calls==1&&a->worker_observation_epoch==1);
 /* A command arriving inside a native callback must fence its old before
  * snapshot out of the new window, while still allowing the native update. */
 mode=13;worker_detour(actors[0]);mode=0;assert(a->worker_observation_epoch==2&&!a->worker_motion.calls&&!a->worker_sample.sampled_ms);
 worker_detour(actors[0]);assert(a->worker_motion.calls==1&&a->worker_observation_epoch==2);
 for(unsigned refusal=0;refusal<13;refusal++){
  setup();worker_detour(actors[0]);a=sof_pool_find(&pool,npcids[0]);
  if(refusal==0)authorized=false;if(refusal==1)fake_world_kind=EMF_WORLD_CLIENT;
  if(refusal==2)pool.session++;if(refusal==3)pool.armed=false;if(refusal==4)a->request.session++;
  if(refusal==5)a->status=SOF_STATUS_RELEASE_PENDING;if(refusal==6)a->action=SOF_ACTION_RELEASE;
  if(refusal==7)a->worker_sample.sampled_ms=GetTickCount64()-2000;
  if(refusal==8)a->worker_sample.after.state=7;if(refusal==9)a->worker_sample.after.target++;
  if(refusal==10)a->worker_observation_epoch=UINT64_MAX;if(refusal==11)pool.bound_slot=0;
  if(refusal==12)a->worker_sample.before.observed=false;
  SofAssignmentPool retained=pool;command_worker_begin((EmfWorld*)(uintptr_t)1,2,args,NULL);
  assert(strstr(inspection_reply,"refused")&&!memcmp(&retained,&pool,sizeof pool));
 }
 fake_world_kind=EMF_WORLD_SERVER;npcids[0]=original_npc;setup();
 puts("Worker window checks passed: copied-data reset only, preserved native state/home/transform, fresh/session/ownership guards and in-flight epoch fencing.");
}
static void test_availability_at_attempt(void){
 SofNative previous_native=native;NativeAvailable previous_available=availability_fn;NativeCacheCurrent previous_cache=cache_current_fn;
 native.is_available=native_available;availability_fn=fake_native_availability;cache_current_fn=fake_cache_current;
 for(unsigned variant=0;variant<4;variant++){
  setup();mode=0;SofAssignment*a=sof_pool_find(&pool,npcids[0]);a->status=SOF_STATUS_SEAT_PENDING;a->action=SOF_ACTION_SEAT;
  a->request.posted_ms=GetTickCount64();a->request.seating=a->request.available=a->request.direct_sit=true;states[0][0]=3;
  put_ptr(actors[0],0x498,&template_access_tag);put_ptr(actors[0],0x478,&dynamic_access_tag);
  memset(availability_template,0,sizeof availability_template);availability_template[0x2d]=1;
  target_data[0][0]=1;uint32_t owner=0;memcpy(target_data[0]+24,&owner,4);
  cache_current_result=variant!=1;native_available_result=false;availability_mutate_owner=variant==2?99:0;
  if(variant==3)availability_template[0x2d]=0;
  uint8_t old_home[48],old_state[136],old_common[1688],old_transform[56];
  memcpy(old_home,saved_homes[0],sizeof old_home);memcpy(old_state,states[0],sizeof old_state);memcpy(old_common,commons[0],sizeof old_common);memcpy(old_transform,transforms[0],sizeof old_transform);
  LONG logs=api_calls;availability_calls=cache_calls=0;worker_detour(actors[0]);
  assert(availability_calls==1&&cache_calls==2&&api_calls==logs&&a->result==SOF_NATIVE_UNAVAILABLE);
  assert(!memcmp(old_home,saved_homes[0],sizeof old_home)&&!memcmp(old_state,states[0],sizeof old_state)&&!memcmp(old_common,commons[0],sizeof old_common)&&!memcmp(old_transform,transforms[0],sizeof old_transform));
  const unsigned expected[]={SOF_AVAIL_EMPTY_CURRENT_CACHE,SOF_AVAIL_UNEXPLAINED,SOF_AVAIL_CHANGED,SOF_AVAIL_TEMPLATE_DISABLED};
  assert(sof_availability_reason(&a->availability_trace)==expected[variant]);
  if(variant==2)assert(u32(target_data[0],24)==99&&a->availability_trace.before.owner==0&&a->availability_trace.after.owner==99);
 }
 native=previous_native;availability_fn=previous_available;cache_current_fn=previous_cache;native_available_result=true;availability_mutate_owner=0;setup();
 puts("Availability-attempt checks passed: original predicate called once, copied native inputs/cache freshness, changed snapshots refused, no worker logging or native state/home/transform writes.");
}
static void test_alignment_trial(void){
 NativeAlignment previous=original_alignment;original_alignment=fake_alignment;
 for(unsigned guard=0;guard<12;guard++){
  setup();SofAssignment*a=sof_pool_find(&pool,npcids[0]);alignment_trial_npc=npcids[0];
  put_ptr(actors[0],0x478,accessor_data);int64_t y=515396076;memcpy(transforms[0]+8,&y,8);uint8_t target[56]={0},options[12]={0};float tolerance=.1f;memcpy(options,&tolerance,4);options[4]=options[8]=1;
  AlignmentScope scope={.ctx=actors[0],.request=a->request,.epoch=a->worker_observation_epoch};alignment_scope=&scope;
  const void*current=transforms[0];void*program=&programs[0];
  if(guard==1)alignment_trial_npc=0;if(guard==2)alignment_scope=NULL;if(guard==3)program=&programs[1];
  if(guard==4)current=target;if(guard==5)options[4]=0;if(guard==6)options[8]=0;
  if(guard==7){uint32_t foreign=99;memcpy(target_data[0]+24,&foreign,4);}
  if(guard==8)pool.armed=false;if(guard==9)states[0][0]=7;if(guard==10)a->action=SOF_ACTION_RELEASE;if(guard==11)scope.epoch++;
  uint8_t old_options[12],old_transform[56],old_state[136],old_home[48];memcpy(old_options,options,12);memcpy(old_transform,transforms[0],56);memcpy(old_state,states[0],136);memcpy(old_home,saved_homes[0],48);
  LONG logs=api_calls;alignment_native_calls=0;assert(alignment_detour(current,target,program,options));
  assert(alignment_native_calls==1&&alignment_received==(guard?.1f:.15f)&&api_calls==logs);
  assert(!memcmp(old_options,options,12)&&!memcmp(old_transform,transforms[0],56)&&!memcmp(old_state,states[0],136)&&!memcmp(old_home,saved_homes[0],48));
  assert(scope.trace.changes==(guard?0u:1u));alignment_scope=NULL;
 }
 setup();AlignmentScope old={0};alignment_scope=&old;mode=3;bool caught=false;
 __try{worker_detour(actors[0]);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&alignment_scope==&old);alignment_scope=NULL;
 setup();uint32_t old_npc=npcids[0];npcids[0]=sof_native_resident_id(0);setup();SofAssignment*a=sof_pool_find(&pool,npcids[0]);
 a->worker_sample=(SofWorkerSample){.sampled_ms=GetTickCount64(),.before={.observed=true,.state=9,.target=77},.after={.observed=true,.state=9,.target=77}};
 char npc[16];snprintf(npc,sizeof npc,"%u",npcids[0]);const char*args[]={"sof.align.trial",npc};
 command_alignment_trial((EmfWorld*)(uintptr_t)1,2,args,NULL);assert(alignment_trial_npc==npcids[0]);
 const char*off[]={"sof.align.trial","off"};command_alignment_trial(NULL,2,off,NULL);assert(!alignment_trial_npc);
 a->worker_sample.sampled_ms=GetTickCount64()-2000;command_alignment_trial((EmfWorld*)(uintptr_t)1,2,args,NULL);assert(!alignment_trial_npc);
 npcids[0]=old_npc;original_alignment=previous;setup();
 puts("Alignment trial checks passed: default-off, one original call, call-local option only, owned/session/state/target/owner/epoch guards, stale-command refusal and nested-scope exception restoration; no native position/home/collision writes.");
}
static void fixture_far_workers(void){
 setup();for(unsigned i=0;i<3;i++){float home[3]={0,0,0},radius=5;int64_t pos[3]={(110LL+10*i)*4294967296LL,0,0};memcpy(saved_homes[i],home,12);memcpy(transforms[i],pos,24);memcpy(identities[i]+SOF_NPC_TARGET_RADIUS_OFFSET,&radius,4);memcpy(identities[i]+SOF_NPC_BED_RADIUS_OFFSET,&radius,4);}
}
static void test_scoped_distance(void){
 uint32_t original_ids[3];memcpy(original_ids,npcids,sizeof npcids);for(unsigned i=0;i<3;i++)npcids[i]=sof_native_resident_id(i);
 fixture_far_workers();mode=7;fake_worker(actors[0]);assert(states[0][0]==7); /* regression: native leash without our context scope */
 fixture_far_workers();uint8_t templates[sizeof identities],homes[sizeof saved_homes];memcpy(templates,identities,sizeof identities);memcpy(homes,saved_homes,sizeof saved_homes);LONG calls=api_calls;
 worker_detour(actors[0]);assert(states[0][0]==9&&u32(commons[0],64)==77&&shadow_seen[0]==1);
 SofAssignment*a=sof_pool_find(&pool,npcids[0]);assert(a->worker_sample.radius_override&&a->worker_sample.temporary_bed_radius>=112);
 assert(ptr(actors[0],SOF_WORKER_TEMPLATE_CONTEXT)==identities[0]&&!memcmp(templates,identities,sizeof identities)&&!memcmp(homes,saved_homes,sizeof saved_homes)&&api_calls==calls);
 assert(retained_template[0]==seat_template_slots[0].bytes&&!seat_template_slots[0].busy&&!memcmp(retained_template[0],identities[0],SOF_NPC_TEMPLATE_SIZE)); /* stable copy restored even if native retains it */
 worker_detour(actors[2]);assert(states[2][0]==7&&!shadow_seen[2]&&ptr(actors[2],SOF_WORKER_TEMPLATE_CONTEXT)==identities[2]); /* unowned actor remains native */
 fixture_far_workers();mode=9;worker_detour(actors[0]);assert(shadow_seen[0]==1&&shadow_seen[1]==1&&!seat_template_slots[0].busy&&!seat_template_slots[1].busy);
 assert(ptr(actors[0],SOF_WORKER_TEMPLATE_CONTEXT)==identities[0]&&ptr(actors[1],SOF_WORKER_TEMPLATE_CONTEXT)==identities[1]);
 fixture_far_workers();mode=10;a_entered=CreateEventW(0,TRUE,FALSE,0);b_finished=CreateEventW(0,TRUE,FALSE,0);assert(a_entered&&b_finished);
 HANDLE threads[2]={CreateThread(0,0,run_a,0,0,0),CreateThread(0,0,run_b,0,0,0)};assert(threads[0]&&threads[1]);assert(WaitForMultipleObjects(2,threads,TRUE,5000)==WAIT_OBJECT_0);CloseHandle(threads[0]);CloseHandle(threads[1]);CloseHandle(a_entered);CloseHandle(b_finished);
 assert(shadow_seen[0]==1&&shadow_seen[1]==1&&!seat_template_slots[0].busy&&!seat_template_slots[1].busy&&!memcmp(templates,identities,sizeof identities)&&!memcmp(homes,saved_homes,sizeof saved_homes));
 fixture_far_workers();mode=3;bool caught=false;__try{worker_detour(actors[0]);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}assert(caught&&shadow_seen[0]==1&&ptr(actors[0],SOF_WORKER_TEMPLATE_CONTEXT)==identities[0]&&!seat_template_slots[0].busy&&!cursor_override_helper);
 assert(!memcmp(seat_template_slots[0].bytes,identities[0],SOF_NPC_TEMPLATE_SIZE)&&!memcmp(templates,identities,sizeof identities)&&!memcmp(homes,saved_homes,sizeof saved_homes));
 for(unsigned reject=0;reject<5;reject++){
  fixture_far_workers();mode=7;
  if(reject==0)sof_native_arm(false);if(reject==1)day_hour=23;if(reject==2)fake_session_id=8;
  if(reject==3){float invalid=NAN;memcpy(identities[0]+SOF_NPC_TARGET_RADIUS_OFFSET,&invalid,4);}
  if(reject==4)seat_template_slots[0].busy=true;
  worker_detour(actors[0]);assert(!shadow_seen[0]&&ptr(actors[0],SOF_WORKER_TEMPLATE_CONTEXT)==identities[0]);
  if(reject==4){assert(seat_template_slots[0].busy);seat_template_slots[0].busy=false;}fake_session_id=7;
 }
 fixture_far_workers();mode=11;worker_detour(actors[0]);assert(ptr(actors[0],SOF_WORKER_TEMPLATE_CONTEXT)==identities[1]&&!seat_template_slots[0].busy&&!sof_pool_find(&pool,npcids[0])->worker_sample.after.observed); /* do not overwrite a later context pointer or mislabel its sample */
 memcpy(npcids,original_ids,sizeof npcids);mode=0;setup();puts("Scoped distance checks passed: native leash regression, owned-only private template, unchanged shared templates/homes, restored retained copy, nested/parallel isolation, exception cleanup, bedtime/disarm/session/invalid/busy refusal. Live distant seating remains unverified.");
}
static void test_native_handoffs(void){
 uint32_t original_npc=npcids[0];unsigned emitted_before=emitted;
 /* Own-chair adoption leaves the native pose and saved home alone. */
 fixture_natural_seat();assert(sof_pool_request(&pool,npcids[0],77,GetTickCount64())==SOF_POOL_OK);
 SofAssignment*a=sof_pool_find(&pool,npcids[0]);prepare_assignment(callback_world,a,GetTickCount64());
 assert(a->status==SOF_STATUS_HOLDING&&a->request.npc==42&&states[0][0]==9&&emitted==emitted_before);
 for(unsigned failure=0;failure<3;failure++){
  fixture_natural_seat();if(failure==0){uint32_t other=99;memcpy(target_data[0]+24,&other,4);}
  if(failure==1)states[0][0]=3;if(failure==2){uint32_t other=78;memcpy(commons[0]+64,&other,4);}
  assert(sof_pool_request(&pool,npcids[0],77,GetTickCount64())==SOF_POOL_OK);a=sof_pool_find(&pool,npcids[0]);
  uint64_t prepared=GetTickCount64();prepare_assignment(callback_world,a,prepared);
  if(failure==0)assert(a->status==SOF_STATUS_FAILED);
  else{assert(a->status==SOF_STATUS_QUEUED);sof_pool_expire(&pool,prepared+3001);assert(a->status==SOF_STATUS_FAILED);}
  assert(emitted==emitted_before);
 }
 /* Clear exactly the captured former lease after the new native target holds. */
 for(unsigned mode=0;mode<6;mode++){
  fixture_natural_seat();uint32_t old=78,owner=42,none=0;memcpy(commons[0]+64,&old,4);memcpy(target_data[1]+24,&owner,4);memcpy(target_data[0]+24,&none,4);
  uint64_t now=GetTickCount64();assert(sof_pool_request(&pool,npcids[0],77,now)==SOF_POOL_OK);a=sof_pool_find(&pool,npcids[0]);prepare_assignment(callback_world,a,now);
  assert(a->former_cleanup_pending&&a->former_seat.chair==78&&a->status==SOF_STATUS_SUMMON_PENDING);
  a->request.npc=42;a->status=SOF_STATUS_HOLDING;a->action=SOF_ACTION_NONE;uint32_t current=77;memcpy(commons[0]+64,&current,4);memcpy(target_data[0]+24,&owner,4);
  if(mode==1){owner=99;memcpy(target_data[1]+24,&owner,4);}
  if(mode==2)memcpy(commons[0]+64,&old,4);
  if(mode==3)states[0][0]=3;
  if(mode==4)now=a->former_cleanup_deadline_ms;
  if(mode==5)fake_session_id=8;
  clear_former_seat(actors[0],a,now);
  assert(u32(target_data[0],24)==42);assert(u32(target_data[1],24)==(mode==0?0:owner));
 }
 /* Verified native departures, cancellation, late workers and foreign leases. */
 for(unsigned mode=0;mode<7;mode++){
  fixture_natural_seat();
  if(mode==5){uint32_t other=99;memcpy(target_data[0]+24,&other,4);}
  if(mode==6)day_hour=23;
  SofCurrentSeatReleaseResult result=sof_native_release_current_seat(npcids[0]);
  if(mode>=5){assert(result==SOF_CURRENT_SEAT_REFUSED&&states[0][0]==9);continue;}
  assert(result==SOF_CURRENT_SEAT_QUEUED);a=sof_pool_find(&pool,npcids[0]);assert(a&&a->action==SOF_ACTION_RELEASE);
  if(mode==1)sof_native_cancel_current_seat_releases();
  if(mode==2){uint64_t before=manual_generation;manual_action();assert(manual_generation==before+1);}
  if(mode==3)a->current_seat_release_deadline_ms=GetTickCount64()-1;
  if(mode==4)sof_native_arm(false);
  worker_step(actors[0]);
  assert(states[0][0]==(mode==0?17:9));assert(u32(target_data[0],24)==(mode==0?0:42));
 }
 fixture_natural_seat();states[0][0]=3;assert(sof_native_release_current_seat(npcids[0])==SOF_CURRENT_SEAT_NONE);assert(!sof_pool_find(&pool,npcids[0]));
 /* Recover only an unused second lease belonging to our verified held actor. */
 for(unsigned mode=0;mode<6;mode++){
  fixture_natural_seat();uint64_t now=GetTickCount64();assert(sof_pool_request(&pool,npcids[0],77,now)==SOF_POOL_OK);a=sof_pool_find(&pool,npcids[0]);prepare_assignment(callback_world,a,now);assert(a->status==SOF_STATUS_HOLDING);
  uint32_t owner=42;memcpy(target_data[1]+24,&owner,4);
  if(mode==1){owner=99;memcpy(target_data[1]+24,&owner,4);}
  if(mode==2){uint32_t old=78;memcpy(commons[0]+64,&old,4);}
  if(mode==3)states[0][0]=3;
  SofStaleSeatResult result=sof_native_release_stale_seat(78);
  if(mode>=1&&mode<=3){assert(result==SOF_STALE_SEAT_REFUSED&&u32(target_data[1],24)==owner);continue;}
  assert(result==SOF_STALE_SEAT_QUEUED&&a->former_cleanup_pending);
  assert(sof_native_release_stale_seat(77)==SOF_STALE_SEAT_REFUSED);
  if(mode==4)sof_native_cancel_current_seat_releases();
  if(mode==5){owner=99;memcpy(target_data[1]+24,&owner,4);}
  clear_former_seat(actors[0],a,GetTickCount64());
  assert(u32(target_data[1],24)==(mode==0?0:owner));assert(u32(target_data[0],24)==42&&states[0][0]==9);
 }
 /* Exercise the actual F7 preparation path: a held owner has a redundant
  * lease, the other resident waits, then proceeds after tracked cleanup. */
 fixture_natural_seat();uint64_t handoff_now=GetTickCount64();
 assert(sof_pool_request(&pool,npcids[0],77,handoff_now)==SOF_POOL_OK);a=sof_pool_find(&pool,npcids[0]);prepare_assignment(callback_world,a,handoff_now);assert(a->status==SOF_STATUS_HOLDING);
 uint32_t second_id=sof_native_resident_id(1);memcpy(identities[1],&second_id,4);states[1][0]=3;enumerated_actors=2;refresh_residents(callback_world);
 uint32_t held_owner=42;memcpy(target_data[1]+24,&held_owner,4);assert(sof_pool_request(&pool,second_id,78,handoff_now)==SOF_POOL_OK);
 SofAssignment*waiting=sof_pool_find(&pool,second_id);prepare_assignment(callback_world,waiting,handoff_now);
 assert(waiting->status==SOF_STATUS_QUEUED&&a->former_cleanup_pending&&a->former_seat.chair==78);
 clear_former_seat(actors[0],a,handoff_now);assert(u32(target_data[1],24)==0&&states[0][0]==9);
 prepare_assignment(callback_world,waiting,handoff_now+1);assert(waiting->status==SOF_STATUS_SUMMON_PENDING);
 callback_world=NULL;assert(sof_native_release_current_seat(npcids[0])==SOF_CURRENT_SEAT_REFUSED);assert(sof_native_release_stale_seat(78)==SOF_STALE_SEAT_REFUSED);
 npcids[0]=original_npc;fake_session_id=7;
}
static void test_captured_native_lease(void){
 /* Reproduce the observed non-chair target plus a different abandoned lease.
  * Also retain a different seated task, FinishTask and idle behavior. */
 const uint32_t targets[]={900,78,77,77,77};const uint8_t phases[]={6,9,17,3,9};
 for(size_t i=0;i<sizeof targets/sizeof targets[0];i++){
  fixture_natural_seat();memcpy(commons[0]+64,&targets[i],4);states[0][0]=phases[i];
  uint32_t other_owner=i==1?42:43;memcpy(target_data[1]+24,&other_owner,4);
  if(i==0)assert(sof_native_release_current_seat(npcids[0])==SOF_CURRENT_SEAT_REFUSED&&u32(target_data[0],24)==42);
  assert(sof_native_release_chair_lease(npcids[0],77)==SOF_CURRENT_SEAT_QUEUED);
  SofAssignment*a=sof_pool_find(&pool,npcids[0]);assert(a&&a->request.chair==77&&a->action==SOF_ACTION_RELEASE);
  uint64_t deadline=a->current_seat_release_deadline_ms;
  assert(sof_native_release_chair_lease(npcids[0],77)==SOF_CURRENT_SEAT_QUEUED&&a->current_seat_release_deadline_ms==deadline);
  worker_step(actors[0]);assert(u32(target_data[0],24)==0&&u32(target_data[1],24)==other_owner);
  assert(u32(commons[0],64)==targets[i]&&states[0][0]==(i==4?17:phases[i]));
  assert(a->status==SOF_STATUS_RELEASED&&!a->current_seat_release&&!holds[0]);
 }
 for(unsigned mode=0;mode<8;mode++){
  fixture_natural_seat();uint32_t other=900;memcpy(commons[0]+64,&other,4);states[0][0]=6;
  assert(sof_native_release_chair_lease(npcids[0],77)==SOF_CURRENT_SEAT_QUEUED);SofAssignment*a=sof_pool_find(&pool,npcids[0]);
  if(mode==0)sof_native_cancel_current_seat_releases();
  if(mode==1)manual_action();
  if(mode==2)a->current_seat_release_deadline_ms=GetTickCount64()-1;
  if(mode==3){uint32_t foreign=99;memcpy(target_data[0]+24,&foreign,4);}
  if(mode==4)fake_session_id=8;
  if(mode==5)sof_native_arm(false);
  if(mode==6){uint32_t changed_identity=999;memcpy(identities[0],&changed_identity,4);}
  if(mode==7)programs[0].entity=99;
  worker_step(actors[0]);assert(u32(target_data[0],24)==(mode==3?99:42)&&states[0][0]==6&&u32(commons[0],64)==900);
  fake_session_id=7;programs[0].entity=42;
 }
 for(unsigned mode=0;mode<7;mode++){
  fixture_natural_seat();uint32_t chair=77,npc=npcids[0];
  if(mode==0){uint32_t foreign=99;memcpy(target_data[0]+24,&foreign,4);}
  if(mode==1)day_hour=23;
  if(mode==2)chair=900;
  if(mode==3)states[0][0]=8; /* unknown active task on this same target */
  if(mode==4)npc=1;
  if(mode==5)pool.slot=0x108;
  if(mode==6){assert(sof_native_seat(npc,77));prepare_assignment(callback_world,sof_pool_find(&pool,npc),GetTickCount64());}
  SofAssignmentPool before=pool;
  assert(sof_native_release_chair_lease(npc,chair)==SOF_CURRENT_SEAT_REFUSED&&memcmp(&pool,&before,sizeof pool)==0);
 }
 fixture_natural_seat();uint32_t none=0;memcpy(target_data[0]+24,&none,4);
 assert(sof_native_release_chair_lease(npcids[0],77)==SOF_CURRENT_SEAT_NONE&&!sof_pool_find(&pool,npcids[0]));
 fixture_natural_seat();uint32_t other=900,owner=42;memcpy(commons[0]+64,&other,4);states[0][0]=6;memcpy(target_data[1]+24,&owner,4);
 assert(sof_native_release_chair_lease(npcids[0],77)==SOF_CURRENT_SEAT_QUEUED);worker_step(actors[0]);
 assert(u32(target_data[0],24)==0&&u32(target_data[1],24)==42&&states[0][0]==6);
 assert(sof_native_release_chair_lease(npcids[0],78)==SOF_CURRENT_SEAT_QUEUED);worker_step(actors[0]);
 assert(u32(target_data[0],24)==0&&u32(target_data[1],24)==0&&u32(target_data[2],24)==44&&states[0][0]==6&&u32(commons[0],64)==900);
 fixture_natural_seat();injected_fault=3;bool caught=false;
 __try{sof_native_release_chair_lease(npcids[0],77);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);injected_fault=0;
}
static void test_idle_roster_scans(void){
 fixture_natural_seat();
 EmfWorld *world=callback_world;
 memset(staff_cursor,0,sizeof staff_cursor);
 roster_scans=0;resident_cache_ms=0;
 for(unsigned i=0;i<120;i++)tick(world,NULL);
 assert(pool.armed&&roster_scans==0);
 assert(sof_native_arm(false));
 for(unsigned i=0;i<120;i++)tick(world,NULL);
 assert(roster_scans==0);
 roster_requested=true;tick(world,NULL);assert(roster_scans==1);
 roster_requested=false;
 assert(sof_native_arm(true));
 assert(sof_pool_request(&pool,npcids[0],77,GetTickCount64())==SOF_POOL_OK);
 tick(world,NULL);assert(roster_scans==2);
 puts("Roster regression passed: zero scans over 240 idle steps, one on menu demand, fresh scan during seating, world enumeration outside the worker lock.");
}
static void test_tick_fault_cleanup(void){
 static const char *const expected[]={"clock","resident scan","assignment progress","controller bridge"};
 for(unsigned fault=1;fault<=4;fault++){
  fixture_natural_seat();
  assert(sof_pool_request(&pool,npcids[0],77,GetTickCount64())==SOF_POOL_OK);
  SofAssignment*a=sof_pool_find(&pool,npcids[0]);
  if(fault!=3)prepare_assignment(callback_world,a,GetTickCount64());
  unsigned prior_faults=extern_faults;injected_fault=fault;
  tick(callback_world,NULL);
  assert(server_tick_faulted&&!authorized&&!pool.armed&&!callback_world&&!tick_stage);
  assert(extern_faults==prior_faults+1&&fault_code_seen==0xe1234567&&!strcmp(fault_stage_seen,expected[fault-1]));
  assert(a->status==(fault==3?SOF_STATUS_RELEASED:SOF_STATUS_RELEASE_PENDING));
  assert(a->action==(fault==3?SOF_ACTION_NONE:SOF_ACTION_RELEASE));
  assert(TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock); /* failed native reads must never strand workers */
  unsigned before=extern_ticks;tick((EmfWorld*)(uintptr_t)1,NULL);assert(extern_ticks==before&&extern_faults==prior_faults+1);
  sof_native_authorize(7,8,true);assert(!authorized&&!sof_native_arm(true));
  injected_fault=0;loaded(8,NULL);tick((EmfWorld*)(uintptr_t)1,NULL);
  assert(!server_tick_faulted&&!callback_world&&extern_ticks==before+1);
  sof_native_authorize(7,8,true);assert(sof_native_arm(true));
 }
 /* A public handoff that faults also unwinds its lock before its caller's guard. */
 fixture_natural_seat();injected_fault=3;bool caught=false;
 __try{sof_native_release_current_seat(npcids[0]);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);
 caught=false;
 __try{sof_native_release_stale_seat(78);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);
 /* The independently registered summon program must unwind its lock too. */
 injected_fault=0;fixture_natural_seat();
 assert(sof_pool_request(&pool,npcids[0],77,GetTickCount64())==SOF_POOL_OK);
 SofAssignment*a=sof_pool_find(&pool,npcids[0]);a->status=SOF_STATUS_SUMMON_PENDING;a->summon_entity=programs[0].entity;
 injected_fault=5;caught=false;
 __try{summon_program(NULL,NULL);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);
 assert(a->status==SOF_STATUS_SUMMON_PENDING); /* no partial event commit */
 injected_fault=0;
}
static void test_portable_authorization(void){
 fixture_natural_seat();pool.slot=9;pool.bound_slot=0;pool.armed=false;authorized=false;
 assert(!sof_native_arm(true));sof_native_authorize(7,9,true);assert(authorized&&pool.bound_slot==9&&!pool.armed);
 assert(sof_native_arm(true));assert(sof_native_seat(npcids[0],77));
 prepare_assignment(callback_world,sof_pool_find(&pool,npcids[0]),GetTickCount64());
 worker_detour(actors[0]);assert(holds[0]==1&&states[0][0]==9);
 sof_native_authorize(7,9,false);worker_detour(actors[0]);assert(!authorized&&!pool.armed&&states[0][0]==17);
 assert(sof_pool_find(&pool,npcids[0])->status==SOF_STATUS_RELEASED&&u32(target_data[0],24)==0);
 /* Unconfigured/Steam worlds reach the setup bridge without scanning native ECS. */
 unsigned faults=extern_faults,before=extern_ticks;loaded(0x109,NULL);injected_fault=1;
 tick((EmfWorld*)(uintptr_t)1,NULL);assert(extern_ticks==before+1&&extern_faults==faults&&!authorized);
 sof_native_authorize(7,0x109,true);assert(!authorized&&!sof_native_arm(true));
 loaded(9,NULL);tick((EmfWorld*)(uintptr_t)1,NULL);assert(extern_faults==faults&&!authorized&&!pool.bound_slot);
 injected_fault=0;
}
static void test_readonly_handoff_inspection(void){
 fixture_natural_seat();char id[32];snprintf(id,sizeof id,"%u",npcids[0]);const char*args[]={"sof.handoff.inspect",id};
 SofAssignmentPool before=pool;uint32_t original_owner=u32(target_data[0],24);
 command_handoff_inspect(callback_world,2,args,NULL);
 assert(strstr(inspection_reply,"valid=1")&&strstr(inspection_reply,"nativeState=9")&&strstr(inspection_reply,"currentTarget=77")&&strstr(inspection_reply,"currentOwner=42"));
 assert(memcmp(&pool,&before,sizeof pool)==0&&u32(target_data[0],24)==original_owner&&states[0][0]==9);
 command_status(callback_world,0,NULL,NULL);assert(strstr(inspection_reply,"foreground=0")||strstr(inspection_reply,"foreground=1"));
 assert(memcmp(&pool,&before,sizeof pool)==0);
 /* Refuse before any component access when unverified or Steam-backed. */
 injected_fault=3;authorized=false;command_handoff_inspect(callback_world,2,args,NULL);assert(strstr(inspection_reply,"refused"));
 authorized=true;pool.slot=0x108;command_handoff_inspect(callback_world,2,args,NULL);assert(strstr(inspection_reply,"refused"));
 pool.slot=8;bool caught=false;
 __try{command_handoff_inspect(callback_world,2,args,NULL);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);
 injected_fault=0;
}
static void test_readonly_home_inspection(void){
 fixture_natural_seat();char id[32];snprintf(id,sizeof id,"%u",npcids[0]);const char*args[]={"sof.home.inspect",id};
 for(unsigned disarmed=0;disarmed<2;disarmed++){
  fixture_natural_seat();pool.armed=!disarmed;
  SofAssignmentPool before=pool;uint8_t saved_before[sizeof saved_homes],states_before[sizeof states],targets_before[sizeof target_data],commons_before[sizeof commons];
  memcpy(saved_before,saved_homes,sizeof saved_before);memcpy(states_before,states,sizeof states_before);memcpy(targets_before,target_data,sizeof targets_before);memcpy(commons_before,commons,sizeof commons_before);
  unsigned emitted_before=emitted;uint64_t generation=manual_generation;uint32_t selection=staff_npc_id;
  command_home_inspect(callback_world,2,args,NULL);
  assert(strstr(inspection_reply,"valid=1")&&strstr(inspection_reply,"position=(-12.5,0,2048)")&&strstr(inspection_reply,"roamingRange=9.5 overrideRange=1"));
  assert(strstr(inspection_reply,"homeBits=c1480000/00000000/45000000 rangeBits=41180000"));
  assert(!memcmp(&pool,&before,sizeof pool)&&!memcmp(saved_before,saved_homes,sizeof saved_before)&&!memcmp(states_before,states,sizeof states_before)&&!memcmp(targets_before,target_data,sizeof targets_before)&&!memcmp(commons_before,commons,sizeof commons_before));
  assert(emitted==emitted_before&&manual_generation==generation&&staff_npc_id==selection);
 }
 /* No snapshot if a component, identity, binding or numeric field is invalid. */
 for(unsigned mode=0;mode<10;mode++){
  fixture_natural_seat();
  if(mode==0)missing_saved_home=true;
  if(mode==1)wrong_saved_size=true;
  if(mode==2){float value=NAN;memcpy(saved_homes[0],&value,4);}
  if(mode==3)saved_homes[0][12]=2;
  if(mode==4){float value=-1;memcpy(saved_homes[0]+16,&value,4);}
  if(mode==5){float value=INFINITY;memcpy(saved_homes[0]+16,&value,4);}
  if(mode==6){uint32_t other=1;memcpy(identities[0],&other,4);}
  if(mode==7)fake_session_id=8;
  if(mode==8)pool.bound_slot=9;
  if(mode==9)enumerated_actors=0;
  command_home_inspect(callback_world,2,args,NULL);assert(strstr(inspection_reply,"valid=0")&&!strstr(inspection_reply,"homeBits="));
  fake_session_id=7;
 }
 /* Duplicate persistent identities must never pick an arbitrary actor's home. */
 fixture_natural_seat();memcpy(identities[1],&npcids[0],4);enumerated_actors=2;refresh_residents(callback_world);
 command_home_inspect(callback_world,2,args,NULL);assert(strstr(inspection_reply,"valid=0"));
 /* Reject wrong world, missing authorization and malformed input before reads. */
 for(unsigned mode=0;mode<6;mode++){
  fixture_natural_seat();if(mode==0)authorized=false;if(mode==1)pool.slot=0x108;if(mode==2)fake_world_kind=EMF_WORLD_CLIENT;
  unsigned reads=component_reads;command_home_inspect(mode==3?NULL:callback_world,mode==4?1:2,mode==5?(const char*[]){"sof.home.inspect","1"}:args,NULL);
  assert(component_reads==reads&&(strstr(inspection_reply,"refused")||strstr(inspection_reply,"Usage:")));
 }
 fixture_natural_seat();injected_fault=6;bool caught=false;
 __try{command_home_inspect(callback_world,2,args,NULL);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);injected_fault=0;
 fixture_natural_seat();command_home_inspect(callback_world,2,args,NULL);assert(strstr(inspection_reply,"valid=1"));
 puts("Home inspection checks passed: exact scalar fields, disarmed reads, invalid/missing/duplicate identity refusal, session/world guards, no writes and fault lock cleanup. No live game used.");
}
static SofAssignment* fixture_home_summon(void){
 fixture_natural_seat();states[0][0]=3;uint32_t none=0;memcpy(target_data[0]+24,&none,4);
 assert(sof_pool_request(&pool,npcids[0],77,GetTickCount64())==SOF_POOL_OK);
 SofAssignment*a=sof_pool_find(&pool,npcids[0]);prepare_assignment(callback_world,a,GetTickCount64());
 assert(a->status==SOF_STATUS_SUMMON_PENDING&&a->summon_entity==42);return a;
}
static void test_tracked_home_preservation(void){
 SofAssignment*a=fixture_home_summon();uint8_t original[48],transform_before[sizeof transforms];memcpy(original,saved_homes[0],48);memcpy(transform_before,transforms,sizeof transforms);
 unsigned writes=tracked_home_writes;summon_program(NULL,NULL);
 HomeEntry*h=home_entry(npcids[0]);assert(h->guard.active&&!h->ready&&a->status==SOF_STATUS_SUMMONED&&tracked_home_writes==writes);
 check_home_guards(callback_world,GetTickCount64());summon_program(NULL,NULL);assert(h->guard.active&&tracked_home_writes==writes); /* Reset not delivered yet */
 memcpy(saved_homes[0],h->guard.summoned,12);check_home_guards(callback_world,GetTickCount64());assert(h->ready);
 unsigned emitted_before=emitted;summon_program(NULL,NULL);
 assert(!h->guard.active&&h->report==SOF_HOME_RESTORED&&tracked_home_writes==writes+1&&emitted==emitted_before);
 assert(!memcmp(original,saved_homes[0],48)&&!memcmp(transform_before,transforms,sizeof transforms)&&states[0][0]==3&&a->status==SOF_STATUS_SUMMONED);
 summon_program(NULL,NULL);assert(tracked_home_writes==writes+1); /* one tracked write only */
 for(unsigned mode=0;mode<19;mode++){
  a=fixture_home_summon();memcpy(original,saved_homes[0],48);summon_program(NULL,NULL);h=home_entry(npcids[0]);assert(h->guard.active);
  memcpy(saved_homes[0],h->guard.summoned,12);
  if(mode==0){float newer=90;memcpy(saved_homes[0],&newer,4);}
  if(mode==1){uint32_t other=99;memcpy(identities[0],&other,4);}
  if(mode==2){memcpy(identities[1],&npcids[0],4);enumerated_actors=2;refresh_residents(callback_world);}
  if(mode==3)residents[0].entity=99;
  if(mode==4)pool.session=8;
  if(mode==5)h->guard.expires_ms=GetTickCount64();
  if(mode==6)loaded(8,NULL);
  if(mode==7)missing_saved_home=true;
  if(mode==8)change_before_home_write=true;
  if(mode==9)sof_native_arm(false);
  if(mode==10)sof_pool_finish(a,SOF_STATUS_FAILED);
  if(mode==11){float invalid=NAN;memcpy(saved_homes[0],&invalid,4);}
  check_home_guards(callback_world,GetTickCount64());
  if(mode==12)h->checked_ms=GetTickCount64()-251;
  if(mode==13)fake_session_id=8;
  if(mode==14)pool.bound_slot=9;
  if(mode==15)authorized=false;
  if(mode==16)server_tick_faulted=true;
  if(mode==17)pool.slot=pool.bound_slot=0x108;
  if(mode==18)pool.slot=pool.bound_slot=0;
  uint8_t before[48];memcpy(before,saved_homes[0],48);writes=tracked_home_writes;
  summon_program(NULL,NULL);
  if(mode==9||mode==10)assert(tracked_home_writes==writes+1&&!memcmp(original,saved_homes[0],48));
  else if(mode==8){float newer[3]={30,40,50};assert(tracked_home_writes==writes+1&&!memcmp(saved_homes[0],newer,12)&&!memcmp(saved_homes[0]+12,before+12,36));}
  else assert(tracked_home_writes==writes&&!memcmp(before,saved_homes[0],48));
  fake_session_id=7;
 }
 /* A transient tracked-writer refusal is retried only within the same claim. */
 a=fixture_home_summon();memcpy(original,saved_homes[0],48);summon_program(NULL,NULL);h=home_entry(npcids[0]);memcpy(saved_homes[0],h->guard.summoned,12);
 check_home_guards(callback_world,GetTickCount64());deny_home_write=true;summon_program(NULL,NULL);assert(h->guard.active);
 deny_home_write=false;check_home_guards(callback_world,GetTickCount64());summon_program(NULL,NULL);assert(!h->guard.active&&!memcmp(saved_homes[0],original,48));
 /* Missing source data refuses Reset; a failed event emission commits no claim. */
 for(unsigned mode=0;mode<3;mode++){
  a=fixture_home_summon();h=home_entry(npcids[0]);unsigned before=emitted;memcpy(original,saved_homes[0],48);
  if(mode==0)missing_saved_home=true;if(mode==1)wrong_saved_size=true;if(mode==2)deny_emit=true;
  summon_program(NULL,NULL);assert(emitted==before&&!h->guard.active&&!memcmp(saved_homes[0],original,48));
  assert(mode==2?a->status==SOF_STATUS_SUMMON_PENDING:a->status==SOF_STATUS_FAILED&&a->failure_reason==SOF_REASON_HOME_UNAVAILABLE);
 }
 /* Do not replace a pending original home on rapid release/reassignment. */
 a=fixture_home_summon();memcpy(original,saved_homes[0],48);summon_program(NULL,NULL);h=home_entry(npcids[0]);memcpy(saved_homes[0],h->guard.summoned,12);
 sof_pool_finish(a,SOF_STATUS_RELEASED);assert(sof_pool_request(&pool,npcids[0],77,GetTickCount64())==SOF_POOL_OK);
 a=sof_pool_find(&pool,npcids[0]);prepare_assignment(callback_world,a,GetTickCount64());assert(a->status==SOF_STATUS_QUEUED&&h->guard.active);
 check_home_guards(callback_world,GetTickCount64());summon_program(NULL,NULL);assert(!memcmp(saved_homes[0],original,48));
 prepare_assignment(callback_world,a,GetTickCount64());assert(a->status==SOF_STATUS_SUMMON_PENDING);summon_program(NULL,NULL);assert(!memcmp(h->guard.original,original,12));
 /* Program read faults unwind the lock without changing a saved component. */
 a=fixture_home_summon();memcpy(original,saved_homes[0],48);injected_fault=6;bool caught=false;
 __try{summon_program(NULL,NULL);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}
 assert(caught&&TryAcquireSRWLockExclusive(&lock));ReleaseSRWLockExclusive(&lock);injected_fault=0;
 assert(!memcmp(original,saved_homes[0],48)&&!home_entry(npcids[0])->guard.active);
 puts("Tracked home preservation checks passed: registered-program writes, later placement/identity/session/load/expiry refusal, disarm/failure cleanup, failed emission, retry and rapid reassignment. No live game used.");
}
static void test_gathering_range_adapter(EmfWorld*w,uint32_t npc){
 const struct {unsigned metres;double x,y;bool allowed;} cases[]={
  {0,6,8,true},{0,6,8.25,false},{10,15,20,false},
  {25,15,20,true},{25,15,20.25,false},{50,30,40,true},{50,30,40.25,false}
 };
 for(size_t i=0;i<sizeof cases/sizeof cases[0];i++){
  sof_pool_reset(&pool,7,8,8,true);
  int64_t point[3]={(int64_t)(cases[i].x*4294967296.0),(int64_t)(cases[i].y*4294967296.0),0};
  memcpy(player_transform,point,sizeof point);
  assert(sof_native_seat_tagged(npc,77,765,cases[i].metres));
  uint64_t now=GetTickCount64();SofAssignment*a=sof_pool_find(&pool,npc);
  prepare_assignment(w,a,now);
  if(cases[i].allowed)assert(a->status==SOF_STATUS_SUMMON_PENDING);
  else assert(a->status==SOF_STATUS_FAILED&&a->failure_reason==SOF_REASON_CHAIR_OUT_OF_RANGE);
  if(cases[i].metres==25)assert(!is_chair(w,77)); /* The F7 cursor still has its own range. */
 }

 const int64_t distant_point[3]={30LL*4294967296LL,30LL*4294967296LL,0};
 memcpy(player_transform,distant_point,sizeof distant_point);
 sof_pool_reset(&pool,7,8,8,true);assert(sof_native_seat_tagged(npc,77,765,50));
 missing_chair_data=true;SofAssignment*a=sof_pool_find(&pool,npc);prepare_assignment(w,a,GetTickCount64());
 assert(a->status==SOF_STATUS_FAILED&&a->failure_reason==SOF_REASON_CHAIR_DATA_MISSING);missing_chair_data=false;

 sof_pool_reset(&pool,7,8,8,true);assert(sof_native_seat_tagged(npc,77,765,50));
 residents[0].spawned=false;a=sof_pool_find(&pool,npc);prepare_assignment(w,a,GetTickCount64());
 assert(a->status==SOF_STATUS_FAILED&&a->failure_reason==SOF_REASON_RESIDENT_MISSING);residents[0].spawned=true;

 sof_pool_reset(&pool,7,8,8,true);memset(player_transform,0,sizeof player_transform);
 uint64_t now=GetTickCount64();
 for(unsigned i=0;i<4;i++){
  assert(sof_pool_request_tagged(&pool,100+i,300+i,now,765,50)==SOF_POOL_OK);
  sof_pool_find(&pool,100+i)->status=SOF_STATUS_SUMMON_PENDING;
 }
 assert(sof_native_seat_tagged(npc,77,765,50));a=sof_pool_find(&pool,npc);
 now=GetTickCount64();
 progress_assignments(w,now);assert(a->status==SOF_STATUS_QUEUED);
 sof_pool_finish(sof_pool_find(&pool,100),SOF_STATUS_FAILED);
 progress_assignments(w,now);assert(a->status==SOF_STATUS_SUMMON_PENDING);
 sof_pool_reset(&pool,7,8,8,true);
}
static void test_guest_relocation(void){
 fixture_natural_seat();
 uint32_t npc=npcids[0];SofGuestMove move={.npc=npc,.entity=42,.session=7};
 int64_t x=8LL*4294967296LL;float one=1;memcpy(move.transform,&x,8);memcpy(move.transform+36,&one,4);
 memcpy(move.original_home,saved_homes[0],12);move.venue_home[0]=8;
 uint8_t original[48];memcpy(original,saved_homes[0],48);
 unsigned before=emitted;
 assert(sof_native_move_guest(&move));assert(!sof_native_move_guest(&move));summon_program(NULL,NULL);
 assert(emitted==before+1&&npc_event[8]==0&&u32(npc_event,12)==npc&&memcmp(npc_event+16,move.transform,56)==0);
 assert(guest_move.visiting.npc==npc);
 HomeEntry*h=home_entry(npc);assert(h->guard.active);memcpy(saved_homes[0],h->guard.summoned,12);
 check_home_guards(callback_world,GetTickCount64());summon_program(NULL,NULL);
 assert(!memcmp(saved_homes[0],original,48)&&emitted==before+1);

 /* A reload can lose the in-memory guard after a Reset updated its anchor. */
 clear_home_guards();refresh_residents(callback_world);
 memcpy(saved_homes[0],move.venue_home,12);
 move.returning=true;x=2LL*4294967296LL;memcpy(move.transform,&x,8);
 assert(sof_native_move_guest(&move));summon_program(NULL,NULL);
 assert(emitted==before+2&&!guest_move.visiting.npc&&h->guard.active);
 memcpy(saved_homes[0],h->guard.summoned,12);
 check_home_guards(callback_world,GetTickCount64());summon_program(NULL,NULL);
 assert(!memcmp(saved_homes[0],original,48)&&emitted==before+2);

 /* A new unrelated native home wins over the interrupted visit record. */
 float newer[3]={100,5,25};memcpy(saved_homes[0],newer,12);
 assert(sof_native_move_guest(&move));summon_program(NULL,NULL);
 assert(emitted==before+2&&!memcmp(saved_homes[0],newer,12));
 puts("Guest relocation checks passed: native Reset payloads for both legs, preserved home, recovery after lost guard, and foreign-home refusal.");
}
static void test_aim_floor(void){
 fixture_natural_seat();
 int64_t camera[3]={0,2LL*4294967296LL,-2LL*4294967296LL};
 float down[4]={.38268343f,0,0,.92387953f};
 memcpy(player_input+40,camera,24);memcpy(player_input+64,down,16);
 SofPoint center;assert(sof_native_aim_floor(&center)&&fabs(center.z)<.001&&center.y==0);
 float level[4]={0,0,0,1};memcpy(player_input+64,level,16);assert(!sof_native_aim_floor(&center));
}
static void test_engine_profiles(void){
 EmfGameBuild b={.size=sizeof b,.known=1,.number=1317040,.sha256=SOF_1317040_SHA256};
 assert(!sof_engine_profile(NULL));
 engine=sof_engine_profile(&b);
 assert(engine==&sof_1317040&&festival_worker_profile());
 b.number=1326332;assert(!sof_engine_profile(&b));
 memcpy(b.sha256,SOF_1326332_SHA256,sizeof b.sha256);
 assert(sof_engine_profile(&b)==&sof_1326332);
 b.sha256[64]='x';assert(!sof_engine_profile(&b));b.sha256[64]=0;
 b.server=1;assert(!sof_engine_profile(&b));b.server=0;
 b.known=0;assert(!sof_engine_profile(&b));b.known=1;
 b.number=1317040;assert(!sof_engine_profile(&b));
 b.number=1326332;
 engine=NULL;assert(!festival_worker_profile());
 engine=sof_engine_profile(&b);
 assert(engine==&sof_1326332&&engine->player_input_size==sizeof player_input&&festival_worker_profile());
 puts("Exact client profiles passed for 1317040 and 1326332. Rejected mismatched, unknown and dedicated builds.");
}
static void test_festival_invalidation(void){
 const SofFestivalMark mark={.npc=3865858997u,.actor=1101,.session=7,.point={100,42,500}};
 for(unsigned mode=0;mode<3;mode++){
  setup();
  sof_native_festival_mark(&mark);assert(festival_marks==1);
  sof_native_festival_mark(&mark);assert(festival_marks==1);
  audience_request=(SofAudienceReaction){.actor=mark.actor,.npc=mark.npc,.session=mark.session};
  if(mode==0)sof_native_arm(false);
  else if(mode==1)sof_native_authorize(7,8,false);
  else loaded(8,NULL);
  assert(!festival_marks&&!audience_request.actor&&!pool.armed);
  sof_native_festival_mark(&mark);assert(!festival_marks);
 }
 puts("Festival marks and queued reactions cleared on disarm, lost authorization and load.");
}
int main(void){
 test_engine_profiles();
 static EmfApi api;api.server_session=fake_session;api.log=forbidden_log;api.notify=fake_notify;g=&api;
 api.world_kind=fake_kind;api.singleton=fake_clock;api.command_reply=fake_reply;api.program_read_other=fake_home_read;api.program_write_other=fake_home_write;
 current_entity_fn=fake_current;original_cursor_near=fake_cursor;original_player_wait=fake_cursor;original_worker=fake_worker;
 entity_reference_fn=fake_reference;read_other_fn=fake_read;registry_fn=fake_registry;field_write_fn=fake_field;enqueue_fn=fake_enqueue;
 native=(SofNative){kernel_current,fake_reserve,fake_target,fake_decision,fake_state,fake_available,fake_hold};setup();
 mode=1;worker_detour(actors[0]);assert(!a_result&&!b_result&&!nested_result&&other_helper);assert(!a_wait&&!b_wait&&!nested_wait&&other_wait);assert(holds[0]==1&&holds[1]==1&&!holds[2]);assert(!cursor_override_helper);
 mode=2;a_entered=CreateEventW(0,TRUE,FALSE,0);b_finished=CreateEventW(0,TRUE,FALSE,0);assert(a_entered&&b_finished);
 HANDLE threads[2]={CreateThread(0,0,run_a,0,0,0),CreateThread(0,0,run_b,0,0,0)};assert(threads[0]&&threads[1]);assert(WaitForMultipleObjects(2,threads,TRUE,5000)==WAIT_OBJECT_0);
 assert(!a_result&&!b_result&&parallel_result&&!a_wait&&!b_wait&&parallel_wait&&!cursor_override_helper);CloseHandle(threads[0]);CloseHandle(threads[1]);CloseHandle(a_entered);CloseHandle(b_finished);
 mode=3;bool caught=false;__try{worker_detour(actors[0]);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}assert(caught&&!cursor_override_helper);assert(cursor_near_detour(actors[0]+8));
 mode=0;sof_pool_release(&pool,npcids[0],false);worker_detour(actors[0]);assert(a_result&&a_wait&&states[0][0]==17);assert(sof_pool_find(&pool,npcids[0])->status==SOF_STATUS_RELEASED);assert(sof_pool_find(&pool,npcids[1])->status==SOF_STATUS_HOLDING);assert(u32(target_data[0],24)==0&&u32(target_data[1],24)==43);
 /* A foreign chair owner is never cleared by our cleanup. */
 uint32_t foreign=99;memcpy(target_data[1]+24,&foreign,4);clear_own_reservation(actors[1],&sof_pool_find(&pool,npcids[1])->request);assert(u32(target_data[1],24)==foreign);
 setup();day_hour=23;worker_detour(actors[0]);assert(a_result&&states[0][0]==17&&sof_pool_find(&pool,npcids[0])->status==SOF_STATUS_BEDTIME);assert(sof_pool_find(&pool,npcids[1])->status==SOF_STATUS_HOLDING);
 setup();SofAssignment*a=sof_pool_find(&pool,npcids[0]);a->status=SOF_STATUS_SEAT_PENDING;a->action=SOF_ACTION_SEAT;a->request.posted_ms=GetTickCount64();day_hour=23;states[0][0]=3;worker_detour(actors[0]);assert(states[0][0]==3&&a->status==SOF_STATUS_BEDTIME);
 setup();a=sof_pool_find(&pool,npcids[0]);a->status=SOF_STATUS_SEAT_PENDING;a->action=SOF_ACTION_SEAT;a->request.posted_ms=GetTickCount64();a->request.seating=a->request.available=a->request.direct_sit=true;states[0][0]=3;native_available_result=false;worker_detour(actors[0]);assert(a->status==SOF_STATUS_FAILED&&a->result==SOF_NATIVE_UNAVAILABLE&&a->failure_reason==SOF_REASON_NATIVE_REFUSED);native_available_result=true;
 setup();assert(sof_native_arm(false));worker_detour(actors[0]);worker_detour(actors[1]);assert(states[0][0]==17&&states[1][0]==17&&!pool.armed);
 setup();sof_native_authorize(7,8,false);worker_detour(actors[0]);worker_detour(actors[1]);assert(states[0][0]==17&&states[1][0]==17&&!pool.armed&&!authorized);
 setup();float invalid_sleep=6;memcpy(commons[0]+80,&invalid_sleep,4);worker_detour(actors[0]);assert(a_result&&states[0][0]==17&&sof_pool_find(&pool,npcids[0])->status==SOF_STATUS_BEDTIME);
 setup();fake_session_id=8;worker_detour(actors[0]);assert(a_result&&a_wait&&!holds[0]);fake_session_id=7;
 assert(!api_calls);
 sof_pool_reset(&pool,7,0x108,8,false);assert(!sof_native_arm(true));assert(!sof_native_select(sof_native_resident_id(0)));assert(!sof_native_seat(sof_native_resident_id(0),77));
 sof_pool_reset(&pool,7,8,8,false);authorized=false;assert(!sof_native_arm(true));assert(!sof_native_select(sof_native_resident_id(0)));assert(!sof_native_seat(sof_native_resident_id(0),77));
 sof_native_authorize(8,8,true);assert(!authorized&&!sof_native_arm(true));sof_native_authorize(7,0x108,true);assert(!authorized&&!sof_native_arm(true));
 sof_native_authorize(7,8,true);assert(authorized&&!pool.armed);assert(sof_native_arm(true));assert(sof_native_select(sof_native_resident_id(0)));assert(sof_native_status().selected_npc_id==sof_native_resident_id(0));
 assert(sof_native_resident_count()>=20);assert(!sof_native_select(1));assert(!sof_native_target_at_cursor(&(SofTargetView){0}));
 assert(!strcmp(sof_native_resident_name(1201801546),"Oswald Anders"));assert(!strcmp(sof_native_resident_name(1637478095),"Visitor"));assert(!strcmp(sof_native_resident_name(1),"unknown"));
 (void)extern_ticks;(void)emitted;
 /* Mock general-world access tests Reset is never emitted for a missing or
  * ambiguous resident. Three duplicates catches accidentally re-enabling #3. */
 api.get_component=fake_component;api.get_template_component=fake_template;api.local_player=fake_player;api.for_each_entity=fake_enumerate;api.emit_event=fake_emit;
 memset(chair_template,0,sizeof chair_template);chair_template[3]=1;memset(chair_transform,0,sizeof chair_transform);float one=1;memcpy(chair_transform+36,&one,4);memset(target_data[0],0,32);target_data[0][0]=1;
 EmfWorld*fake_world=(EmfWorld*)(uintptr_t)1;uint32_t catalogue_npc=sof_native_resident_id(0);day_hour=12;enumerated_actors=0;sof_pool_reset(&pool,7,8,8,true);refresh_residents(fake_world);
 assert(sof_pool_request(&pool,catalogue_npc,77,1000)==SOF_POOL_OK);a=sof_pool_find(&pool,catalogue_npc);prepare_assignment(fake_world,a,1000);assert(a->status==SOF_STATUS_FAILED);summon_program(0,0);assert(!emitted);
 for(int i=0;i<3;i++)memcpy(identities[i],&catalogue_npc,4);enumerated_actors=3;sof_pool_reset(&pool,7,8,8,true);refresh_residents(fake_world);assert(!residents[0].spawned&&resident_counts[0]==3);
 assert(sof_pool_request(&pool,catalogue_npc,77,1000)==SOF_POOL_OK);a=sof_pool_find(&pool,catalogue_npc);prepare_assignment(fake_world,a,1000);assert(a->status==SOF_STATUS_FAILED);summon_program(0,0);assert(!emitted);
 enumerated_actors=1;sof_pool_reset(&pool,7,8,8,true);refresh_residents(fake_world);assert(residents[0].spawned&&!strcmp(residents[0].name,"Rochelle Anders"));assert(sof_pool_request(&pool,catalogue_npc,77,1000)==SOF_POOL_OK);a=sof_pool_find(&pool,catalogue_npc);prepare_assignment(fake_world,a,1000);assert(a->status==SOF_STATUS_SUMMON_PENDING);
 a->deadline_ms=GetTickCount64()+6000;summon_program(0,0);assert(emitted==1&&a->status==SOF_STATUS_SUMMONED);
 /* Distinguish preparation refusal reasons without clearing any chair owner. */
 for(unsigned diagnostic_case=0;diagnostic_case<8;diagnostic_case++){
  sof_pool_reset(&pool,7,8,8,true);target_data[0][0]=1;uint32_t owner=0;memcpy(target_data[0]+24,&owner,4);chair_template[3]=1;memset(player_transform,0,sizeof player_transform);
  missing_chair_template=diagnostic_case==0;missing_chair_data=diagnostic_case==2;missing_chair_transform=diagnostic_case==3;missing_player_position=diagnostic_case==4;
  if(diagnostic_case==1)chair_template[3]=0;
  if(diagnostic_case==5){int64_t far_coordinate=11LL*4294967296LL;memcpy(player_transform,&far_coordinate,8);}
  if(diagnostic_case==6)target_data[0][0]=0;
  if(diagnostic_case==7){owner=99;memcpy(target_data[0]+24,&owner,4);}
  const unsigned expected[]={SOF_REASON_CHAIR_TEMPLATE_MISSING,SOF_REASON_NOT_SEATING,SOF_REASON_CHAIR_DATA_MISSING,SOF_REASON_CHAIR_TRANSFORM_MISSING,SOF_REASON_PLAYER_POSITION_MISSING,SOF_REASON_CHAIR_OUT_OF_RANGE,SOF_REASON_CHAIR_UNAVAILABLE,SOF_REASON_CHAIR_CLAIMED};
  assert(sof_pool_request(&pool,catalogue_npc,77,1000)==SOF_POOL_OK);a=sof_pool_find(&pool,catalogue_npc);prepare_assignment(fake_world,a,1000);
  assert(a->status==SOF_STATUS_FAILED&&a->result==SOF_NATIVE_UNAVAILABLE&&a->failure_reason==expected[diagnostic_case]);
  if(diagnostic_case==5)assert(a->diagnostic.player_distance==11);
  assert(u32(target_data[0],24)==owner&&emitted==1);
 }
 /* General-tick logging consumes only its pending log result, not the UI result. */
 progress_assignments(fake_world,1001);SofAssignmentView diagnostic_rows[2];assert(sof_native_assignments(diagnostic_rows,2)==1);
 assert(a->result==-1&&a->last_result==SOF_NATIVE_UNAVAILABLE&&diagnostic_rows[0].result==SOF_NATIVE_UNAVAILABLE&&diagnostic_rows[0].failure_reason==SOF_REASON_CHAIR_CLAIMED);
 assert(strstr(sof_native_failure_reason(diagnostic_rows[0].failure_reason),"reserved")&&u32(target_data[0],24)==99);
 missing_chair_template=missing_chair_data=missing_chair_transform=missing_player_position=false;memset(player_transform,0,sizeof player_transform);uint32_t no_owner=0;memcpy(target_data[0]+24,&no_owner,4);
 test_gathering_range_adapter(fake_world,catalogue_npc);
 /* An unchanged cached staff item must not undo explicit UI selection. */
 observed_staff_npc=0;uint32_t staff_item=sof_staff_npcs[0].item;memcpy(staff_cursor+48,&staff_item,4);watch_staff(fake_world);assert(staff_npc_id==sof_staff_npcs[0].npc);
 assert(sof_native_select(sof_staff_npcs[1].npc));watch_staff(fake_world);assert(staff_npc_id==sof_staff_npcs[1].npc);
 staff_item=sof_staff_npcs[2].item;memcpy(staff_cursor+48,&staff_item,4);watch_staff(fake_world);assert(staff_npc_id==sof_staff_npcs[2].npc);
 memset(staff_cursor,0,sizeof staff_cursor);watch_staff(fake_world);assert(!observed_staff_npc);staff_item=sof_staff_npcs[0].item;memcpy(staff_cursor+48,&staff_item,4);watch_staff(fake_world);assert(staff_npc_id==sof_staff_npcs[0].npc);
 /* Hint observation is read-only, including while controls are disarmed. */
 callback_world=fake_world;memset(staff_cursor,0,sizeof staff_cursor);
 assert(sof_native_staff_choice()==0);
 staff_item=sof_staff_npcs[0].item;memcpy(staff_cursor+48,&staff_item,4);
 SofAssignmentPool before_hint=pool;uint32_t selection_before_hint=staff_npc_id;
 assert(sof_native_staff_choice()==sof_staff_npcs[0].npc);
 assert(memcmp(&pool,&before_hint,sizeof pool)==0&&staff_npc_id==selection_before_hint);
 memset(staff_cursor,0,sizeof staff_cursor);staff_item=sof_staff_npcs[1].item;memcpy(staff_cursor+28,&staff_item,4);
 assert(sof_native_staff_choice()==sof_staff_npcs[1].npc);
 SofTargetView hint_chair={0};assert(!sof_native_hovered_chair(&hint_chair));
 uint32_t hovered=77;memcpy(staff_cursor+72,&hovered,4);chair_template[3]=1;
 pool.armed=false;assert(sof_native_hovered_chair(&hint_chair)&&hint_chair.entity==77);
 const uint32_t actor=programs[0].entity,prior_target=u32(commons[0],64);const uint8_t prior_state=states[0][0];
 memcpy(staff_cursor+72,&actor,4);memcpy(commons[0]+64,&hovered,4);states[0][0]=9;
 memcpy(target_data[0]+24,&actor,4);
 assert(sof_native_hovered_chair(&hint_chair)&&hint_chair.entity==77&&hint_chair.owner==actor);
 pool.armed=true;assert(sof_native_target_at_cursor(&hint_chair)&&hint_chair.entity==77);pool.armed=false;
 states[0][0]=3;assert(!sof_native_hovered_chair(&hint_chair));
 states[0][0]=9;memcpy(target_data[0]+24,&no_owner,4);assert(!sof_native_hovered_chair(&hint_chair));
 memcpy(commons[0]+64,&prior_target,4);states[0][0]=prior_state;
 memcpy(staff_cursor+72,&hovered,4);
 assert(!pool.armed);authorized=false;assert(!sof_native_hovered_chair(&hint_chair));authorized=true;
 callback_world=NULL;assert(sof_native_staff_choice()==0);callback_world=fake_world;
 memset(staff_cursor,0,sizeof staff_cursor);
 test_alignment_trial();

 test_release_observation();test_worker_observation();test_worker_window();test_availability_at_attempt();test_scoped_distance();test_own_reservation_inspection();test_manual_seat_bridge();test_native_handoffs();test_captured_native_lease();test_idle_roster_scans();test_tick_fault_cleanup();test_portable_authorization();test_readonly_handoff_inspection();test_readonly_home_inspection();test_tracked_home_preservation();test_guest_relocation();test_aim_floor();loaded(8,0);assert(!pool.armed&&!pool.session&&!staff_npc_id&&!authorized);
 test_festival_invalidation();
 puts("Adapter checks passed: owned actors, nested/parallel workers, release/bedtime, foreign leases, configured Local9, unbound/Steam refusal; injected tick/handoff/summon faults unlock, disarm and recover only after reload. No game process used.");return 0;
}

void sof_native_external_prepare(void){}
bool sof_native_external_needs_roster(void){return roster_requested;}
