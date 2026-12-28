#include "native_haze.h"
#include "engine_geometry.h"
#include "../src/world_options.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int legacy;
int gp_render_legacy_effects_available(void){return 0;}
int gp_render_is_legacy(void){return legacy;}
static GPWorldDiagnostics ranges;
GPWorldDiagnostics gp_world_options_diagnostics(void){return ranges;}
static GPWorldOptions world_options=GP_WORLD_OPTIONS_DEFAULT;
GPWorldOptions gp_world_options_get(void){return world_options;}
static uint32_t published_reveal,published_match;static int32_t published_player[3];static double published_stretch;
void gp_world_dome_reveal(uint32_t limit,const int32_t player[3],double stretch){published_reveal=player?limit:0;published_stretch=stretch;if(player)memcpy(published_player,player,sizeof published_player);}
void gp_world_haze_match(uint32_t far){published_match=far;}
static unsigned char memory[0x600000];static gp_haze_frame frame;static int active,sets,finished;
static int read_source(void *c,uint32_t p,void *out,size_t n){(void)c;if(p>sizeof memory||n>sizeof memory-p)return 0;memcpy(out,memory+p,n);return 1;}
static void u32(uint32_t p,uint32_t v){memcpy(memory+p,&v,4);}
static void u16(uint32_t p,uint16_t v){memcpy(memory+p,&v,2);}
int gp_native_engine_active(void){return 1;}
int gp_native_engine_phase(gp_render_phase *p){*p=GP_RENDER_GAME;return 1;}
int gp_native_engine_view(gp_engine_view *v){*v=(gp_engine_view){.read=read_source,.near_depth=1,.far_depth=32768};return 1;}
int gp_render_haze_set(const gp_haze_frame *h){frame=*h;active=1;sets++;return 1;}
int gp_render_haze_active(void){return active;}
int gp_render_haze_world_pending(void){return active&&!finished;}
const char *gp_render_error(void){return "test";}
int main(void){
    legacy=1;gp_native_haze_prepare(1);assert(sets==0);legacy=0;
    u32(0x536024,0x1200);u32(0x514d38,0x1000);u16(0x1002,2);u32(0x1004,0x1100);u32(0x1100,0x1200);u32(0x1104,0x1300);
    memory[0x1210]=64;memory[0x1311]=51;memory[0x1312]=51;memory[0x504fdc]=1;
    u32(0x531314,0x2100);u32(0x212c,0x2200);u32(0x226c,12000);
    u32(0x53dfd4,195000);u32(0x53dfe8,175000);u32(0x53dff4,195000);u32(0x53dff8,195000);u32(0x53dffc,175000);
    u32(0x541d60,0x2000);u32(0x201a,12000);u16(0x53e05c,640);u16(0x53e05e,640);u32(0x5429d0,320);u32(0x5429d4,240);
    for(int i=0;i<3;i++)u16(0x53dea4+(i*3+i)*2,16384);
    gp_native_haze_prepare(1);assert(sets==1&&frame.region==0&&frame.camera_y==12000&&frame.colour[0]==64/255.f);
    /* Scene ownership comes from the rendered region; anchor from the player. */
    u32(0x536024,0x1300);gp_native_haze_prepare(1);assert(sets==2&&frame.region==1&&frame.colour[0]==0&&frame.colour[1]==51/255.f);
    memory[0x504fdc]=0;gp_native_haze_prepare(1);assert(sets==3&&frame.radial&&frame.density==0);memory[0x504fdc]=1;
    setenv("GP_HAZE_MODE","original",1);gp_native_haze_prepare(1);assert(sets==3);unsetenv("GP_HAZE_MODE");
    u32(0x536024,0x1400);gp_native_haze_prepare(1);assert(sets==3);u32(0x536024,0x1300);
    u32(0x514d38,1);gp_native_haze_prepare(1);assert(sets==3);
    u32(0x514d38,0x1000);u32(0x1308,524288);
    const uint32_t distances[]={195000,296736,780000,2097152,8388608};
    /* The camera matrix includes FOV/aspect scaling. Its projected depth is
     * not raw map distance. Raw configured radii ignore this scale entirely. */
    const double scales[]={.0625,.5213623,1,1.5};
    for(unsigned k=0;k<sizeof scales/sizeof *scales;k++)
    for(unsigned i=0;i<sizeof distances/sizeof *distances;i++){
        uint32_t far=distances[i],pf=(uint32_t)(far*scales[k]),fade=pf*175u/195u;
        u32(0x53dfd4,far);u32(0x53dfe8,far*175u/195u);u32(0x53dff4,far);u32(0x53dff8,pf);u32(0x53dffc,fade);ranges=(GPWorldDiagnostics){0};
        gp_native_haze_prepare(1);assert(frame.fade_end==far&&frame.fade_start==(float)(far*175u/195u)&&frame.radial);
        assert(frame.base_height==524288*.4f&&frame.ceiling==524288*.4f);
        ranges=(GPWorldDiagnostics){.atmosphere_active=1,.selected_far=far,.atmosphere_black=far-far/20};
        gp_native_haze_prepare(1);assert(frame.fade_end==ranges.atmosphere_black);
        ranges.selected_far=far+1;gp_native_haze_prepare(1);assert(frame.fade_end==far); /* Ignore stale settings. */
    }
    /* Real OEM pitch allowance changes city far/fade independently of the
     * dome. Visible radii must stay at camera setup's raw configured values. */
    u32(0x53dfd4,296736);u32(0x53dfe8,248352);
    ranges=(GPWorldDiagnostics){.atmosphere_active=1,.selected_far=296736,.atmosphere_black=276736};
    for(unsigned pitch=0;pitch<=150000;pitch+=1000){
        u32(0x53dff4,296736+pitch);u32(0x53dff0,248352+pitch*13/15);
        u32(0x53dff8,(296736+pitch)/2);u32(0x53dffc,(248352+pitch*13/15)/2);
        gp_native_haze_prepare(1);assert(frame.fade_start==248352&&frame.fade_end==276736);
    }
    u32(0x2016,42000);u32(0x2268,12000);u32(0x2270,17000);
    gp_native_haze_prepare(1);
    assert(frame.camera_from_player[0]==30000&&frame.camera_from_player[1]==0&&frame.camera_from_player[2]==-17000);
    assert(gp_native_distance_active());finished=1;assert(!gp_native_distance_active());finished=0;
    u32(0x531314,0);gp_native_haze_prepare(1);assert(!gp_native_distance_active());u32(0x531314,0x2100);
    gp_native_haze_prepare(1);
    /* Original average-depth rejection must not remove the near portion of a
     * large face. Pointer and indexed families share the same nearest test. */
    u32(0x53dff8,20000);u32(0x53dfe0,1000);u16(0x53e068,512);
    for(unsigned i=0;i<4;i++){u32(0x3000+i*4,0x4000+i*32);u16(0x3100+i*2,i);u32(0x4000+i*32+0x1a,(uint32_t)(i==0?8000:14000)<<16);}
    assert(gp_native_haze_keep_polygon(0x3000,4,0));assert(gp_native_haze_keep_polygon(0x3100,4,0x4000));
    u32(0x401a,10000u<<16);assert(!gp_native_haze_keep_polygon(0x3000,4,0));
    u32(0x401a,(uint32_t)(uint16_t)-1<<16);assert(gp_native_haze_keep_polygon(0x3000,4,0));
    active=0;assert(!gp_native_haze_keep_polygon(0x3000,4,0));active=1;
    finished=1;assert(!gp_native_haze_keep_polygon(0x3000,4,0));finished=0;
    assert(!gp_native_haze_keep_polygon(0xfffffff0,32,0));assert(!gp_native_haze_keep_polygon(0x3000,33,0));
    assert(!gp_native_haze_keep_polygon(0x3000,0,0));assert(!gp_native_haze_keep_polygon(0x3100,257,0x4000));
    u32(0x300c,0xfffffff0);assert(!gp_native_haze_keep_polygon(0x3000,4,0));
    u16(0x3106,65535);assert(!gp_native_haze_keep_polygon(0x3100,4,0xfffffff0));
    /* Scissor conservatively retains every ray crossing the layer, including
     * banked horizons and complete rejection of clear downward views. */
    for(int i=0;i<100;i++){
        gp_haze_frame f={.camera_y=20000,.base_height=157286,.fade_end=296736,.focal_x=640,.focal_y=640,.origin_x=320,.origin_y=240};
        double angle=i*.1;f.inverse[1]=sin(angle);f.inverse[4]=cos(angle);f.inverse[7]=(i%5-2)*.2;
        float bounds[4];int visible=gp_haze_screen_bounds(&f,640,480,bounds);
        for(int y=0;y<480;y+=7)for(int x=0;x<640;x+=7){
            double end=f.camera_y+f.fade_end*(f.inverse[1]*(x-320)/320.+f.inverse[4]*(240-y)/320.+f.inverse[7]);
            if(end>f.base_height+1)assert(visible&&x>=bounds[0]-.1&&x<=bounds[2]+.1&&y>=bounds[1]-.1&&y<=bounds[3]+.1);
        }
    }
    /* Independent numerical integration, including horizontal and crossing rays. */
    for(int i=0;i<2000;i++){
        double y=(i*137%160000)-40000,dy=(i*971%220000)-110000,d=150000;
        double sum=0;for(int n=0;n<4096;n++){double p=y+dy*(n+.5)/4096;sum+=fmax(0,fmin(1,p/65536));}
        double want=exp(-sum/4096*d/262144),got=gp_haze_transmittance(y,dy,d,65536,1./262144);
        assert(fabs(want-got)<1e-7);
    }
    assert(gp_haze_transmittance(65536,0,500000,65536,1./262144)<gp_haze_transmittance(1000,0,500000,65536,1./262144));
    assert(gp_haze_transmittance(-10000,0,500000,65536,1./262144)==1);
    /* Long-range dome model (19 December 2026). With no veil and no bound the
     * medium is exactly today's transmittance; A is always 1 - T. */
    for(int i=0;i<500;i++){
        double y=(i*137%160000)-40000,d[3]={sin(i*.3)*.6,(i%11-5)*.15,0},len=(i*7919%900000)+1,out[2];
        d[2]=sqrt(fmax(0,1-d[0]*d[0]-d[1]*d[1]));
        gp_haze_medium(y,65536,1./262144,0,d,len,out);
        assert(out[0]==gp_haze_transmittance(y,d[1]*len,len,65536,1./262144)&&out[1]==1-out[0]);
    }
    {   /* Veil: optical depth (k*s)^2, so tau_v at one footprint, a quarter at half. */
        const double L=786432,k=sqrt(2.5)/L,d[3]={0,0,1};double out[2];
        gp_haze_medium(-1000,65536,1./262144,k,d,L,out);assert(fabs(-log(out[0])-2.5)<1e-9);
        gp_haze_medium(-1000,65536,1./262144,k,d,L/2,out);assert(fabs(-log(out[0])-.625)<1e-9);
        gp_haze_medium(-1000,65536,1./262144,k,d,0,out);assert(out[0]==1&&out[1]==0);
        gp_haze_medium(200000,65536,1./262144,k,d,L,out); /* Above the layer: both terms add. */
        assert(fabs(-log(out[0])-(2.5+L/262144))<1e-9);
    }
    {   /* Dome exit: walls -x,+x,-z,+z and roof, relative to the camera inside. */
        const float dome[5]={-100000,300000,-200000,400000,50000};
        const double px[3]={1,0,0},nx[3]={-1,0,0},pz[3]={0,0,1},nz[3]={0,0,-1},up[3]={0,1,0},down[3]={0,-1,0};
        assert(gp_haze_dome_exit(dome,px)==300000&&gp_haze_dome_exit(dome,nx)==100000);
        assert(gp_haze_dome_exit(dome,pz)==400000&&gp_haze_dome_exit(dome,nz)==200000);
        /* Roof only for rising rays; a zero component meets its wall at s/1e-6. */
        assert(gp_haze_dome_exit(dome,up)==50000&&fabs(gp_haze_dome_exit(dome,down)-3e11)<1);
        const double diag[3]={.6,0,.8},rise[3]={.6,.1,.8},rise_n[3]={0,.0001,1};
        assert(fabs(gp_haze_dome_exit(dome,diag)-300000/.6)<1e-6); /* x wall first: 500,000 < 400,000/.8. */
        assert(fabs(gp_haze_dome_exit(dome,rise)-50000/.1)<1e-6);  /* Roof at 500,000 ties; still finite. */
        assert(gp_haze_dome_exit(dome,rise_n)==400000);
        const float behind[5]={100000,300000,-200000,-50000,-1000}; /* Camera outside: planes behind do not bound. */
        assert(gp_haze_dome_exit(behind,nx)==1e30); /* -x wall and the (zero-component) +z wall are behind. */
        assert(fabs(gp_haze_dome_exit(behind,pz)-3e11)<1&&fabs(gp_haze_dome_exit(behind,up)-3e11)<1); /* Roof behind too. */
        assert(gp_haze_dome_exit(behind,px)==300000);
        const double tiny[3]={1e-9,1e-9,1}; /* Zero components use the 1e-6 guard, never divide by zero. */
        assert(gp_haze_dome_exit(dome,tiny)==400000);
        const float outside[5]={100000,300000,50000,90000,-1000}; /* Every plane behind: unbounded. */
        const double back[3]={-.6,0,-.8},vertical[3]={0,1,0};
        assert(gp_haze_dome_exit(outside,back)==1e30&&fabs(gp_haze_dome_exit(behind,vertical)-3e11)<1);
    }
    {   /* Tuning rule: blend by visible radius, layer and veil per footprint. */
        const double sigma0=1./262144,cell=131072;
        gp_haze_tuning t=gp_haze_tune(276736,6*cell,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);
        assert(t.blend==0&&t.density==sigma0&&t.veil==0&&!t.bounded);
        t=gp_haze_tune(195000,6*cell,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);assert(t.blend==0&&t.density==sigma0&&!t.bounded);
        t=gp_haze_tune(276736,6*cell,0,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);assert(t.density==0&&t.veil==0);
        const double radii[2]={1048576,8388608};
        for(int r=0;r<2;r++){
            t=gp_haze_tune(radii[r],6*cell,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);
            assert(fabs(t.blend-1)<1e-12&&t.bounded&&fabs(t.density-2.25/(6*cell))<1e-18&&fabs(t.veil-sqrt(3.0)/(6*cell))<1e-18);
            t=gp_haze_tune(radii[r],4*cell,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL); /* 2.25/524288 > 1/262144: capped, unchanged. */
            assert(t.density==sigma0&&fabs(t.veil-sqrt(3.0)/(4*cell))<1e-18);
            t=gp_haze_tune(radii[r],14*cell,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);
            assert(fabs(t.density-2.25/(14*cell))<1e-18&&fabs(t.veil-sqrt(3.0)/(14*cell))<1e-18);
            t=gp_haze_tune(radii[r],3*cell,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);assert(t.density==sigma0); /* Never denser. */
            t=gp_haze_tune(radii[r],6*cell,0,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);assert(t.density==0&&t.veil==0&&t.bounded);
            t=gp_haze_tune(radii[r],6*cell,1,0,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);assert(!t.bounded&&t.veil>0);
            t=gp_haze_tune(radii[r],0,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);assert(t.blend==0&&t.density==sigma0&&!t.bounded);
            t=gp_haze_tune(radii[r],6*cell,1,1,0,0);assert(t.density==sigma0&&t.veil==0&&t.bounded);
        }
        t=gp_haze_tune(sqrt(276736.*1048576),6*cell,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL); /* Halfway in log radius. */
        assert(fabs(t.blend-.5)<1e-12&&fabs(t.density-sigma0*sqrt((2.25/(6*cell))/sigma0))<1e-18&&fabs(t.veil-sqrt(1.5)/(6*cell))<1e-18);
    }
    {   /* Engine wiring: region cells, lattice grid and ceiling give the planes
         * relative to the camera at Unlocked; Further keeps today's frame. */
        u32(0x1300,917504);u32(0x1304,2359296);memory[0x130c]=7;memory[0x130d]=7;
        u32(0x536064,0x5000);u16(0x5008,7);u16(0x500a,7);u32(0x536028,196608);
        ranges=(GPWorldDiagnostics){0};u32(0x53dfd4,8388608);u32(0x53dfe8,8388608u*175/195);u32(0x53dff4,8388608);
        u32(0x53dff8,8388608);u32(0x53dffc,8388608u*175/195);
        gp_native_haze_prepare(1);
        assert(frame.bounded&&fabs(frame.density-2.25/(7*131072))<1e-12&&fabs(frame.veil-sqrt(3.0)/(7*131072))<1e-12);
        const gp_haze_frame bounded=frame;
        u32(0x53dfd4,276736);u32(0x53dfe8,248352);u32(0x53dff4,276736);u32(0x53dff8,276736);u32(0x53dffc,248352);
        gp_native_haze_prepare(1);assert(!frame.bounded&&frame.veil==0&&frame.density==1.f/262144);
        /* Walls are one cell inside the footprint; roof is the ceiling. */
        /* Camera at (42000, 12000, 0); region corner (917504, 2359296), 7 x 7 cells. */
        assert(bounded.dome[0]==917504+131072-42000&&bounded.dome[1]==917504+6*131072-42000);
        assert(bounded.dome[2]==2359296+131072&&bounded.dome[3]==2359296+6*131072&&bounded.dome[4]==196608-12000);
        u16(0x5008,2);u32(0x53dfd4,8388608);u32(0x53dfe8,8388608u*175/195);u32(0x53dff4,8388608);u32(0x53dff8,8388608);u32(0x53dffc,8388608u*175/195);
        gp_native_haze_prepare(1);assert(!frame.bounded&&frame.veil>0); /* Invalid lattice: sphere only. */
        memory[0x130c]=0;gp_native_haze_prepare(1);assert(!frame.bounded&&frame.veil==0&&frame.density==1.f/262144); /* No footprint. */
        u32(0x536064,0);u32(0x536028,0);u32(0x1300,0);u32(0x1304,0);memory[0x130d]=0;
        u32(0x53dfd4,195000);u32(0x53dfe8,175000);u32(0x53dff4,195000);
    }
    {   /* Lattice reveal and Haze-Matched (19 December 2026, docs/DOME-REVEAL-20261219.md).
         * 7 x 7 region, roof 196,608, player y 12,000. */
        const double H=196608,L=7*131072.;
        /* Set W1: near 0.10 L, far 0.36 L, vertical reach 0.75 H, so s = 0.36 L / 0.75 H. */
        const double N=GP_HAZE_REVEAL_NEAR*L,F=GP_HAZE_REVEAL_FAR*L,S=F/(GP_HAZE_REVEAL_ROOF*H);
        for(int k=0;k<5;k++){ /* Shader formula against the CPU reference: three horizontal, two vertical. */
            float c[3];assert(gp_haze_reveal_coefficients(L,H,GP_HAZE_REVEAL_NEAR,GP_HAZE_REVEAL_FAR,GP_HAZE_REVEAL_ROOF,c));
            assert(fabs(c[2]-S)<1e-5*S);
            const double rel[5][3]={{N,0,0},{0,0,-(N+F)/2},{F*.6,0,F*.8},{0,GP_HAZE_REVEAL_ROOF*H,0},{0,.5*H,0}};
            const double want[5]={0,.5,1,1,-1};
            double d=sqrt(rel[k][0]*rel[k][0]+(double)c[2]*c[2]*rel[k][1]*rel[k][1]+rel[k][2]*rel[k][2]);
            double u=d*c[0]+c[1];u=u<0?0:u>1?1:u;u=u*u*(3-2*u);
            double ref=gp_haze_reveal_hidden(rel[k],L,H,GP_HAZE_REVEAL_NEAR,GP_HAZE_REVEAL_FAR,GP_HAZE_REVEAL_ROOF);
            if(want[k]>=0)assert(fabs(u-want[k])<1e-5&&fabs(ref-want[k])<1e-6); /* Float coefficients: about 1e-7. */
            else{double v=(.5*H*S-N)/(F-N);v=v*v*(3-2*v);assert(fabs(u-v)<1e-5&&fabs(ref-v)<1e-6&&ref>.5&&ref<.6);} /* Half height overhead: about 45 % present. */
        }
        { float c[3];assert(!gp_haze_reveal_coefficients(0,H,.1,.36,.75,c)&&c[0]==0&&c[2]==0);
          assert(!gp_haze_reveal_coefficients(L,0,.1,.36,.75,c)&&!gp_haze_reveal_coefficients(L,H,.36,.36,.75,c)&&!gp_haze_reveal_coefficients(L,H,.1,.36,0,c)); }
        assert(fabs(gp_haze_match_radius(L,3.0,.05)-L*sqrt(log(20.)/3))<1e-6&&isinf(gp_haze_match_radius(L,0,.05)));
        assert(isinf(gp_haze_match_radius(0,3,.05))&&isinf(gp_haze_match_radius(L,3,1))&&isinf(gp_haze_match_radius(L,3,0)));
        u32(0x1300,917504);u32(0x1304,2359296);memory[0x130c]=7;memory[0x130d]=7;
        u32(0x536064,0x5000);u16(0x5008,7);u16(0x500a,7);u32(0x536028,196608);
        ranges=(GPWorldDiagnostics){.selected_far=8388608};
        u32(0x53dfd4,8388608);u32(0x53dfe8,8368608);u32(0x53dff4,8388608);u32(0x53dff8,8388608);u32(0x53dffc,8368608);
        gp_native_haze_configure(2);gp_native_haze_prepare(1);
        float c[3];gp_haze_reveal_coefficients(L,H,GP_HAZE_REVEAL_NEAR,GP_HAZE_REVEAL_FAR,GP_HAZE_REVEAL_ROOF,c);
        assert(frame.reveal[0]==c[0]&&frame.reveal[1]==c[1]&&frame.reveal[2]==c[2]&&frame.horizon==0&&published_match==0);
        assert(published_reveal==(uint32_t)ceil(GP_HAZE_REVEAL_FAR*L)+2048&&published_player[1]==12000&&published_stretch==c[2]);
        gp_native_haze_configure(0);memory[0x504fdc]=0;gp_native_haze_prepare(1); /* Haze Off: nothing to blend into, whole lattice. */
        assert(frame.reveal[0]==0&&frame.reveal[1]==0&&frame.reveal[2]==0&&!published_reveal);
        gp_native_haze_configure(2);gp_native_haze_prepare(1);assert(frame.reveal[0]==0&&!published_reveal); /* Game haze flag off. */
        memory[0x504fdc]=1;gp_native_haze_configure(0);gp_native_haze_prepare(1);assert(frame.reveal[0]==0&&!published_reveal); /* Mode Off alone. */
        gp_native_haze_configure(1);gp_native_haze_prepare(1);assert(frame.reveal[0]==c[0]&&published_reveal); /* Original. */
        /* A legacy driver that cannot run the haze programs: no fade, so no panel skip and no cull either. */
        gp_native_haze_configure(2);legacy=1;gp_native_haze_prepare(1);assert(!published_reveal&&!published_match&&published_stretch==0);legacy=0;
        gp_native_haze_configure(2);
        u32(0x53dfd4,276736);u32(0x53dfe8,248352);gp_native_haze_prepare(1); /* Further: unchanged. */
        assert(frame.reveal[0]==0&&frame.reveal[1]==0&&frame.reveal[2]==0&&!published_reveal&&!published_match&&frame.horizon==0);
        /* Furthest set D: fade 0.45 L to 0.60 L, background to the Unlocked radius. */
        world_options.draw_mode=GP_WORLD_UNLIMITED;world_options.haze_matched=1;world_options.draw_units=8388608;
        u32(0x53dfd4,8388608);u32(0x53dfe8,8368608);gp_native_haze_prepare(1);
        const double start=L*sqrt(log(1/.545)/3),end=L*sqrt(log(1/.34)/3);
        assert(fabs(frame.fade_start-start)<1&&fabs(frame.fade_end-end)<1&&frame.horizon==8388608);
        assert(published_match==(uint32_t)(ceil(frame.fade_end)+20000)||published_match==(uint32_t)(ceil(end)+20000));
        assert(fabs(frame.density-2.25/L)<1e-12&&fabs(frame.veil-sqrt(3.0)/L)<1e-12&&frame.bounded&&frame.reveal[0]==c[0]);
        const uint32_t cull=published_match;u32(0x53dfd4,cull);u32(0x53dfe8,cull-20000); /* As 0x49279C applies it. */
        gp_native_haze_prepare(1);assert(published_match==cull&&frame.horizon==8388608&&fabs(frame.fade_end-end)<1);
        assert(fabs(frame.veil-sqrt(3.0)/L)<1e-12&&frame.reveal[0]==c[0]); /* Still the Unlocked model. */
        u32(0x53dfd4,8388608);u32(0x53dfe8,8368608);
        gp_native_haze_configure(0);gp_native_haze_prepare(1);assert(published_match==cull&&!published_reveal&&!frame.veil);
        gp_native_haze_configure(1);gp_native_haze_prepare(1);assert(published_match==cull&&published_reveal&&!frame.veil);
        gp_native_haze_configure(2);ranges.selected_far=276736;gp_native_haze_prepare(1);assert(!published_match); /* Camera not Unlocked. */
        world_options=(GPWorldOptions)GP_WORLD_OPTIONS_DEFAULT;ranges=(GPWorldDiagnostics){0};
        u32(0x536064,0);u32(0x536028,0);u32(0x1300,0);u32(0x1304,0);memory[0x130c]=0;memory[0x130d]=0;
        u32(0x53dfd4,195000);u32(0x53dfe8,175000);u32(0x53dff4,195000);
    }
    /* Menu mode transitions must retain radial distance but never atmospheric
     * colour in Original/Off, including switching back from Atmospheric. */
    u32(0x53dff8,195000);u32(0x53dffc,175000);
    for(int repeat=0;repeat<2;repeat++)for(int mode=2;mode>=0;mode--){
        gp_native_haze_configure(mode);gp_native_haze_prepare(1);
        assert(frame.radial&&gp_native_distance_active());
        assert((frame.density>0)==(mode==2));
        assert(gp_native_haze_replaced()==(mode!=1));
    }
    puts("PASS scene colour ownership, invalid/unloaded scene, original/OFF gates, 2000 density integrals; five live draw-distance ranges and dome-relative height; dome bound, squared veil and long-range tuning rule; lattice reveal and Haze-Matched radius");
}
