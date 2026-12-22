/* Festival travel. Server thread only. Tokens never point into a
 * party, and SESSION_ENDED can be delivered off-thread, even after reload. */
static uintptr_t travel_sequence;
static bool quiet_spectator(uint32_t npc){
 switch(npc){
 case 757847452u:case 974506154u:case 1201801546u:case 2103948589u:
 case 2242206866u:case 3689431984u:case 4057418535u:return true;
 default:return false;
 }
}
static FestivalTrip*travel_find(const PartyGuest*g){
 for(size_t i=0;i<ctl.travel.count;i++){
  FestivalTrip*t=&ctl.travel.rows[i];
  if(t->mark.actor==g->actor&&t->mark.npc==g->npc)return t;
 }
 return NULL;
}
static SofPoint trip_home(const FestivalTrip*t){
 float h[3];memcpy(h,t->mark.original,12);return (SofPoint){h[0],h[1],h[2]};
}
static bool valid_trip_point(SofPoint p){
 return p.x>=0&&p.x<=10240&&p.z>=0&&p.z<=10240&&p.y>=-1000&&p.y<=5000;
}
static bool trip_position(EmfWorld*w,uint32_t actor,SofPoint*out){
 const void*tr=read_component(w,SOF_CURRENT_TRANSFORM_HASH,actor,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!tr)return false;
 int64_t xyz[3];memcpy(xyz,tr,sizeof xyz);
 *out=fixed_position(xyz);
 return valid_trip_point(*out)&&(out->x||out->y||out->z);
}
static bool trip_current(EmfWorld*w,const FestivalTrip*t){
 const SofFestivalMark*m=&t->mark;
 PartyGuest g={.actor=m->actor,.npc=m->npc};
 if(m->session!=ctl.session||!audience_identity(w,&g,&(AudienceHistory){.spawn=t->spawn}))return false;
 const void*s=read_component(w,SOF_NPC_SAVED_HASH,m->actor,SOF_NPC_SAVED_SIZE,false);
 /* Sleeping and happiness are mutable, even when placement never changed. */
 return s&&!memcmp(m->original,s,13)&&!memcmp(m->original+16,(const uint8_t*)s+16,4);
}
static FestivalTrip*travel_register(EmfWorld*w,const PartyGuest*g,bool quiet){
 if(!ctl.api->teleport||ctl.travel.deadline)return NULL;
 FestivalTrip*t=travel_find(g);if(t)return t;
 if(ctl.travel.count>=28)return NULL;
 for(size_t i=0;i<ctl.travel.count;i++)
  if(ctl.travel.rows[i].mark.actor==g->actor||ctl.travel.rows[i].mark.npc==g->npc)return NULL;
 const uint8_t*s=read_component(w,SOF_NPC_SAVED_HASH,g->actor,SOF_NPC_SAVED_SIZE,false);
 if(!s||s[12]>1)return NULL;
 t=&ctl.travel.rows[ctl.travel.count];
 *t=(FestivalTrip){.quiet=quiet,.mark={.actor=g->actor,.npc=g->npc,.session=ctl.session}};
 memcpy(t->mark.original,s,20);
 float range;memcpy(&range,s+16,4);
 t->spawn=audience_stamp(w,g->actor);
 SofPoint home=trip_home(t);
 if(!valid_trip_point(home)||(!home.x&&!home.y&&!home.z)||!isfinite(range)||range<0||!trip_current(w,t))return NULL;
 t->stationary=quiet||(s[12]&&range==0);
 t->mark.range=t->stationary?0.f:s[12]?fminf(range,4.f):4.f;
 /* The immutable placement bytes remain the guard, not necessarily the
  * destination. A zero-range resident belongs at its authored station.
  * Don't restore someone into a chair/bed after the lease has ended. */
 t->origin=home;
 const uint8_t*d=read_component(w,SOF_NPC_DYNAMIC_HASH,g->actor,SOF_NPC_DYNAMIC_SIZE,false);
 SofPoint p;
 if(!(s[12]&&range==0)&&d&&d[0]!=8&&d[0]!=9&&d[0]!=17&&trip_position(w,g->actor,&p))
  t->origin=p;
 const uint8_t*transform=read_component(w,SOF_CURRENT_TRANSFORM_HASH,g->actor,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(transform){
  float q[4];memcpy(q,transform+24,16);
  double angle=atan2(2*(q[0]*q[2]+q[1]*q[3]),1-2*(q[0]*q[0]+q[1]*q[1]));
  if(isfinite(angle))t->yaw=(float)(angle*180/acos(-1.));
 }
 /* An encore may start before an earlier social encounter has finished.
  * Keep the first departure point, never the stage as a second origin. */
 for(size_t i=0;i<ctl.returning.count;i++){
  FestivalTrip*old=&ctl.returning.rows[i];
  if(old->done||old->mark.npc!=g->npc)continue;
  if(old->token)return NULL;
  if(old->mark.actor==g->actor&&old->expires>GetTickCount64()&&trip_current(w,old)){
   t->origin=old->origin;t->yaw=old->yaw;t->inherited=old->away;
  }
  old->done=true;
 }
 ctl.travel.count++;return t;
}
/* Movement is not a request to play an emote. An idle resident with a
 * previous decision still recorded can travel once its target is gone. */
static bool travel_ready(EmfWorld*w,FestivalTrip*t,const SofResidentView*r,uint64_t now,bool wake,bool prepare){
 if(!t||!r||r->entity!=t->mark.actor||!trip_current(w,t))return false;
 uint32_t e=r->entity;
 const uint8_t*d=read_component(w,SOF_NPC_DYNAMIC_HASH,e,SOF_NPC_DYNAMIC_SIZE,false);
 const uint8_t*c=read_component(w,SOF_NPC_COMMON_HASH,e,SOF_NPC_COMMON_SIZE,false);
 const uint8_t*dialog=read_component(w,645485508u,e,96,false);
 if(!d||!c||!dialog||(ctl.api->villager_moving&&ctl.api->villager_moving(w,e)))return false;
 uint32_t target=sof_reaction_id(c+64),bed=sof_reaction_id(c+72);
 uint32_t social=sof_reaction_id(d+8);
 bool busy=social||d[12]>1||d[2]==4||dialog[8]||dialog[73]||sof_reaction_id(dialog+4);
 /* Only travel_face asks about an arrived trip without a return deadline.
  * Never broaden the rules for initial placement, task completion or return. */
 bool facing=!prepare&&t->arrived&&!t->expires&&!t->returning&&!t->done&&
             t->stationary&&!t->mark.range&&!t->mark.prepare;
 if(facing&&((c[0]&11u)||memcmp(c+1660,(uint8_t[16]){0},16)))return false;
 bool idle=d[0]==3||d[0]==7||d[0]==13||d[0]==14;
 bool searching=d[0]==5&&!target&&(d[2]==2||d[2]==3);
 bool own_bed_approach=bed&&target==bed&&d[2]==5&&(d[0]==6||d[0]==13);
 if(!busy&&((idle&&(!target||(target==bed&&d[2]==7)))||(searching&&!prepare)||(t->expires&&own_bed_approach)))return true;
 /* An already gathered spectator can still acquire an approach to its
  * own bed. Under the borrowed schedule ask the worker to finish exactly
  * that task, keeping the 0 m stage mark. Never teleport on this sample. */
 if(!busy&&wake&&facing&&own_bed_approach&&now>=t->prepare_after){
  SofFestivalMark m=t->mark;
  m.prepare=true;m.state=d[0];m.decision=d[2];m.target=target;
  sof_native_festival_mark(&m);
  t->prepare_after=now+20000;
  ctl.travel.next=now+500;
  if(ctl.api->log)ctl.api->log("resident_controls","Festival bed approach finish requested npc=%u actor=%u bed=%u",
   m.npc,e,bed);
  return false;
 }
 /* A paused guest can retain a past partner or phase throughout a targetless
  * search or an approach to their own bed. Allow only a turn on the mark.
  * A live conversation, an outstanding worker request and real dialogue win. */
 if(facing&&busy&&d[121]==1&&!dialog[8]&&!dialog[73]&&d[2]!=4&&now>=t->prepare_after&&
    (searching||(wake&&own_bed_approach)||(idle&&!target&&d[2]<=1))){
  const uint8_t*group=social?read_component(w,0x6f47ade9u,social,168,false):NULL;
  if(!group||!conversation_member(group,e))return true;
 }
 if(now>=t->report_after&&ctl.api->log){
  ctl.api->log("resident_controls","Festival waiting npc=%u state=%u decision=%u target=%u bed=%u busy=%u wake=%u paused=%u social=%u phase=%u dialogue=%u lastActor=%u",
   t->mark.npc,d[0],d[2],target,bed,(unsigned)busy,(unsigned)wake,d[121],social,d[12],dialog[8],sof_reaction_id(dialog+4));
  t->report_after=now+12000;
 }
 if(busy||!prepare||now<t->prepare_after)return false;
 bool rest=wake&&bed&&target==bed&&d[2]==5&&(d[0]==6||d[0]==8||d[0]==13);
 bool furniture=target&&d[2]==2&&(d[0]==6||d[0]==9||d[0]==13);
 if(furniture){
  const uint8_t*seat=read_component(w,SOF_CHAIR_TEMPLATE_HASH,target,SOF_CHAIR_TEMPLATE_SIZE,true);
  furniture=seat&&seat[3];
 }
 if(rest||furniture||d[0]==17||searching||(d[0]==4&&!target)){
  SofFestivalMark m=t->mark;m.prepare=true;
  m.state=d[0];m.decision=d[2];m.target=target;
  m.point[0]=(float)r->x;m.point[1]=(float)r->y;m.point[2]=(float)r->z;m.range=3;
  sof_native_festival_mark(&m);t->prepare_after=now+500;
 }
 return false;
}
static void travel_callback(EmfWorld*w,const EmfTeleportResult*r,void*user){
 if(!r||(r->flags&EMF_TELEPORT_SESSION_ENDED)||!w||!user)return;
 for(unsigned pass=0;pass<2;pass++){
 FestivalTravel*v=pass?&ctl.returning:&ctl.travel;
 for(size_t i=0;i<v->count;i++){
  FestivalTrip*t=&v->rows[i];
  if(t->token!=(uintptr_t)user||r->entity!=t->mark.actor)continue;
  t->token=0;
  if(!trip_current(w,t)){t->done=true;return;}
  /* Turning in place is neither a new arrival nor a new departure.
   * Only the next observation can confirm which way the body faces. */
  if(t->arrived&&!t->returning){
   if(ctl.api->log)ctl.api->log("resident_controls","Festival turn result npc=%u actor=%u status=%u offset=%.2f",
     t->mark.npc,r->entity,r->status,r->distance);
   return;
  }
  if(r->status==EMF_TELEPORT_MOVED){
   if(t->returning){
    SofPoint landed;
    t->done=!(r->flags&EMF_TELEPORT_OFF_TARGET)&&trip_position(w,r->entity,&landed)&&
            sof_distance_squared(t->origin,landed)<.36;
   }
   else{
    t->away=true;t->arrived=!(r->flags&EMF_TELEPORT_OFF_TARGET);
    if(t->arrived&&!t->expires)sof_native_festival_mark(&t->mark);
   }
  }
  if(ctl.api->log)ctl.api->log("resident_controls","Festival %s npc=%u actor=%u status=%u offset=%.2f stationary=%d",
   t->returning?"return":"arrival",t->mark.npc,r->entity,r->status,r->distance,(int)t->stationary);
  return;
 }
 }
}
static void travel_request(EmfWorld*w,FestivalTrip*t,SofPoint point,float yaw,uint64_t now,bool returning){
 t->returning=returning;
 if(returning||!t->arrived){t->retry=now+2000;t->attempts++;}
 t->token=++travel_sequence;if(!t->token)t->token=++travel_sequence;
 EmfTeleport q={.size=sizeof q,.entity=t->mark.actor,.x=point.x,.y=point.y,.z=point.z,
  .flags=EMF_TELEPORT_FACE_YAW,.yaw_deg=yaw,.cb=travel_callback,.user=(void*)t->token};
 if(!ctl.api->teleport(w,&q)){
  t->token=0;
  if(ctl.api->log)ctl.api->log("resident_controls","Festival travel refused npc=%u returning=%d",t->mark.npc,(int)returning);
 }
}
static bool trip_clear(EmfWorld*w,SofPoint*p){
 const double offsets[][2]={{0,0},{-.28,-.28},{-.28,.28},{.28,-.28},{.28,.28}};
 for(int i=0;i<5;i++){
  double x=p->x+offsets[i][0],z=p->z+offsets[i][1],y;
  if(!festival_floor(w,x,z,ctl.party.center.y,&y)||fabs(y-ctl.party.center.y)>.65)return false;
  if(!i)p->y=y;else if(fabs(p->y-y)>.26)return false;
  for(int k=1;k<=7;k++){
   EmfBlockInfo b={.size=sizeof b};
   if(!ctl.api->block_at(w,(float)x,(float)(p->y+.15+.25*k),(float)z,&b)||b.kind!=EMF_BLOCK_EMPTY)return false;
  }
 }
 return true;
}
/* A Festival with teleport support uses stationary standing room. Work in chair space.
 * Fill the centre and alternate sides. Further arcs are staggered. */
static bool festival_arc(void){return ctl.api->teleport!=NULL;}
static SofPoint arc_spot(SofPoint c,SofPoint d,unsigned k){
 unsigned row=k<11?0:k<25?1:k<42?2:3;
 unsigned j=k-(unsigned[]){0,11,25,42}[row];
 double angle=((row&1)?(j/2+.5):(double)((j+1)/2))*(j%2?-1:1)*
              (double[]){16,12,10,8.5}[row]*acos(-1.)/180;
 double radius=4.65+1.48*row;
 double lateral=radius*sin(angle),depth=2.3+radius*cos(angle);
 return (SofPoint){c.x+d.x*depth+d.z*lateral,c.y,c.z+d.z*depth-d.x*lateral};
}
static bool travel_spot(EmfWorld*w,FestivalAudience*a,const SofResidentView*r,size_t n,SofPoint player,SofPoint*out){
 SofPoint d=a->forward,c=ctl.party.center;
 for(unsigned trial=0;trial<10;trial++){
  unsigned k=ctl.travel.cursor++%(festival_arc()?60:45),j=k%9;
  double lateral=((j+1)/2)*(j%2?-1.42:1.42),depth=3.8+(k/9)*1.36;
  SofPoint p=festival_arc()?arc_spot(c,d,k):(SofPoint){c.x+d.x*depth+d.z*lateral,c.y,c.z+d.z*depth-d.x*lateral};
  if(!valid_trip_point(p)||sof_distance_squared(p,player)<1.69)continue;
  bool clear=true;
  for(size_t i=0;i<n&&clear;i++)if(r[i].spawned&&sof_distance_squared(p,(SofPoint){r[i].x,r[i].y,r[i].z})<1.21)clear=false;
  for(size_t i=0;i<ctl.travel.count&&clear;i++){
   const FestivalTrip*t=&ctl.travel.rows[i];const float*h=t->mark.point;
   if((t->token||t->arrived)&&hypot(p.x-h[0],p.z-h[2])<1.12)clear=false;
  }
  for(size_t i=0;i<a->chair_count&&clear;i++){
   const void*tr=read_component(w,SOF_CURRENT_TRANSFORM_HASH,a->chairs[i],SOF_CURRENT_TRANSFORM_SIZE,false);
   if(tr){int64_t xyz[3];memcpy(xyz,tr,24);if(sof_distance_squared(p,fixed_position(xyz))<1.21)clear=false;}
  }
  if(clear&&trip_clear(w,&p)){
   float eyes[]={(float)p.x,(float)(p.y+1.45),(float)p.z};
   float stage[]={(float)c.x,(float)(c.y+1.2),(float)c.z};
   EmfBlockInfo wall={.size=sizeof wall};
   if(ctl.api->find_wall(w,eyes,stage,&wall))continue;
   *out=p;return true;
  }
 }
 return false;
}
static void travel_invite(EmfWorld*w,FestivalAudience*a,FestivalTrip*t,const SofResidentView*r,size_t n,SofPoint player,uint64_t now){
 if(t->arrived||t->token||t->attempts>=3||now<t->retry||now<ctl.travel.next||a->tail||!trip_current(w,t))return;
 ctl.travel.next=now+500;
 SofPoint p;
 if(!travel_spot(w,a,r,n,player,&p)){
  t->retry=now+5000;
  if(!t->blocked&&ctl.api->log)ctl.api->log("resident_controls","Festival awaiting clear floor npc=%u",t->mark.npc);
  t->blocked=true;return;
 }
 t->mark.point[0]=(float)p.x;t->mark.point[1]=(float)p.y;t->mark.point[2]=(float)p.z;
 float yaw=(float)(atan2(ctl.party.center.x-p.x,ctl.party.center.z-p.z)*180/acos(-1.));
 travel_request(w,t,p,yaw,now,false);
}
static bool travel_on_mark(const FestivalTrip*t,const SofResidentView*r){
 const float*m=t->mark.point;
 return t->stationary&&!t->mark.prepare&&!t->mark.range&&
        sof_distance_squared((SofPoint){r->x,r->y,r->z},(SofPoint){m[0],m[1],m[2]})<=.49;
}
/* Check the body, allowing head turns and short glances. Back off if
 * native AI keeps overriding a correction, then rearm after alignment. */
static void travel_face(EmfWorld*w,FestivalTrip*t,const SofResidentView*r,SofPoint player,uint64_t now,
                        bool wake,const SofPoint*forward){
 if(t->token||t->expires||t->returning||t->done||!t->arrived||now<t->look_after||now<ctl.travel.next)return;
 t->look_after=now+2000;
 bool previous=t->turned!=0;t->turned=0;
 SofPoint c=ctl.party.center;
 const uint8_t*tr=read_component(w,SOF_CURRENT_TRANSFORM_HASH,t->mark.actor,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!tr)return;
 int64_t xyz[3];memcpy(xyz,tr,sizeof xyz);
 SofPoint p=fixed_position(xyz);
 const float*m=t->mark.point;
 if(!valid_trip_point(p)||sof_distance_squared(p,(SofPoint){m[0],m[1],m[2]})>.49||
    sof_distance_squared(p,player)<2.25)return;
 float q[4];memcpy(q,tr+24,16);
 double norm=q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3];
 if(!(norm>.98&&norm<1.02)||!travel_ready(w,t,r,now,wake,false))return;
 /* Conductors look out along the chair's forward axis even on a fallback
  * row ahead of the chair. Each onlooker instead looks in toward the chair. */
 double x=forward?forward->x:c.x-p.x,z=forward?forward->z:c.z-p.z;
 double fx=2*(q[0]*q[2]+q[1]*q[3]),fz=norm-2*(q[0]*q[0]+q[1]*q[1]);
 double len=hypot(x,z)*hypot(fx,fz);
 if(!(len>.5))return;
 double dot=(x*fx+z*fz)/len;
 if(dot>=.70710678){
  if(t->corrections&&ctl.api->log)ctl.api->log("resident_controls","Festival turn aligned npc=%u dot=%.3f",t->mark.npc,dot);
  t->corrections=0;return;
 }
 if(!previous||sof_distance_squared(t->turn_sample,p)>.0025){t->turn_sample=p;t->turned=1;return;}
 SofPoint floor=p;
 if(!trip_clear(w,&floor)||fabs(floor.y-p.y)>.26)return;
 if(t->corrections<4)t->corrections++;
 t->look_after=now+(8000u<<(t->corrections-1));ctl.travel.next=now+500;
 if(ctl.api->log)ctl.api->log("resident_controls","Festival turn npc=%u actor=%u dot=%.3f",t->mark.npc,t->mark.actor,dot);
 travel_request(w,t,p,(float)(atan2(x,z)*180/acos(-1.)),now,false);
}
static void conductor_tick(EmfWorld*w,FestivalAudience*a,SofNativeStatus status,const SofResidentView*r,size_t n,
                           const SofAssignmentView*seats,size_t ns,uint64_t now,SofPoint player){
 ctl.travel.conducting=0;
 if(!ctl.api->teleport||a->tail)return;
 const uint8_t*transform=read_component(w,SOF_CURRENT_TRANSFORM_HASH,ctl.party.musician_chair,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!transform)return;
 float q[4];memcpy(q,transform+24,16);
 double norm=q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3];
 if(!(norm>.98&&norm<1.02))return;
 double dx=1-2*(q[1]*q[1]+q[2]*q[2]),dz=2*(q[0]*q[2]-q[3]*q[1]),len=hypot(dx,dz);
 if(!(len>.5))return;
 dx/=len;dz/=len;
 SofPoint forward={-dz,0,dx};
 for(unsigned k=0;k<2;k++){
  uint32_t npc=k?2797365275u:1640210983u;
  const SofResidentView*v=resident(r,n,npc);
  if(!v||!v->entity||assignment(seats,ns,npc)||status.guest_pending==npc||status.guest_visiting==npc)continue;
  PartyGuest*g=&ctl.travel.conductors[k];
  if(!g->actor)*g=(PartyGuest){.actor=v->entity,.npc=npc};
  if(g->actor!=v->entity)continue;
  FestivalTrip*t=travel_register(w,g,true);
  if(!t||!trip_current(w,t))continue;
  bool watching=t->arrived&&travel_on_mark(t,v);
  party_sleep_schedule(w,g,status.day_hour,ctl.ignore_bedtimes,watching);
  if(!g->hours_changed&&sof_sleep_window(status.day_hour,v->sleep_hour,v->wake_hour))continue;
  if(t->arrived){
   sof_native_festival_mark(&t->mark);
   /* Match gesture.lua's opening cue. A lost cue skips a whole song.
    * Bits 0 and 1 identify Chester and Mei-Yin respectively. */
   if(sof_distance_squared((SofPoint){v->x,v->y,v->z},ctl.party.center)<=36 &&
      (!ctl.api->villager_moving||!ctl.api->villager_moving(w,v->entity)))
    ctl.travel.conducting|=1u<<k;
   if(watching)travel_face(w,t,v,player,now,ctl.ignore_bedtimes&&g->hours_changed&&!g->hours_superseded,&forward);
   else t->turned=0;
   continue;
  }
  if(t->token||now<t->retry||t->attempts>=3||!travel_ready(w,t,v,now,ctl.ignore_bedtimes,true))continue;
  SofPoint p=ctl.party.center;
  bool clear=false;
  for(unsigned option=0;option<4;option++){
   double across=(k?1:-1)*(1.25+.3*(option%2)),forward=option<2?-2.2:1.85;
   p=(SofPoint){ctl.party.center.x+dx*across-dz*forward,ctl.party.center.y,ctl.party.center.z+dz*across+dx*forward};
   if(valid_trip_point(p)&&trip_clear(w,&p)){clear=true;break;}
  }
  if(!clear){t->retry=now+3000;continue;}
  t->mark.point[0]=(float)p.x;t->mark.point[1]=(float)p.y;t->mark.point[2]=(float)p.z;
  travel_request(w,t,p,(float)(atan2(-dz,dx)*180/acos(-1.)),now,false);
 }
}
static void travel_end(EmfWorld*w){
 if(!ctl.travel.count)return;
 sof_native_festival_mark(NULL);
 for(unsigned i=0;i<2;i++){
  PartyGuest*g=&ctl.travel.conductors[i];
  FestivalTrip*t=travel_find(g);
  if(t&&trip_current(w,t))party_sleep_hours(w,g,0,false);
 }
 uint64_t now=GetTickCount64();
 ctl.travel.deadline=now+20000;ctl.travel.next=now+500;
 for(size_t i=0;i<ctl.travel.count;i++){
  FestivalTrip*t=&ctl.travel.rows[i];t->attempts=0;t->retry=0;t->expires=now+90000;
  if(t->inherited)t->away=true;
  for(size_t j=0;j<ctl.party.count;j++){
   PartyGuest*g=&ctl.party.guests[j];
   if(g->recruited&&g->actor==t->mark.actor&&g->npc==t->mark.npc)t->away=true;
  }
  if(!t->away&&!t->token)t->done=true;
 }
}
/* After the quick return pass, keep only unfinished trips. A second
 * performance can borrow the same snapshot without racing a teleport. */
static void travel_defer(uint64_t now){
 FestivalTravel*pending=&ctl.returning,*active=&ctl.travel;
 size_t n=0;
 for(size_t i=0;i<pending->count;i++){
  FestivalTrip*t=&pending->rows[i];
  if(t->done||now>=t->expires)continue;
  pending->rows[n++]=*t;
 }
 for(size_t i=0;i<active->count;i++){
  FestivalTrip*t=&active->rows[i];
  if(t->done||now>=t->expires)continue;
  size_t j=0;while(j<n&&pending->rows[j].mark.npc!=t->mark.npc)j++;
  if(j<28){pending->rows[j]=*t;if(j==n)n++;}
 }
 pending->count=n;pending->next=now+1000;
 *active=(FestivalTravel){0};
}
static bool travel_restart(void){
 FestivalTravel*v=&ctl.travel;
 if(v->count&&!v->deadline)return false;
 for(size_t i=0;i<v->count;i++)if(v->rows[i].token)return false;
 for(size_t i=0;i<ctl.returning.count;i++)if(ctl.returning.rows[i].token)return false;
 if(v->deadline)travel_defer(GetTickCount64());
 return true;
}
static bool trip_asleep_at_bed(EmfWorld*w,uint32_t actor){
 const uint8_t*d=read_component(w,SOF_NPC_DYNAMIC_HASH,actor,SOF_NPC_DYNAMIC_SIZE,false);
 if(!d||d[0]!=8||d[2]!=5)return false;
 const uint8_t*c=read_component(w,SOF_NPC_COMMON_HASH,actor,SOF_NPC_COMMON_SIZE,false);
 return c&&sof_reaction_id(c+72)&&sof_reaction_id(c+64)==sof_reaction_id(c+72);
}
static void travel_return_tick(EmfWorld*w,SofNativeStatus status,uint64_t now){
 FestivalTravel*v=&ctl.travel;
 bool background=!v->deadline;
 if(background)v=&ctl.returning;
 if(!v->count||now<v->next)return;
 if(!controls(status)||!ctl.api->teleport||status.session!=ctl.session||status.load_generation!=ctl.load_generation){
  ctl.returning=(FestivalTravel){0};if(!background)*v=(FestivalTravel){0};return;
 }
 /* Let the new audience claim its old snapshots before a return can
  * race the first roster pass. Excluded guests still go home afterwards. */
 if(background&&ctl.party.audience.active&&!ctl.party.audience.admit_after&&!ctl.party.audience.tail)return;
 v->next=now+(background?1000:300);
 SofResidentView people[SOF_UI_MAX_RESIDENTS];SofAssignmentView seats[SOF_MAX_ASSIGNMENTS];
 size_t n=sof_native_residents(people,SOF_UI_MAX_RESIDENTS),ns=sof_native_assignments(seats,SOF_MAX_ASSIGNMENTS);
 if(n>SOF_UI_MAX_RESIDENTS)n=SOF_UI_MAX_RESIDENTS;
 if(ns>SOF_MAX_ASSIGNMENTS)ns=SOF_MAX_ASSIGNMENTS;
 unsigned left=0,sent=0;
 for(size_t i=0;i<v->count;i++){
  FestivalTrip*t=&v->rows[i];const SofFestivalMark*m=&t->mark;
  if(t->done)continue;
  if(now>=t->expires){
   if(ctl.api->log)ctl.api->log("resident_controls","Festival return expired npc=%u attempts=%u",m->npc,t->attempts);
   t->done=true;continue;
  }
  if(t->token){left++;continue;}
  const SofResidentView*r=resident(people,n,m->npc);
  if(!t->away||!r||r->entity!=m->actor||!trip_current(w,t)){t->done=true;continue;}
  const SofAssignmentView*seat=assignment(seats,ns,m->npc);
  if((seat&&seat->status!=SOF_STATUS_RELEASE_PENDING)||status.guest_pending==m->npc||status.guest_visiting==m->npc){t->done=true;continue;}
  if(seat){left++;continue;}
  SofPoint current;
  if(trip_asleep_at_bed(w,m->actor)||(trip_position(w,m->actor,&current)&&sof_distance_squared(t->origin,current)<.04)){
   t->done=true;continue;
  }
  left++;
  if(sent>=2||now<t->retry||t->attempts>=3||!travel_ready(w,t,r,now,false,false))continue;
  travel_request(w,t,t->origin,t->yaw,now,true);sent++;
 }
 if(!left||(!background&&now>=v->deadline)){
  if(ctl.api->log)ctl.api->log("resident_controls","Festival dispersal %s, unresolved=%u",left?"deferred":"finished",left);
  if(left)travel_defer(now);else *v=(FestivalTravel){0};
  if(!background)feedback(left?"Festival ended. Busy guests will return when free.":"Festival ended.");
 }
}
