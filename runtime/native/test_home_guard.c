#include "home_guard.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint8_t saved[48],transform[56];
static SofHomeGuard fresh(void){
 memset(saved,0xa5,sizeof saved);memset(transform,0,sizeof transform);
 float original[3]={1668.05115f,1080,652.746887f};memcpy(saved,original,12);
 int64_t destination[3]={1669LL*4294967296LL+4075207045LL,1080LL*4294967296LL,657LL*4294967296LL};
 memcpy(transform,destination,24);SofHomeGuard g={0};assert(sof_home_capture(&g,saved,48,transform,56,7,42,1234,1000));return g;
}
int main(void){
 SofHomeGuard g=fresh();uint8_t before[48];memcpy(before,saved,48);SofHomeGuard guard_before=g;
 assert(sof_home_check(&g,saved,48,7,42,1234,1000)==SOF_HOME_WAIT&&!memcmp(&g,&guard_before,sizeof g));
 assert(sof_home_apply(&g,saved,48,7,42,1234,1000)==SOF_HOME_WAIT&&g.active&&!memcmp(saved,before,48));
 memcpy(saved,g.summoned,12);memcpy(before,saved,48);
 assert(sof_home_check(&g,saved,48,7,42,1234,1100)==SOF_HOME_READY);
 assert(sof_home_apply(&g,saved,48,7,42,1234,1100)==SOF_HOME_RESTORED&&!g.active);
 assert(!memcmp(saved,g.original,12)&&!memcmp(saved+12,before+12,36));
 assert(sof_home_apply(&g,saved,48,7,42,1234,1101)==SOF_HOME_NONE);
 for(unsigned mode=0;mode<7;mode++){
  g=fresh();memcpy(saved,g.summoned,12);memcpy(before,saved,48);
  enum SofHomeResult expected=SOF_HOME_STALE;uint32_t session=7,entity=42,npc=1234;uint64_t now=1100;size_t size=48;
  if(mode==0)session=8;if(mode==1)entity=43;if(mode==2)npc=5678;if(mode==3)now=999;if(mode==4)now=g.expires_ms;
  if(mode==5){size=47;expected=SOF_HOME_INVALID;}if(mode==6){float different=300;memcpy(saved,&different,4);memcpy(before,saved,48);expected=SOF_HOME_FOREIGN;}
  assert(sof_home_apply(&g,saved,size,session,entity,npc,now)==expected&&!g.active&&!memcmp(saved,before,48));
 }
 /* A change between the read and tracked write must win over our old snapshot. */
 g=fresh();memcpy(saved,g.summoned,12);assert(sof_home_check(&g,saved,48,7,42,1234,1100)==SOF_HOME_READY);
 float moved[3]={1,2,3};memcpy(saved,moved,12);memcpy(before,saved,48);
 assert(sof_home_apply(&g,saved,48,7,42,1234,1101)==SOF_HOME_FOREIGN&&!memcmp(saved,before,48));
 g=fresh();memcpy(saved,g.summoned,12);float bad=NAN;memcpy(saved,&bad,4);memcpy(before,saved,48);
 assert(sof_home_apply(&g,saved,48,7,42,1234,1100)==SOF_HOME_INVALID&&!memcmp(saved,before,48));
 g=fresh();assert(sof_home_apply(&g,NULL,48,7,42,1234,1100)==SOF_HOME_INVALID&&!g.active);
 g=fresh();memcpy(g.original,g.summoned,12);memcpy(saved,g.summoned,12);memcpy(before,saved,48);
 assert(sof_home_apply(&g,saved,48,7,42,1234,1100)==SOF_HOME_UNCHANGED&&!g.active&&!memcmp(saved,before,48));
 /* Reject invalid capture without overwriting an existing claim or input data. */
 for(unsigned mode=0;mode<10;mode++){
  fresh();g=(SofHomeGuard){0};if(mode==0)g.active=true;SofHomeGuard original_guard=g;
  if(mode==1)memcpy(saved,&bad,4);memcpy(before,saved,48);
  assert(!sof_home_capture(&g,mode==2?NULL:saved,mode==3?47:48,mode==4?NULL:transform,mode==5?55:56,mode==6?0:7,mode==7?0:42,mode==9?0:1234,mode==8?UINT64_MAX:1000));
  assert(!memcmp(&g,&original_guard,sizeof g)&&!memcmp(saved,before,48));
 }
 puts("Home guard checks passed: exact summon match, original-only 12-byte restore, later placement wins, untouched saved fields, identity/session/time/size refusal and read-only precheck.");return 0;
}
