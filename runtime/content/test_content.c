#define _CRT_SECURE_NO_WARNINGS
#include "content.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define CHECK(test) do { ++checks; if(!(test)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#test); exit(1); } } while(0)
static const char fixture[]=
 "{\"version\":1,\"world\":{\"provider\":\"local\",\"slot\":8,\"identity\":\"world-A\"},"
 "\"settings\":{\"idle_enabled\":true,\"schedule_enabled\":true,\"actor_cooldown_seconds\":60,\"global_cooldown_seconds\":12},"
 "\"actors\":[{\"key\":\"visitor\",\"npc_id\":1999000017,\"speaker\":\"Visitor\",\"lines\":["
 "{\"id\":\"visitor.idle.1\",\"category\":\"idle\",\"text\":\"A quiet tower.\"},"
 "{\"id\":\"visitor.idle.2\",\"category\":\"idle\",\"text\":\"A warm flame.\"},"
 "{\"id\":\"visitor.greeting\",\"category\":\"greeting\",\"text\":\"Good evening, \\u00c9tranger. \\uD83D\\uDD25\"}]},"
 "{\"key\":\"gabrielle\",\"npc_id\":2051296717,\"speaker\":\"Gabrielle Fairburn\",\"lines\":["
 "{\"id\":\"gabrielle.idle\",\"category\":\"idle\",\"text\":\"The gate is safe.\"}]}],"
 "\"scenes\":[{\"id\":\"breakfast\",\"name\":\"Breakfast\",\"assignments\":["
 "{\"npc_id\":1999000017,\"action\":\"seat\",\"target\":{\"template\":\"chair-template\",\"fingerprint\":\"chair@hall\",\"position\":[1.25,-2,3],\"radius\":1.5}},"
 "{\"npc_id\":2051296717,\"action\":\"stand\",\"target\":{\"template\":\"\",\"fingerprint\":\"guard-mark\",\"position\":[5,6,7],\"radius\":0.5}}]}],"
 "\"schedule\":[{\"id\":\"morning\",\"scene\":\"breakfast\",\"start\":8,\"end\":9},"
 "{\"id\":\"midnight\",\"scene\":\"breakfast\",\"start\":23,\"end\":1}]}";
static char error[256];
static const char *test_path(const char *name){
 static char out[2048];const char *base=getenv("SOF_CONTENT_TEST_OUTPUT");if(!base)base="StaffOnlyFans/runtime/content/build";
 int n=snprintf(out,sizeof out,"%s/%s",base,name);CHECK(n>0&&(size_t)n<sizeof out);return out;
}
static SofContent *alloc_content(void) { SofContent *c=(SofContent*)malloc(sizeof *c);CHECK(c!=NULL);sof_content_init(c);return c; }
static char *replace(const char *s,const char *from,const char *to) {
 const char *p=strstr(s,from);CHECK(p!=NULL);size_t before=(size_t)(p-s),tail=strlen(p+strlen(from)),n=before+strlen(to)+tail;
 char *out=(char*)malloc(n+1);CHECK(out!=NULL);memcpy(out,s,before);memcpy(out+before,to,strlen(to));memcpy(out+before+strlen(to),p+strlen(from),tail+1);return out;
}
static void rejected(SofContent *c,const char *from,const char *to) {
 char *bad=replace(fixture,from,to);SofContent *before=(SofContent*)malloc(sizeof *before);CHECK(before!=NULL);memcpy(before,c,sizeof *c);
 CHECK(!sof_content_parse(c,bad,strlen(bad),error,sizeof error));CHECK(error[0]!=0);CHECK(memcmp(before,c,sizeof *c)==0);free(before);free(bad);
}
static void rejected_array_capacity(SofContent *c,const char *opening,size_t extra) {
 size_t start=strlen(opening);char *to=(char*)malloc(start+3*extra+1);CHECK(to!=NULL);memcpy(to,opening,start);for(size_t i=0;i<extra;i++)memcpy(to+start+3*i,"{},",3);to[start+3*extra]=0;rejected(c,opening,to);free(to);
}
static void test_parser(SofContent *c) {
 CHECK(sof_content_parse(c,fixture,strlen(fixture),error,sizeof error));CHECK(!error[0]);CHECK(c->actor_count==2);CHECK(c->line_count==4);CHECK(c->scene_count==1);CHECK(c->schedule_count==2);
 CHECK(c->scenes[0].assignments[0].npc_id==1999000017);CHECK(c->scenes[0].assignments[1].target.kind==SOF_TARGET_MARK);
 CHECK(strstr(c->lines[2].text,"\xc3\x89tranger")!=NULL);CHECK(strstr(c->lines[2].text,"\xf0\x9f\x94\xa5")!=NULL);
 rejected(c,"\"version\":1","\"version\":1,\"version\":1");
 rejected(c,"\"version\":1","\"version\":1,\"vers\\u0069on\":1");
 rejected(c,"\"version\":1","\"version\":2");
 rejected(c,"\"version\":1","\"version\":01");
 rejected(c,"\"version\":1","\"version\":1e");
 rejected(c,"\"slot\":8","\"slot\":0");
 rejected(c,"\"slot\":8","\"slot\":11");
 rejected(c,"\"slot\":8","\"slot\":8.5");
 rejected(c,"\"provider\":\"local\"","\"provider\":\"cloud\"");
 rejected(c,"\"idle_enabled\":true","\"idle_enabled\":\"true\"");
 rejected(c,"\"global_cooldown_seconds\":12","\"global_cooldown_seconds\":-1");
 rejected(c,"\"npc_id\":1999000017","\"npc_id\":4294967296");
 rejected(c,"\"npc_id\":2051296717","\"npc_id\":1999000017");
 rejected(c,"\"key\":\"gabrielle\"","\"key\":\"visitor\"");
 rejected(c,"\"id\":\"visitor.idle.2\"","\"id\":\"visitor.idle.1\"");
 rejected(c,"\"category\":\"greeting\"","\"category\":\"bad category\"");
 rejected(c,"\\u00c9tranger","\\u0000tranger");
 rejected(c,"\\uD83D\\uDD25","\\uD83D");
 rejected(c,"\\uD83D\\uDD25","\\uDD25");
 rejected(c,"A quiet tower.","A\nquiet tower.");
 rejected(c,"A quiet tower.","A \\x tower.");
 rejected(c,"\"radius\":1.5","\"radius\":0");
 rejected(c,"\"radius\":1.5","\"radius\":11");
 rejected(c,"\"radius\":1.5","\"radius\":1e999");
 rejected(c,"[1.25,-2,3]","[1,2]");
 rejected(c,"[1.25,-2,3]","[1,2,3,4]");
 rejected(c,"[1.25,-2,3]","[1,2,10000001]");
 rejected(c,"\"action\":\"seat\"","\"action\":\"teleport\"");
 rejected(c,"\"template\":\"chair-template\",\"fingerprint\":\"chair@hall\"","\"template\":\"\",\"fingerprint\":\"\"");
 rejected(c,"\"target\":{\"template\":\"chair-template\"","\"target\":{\"entity_id\":1234,\"template\":\"chair-template\"");
 rejected(c,"\"npc_id\":1999000017,\"action\"","\"npc_id\":0,\"action\"");
 rejected(c,"\"npc_id\":2051296717,\"action\"","\"npc_id\":1999000017,\"action\"");
 rejected(c,"\"scene\":\"breakfast\",\"start\":8","\"scene\":\"missing\",\"start\":8");
 rejected(c,"\"start\":8,\"end\":9","\"start\":8,\"end\":8");
 rejected(c,"\"start\":23,\"end\":1","\"start\":8.5,\"end\":10");
 rejected(c,"\"start\":23,\"end\":1","\"start\":24,\"end\":1");
 rejected(c,"\"version\":1","\"version\":1,\"entity_id\":1234");
 rejected(c,"\"version\":1","\"version\":1,\"unknown\":{}");
 rejected(c,"\"text\":\"A quiet tower.\"","\"text\":null");
 rejected_array_capacity(c,"\"actors\":[",47);
 rejected_array_capacity(c,"\"lines\":[",511);
 rejected_array_capacity(c,"\"scenes\":[",SOF_CONTENT_SCENES);
 rejected_array_capacity(c,"\"assignments\":[",47);
 rejected_array_capacity(c,"\"schedule\":[",15);
 char *oversized=(char*)malloc(600);CHECK(oversized!=NULL);memset(oversized,'x',599);oversized[599]=0;rejected(c,"A quiet tower.",oversized);free(oversized);
 SofContent *before=(SofContent*)malloc(sizeof *before);CHECK(before!=NULL);memcpy(before,c,sizeof *c);
 for(size_t n=0;n<strlen(fixture);n++){CHECK(!sof_content_parse(c,fixture,n,error,sizeof error));CHECK(memcmp(before,c,sizeof *c)==0);}free(before);
 char *extra=(char*)malloc(strlen(fixture)+5);CHECK(extra!=NULL);strcpy(extra,fixture);strcat(extra,"true");CHECK(!sof_content_parse(c,extra,strlen(extra),error,sizeof error));free(extra);
 char nested[128];size_t n=0;for(int i=0;i<30;i++)nested[n++]='[';nested[n++]='0';for(int i=0;i<30;i++)nested[n++]=']';CHECK(!sof_content_parse(c,nested,n,error,sizeof error));
 const char raw_bad[]={ '{','"','a','"',':','"',(char)0xc0,(char)0xaf,'"','}' };CHECK(!sof_content_parse(c,raw_bad,sizeof raw_bad,error,sizeof error));
 char *bom=(char*)malloc(strlen(fixture)+4);CHECK(bom!=NULL);memcpy(bom,"\xef\xbb\xbf",3);strcpy(bom+3,fixture);CHECK(sof_content_parse(c,bom,strlen(fixture)+3,error,sizeof error));free(bom);
 CHECK(!sof_content_parse(c,fixture,SOF_CONTENT_MAX_BYTES+1,error,sizeof error));
}
static void test_dialogue(SofContent *c) {
 CHECK(sof_content_parse(c,fixture,strlen(fixture),error,sizeof error));
 const SofDialogueLine *a=sof_dialogue_pick(c,1999000017,NULL,"idle",0,false);CHECK(a!=NULL);char first[80];strcpy(first,a->id);
 CHECK(!sof_dialogue_pick(c,1999000017,NULL,"idle",59000,false));CHECK(!sof_dialogue_pick(c,2051296717,NULL,"idle",11000,false));
 CHECK(sof_dialogue_pick(c,2051296717,NULL,"idle",12000,false)!=NULL);
 a=sof_dialogue_pick(c,1999000017,NULL,"idle",60000,false);CHECK(a!=NULL);CHECK(strcmp(first,a->id)!=0);
 a=sof_dialogue_pick(c,1999000017,NULL,"idle",60000,true);CHECK(a!=NULL);CHECK(!strcmp(first,a->id));
 CHECK(!sof_dialogue_pick(c,1999000017,"gabrielle","idle",120000,true));CHECK(!sof_dialogue_pick(c,0,NULL,"idle",120000,true));
 CHECK(!sof_dialogue_pick(c,42,NULL,"idle",120000,true));CHECK(!sof_dialogue_pick(c,1999000017,NULL,"missing",120000,true));
 CHECK(!sof_dialogue_pick(c,1999000017,NULL,"idle",1,false));
 c->idle_enabled=false;CHECK(!sof_dialogue_pick(c,1999000017,NULL,"idle",999999,false));CHECK(sof_dialogue_pick(c,1999000017,NULL,"idle",999999,true)!=NULL);
 char last[80];strcpy(last,c->lines[c->last_line[0]].id);CHECK(sof_content_parse(c,fixture,strlen(fixture),error,sizeof error));CHECK(!strcmp(c->lines[c->last_line[0]].id,last));CHECK(!sof_dialogue_pick(c,1999000017,NULL,"idle",1000000,false));
 char *different=replace(fixture,"world-A","world-B");CHECK(sof_content_parse(c,different,strlen(different),error,sizeof error));CHECK(!c->global_spoke);CHECK(!c->actor_spoke[0]);CHECK(c->last_line[0]==-1);free(different);
 CHECK(sof_content_actor(c,0,"visitor")==&c->actors[0]);
 c->lines[c->line_count]=c->lines[0];strcpy(c->lines[c->line_count].id,"visitor.idle.3");++c->line_count;c->sequence=UINT32_MAX;c->last_line[0]=0;
 CHECK(sof_dialogue_pick(c,1999000017,NULL,"idle",1000001,true)!=&c->lines[0]);
}
static void test_world_and_schedule(SofContent *c) {
 CHECK(sof_content_parse(c,fixture,strlen(fixture),error,sizeof error));
 CHECK(sof_content_world_matches(c,"local",8,"world-A"));CHECK(!sof_content_world_matches(c,"steam",8,"world-A"));CHECK(!sof_content_world_matches(c,"local",9,"world-A"));CHECK(!sof_content_world_matches(c,"local",8,"world-B"));CHECK(!sof_content_world_matches(c,"local",8,"UNBOUND"));
 strcpy(c->world.identity,"UNBOUND");CHECK(!sof_content_world_matches(c,"local",8,"UNBOUND"));strcpy(c->world.identity,"world-A");
 CHECK(sof_schedule_scene(c,8,22,6)==&c->scenes[0]);CHECK(!sof_schedule_scene(c,9,22,6));CHECK(!sof_schedule_scene(c,7.99,22,6));
 CHECK(!sof_schedule_scene(c,23.5,22,6));CHECK(!sof_schedule_scene(c,0.5,22,6));
 CHECK(sof_schedule_scene(c,23.5,2,6)==&c->scenes[0]);CHECK(sof_schedule_scene(c,0.5,2,6)==&c->scenes[0]);CHECK(!sof_schedule_scene(c,1,2,6));
 CHECK(!sof_schedule_scene(c,NAN,22,6));CHECK(!sof_schedule_scene(c,8,22,22));CHECK(!sof_schedule_scene(c,8,-1,6));c->schedule_enabled=false;CHECK(!sof_schedule_scene(c,8,22,6));c->schedule_enabled=true;
 CHECK(sof_content_is_bedtime(22,22,6));CHECK(sof_content_is_bedtime(0,22,6));CHECK(!sof_content_is_bedtime(6,22,6));CHECK(!sof_content_is_bedtime(21.99,22,6));
 CHECK(sof_content_is_bedtime(13,12,18));CHECK(!sof_content_is_bedtime(19,12,18));CHECK(!sof_content_is_bedtime(NAN,22,6));
}
static void test_scenes_and_roundtrip(SofContent *c) {
 CHECK(sof_content_parse(c,fixture,strlen(fixture),error,sizeof error));SofScene s=c->scenes[0];strcpy(s.id,"workday");strcpy(s.name,"Workday \"stations\"\nline");s.assignments[0].target.kind=SOF_TARGET_STATION;
 CHECK(sof_scene_put(c,&s,error,sizeof error));CHECK(c->scene_count==2);CHECK(sof_scene_find(c,"workday")!=NULL);s.assignments[0].target.position[0]=100;CHECK(sof_scene_put(c,&s,error,sizeof error));CHECK(c->scene_count==2);CHECK(sof_scene_find(c,"workday")->assignments[0].target.position[0]==100);
 s.assignments[1].npc_id=s.assignments[0].npc_id;CHECK(!sof_scene_put(c,&s,error,sizeof error));CHECK(c->scene_count==2);s.assignments[1].npc_id=2051296717;
 s.assignments[0].npc_id=0;CHECK(!sof_scene_put(c,&s,error,sizeof error));s.assignments[0].npc_id=1999000017;
 s.assignments[1].target=s.assignments[0].target;s.assignments[0].target.kind=SOF_TARGET_CHAIR;s.assignments[1].target.kind=SOF_TARGET_CHAIR;CHECK(!sof_scene_put(c,&s,error,sizeof error));s.assignments[1].target.position[0]+=5;CHECK(sof_scene_put(c,&s,error,sizeof error));
 s.assignments[0].target.radius=NAN;CHECK(!sof_scene_put(c,&s,error,sizeof error));
 char *json=(char*)malloc(SOF_CONTENT_MAX_BYTES+1);CHECK(json!=NULL);size_t n=123;CHECK(sof_content_encode(c,json,SOF_CONTENT_MAX_BYTES+1,&n,error,sizeof error));CHECK(n==strlen(json));CHECK(strstr(json,"entity_id")==NULL);CHECK(strstr(json,"last_actor_ms")==NULL);
 SofContent *copy=alloc_content();CHECK(sof_content_parse(copy,json,n,error,sizeof error));CHECK(copy->actor_count==c->actor_count);CHECK(copy->scene_count==c->scene_count);CHECK(copy->scenes[1].assignments[0].npc_id==1999000017);CHECK(copy->scenes[1].assignments[1].target.position[0]==105);CHECK(!strcmp(copy->scenes[1].name,c->scenes[1].name));CHECK(!copy->global_spoke);CHECK(copy->last_line[0]==-1);
 char tiny[8];CHECK(!sof_content_encode(c,tiny,sizeof tiny,&n,error,sizeof error));CHECK(tiny[0]==0);CHECK(n==0);
 CHECK(sof_content_save(c,test_path("roundtrip.json"),error,sizeof error));CHECK(sof_content_save(c,test_path("roundtrip.json"),error,sizeof error));CHECK(sof_content_load(copy,test_path("roundtrip.json"),error,sizeof error));CHECK(copy->scene_count==2);
 SofContent *before=(SofContent*)malloc(sizeof *before);CHECK(before!=NULL);memcpy(before,copy,sizeof *copy);CHECK(!sof_content_load(copy,test_path("no-such-file.json"),error,sizeof error));CHECK(memcmp(before,copy,sizeof *copy)==0);
 FILE *f=fopen(test_path("broken.json"),"wb");CHECK(f!=NULL);CHECK(fwrite("{\"version\":",1,11,f)==11);CHECK(fclose(f)==0);CHECK(!sof_content_load(copy,test_path("broken.json"),error,sizeof error));CHECK(memcmp(before,copy,sizeof *copy)==0);
 CHECK(sof_content_save(c,test_path("roundtrip-\xc3\xa9.json"),error,sizeof error));CHECK(sof_content_load(copy,test_path("roundtrip-\xc3\xa9.json"),error,sizeof error));CHECK(copy->scene_count==2);
 free(before);free(copy);free(json);
}
static void test_saved_audio_levels(void){
 const char*json="{\"version\":13,\"sound\":{\"masterVolume\":\"3efffffd\",\"gameVolume\":\"1\",\"instrumentsVolume\":\"3f000000\",\"musicVolume\":\"0\"},\"unrelated\":[{\"label\":\"retained, never written\"}]}";
 SofAudioLevels levels;CHECK(sof_audio_levels_parse(&levels,json,strlen(json),error,sizeof error));
 CHECK(fabsf(levels.master-.5f)<.00001f&&levels.effects==1&&levels.instruments==.5f);CHECK(fabsf(sof_audio_levels_gain(&levels)-.25f)<.00001f);
 for(size_t n=0;n<strlen(json);n++){levels=(SofAudioLevels){1,1,1};CHECK(!sof_audio_levels_parse(&levels,json,n,error,sizeof error));CHECK(sof_audio_levels_gain(&levels)==0);}
 const char*bad[]={"{\"version\":14,\"sound\":{}}","{\"version\":13,\"sound\":{\"masterVolume\":\"1\",\"masterVolume\":\"0\"}}","{}","[]"};
 for(size_t i=0;i<sizeof bad/sizeof bad[0];i++){levels=(SofAudioLevels){1,1,1};CHECK(!sof_audio_levels_parse(&levels,bad[i],strlen(bad[i]),error,sizeof error));CHECK(sof_audio_levels_gain(&levels)==0);}
 const char*values[]={"0","1","3f000000","3f800000","7fc00000","7f800000","bf000000","3f800001","zzzzzzzz","0.5",""};
 for(size_t i=0;i<sizeof values/sizeof values[0];i++){
  char fixture[256];snprintf(fixture,sizeof fixture,"{\"version\":13,\"sound\":{\"masterVolume\":\"%s\",\"gameVolume\":\"1\",\"instrumentsVolume\":\"1\",\"musicVolume\":\"0\"}}",values[i]);
  CHECK(sof_audio_levels_parse(&levels,fixture,strlen(fixture),error,sizeof error)==(i<4));CHECK(sof_audio_levels_gain(&levels)>=0&&sof_audio_levels_gain(&levels)<=1);
 }
 levels=(SofAudioLevels){1,NAN,1};CHECK(sof_audio_levels_gain(&levels)==0);CHECK(sof_audio_levels_gain(NULL)==0);
 levels=(SofAudioLevels){1,0,1};CHECK(sof_audio_levels_gain(&levels)==0);levels=(SofAudioLevels){1,1,0};CHECK(sof_audio_levels_gain(&levels)==0);
 char*large=malloc(100000);CHECK(large!=NULL);size_t used=(size_t)sprintf(large,"{\"version\":13,\"sound\":{\"masterVolume\":\"1\",\"gameVolume\":\"1\",\"instrumentsVolume\":\"1\"},\"unrelatedHistory\":[");
 for(unsigned i=0;i<17000;i++){large[used++]='0';large[used++]=',';}large[used-1]=']';large[used++]='}';
 CHECK(sof_audio_levels_parse(&levels,large,used,error,sizeof error)&&sof_audio_levels_gain(&levels)==1);free(large);
}
int main(int argc,char **argv) {
 SofContent *c=alloc_content();test_parser(c);test_dialogue(c);test_world_and_schedule(c);test_scenes_and_roundtrip(c);test_saved_audio_levels();
 for(int i=1;i<argc;i++){CHECK(sof_content_load(c,argv[i],error,sizeof error));CHECK(!c->idle_enabled);CHECK(!c->schedule_enabled);CHECK(!strcmp(c->world.provider,"local")&&c->world.slot>0&&c->world.slot<=255);CHECK(sof_content_world_matches(c,"local",c->world.slot,c->world.identity));}
 free(c);printf("PASS %u content checks (strict parser, all truncations, cooldowns, world binding, schedules, scene and disk roundtrip)\n",checks);return 0;
}
