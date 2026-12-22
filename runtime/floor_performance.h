#ifndef SOF_FLOOR_PERFORMANCE_H
#define SOF_FLOOR_PERFORMANCE_H
typedef struct {size_t slot;uint32_t key,value,state;} BandInput;
typedef struct {
 uint32_t actor,prop,phase;uint64_t started,last_present,leaving;int64_t prop_spawn_time;
 BandInput inputs[2];
 volatile LONG64 render_pair;
} BandPerformance;

#define FESTIVAL_GUID(last) {0xd6,4,0x7c,3,0xf8,0x6e,0x97,0x4e,0x95,0xb9,0x64,0xe0,0x5e,0x23,0x6a,last}
typedef struct {
 uint8_t graph[16],visual[16],tag[16],hand;
 uint32_t intro,loop,outro;
 double across,forward;
} FloorPart;
/* Slot order matches the audio stems and the chair roster, starting with flute. */
static const FloorPart floor_parts[]={
 {FESTIVAL_GUID(0x27),FESTIVAL_GUID(0x28),FESTIVAL_GUID(0x29),9,689410865u,46040911u,255090430u, 2.8,1.8},
 {FESTIVAL_GUID(0x21),FESTIVAL_GUID(0x22),FESTIVAL_GUID(0x23),8,900479111u,1821787560u,3142122920u, 1.6,0},
 {FESTIVAL_GUID(0x24),FESTIVAL_GUID(0x25),FESTIVAL_GUID(0x26),8,2406447114u,457303476u,2164001152u,-1.6,0},
 {FESTIVAL_GUID(0x2a),FESTIVAL_GUID(0x2b),FESTIVAL_GUID(0x2c),8,376472997u,1292116090u,1980477737u,-2.8,1.8}
};
#undef FESTIVAL_GUID
static BandPerformance performances[SOF_BAND_COUNT-1];

static void render_instrument(EmfWorld*w,unsigned index){
 const FloorPart*part=&floor_parts[index];
 uint64_t pair=(uint64_t)InterlockedCompareExchange64(&performances[index].render_pair,0,0);
 if(!pair)return;
 const EmfApi*api=sof_native_api();
 if(!api||api->world_kind(w)!=EMF_WORLD_CLIENT)return;
 uint32_t prop=(uint32_t)pair,actor=(uint32_t)(pair>>32);
 const void*tag=read_component(w,1507595773u,prop,16,true);
 const uint8_t*link=read_component(w,2047873679u,prop,8,false);
 const uint8_t*graph=read_component(w,3770689054u,actor,40,true);
 if(!tag||memcmp(tag,part->tag,16)||!link||memcmp(link,&actor,4)||!graph||memcmp(graph,part->graph,16))return;
 uint8_t*slot=read_component(w,156636214u,prop,48,false);
 if(!slot||slot[41]!=part->hand)return;
 uint32_t parent;memcpy(&parent,slot+44,4);
 if(!parent)memcpy(slot+44,&actor,4);
}
static void band_render(EmfWorld*w,void*unused){
 (void)unused;
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++)render_instrument(w,i);
}
static uint32_t band_u32(const uint8_t*bytes,size_t at){
 uint32_t value;memcpy(&value,bytes+at,sizeof value);return value;
}
static void band_set_u32(uint8_t*bytes,size_t at,uint32_t value){memcpy(bytes+at,&value,sizeof value);}
static bool band_input(const uint8_t*bytes,BandInput*out){
 size_t empty=0;
 for(size_t at=360;at<392;at+=8){
  uint32_t key=band_u32(bytes,at);
  if(key==1563163402u){empty=at;break;}
  if(!key&&!empty)empty=at;
 }
 if(!empty)return false;
 *out=(BandInput){empty,band_u32(bytes,empty),band_u32(bytes,empty+4),band_u32(bytes,556)};return true;
}
static bool band_actor(EmfWorld*w,uint32_t id,unsigned index){
 if(!id)return false;
 const uint8_t*g=read_component(w,3770689054u,id,40,true);
 const uint8_t*n=read_component(w,SOF_NPC_TEMPLATE_HASH,id,SOF_NPC_TEMPLATE_SIZE,true);
 return g&&n&&band_u32(n,0)==sof_band_defaults[index+1].resident&&!memcmp(g,floor_parts[index].graph,16);
}
static bool remove_instrument(EmfWorld*w,BandPerformance*performance){
 if(!performance->prop)return true;
 const void*stamp=read_component(w,1480156067u,performance->prop,8,false);
 const uint8_t*link=read_component(w,2047873679u,performance->prop,8,false);
 if(stamp&&!memcmp(stamp,&performance->prop_spawn_time,8)&&link&&band_u32(link,0)==performance->actor&&link[4]==1){
  if(!ctl.api->destroy(w,performance->prop))return false;
  if(ctl.api->log)ctl.api->log("resident_controls","Released instrument prop=%u",performance->prop);
 }
 performance->prop=0;return true;
}
static uint32_t spawn_instrument(EmfWorld*w,uint32_t actor,BandPerformance*performance,const FloorPart*part){
 const uint8_t*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,actor,56,false);
 if(!t||!ctl.api->spawn_ex||!ctl.api->destroy||!ctl.api->ecs_time_ns)return 0;
 performance->prop_spawn_time=ctl.api->ecs_time_ns(w);
 if(performance->prop_spawn_time<=0)return 0;
 int64_t xyz[3];memcpy(xyz,t,sizeof xyz);SofPoint at=fixed_position(xyz);
 uint8_t link[8]={0},attachment[112]={0};float unit=1;
 band_set_u32(link,0,actor);link[4]=1;
 memcpy(attachment+36,&unit,4);attachment[41]=part->hand;band_set_u32(attachment,44,actor);
 memcpy(attachment+48,t,56);
 const EmfComponentInit components[]={{2047873679u,sizeof link,link},{1125062189u,sizeof attachment,attachment},
  {1480156067u,sizeof performance->prop_spawn_time,&performance->prop_spawn_time}};
 return ctl.api->spawn_ex(w,part->visual,at.x,at.y,at.z,components,3);
}
static void stop_performance(EmfWorld*w,unsigned index){
 BandPerformance*performance=&performances[index];
 if(!performance->actor)return;
 InterlockedExchange64(&performance->render_pair,0);
 if(band_actor(w,performance->actor,index)){
  uint8_t*inputs[]={read_component(w,3008736694u,performance->actor,1104,false),read_component(w,4053133051u,performance->actor,568,false)};
  for(size_t i=0;i<2;i++){
   uint8_t*b=inputs[i];BandInput old=performance->inputs[i];if(!b||!old.slot)continue;
   if(band_u32(b,old.slot)==1563163402u&&band_u32(b,old.slot+4)==performance->phase){
    band_set_u32(b,old.slot,old.key);band_set_u32(b,old.slot+4,old.value);
   }
   if(band_u32(b,556)==performance->phase){band_set_u32(b,556,old.state);band_set_u32(b,560,band_u32(b,560)+1);}
  }
 }
 if(remove_instrument(w,performance))memset(performance,0,offsetof(BandPerformance,render_pair));
 else performance->leaving=1;
}
static void tick_performance(EmfWorld*w,unsigned index,uint32_t wanted,uint64_t now){
 BandPerformance*performance=&performances[index];
 const FloorPart*part=&floor_parts[index];
 if(!performance->actor&&!wanted)return;
 uint32_t actor=performance->actor?performance->actor:wanted;
 if(!band_actor(w,actor,index)){stop_performance(w,index);return;}
 uint8_t*inputs[]={read_component(w,3008736694u,actor,1104,false),read_component(w,4053133051u,actor,568,false)};
 if(!inputs[0]||!inputs[1]){stop_performance(w,index);return;}
 if(!performance->actor){
  if(!band_input(inputs[0],&performance->inputs[0])||!band_input(inputs[1],&performance->inputs[1]))return;
  performance->actor=actor;performance->started=now;
  performance->prop=spawn_instrument(w,actor,performance,part);
  if(!performance->prop){memset(performance,0,offsetof(BandPerformance,render_pair));return;}
  InterlockedExchange64(&performance->render_pair,((uint64_t)actor<<32)|performance->prop);
  if(ctl.api->log)ctl.api->log("resident_controls","%s performance actor=%u prop=%u",sof_band_defaults[index+1].instrument,actor,performance->prop);
 }
 if(wanted==actor&&!performance->leaving)performance->last_present=now;
 else if(!performance->leaving&&now-performance->last_present>750)performance->leaving=now;
 if(performance->leaving&&now-performance->leaving>=834){stop_performance(w,index);return;}
 uint32_t phase=performance->leaving?part->outro:now-performance->started<1167?part->intro:part->loop;
 for(size_t i=0;i<2;i++){
  uint8_t*b=inputs[i];size_t slot=performance->inputs[i].slot;
  uint32_t key=band_u32(b,slot);if(key&&key!=1563163402u){stop_performance(w,index);return;}
  band_set_u32(b,slot,1563163402u);band_set_u32(b,slot+4,phase);band_set_u32(b,556,phase);
  if(phase!=performance->phase)band_set_u32(b,560,band_u32(b,560)+1);
 }
 performance->phase=phase;
}
static void stop_band(EmfWorld*w){
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++)stop_performance(w,i);
}
static void reset_band_session(void){
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++){
  InterlockedExchange64(&performances[i].render_pair,0);
  memset(&performances[i],0,offsetof(BandPerformance,render_pair));
 }
}
#endif
