#include "home_guard.h"
#include <math.h>
#include <string.h>

static bool finite_home(const void*p){float xyz[3];memcpy(xyz,p,sizeof xyz);return isfinite(xyz[0])&&isfinite(xyz[1])&&isfinite(xyz[2]);}
bool sof_home_capture(SofHomeGuard*g,const void*saved,size_t saved_size,const void*transform,size_t transform_size,
                      uint32_t session,uint32_t entity,uint32_t npc,uint64_t now){
 if(!g||g->active||!saved||saved_size!=48||!transform||transform_size!=56||!session||!entity||!npc||now>UINT64_MAX-SOF_HOME_WINDOW_MS||!finite_home(saved))return false;
 SofHomeGuard next={.active=true,.session=session,.entity=entity,.npc_id=npc,.captured_ms=now,.expires_ms=now+SOF_HOME_WINDOW_MS};
 int64_t xyz[3];memcpy(xyz,transform,sizeof xyz);memcpy(next.original,saved,sizeof next.original);
 for(size_t i=0;i<3;i++)next.summoned[i]=(float)((double)xyz[i]/4294967296.0);
 if(!finite_home(next.summoned))return false;*g=next;return true;
}
enum SofHomeResult sof_home_check(const SofHomeGuard*g,const void*saved,size_t size,uint32_t session,uint32_t entity,uint32_t npc,uint64_t now){
 if(!g||!g->active)return SOF_HOME_NONE;
 if(session!=g->session||entity!=g->entity||npc!=g->npc_id||now<g->captured_ms||now>=g->expires_ms)return SOF_HOME_STALE;
 if(!saved||size!=48||!finite_home(saved))return SOF_HOME_INVALID;
 bool original=!memcmp(saved,g->original,sizeof g->original),summoned=!memcmp(saved,g->summoned,sizeof g->summoned);
 if(original&&summoned)return SOF_HOME_UNCHANGED;
 if(summoned)return SOF_HOME_READY;
 return original?SOF_HOME_WAIT:SOF_HOME_FOREIGN;
}
enum SofHomeResult sof_home_apply(SofHomeGuard*g,void*saved,size_t size,uint32_t session,uint32_t entity,uint32_t npc,uint64_t now){
 enum SofHomeResult result=sof_home_check(g,saved,size,session,entity,npc,now);
 if(result==SOF_HOME_READY){memcpy(saved,g->original,sizeof g->original);result=SOF_HOME_RESTORED;}
 if(g&&result!=SOF_HOME_WAIT)g->active=false;
 return result;
}
