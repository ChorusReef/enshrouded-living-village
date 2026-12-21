/* Read-only cosmetic projection for the Local staff controller.
 * The mannequin retains the items. The only persisted data are the world
 * binding, resident-to-display links and excluded slots. No entity ID is saved. */
#ifndef LV_WARDROBE_LINKS_H
#define LV_WARDROBE_LINKS_H
#include "wardrobe_render.h"
#define LV_MAX 13
typedef struct { uint32_t npc, pose; int64_t xyz[3]; } LvLink;
typedef struct {
 uint32_t version,slot;
 char identity[32];
 LvLink links[LV_MAX];
 uint32_t count,hidden[LV_MAX],check,reserved;
} LvBook;
_Static_assert(offsetof(LvBook,hidden)==460&&sizeof(LvBook)==520,"outfit book v2");
typedef struct { uint32_t item,count,instance; } LvStack;
typedef struct {
 LvOutfit row;
 LvLink link;
 LvStack stacks[8];
} LvSeen;
typedef struct {
 LvBook book;
 uint32_t actors[LV_MAX],stands[LV_MAX];
 uint64_t next,refresh;
 uint32_t auto_session;
 bool loaded,bad,offline,active;
} LvHost;
static LvHost clothes;
static bool lv_installed;
static SRWLOCK lv_lock=SRWLOCK_INIT;
static struct {
 uint32_t session;
 uint64_t next;
 size_t count;
 LvSeen seen[LV_MAX];
 bool accepted[LV_MAX];
} lv_client;
static const EmfApi *lv_api;

static uint32_t lv_u32(const void*data){uint32_t x;memcpy(&x,data,4);return x;}
static const uint8_t*lv_read(EmfWorld*w,uint32_t id,uint32_t type,uint64_t size,bool tpl){
 uint64_t len=0;
 if(!id)return NULL;
 const uint8_t*p=tpl?lv_api->get_template_component(w,type,id,&len):lv_api->get_component(w,type,id,&len);
 return len==size?p:NULL;
}
static bool lv_xyz(EmfWorld*w,uint32_t id,int64_t xyz[3]){
 const uint8_t*tr=lv_read(w,id,SOF_CURRENT_TRANSFORM_HASH,SOF_CURRENT_TRANSFORM_SIZE,false);
 if(!tr)return false;
 memcpy(xyz,tr,24);
 SofPoint p=fixed_position(xyz);
 return (p.x||p.y||p.z)&&p.x>=0&&p.x<=10240&&p.z>=0&&p.z<=10240&&p.y>=-1000&&p.y<=5000;
}
static bool lv_pose(uint32_t pose){
 switch(pose){
 case 3080408500u:case 521586289u:case 2168377235u:case 2433007677u:case 2516591886u:case 3151615071u:return true;
 default:return false;
 }
}
static bool lv_stand(EmfWorld*w,uint32_t id,LvLink*out){
 static const uint8_t collection[]={0x17,0x3e,0xda,0,2,0xec,0xf6,0x41,0xad,0xb4,0xcf,0x90,0x91,0xfe,0xd0,0x19};
 static const uint8_t rig[]={0xf6,0x9d,0xb2,0x87,0x18,0x65,0xef,0x43,0x92,0x98,0xe3,0xf8,0x5a,0x62,4,0xb9};
 const uint8_t*c=lv_read(w,id,3095770427u,112,true);
 if(!c||c[32]!=1||memcmp(c+36,collection,16)||memcmp(c+52,rig,16)||lv_u32(c+104)!=5)return false;
 out->pose=lv_u32(c+108);
 return lv_pose(out->pose)&&lv_xyz(w,id,out->xyz);
}
static bool lv_same(const LvLink*a,const LvLink*b){
 /* The save loader truncates a stand to 1/16384 m. Also recognize that
  * exact coordinate when one side was recorded before the first save.
  * Two distinct unrounded positions still cannot match each other. */
 if(a->pose!=b->pose)return false;
 const uint64_t mask=~((UINT64_C(1)<<18)-1);
 bool a_saved=true,b_saved=true;
 for(unsigned j=0;j<3;j++){
  const uint64_t x=(uint64_t)a->xyz[j],y=(uint64_t)b->xyz[j];
  if(x!=(y&mask))a_saved=false;
  if(y!=(x&mask))b_saved=false;
 }
 return a_saved||b_saved||!memcmp(a->xyz,b->xyz,sizeof a->xyz);
}
/* A replicated transform on 1317040 drops the lowest 22 bits of a
 * 32.32 position (1/1024 m grid). Accept only the authoritative value
 * or its network representation for this same display entity. Keep
 * this coarser network grid out of host discovery. */
static bool lv_same_view(const LvLink*view,const LvLink*host){
 if(view->pose!=host->pose)return false;
 const uint64_t grid_mask=~((UINT64_C(1)<<22)-1);
 for(unsigned j=0;j<3;j++){
  const uint64_t v=(uint64_t)view->xyz[j],h=(uint64_t)host->xyz[j];
  if(v!=h&&v!=(h&grid_mask))return false;
 }
 return true;
}
static bool lv_stack_set(EmfWorld*w,uint32_t id,LvSeen*out){
 const uint8_t*inventory=lv_read(w,id,2979342505u,96,false);
 if(!inventory)return false;
 memcpy(out->stacks,inventory,sizeof out->stacks);
 out->row.mask=0;
 for(unsigned j=0;j<8;j++){
  LvStack item=out->stacks[j];
  if(!item.count){if(item.instance)return false;continue;}
  if(item.count!=1||j>=5||!lv_clothing(item.item,j))return false;
  if(item.instance){
   const uint8_t*state=lv_read(w,item.instance,976202869u,20,false);
   if(!state||lv_u32(state)!=id||state[4]!=j||lv_u32(state+8)!=item.item||(state[14]&1))return false;
  }
  out->row.mask|=(uint8_t)(1u<<j);
 }
 return out->row.mask!=0;
}
static bool lv_actor(EmfWorld*w,uint32_t entity,uint32_t npc){
 const uint8_t*t=lv_read(w,entity,SOF_NPC_TEMPLATE_HASH,SOF_NPC_TEMPLATE_SIZE,true);
 return t&&lv_u32(t)==npc;
}
static void lv_forget(void){
 AcquireSRWLockExclusive(&lv_lock);
 memset(&lv_client,0,sizeof lv_client);
 lv_render_clear();
 ReleaseSRWLockExclusive(&lv_lock);
}
static void lv_reset(void){clothes=(LvHost){0};lv_forget();}
static bool lv_same_bag(const uint8_t*bag,const LvStack*host){
 if(!bag)return false;
 LvStack client[8];memcpy(client,bag,sizeof client);
 for(size_t j=0;j<8;j++){
  /* An empty native slot can keep a previous template ID. */
  if(host[j].count!=client[j].count||host[j].instance!=client[j].instance)return false;
  if(host[j].count&&host[j].item!=client[j].item)return false;
 }
 return true;
}
/* Client ID and native inventory must agree with this host. No component
 * pointer crosses a callback. The renderer only receives validated IDs. */
static void lv_view_tick(EmfWorld*w,void*user){
 (void)user;
 if(lv_api->world_kind(w)!=EMF_WORLD_CLIENT)return;
 uint64_t now=GetTickCount64();
 AcquireSRWLockExclusive(&lv_lock);
 if(!lv_client.count||now<lv_client.next){ReleaseSRWLockExclusive(&lv_lock);return;}
 lv_client.next=now+200;
 LvOutfit visible[LV_MAX];size_t n=0;
 memset(lv_client.accepted,0,sizeof lv_client.accepted);
 if(lv_client.session&&lv_client.session==lv_api->server_session()&&lv_api->server_world()){
  for(size_t i=0;i<lv_client.count;i++){
   const LvSeen*s=&lv_client.seen[i];LvLink actual={0};
   const uint8_t*ch=lv_read(w,s->row.actor,4243465579u,44,false);
   const uint8_t*bag=lv_read(w,s->row.owner,2979342505u,96,false);
   if(!ch||lv_u32(ch+8)!=s->row.preset||!lv_actor(w,s->row.actor,s->row.npc)||
      !lv_read(w,s->row.actor,3125961134u,24,false)||!lv_same_bag(bag,s->stacks)||
      !lv_stand(w,s->row.owner,&actual)||!lv_same_view(&actual,&s->link))continue;
   lv_client.accepted[i]=true;
   visible[n++]=s->row;
  }
 }
 if(n)lv_render_publish(lv_client.session,visible,n);else lv_render_clear();
 ReleaseSRWLockExclusive(&lv_lock);
}
static void lv_prepare(const EmfApi*a){
 lv_api=a;
 lv_installed=a&&a->on_tick&&a->server_world&&a->world_kind&&a->local_player&&
     a->for_each_entity&&a->get_template_component&&a->get_component&&lv_render_install(a);
 if(lv_installed)a->on_tick(lv_view_tick,NULL);
}
static uint32_t lv_checksum(const LvBook*b,size_t bytes){
 /* Accidental truncation or corruption only. Identity is checked independently. */
 const unsigned char*p=(const unsigned char*)b;
 uint32_t x=2166136261u;
 for(size_t i=0;i<bytes;i++)x=(x^p[i])*16777619u;
 return x;
}
static uint32_t lv_check(const LvBook*b){return lv_checksum(b,offsetof(LvBook,check));}
static bool lv_path_version(wchar_t*out,unsigned version){
 int n=swprintf(out,SOF_WORLD_PATH,L"%ls.outfits-%hs.v%u",ctl.world.content_file_w,ctl.world.identity,version);
 return ctl.world.content_file_w[0]&&n>0&&(size_t)n<SOF_WORLD_PATH;
}
static bool lv_path(wchar_t*out){return lv_path_version(out,2);}
static bool lv_valid_book(const LvBook*b){
 if(b->version!=2||b->reserved||b->slot!=ctl.world.slot||memcmp(b->identity,ctl.world.identity,32)||
    b->count>LV_MAX||b->check!=lv_check(b))return false;
 for(size_t i=0;i<b->count;i++){
  uint32_t preset;
  if(b->hidden[i]>31||!lv_green(b->links[i].npc,&preset)||!lv_pose(b->links[i].pose))return false;
  for(size_t j=0;j<i;j++)if(b->links[j].npc==b->links[i].npc||lv_same(&b->links[j],&b->links[i]))return false;
 }
 return true;
}
static bool lv_read_book(LvBook*b){
 wchar_t path[SOF_WORLD_PATH];
 if(!lv_path(path))return false;
 HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 bool legacy=false;
 /* A v1 record ends after count and the old check. Upgrade in memory.
  * Only a deliberate edit creates v2. A broken v2 must never revive v1. */
 if(file==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_FILE_NOT_FOUND){
  if(!lv_path_version(path,1))return false;
  file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  legacy=true;
 }
 if(file==INVALID_HANDLE_VALUE&&GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
 memset(b,0,sizeof *b);
 if(file==INVALID_HANDLE_VALUE){
  b->version=2;b->slot=ctl.world.slot;
  memcpy(b->identity,ctl.world.identity,32);b->check=lv_check(b);return true;
 }
 DWORD n=0;
 LARGE_INTEGER length;
 DWORD bytes=legacy?464:sizeof *b;
 bool ok=GetFileSizeEx(file,&length)&&length.QuadPart==bytes&&ReadFile(file,b,bytes,&n,NULL)&&n==bytes;
 CloseHandle(file);
 if(ok&&legacy){
  if(b->version!=1||b->hidden[0]!=lv_checksum(b,offsetof(LvBook,hidden)))return false;
  b->version=2;b->hidden[0]=0;b->check=lv_check(b);
 }
 return ok&&lv_valid_book(b);
}
static void lv_unlink(LvBook*b,size_t index){
 size_t last=--b->count;
 b->links[index]=b->links[last];b->hidden[index]=b->hidden[last];
 memset(b->links+last,0,sizeof(LvLink));b->hidden[last]=0;
}
static bool lv_commit(LvBook*b){
 wchar_t path[SOF_WORLD_PATH];LvBook disk;
 b->check=lv_check(b);
 if(!lv_path(path)||!header_bound()||!lv_valid_book(b)||!lv_read_book(&disk)||
    memcmp(&disk,&clothes.book,sizeof disk))return false;
 if(write_profile_bytes(path,(const char*)b,sizeof *b,true)!=ERROR_SUCCESS)return false;
 if(!lv_read_book(&disk)||memcmp(&disk,b,sizeof disk)){clothes.bad=true;lv_forget();return false;}
 clothes.book=disk;return true;
}
static bool lv_offline(void){
 /* The last complete host transition must be offline. Use the game's
  * directory even if a shortcut has a different working directory. */
 wchar_t path[SOF_WORLD_PATH];
 DWORD n=GetModuleFileNameW(NULL,path,SOF_WORLD_PATH);
 if(!n||n>=SOF_WORLD_PATH)return false;
 wchar_t*slash=wcsrchr(path,L'\\');
 static const wchar_t suffix[]=L"\\enshrouded.log";
 if(!slash||sizeof suffix/sizeof *suffix>SOF_WORLD_PATH-(size_t)(slash-path))return false;
 memcpy(slash,suffix,sizeof suffix);
 FILE*f=_wfopen(path,L"rb");if(!f)return false;
 char line[1024];bool ok=false;
 while(fgets(line,sizeof line,f)){
  if(strstr(line,"[Session] started transition from "))ok=false;
  if(strstr(line,"[Session] finished transition from "))ok=strstr(line,"(current='Host_Offline')")!=NULL;
 }
 if(ferror(f))ok=false;
 fclose(f);return ok;
}
static void lv_load(void){
 clothes.loaded=true;clothes.bad=!lv_read_book(&clothes.book);
 if(clothes.bad)feedback("Outfit records could not be verified. No changes made.");
 if(!clothes.bad&&clothes.book.count)clothes.offline=lv_offline();
}
static size_t lv_index(uint32_t npc){
 for(size_t i=0;i<clothes.book.count;i++)if(clothes.book.links[i].npc==npc)return i;
 return LV_MAX;
}
typedef struct {
 EmfWorld*w;
 bool choosing;
 SofPoint at;
 LvLink near_stand;
 uint32_t near_id;
 unsigned nearby;
 uint32_t actors[LV_MAX],stands[LV_MAX];
 unsigned matches[LV_MAX],found[LV_MAX];
} LvScan;
static void lv_visit(uint32_t entity,void*user){
 LvScan*s=user;LvLink stand={0};
 if(lv_stand(s->w,entity,&stand)){
  if(s->choosing){
   if(sof_distance_squared(s->at,fixed_position(stand.xyz))<=9){
    s->nearby++;s->near_id=entity;s->near_stand=stand;
   }
  }else for(size_t i=0;i<clothes.book.count;i++)if(lv_same(&stand,&clothes.book.links[i])){
   s->stands[i]=entity;s->found[i]++;
  }
 }
 if(!s->choosing){
  const uint8_t*t=lv_read(s->w,entity,SOF_NPC_TEMPLATE_HASH,SOF_NPC_TEMPLATE_SIZE,true);
  if(t){
   size_t i=lv_index(lv_u32(t));
   if(i<LV_MAX){s->actors[i]=entity;s->matches[i]++;}
  }
 }
}
static void lv_discover(EmfWorld*w){
 LvScan scan={.w=w};
 lv_api->for_each_entity(w,lv_visit,&scan);
 for(size_t i=0;i<clothes.book.count;i++){
  clothes.actors[i]=scan.matches[i]==1?scan.actors[i]:0;
  clothes.stands[i]=scan.found[i]==1?scan.stands[i]:0;
 }
}
static void lv_action(EmfWorld*w,SofNativeStatus s,uint32_t npc,bool remove){
 uint32_t preset;
 if(!lv_installed||!controls(s)||!npc||s.selected_npc_id!=npc||!lv_green(npc,&preset)||ctl.auto_pending||ctl.auto_aim||ctl.recall.active){
  feedback("Choose a compatible resident outside the gathering.");return;
 }
 if(!clothes.loaded)lv_load();
 if(clothes.bad){feedback("Outfit records could not be verified. No changes made.");return;}
 if(!lv_offline()){feedback("Change outfits in a private offline game.");return;}
 size_t i=lv_index(npc);LvBook next=clothes.book;
 if(remove){
  if(i==LV_MAX)return;
  lv_unlink(&next,i);
 }else{
  if(i!=LV_MAX||next.count>=LV_MAX)return;
  int64_t xyz[3];
  if(!lv_xyz(w,lv_api->local_player(),xyz)){feedback("Your position is unavailable.");return;}
  LvScan scan={.w=w,.choosing=true,.at=fixed_position(xyz)};
  lv_api->for_each_entity(w,lv_visit,&scan);
  if(scan.nearby!=1){feedback("Stand within 3 m of just one armour mannequin.");return;}
  LvSeen check={0};
  if(!lv_stack_set(w,scan.near_id,&check)){feedback("Dress the mannequin with compatible clothing first.");return;}
  scan.near_stand.npc=npc;
  for(size_t j=0;j<next.count;j++)if(lv_same(&scan.near_stand,&next.links[j])){
   feedback("That mannequin belongs to %s.",sof_native_resident_name(next.links[j].npc));return;
  }
  next.hidden[next.count]=0;next.links[next.count++]=scan.near_stand;
 }
 if(!lv_commit(&next)){feedback("Could not save the outfit. Reopen the world and try again.");return;}
 lv_forget();clothes.active=false;clothes.next=clothes.refresh=0;
 if(!remove)clothes.offline=true;
 feedback(remove?"Restored the normal outfit for %s.":"%s is linked to this mannequin. Items stay on display.",sof_native_resident_name(npc));
}
static void lv_host_tick(EmfWorld*w,SofNativeStatus s,uint64_t now){
 if(!lv_installed)return;
 if(!controls(s)&&!(s.session&&s.session==clothes.auto_session&&s.authorized&&world_bound(s))){
  if(clothes.active)lv_forget();
  clothes.active=false;clothes.loaded=false;clothes.offline=false;clothes.next=0;
  return;
 }
 if(!clothes.loaded)lv_load();
 if(clothes.bad||!clothes.book.count||!clothes.offline||now<clothes.next)return;
 clothes.next=now+500;
 /* Discover at activation and on demand. Avoid a world sweep on every
  * step. Missing links may retry when the player returns to the display. */
 bool resolve=!clothes.active;
 int64_t player[3];bool nearby=lv_xyz(w,lv_api->local_player(),player);
 if(now>=clothes.refresh)for(size_t i=0;i<clothes.book.count;i++){
  if((!clothes.actors[i]||!clothes.stands[i])&&nearby&&
      sof_distance_squared(fixed_position(player),fixed_position(clothes.book.links[i].xyz))<=56*56)resolve=true;
 }
 if(resolve){lv_discover(w);clothes.refresh=now+15000;}
 clothes.active=true;
 LvSeen active[LV_MAX]={0};size_t n=0;
 for(size_t i=0;i<clothes.book.count;i++){
  const LvLink*link=&clothes.book.links[i];
  uint32_t actor=clothes.actors[i],owner=clothes.stands[i],preset;LvLink stand={0};
  if(!lv_green(link->npc,&preset))continue;
  if(!lv_actor(w,actor,link->npc)){clothes.actors[i]=0;continue;}
  if(!lv_stand(w,owner,&stand)||!lv_same(&stand,link)){clothes.stands[i]=0;continue;}
  LvSeen*row=&active[n];row->link=*link;
  row->row=(LvOutfit){.npc=link->npc,.actor=actor,.owner=owner,.preset=preset};
  if(lv_stack_set(w,owner,row)){
   row->row.mask&=(uint8_t)~clothes.book.hidden[i];
   if(row->row.mask)n++;
  }
 }
 AcquireSRWLockExclusive(&lv_lock);
 if(!n||lv_client.count!=n||memcmp(lv_client.seen,active,n*sizeof *active)){
  memset(lv_client.accepted,0,sizeof lv_client.accepted);lv_render_clear();
 }
 lv_client.session=s.session;lv_client.count=n;
 memcpy(lv_client.seen,active,n*sizeof *active);
 ReleaseSRWLockExclusive(&lv_lock);
}
static void lv_summary(SofUiSummary*summary,uint32_t npc){
 uint32_t preset;
 if(!lv_installed||!npc||!lv_green(npc,&preset)||!clothes.loaded)return;
 if(clothes.bad)return;
 size_t i=lv_index(npc);
 summary->wardrobe_supported=true;
 summary->wardrobe_busy=ctl.auto_aim||ctl.auto_pending||ctl.recall.active;
 summary->wardrobe_linked=i!=LV_MAX;
 bool accepted=false,ready=false;
 AcquireSRWLockShared(&lv_lock);
 for(size_t k=0;k<lv_client.count;k++)if(lv_client.seen[k].row.npc==npc){
  accepted=lv_client.accepted[k];ready=true;break;
 }
 ReleaseSRWLockShared(&lv_lock);
 summary->wardrobe_status=i==LV_MAX?"Outfit    /    Original clothes":
  !clothes.offline?"Outfit    /    Offline only":
  !clothes.actors[i]||!clothes.stands[i]?"Outfit    /    Waiting for resident and display":
  !ready?"Outfit    /    Check clothes on mannequin":
  !accepted?"Outfit    /    Waiting for local view":
  "Outfit    /    Active";
}
#endif
