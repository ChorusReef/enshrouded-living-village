/* Native dialogue entry and cosmetic choices. The client observes a
 * versioned selection. Only the bound offline host can apply a change. */
#ifndef LV_WARDROBE_TALK_H
#define LV_WARDROBE_TALK_H
#include "talk_roster.h"
#include "talk_labels.h"
_Static_assert(sizeof lv_talk_roster/sizeof lv_talk_roster[0]==LV_MAX,"resident roster");

#define TALK_WINDOW "resident_controls.outfit"
typedef struct {uint32_t session,npc,actor,option;uint64_t when;} TalkRequest;
static SRWLOCK talk_mutex=SRWLOCK_INIT;
static TalkRequest talk_message;
static void talk_queue(uint32_t session,uint32_t npc,uint32_t actor,uint32_t option){
 AcquireSRWLockExclusive(&talk_mutex);
 talk_message=(TalkRequest){session,npc,actor,option,GetTickCount64()};
 ReleaseSRWLockExclusive(&talk_mutex);
}

static bool talk_matches(uint32_t npc,uint32_t option,uint32_t *expected){
 if(!lv_green(npc,expected))return false;
 for(size_t i=0;i<LV_MAX;i++){
  if(lv_talk_roster[i].npc==npc)return lv_talk_roster[i].option==option&&lv_talk_roster[i].preset==*expected;
 }
 return false;
}
static bool talk_in_reach(EmfWorld*w,uint32_t player,uint32_t actor){
 int64_t p[3],a[3];
 return lv_xyz(w,player,p)&&lv_xyz(w,actor,a)&&sof_distance_squared(fixed_position(p),fixed_position(a))<=25.0;
}

/* 1317040/1326332 ClientPlayerInput. Never dispatch the value present on acquisition.
 * Only the client tick owns this baseline, including during world changes. */
typedef struct {uint32_t option,target,version;} TalkAction;
_Static_assert(sizeof(TalkAction)==12,"SelectDialogOptionAction");
static struct {uint32_t session,player,version,stop;} talk_last;
static bool talk_ready;
static void talk_observe(EmfWorld*w,void*user){
 (void)user;
 if(lv_api->world_kind(w)!=EMF_WORLD_CLIENT)return;
 uint32_t session=lv_api->server_session(),player=lv_api->local_player();
 const uint8_t *input=session&&player&&lv_api->server_world()?lv_read(w,player,2518803651u,1544,false):NULL;
 if(!input){memset(&talk_last,0,sizeof talk_last);return;}
 TalkAction choice,stop;
 memcpy(&choice,input+412,sizeof choice);
 memcpy(&stop,input+424,sizeof stop);
 bool changed=session==talk_last.session&&player==talk_last.player&&choice.version!=talk_last.version;
 bool stopped=stop.version!=talk_last.stop;
 talk_last.session=session;talk_last.player=player;
 talk_last.version=choice.version;talk_last.stop=stop.version;
 if(!changed||(stopped&&stop.target==choice.target&&stop.option==choice.option))return;
 const uint8_t*t=lv_read(w,choice.target,SOF_NPC_TEMPLATE_HASH,SOF_NPC_TEMPLATE_SIZE,true);
 if(!t)return;
 uint32_t npc=lv_u32(t),preset;
 if(!talk_matches(npc,choice.option,&preset))return;
 const uint8_t*ch=lv_read(w,choice.target,4243465579u,44,false);
 if(!ch||lv_u32(ch+8)!=preset||!lv_read(w,choice.target,3125961134u,24,false)||
    !talk_in_reach(w,player,choice.target)||session!=lv_api->server_session()||player!=lv_api->local_player())return;
 talk_queue(session,npc,choice.target,choice.option);
}
static void talk_prepare(void){
 /* lv_render_install has already verified the pinned local client. */
 if(!lv_installed||talk_ready||!lv_api->window_open||!lv_api->window_update||!lv_api->window_close)return;
 talk_labels_prepare();
 lv_api->on_tick(talk_observe,NULL);
 talk_ready=true;
}

typedef struct {uint32_t owner;LvLink stand;LvSeen checked;double metres;uint32_t hidden;} Display;
static struct {
 TalkRequest who;
 uint32_t serial,revision;
 uint64_t retry,check_after;
 unsigned attempts;
 bool visible,changed,reset;
 unsigned n,chosen;
 Display list[16];
 EmfWorld *scan;
 SofPoint centre;
} panel;

static bool talk_ok(EmfWorld*w,SofNativeStatus s,TalkRequest q){
 uint32_t preset;
 return w&&lv_installed&&q.session&&s.session==q.session&&s.authorized&&world_bound(s)&&
  !ctl.party.active&&!ctl.travel.deadline&&!ctl.returning.count&&!ctl.recall.active&&!ctl.auto_pending&&!ctl.auto_aim&&!sof_preset_dialog_active()&&
  talk_matches(q.npc,q.option,&preset)&&lv_actor(w,q.actor,q.npc)&&talk_in_reach(w,lv_api->local_player(),q.actor);
}
static bool talk_free(const LvLink*stand){
 for(size_t i=0;i<clothes.book.count;i++)
  if(lv_same(stand,&clothes.book.links[i])&&clothes.book.links[i].npc!=panel.who.npc)return false;
 return true;
}
static void talk_find(uint32_t id,void*unused){
 (void)unused;Display d={.owner=id};
 if(!lv_stand(panel.scan,id,&d.stand)||!talk_free(&d.stand))return;
 d.metres=sqrt(sof_distance_squared(panel.centre,fixed_position(d.stand.xyz)));
 if(d.metres>48.0||!lv_stack_set(panel.scan,id,&d.checked))return;
 d.stand.npc=panel.who.npc;
 size_t previous=lv_index(panel.who.npc);
 bool current=previous!=LV_MAX&&lv_same(&d.stand,&clothes.book.links[previous]);
 if(current)d.hidden=clothes.book.hidden[previous];
 unsigned index=0;
 while(index<panel.n){
  Display*o=&panel.list[index];
  bool other=previous!=LV_MAX&&lv_same(&o->stand,&clothes.book.links[previous]);
  if((current&&!other)||(current==other&&d.metres<o->metres))break;
  index++;
 }
 if(index>=16)return;
 if(panel.n<16)panel.n++;
 memmove(panel.list+index+1,panel.list+index,sizeof(Display)*(panel.n-index-1));
 panel.list[index]=d;
}
static void talk_click(EmfWorld*,const EmfUiEvent*,void*);
static const char *talk_part[5]={"Head","Chest","Hands","Legs","Feet"};

static bool talk_draw(EmfWorld*w,bool opening){
 EmfUiWidget widgets[24]={0};char rows[5][235],header[140],title[128],keys[5][22];
 unsigned n=0;
 #define W(t,k,l,f) (widgets[n++]=(EmfUiWidget){.type=(t),.key=(k),.text=(l),.flags=(f)})
 snprintf(title,sizeof title,"%s   /   Change Outfit",sof_native_resident_name(panel.who.npc));
 Display *d=panel.n?&panel.list[panel.chosen]:NULL;
 if(d){
  snprintf(header,sizeof header,"Mannequin %u of %u    (%.0f m away)",panel.chosen+1,panel.n,d->metres);
  W(EMF_UI_HEADING,NULL,header,0);
  if(panel.n>1){
   W(EMF_UI_BUTTON,"prev","Previous",0);W(EMF_UI_BUTTON,"next","Next outfit",EMF_UI_SAME_LINE);
  }
  W(EMF_UI_TEXT,NULL,"Select pieces. Other slots keep their original look.",0);
  for(unsigned j=0;j<5;j++){
   bool filled=(d->checked.row.mask&(1u<<j))!=0;
   bool on=filled&&!panel.reset&&!(d->hidden&(1u<<j));
   char name[145]={0};talk_label(w,filled?d->checked.stacks[j].item:0,name,sizeof name);
   snprintf(rows[j],sizeof rows[j],"%s    %s    (%s)",talk_part[j],name,on?"Selected":filled?"Not selected":"Empty");
   snprintf(keys[j],sizeof keys[j],"piece.%u.%u",panel.chosen,j);
   W(EMF_UI_ROW,keys[j],rows[j],filled?(on?EMF_UI_SELECTED:0):EMF_UI_DISABLED);
  }
  W(EMF_UI_BUTTON,"all","Wear all",0);
 }else{
  W(EMF_UI_HEADING,NULL,"No available outfits",0);
  W(EMF_UI_TEXT,NULL,"Dress a free armour mannequin within 48 m.",0);
 }
 bool restoring=panel.reset||!d||!(d->checked.row.mask&~d->hidden);
 bool linked=lv_index(panel.who.npc)!=LV_MAX;
 W(EMF_UI_BUTTON,"restore","Restore defaults",(d?EMF_UI_SAME_LINE:0)|(!linked&&restoring?EMF_UI_DISABLED:0));
 W(EMF_UI_SEPARATOR,NULL,NULL,0);
 W(EMF_UI_TEXT,NULL,restoring&&panel.changed&&linked?"Apply to restore the original outfit.":"Clothes stay on their mannequin.",0);
 W(EMF_UI_BUTTON,"apply","Apply and close",!panel.changed||(restoring&&!linked)?EMF_UI_DISABLED:0);
 W(EMF_UI_BUTTON,"cancel",panel.changed?"Cancel":"Close",EMF_UI_SAME_LINE);
 #undef W
 EmfWindowDef def={.size=sizeof def,.id=TALK_WINDOW,.title=title,.widgets=widgets,.count=n,
   .widget_size=sizeof(EmfUiWidget),.width=20.0f,.place=EMF_UI_PLACE_RIGHT,
   .world_kind=EMF_WORLD_SERVER,.cb=talk_click,.user=(void*)(uintptr_t)panel.serial};
 return opening?lv_api->window_open(&def):lv_api->window_update(&def);
}

static bool talk_apply(EmfWorld*w){
 if(!talk_ok(w,sof_native_status(),panel.who)||!lv_offline()||!clothes.loaded||clothes.bad||clothes.book.check!=panel.revision)return false;
 uint32_t npc=panel.who.npc;
 size_t i=lv_index(npc);
 LvBook next=clothes.book;
 Display *d=panel.n?&panel.list[panel.chosen]:NULL;
 if(panel.reset||!d||!(d->checked.row.mask&~d->hidden)){
  if(i==LV_MAX)return true;
  lv_unlink(&next,i);
 }else{
  LvLink actual={0};LvSeen checked={0};
  if(!lv_stand(w,d->owner,&actual)||!lv_same(&actual,&d->stand)||!talk_free(&actual)||
     !lv_stack_set(w,d->owner,&checked)||memcmp(checked.stacks,d->checked.stacks,sizeof checked.stacks))return false;
  if(i==LV_MAX){if(next.count>=LV_MAX)return false;i=next.count++;}
  next.links[i]=d->stand;next.hidden[i]=d->hidden;
 }
 if(!lv_commit(&next))return false;
 lv_forget();clothes.offline=true;clothes.active=false;clothes.next=clothes.refresh=0;

 return true;
}
static void talk_finish(EmfWorld*w,bool save,bool close_window){
 panel.visible=false;
 if(save&&panel.changed){
  bool ok=talk_apply(w);
  if(lv_api->notify)lv_api->notify("%s",ok?"Outfit saved.":"Outfit unchanged. Check the display and try again.");
 }
 if(close_window)lv_api->window_close(TALK_WINDOW);
}
static void talk_click(EmfWorld*w,const EmfUiEvent*e,void*user){
 if(!w||!e||!panel.visible||(uint32_t)(uintptr_t)user!=panel.serial)return;
 /* Back and X must always let the player leave without a surprise change. */
 if(e->kind==EMF_UI_CLOSED){talk_finish(w,false,false);return;}
 if(e->kind!=EMF_UI_CLICK||!e->key)return;
 if(!strcmp(e->key,"cancel")){talk_finish(w,false,true);return;}
 if(!strcmp(e->key,"apply")){talk_finish(w,true,true);return;}
 if(!strcmp(e->key,"restore"))panel.reset=true;
 else if(panel.n){
  Display *d=panel.list+panel.chosen;
  if(!strcmp(e->key,"all"))d->hidden=0;
  else if(!strcmp(e->key,"next"))panel.chosen=(panel.chosen+1)%panel.n;
  else if(!strcmp(e->key,"prev"))panel.chosen=(panel.chosen+panel.n-1)%panel.n;
  else{
   unsigned index,j;
   if(sscanf(e->key,"piece.%u.%u",&index,&j)!=2||index!=panel.chosen||j>4||!(d->checked.row.mask&(1u<<j)))return;
   if(panel.reset)d->hidden=31;
   d->hidden^=1u<<j;
  }
  panel.reset=false;
 }else return;
 panel.changed=true;
 if(!talk_draw(w,false))talk_finish(w,false,true);
}

static void talk_reset(void){
 if(panel.visible)talk_finish(NULL,false,true);
 panel.retry=0;panel.attempts=0;panel.serial++;
 AcquireSRWLockExclusive(&talk_mutex);
 talk_message=(TalkRequest){0};
 ReleaseSRWLockExclusive(&talk_mutex);
}
static void talk_notice(const char*message){
 if(lv_api->notify)lv_api->notify("%s",message);
}
static void talk_update(EmfWorld*w,SofNativeStatus s,uint64_t now){
 if(!talk_ready)return;
 bool bound=s.session&&s.authorized&&world_bound(s);
 if(!bound)clothes.auto_session=0;
 if(panel.visible&&(!bound||now>=panel.check_after)){
  panel.check_after=now+500;
  if(!bound||!talk_ok(w,s,panel.who))talk_finish(w,false,true);
 }
 /* Loading may precede the offline transition. Bound the retries and leave
  * staff movement, music and seating disabled until the player enables them. */
 if(bound&&!clothes.auto_session&&panel.attempts<6&&now>=panel.retry&&lv_api->local_player()){
  panel.retry=now+3000;panel.attempts++;
  if(lv_offline()){
   clothes.auto_session=s.session;clothes.offline=true;
  }
 }
 TalkRequest q={0};
 AcquireSRWLockExclusive(&talk_mutex);
 if(talk_message.session&&now>=talk_message.when+300){q=talk_message;talk_message=(TalkRequest){0};}
 ReleaseSRWLockExclusive(&talk_mutex);
 if(!q.session||q.session!=s.session||now>q.when+4000||panel.visible)return;
 if(!bound){talk_notice("Set up this Local world to use Change Outfit.");return;}
 if(!lv_offline()){talk_notice("Change Outfit requires an offline Local game.");return;}
 if(sof_ui_is_open()||!talk_ok(w,s,q)){
  talk_notice("Stand near the resident and finish any open staff action first.");return;
 }
 int64_t p[3];if(!lv_xyz(w,q.actor,p))return;
 if(!clothes.loaded)lv_load();
 if(clothes.bad){talk_notice("Outfit data could not be verified. No changes made.");return;}
 clothes.auto_session=s.session;clothes.offline=true;
 panel.changed=panel.reset=false;panel.n=panel.chosen=0;panel.who=q;panel.serial++;
 panel.revision=clothes.book.check;panel.check_after=now+500;
 panel.centre=fixed_position(p);panel.scan=w;
 lv_api->for_each_entity(w,talk_find,NULL);panel.scan=NULL;
 size_t current=lv_index(q.npc);
 if(panel.n&&(current==LV_MAX||!lv_same(&panel.list[0].stand,&clothes.book.links[current])))panel.reset=true;
 panel.visible=talk_draw(w,true);
 if(!panel.visible)talk_notice("Close other mod windows and try Change Outfit again.");
}
#endif
