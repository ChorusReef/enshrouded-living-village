#ifndef SOF_AUDIENCE_REACTION_H
#define SOF_AUDIENCE_REACTION_H
/* Local server only, on verified client builds. Keep no game pointers. The controller selects one
 * idle audience member. The existing NPC worker can veto it again after the
 * native update. No social target, NpcCommon sequence, pose or FX is forced. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "vendor/emf_api.h"
#include "engine_build.h"

typedef struct {
 uint32_t npc,actor,key,session;
 int64_t stamp,start;
 uint8_t call;
 bool playing,stationary;
} SofAudienceReaction;

static inline uint32_t sof_audience_happy(uint32_t npc){
 /* Stock positive reaction from each modular resident's own pool. Stage
  * performers and conductors are excluded separately by the controller. */
 switch(npc){
 case 1095951179u:return 547252773u;  /* Researcher */
 case 4192796482u:return 2802210417u; /* Fisherman */
 case 2797365275u:return 2305850397u; /* Trader */
 case 210448717u: case 1497472537u: case 1551167056u: case 1779249664u:
 case 2051296717u: case 2228043345u: case 2327016443u: case 2884455235u:
 case 3851040981u: case 3865858997u: case 1633192162u: case 1640210983u:
 case 1669027340u: case 1731045065u: case 2031808579u: case 2159156280u:
 case 3159593666u:return 2639941554u; /* Townfolk */
 default:return 0;
 }
}
static inline bool sof_audience_supported(uint32_t npc){return sof_audience_happy(npc)!=0;}
static inline uint32_t sof_reaction_id(const uint8_t*p){
 uint32_t id;memcpy(&id,p,4);return id;
}
static inline void sof_reaction_bytes(const SofAudienceReaction*t,uint8_t out[368]){
 /* ActionSequenceTriggerContext, compared bytewise with the game's own
  * resident request builder. The trigger is legal only on a free actor. */
 memset(out,0,368);
 memcpy(out,&t->key,4);memcpy(out+8,&t->start,8);memcpy(out+16,&t->actor,4);
 out[20]=t->call;out[24]=24;out[26]=57;
}
/* Shared with the chair queue and route callback. A resident can pick up a
 * job or start a dialogue between the controller decision and execution. */
static inline bool sof_audience_idle(const uint8_t*state,const uint8_t*common,const uint8_t*dialog,
                                     const uint8_t*actor,bool wake,bool stationary){
 /* The temporary zero-range stage view sets wasPaused even on idle guests.
  * This exception is only for the non-moving reaction, never seating or travel. */
 if(!state||!common||!dialog||!actor||(state[121]&&(!stationary||state[121]!=1))||
    sof_reaction_id(state+8)||state[12]>1)return false;
 if(dialog[8]||dialog[73]||sof_reaction_id(dialog+4))return false;
 if(wake&&state[0]==8)return true; /* approved gathering bedtime override only */
 return (state[0]==3||state[0]==7||state[0]==13)&&(state[2]==0||state[2]==1||state[2]==7)&&
        !sof_reaction_id(common+64)&&!(actor[433]&1u);
}
static inline bool sof_audience_unoccupied(const uint8_t*state,const uint8_t*common,const uint8_t*dialog,
                                           const uint8_t*actor,bool wake){
 return sof_audience_idle(state,common,dialog,actor,wake,false);
}
static inline bool sof_reaction_free(const uint8_t*state,const uint8_t*common,const uint8_t*dialog,
                                     const uint8_t*actor,const uint8_t*input,bool stationary){
 static const uint8_t zero[368]={0};
 if(!input||!sof_audience_idle(state,common,dialog,actor,false,stationary))return false;
 if((common[0]&11u)||memcmp(common+1660,zero,16))return false;
 uint64_t flags;memcpy(&flags,actor+3064,8);
 const uint64_t busy=(UINT64_C(1)<<7)|(UINT64_C(15)<<9)|(UINT64_C(1)<<23)|
                     (UINT64_C(1)<<24)|(UINT64_C(1)<<36)|(UINT64_C(1)<<56);
 if((flags&busy)||input[377]||sof_reaction_id(input+392))return false;
 return !memcmp(input+8,zero,sizeof zero);
}

#ifndef SOF_AUDIENCE_MOCK
/* Queued and withdrawn under the existing worker lock. Called on the server
 * tick only. Passing cancel=true never writes to an actor. */
bool sof_native_audience_queue(EmfWorld*w,const SofAudienceReaction*t,bool cancel);
#endif

static inline uint8_t*sof_reaction_component(const EmfApi*api,EmfWorld*w,uint32_t e,uint32_t hash,uint64_t expected){
 uint64_t size=0;uint8_t*p=api->get_component(w,hash,e,&size);
 return size==expected?p:NULL;
}
static inline bool sof_reaction_identity(const EmfApi*api,EmfWorld*w,SofAudienceReaction*t){
 if(!w||!api||!api->get_template_component||!api->get_component||!t->actor||
    (api->world_kind&&api->world_kind(w)!=EMF_WORLD_SERVER))return false;
 uint64_t n=0;
 const uint8_t*tpl=api->get_template_component(w,SOF_NPC_TEMPLATE_HASH,t->actor,&n);
 if(!tpl||n!=SOF_NPC_TEMPLATE_SIZE||sof_reaction_id(tpl)!=t->npc||tpl[52]!=1)return false;
 /* Ordinary resident templates can omit SpawnTime. Require exact session,
  * template and entity in all cases, and preserve any observed spawn stamp. */
 uint32_t session=api->server_session?api->server_session():0;
 n=0;const uint8_t*stamp=api->get_component(w,1480156067u,t->actor,&n);
 if(stamp&&n!=8)return false;
 int64_t value=0;if(stamp)memcpy(&value,stamp,8);
 if(value<0||(t->start&&(value!=t->stamp||session!=t->session)))return false;
 t->session=session;t->stamp=value;return true;
}
static inline bool sof_audience_request(const EmfApi*api,EmfWorld*w,uint32_t npc,uint32_t actor,SofAudienceReaction*t,bool stationary){
 SofAudienceReaction q={.npc=npc,.actor=actor,.key=sof_audience_happy(npc),.stationary=stationary};
 if(!t||t->actor||!q.key||!sof_reaction_identity(api,w,&q)||!api->ecs_time_ns||
    (api->villager_moving&&api->villager_moving(w,actor)))return false;
 uint8_t*input=sof_reaction_component(api,w,actor,1547464152u,456);
 if(!sof_reaction_free(sof_reaction_component(api,w,actor,SOF_NPC_DYNAMIC_HASH,SOF_NPC_DYNAMIC_SIZE),
                       sof_reaction_component(api,w,actor,SOF_NPC_COMMON_HASH,SOF_NPC_COMMON_SIZE),
                       sof_reaction_component(api,w,actor,645485508u,96),
                       sof_reaction_component(api,w,actor,10390324u,3832),input,stationary))return false;
 q.start=api->ecs_time_ns(w);if(q.start<=0)return false;
 q.call=input[376];
#ifdef SOF_AUDIENCE_MOCK
 /* Controller-only harness. Adapter tests exercise the real worker separately. */
 sof_reaction_bytes(&q,input+8);
#else
 if(!sof_native_audience_queue(w,&q,false))return false;
#endif
 *t=q;return true;
}
static inline bool sof_audience_begin(const EmfApi*api,EmfWorld*w,uint32_t npc,uint32_t actor,SofAudienceReaction*t){
 return sof_audience_request(api,w,npc,actor,t,false);
}
static inline void sof_audience_cancel(const EmfApi*api,EmfWorld*w,SofAudienceReaction*t){
 if(!t||!t->actor)return;
#ifndef SOF_AUDIENCE_MOCK
 sof_native_audience_queue(w,t,true);
#endif
 /* Only an exact, still unconsumed trigger belongs to us. Playback is short
  * and non-looping. Native completion, cancellation or a new action owns it. */
 if(sof_reaction_identity(api,w,t)){
  uint8_t*input=sof_reaction_component(api,w,t->actor,1547464152u,456);
  uint8_t ours[368];sof_reaction_bytes(t,ours);
  if(input&&!memcmp(input+8,ours,sizeof ours))memset(input+8,0,sizeof ours);
 }
 *t=(SofAudienceReaction){0};
}
static inline bool sof_audience_pending(const EmfApi*api,EmfWorld*w,SofAudienceReaction*t){
 if(!t||!t->actor)return false;
 if(sof_reaction_identity(api,w,t)&&api->ecs_time_ns){
  int64_t now=api->ecs_time_ns(w);
  if(now>=t->start&&now-t->start<INT64_C(4500000000)){
   const uint8_t*actor=sof_reaction_component(api,w,t->actor,10390324u,3832);
   if(actor&&(actor[433]&1u)){
    uint8_t ours[368];sof_reaction_bytes(t,ours);
    /* Compare all four named runtime fields, ignoring padding. */
    if(sof_reaction_id(actor+3080)==t->key&&!memcmp(actor+3088,ours+8,13)){
     t->playing=true;return true;
    }
   }else if(actor&&!t->playing&&now-t->start<INT64_C(650000000))return true;
  }
 }
 sof_audience_cancel(api,w,t);return false;
}
#endif
