#include "target_model.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static uint64_t legacy_hash(uint64_t h,const void*p,size_t n){const uint8_t*b=p;for(size_t i=0;i<n;i++){h^=b[i];h*=UINT64_C(1099511628211);}return h;}
static void test_padding_compatibility(void){
 uint8_t setup[52]={0};setup[3]=1;setup[6]=4;int64_t xyz[3]={0};float q[4]={0,0,0,1};int32_t rotation[4]={0,0,0,100000};
 SofTargetCandidate row={.entity=91,.available=true};assert(sof_chair_candidate(&row,setup,xyz,q));SofSavedTarget canonical=row.saved;
 for(unsigned padding=0;padding<=255;padding++){
  setup[7]=(uint8_t)padding;
  uint64_t h=legacy_hash(UINT64_C(14695981039346656037),setup,52);h=legacy_hash(h,rotation,sizeof rotation);
  SofSavedTarget old=canonical;snprintf(old.fingerprint,sizeof old.fingerprint,"ant52-q5:%016llx",(unsigned long long)h);
  SofSavedTarget next;assert(sof_chair_descriptor(&next,setup,xyz,q));assert(!strcmp(next.fingerprint,canonical.fingerprint));
  uint32_t target=0;assert(sof_target_check(&old,&row,1,31,&target)==SOF_TARGET_OK&&target==91);
  row.owner=99;assert(sof_target_check(&old,&row,1,31,&target)==SOF_TARGET_CLAIMED);row.owner=0;
  uint8_t changed[52];memcpy(changed,setup,sizeof changed);changed[4]=1;
  assert(sof_chair_candidate(&row,changed,xyz,q));assert(sof_target_check(&old,&row,1,31,&target)==SOF_TARGET_MISSING);
  assert(sof_chair_candidate(&row,setup,xyz,q));
  float turned[4]={0,1,0,0};assert(sof_chair_candidate(&row,setup,xyz,turned));assert(sof_target_check(&old,&row,1,31,&target)==SOF_TARGET_MISSING);
  assert(sof_chair_candidate(&row,setup,xyz,q));row.saved.position[0]=0.65;assert(sof_target_check(&old,&row,1,31,&target)==SOF_TARGET_MISSING);row.saved.position[0]=0;
 }
 assert(UINT64_C(1099511628211)*UINT64_C(0xce965057aff6957b)==1);
}
int main(void){
 test_padding_compatibility();
 uint8_t setup[52]={0};setup[3]=1;int64_t p[3]={0,INT64_C(4294967296),0};float q[4]={0,0,0,1};
 SofTargetCandidate c[2]={{.entity=91,.available=true},{.entity=92,.available=true}};
 assert(sof_chair_descriptor(&c[0].saved,setup,p,q));c[1].saved=c[0].saved;
 SofSavedTarget saved=c[0].saved;uint32_t id=0;
 assert(sof_target_resolve(&saved,c,1,31,&id)&&id==91);
 assert(!sof_target_resolve(&saved,c,2,31,&id)&&id==0); /* ambiguous chair, even if only one free */
 c[1].owner=99;assert(!sof_target_resolve(&saved,c,2,31,&id));
 c[0].owner=32;assert(!sof_target_resolve(&saved,c,1,31,&id));
 c[0].owner=31;assert(sof_target_resolve(&saved,c,1,31,&id));
 c[0].available=false;assert(!sof_target_resolve(&saved,c,1,31,&id));c[0].available=true;
 c[0].saved.position[0]=0.151;assert(!sof_target_resolve(&saved,c,1,31,&id));
 c[0].saved.position[0]=0.149;assert(sof_target_resolve(&saved,c,1,31,&id));
 c[0].saved.fingerprint[0]='X';assert(!sof_target_resolve(&saved,c,1,31,&id));c[0].saved=saved;
 saved.radius=1;assert(!sof_target_resolve(&saved,c,1,31,&id));saved=c[0].saved;
 saved.position[0]=NAN;assert(!sof_target_resolve(&saved,c,1,31,&id));saved=c[0].saved;
 float neg[4]={0,0,0,-1};SofSavedTarget other;assert(sof_chair_descriptor(&other,setup,p,neg));assert(!strcmp(other.fingerprint,saved.fingerprint));
 q[1]=NAN;assert(!sof_chair_descriptor(&other,setup,p,q));q[1]=0;q[3]=0;assert(!sof_chair_descriptor(&other,setup,p,q));
 uint8_t header[28]={0};memcpy(header,"SV2C",4);header[12]=0xab;
 assert(sof_world_header_matches(header,sizeof header,"ab000000000000000000000000000000"));
 assert(!sof_world_header_matches(header,27,"ab000000000000000000000000000000"));
 assert(!sof_world_header_matches(header,28,"ac000000000000000000000000000000"));
 header[0]='X';assert(!sof_world_header_matches(header,28,"ab000000000000000000000000000000"));
 puts("Scene target checks passed: all 256 legacy padding values; changed fields/rotation, moved/claimed/ambiguous chairs and exact world binding.");return 0;
}
