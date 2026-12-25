#define _DEFAULT_SOURCE 1
/* Isolated native adapter test. No game, display, audio, or original install
 * writes. Guest addresses are offsets into a private arena, as in the host. */
#include "win32hle.h"
#include "controls_strafe.h"
#include "controls_strafe_math.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "private_arena.h"

ptrdiff_t g_mem_base;
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
recomp_fp_t g_st[8];int g_fp_top;uint16_t g_fpu_cw;
uint16_t g_seg_cs,g_seg_ds,g_seg_es,g_seg_fs,g_seg_gs,g_seg_ss;
static unsigned ticks=1000;
static uint32_t allocation=0x700000;
static const uint32_t player=0x600000,tr=0x601000;
static const uint32_t frame=0x604000;
static const int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384};
static uint8_t keys[256];
static uint32_t mask;

uint32_t hle_ticks_ms(void){return ticks;}
void *hle_alloc(uint32_t count){uint32_t at=allocation;allocation+=(count+15)&~15u;assert(allocation<0x800000);return hle_ptr(at);}
uint32_t hle_va_bad(const void *p){(void)p;abort();}
void hle_fatal(const char *format,...){va_list ap;va_start(ap,format);vfprintf(stderr,format,ap);va_end(ap);abort();}

static void input(unsigned pad,unsigned mouse,int focused) {
    gp_controls_strafe_input(&mask,keys,pad,mouse,1,focused,focused);
}

static void sample(unsigned branch,unsigned delta,unsigned actions,int thrust,unsigned pad,unsigned mouse) {
    const unsigned world_at=frame+(branch?0x22:0x1a);
    const unsigned local_at=frame+(branch?0x52:0x32);
    ticks+=delta;
    MEM32(frame+(branch?0x7e:0x7a))+=delta;
    MEM32(frame+(branch?0x62:0x76))=actions;
    memcpy(hle_ptr(world_at),hle_ptr(tr+0x80),12);
    memcpy(hle_ptr(local_at),hle_ptr(tr+0x80),12);
    input(pad,mouse,1);
    gp_controls_strafe_flight(branch,thrust,player,frame);
    memcpy(hle_ptr(tr+0x80),hle_ptr(world_at),12);
}

static void setup(void) {
    memset(hle_ptr(0x400000),0,0x300000);memset(keys,0,sizeof keys);mask=0;
    MEM32(0x5324ac)=1;MEM32(0x5324b8)=0xe0;
    MEM32(0x531180)=player;MEM32(player+0x2c)=tr;
    memcpy(hle_ptr(tr+0x24),identity,sizeof identity);
    gp_controls_strafe_configure(1,0x10,0x12);
    sample(0,0,0,0,0,0);
}

static void unchanged_cpu(void) {
    assert(g_eax==0x11111111 && g_ecx==0x22222222 && g_edx==0x33333333 && g_esp==0x44444444);
    assert(g_ebx==0x55555555 && g_esi==0x66666666 && g_edi==0x77777777 && g_ebp==0x88888888);
    assert(g_fp_top==3 && g_fpu_cw==0x077f);
    for(unsigned i=0;i<8;++i)assert(g_st[i]==(recomp_fp_t)(i+.125));
    assert(g_flag_k==9 && g_flag_a==10 && g_flag_b==11 && g_flag_cf==1);
    assert(g_seg_cs==1 && g_seg_ds==2 && g_seg_es==3 && g_seg_fs==4 && g_seg_gs==5 && g_seg_ss==6);
}
static void binding_policy(void) {
    struct gp_strafe_binding_gate s={0,0,1,1};
    assert(!gp_strafe_gate_step(&s,1,2,1,1)); /* Both held on first sample. */
    assert(!gp_strafe_gate_step(&s,1,2,1,1));
    assert(!gp_strafe_gate_step(&s,0,0,1,1));
    assert(gp_strafe_gate_step(&s,1,0,1,1)==-1);
    assert(!gp_strafe_gate_step(&s,3,0,1,1)); /* Opposing keys cancel. */
    assert(!gp_strafe_gate_step(&s,1,2,1,1)); /* Keyboard and mouse cancel. */
    assert(gp_strafe_gate_step(&s,1,2,0,1)==-1); /* Invalid mouse never cancels keyboard. */
    assert(!gp_strafe_gate_step(&s,0,2,0,1));
    assert(gp_strafe_gate_step(&s,0,2,1,1)==1);
    assert(!gp_strafe_gate_step(&s,0,2,1,0)); /* Leaving flight rearms. */
    assert(!gp_strafe_gate_step(&s,0,2,0,1));
    assert(!gp_strafe_gate_step(&s,0,2,1,1)); /* First valid mouse blocks held. */
    assert(!gp_strafe_gate_step(&s,0,2,1,1));
    assert(!gp_strafe_gate_step(&s,0,0,1,1));
    assert(gp_strafe_gate_step(&s,0,2,1,1)==1);
}
int main(void) {
    gp_test_arena_begin(0x800000);
    g_eax=0x11111111;g_ecx=0x22222222;g_edx=0x33333333;g_esp=0x44444444;
    g_ebx=0x55555555;g_esi=0x66666666;g_edi=0x77777777;g_ebp=0x88888888;
    g_fp_top=3;g_fpu_cw=0x077f;for(unsigned i=0;i<8;++i)g_st[i]=(recomp_fp_t)(i+.125);
    g_flag_k=9;g_flag_a=10;g_flag_b=11;g_flag_cf=1;
    g_seg_cs=1;g_seg_ds=2;g_seg_es=3;g_seg_fs=4;g_seg_gs=5;g_seg_ss=6;
    binding_policy();
    setup();keys[0x12]=0x80;gp_controls_strafe_menu();
    for(unsigned i=0;i<4;++i)sample(0,20,0,0,0,0);
    assert(!MEM32(tr+0x80)); /* Held menu key must be released. */
    keys[0x12]=0;sample(0,20,0,0,0,0);
    keys[0x12]=0x80;
    for(unsigned i=0;i<20;++i)sample(0,20,0,0,0,0);
    assert((int32_t)MEM32(tr+0x80)==3470 && (int32_t)MEM32(tr+0x84)==1451);
    assert((int32_t)gp_controls_strafe_roll(player,100)==100-3078);
    assert(gp_controls_strafe_roll(player+1,100)==100);
    MEM32(0x532494)=1;input(0,0,0);gp_controls_strafe_menu();
    sample(0,80,0,0,0,0);assert(gp_controls_strafe_lean()==-3078);
    MEM32(0x532494)=0;sample(0,20,0,0,0,0);
    sample(0,20,0,0,0,0);assert(gp_controls_strafe_lean()==gp_strafe_bank(-380));
    assert(gp_controls_strafe_record_timer()==0);sample(0,13,0,0,0,0);assert(gp_controls_strafe_record_timer()==13);
    mask=0x800;input(0,0,1);mask=0; /* The pause key clears the slide and its timer. */
    assert(gp_controls_strafe_record_timer()==GP_STRAFE_TIMER_NONE&&!gp_controls_strafe_lean());
    sample(0,20,0,0,0,0);assert(gp_controls_strafe_record_timer()==0);
    input(0,0,0);assert(gp_controls_strafe_record_timer()==GP_STRAFE_TIMER_NONE&&!gp_controls_strafe_lean());

    /* Replay takes the timer from the recording: 19 ms counted, 1 ms to the next update. */
    setup();keys[0x12]=0;sample(0,20,0,0,0,0);gp_controls_strafe_replay_timer(19);assert(gp_controls_strafe_record_timer()==19);
    gp_controls_strafe_replay_direction(1);ticks+=1;MEM32(frame+0x7a)+=1;
    gp_controls_strafe_flight(0,0,player,frame);
    assert(gp_controls_strafe_lean()==gp_strafe_bank(-20)&&gp_controls_strafe_record_timer()==0);
    gp_controls_strafe_replay_timer(GP_STRAFE_TIMER_NONE);
    assert(!gp_controls_strafe_lean()&&gp_controls_strafe_record_timer()==GP_STRAFE_TIMER_NONE);

    for(unsigned branch=0;branch<=1;++branch) {
        setup();sample(branch,0,0,1,0,0);
        for(unsigned i=0;i<80;++i)sample(branch,20,0,1,0,2);
        assert((int32_t)MEM32(tr+0x80)==3200);
        /* A collision can cancel all velocity while the button remains held.
         * Resume from that live vector at <=400 units on the next PAL update. */
        memset(hle_ptr(tr+0x80),0,12);
        sample(branch,20,0,1,0,2);assert(MEM32(tr+0x80)==400);
        sample(branch,20,4,1,0,2);assert(gp_controls_strafe_lean()==gp_strafe_bank(-380));
        ticks+=251;unsigned lean=(unsigned)gp_controls_strafe_lean();
        gp_controls_strafe_flight(branch,1,player,frame);
        assert((unsigned)gp_controls_strafe_lean()==lean);
        input(0,0,1);gp_controls_strafe_flight(2,0,player,frame);
        assert(!gp_controls_strafe_lean());
    }

    /* Every rendering cadence sees the same number of physics updates. */
    for(unsigned hz=25;hz<=400;hz*=2) {
        setup();
        unsigned prev=0;
        for(unsigned i=1;i<=hz;++i) {
            unsigned now=i*1000/hz;
            sample(0,now-prev,0,0,2,0);
            prev=now;
        }
        assert((int32_t)MEM32(tr+0x80)==4785 && (int32_t)MEM32(tr+0x84)==1451);
    }
    /* Repeated timestamps in both idle and thrust must preserve the full
     * pre-contact vector exactly, including under a non-cardinal transform. */
    const int16_t diagonal[9]={11585,0,-11585,0,16384,0,11585,0,11585};
    memcpy(hle_ptr(tr+0x24),diagonal,sizeof diagonal);
    MEM32(tr+0x80)=12345;MEM32(tr+0x84)=678;MEM32(tr+0x88)=(uint32_t)-111;
    for(unsigned i=0;i<100;++i) {
        sample(0,0,0,0,2,0);
        /* The original Q14 transform reports the unchanged local surge. */
        MEM32(frame+0x32+8)=(uint32_t)((12345-111)*11585 / 16384);
        gp_controls_strafe_flight(0,1,player,frame);
        assert(MEM32(frame+0x1a)==12345 && MEM32(frame+0x1e)==678 && (int32_t)MEM32(frame+0x22)==-111);
    }
    assert(MEM32(tr+0x80)==12345 && MEM32(tr+0x84)==678 && (int32_t)MEM32(tr+0x88)==-111);

    setup();MEM32(0x5009b4)=0x500000;MEM32(0x500008)=0x10;MEM32(0x52cd8c)=0x12;
    mask=3;input(0,0,1);assert(mask==2 && MEM32(0x500008)==255 && MEM32(0x52cd8c)==255);
    keys[0x10]=0x80;sample(0,20,0,0,2,0);
    assert(!gp_controls_strafe_lean()); /* Opposing keyboard and pad cancel. */
    gp_controls_strafe_configure(0,0x10,0x12);assert(!gp_controls_strafe_lean());
    unchanged_cpu();
gp_test_arena_end(0x800000);
    puts("PASS: PAL flight adapter, real roll, both gunships, collision, timing, brake, pause, focus, keyboard/mouse/pad and guest CPU preservation");
    return 0;
}
