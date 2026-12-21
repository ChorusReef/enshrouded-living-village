#define _CRT_SECURE_NO_WARNINGS
#include "content.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static bool wide_path(const char *path,wchar_t *out,int capacity){
 return path&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,out,capacity)>0;
}
static FILE *read_content_file(const char *path){
 wchar_t wide[2048];if(!wide_path(path,wide,2048)){errno=EINVAL;return NULL;}return _wfopen(wide,L"rb");
}
#else
static FILE *read_content_file(const char *path){return fopen(path,"rb");}
#endif

/* This module deliberately has no game-process, savegame or entity-ID access. */
#define TOKEN_LIMIT 40960
#define DEPTH_LIMIT 24
typedef enum { JT_OBJECT,JT_ARRAY,JT_STRING,JT_NUMBER,JT_TRUE,JT_FALSE,JT_NULL } JType;
typedef struct { JType type; size_t start,end; int next,count; } Token;
typedef struct { const char *s; size_t n,p; Token *t; int used; char *error; size_t error_size; int limit; } Parser;

static bool fail(char *out,size_t cap,const char *fmt,...) {
 if (out && cap) { va_list ap; va_start(ap,fmt); vsnprintf(out,cap,fmt,ap); va_end(ap); out[cap-1]=0; }
 return false;
}
static bool pfail(Parser *p,const char *message) { return fail(p->error,p->error_size,"%s (byte %zu)",message,p->p); }
static void clear_error(char *out,size_t cap) { if (out && cap) out[0]=0; }
static int hexval(char c) { if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; if(c>='A'&&c<='F')return c-'A'+10; return -1; }
static bool append_byte(char *out,size_t cap,size_t *used,unsigned char c) {
 if(out) { if(*used+1>=cap)return false; out[*used]=(char)c; } ++*used; return true;
}
static bool append_cp(char *out,size_t cap,size_t *used,uint32_t cp) {
 if(cp==0 || cp>0x10ffff || (cp>=0xd800&&cp<=0xdfff))return false;
 if(cp<0x80)return append_byte(out,cap,used,(unsigned char)cp);
 if(cp<0x800)return append_byte(out,cap,used,(unsigned char)(0xc0|(cp>>6)))&&append_byte(out,cap,used,(unsigned char)(0x80|(cp&63)));
 if(cp<0x10000)return append_byte(out,cap,used,(unsigned char)(0xe0|(cp>>12)))&&append_byte(out,cap,used,(unsigned char)(0x80|((cp>>6)&63)))&&append_byte(out,cap,used,(unsigned char)(0x80|(cp&63)));
 return append_byte(out,cap,used,(unsigned char)(0xf0|(cp>>18)))&&append_byte(out,cap,used,(unsigned char)(0x80|((cp>>12)&63)))&&append_byte(out,cap,used,(unsigned char)(0x80|((cp>>6)&63)))&&append_byte(out,cap,used,(unsigned char)(0x80|(cp&63)));
}
static bool decode_string(const char *s,size_t start,size_t end,char *out,size_t cap) {
 size_t used=0;
 for(size_t i=start;i<end;) {
  unsigned char c=(unsigned char)s[i++];
  if(c=='\\') {
   if(i==end)return false;
   char e=s[i++]; uint32_t cp=0;
   if(e=='"'||e=='\\'||e=='/')cp=(unsigned char)e;
   else if(e=='b')cp=8; else if(e=='f')cp=12; else if(e=='n')cp=10; else if(e=='r')cp=13; else if(e=='t')cp=9;
   else if(e=='u') {
    if(end-i<4)return false;
    for(int k=0;k<4;k++){int h=hexval(s[i++]);if(h<0)return false;cp=(cp<<4)|(uint32_t)h;}
    if(cp>=0xd800&&cp<=0xdbff) {
     if(end-i<6||s[i]!='\\'||s[i+1]!='u')return false; i+=2; uint32_t low=0;
     for(int k=0;k<4;k++){int h=hexval(s[i++]);if(h<0)return false;low=(low<<4)|(uint32_t)h;}
     if(low<0xdc00||low>0xdfff)return false; cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);
    }
   } else return false;
   if(!append_cp(out,cap,&used,cp))return false;
  } else if(c<0x20)return false;
  else if(c<0x80) { if(!append_byte(out,cap,&used,c))return false; }
  else {
   int continuation; uint32_t cp,min;
   if(c>=0xc2&&c<=0xdf){continuation=1;cp=c&31;min=0x80;}
   else if(c>=0xe0&&c<=0xef){continuation=2;cp=c&15;min=0x800;}
   else if(c>=0xf0&&c<=0xf4){continuation=3;cp=c&7;min=0x10000;}
   else return false;
   if(end-i<(size_t)continuation)return false;
   for(int j=0;j<continuation;j++){unsigned char b=(unsigned char)s[i++];if((b&0xc0)!=0x80)return false;cp=(cp<<6)|(b&63);}
   if(cp<min||!append_cp(out,cap,&used,cp))return false;
  }
 }
 if(out) { if(used>=cap)return false; out[used]=0; } return true;
}
static void whitespace(Parser *p) { while(p->p<p->n&&(p->s[p->p]==' '||p->s[p->p]=='\t'||p->s[p->p]=='\n'||p->s[p->p]=='\r'))++p->p; }
static int parse_value(Parser *p,int depth);
static int new_token(Parser *p,JType type,size_t start) {
 if(p->used==p->limit){pfail(p,"too many JSON tokens");return -1;}
 int i=p->used++;p->t[i]=(Token){type,start,start,i+1,0};return i;
}
static int parse_string(Parser *p) {
 int i=new_token(p,JT_STRING,++p->p);if(i<0)return -1;
 while(p->p<p->n) {
  char c=p->s[p->p++];
  if(c=='"') { p->t[i].end=p->p-1;if(!decode_string(p->s,p->t[i].start,p->t[i].end,NULL,0)){pfail(p,"invalid string or Unicode escape");return -1;}return i; }
  if(c=='\\'){if(p->p==p->n)break;++p->p;}
 }
 pfail(p,"unterminated string");return -1;
}
static int parse_value(Parser *p,int depth) {
 whitespace(p);if(depth>DEPTH_LIMIT){pfail(p,"JSON nesting limit exceeded");return -1;}
 if(p->p==p->n){pfail(p,"unexpected end of JSON");return -1;}
 char c=p->s[p->p];if(c=='"')return parse_string(p);
 if(c=='{'||c=='[') {
  bool object=c=='{';int i=new_token(p,object?JT_OBJECT:JT_ARRAY,p->p++);if(i<0)return -1;whitespace(p);
  if(p->p<p->n&&p->s[p->p]==(object?'}':']')){++p->p;p->t[i].end=p->p;return i;}
  for(;;) {
   if(object) {
    if(p->p==p->n||p->s[p->p]!='"'){pfail(p,"expected object key");return -1;}
    int key=parse_string(p);if(key<0)return -1;char current[128];
    if(!decode_string(p->s,p->t[key].start,p->t[key].end,current,sizeof current)){pfail(p,"object key too long");return -1;}
    for(int prior=i+1;prior<key;prior=p->t[p->t[prior].next].next){char old[128];decode_string(p->s,p->t[prior].start,p->t[prior].end,old,sizeof old);if(strcmp(current,old)==0){pfail(p,"duplicate object key");return -1;}}
    whitespace(p);if(p->p==p->n||p->s[p->p++]!=':'){pfail(p,"expected colon");return -1;}
   }
   if(parse_value(p,depth+1)<0)return -1;++p->t[i].count;whitespace(p);
   if(p->p==p->n){pfail(p,"unterminated container");return -1;}
   c=p->s[p->p++];if(c==(object?'}':']'))break;if(c!=','){pfail(p,"expected comma");return -1;}whitespace(p);
  }
  p->t[i].end=p->p;p->t[i].next=p->used;return i;
 }
 if(c=='t'||c=='f'||c=='n') {
  const char *word=c=='t'?"true":c=='f'?"false":"null";size_t len=strlen(word);
  if(p->n-p->p<len||memcmp(p->s+p->p,word,len)){pfail(p,"invalid literal");return -1;}
  int i=new_token(p,c=='t'?JT_TRUE:c=='f'?JT_FALSE:JT_NULL,p->p);if(i<0)return -1;p->p+=len;p->t[i].end=p->p;return i;
 }
 if(c=='-'||(c>='0'&&c<='9')) {
  size_t start=p->p;if(c=='-')++p->p;
  if(p->p==p->n){pfail(p,"invalid number");return -1;}
  if(p->s[p->p]=='0')++p->p;
  else if(p->s[p->p]>='1'&&p->s[p->p]<='9')while(p->p<p->n&&isdigit((unsigned char)p->s[p->p]))++p->p;
  else {pfail(p,"invalid number");return -1;}
  if(p->p<p->n&&p->s[p->p]=='.'){++p->p;size_t first=p->p;while(p->p<p->n&&isdigit((unsigned char)p->s[p->p]))++p->p;if(p->p==first){pfail(p,"invalid decimal");return -1;}}
  if(p->p<p->n&&(p->s[p->p]=='e'||p->s[p->p]=='E')){++p->p;if(p->p<p->n&&(p->s[p->p]=='+'||p->s[p->p]=='-'))++p->p;size_t first=p->p;while(p->p<p->n&&isdigit((unsigned char)p->s[p->p]))++p->p;if(p->p==first){pfail(p,"invalid exponent");return -1;}}
  int i=new_token(p,JT_NUMBER,start);if(i<0)return -1;p->t[i].end=p->p;return i;
 }
 pfail(p,"unexpected JSON character");return -1;
}
static int field(Parser *p,int object,const char *name) {
 if(object<0||p->t[object].type!=JT_OBJECT)return -1;
 for(int i=object+1;i<p->t[object].next;i=p->t[p->t[i].next].next){char key[128];decode_string(p->s,p->t[i].start,p->t[i].end,key,sizeof key);if(strcmp(key,name)==0)return p->t[i].next;}
 return -1;
}
static bool fields(Parser *p,int object,const char *const *allowed,size_t count) {
 if(object<0||p->t[object].type!=JT_OBJECT)return pfail(p,"expected object");
 for(int i=object+1;i<p->t[object].next;i=p->t[p->t[i].next].next){char key[128];bool found=false;decode_string(p->s,p->t[i].start,p->t[i].end,key,sizeof key);for(size_t j=0;j<count;j++)if(strcmp(key,allowed[j])==0)found=true;if(!found)return fail(p->error,p->error_size,"unknown field '%s'",key);}
 return true;
}
#define FIELDS(p,o,...) fields((p),(o),(const char*[]){__VA_ARGS__},sizeof((const char*[]){__VA_ARGS__})/sizeof(char*))
static bool string_value(Parser *p,int i,char *out,size_t cap,bool nonempty) {
 if(i<0||p->t[i].type!=JT_STRING)return pfail(p,"missing or non-string field");
 if(!decode_string(p->s,p->t[i].start,p->t[i].end,out,cap))return pfail(p,"string exceeds field capacity");
 if(nonempty&&!out[0])return pfail(p,"empty string not allowed");return true;
}
static bool string_field(Parser *p,int o,const char *key,char *out,size_t cap,bool nonempty){return string_value(p,field(p,o,key),out,cap,nonempty);}
static bool number_value(Parser *p,int i,double *out) {
 if(i<0||p->t[i].type!=JT_NUMBER)return pfail(p,"missing or non-numeric field");
 size_t len=p->t[i].end-p->t[i].start;char buf[64];if(len>=sizeof buf)return pfail(p,"number too long");memcpy(buf,p->s+p->t[i].start,len);buf[len]=0;errno=0;char *end;*out=strtod(buf,&end);if(errno||!isfinite(*out)||*end)return pfail(p,"number outside supported range");return true;
}
static bool uint_field(Parser *p,int o,const char *key,uint32_t *out,uint32_t maximum) {
 double n;if(!number_value(p,field(p,o,key),&n))return false;if(n<0||n>maximum||floor(n)!=n)return pfail(p,"integer outside supported range");*out=(uint32_t)n;return true;
}
static bool bool_field(Parser *p,int o,const char *key,bool *out) { int i=field(p,o,key);if(i<0||(p->t[i].type!=JT_TRUE&&p->t[i].type!=JT_FALSE))return pfail(p,"missing or non-boolean field");*out=p->t[i].type==JT_TRUE;return true; }
static bool array(Parser *p,int i,size_t max) { if(i<0||p->t[i].type!=JT_ARRAY)return pfail(p,"missing or non-array field");if((size_t)p->t[i].count>max)return pfail(p,"array capacity exceeded");return true; }
bool sof_auto_guests_parse(SofAutoGuests*out,const char*json,size_t bytes){
 if(!out||!json||!bytes||bytes>=1024)return false;
 Token tokens[SOF_MAX_AUTO_GUESTS+16];Parser p={json,bytes,0,tokens,0,NULL,0,SOF_MAX_AUTO_GUESTS+16};
 if(parse_value(&p,0)!=0)return false;
 whitespace(&p);if(p.p!=p.n)return false;
 SofAutoGuests guests={0};uint32_t version=0;int ids=field(&p,0,"ids");
 if(!FIELDS(&p,0,"version","all","ids")||!uint_field(&p,0,"version",&version,1)||version!=1||
    !bool_field(&p,0,"all",&guests.all)||!array(&p,ids,SOF_MAX_AUTO_GUESTS)||(guests.all&&p.t[ids].count))return false;
 for(int i=ids+1;i<p.t[ids].next;i=p.t[i].next){
  double id;if(!number_value(&p,i,&id)||id<1||id>UINT32_MAX||floor(id)!=id)return false;
  for(size_t j=0;j<guests.count;j++)if(guests.ids[j]==(uint32_t)id)return false;
  guests.ids[guests.count++]=(uint32_t)id;
 }
 *out=guests;return true;
}
static bool valid_hour(double h){return isfinite(h)&&h>=0&&h<24;}
static bool visit_vector(Parser*p,int object,const char*key,size_t n,int64_t*fixed,float*real){
 int a=field(p,object,key);
 if(!array(p,a,n)||(size_t)p->t[a].count!=n)return false;
 int token=a+1;
 for(size_t i=0;i<n;i++,token=p->t[token].next){
  if(fixed){
   char text[32],*end;
   if(!string_value(p,token,text,sizeof text,true))return false;
   errno=0;long long v=strtoll(text,&end,10);
   if(errno||*end||end==text||v>INT64_C(42949672960000000)||v<-INT64_C(42949672960000000))return false;
   fixed[i]=(int64_t)v;
  }else{
   double v;if(!number_value(p,token,&v)||fabs(v)>10000000)return false;real[i]=(float)v;
  }
 }
 return true;
}
bool sof_visit_origin_parse(SofVisitOrigin*out,const char*json,size_t bytes){
 if(!out||!json||!bytes||bytes>=2048)return false;
 Token tokens[128]={0};Parser p={json,bytes,0,tokens,0,NULL,0,128};
 if(parse_value(&p,0)!=0)return false;
 whitespace(&p);if(p.p!=p.n)return false;
 uint32_t version=0,slot=0;char phase[24];SofVisitOrigin v={0};double range=0;
 int world=field(&p,0,"world");
 if(!uint_field(&p,0,"version",&version,1)||version!=1||!string_field(&p,0,"phase",phase,sizeof phase,true)||strcmp(phase,"pending_return")||
    !string_field(&p,world,"provider",v.world.provider,sizeof v.world.provider,true)||strcmp(v.world.provider,"local")||
    !string_field(&p,world,"identity",v.world.identity,sizeof v.world.identity,true)||
    !uint_field(&p,world,"slot",&slot,10)||!slot||!uint_field(&p,0,"npc_id",&v.npc,UINT32_MAX)||!v.npc||
    !visit_vector(&p,0,"position_fixed32",3,v.position,NULL)||!visit_vector(&p,0,"venue_fixed32",3,v.venue,NULL)||
    !visit_vector(&p,0,"rotation_xyzw",4,NULL,v.rotation)||!visit_vector(&p,0,"home",3,NULL,v.home)||
    !number_value(&p,field(&p,0,"roaming_range"),&range)||range<0||range>10000000||
    !bool_field(&p,0,"override_roaming_range",&v.override_range))return false;
 double norm=0;for(size_t i=0;i<4;i++)norm+=(double)v.rotation[i]*v.rotation[i];
 if(!(norm>=.98&&norm<=1.02))return false;
 v.world.slot=(uint16_t)slot;v.roaming_range=(float)range;*out=v;return true;
}
static bool in_period(double h,double start,double end){return start<end?(h>=start&&h<end):(h>=start||h<end);}
static bool valid_id(const char *id,size_t cap) {size_t n=0;for(;n<cap&&id[n];n++){unsigned char c=(unsigned char)id[n];if(!(isalnum(c)||c=='_'||c=='-'||c=='.'))return false;}return n>0&&n<cap;}
static bool bounded_string(const char *s,size_t cap,bool nonempty){size_t n=0;while(n<cap&&s[n])n++;return n<cap&&(!nonempty||n>0);}

void sof_content_init(SofContent *c) {
 if(!c)return;memset(c,0,sizeof *c);c->actor_cooldown_seconds=60;c->global_cooldown_seconds=12;for(size_t i=0;i<SOF_CONTENT_ACTORS;i++)c->last_line[i]=-1;
}
static bool parse_world(Parser *p,int o,SofContent *c) {
 uint32_t slot;if(!FIELDS(p,o,"provider","slot","identity")||!string_field(p,o,"provider",c->world.provider,sizeof c->world.provider,true)||!string_field(p,o,"identity",c->world.identity,sizeof c->world.identity,true)||!uint_field(p,o,"slot",&slot,10))return false;
 if(slot<1||(strcmp(c->world.provider,"local")&&strcmp(c->world.provider,"steam")))return pfail(p,"world requires provider local/steam and slot 1..10");c->world.slot=(uint16_t)slot;return true;
}
static bool parse_settings(Parser *p,int o,SofContent *c) {
 return FIELDS(p,o,"idle_enabled","schedule_enabled","actor_cooldown_seconds","global_cooldown_seconds")&&bool_field(p,o,"idle_enabled",&c->idle_enabled)&&bool_field(p,o,"schedule_enabled",&c->schedule_enabled)&&uint_field(p,o,"actor_cooldown_seconds",&c->actor_cooldown_seconds,86400)&&uint_field(p,o,"global_cooldown_seconds",&c->global_cooldown_seconds,86400);
}
static bool parse_actors(Parser *p,int a,SofContent *c) {
 if(!array(p,a,SOF_CONTENT_ACTORS))return false;
 for(int o=a+1;o<p->t[a].next;o=p->t[o].next) {
  SofContentActor *actor=&c->actors[c->actor_count];
  if(!FIELDS(p,o,"key","npc_id","speaker","lines")||!string_field(p,o,"key",actor->key,sizeof actor->key,true)||!string_field(p,o,"speaker",actor->speaker,sizeof actor->speaker,true)||!uint_field(p,o,"npc_id",&actor->npc_id,UINT32_MAX))return false;
  if(!valid_id(actor->key,sizeof actor->key))return pfail(p,"invalid actor key");
  for(size_t i=0;i<c->actor_count;i++)if(!strcmp(c->actors[i].key,actor->key)||(actor->npc_id&&c->actors[i].npc_id==actor->npc_id))return pfail(p,"duplicate actor key or NPC ID");
  int lines=field(p,o,"lines");if(!array(p,lines,SOF_CONTENT_LINES))return false;
  for(int l=lines+1;l<p->t[lines].next;l=p->t[l].next) {
   if(c->line_count==SOF_CONTENT_LINES)return pfail(p,"total dialogue line capacity exceeded");SofDialogueLine *line=&c->lines[c->line_count];
   if(!FIELDS(p,l,"id","category","text")||!string_field(p,l,"id",line->id,sizeof line->id,true)||!string_field(p,l,"category",line->category,sizeof line->category,true)||!string_field(p,l,"text",line->text,sizeof line->text,true))return false;
   if(!valid_id(line->id,sizeof line->id)||!valid_id(line->category,sizeof line->category))return pfail(p,"invalid dialogue ID or category");
   for(size_t j=0;j<c->line_count;j++)if(!strcmp(c->lines[j].id,line->id))return pfail(p,"duplicate dialogue line ID");
   line->actor_index=(uint16_t)c->actor_count;++c->line_count;
  }
  ++c->actor_count;
 }
 return true;
}
static bool valid_scene(const SofScene *s,char *error,size_t cap) {
 if(!s||!valid_id(s->id,sizeof s->id)||!bounded_string(s->name,sizeof s->name,true)||s->assignment_count>SOF_SCENE_ASSIGNMENTS)return fail(error,cap,"invalid scene name, ID or assignment count");
 for(size_t i=0;i<s->assignment_count;i++) {
  const SofSavedAssignment *a=&s->assignments[i];const SofSavedTarget *t=&a->target;
  if(!a->npc_id)return fail(error,cap,"scene assignment requires stable nonzero NPC ID");
  if(t->kind<SOF_TARGET_CHAIR||t->kind>SOF_TARGET_STATION||!bounded_string(t->template_id,sizeof t->template_id,false)||!bounded_string(t->fingerprint,sizeof t->fingerprint,false)||(!t->template_id[0]&&!t->fingerprint[0]))return fail(error,cap,"target requires kind and stable template or fingerprint");
  if(!isfinite(t->radius)||t->radius<0.1||t->radius>10)return fail(error,cap,"target radius must be 0.1..10 metres");
  for(int axis=0;axis<3;axis++)if(!isfinite(t->position[axis])||fabs(t->position[axis])>10000000)return fail(error,cap,"target position outside supported range");
  for(size_t j=0;j<i;j++) {
   const SofSavedAssignment *b=&s->assignments[j];if(a->npc_id==b->npc_id)return fail(error,cap,"NPC assigned twice in scene");
   if(t->kind==SOF_TARGET_CHAIR&&b->target.kind==SOF_TARGET_CHAIR&&!strcmp(t->template_id,b->target.template_id)&&!strcmp(t->fingerprint,b->target.fingerprint)&&fabs(t->position[0]-b->target.position[0])<0.001&&fabs(t->position[1]-b->target.position[1])<0.001&&fabs(t->position[2]-b->target.position[2])<0.001)return fail(error,cap,"chair assigned twice in scene");
  }
 }
 return true;
}
static bool parse_scene(Parser *p,int o,SofScene *s) {
 if(!FIELDS(p,o,"id","name","assignments")||!string_field(p,o,"id",s->id,sizeof s->id,true)||!string_field(p,o,"name",s->name,sizeof s->name,true))return false;
 int ar=field(p,o,"assignments");if(!array(p,ar,SOF_SCENE_ASSIGNMENTS))return false;
 for(int a=ar+1;a<p->t[ar].next;a=p->t[a].next) {
  SofSavedAssignment *as=&s->assignments[s->assignment_count];char action[16];
  if(!FIELDS(p,a,"npc_id","action","target")||!uint_field(p,a,"npc_id",&as->npc_id,UINT32_MAX)||!string_field(p,a,"action",action,sizeof action,true))return false;
  if(!strcmp(action,"seat"))as->target.kind=SOF_TARGET_CHAIR;else if(!strcmp(action,"stand"))as->target.kind=SOF_TARGET_MARK;else if(!strcmp(action,"work"))as->target.kind=SOF_TARGET_STATION;else return pfail(p,"action must be seat, stand or work");
  int t=field(p,a,"target");if(!FIELDS(p,t,"template","fingerprint","position","radius")||!string_field(p,t,"template",as->target.template_id,sizeof as->target.template_id,false)||!string_field(p,t,"fingerprint",as->target.fingerprint,sizeof as->target.fingerprint,false)||!number_value(p,field(p,t,"radius"),&as->target.radius))return false;
  int pos=field(p,t,"position");if(!array(p,pos,3)||p->t[pos].count!=3)return pfail(p,"position must contain exactly three coordinates");int v=pos+1;for(int axis=0;axis<3;axis++){if(!number_value(p,v,&as->target.position[axis]))return false;v=p->t[v].next;}++s->assignment_count;
 }
 return valid_scene(s,p->error,p->error_size);
}
static bool parse_scenes(Parser *p,int a,SofContent *c) {
 if(!array(p,a,SOF_CONTENT_SCENES))return false;
 for(int o=a+1;o<p->t[a].next;o=p->t[o].next){SofScene *s=&c->scenes[c->scene_count];if(!parse_scene(p,o,s))return false;for(size_t i=0;i<c->scene_count;i++)if(!strcmp(c->scenes[i].id,s->id))return pfail(p,"duplicate scene ID");++c->scene_count;}
 return sof_scene_legacy_count(c)<=SOF_CONTENT_LEGACY_SCENES||pfail(p,"legacy scene capacity exceeded");
}
const SofScene *sof_scene_find(const SofContent *c,const char *id){if(!c||!id)return NULL;for(size_t i=0;i<c->scene_count&&i<SOF_CONTENT_SCENES;i++)if(!strcmp(c->scenes[i].id,id))return &c->scenes[i];return NULL;}
unsigned sof_preset_number(const char *key){
 if(!key||strncmp(key,"preset-",7))return 0;
 const char *number=key+7;
 if(!strcmp(number,"10"))return 10;
 return number[0]>='1'&&number[0]<='9'&&!number[1]?(unsigned)(number[0]-'0'):0;
}
size_t sof_scene_legacy_count(const SofContent *c){
 size_t count=0;
 for(size_t i=0;i<c->scene_count&&i<SOF_CONTENT_SCENES;i++)if(!sof_preset_number(c->scenes[i].id))count++;
 return count;
}
static bool parse_schedule(Parser *p,int a,SofContent *c) {
 if(!array(p,a,SOF_CONTENT_SCHEDULES))return false;
 for(int o=a+1;o<p->t[a].next;o=p->t[o].next){SofSchedule *s=&c->schedule[c->schedule_count];if(!FIELDS(p,o,"id","scene","start","end")||!string_field(p,o,"id",s->id,sizeof s->id,true)||!string_field(p,o,"scene",s->scene_id,sizeof s->scene_id,true)||!number_value(p,field(p,o,"start"),&s->start_hour)||!number_value(p,field(p,o,"end"),&s->end_hour))return false;
  if(!valid_id(s->id,sizeof s->id)||!valid_hour(s->start_hour)||!valid_hour(s->end_hour)||s->start_hour==s->end_hour||!sof_scene_find(c,s->scene_id))return pfail(p,"invalid schedule time, ID or missing scene");
  for(size_t i=0;i<c->schedule_count;i++){const SofSchedule *b=&c->schedule[i];if(!strcmp(s->id,b->id)||in_period(s->start_hour,b->start_hour,b->end_hour)||in_period(b->start_hour,s->start_hour,s->end_hour))return pfail(p,"duplicate schedule ID or overlapping time windows");}++c->schedule_count;
 }return true;
}
static void retain_history(const SofContent *old,SofContent *fresh) {
 if(old->world.slot!=fresh->world.slot||strcmp(old->world.provider,fresh->world.provider)||strcmp(old->world.identity,fresh->world.identity))return;
 fresh->last_global_ms=old->last_global_ms;fresh->global_spoke=old->global_spoke;fresh->sequence=old->sequence;
 for(size_t i=0;i<fresh->actor_count;i++)for(size_t j=0;j<old->actor_count&&j<SOF_CONTENT_ACTORS;j++)if(fresh->actors[i].npc_id==old->actors[j].npc_id&&!strcmp(fresh->actors[i].key,old->actors[j].key)){
  fresh->last_actor_ms[i]=old->last_actor_ms[j];fresh->actor_spoke[i]=old->actor_spoke[j];int last=old->last_line[j];
  if(last>=0&&(size_t)last<old->line_count&&(size_t)last<SOF_CONTENT_LINES)for(size_t k=0;k<fresh->line_count;k++)if(fresh->lines[k].actor_index==i&&!strcmp(fresh->lines[k].id,old->lines[last].id))fresh->last_line[i]=(int16_t)k;
 }
}
bool sof_content_parse(SofContent *c,const char *json,size_t bytes,char *error,size_t cap) {
 clear_error(error,cap);if(!c||!json||!bytes||bytes>SOF_CONTENT_MAX_BYTES)return fail(error,cap,"JSON must contain 1..%u bytes",SOF_CONTENT_MAX_BYTES);
 Token *tokens=(Token*)calloc(TOKEN_LIMIT,sizeof *tokens);SofContent *fresh=(SofContent*)malloc(sizeof *fresh);if(!tokens||!fresh){free(tokens);free(fresh);return fail(error,cap,"out of memory");}sof_content_init(fresh);
 Parser p={json,bytes,0,tokens,0,error,cap,TOKEN_LIMIT};if(bytes>=3&&(unsigned char)json[0]==0xef&&(unsigned char)json[1]==0xbb&&(unsigned char)json[2]==0xbf)p.p=3;
 bool ok=parse_value(&p,0)==0;whitespace(&p);if(ok&&p.p!=p.n)ok=pfail(&p,"trailing JSON data");
 if(ok){uint32_t version=0;ok=FIELDS(&p,0,"version","world","settings","actors","scenes","schedule")&&uint_field(&p,0,"version",&version,1);if(ok&&version!=1)ok=pfail(&p,"unsupported content version");if(ok)ok=parse_world(&p,field(&p,0,"world"),fresh)&&parse_settings(&p,field(&p,0,"settings"),fresh)&&parse_actors(&p,field(&p,0,"actors"),fresh)&&parse_scenes(&p,field(&p,0,"scenes"),fresh)&&parse_schedule(&p,field(&p,0,"schedule"),fresh);}
 if(ok){retain_history(c,fresh);memcpy(c,fresh,sizeof *c);}free(fresh);free(tokens);return ok;
}
bool sof_content_load(SofContent *c,const char *path,char *error,size_t cap) {
 clear_error(error,cap);if(!c||!path)return fail(error,cap,"missing content or path");FILE *f=read_content_file(path);if(!f)return fail(error,cap,"cannot open content file: %s",strerror(errno));
 bool ok=false;char *buf=(char*)malloc(SOF_CONTENT_MAX_BYTES+1);if(!buf){fclose(f);return fail(error,cap,"out of memory");}size_t n=fread(buf,1,SOF_CONTENT_MAX_BYTES+1,f);if(ferror(f))fail(error,cap,"cannot read content file");else if(n>SOF_CONTENT_MAX_BYTES)fail(error,cap,"content file too large");else ok=sof_content_parse(c,buf,n,error,cap);free(buf);fclose(f);return ok;
}
/* User preferences encode 0/1 as those strings, other floats as eight IEEE-754
 * hex digits. Decode bits with memcpy, never pointer punning or numeric hex gain. */
static bool audio_level(Parser*p,int sound,const char*key,float*out){
 char text[16];if(!string_field(p,sound,key,text,sizeof text,true))return false;
 if(!strcmp(text,"0"))*out=0;
 else if(!strcmp(text,"1"))*out=1;
 else{
  if(strlen(text)!=8)return pfail(p,"unsupported volume encoding");uint32_t bits=0;
  for(unsigned i=0;i<8;i++){int h=hexval(text[i]);if(h<0)return pfail(p,"invalid volume bits");bits=(bits<<4)|(uint32_t)h;}
  memcpy(out,&bits,4);
 }
 return isfinite(*out)&&*out>=0&&*out<=1?true:pfail(p,"volume outside 0..1");
}
bool sof_audio_levels_parse(SofAudioLevels*out,const char*json,size_t bytes,char*error,size_t cap){
 clear_error(error,cap);if(out)memset(out,0,sizeof *out);
 if(!out||!json||!bytes||bytes>SOF_AUDIO_PREFERENCES_MAX_BYTES)return fail(error,cap,"invalid audio preferences size");
 Token*tokens=calloc(65536,sizeof *tokens);if(!tokens)return fail(error,cap,"out of memory");
 Parser p={json,bytes,0,tokens,0,error,cap,65536};
 if(bytes>=3&&(unsigned char)json[0]==0xef&&(unsigned char)json[1]==0xbb&&(unsigned char)json[2]==0xbf)p.p=3;
 bool ok=parse_value(&p,0)==0;whitespace(&p);if(ok&&p.p!=p.n)ok=pfail(&p,"trailing JSON data");
 uint32_t version=0;SofAudioLevels levels={0};
 if(ok)ok=uint_field(&p,0,"version",&version,14);
 if(ok&&version!=13&&version!=14)ok=pfail(&p,"unsupported audio preferences version");
 int sound=ok?field(&p,0,"sound"):-1;
 if(ok)ok=audio_level(&p,sound,"masterVolume",&levels.master)&&audio_level(&p,sound,"gameVolume",&levels.effects)&&audio_level(&p,sound,"instrumentsVolume",&levels.instruments);
 if(ok)*out=levels;free(tokens);return ok;
}
float sof_audio_levels_gain(const SofAudioLevels*levels){
 if(!levels||!isfinite(levels->master)||!isfinite(levels->effects)||!isfinite(levels->instruments)||
  levels->master<0||levels->master>1||levels->effects<0||levels->effects>1||levels->instruments<0||levels->instruments>1)return 0;
 return levels->master*levels->effects*levels->instruments;
}
bool sof_content_world_matches(const SofContent *c,const char *provider,uint16_t slot,const char *identity) {
 return c&&provider&&identity&&c->world.identity[0]&&strcmp(c->world.identity,"UNBOUND")&&strcmp(identity,"UNBOUND")&&c->world.slot==slot&&!strcmp(c->world.provider,provider)&&!strcmp(c->world.identity,identity);
}
const SofContentActor *sof_content_actor(const SofContent *c,uint32_t npc_id,const char *key) {
 if(!c||(!npc_id&&(!key||!*key)))return NULL;for(size_t i=0;i<c->actor_count&&i<SOF_CONTENT_ACTORS;i++)if((!npc_id||c->actors[i].npc_id==npc_id)&&(!key||!strcmp(c->actors[i].key,key)))return &c->actors[i];return NULL;
}
const SofDialogueLine *sof_dialogue_pick(SofContent *c,uint32_t npc_id,const char *key,const char *category,uint64_t now,bool manual) {
 if(!c||!category||(!manual&&!c->idle_enabled))return NULL;const SofContentActor *actor=sof_content_actor(c,npc_id,key);if(!actor)return NULL;size_t a=(size_t)(actor-c->actors);
 if(!manual&&((c->global_spoke&&(now<c->last_global_ms||now-c->last_global_ms<(uint64_t)c->global_cooldown_seconds*1000))||(c->actor_spoke[a]&&(now<c->last_actor_ms[a]||now-c->last_actor_ms[a]<(uint64_t)c->actor_cooldown_seconds*1000))))return NULL;
 size_t candidates[SOF_CONTENT_LINES],count=0;for(size_t i=0;i<c->line_count&&i<SOF_CONTENT_LINES;i++)if(c->lines[i].actor_index==a&&!strcmp(c->lines[i].category,category))candidates[count++]=i;if(!count)return NULL;
 size_t choice=c->sequence%count;if(count>1&&(int)candidates[choice]==c->last_line[a])choice=(choice+1)%count;size_t pick=candidates[choice];c->sequence++;c->last_line[a]=(int16_t)pick;c->last_actor_ms[a]=now;c->actor_spoke[a]=true;c->last_global_ms=now;c->global_spoke=true;return &c->lines[pick];
}
bool sof_scene_put(SofContent *c,const SofScene *scene,char *error,size_t cap) {
 clear_error(error,cap);if(!c||c->scene_count>SOF_CONTENT_SCENES)return fail(error,cap,"invalid content");if(!valid_scene(scene,error,cap))return false;
 size_t slot=c->scene_count;for(size_t i=0;i<c->scene_count;i++)if(!strcmp(c->scenes[i].id,scene->id)){slot=i;break;}
 if(slot==SOF_CONTENT_SCENES||(slot==c->scene_count&&!sof_preset_number(scene->id)&&sof_scene_legacy_count(c)>=SOF_CONTENT_LEGACY_SCENES))return fail(error,cap,"scene capacity exceeded");
 c->scenes[slot]=*scene;if(slot==c->scene_count)++c->scene_count;return true;
}
bool sof_content_is_bedtime(double hour,double sleep,double wake){return valid_hour(hour)&&valid_hour(sleep)&&valid_hour(wake)&&sleep!=wake&&in_period(hour,sleep,wake);}
const SofScene *sof_schedule_scene(const SofContent *c,double hour,double sleep,double wake) {
 if(!c||!c->schedule_enabled||!valid_hour(hour)||!valid_hour(sleep)||!valid_hour(wake)||sleep==wake||sof_content_is_bedtime(hour,sleep,wake))return NULL;
 for(size_t i=0;i<c->schedule_count&&i<SOF_CONTENT_SCHEDULES;i++)if(in_period(hour,c->schedule[i].start_hour,c->schedule[i].end_hour))return sof_scene_find(c,c->schedule[i].scene_id);return NULL;
}

typedef struct {char *out;size_t cap,n;bool ok;} Writer;
static void wr(Writer *w,const char *fmt,...) {if(!w->ok)return;va_list ap;va_start(ap,fmt);int n=vsnprintf(w->out+w->n,w->cap-w->n,fmt,ap);va_end(ap);if(n<0||(size_t)n>=w->cap-w->n){w->ok=false;return;}w->n+=(size_t)n;}
static void quoted(Writer *w,const char *s) {
 wr(w,"\"");for(const unsigned char *p=(const unsigned char*)s;*p;p++){unsigned char c=*p;if(c=='"')wr(w,"\\\"");else if(c=='\\')wr(w,"\\\\");else if(c=='\n')wr(w,"\\n");else if(c=='\r')wr(w,"\\r");else if(c=='\t')wr(w,"\\t");else if(c<0x20)wr(w,"\\u%04x",c);else wr(w,"%c",c);}wr(w,"\"");
}
bool sof_content_encode(const SofContent *c,char *out,size_t capacity,size_t *written,char *error,size_t cap) {
 clear_error(error,cap);if(written)*written=0;if(!c||!out||!capacity||c->actor_count>SOF_CONTENT_ACTORS||c->line_count>SOF_CONTENT_LINES||c->scene_count>SOF_CONTENT_SCENES||c->schedule_count>SOF_CONTENT_SCHEDULES)return fail(error,cap,"invalid encode input or capacity");
 /* Validate fixed strings before any formatting so damaged caller data cannot overread. */
 if(!bounded_string(c->world.provider,sizeof c->world.provider,true)||!bounded_string(c->world.identity,sizeof c->world.identity,true))return fail(error,cap,"invalid world binding");
 for(size_t i=0;i<c->actor_count;i++)if(!valid_id(c->actors[i].key,sizeof c->actors[i].key)||!bounded_string(c->actors[i].speaker,sizeof c->actors[i].speaker,true))return fail(error,cap,"invalid actor");
 for(size_t i=0;i<c->line_count;i++)if(c->lines[i].actor_index>=c->actor_count||!valid_id(c->lines[i].id,sizeof c->lines[i].id)||!valid_id(c->lines[i].category,sizeof c->lines[i].category)||!bounded_string(c->lines[i].text,sizeof c->lines[i].text,true))return fail(error,cap,"invalid dialogue line");
 for(size_t i=0;i<c->scene_count;i++)if(!valid_scene(&c->scenes[i],error,cap))return false;
 if(sof_scene_legacy_count(c)>SOF_CONTENT_LEGACY_SCENES)return fail(error,cap,"legacy scene capacity exceeded");
 for(size_t i=0;i<c->schedule_count;i++)if(!valid_id(c->schedule[i].id,sizeof c->schedule[i].id)||!valid_id(c->schedule[i].scene_id,sizeof c->schedule[i].scene_id))return fail(error,cap,"invalid schedule");
 Writer w={out,capacity,0,true};wr(&w,"{\n  \"version\":1,\n  \"world\":{\"provider\":");quoted(&w,c->world.provider);wr(&w,",\"slot\":%u,\"identity\":",c->world.slot);quoted(&w,c->world.identity);wr(&w,"},\n  \"settings\":{\"idle_enabled\":%s,\"schedule_enabled\":%s,\"actor_cooldown_seconds\":%u,\"global_cooldown_seconds\":%u},\n  \"actors\":[",c->idle_enabled?"true":"false",c->schedule_enabled?"true":"false",c->actor_cooldown_seconds,c->global_cooldown_seconds);
 for(size_t i=0;i<c->actor_count;i++){const SofContentActor *a=&c->actors[i];wr(&w,"%s\n    {\"key\":",i?",":"");quoted(&w,a->key);wr(&w,",\"npc_id\":%u,\"speaker\":",a->npc_id);quoted(&w,a->speaker);wr(&w,",\"lines\":[");bool first=true;for(size_t j=0;j<c->line_count;j++){const SofDialogueLine *l=&c->lines[j];if(l->actor_index!=i)continue;wr(&w,"%s{\"id\":",first?"":",");quoted(&w,l->id);wr(&w,",\"category\":");quoted(&w,l->category);wr(&w,",\"text\":");quoted(&w,l->text);wr(&w,"}");first=false;}wr(&w,"]}");}wr(&w,"\n  ],\n  \"scenes\":[");
 for(size_t i=0;i<c->scene_count;i++){const SofScene *s=&c->scenes[i];wr(&w,"%s\n    {\"id\":",i?",":"");quoted(&w,s->id);wr(&w,",\"name\":");quoted(&w,s->name);wr(&w,",\"assignments\":[");for(size_t j=0;j<s->assignment_count;j++){const SofSavedAssignment *a=&s->assignments[j];const SofSavedTarget *t=&a->target;wr(&w,"%s{\"npc_id\":%u,\"action\":\"%s\",\"target\":{\"template\":",j?",":"",a->npc_id,t->kind==SOF_TARGET_CHAIR?"seat":t->kind==SOF_TARGET_MARK?"stand":"work");quoted(&w,t->template_id);wr(&w,",\"fingerprint\":");quoted(&w,t->fingerprint);wr(&w,",\"position\":[%.17g,%.17g,%.17g],\"radius\":%.17g}}",t->position[0],t->position[1],t->position[2],t->radius);}wr(&w,"]}");}wr(&w,"\n  ],\n  \"schedule\":[");
 for(size_t i=0;i<c->schedule_count;i++){const SofSchedule *s=&c->schedule[i];wr(&w,"%s{\"id\":",i?",":"");quoted(&w,s->id);wr(&w,",\"scene\":");quoted(&w,s->scene_id);wr(&w,",\"start\":%.17g,\"end\":%.17g}",s->start_hour,s->end_hour);}wr(&w,"]\n}\n");
 if(!w.ok||w.n>SOF_CONTENT_MAX_BYTES){out[0]=0;return fail(error,cap,"encoded JSON exceeds buffer or file limit");}
 SofContent *check=(SofContent*)malloc(sizeof *check);if(!check){out[0]=0;return fail(error,cap,"out of memory");}sof_content_init(check);bool ok=sof_content_parse(check,out,w.n,error,cap);free(check);if(!ok){out[0]=0;return false;}if(written)*written=w.n;return true;
}
bool sof_content_save(const SofContent *c,const char *path,char *error,size_t cap) {
 if(!path||!path[0])return fail(error,cap,"missing save path");char *json=(char*)malloc(SOF_CONTENT_MAX_BYTES+1);if(!json)return fail(error,cap,"out of memory");size_t bytes=0;if(!sof_content_encode(c,json,SOF_CONTENT_MAX_BYTES+1,&bytes,error,cap)){free(json);return false;}
 char temp[2048];bool ok=false;
#ifdef _WIN32
 int len=snprintf(temp,sizeof temp,"%s.tmp.%lu.%llu",path,(unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64());if(len<0||(size_t)len>=sizeof temp){free(json);return fail(error,cap,"save path too long");}
 wchar_t temp_w[2048],path_w[2048];if(!wide_path(temp,temp_w,2048)||!wide_path(path,path_w,2048)){free(json);return fail(error,cap,"invalid UTF-8 content path");}
 HANDLE f=CreateFileW(temp_w,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);if(f==INVALID_HANDLE_VALUE){free(json);return fail(error,cap,"cannot create exclusive temporary content file (%lu)",(unsigned long)GetLastError());}
 DWORD done=0;ok=WriteFile(f,json,(DWORD)bytes,&done,NULL)&&done==bytes&&FlushFileBuffers(f);DWORD write_error=ok?0:GetLastError();if(!CloseHandle(f)&&ok){ok=false;write_error=GetLastError();}
 if(ok){
  /* A recently replaced file can still be open without delete sharing on
     Windows. Retry only the rename of the same flushed file, for at most
     30 ms of sleep. Never remove the existing profile to make room. */
  for(unsigned attempt=0;;attempt++){
   ok=MoveFileExW(temp_w,path_w,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
   if(ok)break;
   write_error=GetLastError();
   if(attempt>=4||(write_error!=ERROR_SHARING_VIOLATION&&write_error!=ERROR_ACCESS_DENIED))break;
   Sleep(2u<<attempt);
  }
 }
 if(!ok){DeleteFileW(temp_w);fail(error,cap,"atomic content save failed (%lu); previous file retained",(unsigned long)write_error);}
#else
 int len=snprintf(temp,sizeof temp,"%s.tmp",path);if(len<0||(size_t)len>=sizeof temp){free(json);return fail(error,cap,"save path too long");}FILE *f=fopen(temp,"wbx");if(!f){free(json);return fail(error,cap,"cannot create temporary content file");}ok=fwrite(json,1,bytes,f)==bytes;if(fflush(f))ok=false;if(fclose(f))ok=false;if(ok)ok=rename(temp,path)==0;if(!ok){remove(temp);fail(error,cap,"atomic content save failed; previous file retained");}
#endif
 free(json);return ok;
}
