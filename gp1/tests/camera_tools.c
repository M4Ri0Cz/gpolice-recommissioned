/* Native adapter contract against the real portable host call machinery.
 * Three tiny test callees stand in for the original camera routines; no game
 * executable, asset files, window or audio device is opened. */
#include "demo_film.h"
#include "host.h"
#include "win32hle.h"
#include "camera_tools.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned expected_focal=1600;
static unsigned projected,selected,recentered,order,stops,resumes;
static unsigned expected_view=2;
static void stop_clock(void) {++stops;++MEM32(0x525120);}
static void resume_clock(void) {++resumes;--MEM32(0x525120);}
static uint32_t stack;
static uint8_t keys[256];
static struct gp_input_sample mouse={0,0,0,0,1,1,1};
static const uint32_t position=0x630000,matrix=0x630020,velocity=0x630040;
static const int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384};

static void dirty_cpu(void) {
    g_eax=g_ecx=g_edx=g_ebx=g_esi=g_edi=g_ebp=0;
    g_esp+=4;g_flag_k=g_flag_a=g_flag_b=g_flag_cf=0;
    g_fp_top=0;g_fpu_cw=0;g_fs_base=g_gs_base=g_cur_func=0;
    g_seg_cs=g_seg_ds=g_seg_es=g_seg_fs=g_seg_gs=g_seg_ss=0;g_mxcsr=0;
    for(unsigned i=0;i<8;++i){g_st[i]=0;g_st_i64[i]=0;g_mm[i]=0;}
    memset(g_xmm,0,sizeof g_xmm);
}
static void project(void) {assert(MEM32(0x541d28)==expected_focal);++projected;dirty_cpu();}
static void select_cockpit(void) {assert(g_eax==expected_view&&order++==0);MEM32(0x531184)=g_eax;++selected;dirty_cpu();}
static void recenter(void) {assert(order++==1);++recentered;dirty_cpu();}
const recomp_dispatch_entry_t recomp_dispatch_table[]={
    {0x43ea44,recenter},{0x43ea78,select_cockpit},{0x458e10,project},{0x4824f0,stop_clock},{0x482514,resume_clock}
};
const uint32_t recomp_dispatch_count=5;

static void set_cpu(void) {
    g_eax=1;g_ecx=2;g_edx=3;g_ebx=4;g_esi=5;g_edi=6;g_ebp=7;stack=g_esp;
    g_flag_k=8;g_flag_a=9;g_flag_b=10;g_flag_cf=1;
    g_fp_top=3;g_fpu_cw=0x77f;g_fs_base=0x111100;g_gs_base=0x222200;g_cur_func=0x444444;
    g_seg_cs=1;g_seg_ds=2;g_seg_es=3;g_seg_fs=4;g_seg_gs=5;g_seg_ss=6;g_mxcsr=0x3f80;
    for(unsigned i=0;i<8;++i){g_st[i]=(recomp_fp_t)(i+.125);g_st_i64[i]=100+i;g_mm[i]=200+i;}
    memset(g_xmm,0x5a,sizeof g_xmm);
}
static void check_cpu(void) {
    assert(g_eax==1&&g_ecx==2&&g_edx==3&&g_ebx==4&&g_esi==5&&g_edi==6&&g_ebp==7&&g_esp==stack);
    assert(g_flag_k==8&&g_flag_a==9&&g_flag_b==10&&g_flag_cf==1);
    assert(g_fp_top==3&&g_fpu_cw==0x77f&&g_fs_base==0x111100&&g_gs_base==0x222200&&g_cur_func==0x444444);
    assert(g_seg_cs==1&&g_seg_ds==2&&g_seg_es==3&&g_seg_fs==4&&g_seg_gs==5&&g_seg_ss==6&&g_mxcsr==0x3f80);
    for(unsigned i=0;i<8;++i)assert(g_st[i]==(recomp_fp_t)(i+.125)&&g_st_i64[i]==100+i&&g_mm[i]==200+i);
    const uint8_t *x=(const uint8_t *)g_xmm;for(unsigned i=0;i<sizeof g_xmm;++i)assert(x[i]==0x5a);
}
static unsigned input(unsigned mask) {
    unsigned suppressed=gp_camera_tools_input(&mask,keys,&mouse,1,1);
    if(suppressed)assert(mask==MEM32(0x50b028));
    check_cpu();return suppressed;
}
static void key(unsigned scan,int down) {keys[scan]=down?0x80:0;}
static void tap(unsigned scan) {key(scan,1);input(0);key(scan,0);input(0);}
static struct gp_camera_view view(void) {return gp_camera_tools_view(position,matrix,velocity);}

int main(void) {
    recomp_host_init();assert(hle_vm_reserve(0x400000,0x300000)==0x400000);mach_enter();set_cpu();
    MEM32(0x5324ac)=1;MEM32(0x5324b8)=0xe0;MEM32(0x531180)=MEM32(0x531314)=0x620000;
    MEM32(0x525724)=0x541d20;MEM32(0x531938)=3200;MEM32(0x53193c)=2000;
    MEM32(position)=123;MEM32(position+4)=456;MEM32(position+8)=789;
    memcpy(hle_ptr(matrix),identity,sizeof identity);MEM32(velocity)=700;MEM32(velocity+4)=800;MEM32(velocity+8)=900;
    uint8_t source[96];memcpy(source,hle_ptr(position),sizeof source);
    gp_camera_tools_configure(1,30000,100,0,1,1);input(0);
    assert(view().position==position);key(0x3c,1);assert(input(0x10)&&gp_camera_tools_active());key(0x3c,0);input(0);
    struct gp_camera_view copy=view();
    assert(copy.position!=position&&copy.matrix==copy.position+12&&copy.velocity==copy.position+32);
    assert(!memcmp(hle_ptr(copy.position),hle_ptr(position),12)&&!memcmp(hle_ptr(copy.matrix),identity,18));
    assert(!MEM32(copy.velocity)&&!MEM32(copy.velocity+4)&&!MEM32(copy.velocity+8));
    assert(!memcmp(source,hle_ptr(position),sizeof source));
    mouse.x=100;input(0);mouse.x=0;assert(view().matrix==copy.matrix);
    assert(memcmp(hle_ptr(copy.matrix),identity,18)&&!memcmp(source,hle_ptr(position),sizeof source));
    MEM32(0x509e5c)=MEM32(0x50b004)=1;memset(hle_ptr(0x50afec),0x55,16);
    assert(input(0x2810)&&MEM32(0x50b028)==0x800&&!MEM32(0x509e5c)&&!MEM32(0x50b004));
    for(unsigned i=0;i<16;++i)assert(!MEM8(0x50afec+i));
    input(0);tap(0x3d);assert(!gp_camera_tools_hud_visible()&&gp_camera_tools_hide_hud());
    MEM32(0x532494)=1;assert(!gp_camera_tools_hide_hud()&&view().position==copy.position);
    gp_camera_tools_menu();MEM32(0x532494)=0;input(0);
    tap(0x49);assert(projected==1&&MEM32(0x541d28)==1600);
    struct gp_camera_tools_status state;gp_camera_tools_status(&state);assert(state.fov_degrees==90);
    MEM32(0x525724)=0;tap(0x49);assert(projected==1);MEM32(0x525724)=0x541d20;
    MEM32(0x53193c)=1;tap(0x49);assert(projected==1);MEM32(0x53193c)=2000;
    key(0x3c,1);key(0x21,1);mouse.buttons=1;
    assert(input(0x10)&&selected==1&&recentered==1&&!gp_camera_tools_active());
    assert(view().position==position&&!memcmp(source,hle_ptr(position),sizeof source));
    key(0x3c,0);key(0x21,0);mouse.valid=0;mouse.buttons=0;assert(input(0));
    gp_camera_tools_status(&state);assert(state.waiting_for_release);
    mouse.valid=1;assert(input(0));assert(!input(0));
    tap(0x3c);assert(gp_camera_tools_active());MEM32(0x5324ac)=0x201;
    assert(view().position==position&&!gp_camera_tools_active()&&!gp_camera_tools_hide_hud());
    gp_camera_tools_end();gp_camera_tools_status(&state);
    assert(!state.active&&!state.waiting_for_release&&!state.fov_degrees);
    assert(view().position==position&&!memcmp(source,hle_ptr(position),sizeof source));
    /* Own one timer reference, nested with the original Escape pause. */
    MEM32(0x5324ac)=1;MEM32(0x509e60)=1;input(0);tap(0x14);assert(gp_camera_tools_timestopped()&&stops==1&&MEM32(0x525120)==1);
    key(0x14,1);input(0);input(0);assert(!gp_camera_tools_timestopped()&&resumes==1);
    key(0x14,0);input(0);tap(0x14);assert(stops==2&&MEM32(0x525120)==1);
    ++MEM32(0x525120);MEM32(0x532494)=1;gp_camera_tools_menu();input(0);
    assert(gp_camera_tools_timestopped()&&MEM32(0x525120)==2);
    gp_camera_tools_end();assert(resumes==2&&MEM32(0x525120)==1&&!gp_camera_tools_timestopped());
    gp_camera_tools_end();assert(resumes==2); /* No double release. */
    --MEM32(0x525120);MEM32(0x532494)=0;input(0);
    MEM32(0x531a1c)=1;tap(0x14);assert(!gp_camera_tools_timestopped());MEM32(0x531a1c)=0;
    tap(0x14);assert(gp_camera_tools_timestopped());MEM32(0x5324ac)=0x201;input(0);
    assert(!gp_camera_tools_timestopped()&&!MEM32(0x525120)&&resumes==3);
    /* Playback has an independent timeline, a private render-only look offset,
     * live view/free-camera controls and reversible HUD ownership. */
    MEM32(0x5324ac)=1;MEM32(0x509e64)=1;
    gp_camera_tools_configure(1,30000,100,0,1,1);
    gp_camera_tools_playback(1);gp_camera_tools_playback(1);input(0);
    assert(!gp_camera_tools_hud_visible()&&gp_camera_tools_hide_hud()&&gp_camera_tools_hide_cockpit());
    assert(view().position==position&&!gp_camera_tools_active());
    uint32_t angles=MEM32(0x5095b4);mouse.x=100;input(0);mouse.x=0;copy=view();
    assert(copy.position!=position&&memcmp(hle_ptr(copy.matrix),identity,18));
    assert(!memcmp(hle_ptr(copy.position),hle_ptr(position),12));
    assert(!memcmp(hle_ptr(copy.velocity),hle_ptr(velocity),12));
    assert(MEM32(0x5095b4)==angles&&!memcmp(source,hle_ptr(position),sizeof source));
    tap(0x3d);assert(gp_camera_tools_hud_visible()&&!gp_camera_tools_hide_hud()&&gp_camera_tools_hide_cockpit());
    MEM32(0x531184)=2;MEM32(0x531240)=0;MEM32(0x620030)=0x620100;
    expected_view=4;order=0;key(0x2e,1);input(0);input(0);key(0x2e,0);input(0);
    assert(MEM32(0x531184)==4&&order==2&&MEM32(0x620128)==0x514160);
    assert(!gp_camera_tools_hide_cockpit()&&view().position==position);
    expected_view=2;order=0;tap(0x3c);assert(gp_camera_tools_active()&&gp_camera_tools_hide_cockpit());
    gp_camera_tools_playback_paused(1);assert(gp_camera_tools_timestopped()&&!MEM32(0x525120));
    tap(0x14);assert(!gp_camera_tools_timestopped()&&stops==3&&resumes==3);
    tap(0x14);assert(gp_camera_tools_timestopped()&&stops==3&&resumes==3);
    gp_camera_tools_playback(0);assert(gp_camera_tools_hud_visible()&&!gp_camera_tools_timestopped()&&!gp_camera_tools_active());
    assert(view().position==position&&stops==3&&resumes==3);
    gp_camera_tools_playback(0);assert(gp_camera_tools_hud_visible());
    gp_camera_tools_configure(0,30000,100,0,0,1);gp_camera_tools_playback(1);input(0);view();
    tap(0x3d);assert(gp_camera_tools_hud_visible());tap(0x3c);assert(!gp_camera_tools_active());
    mouse.x=100;input(0);mouse.x=0;assert(view().position!=position); /* Attached look works with detachment disabled. */
    gp_camera_tools_end();assert(gp_camera_tools_hud_visible()); /* Restart does not overwrite saved preference. */
    gp_camera_tools_playback(0);assert(!gp_camera_tools_hud_visible());
    MEM32(0x509e64)=0;input(0);tap(0x14);assert(gp_camera_tools_timestopped()&&stops==4);
    ++MEM32(0x525120); /* An independent original Escape owner. */
    gp_camera_tools_playback(1);assert(!gp_camera_tools_timestopped()&&resumes==4&&MEM32(0x525120)==1);
    gp_camera_tools_playback_paused(1);gp_camera_tools_playback(0);
    assert(resumes==4&&MEM32(0x525120)==1&&!gp_camera_tools_timestopped());
    assert(!memcmp(source,hle_ptr(position),sizeof source));
    MEM32(0x531938)=1920;MEM32(0x541d28)=1600;
    expected_view=1;expected_focal=4533;order=0;
    gp_camera_tools_film_lens(85);assert(order==2&&MEM32(0x541d28)==4533);
    expected_focal=1600;gp_camera_tools_film_lens(0);assert(MEM32(0x541d28)==1600);
    check_cpu();mach_leave();
    puts("PASS: native camera render copies, aircraft source preservation, input ownership, HUD/pause gates, FOV projection call, cockpit return, held-input release, teardown, playback attached look/view/freecamera, independent timeline, reversible HUD, real host CPU/x87/SSE preservation");
    return 0;
}
