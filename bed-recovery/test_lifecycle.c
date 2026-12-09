#include "resident_rally.c"
#include <assert.h>
static unsigned char dyn[136],common[1688],pose[56],bed_pose[56],claimed[4],lease[32],saved[48],walker[456],finder[272],tpl[456];
static unsigned char player_state[104],player_pos[56];
static unsigned orders; static unsigned char pad[204],base[48],altar_pos[56];

static EmfWorld *world(void){return (EmfWorld*)(uintptr_t)1;}
static uint32_t session_id(void){return 77;}
static void put32(unsigned char*p,uint32_t v){memcpy(p,&v,4);}
static void place(double x){int64_t f=(int64_t)(x*4294967296.);memcpy(pose,&f,8);}
static void *get(EmfWorld*w,uint32_t hash,uint32_t entity,uint64_t*size){
    (void)w;
    #define FIELD(key,id,data) if(hash==key&&entity==id){*size=sizeof data;return data;}
    FIELD(2657439866u,10,dyn) FIELD(120438199,10,common) FIELD(41600356,10,pose)
    FIELD(1878615995,1,player_state) FIELD(41600356,1,player_pos)
    FIELD(513739400,10,saved) FIELD(1789955169,10,walker) FIELD(3934630783u,10,finder)
    FIELD(4240335997u,20,claimed) FIELD(41600356,20,bed_pose) FIELD(1264711116,20,lease)

    FIELD(134614641,30,pad) FIELD(1227355362,30,base) FIELD(41600356,30,altar_pos) return NULL;
}
static void *get_template(EmfWorld*w,uint32_t hash,uint32_t entity,uint64_t*size){
    (void)w;
    FIELD(445339913,10,tpl)
    return NULL;
}
static void logger(const char*id,const char*fmt,...){(void)id;(void)fmt;}
static uint32_t no_move(EmfWorld*w,uint32_t e){(void)w;(void)e;return 0;}
static uint32_t last_altar;
static bool teleport(EmfWorld*w,const EmfTeleport*t){
    (void)w;orders++;last_altar=t->spawn_point;assert(t->entity==10);return true;
}
static void putf(unsigned char*p,float f){memcpy(p,&f,4);}
static uint32_t floor_probe(EmfWorld*w,const EmfPathQuery*q,EmfPathCallback cb,void*u){
    (void)w;(void)cb;(void)u;
    assert(q->as_entity==10 && q->max_nodes==48 && q->from[0]>q->to[0]);
    return 87;
}
static void bedside_trial(unsigned trial){
    Resident*r=residents[0];
    *r=(Resident){.entity=10,.npc=3865858997u,.session=77};
    memset(pose,0,sizeof pose);memset(walker,0,sizeof walker);
    orders=0;last_order=0;hour=23;
    put32(tpl,r->npc);put32(claimed,r->npc);put32(common+64,20);
    dyn[0]=6;dyn[2]=5;walker[0]=2;
    place(1.9);update(world(),r,1100);
    place(1.6);update(world(),r,1300);assert(r->have_floor);
    int64_t y=(int64_t)(.8*4294967296.);memcpy(pose+8,&y,8);
    place(.2);dyn[0]=8;update(world(),r,1500);
    if(trial==4){
        unsigned char event[24]={0};
        ULONGLONG t=GetTickCount64();
        dyn[0]=13;saved[24]=1;
        update(world(),r,t);assert(!r->floor_query);
        put32(event+8,1);put32(event+12,r->entity);
        interaction(world(),event,sizeof event,NULL);
        update(world(),r,t+150);assert(r->floor_query==87 && !orders);
        EmfPathResult result={.status=EMF_PATH_FOUND,.count=2,.reaches=1,.length=.75f};
        EmfPathPoint points[]={{.x=2.35f},{.x=1.6f}};
        floor_checked(world(),87,&result,points,r);
        assert(orders==1 && !last_altar && r->wake_used && saved[24]==1);
        saved[24]=0;return;
    }
    hour=10;dyn[0]=3;dyn[2]=0;put32(common+64,0);walker[0]=0;
    update(world(),r,3000);update(world(),r,7000);assert(!orders&&!r->floor_query);
    if(trial==1){memset(pose+8,0,8);place(1.6);}
    walker[0]=9;update(world(),r,7500);
    if(trial==1){assert(r->wake_used&&!r->floor_query&&!orders);return;}
    assert(r->floor_query==87 && !orders);
    EmfPathResult result={.status=EMF_PATH_FOUND,.count=2,.reaches=1,.length=.75f};
    EmfPathPoint points[]={{.x=2.35f},{.x=1.6f,.y=trial==2?.6f:0}};
    if(trial==3)put32(lease+24,10);
    floor_checked(world(),87,&result,points,r);
    put32(lease+24,0);
    if(trial>=2){assert(!orders);return;}
    assert(orders==1 && !last_altar && r->verifying==3 && r->wake_used);
}
int main(void){
    static EmfApi mock;mock.get_component=get;mock.get_template_component=get_template;mock.server_world=world;
    mock.server_session=session_id;mock.log=logger;mock.villager_moving=no_move;mock.teleport=teleport;
    mock.path_find=floor_probe;api=&mock;session=77;allowed=true;
    Resident*first=add_slot();
    assert(first);
    for(unsigned i=1;i<100;i++)assert(add_slot());
    assert(resident_count==100 && residents[0]==first);
    put32(tpl,1234567u);discover(10,world());discover(10,world());
    assert(first->entity==10 && first->npc==1234567u && !residents[1]->entity);
    const uint32_t ids[]={1731045065u,4192796482u,3865858997u,974506154u,2797365275u,2242206866u,1234567u};
    for(unsigned i=0;i<sizeof ids/sizeof ids[0];i++){
        
        Resident*r=residents[0];*r=(Resident){.entity=10,.npc=ids[i],.session=77};
        put32(tpl,r->npc);put32(claimed,r->npc);put32(common+72,20);put32(common+64,20);
        putf(common+80,21);putf(common+84,7);putf(tpl+92,10);
        orders=0;last_order=0;pad[0]=2;altar_count=1;altars[0]=30;
        hour=23;dyn[0]=8;place(.8);update(world(),r,1000);assert(r->pose_known);
        walker[0]=0;hour=10;dyn[0]=17;saved[24]=1;update(world(),r,2000);assert(!orders);
        walker[0]=9;saved[24]=0;dyn[0]=6;dyn[2]=0;put32(common+64,2587);
        pad[0]=1;update(world(),r,3000);assert(!orders);
        pad[0]=2;putf(tpl+92,0);update(world(),r,4000);assert(!orders);
        putf(tpl+92,10);putf(pad+4+40*4+12,12);update(world(),r,5000);assert(!orders);
        putf(pad+4+40*4+12,4);update(world(),r,6000);assert(orders==1&&last_altar==30);
        place(4);update(world(),r,6200);assert(r->reached_pad);
        walker[0]=2;place(5);update(world(),r,6500);assert(r->walked_after_pad);
        update(world(),r,17000);assert(!r->verifying);
        hour=23;dyn[0]=6;dyn[2]=5;put32(common+64,20);walker[36]=2;
        update(world(),r,18000);update(world(),r,18200);assert(orders==1);
        walker[0]=9;update(world(),r,19000);assert(orders==2&&!last_altar);
        update(world(),r,20000);assert(orders==2);
        dyn[0]=8;place(.8);update(world(),r,21000);assert(!r->verifying);
    }
    for(unsigned trial=0;trial<5;trial++)bedside_trial(trial);
    puts("Passed conversation wake with pending finish, bedside rescue, natural exit, wrong floor and resumed reservation.");
    puts("Passed unrestricted discovery, stable tracking beyond 64 slots and seven resident lifecycles, morning release, range, non-base rejection, arrival, later walking, stale result and single rescue.");
}






