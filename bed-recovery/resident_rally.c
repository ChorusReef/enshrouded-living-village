#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <math.h>
#include <string.h>
#include "emf_api.h"
#include "../runtime/native/engine_build.h"
#include "world_binding.h"

typedef struct {double x,y,z;} Point;
typedef struct {
    unsigned state,decision,walker,result;
    uint32_t bed,owner,reservation,target,result_tick,tries,unstuck;
    int64_t query_time;
    Point pos,bed_pos,path_target;
    unsigned char home[17],bed_shape[28];
    float sleep_hour,wake_hour,radius;
    bool pending_finish;
} Sample;
typedef struct {
    uint32_t entity,npc,session,altar;
    bool seen,approaching,failed,night_used,slept,wake_used,pose_known;
    bool reached_pad,walked_after_pad; int verifying;
    Sample prev;
    Point pose,landing,floor;
    bool have_floor,exit_failed,morning_query;
    uint32_t floor_query,talk_player;
    unsigned talk_probes,morning_probes,morning_moves;
    float end_sign;
    ULONGLONG next_attempt;
    ULONGLONG interaction_at;
    ULONGLONG issue,woke;
    unsigned requests,failures;
} Resident;
/* Queries retain a Resident pointer. Grow the pointer list, keeping resident
   storage stable across discovery and world changes. Reuse cleared slots. */
static Resident **residents;
static size_t resident_count,resident_capacity;
static Resident *add_slot(void){
    if(resident_count==resident_capacity){
        size_t capacity=resident_capacity?resident_capacity*2:32;
        if(capacity<=resident_capacity || capacity>SIZE_MAX/sizeof *residents)return NULL;
        Resident **grown=realloc(residents,capacity*sizeof *residents);
        if(!grown)return NULL;
        residents=grown;resident_capacity=capacity;
    }
    Resident *r=calloc(1,sizeof *r);
    if(r)residents[resident_count++]=r;
    return r;
}
static uint32_t altars[64],altar_count,session;
static bool allowed;
static SofWorldSetup setup;
static const EmfApi *api;
static ULONGLONG next_sample,next_scan,last_order,next_probe;
static uint32_t players[32];
static unsigned player_count;
/* EMF 0.6.25 serializes and flushes each log line on the caller's thread.
   Keep file I/O out of server ticks and callbacks, including slow-tick reports.
   Load and world binding diagnostics remain available in release builds. */
#ifdef LV_BED_RECOVERY_TRACE
static ULONGLONG last_tick;
#define RALLY_TRACE(...) api->log("resident_rally",__VA_ARGS__)
#else
#define RALLY_TRACE(...) ((void)0)
#endif
static double hour;
static float f32(const unsigned char*p){ float v;memcpy(&v,p,4);return v; }
static Point vec(const unsigned char*p){return (Point){f32(p),f32(p+4),f32(p+8)};}
static double distance(Point a,Point b){return hypot(hypot(a.x-b.x,a.z-b.z),a.y-b.y);}
static void *part(EmfWorld*w,uint32_t entity,uint32_t hash,size_t expected,bool tpl){
    uint64_t size=0;
    void *p=tpl?api->get_template_component(w,hash,entity,&size):api->get_component(w,hash,entity,&size);
    return size==expected?p:NULL;
}
static uint32_t u32(const unsigned char*p){uint32_t v; memcpy(&v,p,4);return v;}
static int64_t i64(const unsigned char*p){int64_t v; memcpy(&v,p,8);return v;}
static Point position(const unsigned char*p){
    return (Point){i64(p)/4294967296.,i64(p+8)/4294967296.,i64(p+16)/4294967296.};
}
static uint32_t identity(EmfWorld*w,uint32_t id){
    const unsigned char*t=part(w,id,445339913,456,true); return t?u32(t):0;
}
static bool sample(EmfWorld*w,const Resident*r,Sample*s){
    if(!allowed||!w||r->session!=api->server_session()||identity(w,r->entity)!=r->npc)return false;
    const unsigned char *d=part(w,r->entity,2657439866u,136,false),*c=part(w,r->entity,120438199,1688,false);
    const unsigned char *pos=part(w,r->entity,41600356,56,false),*home=part(w,r->entity,513739400,48,false);
    const unsigned char *walker=part(w,r->entity,1789955169,456,false),*finder=part(w,r->entity,3934630783u,272,false);
    if(!d||!c||!pos||!home||!walker||!finder)return false;
    s->bed=u32(c+72); if(!s->bed)return false;
    const unsigned char *bed=part(w,s->bed,4240335997u,4,false),*bt=part(w,s->bed,41600356,56,false);
    const unsigned char *lease=part(w,s->bed,1264711116,32,false);
    if(!bed||!bt||!lease)return false;
    s->owner=u32(bed);s->reservation=u32(lease+24);s->target=u32(c+64);
    s->state=d[0];s->decision=d[2];s->pos=position(pos);s->bed_pos=position(bt);
    s->walker=walker[0];s->result=walker[36];s->result_tick=u32(walker+52);
    s->query_time=i64(finder);s->tries=c[1680];s->unstuck=c[1679];
    memcpy(s->home,home,13); memcpy(s->home+13,home+16,4); /* spawn, range override, range */
    s->path_target=vec(walker+4); s->sleep_hour=f32(c+80); s->wake_hour=f32(c+84); memcpy(s->bed_shape,bt+24,28); s->radius=home[12]?f32(home+16):f32((const unsigned char*)part(w,r->entity,445339913,456,true)+92); s->pending_finish=i64(home+24)||i64(home+32)||i64(home+40);
    return true;
}

/* A bed pose is learned only from this resident actually sleeping in this bed.
   Rotating the bed, changing home, or reloading a world invalidates it. */
static bool unchanged(const Sample*a,const Sample*b){
    return a->bed==b->bed && a->owner==b->owner && distance(a->bed_pos,b->bed_pos)<.02
        && !memcmp(a->bed_shape,b->bed_shape,28) && !memcmp(a->home,b->home,17);
}
static bool asleep(const Resident*r,const Sample*s){
    return s->owner==r->npc && s->state==8 && (s->target==s->bed||s->reservation==r->entity)
        && distance(s->pos,s->bed_pos)<2;
}
static bool fresh_failure(const Sample*a,const Sample*b){
    return distance(b->path_target,b->bed_pos)<3 &&
        ((b->result>=2 && b->result<=9 && (b->result!=a->result||b->result_tick!=a->result_tick))
         || ((b->walker==9||b->walker==10)&&a->walker!=b->walker));
}
static bool base_spawn(EmfWorld*w,uint32_t id){
    const unsigned char*spawn=part(w,id,134614641,204,false);
    const unsigned char*base=spawn&&spawn[0]==2?part(w,id,1227355362,48,false):NULL;
    return base && !base[40];
}
static Point offset_point(const unsigned char*t,const unsigned char*o){
    Point p=position(t),v=vec(o),g=vec(o+12);
    double x=f32(t+24),y=f32(t+28),z=f32(t+32),w=f32(t+36);
    v.x*=f32(t+40);v.y*=f32(t+44);v.z*=f32(t+48);
    double a=2*(y*v.z-z*v.y),b=2*(z*v.x-x*v.z),c=2*(x*v.y-y*v.x);
    return (Point){p.x+g.x+v.x+w*a+y*c-z*b,p.y+g.y+v.y+w*b+z*a-x*c,p.z+g.z+v.z+w*c+x*b-y*a};
}
static uint32_t rally(EmfWorld*w,const Resident*r,const Sample*s,Point*out){
    Point home=vec(s->home);
    double best=INFINITY;
    uint32_t selected=0;
    if(!isfinite(s->radius)||s->radius<=0)return 0;
    for(unsigned i=0;i<altar_count;i++){
        uint32_t id=altars[i];
        if(!base_spawn(w,id))continue;
        const unsigned char*t=part(w,id,41600356,56,false),*spawn=part(w,id,134614641,204,false);
        if(!t||!spawn)continue;
        Point pad=offset_point(t,spawn+4+40*((r->entity-1)%5));
        double d=distance(home,pad);
        if(!(d<=s->radius && d<best && distance(home,position(t))<=s->radius))continue;
        bool occupied=false;
        for(size_t j=0;j<resident_count;j++){
            Resident*other=residents[j];
            if(!other->entity||other==r)continue;
            const unsigned char*at=part(w,other->entity,41600356,56,false);
            if((at && distance(position(at),pad)<1.2)||(other->verifying==2&&distance(other->landing,pad)<1.2)){occupied=true;break;}
        }
        if(!occupied){best=d;selected=id;*out=pad;}
    }
    return selected;
}
static void moved(EmfWorld*w,const EmfTeleportResult*result,void*unused){
    (void)w;(void)unused;
    if(!result || (result->flags&EMF_TELEPORT_SESSION_ENDED))return;
    RALLY_TRACE("transport entity=%u status=%u flags=%u position=%.2f,%.2f,%.2f reason=%s",result->entity,result->status,result->flags,result->x,result->y,result->z,result->reason?result->reason:"");
}
static void issue(EmfWorld*w,Resident*r,Point p,uint32_t altar,ULONGLONG now){
    EmfTeleport t={.size=sizeof t,.entity=r->entity,.x=p.x,.y=p.y,.z=p.z,.spawn_point=altar,.cb=moved};
    bool accepted=api->teleport(w,&t);
    r->reached_pad=r->walked_after_pad=false; r->verifying=accepted?(altar?2:1):0;r->landing=p;r->altar=altar;r->issue=last_order=now;
    RALLY_TRACE("order npc=%u bed=%u altar=%u accepted=%u target=%.2f,%.2f,%.2f",r->npc,r->prev.bed,altar,accepted,p.x,p.y,p.z);
}
/* Prefer a point seen during the approach. Bed-relative candidates still
   need a fresh, short, level path on the resident's own walking grid. */
static bool near_floor(const Sample*s,Point floor,double limit){
    double across=hypot(s->pos.x-floor.x,s->pos.z-floor.z);
    double drop=s->pos.y-floor.y;
    return across>=.4 && across<=limit && drop>=.2 && drop<=1.1;
}
static bool beside(const Sample*s,Point floor){
    return near_floor(s,floor,2.25);
}
/* A wake animation can carry the resident across their own mattress. Check
   both the old pose and the actual bed centre before declaring an exit. */
static bool within_bed(const Resident*r,const Sample*s){
    return hypot(s->pos.x-r->pose.x,s->pos.z-r->pose.z)<=1.65 &&
           hypot(s->pos.x-s->bed_pos.x,s->pos.z-s->bed_pos.z)<=1.45;
}
static bool released_on_bed(const Resident*r,const Sample*s){
    return s->state>=3 && s->state<=7 && !s->reservation && !s->pending_finish &&
           s->decision!=5 && s->target!=s->bed && within_bed(r,s) &&
           fabs(s->pos.y-r->pose.y)<.24;
}
static bool clear_floor(EmfWorld*w,const Resident*r,Point p){
    for(unsigned i=0;i<player_count;i++){
        const unsigned char*t=part(w,players[i],41600356,56,false);
        if(t && distance(position(t),p)<.9)return false;
    }
    for(size_t i=0;i<resident_count;i++){
        const Resident*other=residents[i];
        if(!other->entity || other==r)continue;
        const unsigned char*t=part(w,other->entity,41600356,56,false);
        if((t && distance(position(t),p)<.9) ||
           (other->verifying && distance(other->landing,p)<.9))return false;
    }
    return true;
}
/* Probe 0 is the observed approach. The offsets rotate with the bed. */
static bool bedside_candidate(EmfWorld*w,Resident*r,const Sample*s,unsigned*probe){
    static const float talk[][2]={{1.35f,0},{-1.35f,0},{0,1.65f},{0,-1.65f}};
    if(!*probe){
        ++*probe;
        if(r->have_floor && beside(s,r->floor) && clear_floor(w,r,r->floor))return true;
    }
    if(*probe>4)return false;
    const unsigned char*t=part(w,s->bed,41600356,56,false);
    unsigned i=(*probe)++-1;
    if(!t)return false;
    unsigned char o[40]={0};
    if(r->morning_query){
        /* In the observed bunkhouse the length of a bed runs along local X.
           A 1.35 m landing can put the actor right back on the frame. */
        if(!i){
            float one=1;
            memcpy(o,&one,4);
            Point axis=offset_point(t,o);
            r->end_sign=((axis.x-s->bed_pos.x)*(s->pos.x-s->bed_pos.x)+
                         (axis.z-s->bed_pos.z)*(s->pos.z-s->bed_pos.z))>0?1.f:-1.f;
        }
        float x=i<2?(i?-2.f:2.f)*r->end_sign:0.f;
        float z=i<2?0.f:(i==2?1.35f:-1.35f);
        memcpy(o,&x,4);memcpy(o+8,&z,4);
    }else{
        memcpy(o,&talk[i][0],4);memcpy(o+8,&talk[i][1],4);
    }
    r->floor=offset_point(t,o);
    return near_floor(s,r->floor,r->morning_query && i<2?2.75:2.25) && clear_floor(w,r,r->floor);
}
/* Public server interaction event. NPC proximity alone cannot arm this rescue. */
static void interaction(EmfWorld*w,const void*event,uint32_t size,void*unused){
    (void)unused;
    if(!allowed || !event || size!=24)return;
    const unsigned char*data=event;
    uint32_t player=u32(data+8),host=u32(data+12);
    if(!part(w,player,1878615995,104,false))return;
    for(size_t i=0;i<resident_count;i++){
        Resident*r=residents[i];
        if(r->entity!=host || !r->pose_known || r->wake_used)continue;
        Sample s={0};
        if(!sample(w,r,&s) || !unchanged(&r->prev,&s) || distance(s.pos,r->pose)>1.3)return;
        if(r->prev.state==8 || s.state==8 || (s.state==13 && (s.target==s.bed || s.pending_finish))){
            r->talk_player=player;r->interaction_at=GetTickCount64();r->talk_probes=0;
        }
        return;
    }
}
static bool talking_on_bed(const Resident*r,const Sample*s){
    return r->talk_player && s->state==13 && (!s->reservation || s->reservation==r->entity)
        && distance(s->pos,r->pose)<1.3 && fabs(s->pos.y-r->pose.y)<.24;
}
static void floor_checked(EmfWorld*w,uint32_t id,const EmfPathResult*res,const EmfPathPoint*points,void*ctx){
    Resident*r=ctx;
    if(!id || r->floor_query!=id)return;
    r->floor_query=0;
    Sample s={0};
    if(!w || !r->woke || r->wake_used || !sample(w,r,&s) || !unchanged(&r->prev,&s) ||
       s.owner!=r->npc || api->villager_moving(w,r->entity))return;
    ULONGLONG now=GetTickCount64();
    if(r->morning_query){
        if(!r->slept || now-r->woke>=90000 || !(s.radius>0) || !released_on_bed(r,&s) ||
           (last_order && now-last_order<800))return;
    }else if(!talking_on_bed(r,&s))return;
    if(!res || res->status!=EMF_PATH_FOUND || !res->reaches || !points ||
       res->count<2 || res->count>8 || !(res->length>=.35 && res->length<=2.0))return;
    for(unsigned i=0;i<res->count;i++)
        if(points[i].move || !(fabs(points[i].y-r->floor.y)<=.18))return;
    EmfPathPoint end=points[res->count-1];
    Point p={end.x,end.y,end.z};
    if(r->talk_player){
        const unsigned char*t=part(w,r->talk_player,41600356,56,false);
        if(!t || distance(position(t),p)<.85)return;
    }
    bool at_end=r->morning_query && (r->morning_probes==2 || r->morning_probes==3);
    if(!(distance(p,r->floor)<=.22) || !near_floor(&s,p,at_end?2.75:2.25) || !clear_floor(w,r,p))return;
    issue(w,r,p,0,now);
    r->wake_used=r->verifying!=0;
    if(r->wake_used && r->morning_query)r->morning_moves++;
    if(r->verifying)r->verifying=3;
    RALLY_TRACE("bedside_rescue npc=%u bed=%u displacement=%.2f drop=%.2f",r->npc,s.bed,distance(s.pos,p),s.pos.y-p.y);
}
static void check_floor(EmfWorld*w,Resident*r,const Sample*s){
    Point p=r->floor;
    double x=p.x-s->bed_pos.x,z=p.z-s->bed_pos.z,length=hypot(x,z);
    if(length<.1)return;
    /* For a bed-relative candidate follow the aisle, avoiding a start
       inside the bed opposite. The witnessed approach keeps its old check. */
    if(r->morning_query && r->morning_probes>1){double tmp=x;x=z;z=-tmp;}
    EmfPathQuery q={.size=sizeof q,.owner=r->entity,.as_entity=r->entity,.max_nodes=48,
        .from={(float)(p.x+.75*x/length),(float)p.y,(float)(p.z+.75*z/length)},
        .to={(float)p.x,(float)p.y,(float)p.z}};
    r->floor_query=api->path_find(w,&q,floor_checked,r);
}
static void clear_history(Resident*r){
    uint32_t entity=r->entity,npc=r->npc;
    *r=(Resident){.entity=entity,.npc=npc,.session=session};
}
static void update(EmfWorld*w,Resident*r,ULONGLONG now){
    Sample s={0};
    if(!sample(w,r,&s)||s.owner!=r->npc){
        if(identity(w,r->entity)!=r->npc)memset(r,0,sizeof *r);
        else clear_history(r);
        return;
    }
    if(r->seen&&!unchanged(&r->prev,&s)){
        RALLY_TRACE("assignment_or_bed_changed npc=%u",r->npc);
        clear_history(r);
    }
    if(!(hour>=0 && hour<24 && s.wake_hour>=0 && s.wake_hour<24 && s.sleep_hour>=0 && s.sleep_hour<24 && s.sleep_hour!=s.wake_hour))return;
    bool night=s.sleep_hour>s.wake_hour?(hour>=s.sleep_hour||hour<s.wake_hour):(hour>=s.sleep_hour&&hour<s.wake_hour);
    bool approach=night&&s.state==6&&s.decision==5&&s.target==s.bed&&(!s.reservation||s.reservation==r->entity);
    if(r->seen && s.query_time!=r->prev.query_time)r->requests++;
    if(approach && r->approaching && fresh_failure(&r->prev,&s)){
        r->failed=true;r->failures++;
        RALLY_TRACE("bed_path_failure npc=%u bed=%u result=%u walker=%u haveSleepPose=%u",r->npc,s.bed,s.result,s.walker,r->pose_known);
    }
    if(approach && !r->approaching)r->have_floor=false;
    if(approach && r->seen && s.walker==2 && distance(s.pos,r->prev.pos)>.02 &&
       distance(s.pos,r->prev.pos)<.8 && fabs(s.pos.y-s.bed_pos.y)<.25){
        double radial=hypot(s.pos.x-s.bed_pos.x,s.pos.z-s.bed_pos.z);
        if(radial>=1.15 && radial<=2.3){r->floor=s.pos;r->have_floor=true;}
    }
    if(!approach)r->failed=false;
    if(!night)r->night_used=false;
    if(!r->seen || r->prev.state!=s.state)RALLY_TRACE("state npc=%u state=%u bed=%u target=%u hour=%.2f bedtime=%.2f wake=%.2f range=%.1f",r->npc,s.state,s.bed,s.target,hour,s.sleep_hour,s.wake_hour,s.radius);
    if(r->seen && r->pose_known && r->prev.state==8 && s.state!=8){
        RALLY_TRACE("wake_exit npc=%u bed=%u sleepPos=%.2f,%.2f,%.2f firstAwakePos=%.2f,%.2f,%.2f bedPos=%.2f,%.2f,%.2f pendingFinish=%u walker=%u result=%u",
            r->npc,s.bed,r->pose.x,r->pose.y,r->pose.z,s.pos.x,s.pos.y,s.pos.z,
            s.bed_pos.x,s.bed_pos.y,s.bed_pos.z,s.pending_finish,s.walker,s.result);
    }
    if(asleep(r,&s)){
        r->pose=s.pos;r->pose_known=true;
        if(night){
            r->slept=true;r->wake_used=false;r->woke=0;r->morning_probes=0;
            r->next_attempt=0;r->exit_failed=false;r->morning_moves=0;
            if(r->morning_query)r->floor_query=0;
        }
    }
    if(r->verifying){
        bool sleeping=asleep(r,&s);
        bool walking=s.walker==2 && r->seen && distance(s.pos,r->prev.pos)>.02 && distance(s.pos,r->landing)>.7;
        if(r->verifying>=2){if(r->reached_pad && walking)r->walked_after_pad=true; if(distance(s.pos,r->landing)<.9)r->reached_pad=true;}
        if(now-r->issue>=10000 || (r->verifying==1 && sleeping)){
            RALLY_TRACE("followup npc=%u mode=%d state=%u assignedBed=%u owner=%u reservation=%u target=%u sleepingInBed=%u padObserved=%u subsequentWalk=%u distanceFromDestination=%.2f walker=%u result=%u requestsObserved=%u failuresObserved=%u",r->npc,r->verifying,s.state,s.bed,s.owner,s.reservation,s.target,sleeping,r->reached_pad,r->walked_after_pad,distance(s.pos,r->landing),s.walker,s.result,r->requests,r->failures);
            if(r->verifying==3 && r->morning_query && r->morning_moves==1 &&
               !night && !r->walked_after_pad && released_on_bed(r,&s))
                r->wake_used=false; /* still on the mattress, try the next unused candidate */
            r->verifying=0;
        }
    }
    if(approach && r->failed && !r->night_used && !r->verifying && !s.pending_finish && now-last_order>=800){
        r->night_used=true;
        Point target=r->pose;
        bool known=r->pose_known;
        if(!known){
            const unsigned char*t=part(w,s.bed,41600356,56,false),*interaction=part(w,s.bed,1261373533,68,true);
            if(t&&interaction){
                target=offset_point(t,interaction+8);
                double delta=distance(target,s.bed_pos);
                known=delta>.05 && delta<2.0;
            }
        }
        if(known)issue(w,r,target,0,now);
        else RALLY_TRACE("rescue_skipped_no_bed_pose npc=%u bed=%u",r->npc,s.bed);
    }
    if(r->talk_player && now>=r->interaction_at && now-r->interaction_at>15000 && !r->floor_query)
        r->talk_player=0;
    if(!r->wake_used && !r->floor_query && r->talk_probes<5 && talking_on_bed(r,&s)){
        r->woke=now;
        r->morning_query=false;
        if(bedside_candidate(w,r,&s,&r->talk_probes))check_floor(w,r,&s);
    }
    if(night && r->woke && !r->talk_player){r->slept=false;r->woke=0;}
    if(!night && r->slept && s.state!=8 && !r->wake_used){
        /* AvoidBuildingCursor can hold the wake pose for minutes. Give the
           game its normal exit interval after the cursor actually clears.
           A failed dodge says nothing about the route out of bed. */
        bool building=s.state==14 || r->prev.state==14;
        if(!r->woke || s.pending_finish || s.reservation || s.state==13 || s.target==s.bed || building){
            r->woke=now;
            if(r->morning_query)r->floor_query=0;
        }
        if(fabs(s.pos.y-r->pose.y)>.35 || !within_bed(r,&s)){
            r->wake_used=true;
            RALLY_TRACE("independent_exit npc=%u bed=%u",r->npc,s.bed);
        }
        if(building)r->exit_failed=false;
        else if(((s.walker==9||s.walker==10) && s.walker!=r->prev.walker) ||
                (s.result>=2 && s.result<=9 &&
                 (s.result!=r->prev.result || s.result_tick!=r->prev.result_tick)))r->exit_failed=true;
        /* Waking after a load or a time skip often has no witnessed approach
           and no new walker failure. A sustained released pose is enough to
           try the aisle. Never run a full set of searches on the dawn tick. */
        if(now-r->woke>=90000)r->wake_used=true;
        if(!r->wake_used && !r->floor_query && !r->verifying && s.radius>0 &&
           now-r->woke>=(r->exit_failed?3500u:8000u) && now>=r->next_attempt &&
           now-last_order>=800 && released_on_bed(r,&s) && !api->villager_moving(w,r->entity)){
            while(r->morning_probes<5 && now>=next_probe){
                r->morning_query=true;
                if(!bedside_candidate(w,r,&s,&r->morning_probes))continue;
                next_probe=now+500;
                r->next_attempt=now+1000;
                check_floor(w,r,&s);
                break;
            }
            if(r->morning_probes>=5 && now>=r->next_attempt){
                if(!r->exit_failed)r->wake_used=true;
                else{
                    Point pad;
                    uint32_t altar=rally(w,r,&s,&pad);
                    r->next_attempt=now+2000;
                    if(altar){r->wake_used=true;issue(w,r,pad,altar,now);}
                }
            }
        }
    }
    r->seen=true;r->approaching=approach;r->prev=s;
}
static void discover(uint32_t id,void*ctx){
    EmfWorld*w=ctx;
    if(player_count<32 && part(w,id,1878615995,104,false))players[player_count++]=id;
    if(altar_count<64 && base_spawn(w,id))altars[altar_count++]=id;
    uint32_t npc=identity(w,id);
    if(!npc)return;
    Resident*empty=NULL;
    for(size_t i=0;i<resident_count;i++){
        if(residents[i]->entity==id)return;
        if(!empty&&!residents[i]->entity)empty=residents[i];
    }
    if(!empty)empty=add_slot();
    if(empty)*empty=(Resident){.entity=id,.npc=npc,.session=session};
}
static void loaded(uint16_t slot,void*u){
    (void)u;allowed=sof_world_load(L"emf/mods/resident_controls",slot,&setup) && sof_world_verify_header(&setup);
    for(size_t i=0;i<resident_count;i++)memset(residents[i],0,sizeof *residents[i]);
    session=altar_count=player_count=0;next_scan=next_sample=last_order=next_probe=0;
#ifdef LV_BED_RECOVERY_TRACE
    last_tick=0;
#endif
    api->log("resident_rally","slot=%u bound=%u",slot,allowed);
}
static void tick(EmfWorld*w,void*u){
    (void)u;if(!allowed||api->world_kind(w)!=EMF_WORLD_SERVER)return;
    uint32_t current=api->server_session();
    if(!current)return;
    if(session && session!=current){allowed=false;return;}session=current;
    ULONGLONG now=GetTickCount64();
#ifdef LV_BED_RECOVERY_TRACE
    if(last_tick && now-last_tick>=150)RALLY_TRACE("server_callback_gap_ms=%llu",now-last_tick);
    last_tick=now;
#endif
    if(now<next_sample)return;
    next_sample=now+150;
    const unsigned char*clock=api->singleton(w,"g38_daytime::Daytime");
    hour=clock?i64(clock+0x48)/3600e9:-1;
    if(now>=next_scan){
        altar_count=player_count=0;api->for_each_entity(w,discover,w);next_scan=now+30000;
#ifdef LV_BED_RECOVERY_TRACE
        size_t tracked=0;
        for(size_t i=0;i<resident_count;i++)tracked+=(residents[i]->entity!=0);
        RALLY_TRACE("tracked_residents=%zu loaded_flame_altars=%u hour=%.2f",tracked,altar_count,hour);
#endif
    }
    for(size_t i=0;i<resident_count;i++){
        Resident*r=residents[i];
        if(r->entity)update(w,r,now);
    }
#ifdef LV_BED_RECOVERY_TRACE
    if(GetTickCount64()-now>=10)RALLY_TRACE("sample_ms=%llu",GetTickCount64()-now);
#endif
}
__declspec(dllexport) bool emf_mod_load(const EmfApi*a){
    EmfGameBuild b={.size=sizeof b};
    if(!a||a->version<49||a->size<offsetof(EmfApi,villager_moving)+sizeof a->villager_moving||
       !a->game_build||!a->game_build(&b)||!sof_engine_profile(&b))return false;
    if(!a->on_event||!a->on_load||!a->on_tick||!a->log||!a->server_session||!a->world_kind||
       !a->singleton||!a->for_each_entity||!a->get_template_component||!a->get_component||
       !a->villager_moving||!a->path_find||!a->teleport)return false;
    api=a;if(!api->on_event(EMF_WORLD_SERVER,"InteractionAcceptedEvent",24,interaction,NULL))return false;api->on_load(loaded,NULL);api->on_tick(tick,NULL);api->log("resident_rally","Bed rescue ready for configured Local worlds");return true;
}
