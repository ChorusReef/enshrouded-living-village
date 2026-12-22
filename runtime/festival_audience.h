/* Festival controller. Called on the server's existing 250 ms party clock.
 * Only an accepted tagged seat, a matching EMF order or an unchanged borrowed
 * clock is ours. A conversation, the bed and any pre-existing seat are native. */
static unsigned audience_roll(FestivalAudience*a,unsigned n){
 a->seed=a->seed*1664525u+1013904223u;
 return (a->seed>>8)%n;
}
static int64_t audience_stamp(EmfWorld*w,uint32_t entity){
 const void*data=read_component(w,1480156067u,entity,8,false);
 int64_t stamp=0;if(data)memcpy(&stamp,data,8);return stamp;
}
static bool audience_identity(EmfWorld*w,const PartyGuest*g,const AudienceHistory*h){
 const void*t=read_component(w,SOF_NPC_TEMPLATE_HASH,g->actor,SOF_NPC_TEMPLATE_SIZE,true);
 uint32_t npc=0;if(t)memcpy(&npc,t,4);
 return npc&&npc==g->npc&&(!h->spawn||audience_stamp(w,g->actor)==h->spawn);
}
/* A summon can bind a new actor before the next audience observation.
 * Withdraw the exact invitation on a rebind, never transfer its role. */
static bool audience_tagged(const PartyGuest*g,const SofAssignmentView*seat){
 return g->recruited&&g->origin&&seat&&seat->npc_id==g->npc&&seat->origin_tag==g->origin&&seat->chair==g->chair;
}
static bool audience_owns(const PartyGuest*g,const SofAssignmentView*seat){
 return audience_tagged(g,seat)&&(!seat->entity||seat->entity==g->actor);
}
static void audience_cancel_walk(EmfWorld*w,PartyGuest*g){
 uint32_t path=g->path,move=g->move;
 g->path=g->move=0;
 if(path&&ctl.api->path_cancel)ctl.api->path_cancel(path);
 if(move&&ctl.api->villager_move_cancel&&ctl.api->villager_moving&&ctl.api->villager_moving(w,g->actor)==move)
  ctl.api->villager_move_cancel(move);
}
static void audience_release(EmfWorld*w,FestivalAudience*a,size_t i,const SofAssignmentView*seat){
 PartyGuest*g=&a->guest[i];
 if(g->actor==a->ticket.actor)sof_audience_cancel(ctl.api,w,&a->ticket);
 audience_cancel_walk(w,g);
 if(audience_tagged(g,seat)&&seat->status!=SOF_STATUS_RELEASE_PENDING)sof_native_release(g->npc);
 if(audience_identity(w,g,&a->history[i])){
  party_sleep_hours(w,g,0,false);
  return_social_clock(w,g);
 }
}
static void audience_end(EmfWorld*w){
 FestivalAudience*a=&ctl.party.audience;
 if(!a->active)return;
 a->active=false;
 sof_audience_cancel(ctl.api,w,&a->ticket);
 SofAssignmentView rows[SOF_MAX_ASSIGNMENTS];
 size_t count=sof_native_assignments(rows,SOF_MAX_ASSIGNMENTS);
 if(count>SOF_MAX_ASSIGNMENTS)count=SOF_MAX_ASSIGNMENTS;
 for(size_t i=0;i<a->count;i++)audience_release(w,a,i,assignment(rows,count,a->guest[i].npc));
 if(ctl.api->log)ctl.api->log("resident_controls",
  "Audience ended: song cheers=%u missed=%u reactions=%u chairs=%u stands=%u walks=%u pair offers=%u social entries=%u replies=%u",
  a->cheers,a->misses,a->reactions,a->seats,a->stands,a->walks,a->invitations,a->encounters,a->replies);
}
static bool audience_free(EmfWorld*w,uint32_t e,bool wake);
#include "festival_travel.h"
static void audience_admit(EmfWorld*w,FestivalAudience*a,const SofResidentView*r,size_t n,uint64_t now){
 a->admit_after=now+5500;
 /* Give the seven quiet spectators first access to standing space.
  * Other residents can also use the spare chairs. */
 for(unsigned pass=0;pass<2;pass++)for(size_t i=0;i<n&&a->count<AUDIENCE_CAPACITY;i++){
  uint32_t npc=r[i].npc_id;
  if(quiet_spectator(npc)!=(pass==0))continue;
  if(!r[i].spawned||!r[i].entity||band_seat(npc)||npc==1640210983u||npc==2797365275u||
     !auto_guest_included(npc)||(!sof_audience_supported(npc)&&!quiet_spectator(npc)))continue;
  bool duplicate=false;
  for(size_t j=0;j<a->count;j++)if(a->guest[j].npc==npc||a->guest[j].actor==r[i].entity)duplicate=true;
  for(size_t j=0;j<n;j++)if(i!=j&&r[j].spawned&&r[j].npc_id==npc)duplicate=true;
  if(duplicate)continue;
  PartyGuest g={.npc=npc,.actor=r[i].entity,.due=now+audience_roll(a,2500)};
  AudienceHistory h={.spawn=audience_stamp(w,g.actor)};
  if(!audience_identity(w,&g,&h))continue;
  FestivalTrip*t=travel_register(w,&g,quiet_spectator(npc));
  if(t&&festival_arc()){t->stationary=true;t->mark.range=0;}
  if(!t&&(ctl.api->teleport||quiet_spectator(npc)||!musician_in_range(w,&r[i],ctl.party.center,gathering_range())))continue;
  a->history[a->count]=h;a->guest[a->count++]=g;
  if(ctl.api->log)ctl.api->log("resident_controls","Audience guest npc=%u actor=%u",npc,g.actor);
 }
}
/* Cache only chair entity numbers. Refresh a single candidate's identity,
 * location and availability again before the actual tagged seat request. */
static bool audience_chair(EmfWorld*w,const SofTargetCandidate*c){
 for(unsigned i=0;i<SOF_BAND_COUNT-1;i++)if(floor_marks[i].entity==c->entity)return false;
 SofPoint o=ctl.party.center;
 double dx=c->saved.position[0]-o.x,dz=c->saved.position[2]-o.z,d=dx*dx+dz*dz;
 return c->entity!=ctl.party.musician_chair&&d>3.24&&d<=100&&fabs(c->saved.position[1]-o.y)<=1.25&&
        !musician_marker(w,c->entity);
}
static void audience_chairs(EmfWorld*w,FestivalAudience*a,uint64_t now){
 ChairScan scan={.w=w,.player=ctl.party.center,.max_distance_squared=104};
 a->scan_after=now+30000;a->chair_count=0;
 if(ctl.api->for_each_entity)ctl.api->for_each_entity(w,scan_chair,&scan);
 double x=0,z=0;
 for(size_t j=0;j<scan.count&&a->chair_count<AUDIENCE_CHAIRS;j++){
  const SofTargetCandidate*c=&scan.rows[j];
  if(!audience_chair(w,c))continue;
  a->chairs[a->chair_count++]=c->entity;
  x+=c->saved.position[0]-ctl.party.center.x;z+=c->saved.position[2]-ctl.party.center.z;
 }
 /* Prefer the actual seating area. An empty or symmetric floor uses the chair's forward axis. */
 double len=hypot(x,z);
 if(festival_arc()||len<1.2){
  const uint8_t*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.party.musician_chair,SOF_CURRENT_TRANSFORM_SIZE,false);
  float q[4]={0,0,0,1};if(t)memcpy(q,t+24,sizeof q);
  x=2*(q[3]*q[1]-q[0]*q[2]);z=1-2*(q[1]*q[1]+q[2]*q[2]);len=hypot(x,z);
 }
 a->forward=len>.25&&isfinite(len)?(SofPoint){x/len,0,z/len}:(SofPoint){0,0,1};
}
static bool audience_seat(EmfWorld*w,FestivalAudience*a,size_t i,uint64_t now,const SofAssignmentView*live,size_t count){
 if(!a->chair_count||ctl.recall.active)return false;
 PartyGuest*g=&a->guest[i];AudienceHistory*h=&a->history[i];
 size_t first=audience_roll(a,(unsigned)a->chair_count);
 uint32_t seat=0;
 for(size_t j=0;j<a->chair_count;j++){
  uint32_t id=a->chairs[(first+j)%a->chair_count];bool taken=false;
  for(size_t k=0;k<count;k++)if(live[k].chair==id&&live_status(live[k].status)){taken=true;break;}
  if(taken)continue;
  SofTargetCandidate c;
  if(!describe_chair(w,id,&c)||!c.available||c.owner||!audience_chair(w,&c))continue;
  seat=id;if(id!=h->last_chair)break;
 }
 if(!seat)return false;
 uint64_t tag=((uint64_t)ctl.session<<32)|++ctl.origin_sequence;
 if(!tag||!sof_native_audience_seat(g->npc,g->actor,seat,tag,gathering_range(),g->hours_changed))return false;
 g->origin=tag;g->chair=seat;g->recruited=true;g->due=now+8500;
 FestivalTrip*trip=travel_find(g);if(trip)trip->away=true;
 h->seat_since=0;h->last_chair=seat;a->seats++;
 return true;
}
static bool audience_free(EmfWorld*w,uint32_t e,bool wake){
 return sof_audience_unoccupied(read_component(w,SOF_NPC_DYNAMIC_HASH,e,SOF_NPC_DYNAMIC_SIZE,false),
        read_component(w,SOF_NPC_COMMON_HASH,e,SOF_NPC_COMMON_SIZE,false),read_component(w,645485508u,e,96,false),
        read_component(w,10390324u,e,3832,false),wake);
}
static uint32_t audience_token;
static void audience_route(EmfWorld*w,uint32_t id,const EmfPathResult*result,const EmfPathPoint*points,void*user){
 FestivalAudience*a=&ctl.party.audience;
 if(!w||!id||!a->active||a->away||a->tail||!ctl.party.festival_act||!controls(sof_native_status()))return;
 for(size_t i=0;i<a->count;i++){
  PartyGuest*g=&a->guest[i];AudienceHistory*h=&a->history[i];
  if(g->path!=id||h->route_token!=(uint32_t)(uintptr_t)user)continue;
  g->path=0;
  if(!result||!points||result->status!=EMF_PATH_FOUND||!result->reaches||!result->count||
     GetTickCount64()>=h->route_until||!audience_identity(w,g,h)||!party_actor_free(w,g)||
     g->actor==a->ticket.actor||g->social_until||!audience_free(w,g->actor,false)||
     ctl.api->villager_moving(w,g->actor))return;
  const EmfPathPoint*end=&points[result->count-1];
  if(!(fabs(end->y-ctl.party.center.y)<=1.3&&hypot(end->x-h->goal.x,end->z-h->goal.z)<=1.2))return;
  /* A brief pause on arrival, owned by this same cancellable move ID. */
  EmfMoveOrder order={.size=sizeof order,.enemy=g->actor,.count=1,.points=end,.arrive=.95f,.seconds=12,.stuck_seconds=4,
                      .hold_seconds=2.f+(h->route_token%9)*.25f};
  g->move=ctl.api->villager_move(w,&order,NULL,NULL);
  if(g->move)a->walks++;
  return;
 }
}
static bool audience_walk(EmfWorld*w,FestivalAudience*a,size_t index,const SofResidentView*r,SofPoint player,uint64_t now){
 PartyGuest*g=&a->guest[index];AudienceHistory*h=&a->history[index];
 FestivalTrip*trip=travel_find(g);if(trip&&trip->stationary)return false;
 if(ctl.api->version<48||!ctl.api->path_find||!ctl.api->path_cancel||!ctl.api->villager_move||
    !ctl.api->villager_moving||!ctl.api->villager_move_cancel||!party_on_floor(r,ctl.party.center,22))return false;
 for(unsigned trial=0;trial<5;trial++){
  double across=((int)audience_roll(a,961)-480)*.01,front=3.6+audience_roll(a,360)*.01;
  SofPoint f=a->forward,goal=ctl.party.center;
  goal.x+=front*f.x+across*f.z;goal.z+=front*f.z-across*f.x;
  if(sof_distance_squared(player,goal)<10||sof_distance_squared(goal,(SofPoint){r->x,r->y,r->z})<5)continue;
  bool busy=false;
  for(size_t j=0;j<a->count;j++)if(j!=index&&(a->guest[j].move||a->guest[j].path)&&
      sof_distance_squared(goal,a->history[j].goal)<4)busy=true;
  if(busy)continue;
  EmfPathQuery q={.size=sizeof q,.owner=g->actor,.as_entity=g->actor,.max_nodes=700,
    .from={(float)r->x,(float)r->y,(float)r->z},.to={(float)goal.x,(float)goal.y,(float)goal.z}};
  if(!++audience_token)++audience_token;
  h->route_token=audience_token;h->route_until=now+4500;h->goal=goal;
  g->path=ctl.api->path_find(w,&q,audience_route,(void*)(uintptr_t)h->route_token);
  return g->path!=0;
 }
 return false;
}

typedef struct {
 const SofResidentView*r;
 const SofAssignmentView*seat;
 PartyObservation observation;
 bool onsite,ready,eligible,stationary,on_mark;
} AudienceSample;

/* A spontaneous meeting can leave a zero-range spectator trying to walk
 * to a partner for the rest of the set. Keep up to four free observers
 * available by briefly postponing their next approach check. This uses the
 * same clock as audience_pair, never a target, phase or current task. */
static void audience_watch(EmfWorld*w,FestivalAudience*a,const AudienceSample*s){
 if(!festival_arc()||!ctl.api->ecs_time_ns)return;
 int64_t now=ctl.api->ecs_time_ns(w);
 if(now<=0||now>INT64_MAX-INT64_C(14000000000))return;
 unsigned held=0;
 for(unsigned pass=0;pass<2;pass++)for(size_t i=0;i<a->count;i++){
  AudienceHistory*h=&a->history[i];PartyGuest*g=&a->guest[i];
  if(h->watching!=(pass==0)||h->clock_changed||g->social_until)continue;
  bool available=s&&s[i].on_mark;
  if(!h->watching&&(!available||!s[i].ready))continue;
  if(held>=4)break;
  if(!s&&!audience_identity(w,g,h))continue;
  uint8_t*b=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
  if(!b){if(h->watching)held++;continue;}
  int64_t next;memcpy(&next,b+32,8);
  if(h->watching&&next!=g->early_check){
   /* Another system owns this deadline now. Leave it alone through cleanup. */
   h->watching=false;h->clock_changed=true;g->early_check=0;continue;
  }
  if(!available){return_social_clock(w,g);h->watching=false;continue;}
  if(next>=0&&next<now+INT64_C(6000000000)&&s[i].ready){
   if(!h->watching)g->prior_check=next;
   h->watching=true;g->early_check=now+INT64_C(14000000000);
   memcpy(b+32,&g->early_check,8);
  }
  if(h->watching)held++;
 }
}

/* Invite both ends on the same update. The independent attempt clock and
 * proximity guards are deliberately respected, even when this means silence. */
static bool audience_social_ready(EmfWorld*w,PartyGuest*g,int64_t now){
 const uint8_t*b=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
 const uint8_t*c=read_component(w,SOF_NPC_COMMON_HASH,g->actor,SOF_NPC_COMMON_SIZE,false);
 if(!b||!c||b[12]>1||(c[0]&4u)||sof_reaction_id(c+64)||g->early_check)return false;
 int64_t last,next;memcpy(&last,b+24,8);memcpy(&next,b+32,8);
 return now>1&&last<=now-INT64_C(30000000000)&&(next<=now||next-now<=INT64_C(600000000000));
}
static bool audience_pair(EmfWorld*w,FestivalAudience*a,const AudienceSample*s,uint64_t now,size_t first){
 if(!ctl.api->ecs_time_ns)return false;
 int64_t t=ctl.api->ecs_time_ns(w);
 for(size_t k=0;k<a->count;k++){
  size_t i=(first+k)%a->count;
  if(!s[i].eligible||!s[i].onsite||!party_available(s[i].observation)||
     !audience_social_ready(w,&a->guest[i],t))continue;
  for(size_t p=k+1;p<a->count;p++){
   size_t j=(first+p)%a->count;
   if(!s[j].eligible||!s[j].onsite||!party_available(s[j].observation)||
      !audience_social_ready(w,&a->guest[j],t))continue;
   double d=hypot(s[i].r->x-s[j].r->x,s[i].r->z-s[j].r->z);
   if(!(d>=1&&d<=9&&fabs(s[i].r->y-s[j].r->y)<=1.25))continue;
   /* Short opportunity, not a forced partner. Never write encounter IDs. */
   for(int side=0;side<2;side++){
    PartyGuest*g=&a->guest[side?j:i];
    uint8_t*b=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
    if(!b)continue;
    int64_t next;memcpy(&next,b+32,8);
    if(next>t){
     g->prior_check=next;g->early_check=t-1;memcpy(b+32,&g->early_check,8);
    }
    g->social_until=now+7500;g->due=now+9500+audience_roll(a,4000);
   }
   a->invitations++;a->invite_after=now+18500+audience_roll(a,11200);
   if(ctl.api->log)ctl.api->log("resident_controls","Audience meeting opportunity npc=%u and %u",a->guest[i].npc,a->guest[j].npc);
   return true;
  }
 }
 a->invite_after=now+3100;return false;
}
static void audience_applause(FestivalAudience*a,uint64_t now,unsigned song){
 if(!a->active||!a->count||a->away)return;
 a->accent_due=0;a->reply_due=0;a->track_end=0;a->applause_song=song;
 a->applause_due=now+160+audience_roll(a,640);
 a->paused_samples=a->eligible_samples=a->attempted=a->queued=0;
 a->expires=now+5200;a->retry=0;a->observe_after=0;
}
static void audience_music(EmfWorld*w,FestivalAudience*a,uint64_t now){
 if(!a->tail&&ctl.music.active&&ctl.party.owns_music&&ctl.music.deadline!=a->track_end){
  unsigned song=(unsigned)(ctl.music.song-ctl.songs.songs)+1;
  a->track=song;a->track_end=ctl.music.deadline;
  /* Use the actual playback window. Leave the duet quiet between its two
   * boundaries. The Crown gets a later, more prominent answer. */
  uint64_t remaining=a->track_end>now?a->track_end-now:0;
  unsigned percent=song==15?59+audience_roll(a,9):40+audience_roll(a,21);
  a->accent_due=(song==14||remaining<21000)?0:now+remaining*percent/100;
 }
 if(a->ticket.actor){
  bool played=a->ticket.playing;
  /* Also bound the reservation if the ECS clock stalls during a song. */
  if(now>=a->withdraw_after)sof_audience_cancel(ctl.api,w,&a->ticket);
  if(sof_audience_pending(ctl.api,w,&a->ticket)){
   if(!played&&a->ticket.playing){
    a->answered_at=now;a->last_voice=a->ticket.actor;a->reactions++;
    for(size_t i=0;i<a->count;i++)if(a->guest[i].actor==a->last_voice)a->history[i].last_cheer=now;
    if(a->requested_ending){
     a->cheers++;a->applause_due=0;
     /* A few featured endings can get a different voice in reply. The
      * first action must finish naturally before the second can start. */
     unsigned song=a->applause_song;
     if(festival_arc()&&a->count>=2&&now+3700<a->expires&&
        (song==3||song==6||song==10||song==12||song==15))
      a->reply_due=now+3300+audience_roll(a,390);
    }
    else if(a->requested_reply){a->replies++;a->reply_due=0;}
    else a->accent_due=0;
    if(ctl.api->log)ctl.api->log("resident_controls","Audience playback %s song=%u npc=%u actor=%u action=%u",
      a->requested_ending?"applause":a->requested_reply?"reply":"accent",
      a->requested_ending||a->requested_reply?a->applause_song:a->track,
      a->ticket.npc,a->ticket.actor,a->ticket.key);
   }
  }else if(!played)a->retry=now+260;
 }
 if(now>a->expires)a->reply_due=0;
 if(a->applause_due&&now>a->expires&&!a->ticket.actor){
  if(ctl.api->log)ctl.api->log("resident_controls","Audience applause expired song=%u present=%u pausedSamples=%u readySamples=%u attempts=%u queued=%u",
    a->applause_song,a->present,a->paused_samples,a->eligible_samples,a->attempted,a->queued);
  a->applause_due=0;a->misses++;
 }
 if(a->accent_due&&(now>a->accent_due+3400||now+7400>=a->track_end))a->accent_due=0;
}
static bool audience_wants_voice(FestivalAudience*a,uint64_t now){
 if(a->ticket.actor||now<a->retry)return false;
 if(a->applause_due)return now>=a->applause_due;
 if(a->reply_due)return now>=a->reply_due;
 return a->accent_due&&now>=a->accent_due&&(!a->answered_at||now-a->answered_at>=8400);
}
static void audience_answer(EmfWorld*w,FestivalAudience*a,AudienceSample*s,uint64_t now){
 /* Prefer a rested voice, with a freshly shuffled tie break. A one-person
  * audience can still respond. Do not steal a seat, move or social turn. */
 bool used[AUDIENCE_CAPACITY]={0};
 for(size_t round=0;round<a->count;round++){
  size_t pick=a->count;unsigned best=0;
  for(size_t j=0;j<a->count;j++){
   if(used[j]||!s[j].onsite||!s[j].ready)continue;
   AudienceHistory*h=&a->history[j];PartyGuest*g=&a->guest[j];
   if(h->rest_until>now||g->social_until||(a->reply_due&&g->actor==a->last_voice))continue;
   unsigned score=1+audience_roll(a,100)+(g->actor!=a->last_voice?200:0)+
       ((!h->last_cheer||now-h->last_cheer>42000)?110:0);
   if(score>best){best=score;pick=j;}
  }
  if(pick==a->count)break;
  used[pick]=true;PartyGuest*g=&a->guest[pick];
  if(a->applause_due)a->attempted++;
  if(!sof_audience_request(ctl.api,w,g->npc,g->actor,&a->ticket,s[pick].stationary))continue;
  if(a->applause_due)a->queued++;
  a->requested_ending=a->applause_due!=0;a->requested_reply=a->reply_due!=0;a->withdraw_after=now+4900;
  g->due=now+5300+audience_roll(a,4500);
  a->history[pick].rest_until=now+5200;
  return;
 }
 a->retry=now+440;
}

static bool audience_tick(EmfWorld*w,SofNativeStatus status,uint64_t now,const SofAssignmentView*live,size_t count){
 FestivalAudience*a=&ctl.party.audience;
 const void*t=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.api->local_player(),SOF_CURRENT_TRANSFORM_SIZE,false);
 int64_t xyz[3]={0};if(t)memcpy(xyz,t,sizeof xyz);
 SofPoint player=fixed_position(xyz);
 if(!t||sof_distance_squared(player,ctl.party.center)>26*26){
  if(!a->away){
   a->away=true;a->away_since=now;sof_audience_cancel(ctl.api,w,&a->ticket);
   a->applause_due=a->accent_due=a->reply_due=0;
   audience_watch(w,a,NULL);
   for(size_t i=0;i<a->count;i++)audience_cancel_walk(w,&a->guest[i]);
  }
  return now-a->away_since<8000;
 }
 a->away=false;
 audience_music(w,a,now);
 bool respond=audience_wants_voice(a,now);
 if(now<a->observe_after&&!respond)return true;
 a->observe_after=now+720;
 SofResidentView roster[SOF_UI_MAX_RESIDENTS];
 size_t n=sof_native_residents(roster,SOF_UI_MAX_RESIDENTS);if(n>SOF_UI_MAX_RESIDENTS)n=SOF_UI_MAX_RESIDENTS;
 if(!a->tail&&now>=a->admit_after)audience_admit(w,a,roster,n,now);
 a->held=a->talking=a->present=0;
 conductor_tick(w,a,status,roster,n,live,count,now,player);
 if(!a->count)return true;
 if(!a->tail&&now>=a->scan_after)audience_chairs(w,a,now);
 AudienceSample sample[AUDIENCE_CAPACITY]={0};
 unsigned seated=0,walking=0,standing=0,conversations=0,available=0;
 for(size_t i=0;i<a->count;){
  PartyGuest*g=&a->guest[i];AudienceHistory*h=&a->history[i];
  const SofResidentView*r=resident(roster,n,g->npc);
  const SofAssignmentView*seat=assignment(live,count,g->npc);
  if(!r||r->entity!=g->actor||!auto_guest_included(g->npc)||!audience_identity(w,g,h)||
     (audience_tagged(g,seat)&&!audience_owns(g,seat))){
   audience_release(w,a,i,seat);
   --a->count;
   *g=a->guest[a->count];*h=a->history[a->count];
   continue;
  }
  AudienceSample*s=&sample[i++];
  s->r=r;s->seat=seat;
  PartyObservation o=observe_party_actor(w,g->actor);s->observation=o;
  bool owned=audience_owns(g,seat);
  if(!owned){
   g->recruited=false;g->origin=0;g->chair=0;h->seat_since=0;
  }
  if(o.target||o.state==11||seat||now>=h->route_until){
   if(g->path)audience_cancel_walk(w,g);
   if(g->move&&(o.target||o.state==11||seat))audience_cancel_walk(w,g);
  }
  if(g->social_until&&(now>=g->social_until||o.target||seat)){
   return_social_clock(w,g);g->social_until=0;
  }
  if(seat&&!owned){
   party_sleep_hours(w,g,0,false);continue;
  }
  if(status.guest_pending==g->npc||status.guest_visiting==g->npc){party_sleep_hours(w,g,0,false);continue;}
  if(party_on_floor(r,ctl.party.center,11.5))a->present++;
  FestivalTrip*trip=travel_find(g);
  bool current=trip&&!owned&&trip_current(w,trip);
  bool watching=current&&trip->arrived&&!a->tail&&travel_on_mark(trip,r);
  party_sleep_schedule(w,g,status.day_hour,ctl.ignore_bedtimes,watching);
  bool bedtime=sof_sleep_window(status.day_hour,r->sleep_hour,r->wake_hour);
  if(!o.state||(!g->hours_changed&&bedtime))continue;
  if(trip&&!owned){
   if(trip->token)continue;
   if(!current)continue;
   if(trip->arrived){
    sof_native_festival_mark(&trip->mark);
    if(watching&&!g->path&&!g->move&&!g->social_until&&g->actor!=a->ticket.actor)
     travel_face(w,trip,r,player,now,ctl.ignore_bedtimes&&g->hours_changed&&!g->hours_superseded,NULL);
    else trip->turned=0;
   }
   else if(!trip->away&&!trip->token&&!a->tail&&!g->path&&!g->move&&!g->social_until&&
           o.state!=11&&travel_ready(w,trip,r,now,ctl.ignore_bedtimes,true)&&
           (!ctl.api->villager_moving||!ctl.api->villager_moving(w,g->actor)))
    travel_invite(w,a,trip,roster,n,player,now);
   if(trip->quiet||trip->token||(festival_arc()&&!trip->arrived))continue;
   if(!trip->arrived&&!trip->away){
    /* With no safe standing spot, an ordinary chair can still summon
     * a modular guest. Don't offer a long walk to the stage. */
    if(!trip->blocked&&trip->attempts<3)continue;
    if(!party_on_floor(r,ctl.party.center,11.5)&&!a->chair_count)continue;
   }
  }
  available++;
  if(owned){
   if(seat->status!=SOF_STATUS_RELEASE_PENDING)seated++;
   if(seat->status==SOF_STATUS_HOLDING)a->held++;
   if(!h->seat_since&&seat->status==SOF_STATUS_HOLDING){
    h->seat_since=now;g->due=now+21500+audience_roll(a,27200);
   }
   continue;
  }
  if(o.target||o.state==11){
   conversations++;
   if(o.target&&o.state==11){
    const uint8_t*group=read_component(w,0x6f47ade9u,o.target,168,false);
    if(group&&conversation_member(group,g->actor)){
     a->talking++;
     if(o.target==g->social)continue;
     g->social=o.target;a->encounters++;
     if(ctl.api->log)ctl.api->log("resident_controls","Audience social npc=%u meeting=%u phase=%u",g->npc,g->social,(unsigned)o.phase);
    }
   }
   continue;
  }
  if(g->social){g->social=0;g->due=now+5500+audience_roll(a,6660);}
  uint32_t move=ctl.api->villager_moving?ctl.api->villager_moving(w,g->actor):0;
  if(g->move&&move!=g->move){g->move=0;h->rest_until=now+1200;}
  if(g->path||move){walking++;continue;}
  s->onsite=party_on_floor(r,ctl.party.center,11.5);
  bool idle=audience_free(w,g->actor,false);
  s->on_mark=s->onsite&&trip&&trip->stationary&&trip->arrived&&!trip->quiet&&
     !trip->mark.prepare&&!trip->mark.range&&hypot(r->x-trip->mark.point[0],r->z-trip->mark.point[2])<.7&&
     fabs(r->y-trip->mark.point[1])<.7;
  if(!idle&&s->on_mark){
   /* A verified stationary spectator can answer without leaving their spot.
    * The worker rechecks the mark and native activity before playback. */
   const uint8_t*d=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
   if(respond&&a->applause_due&&d&&d[121]==1)a->paused_samples++;
   s->stationary=d&&d[121]==1&&sof_audience_idle(d,
     read_component(w,SOF_NPC_COMMON_HASH,g->actor,SOF_NPC_COMMON_SIZE,false),
     read_component(w,645485508u,g->actor,96,false),read_component(w,10390324u,g->actor,3832,false),false,true);
  }
  s->ready=!g->social_until&&g->actor!=a->ticket.actor&&now>=h->rest_until&&(idle||s->stationary);
  if(!idle&&!s->stationary&&g->actor!=a->ticket.actor)s->on_mark=false;
  if(s->ready&&s->onsite)standing++;
  if(respond&&a->applause_due&&s->ready&&s->onsite)a->eligible_samples++;
  s->eligible=s->ready&&now>=g->due;
  if(trip&&trip->stationary&&trip->arrived)s->eligible=false;
 }
 if(a->count)audience_watch(w,a,sample);
 if(respond&&a->count)audience_answer(w,a,sample,now);
 if(!a->count||a->tail||ctl.recall.active||now<a->choose_after)return true;
 a->choose_after=now+850+audience_roll(a,680);
 size_t first=audience_roll(a,(unsigned)a->count);
 /* Keep a watcher free at a boundary. The set is roughly 30 s songs. */
 uint64_t next=a->track_end;
 if(a->accent_due&&a->accent_due<next)next=a->accent_due;
 bool soon=a->applause_due||(next&&now+5500>=next);
 if(!respond&&!soon&&!conversations&&standing>=2&&now>=a->invite_after&&
    (standing>=3||!next||next>now+11200)&&audience_pair(w,a,sample,now,first))return true;
 unsigned goal=available>1?(available*2+2)/5:0;
 if(goal>a->chair_count)goal=(unsigned)a->chair_count;
 /* Make room for someone else. Never release a manual or unrelated chair. */
 for(size_t k=0;k<a->count;k++){
  size_t i=(first+k)%a->count;PartyGuest*g=&a->guest[i];
  const SofAssignmentView*seat=sample[i].seat;
  if(!audience_owns(g,seat)||seat->status!=SOF_STATUS_HOLDING)continue;
  if(now<g->due&&!(soon&&!standing&&a->history[i].seat_since&&now>=a->history[i].seat_since+5500))continue;
  sof_native_release(g->npc);g->due=now+11500+audience_roll(a,10900);
  a->history[i].rest_until=now+2500;a->stands++;return true;
 }
 for(size_t k=0;k<a->count;k++){
  size_t i=(first+k)%a->count;PartyGuest*g=&a->guest[i];AudienceSample*s=&sample[i];
  bool wake=s->observation.state==8&&g->hours_changed&&!s->seat&&!s->observation.target&&now>=g->due;
  if(festival_arc()||quiet_spectator(g->npc)||(!s->eligible&&!wake)||g->actor==a->ticket.actor||g->path||g->move||g->social_until)continue;
  if(wake&&(!audience_free(w,g->actor,true)||(ctl.api->villager_moving&&ctl.api->villager_moving(w,g->actor))))continue;
  if(s->onsite&&standing<=(soon?2u:1u)&&!wake)continue;
  if(seated<goal&&audience_seat(w,a,i,now,live,count))return true;
  if(!wake&&walking<2&&(!s->onsite||audience_roll(a,100)<62)&&audience_walk(w,a,i,s->r,player,now)){
   g->due=now+13300+audience_roll(a,9200);return true;
  }
  /* Nothing to reserve. Give the resident time for an unforced native activity. */
  g->due=now+4800+audience_roll(a,6600);
 }
 return true;
}
