/* Pixel checks of the Remastered flight blur (docs/FLIGHT-BLUR.md): camera
 * motion from the world's depth, the tile reduction and trailing gather shared
 * with the sequel, the speed-scaled shutter, the impact boost, the damped turn
 * and the player's craft kept sharp. The gather jitters its sample times per
 * pixel, so a trail is averaged down a column and compared with the mean of
 * the same jittered estimate, computed here exactly. Most checks run at Blur
 * Intensity 50 %, the 10 December 2026 strength; the default 100 % doubles it.
 * Usage: flight-shutter-pixels-test [MSAA samples] [SMAA 0|1] */
#include "native_render.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=320,H=240, X=104,TOP=90,WIDTH=48,HEIGHT=60, SECOND=200, DT=20 };
static uint8_t sharp[W*H*3],sharp2[W*H*3],image[W*H*3];
static unsigned checks;
static void check(int value,const char *why){
    if(!value){fprintf(stderr,"FAIL %s\n",why);exit(1);}
    checks++;
}
static void near(double got,double expected,double tolerance,const char *why){
    if(fabs(got-expected)>tolerance){fprintf(stderr,"FAIL %s: got %.2f, expected %.2f\n",why,got,expected);exit(1);}
    checks++;
}
/* Eye-space depth (pose units) of the boxes: at full speed, 700 units in
 * 20 ms with a 10 ms shutter, they travel 160 * 700 * 0.5 / z = 6 pixels
 * at Blur Intensity 50 %. */
static const double Z=56000./6,TRAVEL=6;
static double travel=TRAVEL; /* the trail length the current check expects */
static float depth_at(double z){ /* planes: 16 * near and 16 * far */
    return (float)((1/160.-1/z)/(1/160.-1/16000.));
}
static void box(int x,int y,int width,int height,float depth,unsigned red,unsigned green,unsigned blue,int hud){
    gp_render_vertex v[4]={{x,y,depth,1},{x+width,y,depth,1},{x+width,y+height,depth,1},{x,y+height,depth,1}};
    const uint32_t indices[]={0,1,2,0,2,3};
    const uint8_t fog[]={0,0,0};
    gp_render_material m={.blend=GP_BLEND_OFF,.depth_test=!hud,.depth_write=!hud};
    for(int i=0;i<4;i++){v[i].rgba[0]=red;v[i].rgba[1]=green;v[i].rgba[2]=blue;v[i].rgba[3]=255;}
    check(gp_render_draw_material(&m,0,v,4,indices,6,1,fog),"draw");
}
/* A red box over the black sky, a blue one when `second`, then the HUD. */
static void frame(const gp_shutter_pose *pose,uint8_t *out,int second){
    const float black[]={0,0,0};
    check(gp_render_begin(GP_RENDER_GAME,W,H,black),"begin");
    box(X,TOP,WIDTH,HEIGHT,depth_at(Z),220,0,0,0);
    if(second)box(SECOND,TOP,24,HEIGHT,depth_at(Z),0,0,220,0);
    gp_render_shutter_pose(pose);
    check(gp_render_bloom_world_end(),"world end");
    box(X,108,24,24,0,0,255,0,1);
    check(gp_render_end()&&gp_render_read_rgb(out,sizeof image),"read");
}
static int same(const uint8_t *a,const uint8_t *b){return !memcmp(a,b,sizeof image);}
/* Mean of one channel over the boxes' rows at column x. */
static double column(const uint8_t *p,int x,int channel){
    double sum=0;
    for(int y=TOP+5;y<TOP+HEIGHT-5;y++)sum+=p[(y*W+x)*3+channel];
    return sum/(HEIGHT-10);
}
static double spill(const uint8_t *p){ /* red outside the box, both sides */
    double sum=0;
    for(int x=X-10;x<X;x++)sum+=column(p,x,0);
    for(int x=X+WIDTH;x<X+WIDTH+10;x++)sum+=column(p,x,0);
    return sum;
}
/* The gather's samples for the fastest nearby trail, and its trailing
 * exposure (weight 1 - t, t = 0 at the presented pose) with `count` samples
 * at (i + j) / count, averaged over the jitter j. at(t, x) is the colour at t. */
static int samples(double length){double n=ceil(length/2.5);return n<3?3:n>24?24:(int)n;}
static double exposure(int count,double (*at)(double,double),double x){
    const int steps=4000;double mean=0;
    for(int k=0;k<steps;k++){
        double j=(k+.5)/steps,sum=0,total=0;
        for(int i=0;i<count;i++){double t=(i+j)/count;sum+=(1-t)*at(t,x);total+=1-t;}
        mean+=sum/total;
    }
    return mean/steps;
}
/* The box moved `travel` pixels right: pixel x shows it at time t when
 * x + 0.5 + travel * t lies inside [X, X + WIDTH). */
static double red_at(double t,double x){double p=x+.5+travel*t;return p>=X&&p<X+WIDTH?220:0;}
static void yaw(gp_shutter_pose *p,double angle){
    const int16_t c=(int16_t)lround(cos(angle)*16384),s=(int16_t)lround(sin(angle)*16384);
    const int16_t basis[9]={c,0,s,0,16384,0,(int16_t)-s,0,c};
    memcpy(p->basis,basis,sizeof basis);
}
/* Release and recreate the shutter across real frame boundaries. Alternate
 * drawable sizes and sample configurations while a native image is live. */
static void lifecycle(SDL_Window *window,gp_render_options selected,gp_shutter_pose pose){
    const float black[]={0,0,0};
    const uint8_t red[]={255,0,0,255},green[]={0,255,0,255};
    const gp_render_vertex quad[]={
        {0,0,.5f,1,0,0,{255,255,255,255}},{W,0,.5f,1,1,0,{255,255,255,255}},
        {W,H,.5f,1,1,1,{255,255,255,255}},{0,H,.5f,1,0,1,{255,255,255,255}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    uint32_t previous=0;
    for(unsigned i=0;i<32;i++){
        uint32_t handle=gp_render_texture_rgba(1,1,red,sizeof red,GP_SAMPLE_NEAREST);
        check(handle&&handle!=previous,"texture creation or generation");
        gp_render_options next=selected;
        if(i%2)next.msaa=next.smaa=0;
        check(gp_render_update(&next),"change graphics options");
        int w=i%4<2?W:W/2,h=i%4<2?H:H/2;
        SDL_SetWindowSize(window,w,h);
        for(int enabled=0;enabled<=1;enabled++){
            gp_render_shutter_enable(enabled);
            if(enabled)check(gp_render_texture_update_rgba(handle,1,1,green,sizeof green),"update native image");
            check(gp_render_begin(GP_RENDER_GAME,W,H,black),"lifecycle begin");
            gp_render_info info;
            check(gp_render_get_info(&info)&&info.drawable_width==w&&info.drawable_height==h&&
                  info.samples==next.msaa,"lifecycle dimensions or samples");
            check(gp_render_draw(GP_RENDER_OPAQUE,handle,quad,4,indices,6),"draw native image");
            pose.time_ms+=DT;pose.mission=i;
            gp_render_shutter_pose(&pose);
            check(gp_render_bloom_world_end()&&gp_render_end(),"lifecycle composite");
            check(gp_render_shutter_enabled()==enabled,"shutter unexpectedly unavailable");
            check(gp_render_read_rgb(image,(size_t)w*h*3),"lifecycle readback");
            uint8_t *pixel=image+(h/2*w+w/2)*3;
            check(pixel[enabled]>250&&pixel[1-enabled]<5,"native texture lost across shutter allocation");
        }
        check(gp_render_texture_release(handle),"release native image");
        previous=handle;
    }
}
static void run(unsigned msaa,int smaa){
    gp_render_options options={.msaa=msaa,.smaa=smaa,.anisotropy=1};
    check(gp_render_configure(&options)&&gp_render_prepare_window(),"configure");
    SDL_Window *window=SDL_CreateWindow("Private shutter fixture",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    check(window&&gp_render_open(window),"open");
    gp_shutter_pose p={.basis={16384,0,0,0,16384,0,0,0,16384},.focal_x=320,.focal_y=320,
        .origin_x=160,.origin_y=120,.near_z=10,.far_z=1000,.player=1,.health=5001,.time_ms=1000};
    gp_render_shutter_intensity(50);
    gp_render_shutter_enable(0);frame(&p,sharp,0);frame(&p,sharp2,1);
    gp_render_shutter_enable(1);frame(&p,image,0);check(same(sharp,image),"the first pose blurred");
    p.time_ms+=DT;frame(&p,image,0);check(same(sharp,image),"a still eye blurred");
    /* OEM flight renders auxiliary phase frames between complete worlds. */
    const float black[]={0,0,0};
    check(gp_render_begin(GP_RENDER_FRONTEND,W,H,black)&&gp_render_end(),"auxiliary frame");
    /* Hovering, 2,000 units a second: the 4 ms shutter moves the box 0.14
     * pixels, below the half pixel where the blur starts. */
    p.time_ms+=DT;p.position[0]-=40;frame(&p,image,0);check(same(sharp,image),"hovering blurred");
    /* Full speed: the box trails 6 pixels behind its left edge. */
    p.time_ms+=DT;p.position[0]-=700;frame(&p,image,0);
    const double tolerance=smaa?20:8; /* SMAA smooths the finished trail */
    for(int x=X-3;x<X;x++)near(column(image,x,0),exposure(samples(TRAVEL),red_at,x),tolerance,"trail behind the box");
    check(column(image,X-3,0)<column(image,X-1,0),"the trail does not fade away from the box");
    check(column(image,X-8,0)<1,"the trail reached past the box's travel");
    near(column(image,X+WIDTH-2,0),exposure(samples(TRAVEL),red_at,X+WIDTH-2),tolerance,"leading edge exposure");
    check(column(image,X+WIDTH,0)<1,"the box trailed ahead of its motion");
    check(column(image,140,0)>=218,"the box's interior changed");
    check(column(image,20,0)==0&&column(image,300,0)==0,"still sky away from the box changed");
    /* The HUD's interior: SMAA, which runs after it, may touch its outline. */
    for(int y=109;y<131;y++)check(!memcmp(sharp+(y*W+X+1)*3,image+(y*W+X+1)*3,22*3),"the HUD was blurred");
    const double full=spill(image);
    /* 20,000 units a second: an 8.2 ms shutter and a 2.8 pixel trail. An
     * edge trails only where it moves over 2 pixels against what lies behind. */
    p.time_ms+=DT;p.position[0]-=400;frame(&p,image,0);
    const double slower=spill(image);
    check(slower>0&&slower<full*.75,"the trail does not grow with speed");
    /* A 10 % hit at the same speed opens the shutter towards 19 ms. */
    p.time_ms+=DT;p.position[0]-=400;p.health-=500;frame(&p,image,0);
    const double hit=spill(image);
    check(hit>slower*1.5,"a hit did not lengthen the trail");
    if(getenv("GP_FIXTURE_TRACE"))fprintf(stderr,"spill: full %.1f slower %.1f hit %.1f\n",full,slower,hit);
    /* Without a usable previous pose nothing blurs (and the hit is forgotten). */
    p.time_ms+=DT;frame(NULL,image,0);check(same(sharp,image),"a frame without a pose blurred");
    p.time_ms+=DT;p.position[0]-=700;frame(&p,image,0);check(same(sharp,image),"the first pose after a gap blurred");
    p.time_ms+=500;p.position[0]-=700;frame(&p,image,0);check(same(sharp,image),"a stall blurred");
    p.time_ms+=DT;p.position[2]+=1048576;frame(&p,image,0);check(same(sharp,image),"a camera cut blurred");
    gp_render_shutter_enable(0);gp_render_shutter_enable(1);
    p.time_ms+=DT;p.position[0]-=700;frame(&p,image,0);check(same(sharp,image),"the first pose after a toggle blurred");
    /* Blur Intensity scales every displacement: at 100 %, the default, full
     * speed trails 12 pixels (the longest is 14.4 at 240 rows) and hovering
     * stays sharp; at 25 % it trails 3 pixels. */
    gp_render_shutter_intensity(100);
    p.time_ms+=DT;p.position[0]-=40;frame(&p,image,0);check(same(sharp,image),"hovering blurred at full intensity");
    p.time_ms+=DT;p.position[0]-=700;frame(&p,image,0);travel=2*TRAVEL;
    for(int x=X-11;x<X;x+=2)near(column(image,x,0),exposure(samples(travel),red_at,x),tolerance,"trail at full intensity");
    check(column(image,X-14,0)<1,"the trail reached past its length at full intensity");
    const double strongest=spill(image);
    gp_render_shutter_intensity(25);
    p.time_ms+=DT;p.position[0]-=700;frame(&p,image,0);travel=TRAVEL/2;
    for(int x=X-2;x<X;x++)near(column(image,x,0),exposure(samples(travel),red_at,x),tolerance,"trail at 25 % intensity");
    check(column(image,X-5,0)<1&&spill(image)<full*.75&&full<strongest*.75,"the trail does not follow the intensity");
    gp_render_shutter_intensity(50);travel=TRAVEL;
    /* The player's craft: its mesh bounds enclose the red box (eye x -3267
     * to -467, y -1750 to 1750, z 9333) and keep it sharp. The blue box is
     * world and still trails. */
    const int32_t centre[3]={-1867,0,(int32_t)lround(Z)};
    const int16_t low[3]={-1500,-1850,-300},high[3]={1500,1850,300},identity[9]={16384,0,0,0,16384,0,0,0,16384};
    memcpy(p.craft_basis,identity,sizeof identity);memcpy(p.craft_low,low,sizeof low);memcpy(p.craft_high,high,sizeof high);
    for(int i=0;i<3;i++)p.craft[i]=p.position[i]+centre[i];
    p.time_ms+=DT;frame(&p,image,1);
    p.time_ms+=DT;p.position[0]-=700;p.craft[0]-=700;frame(&p,image,1);
    for(int y=0;y<H;y++)check(!memcmp(sharp2+y*W*3,image+y*W*3,(SECOND-20)*3),"the player's craft was blurred");
    near(column(image,SECOND-1,2),exposure(samples(TRAVEL),red_at,X-1),tolerance,"the world beside the craft lost its trail");
    memset(p.craft_low,0,sizeof p.craft_low);memset(p.craft_high,0,sizeof p.craft_high);
    /* A turn while hovering blurs only part of the turn (a 4 ms shutter, 35 %
     * of the turn); a hit lets the whole turn blur through a longer shutter. */
    p.time_ms+=DT;frame(&p,image,0);
    p.time_ms+=DT;yaw(&p,.25);frame(&p,image,0);
    const double turn=spill(image);
    check(turn>0,"a turn did not blur");
    p.time_ms+=DT;yaw(&p,.5);p.health-=500;frame(&p,image,0);
    if(getenv("GP_FIXTURE_TRACE"))fprintf(stderr,"spill: turn %.1f turn with a hit %.1f\n",turn,spill(image));
    check(spill(image)>turn*1.5,"a hit did not let the whole turn blur");
    lifecycle(window,options,p);
    gp_render_close();SDL_DestroyWindow(window);
    printf("PASS msaa=%u smaa=%d: %u checks of still, hover, speed, trail, hit, HUD, gap, stall, cut, toggle, intensity, craft, turn and resource lifecycle\n",msaa,smaa,checks);
}
int main(int argc,char **argv){
    if(SDL_Init(SDL_INIT_VIDEO)){fprintf(stderr,"%s\n",SDL_GetError());return 1;}
    unsigned msaa=argc>1?(unsigned)atoi(argv[1]):0;int smaa=argc>2?atoi(argv[2]):0;
    run(msaa,smaa);SDL_Quit();return 0;
}
