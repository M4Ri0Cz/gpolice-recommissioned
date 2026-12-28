/* File/lifecycle tests and playback orchestration through the real host call
 * adapter. Tiny guest callees verify dispatch without assets or user saves. */
#include "demo_film.h"
#include "host.h"
#include "win32hle.h"
#include "demo_tools.h"
#include "demo_bar.h"
#include "camera_tools.h"
#include <assert.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
enum { HEADER=256, RECORD=288, POLL=0x401000, ACTION=0x401010, ANIMATION=0x402038, ANIMATION_STATE=0x510300 };
static int direction,paused,playback,bar_owns;
static unsigned polls,actions,simulations,phase,bar_resets,camera_inputs;
static unsigned scan_marks,scan_events;
static unsigned animations,verify_animation,dispatch_count;
static char dispatch_order[64];
static uint32_t expected_scan_node,expected_action_target,expected_target_flags;
static unsigned expected_visibility,capture_queries;
static unsigned shadow_animation_queries, explicit_phase, effect_calls;
static uint32_t fixture_shape_slot=0x510700;
static void lookup_shape_id(void){assert(g_eax==fixture_shape_slot);g_eax=5421;g_esp+=4;}
static void lookup_shape_slot(void){assert(g_eax==5421);g_eax=fixture_shape_slot;g_esp+=4;}
static void effect_guest(void){
    assert(MEM32(g_eax)==100 && MEM32(g_edx)==200 && g_ebx==0x10300000 && g_ecx==1);
    assert(MEM32(g_esp+4)==32767 && MEM32(0x509e90)==19 && MEM8(0x509ea0)==1);
    assert(MEM32(0x50b034)==77);
    ++effect_calls;g_esp+=8;
}
static void linked_guest(void){
    assert(MEM32(g_eax)==100 && g_edx==fixture_shape_slot && g_ebx==0x640);
    assert(MEM32(g_ecx+24)==16 && MEM32(0x53613c)==0x11110000);
    assert(MEM32(0x509e90)==23);
    ++effect_calls;g_esp+=4;
}
uint8_t gp_native_shadow_animation_visibility(uint32_t flags,uint8_t current){
    assert(flags>=0x100&&flags<=0x102);++shadow_animation_queries;
    return (uint8_t)(current|((flags&1)?0:1));
}
static const unsigned view_words[]={0x53116c,0x53117c,0x531150,0x509444,0x509458,0x531240,0x531224,0x531228,0x50944c};
static uint8_t keys[256],camera_keys[256];
static struct gp_input_sample camera_sample;
static struct {uint32_t mask,time,angles,ammo,rule,visual_random,pause_flag;int direction;unsigned timer;uint8_t camera[30];} calls[16];
static unsigned slide_timer,paused_simulations;
static void fill_camera(uint8_t out[30],unsigned start){for(unsigned i=0;i<30;++i)out[i]=(uint8_t)(start+i);}
static void dispatched(char event){assert(dispatch_count<sizeof dispatch_order);dispatch_order[dispatch_count++]=event;}
void gp_input_snapshot(uint8_t out[256],unsigned *b,int *f,unsigned *g){
    assert(*b==0);memcpy(out,keys,256);*f=1;*g=1;
}
void gp_controls_strafe_menu(void){direction=0;}
unsigned gp_controls_strafe_record_timer(void){return slide_timer;}
void gp_controls_strafe_replay_timer(unsigned timer){slide_timer=timer;direction=0;}
int gp_controls_strafe_record_direction(void){return direction;}
void gp_controls_strafe_replay_direction(int d){direction=d;}
void gp_camera_tools_film_lens(unsigned mm){(void)mm;assert(0);}
int gp_camera_tools_timestopped(void){return paused;}
void gp_camera_tools_playback_paused(int value){paused=!!value;}
void gp_camera_tools_playback(int value){playback=!!value;paused=0;}
void gp_demo_bar_reset(void){++bar_resets;}
/* The attract diagnostic log is observation-only and off in these fixtures. */
void gp_attract_log_buffer(uint32_t b){(void)b;}
void gp_attract_log_record(void){}
void gp_attract_log_step(void){}
void gp_attract_log_frame(void){}
int gp_demo_bar_input(const uint8_t k[256],const struct gp_input_sample *s,int f,unsigned g){
    (void)k;(void)s;(void)f;(void)g;return bar_owns;
}
int gp_camera_tools_input(uint32_t *mask,const uint8_t k[256],const struct gp_input_sample *s,int f,unsigned g){
    (void)f;(void)g;assert(!*mask);memcpy(camera_keys,k,256);camera_sample=*s;++camera_inputs;return 1;
}
static void poll_guest(void){
    ++polls;assert(!phase);MEM8(0x509ea0)=1;assert(!gp_demo_tools_input(g_eax));
    memset(hle_ptr(0x53b8bc),0xee,30);MEM32(0x50b034)=0xd00d; /* Independent spectator rendering. */
    memset(hle_ptr(0x509464),0xef,12);MEM32(0x531184)=5;
    for(unsigned i=0;i<9;++i)MEM32(view_words[i])=0x5000+i;
    struct gp_input_sample sample={0};gp_demo_tools_live_input(g_eax,keys,&sample,1,1);g_esp+=4;
}
static void action_guest(void){
    assert(!phase&&actions<16);phase=1;
    dispatched('A');
    calls[actions].mask=g_eax;calls[actions].time=MEM32(0x509e90);
    calls[actions].angles=MEM32(0x5095b4);calls[actions].ammo=MEM32(0x531278);
    calls[actions].rule=MEM32(0x531a10);calls[actions].direction=direction;
    calls[actions].pause_flag=MEM32(0x532494);calls[actions].timer=slide_timer;
    calls[actions].visual_random=MEM32(0x50b034);memcpy(calls[actions].camera,hle_ptr(0x53b8bc),30);
    assert(MEM32(0x51dc18)==expected_action_target);
    if(expected_action_target)assert(MEM32(expected_action_target+8)==expected_target_flags);
    if(expected_visibility){
        for(unsigned i=0;i<3;++i){
            uint8_t result=gp_demo_tools_visibility(0xa0,i);
            if(expected_visibility==1)assert(result==(0xa0|((5u>>i)&1)));
        }
    }
    if(gp_demo_tools_version()==2){
        unsigned i=MEM32(0x509e90)/16-1;uint8_t expected[30];fill_camera(expected,0x40+i);
        if(verify_animation){
            assert(MEM32(ANIMATION_STATE)==(i==0?0:i==1?16:560));
            assert(MEM8(0x509ea0)==(explicit_phase ? !(i&1) : (i&1)));
        }
        assert(!memcmp(calls[actions].camera,expected,30)&&calls[actions].visual_random==0x13570000+i);
        assert(MEM32(0x531184)==3);
        for(unsigned j=0;j<9;++j)assert(MEM32(view_words[j])==0x100+j+i*16);
        for(unsigned j=0;j<12;++j)assert(MEM8(0x509464+j)==0x80+i+j);
        assert(MEM32(0x50b030)==11); /* Gameplay randomness is checked, never forced to fixture value. */
        MEM32(0x50b034)=MEM32(0x50b034)*12345+1;
    }
    for(unsigned i=0;i<9;++i)MEM32(view_words[i])=0xdead;
    MEM32(0x531184)=7;
    ++actions;g_eax=0xdeadbeef;g_esp+=4;
}
static void simulation_guest(void){
    assert(phase==1&&g_eax==MEM32(0x509e90));
    if(gp_demo_tools_version()==2){
        assert(!memcmp(calls[actions-1].camera,hle_ptr(0x53b8bc),30));
        assert(MEM32(0x531184)==((MEM32(0x509e90)/16-1)%2?1:2));
        for(unsigned j=0;j<9;++j)assert(MEM32(view_words[j])==0x200+j+(MEM32(0x509e90)/16-1)*16);
    }
    dispatched('S');phase=0;++simulations;paused_simulations+=MEM32(0x532494);g_esp+=4;
}
static void animation_guest(void){
    assert(!phase&&verify_animation&&g_eax==MEM32(0x509e90));
    unsigned i=g_eax/16-1;assert(i<3);
    assert(MEM8(0x509ea0)==(explicit_phase ? (i&1) : !(i&1)));uint8_t camera[30];fill_camera(camera,0x40+i);
    assert(!memcmp(hle_ptr(0x53b8bc),camera,30)&&MEM32(0x50b034)==0x13570000+i);
    assert(MEM32(0x531184)==3&&MEM32(0x50b030)==11);
    for(unsigned j=0;j<9;++j)assert(MEM32(view_words[j])==0x100+j+i*16);
    unsigned before=shadow_animation_queries;
    for(unsigned j=0;j<3;++j)assert(gp_demo_tools_animation_visibility(0,0xa0,51+j)==(0xa0|((5u>>j)&1)));
    assert(shadow_animation_queries==before); /* Replay never consults live shadows. */
    MEM32(ANIMATION_STATE)=MEM32(ANIMATION_STATE)*33+g_eax;
    for(unsigned j=0;j<9;++j)MEM32(view_words[j])=0xbeef;
    MEM32(0x531184)=7;
    dispatched('N');++animations;g_eax=0xdeadbeef;g_esp+=4;
}
static void scan_mark_guest(void){
    assert(!phase&&expected_scan_node&&g_eax==expected_scan_node);phase=2;++scan_marks;
    uint8_t camera[30];fill_camera(camera,0x41);assert(!memcmp(hle_ptr(0x53b8bc),camera,30));
    assert(MEM32(0x50b034)==0x13570001&&MEM32(0x50b030)==11);
    MEM8(g_eax+8)|=2;g_eax=0xdeadbeef;g_esp+=4;
}
static void scan_event_guest(void){
    uint32_t object=MEM32(expected_scan_node+0xc),record=MEM32(object+0x68);
    assert(phase==2&&g_eax==record&&g_edx==32&&MEM8(expected_scan_node+8)&2);
    phase=0;++scan_events;MEM8(record+8)|=1;g_eax=0xdeadbeef;g_edx=0xbadf00d;g_esp+=4;
}
const recomp_dispatch_entry_t recomp_dispatch_table[]={
    {POLL,poll_guest},{ACTION,action_guest},{ANIMATION,animation_guest},{0x405a5c,linked_guest},{0x405f78,effect_guest},{0x464238,scan_event_guest},{0x46daf8,scan_mark_guest},{0x471450,lookup_shape_id},{0x4714b4,lookup_shape_slot},{0x47a7dc,simulation_guest}
};
const uint32_t recomp_dispatch_count=10;
static uint32_t rd32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t rd64(const uint8_t *p){return rd32(p)|(uint64_t)rd32(p+4)<<32;}
static void wr32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(n>>(8*i));}
static void wr64(uint8_t *p,uint64_t n){wr32(p,(uint32_t)n);wr32(p+4,(uint32_t)(n>>32));}
static void join(char *out,size_t size,const char *base,const char *name){
    assert(strlen(base)+strlen(name)+2<size);strcpy(out,base);strcat(out,"/");strcat(out,name);
}
static void seed(void){
    paused=playback=bar_owns=direction=0;polls=actions=simulations=phase=0;
    effect_calls=explicit_phase=animations=verify_animation=dispatch_count=0;memset(dispatch_order,0,sizeof dispatch_order);MEM32(ANIMATION_STATE)=0;
    scan_marks=scan_events=expected_visibility=capture_queries=0;expected_scan_node=expected_action_target=expected_target_flags=0;
    slide_timer=3;paused_simulations=0;MEM32(0x532464)=0;MEM32(0x536214)=0x536218;
    memset(keys,0,sizeof keys);memset(calls,0,sizeof calls);
    MEM32(0x532494)=MEM32(0x531940)=MEM32(0x509e60)=MEM32(0x509e64)=MEM32(0x531a1c)=0;
    MEM32(0x5324b4)=MEM32(0x509e90)=MEM32(0x531180)=0;
    MEM32(0x531314)=0x510000;MEM8(0x509e88)=1;MEM8(0x50506f)=2;MEM8(0x504fdd)=1;
    MEM32(0x531938)=640;MEM32(0x53193c)=480;MEM32(0x5324b8)=0xe0;
    MEM32(0x5324a0)=POLL;MEM32(0x5324a4)=ACTION;MEM32(0x5324ac)=1;MEM32(0x531184)=2;
    MEM32(0x531a0c)=7;MEM32(0x531a10)=3;MEM32(0x5319f8)=0;MEM32(0x531a14)=4;MEM32(0x5052b0)=5;
    MEM32(0x50b030)=11;MEM32(0x50b034)=17;MEM32(0x5095b4)=0;
    memset(hle_ptr(0x53b8bc),0,30);
    memset(hle_ptr(0x509464),0x30,12);
    MEM32(0x51dc14)=MEM32(0x51dc18)=0;
    for(unsigned i=0;i<17;++i)MEM32(0x531274+i*4)=10+i;
}
static void session(char root[64]){strcpy(root,"/tmp/gp-demo-test-XXXXXX");assert(mkdtemp(root));seed();gp_demo_tools_init(root);}
static void cleanup(const char *root){
    gp_demo_tools_frontend();gp_demo_tools_shutdown();
    char dir[4096],file[4096];join(dir,sizeof dir,root,"demos");DIR *d=opendir(dir);assert(d);struct dirent *e;
    while((e=readdir(d)))if(strcmp(e->d_name,".")&&strcmp(e->d_name,"..")){
        join(file,sizeof file,dir,e->d_name);assert(!unlink(file));
    }
    closedir(d);assert(!rmdir(dir));assert(!rmdir(root));
}
static void step(uint32_t time,uint32_t mask,unsigned angle,int strafe,unsigned ammo){
    MEM32(0x509e90)=time;MEM16(0x5095b4)=(uint16_t)angle;MEM16(0x5095b6)=(uint16_t)-123;
    direction=strafe;MEM32(0x531278)=ammo;fill_camera(hle_ptr(0x53b8bc),time);gp_demo_tools_capture();
    for(unsigned i=0;i<capture_queries;++i)assert(gp_demo_tools_visibility((uint8_t)(0xa0|(i&1)),i%GP_DEMO_VISIBILITY_SITES)==(0xa0|(i&1)));
    memset(hle_ptr(0x53b8bc),0xdd,30);gp_demo_tools_simulation_begin();gp_demo_tools_record_write(time,mask);
}
static void recording_path(char out[4096],const char *root,unsigned index){
    char dir[4096];join(dir,sizeof dir,root,"demos");join(out,4096,dir,gp_demo_tools_name(index));
}
static uint8_t *load(const char *file,size_t *size){
    struct stat s;assert(!stat(file,&s));assert(s.st_size>0);*size=(size_t)s.st_size;
    uint8_t *data=malloc(*size);assert(data);FILE *f=fopen(file,"rb");assert(f);
    assert(fread(data,1,*size,f)==*size);assert(!fclose(f));return data;
}
static void save(const char *file,const uint8_t *data,size_t size){
    FILE *f=fopen(file,"wb");assert(f);assert(fwrite(data,1,size,f)==size);assert(!fclose(f));
}
static uint32_t install_scan_node(uint32_t base,uint32_t id){
    memset(hle_ptr(base),0,0x120);MEM32(base+0xc)=base+0x40;
    if(id!=UINT32_MAX){MEM32(base+0x40+0x68)=base+0x100;MEM32(base+0x104)=id;}
    return base;
}
static void assert_flight_unchanged(void){
    assert(MEM32(0x532494)==0&&MEM32(0x531940)==0);
    assert(MEM32(0x531a0c)==7&&MEM32(0x531a10)==3&&MEM32(0x5319f8)==0);
    assert(MEM8(0x509e88)==1&&MEM8(0x50506f)==2);
    assert(!MEM32(0x509e60)&&!MEM32(0x531a1c));
}
static int sign_shows(const char *text){
    const char *sign=gp_demo_tools_sign(hle_ticks_ms()+1000);return sign&&!strncmp(sign,text,strlen(text));
}
/* The flight sign follows starts and stops, lasts 2.5 s and needs no frame in between. */
static void test_recording_sign(void){
    char root[64];session(root);assert(!gp_demo_tools_sign(hle_ticks_ms()));
    assert(!gp_demo_tools_record_start()&&sign_shows("Wait for this mission"));
    gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start()&&sign_shows("Recording"));
    assert(!strcmp(gp_demo_tools_sign(hle_ticks_ms()),"Recording"));
    assert(!gp_demo_tools_sign(hle_ticks_ms()+GP_DEMO_SIGN_MS)&&gp_demo_tools_mode()==1);
    assert(!gp_demo_tools_sign(hle_ticks_ms())); /* Over once, even if the clock wraps back. */
    step(1516,0,2,0,10);gp_demo_tools_stop();assert(sign_shows("Saved recording - 1.5 seconds"));
    assert(!gp_demo_tools_sign(hle_ticks_ms()+GP_DEMO_SIGN_MS));
    assert(gp_demo_tools_record_start());gp_demo_tools_stop();assert(sign_shows("Recording stopped - nothing"));
    assert(gp_demo_tools_record_start());step(1532,0,3,0,10);gp_demo_tools_stop();assert(sign_shows("Saved"));
    assert(gp_demo_tools_play_start(0)&&!gp_demo_tools_sign(hle_ticks_ms())); /* Playback stays clean. */
    cleanup(root);
    session(root);gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start());
    step(32,0,2,0,10);gp_demo_tools_mission_end();assert(sign_shows("Saved recording"));
    gp_demo_tools_sign(hle_ticks_ms()+GP_DEMO_SIGN_MS);gp_demo_tools_mission_end();
    assert(!gp_demo_tools_sign(hle_ticks_ms()));cleanup(root); /* Nothing running, so no sign. */
}
static void test_recording_lifecycle(void){
    char root[64];session(root);assert(!gp_demo_tools_record_start());gp_demo_tools_restart();
    assert(!gp_demo_tools_record_start());step(16,0x10,1234,-1,19);step(32,0x100,4321,1,18);
    assert(!gp_demo_tools_count());assert(gp_demo_tools_record_start());assert_flight_unchanged();
    assert(gp_demo_tools_mode()==1);assert(!gp_demo_tools_record_start());
    step(48,0x2810,5555,-1,17);step(64,0x100,6666,1,16);gp_demo_tools_stop();
    assert(!gp_demo_tools_mode()&&gp_demo_tools_count()==1&&gp_demo_tools_mission(0)==2);assert_flight_unchanged();
    char file[4096],first[96];strcpy(first,gp_demo_tools_name(0));recording_path(file,root,0);
    size_t size;uint8_t *data=load(file,&size);
    assert(size==HEADER+4*RECORD&&!memcmp(data,"GPNDEMO2",8)&&rd32(data+8)==2);
    assert(rd64(data+32)==4&&rd64(data+40)==2&&rd64(data+48)==32&&rd64(data+56)==64);
    assert(rd32(data+HEADER+2*RECORD+4)==0x2010); /* Pause input never enters replay. */
    assert(rd32(data+HEADER+2*RECORD+44)==17);
    uint8_t expected_camera[30];fill_camera(expected_camera,48);
    assert(!memcmp(data+HEADER+2*RECORD+128,expected_camera,30));free(data);
    assert(gp_demo_tools_record_start());step(80,0x10,7777,0,15);gp_demo_tools_mission_end();
    assert(!gp_demo_tools_mode()&&gp_demo_tools_count()==2);assert_flight_unchanged();
    assert(strcmp(first,gp_demo_tools_name(0)));recording_path(file,root,0);data=load(file,&size);
    assert(rd64(data+32)==5&&rd64(data+40)==4&&rd64(data+48)==64&&rd64(data+56)==80);free(data);
    assert(!gp_demo_tools_record_start()); /* Mission end cannot leave a stale journal. */
    gp_demo_tools_restart();step(16,0,10,0,10);assert(gp_demo_tools_record_start());gp_demo_tools_stop();
    assert(gp_demo_tools_count()==2); /* No new steps means no empty published clip. */
    gp_demo_tools_restart();step(16,0,10,0,10);
    gp_demo_tools_hotkeys(keys,1,8);keys[0x13]=0x80;gp_demo_tools_hotkeys(keys,1,8);
    assert(gp_demo_tools_mode()==1);gp_demo_tools_hotkeys(keys,1,8);assert(gp_demo_tools_mode()==1);
    step(32,0,20,0,9);keys[0x13]=0;gp_demo_tools_hotkeys(keys,1,8);keys[0x13]=0x80;gp_demo_tools_hotkeys(keys,1,8);
    assert(!gp_demo_tools_mode()&&gp_demo_tools_count()==3);assert_flight_unchanged();cleanup(root);
}
static void test_streaming_size_and_clock_wrap(void){
    char root[64],file[4096];session(root);gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start());
    for(unsigned i=2;i<=131075;++i)step(i*16,0,i,0,10);
    gp_demo_tools_mission_end();assert(gp_demo_tools_count()==1);recording_path(file,root,0);
    size_t size;uint8_t *data=load(file,&size);
    assert(rd64(data+32)==131075&&rd64(data+56)>80000&&size==HEADER+131075u*RECORD);free(data);
    gp_demo_tools_restart();step(0xfffffff0u,0,1,0,10);assert(gp_demo_tools_record_start());step(0x10,0,2,0,10);
    gp_demo_tools_stop();recording_path(file,root,0);data=load(file,&size);
    assert(rd64(data+48)==UINT64_C(4294967280)&&rd64(data+56)==UINT64_C(4294967312));
    assert(rd64(data+HEADER+RECORD+32)==UINT64_C(4294967312));free(data);cleanup(root);
}
static void test_scan_recording(void){
    char root[64],file[4096];session(root);gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start());
    uint32_t node=install_scan_node(0x510500,321),traffic=install_scan_node(0x510900,UINT32_MAX);
    MEM32(0x51dc14)=MEM32(0x51dc18)=node;MEM32(node)=traffic;MEM32(node+8)=3;
    fill_camera(hle_ptr(0x53b8bc),0x80);gp_demo_tools_scan_begin(node+0x100,32);
    MEM32(0x50b034)=123;MEM8(node+0x108)|=1;memset(hle_ptr(0x53b8bc),0xdd,30);
    gp_demo_tools_scan_end();gp_demo_tools_scan_end(); /* A completed event cannot be emitted twice. */
    gp_demo_tools_scan_begin(0,32);gp_demo_tools_scan_end();step(48,0,2,0,9);
    MEM32(0x51dc18)=traffic;MEM32(traffic+8)=5;step(64,0,3,0,8);gp_demo_tools_stop();
    recording_path(file,root,0);size_t size;uint8_t *data=load(file,&size);
    assert(size==HEADER+4*RECORD&&rd64(data+32)==4&&rd64(data+56)==64);
    const uint8_t *event=data+HEADER+RECORD;assert(rd32(event)==32&&rd32(event+28)==1&&rd32(event+160)==321);
    assert(rd32(event+164)==321&&rd32(event+168)==3&&rd32(event+20)==17);
    uint8_t camera[30];fill_camera(camera,0x80);assert(!memcmp(event+128,camera,30));
    assert(rd32(event+RECORD+28)==0&&rd32(event+RECORD+164)==321&&rd32(event+RECORD+168)==3);
    assert(rd32(event+2*RECORD+164)==0x80000001&&rd32(event+2*RECORD+168)==5);free(data);cleanup(root);
}
static void test_animation_recording(void){
    char root[64],file[4096];session(root);gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start());
    for(unsigned event=0;event<2;++event){
        unsigned time=24+event*8;fill_camera(hle_ptr(0x53b8bc),0x90+event);MEM32(0x50b034)=0xabc0+event;
        MEM8(0x509ea0)=(uint8_t)(event&1);gp_demo_tools_animation_begin(time);
        for(unsigned i=0;i<3;++i)assert(gp_demo_tools_animation_visibility(0x100+i,0xa0,51+i)==(0xa0|((5u>>i)&1)));
        memset(hle_ptr(0x53b8bc),0xdd,30);MEM32(0x50b034)=0xbad;
        gp_demo_tools_animation_end();gp_demo_tools_animation_end(); /* One completed draw produces one event. */
        paused=1;gp_demo_tools_animation_begin(time);gp_demo_tools_animation_end();paused=0; /* Stopped clock: no change. */
    }
    gp_demo_tools_mission_end();assert(!gp_demo_tools_mode()&&gp_demo_tools_count()==1);assert_flight_unchanged();
    recording_path(file,root,0);size_t size;uint8_t *data=load(file,&size);
    assert(size==HEADER+5*RECORD&&rd32(data+28)==7&&rd64(data+32)==5);
    assert(rd64(data+40)==1&&rd64(data+48)==16&&rd64(data+56)==32);
    for(unsigned i=0;i<2;++i){
        const uint8_t *queries=data+HEADER+(1+i*2)*RECORD,*event=queries+RECORD;
        assert(rd32(queries+28)==2&&rd32(queries+12)==3&&rd32(queries)==24+i*8);
        for(unsigned j=0;j<3;++j)assert(queries[40+j]==((51+j)<<1|((5u>>j)&1)));
        assert(rd32(event+28)==3&&rd32(event)==24+i*8&&rd64(event+32)==24+i*8&&!rd32(event+4));
        assert(event[264]==i && rd32(event+20)==0xabc0+i);uint8_t camera[30];fill_camera(camera,0x90+i);assert(!memcmp(event+128,camera,30));
    }
    free(data);cleanup(root);
}
/* One runner frame: poll, pause key or pause menu, action callback, simulation. */
static void runner_frame(uint32_t time,uint32_t mask,uint32_t flag){
    MEM32(0x509e90)=time;gp_demo_tools_capture();MEM32(0x532494)=flag;
    gp_demo_tools_simulation_begin();gp_demo_tools_record_write(time,mask);
}
static void tick(uint32_t time){
    gp_demo_tools_animation_begin(time);gp_demo_tools_animation_end();
}
struct row {uint32_t type,time,mask,paused,timer;};
static void check_clip(const char *root,const struct row *rows,unsigned n,uint64_t first){
    char file[4096];size_t size;recording_path(file,root,0);uint8_t *data=load(file,&size);
    assert(rd32(data+28)==7&&rd64(data+32)==n&&rd64(data+40)==first&&size==HEADER+n*RECORD);
    for(unsigned i=0;i<n;++i){
        const uint8_t *p=data+HEADER+i*RECORD;
        assert(rd32(p+28)==rows[i].type&&rd32(p)==rows[i].time&&rd32(p+4)==rows[i].mask&&p[265]==rows[i].paused&&p[266]==rows[i].timer);
    }
    free(data);
}
static void test_pause_recording(void){
    char root[64];session(root);gp_demo_tools_restart();
    step(16,0x10,1,0,10);assert(gp_demo_tools_record_start());
    runner_frame(32,0x810,1);                                  /* Enters the pause in this very step. */
    tick(32);                                                  /* The original tick does nothing while paused. */
    for(unsigned i=0;i<500;++i)runner_frame(32,0x10,1);        /* A long pause adds nothing. */
    runner_frame(35,0x10,1);runner_frame(35,0x10,1);           /* The clock froze after one more step. */
    runner_frame(35,0x100,1);runner_frame(35,0x100,1);         /* Input changed on the pause screen. */
    uint32_t cancelled=0x510a00,event=0x510a40;
    MEM32(0x536214)=cancelled;MEM32(cancelled)=event;MEM32(cancelled+0x14)=0;MEM32(cancelled+0x1c)=1;
    MEM32(event)=0x536218;MEM32(event+0x14)=0x510a80;MEM32(event+0x1c)=36;MEM32(event+0x24)=0x401020;
    runner_frame(35,0x100,1);                                  /* Not due before 36 ms. */
    MEM32(event+0x1c)=35;runner_frame(35,0x100,1);             /* Drawing queued an event that is due now. */
    MEM32(event+0x24)=0;runner_frame(35,0x100,1);              /* The original loop stops at an empty event. */
    MEM32(0x536214)=0x536218;
    uint32_t origin=0x510b00;MEM32(0x50b034)=99;
    assert(gp_demo_tools_effect_begin(origin,origin+12,0x10300000,1,7));gp_demo_tools_effect_end();
    uint32_t node=install_scan_node(0x510500,321);MEM32(0x51dc14)=node;
    gp_demo_tools_scan_begin(node+0x100,35);gp_demo_tools_scan_end();
    slide_timer=255;MEM8(0x53b8bc)=0x11;
    MEM32(0x509e90)=35;gp_demo_tools_capture();MEM32(0x532494)=0;
    MEM8(0x53b8bc)=0x22;                                       /* The pause menu ran after the capture. */
    gp_demo_tools_simulation_begin();gp_demo_tools_record_write(35,0x900);
    slide_timer=0;tick(38);runner_frame(48,0,0);
    gp_demo_tools_stop();assert(gp_demo_tools_count()==1);
    const struct row rows[]={{0,16,0x10,0,3},{0,32,0x10,1,3},{0,35,0x10,1,3},{0,35,0x100,1,3},{0,35,0x100,1,3},
        {4,35,0,0,0},{1,35,0,1,3},{0,35,0x100,0,255},{3,38,0,0,0},{0,48,0,0,0}};
    check_clip(root,rows,10,1);
    char file[4096];size_t size;recording_path(file,root,0);uint8_t *data=load(file,&size);
    assert(data[HEADER+7*RECORD+128]==0x22);free(data);        /* The resumed step holds what the simulation saw. */

    /* On the pause screen a recording starts and stops too. Alone it has no length. */
    runner_frame(64,0x800,1);assert(gp_demo_tools_record_start());
    runner_frame(64,0x40,1);gp_demo_tools_stop();
    assert(strstr(gp_demo_tools_status(),"nothing was recorded")&&gp_demo_tools_count()==1);
    assert(gp_demo_tools_record_start());runner_frame(64,0x800,0);runner_frame(80,0,0);gp_demo_tools_stop();
    assert(strstr(gp_demo_tools_status(),"Saved")&&gp_demo_tools_count()==2);cleanup(root);

    /* The mission-end menu holds the same flag. The recording ends before it. */
    session(root);gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start());step(32,0,1,0,10);
    MEM32(0x532464)=2;runner_frame(48,0,1);                    /* Set while that step was simulated. */
    runner_frame(64,0x10,1);tick(64);
    assert(gp_demo_tools_effect_begin(origin,origin+12,0x10300000,1,7));gp_demo_tools_effect_end();
    node=install_scan_node(0x510500,321);gp_demo_tools_scan_begin(node+0x100,64);gp_demo_tools_scan_end();
    gp_demo_tools_mission_end();const struct row ended[]={{0,16,0,0,3},{0,32,0,0,3}};check_clip(root,ended,2,1);cleanup(root);
}
/* A stopped clock skips the step and records nothing, as before layout 7. */
static void test_stopped_clock_recording(void){
    char root[64];session(root);gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start());tick(16);
    paused=1;for(unsigned i=0;i<50;++i){runner_frame(20,0x10,0);tick(20);}
    paused=0;slide_timer=255;runner_frame(20,0,0);tick(20);gp_demo_tools_stop();
    const struct row rows[]={{0,16,0,0,3},{3,16,0,0,3},{0,20,0,0,255},{3,20,0,0,255}};
    check_clip(root,rows,4,1);cleanup(root);
}
static void fixture_v2(uint8_t data[HEADER+3*RECORD]){
    memset(data,0,HEADER+3*RECORD);memcpy(data,"GPNDEMO2",8);wr32(data+8,2);
    wr32(data+12,1);wr32(data+16,1);wr32(data+20,640);wr32(data+24,480);
    wr32(data+28,5);
    wr64(data+32,3);wr64(data+40,1);wr64(data+48,16);wr64(data+56,48);wr32(data+64,3);wr32(data+80,2);
    for(unsigned i=0;i<3;++i){uint8_t *r=data+HEADER+i*RECORD;
        wr32(r,(i+1)*16);wr32(r+4,0x2810+i);wr32(r+8,(uint32_t)(100+i)|((uint32_t)(uint16_t)-123<<16));
        wr32(r+12,(uint32_t)((int)i-1));wr64(r+32,(i+1)*16);wr32(r+44,30+i);wr32(r+108,3+i);
        wr32(r+16,0x11112222);wr32(r+20,0x13570000+i);fill_camera(r+128,0x40+i);
        wr32(r+160,UINT32_MAX);wr32(r+164,UINT32_MAX);
        for(unsigned j=0;j<12;++j)r[172+j]=(uint8_t)(0x80+i+j);
        wr32(r+184,i%2?1:2);
        wr32(r+188,3);
        for(unsigned j=0;j<9;++j){wr32(r+192+j*4,0x100+j+i*16);wr32(r+228+j*4,0x200+j+i*16);}
    }
}
static void start_replay(void){
    assert(gp_demo_tools_play_start(0));assert(gp_demo_tools_mode()==2&&playback&&gp_demo_tools_play_buffer());
    assert(MEM32(0x531940)==10&&MEM32(0x531a0c)==1&&!MEM32(0x532494));
    assert(!gp_film_target()&&!gp_film_view());
    unsigned old_polls=polls;assert(gp_demo_tools_frame()&&polls==old_polls);
    gp_demo_tools_mission_end();assert(MEM32(0x531940)==10&&gp_demo_tools_mode()==2);
    gp_demo_tools_restart();MEM32(0x531940)=0;MEM32(0x509e64)=1;
}
static void end_replay(void){
    gp_demo_tools_stop();assert(MEM32(0x531940)==12&&MEM32(0x5324b4)==1);
    gp_demo_tools_mission_end();gp_demo_tools_play_end();assert(!gp_demo_tools_mode()&&!playback&&!gp_demo_tools_play_buffer());
    assert(MEM32(0x531a0c)==1);gp_demo_tools_frontend();assert(MEM32(0x531a0c)==7&&MEM8(0x50506f)==2);
}
static void test_streaming_playback_and_seek(void){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"fixture.gpd");
    uint8_t data[HEADER+3*RECORD];fixture_v2(data);save(file,data,sizeof data);gp_demo_tools_refresh();assert(gp_demo_tools_count()==1);
    MEM8(0x509e88)=2;assert(!gp_demo_tools_play_start(0));MEM8(0x509e88)=1;
    MEM8(0x504fdd)=2;assert(!gp_demo_tools_play_start(0));MEM8(0x504fdd)=1;
    MEM32(0x531938)=800;assert(!gp_demo_tools_play_start(0));MEM32(0x531938)=640;
    MEM32(0x531184)=4; /* A different current view is not a different aircraft. */
    start_replay();assert(gp_demo_tools_version()==2&&gp_demo_tools_duration_ms64()==32);
    gp_demo_tools_set_paused(1);assert(gp_demo_tools_frame());
    assert(actions==1&&simulations==1&&polls==1&&gp_demo_tools_position_ms64()==0);
    assert(MEM32(0x531184)==5&&MEM8(0x53b8bc)==0xee&&MEM8(0x509464)==0xef);
    for(unsigned i=0;i<9;++i)assert(MEM32(view_words[i])==0x5000+i);
    assert(calls[0].mask==0x10&&calls[0].time==16&&calls[0].ammo==30&&calls[0].rule==3&&calls[0].direction==-1);
    uint32_t clock=0;assert(gp_demo_tools_clock(&clock)&&clock==16);
    unsigned cpu=g_eax,sp=g_esp;assert(gp_demo_tools_frame());assert(actions==1&&polls==2&&g_eax==cpu&&g_esp==sp);
    gp_demo_tools_seek_ms64(16);assert(gp_demo_tools_frame());assert(actions==2&&gp_demo_tools_position_ms64()==16);
    assert(calls[1].mask==0x11&&calls[1].time==32&&calls[1].ammo==31&&calls[1].rule==4&&calls[1].direction==0);
    gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());assert(actions==3&&gp_demo_tools_position_ms64()==32&&gp_demo_tools_paused());
    gp_demo_tools_seek_ms64(0);assert(MEM32(0x531940)==2);gp_demo_tools_mission_end();assert(MEM32(0x531940)==2);
    paused=0; /* Actual mission teardown calls camera_end before the restart. */
    gp_demo_tools_restart();MEM32(0x531940)=0;assert(gp_demo_tools_paused());
    assert(gp_demo_tools_frame());assert(actions==4&&calls[3].time==16&&gp_demo_tools_position_ms64()==0&&gp_demo_tools_paused());
    end_replay();assert(!gp_demo_tools_clock(&clock)&&MEM32(0x531a10)==3&&MEM32(0x531278)==11);cleanup(root);
}
static void test_animation_playback_and_rewind(unsigned revision){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"animation.gpd");
    uint8_t base[HEADER+3*RECORD],data[HEADER+9*RECORD];fixture_v2(base);memset(data,0,sizeof data);memcpy(data,base,HEADER);
    wr32(data+28,revision);explicit_phase=(revision>=6);wr64(data+32,9);
    for(unsigned i=0;i<3;++i){
        uint8_t *action=data+HEADER+i*3*RECORD,*queries=action+RECORD,*animation=queries+RECORD;
        memcpy(action,base+HEADER+i*RECORD,RECORD);memcpy(animation,action,RECORD);wr32(animation+28,3);wr32(animation+4,0);action[264]=!(i&1);animation[264]=i&1;
        wr32(queries,(i+1)*16);wr64(queries+32,(i+1)*16);wr32(queries+12,3);wr32(queries+28,2);
        for(unsigned j=0;j<3;++j)queries[40+j]=(uint8_t)((51+j)<<1|((5u>>j)&1));
    }
    save(file,data,sizeof data);verify_animation=1;start_replay();gp_demo_tools_set_paused(1);
    unsigned cpu=g_eax,sp=g_esp;assert(gp_demo_tools_frame());
    assert(actions==1&&simulations==1&&animations==1&&dispatch_count==3&&!memcmp(dispatch_order,"ASN",3));
    assert(MEM32(ANIMATION_STATE)==16&&gp_demo_tools_position_ms64()==0&&g_eax==cpu&&g_esp==sp);
    assert(MEM32(0x531184)==5&&MEM8(0x53b8bc)==0xee&&MEM8(0x509464)==0xef);
    for(unsigned i=0;i<9;++i)assert(MEM32(view_words[i])==0x5000+i);
    unsigned previous_polls=polls;assert(gp_demo_tools_frame()&&gp_demo_tools_frame());
    assert(polls==previous_polls+2&&animations==1&&actions==1&&MEM32(ANIMATION_STATE)==16);
    gp_demo_tools_seek_ms64(16);assert(gp_demo_tools_frame());
    assert(actions==2&&simulations==2&&animations==2&&MEM32(ANIMATION_STATE)==560&&gp_demo_tools_paused());
    gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
    assert(actions==3&&simulations==3&&animations==3&&MEM32(ANIMATION_STATE)==18528&&gp_demo_tools_position_ms64()==32);
    assert(gp_demo_tools_paused()&&gp_demo_tools_frame()&&animations==3); /* A terminal animation is complete, not a repeated draw. */

    gp_demo_tools_seek_ms64(0);assert(MEM32(0x531940)==2&&gp_demo_tools_frame()&&animations==3);
    gp_demo_tools_mission_end();assert(MEM32(0x531940)==2);
    MEM32(ANIMATION_STATE)=0;paused=0; /* The original mission reload rebuilds animation-owned state. */
    gp_demo_tools_restart();MEM32(0x531940)=0;assert(gp_demo_tools_paused()&&gp_demo_tools_frame());
    assert(actions==4&&simulations==4&&animations==4&&MEM32(ANIMATION_STATE)==16);
    assert(gp_demo_tools_frame()&&animations==4); /* Paused render frames cannot rerun the rebuilt tick. */
    gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
    assert(actions==6&&simulations==6&&animations==6&&MEM32(ANIMATION_STATE)==18528&&dispatch_count==18);
    for(unsigned i=0;i<dispatch_count;++i)assert(dispatch_order[i]=="ASN"[i%3]);
    end_replay();cleanup(root);
}
/* Layout 7 repeats what a pause did to a step. Older layouts never held these bytes. */
static void test_pause_playback(void){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"pause.gpd");
    uint8_t data[HEADER+3*RECORD];
    for(unsigned revision=5;revision<=7;++revision){
        unsigned current=revision==7;seed();fixture_v2(data);wr32(data+28,revision);
        for(unsigned i=0;i<3;++i)memset(data+HEADER+i*RECORD+265,current?0:0xee,2);
        if(current){data[HEADER+RECORD+265]=1;data[HEADER+RECORD+266]=255;data[HEADER+2*RECORD+266]=19;}
        save(file,data,sizeof data);start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);
        assert(gp_demo_tools_frame()&&actions==3&&simulations==3);
        assert(strstr(gp_demo_tools_status(),"End of recording")&&!MEM32(0x532494));
        assert(!calls[0].pause_flag&&calls[1].pause_flag==current&&!calls[2].pause_flag&&paused_simulations==current);
        assert(calls[0].timer==(current?0u:3u)&&calls[1].timer==(current?255u:3u)&&calls[2].timer==(current?19u:3u));
        assert(calls[0].direction==-1&&calls[2].direction==1); /* The timer comes before the direction. */
        end_replay();
    }
    for(unsigned which=0;which<2;++which){
        seed();uint8_t bad[sizeof data];memcpy(bad,data,sizeof bad);bad[HEADER+RECORD+265+which]=which?20:2;save(file,bad,sizeof bad);
        start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame()&&gp_demo_tools_paused()&&actions==1);
        assert(strstr(gp_demo_tools_status(),"invalid record"));end_replay();
    }
    seed();wr32(data+28,8);save(file,data,sizeof data);gp_demo_tools_refresh(); /* A later layout is not guessed at. */
    assert(!gp_demo_tools_count()&&!gp_demo_tools_play_start(0));cleanup(root);
}
static void test_world_effect_playback(void){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");
    join(file,sizeof file,dir,"effects.gpd");
    uint8_t base[HEADER+3*RECORD],data[HEADER+5*RECORD]={0};fixture_v2(base);
    memcpy(data,base,HEADER+RECORD);memcpy(data+HEADER+3*RECORD,base+HEADER+RECORD,2*RECORD);
    wr32(data+28,6);wr64(data+32,5);
    uint8_t *burst=data+HEADER+RECORD,*linked=burst+RECORD;
    wr32(burst,16);wr64(burst+32,16);wr32(burst+28,4);burst[264]=1;
    wr32(burst+20,77);wr32(burst+40,100);wr32(burst+52,200);wr32(burst+64,0x10300000);
    wr32(burst+68,1);wr32(burst+72,32767);wr32(burst+76,19);
    memcpy(linked,burst,RECORD);wr32(linked+28,5);wr32(linked+64,0x640);wr32(linked+76,23);
    wr32(linked+104,16);wr32(linked+108,5421);wr32(linked+112,0x11110000);
    save(file,data,sizeof data);start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);
    assert(gp_demo_tools_frame() && effect_calls==2 && actions==3 && gp_demo_tools_paused());
    assert(MEM8(0x509ea0)==1 && MEM32(0x53613c)!=0x11110000);
    assert(!gp_demo_tools_effect_begin(0,0,0,0,0));
    assert(!gp_demo_tools_linked_effect_begin(0,0,0,0));
    end_replay();
    seed();uint32_t saved_slot=fixture_shape_slot;fixture_shape_slot=0;
    start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
    assert(gp_demo_tools_paused() && effect_calls==1 && strstr(gp_demo_tools_status(),"model is unavailable"));
    end_replay();fixture_shape_slot=saved_slot;
    seed();wr32(linked+108,1);save(file,data,sizeof data);
    start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
    assert(gp_demo_tools_paused() && effect_calls==1 && strstr(gp_demo_tools_status(),"invalid record"));
    end_replay();cleanup(root);
}
static void assert_failure_quiescent(void){
    unsigned previous_actions=actions;FILE *log=tmpfile();assert(log);assert(!fflush(stderr));
    int old=dup(fileno(stderr));assert(old>=0);assert(dup2(fileno(log),fileno(stderr))>=0);
    assert(gp_demo_tools_frame()&&gp_demo_tools_frame());assert(!fflush(stderr));
    assert(ftello(log)==0);assert(dup2(old,fileno(stderr))>=0);assert(!close(old));assert(!fclose(log));
    assert(actions==previous_actions&&gp_demo_tools_paused());
}
static void test_validation(void){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"fixture.gpd");
    uint8_t good[HEADER+3*RECORD],bad[sizeof good];fixture_v2(good);
    for(unsigned which=0;which<9;++which){
        memcpy(bad,good,sizeof bad);size_t size=sizeof bad;
        switch(which){case 0:bad[0]='X';break;case 1:wr32(bad+8,99);break;case 2:size=127;break;
            case 3:--size;break;case 4:wr64(bad+32,4);break;case 5:wr64(bad+40,3);break;
            case 6:wr64(bad+48,49);break;case 7:wr32(bad+12,35);break;case 8:wr32(bad+28,4);break;}
        save(file,bad,size);gp_demo_tools_refresh();assert(!gp_demo_tools_count());assert(!gp_demo_tools_play_start(0));
    }
    /* Invalid internal records are rejected as they stream into the runner. */
    for(unsigned which=0;which<9;++which){
        seed();memcpy(bad,good,sizeof bad);
        if(which==0)wr32(bad+HEADER+RECORD+12,2);
        if(which==1){wr32(bad+HEADER+RECORD,15);wr64(bad+HEADER+RECORD+32,15);}
        if(which==2){wr32(bad+HEADER+RECORD,49);wr64(bad+HEADER+RECORD+32,49);}
        if(which==3)wr32(bad+HEADER+RECORD,1); /* Raw OEM time must match the low 32 bits of elapsed time. */
        if(which==4)wr32(bad+HEADER+RECORD+28,4);
        if(which==5)wr32(bad+HEADER+RECORD+28,1); /* Scan events require a mission ID. */
        if(which==6)wr32(bad+HEADER+RECORD+164,0x80010000); /* Ordinal exceeds the bounded list. */
        if(which==8){wr32(bad+28,6);bad[HEADER+RECORD+264]=2;}
        if(which==7)wr64(bad+HEADER+RECORD+32,UINT64_C(4294967328)); /* Impossible extra wrap. */
        save(file,bad,sizeof bad);start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
        assert(gp_demo_tools_paused()&&actions==1);
        assert(strstr(gp_demo_tools_status(),which==1||which==2||which==7?"timestamps are invalid":"invalid record"));
        assert_failure_quiescent();end_replay();
    }
    seed();memcpy(bad,good,sizeof bad);wr32(bad+HEADER+2*RECORD+12,2);save(file,bad,sizeof bad);
    assert(!gp_demo_tools_play_start(0)&&strstr(gp_demo_tools_status(),"Invalid last"));cleanup(root);
}
static void test_scan_playback(void){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"fixture.gpd");
    uint8_t data[HEADER+3*RECORD];fixture_v2(data);
    uint8_t *event=data+HEADER+RECORD;wr32(event+28,1);wr32(event+160,321);wr32(event+164,321);wr32(event+168,3);
    wr32(event+RECORD+164,321);wr32(event+RECORD+168,0x103);save(file,data,sizeof data);
    uint32_t decoy=install_scan_node(0x510500,77),target=install_scan_node(0x510900,321);
    MEM32(0x51dc14)=decoy;MEM32(decoy)=target;MEM32(target+8)=0xffff;expected_scan_node=target;
    start_replay();gp_demo_tools_set_paused(1);assert(gp_demo_tools_frame()&&actions==1&&!scan_events);
    expected_action_target=target;expected_target_flags=0x103;unsigned cpu=g_eax,edx=g_edx,sp=g_esp;
    gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
    assert(actions==2&&simulations==2&&scan_marks==1&&scan_events==1&&MEM8(target+0x108)&1);
    assert(g_eax==cpu&&g_edx==edx&&g_esp==sp&&gp_demo_tools_position_ms64()==32);end_replay();
    /* Ordinary non-mission targets resolve by the recorded list ordinal. */
    seed();fixture_v2(data);for(unsigned i=0;i<3;++i){wr32(data+HEADER+i*RECORD+164,0x80000001);wr32(data+HEADER+i*RECORD+168,9);}
    save(file,data,sizeof data);decoy=install_scan_node(0x510500,77);target=install_scan_node(0x510900,UINT32_MAX);
    MEM32(0x51dc14)=decoy;MEM32(decoy)=target;expected_action_target=target;expected_target_flags=9;
    start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame()&&actions==3&&!scan_events);end_replay();
    for(unsigned type=0;type<2;++type){
        seed();fixture_v2(data);event=data+HEADER+RECORD;
        if(type){wr32(event+28,1);wr32(event+160,321);}else wr32(event+164,321);
        save(file,data,sizeof data);start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
        assert(actions==1&&!scan_events&&gp_demo_tools_paused()&&strstr(gp_demo_tools_status(),"target is unavailable"));
        assert_failure_quiescent();end_replay();
    }
    cleanup(root);
}
static void test_terminal_mission_close(void){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"fixture.gpd");
    uint8_t data[HEADER+3*RECORD];fixture_v2(data);save(file,data,sizeof data);
    for(unsigned terminal=5;terminal<=6;++terminal){
        seed();start_replay();gp_demo_tools_set_paused(1);assert(gp_demo_tools_frame()&&actions==1);
        MEM32(0x531940)=terminal;gp_demo_tools_mission_end();
        assert(MEM32(0x531940)==12&&gp_demo_tools_mode()==2); /* OEM state 12 owns final reader cleanup. */
        gp_demo_tools_play_end();assert(!gp_demo_tools_mode()&&!playback&&!gp_demo_tools_play_buffer());
        gp_demo_tools_frontend();assert(MEM32(0x531a0c)==7&&MEM8(0x50506f)==2);
    }
    cleanup(root);
}
static void test_visibility_stream(void){
    char root[64],dir[4096],file[4096];session(root);gp_demo_tools_restart();step(16,0,1,0,10);assert(gp_demo_tools_record_start());
    assert(gp_demo_tools_visibility(0xa5,0)==0xa5); /* Outside a recorded step, unchanged. */
    capture_queries=300;step(32,0,2,0,10);capture_queries=3;step(48,0,3,0,10);gp_demo_tools_stop();recording_path(file,root,0);
    size_t size;uint8_t *saved=load(file,&size);
    assert(size==HEADER+6*RECORD&&rd64(saved+32)==6&&rd64(saved+40)==1);
    assert(rd32(saved+HEADER+RECORD+28)==2&&rd32(saved+HEADER+RECORD+12)==300);
    assert(rd32(saved+HEADER+2*RECORD+8)==248&&rd32(saved+HEADER+3*RECORD+28)==0);
    for(unsigned i=0;i<248;++i)assert(saved[HEADER+RECORD+40+i]==((i%GP_DEMO_VISIBILITY_SITES)<<1|(i&1)));
    free(saved);cleanup(root);

    session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"fixture.gpd");
    uint8_t base[HEADER+3*RECORD],data[HEADER+6*RECORD];fixture_v2(base);memset(data,0,sizeof data);
    memcpy(data,base,HEADER);wr64(data+32,6);wr64(data+40,2);
    for(unsigned i=0;i<3;++i){
        uint8_t *event=data+HEADER+i*2*RECORD;
        wr32(event,(i+1)*16);wr64(event+32,(i+1)*16);wr32(event+12,3);wr32(event+28,2);
        event[40]=1;event[41]=2;event[42]=5;memcpy(event+RECORD,base+HEADER+i*RECORD,RECORD);
    }
    save(file,data,sizeof data);expected_visibility=1;start_replay();gp_demo_tools_set_paused(1);
    assert(gp_demo_tools_frame()&&actions==1);gp_demo_tools_seek_ms64(16);assert(gp_demo_tools_frame()&&actions==2);
    gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame()&&actions==3);end_replay();
    for(unsigned which=0;which<7;++which){
        seed();expected_visibility=2;uint8_t bad[sizeof data];memcpy(bad,data,sizeof bad);
        if(which==0)wr32(bad+HEADER+8,248);
        if(which==1)wr32(bad+HEADER+12,65537);
        if(which==2)wr32(bad+HEADER+12,249); /* Missing second query chunk. */
        if(which==3)bad[HEADER+40]=0xfe; /* Unknown read site. */
        if(which==4)bad[HEADER+41]=4; /* Wrong call order. */
        if(which==5)wr32(bad+HEADER+12,2); /* Fewer queries than simulation reads. */
        if(which==6)wr32(bad+HEADER+12,4); /* Unconsumed query. */
        save(file,bad,sizeof bad);start_replay();gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame());
        assert(actions==(which>=4?1u:0u)&&gp_demo_tools_paused());assert_failure_quiescent();
        if(which>=4){
            gp_demo_tools_set_paused(0);assert(gp_demo_tools_paused());paused=0; /* Direct T camera toggle is also gated. */
            assert(gp_demo_tools_frame()&&actions==1&&gp_demo_tools_paused());
            gp_demo_tools_seek_ms64(UINT64_MAX);assert(MEM32(0x531940)==2);assert(gp_demo_tools_frame()&&actions==1);
        }
        end_replay();
    }
    cleanup(root);
}
static void test_legacy_and_input(void){
    char root[64],dir[4096],file[4096];session(root);join(dir,sizeof dir,root,"demos");join(file,sizeof file,dir,"legacy.gpd");
    uint8_t data[128+2*32]={0};memcpy(data,"GPNDEMO1",8);wr32(data+8,1);wr32(data+12,1);wr32(data+16,1);
    wr32(data+20,640);wr32(data+24,480);wr32(data+28,2);wr32(data+36,37);
    wr32(data+128,16);wr32(data+132,0x2010);wr32(data+136,4321);wr32(data+160,32);wr32(data+164,0x10);wr32(data+168,1234);
    save(file,data,sizeof data);start_replay();assert(gp_demo_tools_version()==1&&gp_demo_tools_duration_ms64()==32);
    gp_demo_tools_seek_ms64(UINT64_MAX);assert(gp_demo_tools_frame()&&actions==2&&simulations==2);
    assert(calls[0].angles==4321&&calls[0].ammo==37&&calls[0].mask==0x10);
    assert(gp_demo_tools_input(0x510100)&&!MEM32(0x510100));keys[1]=0x80;
    assert(gp_demo_tools_input(0x510100)&&MEM32(0x510100)==0x800);keys[1]=0;
    struct gp_input_sample sample={.x=100,.y=-30,.wheel=1,.buttons=1,.valid=1};
    keys[0x25]=keys[0x23]=keys[0xcb]=keys[0x3c]=0x80;gp_demo_tools_live_input(0x510100,keys,&sample,1,1);
    assert(!camera_keys[0x25]&&!camera_keys[0x23]&&!camera_keys[0xcb]&&camera_keys[0x3c]);assert(camera_sample.x==100);
    bar_owns=1;gp_demo_tools_live_input(0x510100,keys,&sample,1,1);
    assert(!camera_keys[0x3c]&&!camera_sample.x&&!camera_sample.y&&!camera_sample.buttons&&!MEM32(0x510100));bar_owns=0;
    end_replay();MEM32(0x5324b0)=32760;assert(gp_demo_tools_next(0x510000));
    MEM32(0x5324b0)=32768;assert(!gp_demo_tools_next(0x510000));MEM32(0x5324b0)=3;assert(!gp_demo_tools_next(0x510000));
    assert(bar_resets&&camera_inputs);cleanup(root);
}
int main(void){
    recomp_host_init();assert(hle_vm_reserve(0x400000,0x140000)==0x400000);mach_enter();
    test_recording_sign();test_recording_lifecycle();test_streaming_size_and_clock_wrap();test_scan_recording();test_animation_recording();test_pause_recording();test_stopped_clock_recording();test_streaming_playback_and_seek();test_animation_playback_and_rewind(5);test_animation_playback_and_rewind(6);test_animation_playback_and_rewind(7);test_pause_playback();test_world_effect_playback();test_validation();test_scan_playback();test_terminal_mission_close();test_visibility_stream();test_legacy_and_input();
    mach_leave();puts("Demo tools: uninterrupted clips, automatic save, old limit removal, 64-bit time, seek/dispatch, animation cadence and rewind, pauses, slide timer, validation, legacy input and isolation passed");
}
