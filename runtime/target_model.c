#include "target_model.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint64_t hash_bytes(uint64_t h,const void *bytes,size_t n){
 const uint8_t *p=bytes;for(size_t i=0;i<n;i++){h^=p[i];h*=UINT64_C(1099511628211);}return h;
}
static bool chair_rotation(const float q[4],int32_t rotation[4]){
 if(!q)return false;double norm=0;
 for(size_t i=0;i<4;i++){if(!isfinite(q[i])||fabs(q[i])>1.001)return false;norm+=(double)q[i]*q[i];}
 if(norm<0.98||norm>1.02)return false;
 /* q and -q encode the same orientation. Normalize sign before rounding. */
 double sign=1;for(int i=3;i>=0;i--)if(fabs(q[i])>0.00001){sign=q[i]<0?-1:1;break;}
 for(size_t i=0;i<4;i++)rotation[i]=(int32_t)llround(q[i]*sign*100000.0);
 return true;
}
bool sof_chair_descriptor(SofSavedTarget*out,const uint8_t setup[52],const int64_t xyz[3],const float q[4]){
 if(!out||!setup||!xyz||!setup[3])return false;
 int32_t rotation[4];if(!chair_rotation(q,rotation))return false;
 /* Reflection: flags+type occupy bytes 0..6; Offset starts at 8. Byte 7 is
  * padding, not seating configuration. Never persist its process-local value. */
 const uint8_t zero=0;
 uint64_t h=hash_bytes(UINT64_C(14695981039346656037),setup,7);
 h=hash_bytes(h,&zero,1);h=hash_bytes(h,setup+8,44);h=hash_bytes(h,rotation,sizeof rotation);
 memset(out,0,sizeof *out);out->kind=SOF_TARGET_CHAIR;
 snprintf(out->template_id,sizeof out->template_id,"%s",SOF_CHAIR_DESCRIPTOR);
 snprintf(out->fingerprint,sizeof out->fingerprint,"ant52-q5:%016llx",(unsigned long long)h);
 for(size_t i=0;i<3;i++)out->position[i]=xyz[i]/4294967296.0;
 out->radius=0.15;return true;
}
bool sof_chair_candidate(SofTargetCandidate*out,const uint8_t setup[52],const int64_t xyz[3],const float q[4]){
 if(!out)return false;out->legacy_ready=false;
 if(!sof_chair_descriptor(&out->saved,setup,xyz,q))return false;
 int32_t rotation[4];if(!chair_rotation(q,rotation))return false;
 out->legacy_prefix=hash_bytes(UINT64_C(14695981039346656037),setup,7);
 memcpy(out->legacy_suffix,setup+8,44);memcpy(out->legacy_suffix+44,rotation,sizeof rotation);
 out->legacy_ready=true;return true;
}
static bool fingerprint_matches(const char*saved,const SofTargetCandidate*row){
 if(!strcmp(row->saved.fingerprint,saved))return true;
 if(!row->legacy_ready||strlen(saved)!=25||memcmp(saved,"ant52-q5:",9))return false;
 uint64_t hash=0;
 for(size_t i=9;i<25;i++){
  unsigned char c=(unsigned char)saved[i];unsigned digit;
  if(c>='0'&&c<='9')digit=c-'0';else if(c>='a'&&c<='f')digit=c-'a'+10;else return false;
  hash=(hash<<4)|digit;
 }
 /* Undo only the known suffix of FNV-1a modulo 2^64. The remaining difference
  * must fit exactly the old padding byte; changed fields/rotation still fail. */
 const uint64_t inverse=UINT64_C(0xce965057aff6957b);
 for(size_t i=sizeof row->legacy_suffix;i>0;i--)hash=(hash*inverse)^row->legacy_suffix[i-1];
 return ((hash*inverse)^row->legacy_prefix)<=UINT8_MAX;
}
static SofTargetResult target_row(const SofSavedTarget*s,const SofTargetCandidate*rows,size_t count,const SofTargetCandidate**out){
 if(out)*out=0;
 if(!s||!rows||!out||s->kind!=SOF_TARGET_CHAIR||strcmp(s->template_id,SOF_CHAIR_DESCRIPTOR)||
    !isfinite(s->radius)||s->radius<=0||s->radius>0.15)return SOF_TARGET_INVALID;
 for(size_t i=0;i<3;i++)if(!isfinite(s->position[i]))return SOF_TARGET_INVALID;
 const SofTargetCandidate*match=NULL;size_t matches=0;
 for(size_t i=0;i<count;i++){
  const SofTargetCandidate*r=&rows[i];
  if(!r->entity||strcmp(r->saved.template_id,s->template_id))continue;
  double d2=0;for(size_t j=0;j<3;j++){double d=r->saved.position[j]-s->position[j];d2+=d*d;}
  if(!isfinite(d2)||d2>s->radius*s->radius)continue;
  if(!fingerprint_matches(s->fingerprint,r))continue;
  match=r;matches++;
 }
 if(!matches)return SOF_TARGET_MISSING;
 if(matches!=1)return SOF_TARGET_AMBIGUOUS;
 *out=match;return SOF_TARGET_OK;
}
SofTargetResult sof_target_locate(const SofSavedTarget*s,const SofTargetCandidate*rows,size_t count,uint32_t*out){
 if(!out)return SOF_TARGET_INVALID;*out=0;const SofTargetCandidate*row=NULL;
 SofTargetResult result=target_row(s,rows,count,&row);if(result==SOF_TARGET_OK)*out=row->entity;return result;
}
SofTargetResult sof_target_check(const SofSavedTarget*s,const SofTargetCandidate*rows,size_t count,uint32_t actor,uint32_t*out){
 if(!out)return SOF_TARGET_INVALID;*out=0;const SofTargetCandidate*row=NULL;
 SofTargetResult result=target_row(s,rows,count,&row);if(result!=SOF_TARGET_OK)return result;
 if(row->owner&&row->owner!=actor)return SOF_TARGET_CLAIMED;
 if(!row->available)return SOF_TARGET_UNAVAILABLE;
 *out=row->entity;return SOF_TARGET_OK;
}
bool sof_target_resolve(const SofSavedTarget*s,const SofTargetCandidate*rows,size_t count,uint32_t actor,uint32_t*out){
 return sof_target_check(s,rows,count,actor,out)==SOF_TARGET_OK;
}
bool sof_world_header_matches(const uint8_t*h,size_t n,const char*id){
 if(!h||n<28||!id||strlen(id)!=32||memcmp(h,"SV2C",4))return false;
 static const char hex[]="0123456789abcdef";
 for(size_t i=0;i<16;i++)if(id[i*2]!=hex[h[12+i]>>4]||id[i*2+1]!=hex[h[12+i]&15])return false;
 return true;
}
