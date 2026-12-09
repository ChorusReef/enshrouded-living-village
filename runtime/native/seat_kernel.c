#include "seat_kernel.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

static void *pointer_at(const void *p,size_t offset){void *result=0;memcpy(&result,(const uint8_t*)p+offset,sizeof result);return result;}
static uint32_t u32_at(const void *p,size_t offset){uint32_t result;memcpy(&result,(const uint8_t*)p+offset,4);return result;}
static bool functions_present(const SofNative *f){return f&&f->current_entity&&f->reserve&&f->set_target&&f->set_decision&&f->set_state&&f->is_available;}
static bool finite_point(SofPoint p){return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z);}
bool sof_alignment_trial_tolerance(SofPoint current,SofPoint target,float original,float*out){
 if(out)*out=0;
 if(!out||!finite_point(current)||!finite_point(target)||!isfinite(original)||fabsf(original-.1f)>.000001f)return false;
 double x=current.x-target.x,y=current.y-target.y,z=current.z-target.z,d=x*x+y*y+z*z;
 /* Test the nearly aligned vertical boundary missed by the retired .13
  * horizontal-band experiment. Never relax a distant approach or a large jump. */
 if(x*x+z*z>.025*.025||fabs(y)>.15||d<.1*.1||d>=.15*.15)return false;
 *out=.15f;return true;
}
unsigned sof_availability_reason(const SofAvailabilityTrace*t){
 if(!t||!t->called)return SOF_AVAIL_UNOBSERVED;
 if(t->accepted)return SOF_AVAIL_ACCEPTED;
 const SofAvailabilitySnapshot*b=&t->before,*a=&t->after;
 if(!b->observed||!a->observed||!t->actor)return SOF_AVAIL_UNOBSERVED;
 /* Compare named fields, never padding or pointers. */
 if(b->template_present!=a->template_present||b->template_enabled!=a->template_enabled||
    b->dynamic_present!=a->dynamic_present||b->available!=a->available||b->owner!=a->owner||
    b->offsets!=a->offsets||b->offset_stamp_ns!=a->offset_stamp_ns||b->cache_current!=a->cache_current)return SOF_AVAIL_CHANGED;
 if(b->template_present&&!b->template_enabled)return SOF_AVAIL_TEMPLATE_DISABLED;
 if(!b->dynamic_present)return SOF_AVAIL_DYNAMIC_MISSING;
 if(!b->available)return SOF_AVAIL_UNAVAILABLE;
 if(b->owner&&b->owner!=t->actor)return SOF_AVAIL_FOREIGN_OWNER;
 if(b->cache_current&&!b->offsets)return SOF_AVAIL_EMPTY_CURRENT_CACHE;
 return SOF_AVAIL_UNEXPLAINED;
}
const char* sof_availability_reason_name(unsigned reason){
 static const char*const names[]={"not-observed","accepted","inputs-changed","template-disabled","dynamic-missing","unavailable","foreign-owner","empty-current-offset-cache","unexplained"};
 return reason<sizeof names/sizeof names[0]?names[reason]:"unknown";
}
bool sof_seat_leash_radius(SofPoint position,SofPoint home,float target_radius,float bed_radius,float*out){
 if(out)*out=0;
 if(!out||!finite_point(position)||!finite_point(home)||!isfinite(target_radius)||!isfinite(bed_radius)||target_radius<0||bed_radius<0)return false;
 double dx=position.x-home.x,dy=position.y-home.y,dz=position.z-home.z;
 double distance=sqrt(dx*dx+dy*dy+dz*dz),native_radius=fmax((double)target_radius,(double)bed_radius);
 /* Bound malformed coordinates; one million metres is far beyond the supported
  * map. Two metres of headroom cover native float conversions and its +1 test. */
 if(!isfinite(distance)||distance>1000000.0||distance<=native_radius+1.0)return false;
 float radius=(float)(distance+2.0);if(!isfinite(radius)||radius<=native_radius)return false;
 *out=radius;return true;
}

enum SofResult sof_begin_seat(void *ctx,const SofSeatRequest *r,uint32_t session,uint64_t now,const SofNative *f){
 if(!r||r->session!=session)return SOF_WRONG_SESSION;
 if(now<r->posted_ms||now-r->posted_ms>250)return SOF_STALE;
 if(!ctx||!functions_present(f)||!r->npc||!r->npc_id||!r->chair||r->npc==r->chair||!finite_point(r->chair_position))return SOF_INVALID;
 if(!r->seating||!r->available||(r->owner&&r->owner!=r->npc))return SOF_INVALID;
 const uint8_t *state=pointer_at(ctx,0x1b0),*identity=pointer_at(ctx,0x450),*transform=pointer_at(ctx,0x168);
 if(!state||!identity||!transform||f->current_entity(ctx)!=r->npc||u32_at(identity,0)!=r->npc_id)return SOF_INVALID;
 /* Leave sleep, conversations, work, sitting and other active interactions alone. */
 if(state[0]!=3&&state[0]!=7&&state[0]!=13&&!(r->direct_sit&&state[0]==14))return SOF_BUSY;
 int64_t pos[3];memcpy(pos,transform,sizeof pos);
 const double dx=(double)pos[0]/4294967296.0-r->chair_position.x;
 const double dy=(double)pos[1]/4294967296.0-r->chair_position.y;
 const double dz=(double)pos[2]/4294967296.0-r->chair_position.z;
 if(dx*dx+dy*dy+dz*dz>100.0)return SOF_OUT_OF_RANGE;
 /* The engine considers validOffsetsMask only while its 20-second cache is current.
  * An unconditional mask!=0 test incorrectly rejects uncalculated/expired seats. */
 if(!f->is_available(ctx,&r->chair))return SOF_NATIVE_UNAVAILABLE;
 if(!f->reserve(ctx,r->npc,r->chair))return SOF_RESERVE_FAILED;
 /* These calls use the engine's tracked transitions, including exit/entry code.
  * Never poke state bytes, teleport, alter home/bed or force an animation. */
 f->set_target(ctx,&r->chair);
 f->set_decision(ctx,2); /* WantsToSitDown */
 f->set_state(ctx,r->direct_sit?9:6); /* Explicit summon test enters native Sitting directly. */
 return SOF_OK;
}

bool sof_release_seat(void *ctx,const SofSeatRequest *r,uint32_t session,const SofNative *f){
 return sof_release_seat_traced(ctx,r,session,f,NULL);
}
bool sof_release_seat_traced(void *ctx,const SofSeatRequest *r,uint32_t session,const SofNative *f,SofReleaseTrace*out){
 SofReleaseTrace local={.state=255,.reason=SOF_RELEASE_INVALID_CONTEXT};if(!out)out=&local;*out=local;
 if(!ctx||!r||!functions_present(f))return false;
 if(session!=r->session){out->reason=SOF_RELEASE_SESSION_CHANGED;return false;}
 if(f->current_entity(ctx)!=r->npc){out->reason=SOF_RELEASE_ACTOR_CHANGED;return false;}
 const uint8_t *state=pointer_at(ctx,0x1b0),*common=pointer_at(ctx,0x300),*identity=pointer_at(ctx,0x450);
 if(!state||!common||!identity){out->reason=SOF_RELEASE_COMPONENT_MISSING;return false;}
 if(u32_at(identity,0)!=r->npc_id){out->reason=SOF_RELEASE_IDENTITY_CHANGED;return false;}
 out->observed=true;out->state=state[0];out->target=u32_at(common,0x40);
 if(state[0]!=6&&state[0]!=9){out->reason=SOF_RELEASE_OTHER_ACTIVITY;return false;}
 if(out->target!=r->chair){out->reason=SOF_RELEASE_OTHER_TARGET;return false;}
 f->set_state(ctx,17); /* FinishTask owns sequence and occupancy cleanup. Reset is NOT used. */
 out->reason=SOF_RELEASE_FINISH_TASK;
 return true;
}
const char* sof_release_check_name(unsigned reason){
 static const char*const names[]={"not-checked","invalid-context","session-changed","actor-changed","component-missing","identity-changed","other-activity","other-target","finish-task"};
 return reason<sizeof names/sizeof names[0]?names[reason]:"unknown";
}

bool sof_hold_seat(void *ctx,const SofSeatRequest *r,uint32_t session,bool bedtime,const SofNative *f){
 if(!ctx||!r||!functions_present(f)||!f->refresh_sit_timer||bedtime||r->session!=session||f->current_entity(ctx)!=r->npc)return false;
 const uint8_t*state=pointer_at(ctx,0x1b0),*common=pointer_at(ctx,0x300),*identity=pointer_at(ctx,0x450);
 if(!state||!common||!identity||state[0]!=9||u32_at(common,0x40)!=r->chair||u32_at(identity,0)!=r->npc_id)return false;
 f->refresh_sit_timer(ctx);return true;
}

bool sof_sleep_window(double hour,double sleep_hour,double wake_hour){
 /* Unknown clock/schedule releases manual control; never block native bedtime. */
 if(!isfinite(hour)||!isfinite(sleep_hour)||!isfinite(wake_hour)||hour<0||hour>=24||sleep_hour<0||sleep_hour>=24||wake_hour<0||wake_hour>=24||sleep_hour==wake_hour)return true;
 if(sleep_hour>wake_hour)return hour>=sleep_hour||hour<wake_hour;
 return hour>=sleep_hour&&hour<wake_hour;
}

bool sof_cursor_override(void *ctx,const SofSeatRequest*r,uint32_t session,uint16_t world_slot,uint16_t bound_slot,bool enabled,const SofNative*f){
 if(!enabled||!world_slot||world_slot>255||world_slot!=bound_slot||!ctx||!r||!f||!f->current_entity||r->session!=session||f->current_entity(ctx)!=r->npc)return false;
 const uint8_t*state=pointer_at(ctx,0x1b0),*common=pointer_at(ctx,0x300),*identity=pointer_at(ctx,0x450);
 return state&&common&&identity&&(state[0]==6||state[0]==9)&&u32_at(common,0x40)==r->chair&&u32_at(identity,0)==r->npc_id;
}
