#include <windows.h>
/* Keep asynchronous answers and update() on the same clock without sleeping. */
static ULONGLONG sim_now=60000;
#define GetTickCount64() (sim_now)
#include "resident_rally.c"
#undef GetTickCount64
#include <assert.h>
static unsigned char dyn[136],common[1688],pose[56],bed_pose[56],claimed[4],lease[32],saved[48],walker[456],finder[272],tpl[456];
static unsigned char player_state[104],player_pos[56];
static unsigned orders; static unsigned char pad[204],base[48],altar_pos[56];
static unsigned altar_reads;
static bool moving;
static unsigned char occupant_pos[56];

static EmfWorld *world(void){return (EmfWorld*)(uintptr_t)1;}
static uint32_t session_id(void){return 77;}
static void put32(unsigned char*p,uint32_t v){memcpy(p,&v,4);}
static void coordinate(unsigned char*p,double x){int64_t f=(int64_t)(x*4294967296.);memcpy(p,&f,8);}
static void place(double x){coordinate(pose,x);}
static void *get(EmfWorld*w,uint32_t hash,uint32_t entity,uint64_t*size){
    (void)w;
    #define FIELD(key,id,data) if(hash==key&&entity==id){*size=sizeof data;return data;}
    /* The scheduling test gives two residents identical input samples. */
    if(entity==11)entity=10;
    if(entity==30 && hash==134614641)altar_reads++;
    FIELD(41600356,12,occupant_pos)
    FIELD(2657439866u,10,dyn) FIELD(120438199,10,common) FIELD(41600356,10,pose)
    FIELD(1878615995,1,player_state) FIELD(41600356,1,player_pos)
    FIELD(513739400,10,saved) FIELD(1789955169,10,walker) FIELD(3934630783u,10,finder)
    FIELD(4240335997u,20,claimed) FIELD(41600356,20,bed_pose) FIELD(1264711116,20,lease)

    FIELD(134614641,30,pad) FIELD(1227355362,30,base) FIELD(41600356,30,altar_pos) return NULL;
}
static void *get_template(EmfWorld*w,uint32_t hash,uint32_t entity,uint64_t*size){
    (void)w;
    if(entity==11)entity=10;
    FIELD(445339913,10,tpl)
    return NULL;
}
static unsigned log_calls;
static void logger(const char*id,const char*fmt,...){(void)id;(void)fmt;log_calls++;}
static uint32_t move_id(EmfWorld*w,uint32_t e){(void)w;(void)e;return moving?42:0;}
static uint32_t last_altar;
static bool teleport(EmfWorld*w,const EmfTeleport*t){
    (void)w;orders++;last_altar=t->spawn_point;assert(t->entity==10);return true;
}
static void putf(unsigned char*p,float f){memcpy(p,&f,4);}
typedef struct {EmfPathQuery query;EmfPathCallback callback;Resident *resident;uint32_t id;} Pending;
static Pending probes[8];
static unsigned probe_count;
static void answer(unsigned index,uint32_t status,float end_height);
static uint32_t floor_probe(EmfWorld*w,const EmfPathQuery*q,EmfPathCallback cb,void*u){
    (void)w;
    assert(probe_count<sizeof probes/sizeof probes[0]);
    assert(cb==floor_checked && q->as_entity==((Resident*)u)->entity && q->owner==q->as_entity && q->max_nodes==48);
    assert(fabs(hypot(q->from[0]-q->to[0],q->from[2]-q->to[2])-.75)<.001);
    assert(q->from[1]==q->to[1]);
    uint32_t id=87+probe_count;
    probes[probe_count++]=(Pending){*q,cb,u,id};
    return id;
}
static void bedside_trial(unsigned trial){
    Resident*r=residents[0];
    *r=(Resident){.entity=10,.npc=3865858997u,.session=77};
    memset(pose,0,sizeof pose);memset(walker,0,sizeof walker);
    orders=probe_count=0;last_order=next_probe=0;hour=23;
    put32(tpl,r->npc);put32(claimed,r->npc);put32(common+64,20);
    dyn[0]=6;dyn[2]=5;walker[0]=2;
    place(1.9);update(world(),r,1100);
    place(1.6);update(world(),r,1300);assert(r->have_floor);
    int64_t y=(int64_t)(.8*4294967296.);memcpy(pose+8,&y,8);
    place(.2);dyn[0]=8;update(world(),r,1500);
    if(trial==4){
        unsigned char event[24]={0};
        ULONGLONG t=sim_now;
        dyn[0]=13;saved[24]=1;
        update(world(),r,t);assert(!r->floor_query);
        put32(event+8,1);put32(event+12,r->entity);
        interaction(world(),event,sizeof event,NULL);
        update(world(),r,t+150);assert(r->floor_query==87 && !orders);
        answer(0,EMF_PATH_FOUND,0);
        assert(orders==1 && !last_altar && r->wake_used && saved[24]==1);
        saved[24]=0;return;
    }
    hour=10;dyn[0]=3;dyn[2]=0;put32(common+64,0);walker[0]=0;
    update(world(),r,3000);update(world(),r,7000);assert(!orders&&!r->floor_query);
    if(trial==1){memset(pose+8,0,8);place(1.6);}
    walker[0]=9;update(world(),r,7500);
    if(trial==1){assert(r->wake_used&&!r->floor_query&&!orders);return;}
    assert(r->floor_query==87 && !orders);
    assert(fabs(probes[0].query.to[0]-1.6f)<.01); /* witnessed floor first */
    if(trial==3)put32(lease+24,10);
    answer(0,EMF_PATH_FOUND,trial==2?.6f:0);
    put32(lease+24,0);
    if(trial>=2){assert(!orders);return;}
    assert(orders==1 && !last_altar && r->verifying==3 && r->wake_used);
}
static void observe(Resident*r,ULONGLONG t){
    sim_now=t;update(world(),r,t);
}
/* Simulate loading while asleep. The short-range resident never walked a
   witnessed route to this bed. Its mattress is 80 cm above the floor. */
static Resident *wake_at(double sleeping_x,double awake_x,bool quarter_turn){
    Resident*r=residents[0];
    *r=(Resident){.entity=10,.npc=3865858997u,.session=77};
    *residents[1]=(Resident){0};*residents[2]=(Resident){0};
    memset(pose,0,sizeof pose);memset(walker,0,sizeof walker);memset(saved,0,sizeof saved);
    memset(lease,0,sizeof lease);memset(bed_pose,0,sizeof bed_pose);
    for(int i=36;i<=48;i+=4)putf(bed_pose+i,1); /* identity quaternion and unit scale */
    if(quarter_turn){putf(bed_pose+28,-.70710678f);putf(bed_pose+36,.70710678f);}
    unsigned char*axis=quarter_turn?pose+16:pose; /* rotated local X */
    put32(tpl,r->npc);putf(tpl+92,3);put32(claimed,r->npc);put32(common+72,20);
    putf(common+80,21);putf(common+84,7);put32(common+64,20);
    altar_count=1;altars[0]=30;pad[0]=2;putf(pad+4+40*4+12,2);
    orders=probe_count=altar_reads=player_count=0;last_order=next_probe=0;moving=false;
    coordinate(pose+8,.8);coordinate(axis,sleeping_x);
    hour=23;dyn[0]=8;dyn[2]=5;observe(r,1000);
    assert(r->slept && r->pose_known && !r->have_floor);
    coordinate(axis,awake_x);
    hour=10;dyn[0]=3;dyn[2]=0;put32(common+64,0);observe(r,2000);
    return r;
}
static Resident *unwitnessed_wake(void){return wake_at(0,0,false);}
static void answer(unsigned index,uint32_t status,float end_height){
    assert(index<probe_count);
    Pending*p=&probes[index];const float *a=p->query.from,*b=p->query.to;
    assert(p->resident->floor_query==p->id);
    EmfPathResult result={.status=status,.count=2,.reaches=1,.length=.75f};
    EmfPathPoint points[]={{.x=a[0],.y=a[1],.z=a[2]},{.x=b[0],.y=end_height,.z=b[2]}};
    p->callback(world(),p->id,&result,points,p->resident);
    assert(!p->resident->floor_query);
}
static void morning_trials(void){
    Resident*r=unwitnessed_wake();
    observe(r,9999);assert(!probe_count && !orders);
    observe(r,10000);assert(probe_count==1 && !r->exit_failed && !orders);
    assert(fabs(probes[0].query.to[0]+2)<.001); /* centred, default to local -X */
    answer(0,EMF_PATH_FOUND,0);
    assert(orders==1 && !last_altar && r->wake_used && r->verifying==3);
    place(r->landing.x);coordinate(pose+8,r->landing.y);coordinate(pose+16,r->landing.z);
    observe(r,25000);assert(probe_count==1 && orders==1);

    /* The reply can arrive after the deadline but before the next sample. */
    r=unwitnessed_wake();observe(r,91999);assert(probe_count==1);
    sim_now=92000;answer(0,EMF_PATH_FOUND,0);assert(!orders);

    /* A fresh failure can shorten the wait, never bypass it. */
    r=unwitnessed_wake();walker[0]=9;observe(r,2100);observe(r,5499);
    assert(!orders && !probe_count);observe(r,5500);assert(probe_count==1);
    answer(0,EMF_PATH_FOUND,0);assert(orders==1 && !last_altar);

    /* A builder held four live residents at their wake poses for longer
       than the entire release window. Do not treat a failed dodge as a
       failed exit, or use the previous answer after the cursor clears. */
    r=unwitnessed_wake();observe(r,10000);assert(probe_count==1);
    dyn[0]=14;walker[0]=9;observe(r,10200);observe(r,172000);
    assert(!r->wake_used && !r->exit_failed && !r->floor_query && probe_count==1 && !orders);
    dyn[0]=3;walker[0]=10;observe(r,173000);
    probes[0].callback(world(),probes[0].id,NULL,NULL,r);
    observe(r,180999);assert(!r->exit_failed && probe_count==1 && !orders);
    observe(r,181000);assert(probe_count==2);
    answer(1,EMF_PATH_FOUND,0);assert(orders==1 && !last_altar);
    r=unwitnessed_wake();dyn[0]=14;observe(r,10000);place(3);observe(r,115000);
    dyn[0]=3;observe(r,130000);assert(r->wake_used && !probe_count && !orders);

    /* No rescue may be queued or completed across any of these changes. */
    enum {PENDING,RESERVED,BED_TARGET,BUSY,BUILDING,MOVING,STATIONARY,WALKED,REASSIGNED,OCCUPIED,PLAYER,OTHER_FLOOR};
    for(int phase=0;phase<2;phase++)for(int reason=PENDING;reason<=OTHER_FLOOR;reason++){
        r=unwitnessed_wake();
        if(phase){observe(r,10000);assert(probe_count==1 && !orders);}
        switch(reason){
        case PENDING:saved[24]=1;break;
        case RESERVED:put32(lease+24,10);break;
        case BED_TARGET:put32(common+64,20);break;
        case BUSY:dyn[0]=13;break;
        case BUILDING:dyn[0]=14;break;
        case MOVING:moving=true;break;
        case STATIONARY:putf(tpl+92,0);break;
        case WALKED:place(2);break;
        case REASSIGNED:put32(claimed,1234567u);break;
        case OCCUPIED:case PLAYER:
            if(!phase)continue;
            if(reason==PLAYER){players[0]=1;player_count=1;}
            else residents[2]->entity=12;
            for(int j=0;j<3;j++){
                int64_t v=(int64_t)(probes[0].query.to[j]*4294967296.);
                memcpy((reason==PLAYER?player_pos:occupant_pos)+8*j,&v,8);
            }
            break;
        case OTHER_FLOOR:if(!phase)continue;break;
        }
        if(phase)answer(0,EMF_PATH_FOUND,reason==OTHER_FLOOR?.6f:0);
        else {observe(r,10000);assert(!probe_count);}
        assert(!orders);
    }
    /* Independent residents share the query budget. Two late answers in
       one step must not issue two simultaneous teleports. */
    r=unwitnessed_wake();Resident*other=residents[1];*other=*r;other->entity=11;
    observe(r,10000);observe(other,10000);observe(other,10499);
    assert(probe_count==1 && !other->floor_query);
    observe(other,10500);assert(probe_count==2 && other->floor_query);
    answer(0,EMF_PATH_FOUND,0);assert(orders==1);
    answer(1,EMF_PATH_FOUND,0);assert(orders==1);
    /* Isolate the order cooldown from the occupied landing check. */
    for(unsigned delay=799;delay<=800;delay++){
        r=unwitnessed_wake();observe(r,10000);
        last_order=sim_now;sim_now+=delay;
        answer(0,EMF_PATH_FOUND,0);assert(orders==(delay==800));
    }
}
static void mattress_edge(void){
    /* A 1.50 m shuffle toward the foot of the bed leaves this resident
       1.15 m from its centre, at the same height as the sleep pose. */
    Resident*r=wake_at(-.35,1.15,false);
    observe(r,10000);assert(probe_count==1 && !orders);
    const EmfPathQuery*q=&probes[0].query;
    assert(fabs(q->to[0]-2)<.001 && fabs(q->to[2])<.001);
    assert(fabs(q->from[0]-q->to[0])<.001 && fabs(fabs(q->from[2])-.75)<.001);
    answer(0,EMF_PATH_FOUND,0);
    assert(orders==1 && !last_altar && r->verifying==3);

    /* The engine accepted the move but left the resident on the mattress.
       Allow one more checked landing only after the 10 s follow-up. */
    observe(r,19999);assert(probe_count==1 && orders==1);
    for(ULONGLONG t=20000;t<=30000 && probe_count==1;t+=250)observe(r,t);
    assert(probe_count==2 && !altar_reads && orders==1);
    assert(hypot(probes[1].query.to[0]-q->to[0],probes[1].query.to[2]-q->to[2])>.5);
    answer(1,EMF_PATH_FOUND,0);assert(orders==2 && !last_altar);
    for(ULONGLONG t=31000;t<=80000;t+=500)observe(r,t);
    assert(probe_count==2 && orders==2 && !altar_reads);

    /* The centre and original pose are independent limits. */
    r=wake_at(.35,1.50,false);observe(r,10000);
    assert(r->wake_used && !probe_count && !orders);
    r=wake_at(-.35,1.40,false);observe(r,10000);
    assert(r->wake_used && !probe_count && !orders);

    /* The aisle follows the bed, and an exit during the query cancels it. */
    r=wake_at(.35,1.15,true);observe(r,10000);assert(probe_count==1);
    q=&probes[0].query;
    assert(fabs(q->to[0])<.001 && fabs(q->to[2]-2)<.001);
    assert(fabs(q->from[2]-q->to[2])<.001 && fabs(fabs(q->from[0])-.75)<.001);
    coordinate(pose+16,1.50);answer(0,EMF_PATH_FOUND,0);assert(!orders);

    /* A blocked near end can require reaching across the mattress. */
    r=wake_at(.35,-.70,false);observe(r,10000);assert(probe_count==1);
    assert(fabs(probes[0].query.to[0]+2)<.001);
    answer(0,EMF_PATH_NO_PATH,0);observe(r,11000);assert(probe_count==2);
    assert(fabs(probes[1].query.to[0]-2)<.001);
    answer(1,EMF_PATH_FOUND,0);assert(orders==1 && !last_altar);
}
static void limited_retries(void){
    for(int failed=0;failed<2;failed++){
        Resident*r=unwitnessed_wake();
        if(failed){walker[0]=9;observe(r,2100);putf(pad+4+40*4+12,12);}
        unsigned directions=0;
        for(unsigned i=0;i<4;i++){
            observe(r,10000+1000*i);
            assert(probe_count==i+1 && !orders && !altar_reads);
            const float*to=probes[i].query.to;
            directions|=to[0]>1?1:to[0]<-1?2:to[2]>1?4:to[2]<-1?8:0;
            answer(i,EMF_PATH_NO_PATH,0);
            observe(r,10999+1000*i);assert(probe_count==i+1 && !altar_reads);
        }
        assert(directions==15);
        if(failed){
            observe(r,14000);unsigned first=altar_reads;assert(first>0);
            observe(r,15999);assert(altar_reads==first);
            observe(r,16000);assert(altar_reads>first);
        }
        for(ULONGLONG t=17000;t<=100000;t+=150)observe(r,t);
        assert(!orders && probe_count==4);
        if(!failed)assert(!altar_reads);
        unsigned previous=altar_reads;
        putf(pad+4+40*4+12,2); /* Even a newly available pad is too late. */
        observe(r,110000);observe(r,160000);
        assert(altar_reads==previous && !orders && probe_count==4);
    }
}
static EmfGameBuild build={.size=sizeof build,.number=1326332,.known=1,.sha256=SOF_1326332_SHA256};
static bool game_build(EmfGameBuild*out){assert(out->size==sizeof *out);*out=build;return true;}
static uint8_t server_kind(EmfWorld*w){(void)w;return EMF_WORLD_SERVER;}
static unsigned char daytime[0x50];
static void* singleton(EmfWorld*w,const char*n){(void)w;assert(!strcmp(n,"g38_daytime::Daytime"));return daytime;}
static void enumerate(EmfWorld*w,EmfEntityCallback cb,void*u){(void)w;(void)cb;(void)u;}
static unsigned registrations;
static bool watch_event(uint8_t kind,const char*name,uint32_t size,EmfWorldEventCallback cb,void*u){
    assert(kind==EMF_WORLD_SERVER&&!strcmp(name,"InteractionAcceptedEvent")&&size==24&&cb==interaction&&!u);
    registrations++;return true;
}
static void watch_load(EmfSaveCallback cb,void*u){assert(cb==loaded&&!u);registrations++;}
static void watch_tick(EmfWorldCallback cb,void*u){assert(cb==tick&&!u);registrations++;}
static void test_load(EmfApi*mock){
    mock->version=EMF_API_VERSION;mock->size=sizeof *mock;mock->world_kind=server_kind;
    mock->singleton=singleton;mock->for_each_entity=enumerate;
    mock->on_load=watch_load;mock->on_tick=watch_tick;mock->on_event=watch_event;
    assert(!emf_mod_load(mock));mock->game_build=game_build;
    mock->path_find=NULL;assert(!emf_mod_load(mock));mock->path_find=floor_probe;
    build.server=1;assert(!emf_mod_load(mock));build.server=0;
    build.number=1317040;assert(!emf_mod_load(mock));
    assert(!registrations&&!api);
    memcpy(build.sha256,SOF_1317040_SHA256,sizeof build.sha256);
    assert(emf_mod_load(mock)&&registrations==3);
    build.number=1326332;memcpy(build.sha256,SOF_1326332_SHA256,sizeof build.sha256);
    assert(emf_mod_load(mock)&&registrations==6&&api==mock);
    puts("Bed recovery accepted both supported clients and registered nothing for incompatible builds or missing APIs.");
}
int main(void){
    static EmfApi mock;mock.get_component=get;mock.get_template_component=get_template;mock.server_world=world;
    mock.server_session=session_id;mock.log=logger;mock.villager_moving=move_id;mock.teleport=teleport;
    test_load(&mock);session=77;allowed=true;
    assert(log_calls==2);log_calls=0;
    Resident*first=add_slot();
    assert(first);
    for(unsigned i=1;i<100;i++)assert(add_slot());
    assert(resident_count==100 && residents[0]==first);
    put32(tpl,1234567u);discover(10,world());discover(10,world());
    assert(first->entity==10 && first->npc==1234567u && !residents[1]->entity);
    /* Daytime state churn, including a discovery tick. Exercise the real tick
       without sleeping for the 150 ms interval between samples. */
    int64_t afternoon=15LL*3600000000000LL;
    memcpy(daytime+0x48,&afternoon,8);
    put32(claimed,first->npc);put32(common+72,20);putf(common+80,21);putf(common+84,7);
    for(unsigned i=0;i<2000;i++){
        dyn[0]=(unsigned char)(3+i%5);next_sample=0;tick(world(),NULL);
        assert(first->seen && first->prev.state==dyn[0] && !orders);
    }
    const uint32_t ids[]={1731045065u,4192796482u,3865858997u,974506154u,2797365275u,2242206866u,1234567u};
    for(unsigned i=0;i<sizeof ids/sizeof ids[0];i++){
        
        Resident*r=residents[0];*r=(Resident){.entity=10,.npc=ids[i],.session=77};
        put32(tpl,r->npc);put32(claimed,r->npc);put32(common+72,20);put32(common+64,20);
        putf(common+80,21);putf(common+84,7);putf(tpl+92,10);
        orders=0;last_order=next_probe=0;pad[0]=2;altar_count=1;altars[0]=30;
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
    morning_trials();mattress_edge();limited_retries();
    puts("Passed mattress edge, sideways aisle, failed landing follow-up and two-transport limit.");
    puts("Passed extended building cursor hold, post-build grace period, expired path reply and independent exit.");
    puts("Passed unobserved bedside exits, asynchronous safety checks, shared budgets and bounded morning retries.");
#ifdef LV_BED_RECOVERY_TRACE
    assert(log_calls>=2000);
#else
    assert(log_calls==0);
    puts("Passed 2,000 daytime transitions and all recovery scenarios without logging on the simulation thread.");
#endif
    puts("Passed conversation wake with pending finish, bedside rescue, natural exit, wrong floor and resumed reservation.");
    puts("Passed unrestricted discovery, stable tracking beyond 64 slots and seven resident lifecycles, morning release, range, non-base rejection, arrival, later walking, stale result and single rescue.");
}






