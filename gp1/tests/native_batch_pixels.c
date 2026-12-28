#include "native_render.h"
#include "../../shared/surface_shading.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#define setenv(name,value,overwrite) ((void)(overwrite), _putenv_s(name,value))
#define unsetenv(name) _putenv_s(name, "")
#endif
#include <string.h>

enum { W=80,H=60,FRAMES=11 };
static const float black[3]={0,0,0};
static const uint8_t no_fog[3]={0,0,0};
/* Bit 0 disables adjacent-material batching; bit 1 disables ordered streaming. */
static uint8_t captures[4][FRAMES][W*H*3];
static gp_render_material opaque={GP_BLEND_OFF,0,0,0,0,0};
static gp_render_material alpha={GP_BLEND_ALPHA,0,0,0,0,0};
static gp_render_material flat={GP_BLEND_OFF,0,0,0,1,0};
static gp_render_material affine={GP_BLEND_OFF,0,0,0,0,1};

static void quad(const gp_render_material *material,uint32_t texture,
                 int x0,int y0,int x1,int y1,uint8_t red,uint8_t green,uint8_t blue,uint8_t opacity){
    const gp_render_vertex v[]={
        {(float)x0,(float)y0,.5f,1,0,0,{red,green,blue,opacity}},
        {(float)x1,(float)y0,.5f,1,1,0,{red,green,blue,opacity}},
        {(float)x1,(float)y1,.5f,1,1,1,{red,green,blue,opacity}},
        {(float)x0,(float)y1,.5f,1,0,1,{red,green,blue,opacity}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    assert(gp_render_draw_material(material,texture,v,4,indices,6,1,no_fog));
}
static void triangle_packet(const gp_render_material *material,size_t vertices,
                            size_t indices,uint8_t red,uint8_t green,uint8_t blue){
    gp_render_vertex *v=malloc(vertices*sizeof *v);
    uint32_t *ix=malloc(indices*sizeof *ix);
    assert(v&&ix&&vertices>=3&&indices%3==0);
    const gp_render_vertex corners[]={
        {25,10,.5f,1,0,0,{red,green,blue,255}},
        {65,10,.5f,1,1,0,{red,green,blue,255}},
        {45,50,.5f,1,0,1,{red,green,blue,255}}};
    for(size_t i=0;i<vertices;i++)v[i]=corners[i%3];
    /* Padding is degenerate; the final triangle is the visible packet. */
    for(size_t i=0;i<indices;i++)ix[i]=i<indices-3?0:(uint32_t)(i-(indices-3));
    assert(gp_render_draw_material(material,0,v,vertices,ix,indices,1,no_fog));
    free(ix);free(v);
}
/* Resident runs (12 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#resident-runs):
 * the same faces as runs of fans (gp_render_draw_fans) or one
 * gp_render_draw_material each. 2,600 faces of three and four corners cross
 * the batch's vertex cap; the first run joins a batch opened by an equal
 * quad, another texture interrupts, and a fogged translucent run follows. */
enum { FAN_FACES=2600 };
static gp_render_vertex fan_corners[FAN_FACES][4];
static void fan_faces(int as_fans,uint32_t texture_a,uint32_t texture_b){
    static const uint32_t fan[6]={0,1,2,0,2,3};
    const uint8_t fog_color[]={20,30,220};
    unsigned seed=12345;
    for(unsigned f=0;f<FAN_FACES;f++)for(unsigned c=0;c<4;c++){
        seed=seed*1103515245u+12345u;
        const float x=(float)(5+(seed>>8)%70),y=(float)(5+(seed>>16)%50);
        fan_corners[f][c]=(gp_render_vertex){x,y,.5f,1,(float)(c&1),(float)(c>>1),
            {(uint8_t)(seed>>4),(uint8_t)(seed>>12),(uint8_t)(seed>>20),(uint8_t)(128+(seed>>25))}};
    }
    quad(&opaque,texture_a,2,2,10,10,90,90,90,255);
    for(unsigned f=0;f<FAN_FACES;){
        const int translucent=f>=2400;
        const gp_render_material *m=translucent?&alpha:&opaque;
        const float visibility=translucent?.4f:1;const uint8_t *fog=translucent?fog_color:no_fog;
        if(f==64)quad(&opaque,texture_b,60,40,70,50,255,255,255,255);
        gp_render_fan run[64];size_t n=0;
        const unsigned end=f+64<=FAN_FACES?f+64:FAN_FACES;
        for(;f<end&&(f>=2400)==translucent;f++)run[n++]=(gp_render_fan){fan_corners[f],3u+(f&1)};
        if(as_fans)assert(gp_render_draw_fans(m,texture_a,run,n,visibility,fog));
        else for(size_t i=0;i<n;i++)
            assert(gp_render_draw_material(m,texture_a,run[i].vertices,run[i].count,fan,(run[i].count-2)*3,visibility,fog));
    }
}
static void end_capture(unsigned mode,unsigned frame){
    assert(gp_render_end());
    assert(gp_render_read_rgb(captures[mode][frame],sizeof captures[mode][frame]));
}
static const uint8_t *pixel(unsigned mode,unsigned frame,int x,int y){
    return captures[mode][frame]+((size_t)y*W+x)*3;
}
static void run(SDL_Window *window,unsigned mode){
    assert(setenv("GP_RENDER_BATCH",(mode&1)?"0":"1",1)==0);
    assert(setenv("GP_RENDER_STREAM",(mode&2)?"0":"1",1)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_open(window));
    gp_render_info before,after;assert(gp_render_get_info(&before));

    /* Same blend state and texture must retain submission order. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&alpha,0,10,10,50,50,255,0,0,128);
    quad(&alpha,0,10,10,50,50,0,0,255,128);
    end_capture(mode,0);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==2);
    assert(after.draw_calls-before.draw_calls==((mode&1)?2:1));
    const uint8_t *blend=pixel(mode,0,20,20);
    assert(blend[0]>40&&blend[2]>110);

    /* Creating, updating and releasing a texture each flush earlier draws. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,1,1,10,10,0,255,0,255);
    const uint8_t red[]={255,0,0,255},blue[]={0,0,255,255};
    uint32_t image=gp_render_texture_rgba(1,1,red,sizeof red,1);assert(image);
    quad(&opaque,image,10,10,35,50,255,255,255,255);
    assert(gp_render_texture_update_rgba(image,1,1,blue,sizeof blue));
    quad(&opaque,image,45,10,70,50,255,255,255,255);
    assert(gp_render_texture_release(image));
    uint8_t live[4];assert(gp_render_debug_color_at(20,20,live));
    assert(live[0]>250&&live[1]<5&&live[2]<5);
    end_capture(mode,1);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==5);
    assert(after.draw_calls-before.draw_calls==((mode&1)?5:4));
    const uint8_t *old=pixel(mode,1,20,20),*updated=pixel(mode,1,50,20);
    assert(old[0]>250&&old[2]<5&&updated[2]>250&&updated[0]<5);

    /* Suppressed packets never enter a batch; lines follow earlier triangles. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,10,10,30,40,255,0,0,255);
    gp_render_suppress_draws(1);
    quad(&opaque,0,10,10,30,40,0,255,0,255);
    assert(gp_render_suppressed_draws()==1);
    gp_render_suppress_draws(0);
    gp_render_vertex line[]={
        {45,20,.5f,1,0,0,{0,0,255,255}},
        {70,20,.5f,1,0,0,{0,0,255,255}}};
    assert(gp_render_lines_material(&opaque,line,2));
    float depth=0;assert(gp_render_debug_depth_at(20,20,&depth));
    assert(isfinite(depth));
    end_capture(mode,2);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==7);
    assert(after.draw_calls-before.draw_calls==((mode&1)?7:6));
    assert(pixel(mode,2,20,20)[0]>250&&pixel(mode,2,20,20)[1]<5);

    /* Exceed the bounded vertex batch and retain all logical packets. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<2050;i++)quad(&opaque,0,5,5,15,15,80,160,40,255);
    end_capture(mode,3);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==2057);
    assert(after.draw_calls-before.draw_calls==((mode&1)?2057:8));

    /* Different textures, fog, shade and UV modes must keep draw order across
     * lines and triangles, even when each state change ends a batch. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    const uint8_t white[]={255,255,255,255},green[]={0,255,0,255};
    uint32_t texture_a=gp_render_texture_rgba(1,1,white,sizeof white,0);
    uint32_t texture_b=gp_render_texture_rgba(1,1,green,sizeof green,0);
    assert(texture_a&&texture_b);
    quad(&opaque,texture_a,5,5,70,55,50,50,180,255);
    quad(&flat,texture_b,15,10,60,50,255,255,255,255);
    const gp_render_vertex fogged[]={
        {20,15,.5f,1,0,0,{255,0,0,192}},
        {65,15,.5f,1,1,0,{255,0,0,192}},
        {65,45,.5f,1,1,1,{255,0,0,192}},
        {20,45,.5f,1,0,1,{255,0,0,192}}};
    const uint32_t quad_indices[]={0,1,2,0,2,3};
    const uint8_t fog_color[]={20,30,220};
    assert(gp_render_draw_material(&alpha,texture_a,fogged,4,quad_indices,6,.4f,fog_color));
    gp_render_vertex cross[]={
        {10,30,.5f,1,0,0,{255,255,0,255}},
        {70,30,.5f,1,0,0,{255,255,0,255}}};
    assert(gp_render_lines_material(&opaque,cross,2));
    quad(&affine,texture_b,30,20,55,45,255,255,255,255);
    end_capture(mode,4);
    assert(pixel(mode,4,40,30)[1]>100);
    assert(gp_render_texture_release(texture_a));
    assert(gp_render_texture_release(texture_b));

    /* 2049 incompatible packets cross only the command cap (2048). */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<2049;i++)
        quad((i&1)?&opaque:&flat,0,25,15,65,45,(i&1)?0:180,(i&1)?200:0,0,255);
    end_capture(mode,5);
    assert(pixel(mode,5,40,30)[0]>100);

    /* 129 x 256 vertices cross the stream vertex cap (32768) while only
     * using 129 commands and 387 indices. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<129;i++)
        triangle_packet(&opaque,256,3,(i&1)?0:200,(i&1)?200:0,0);
    end_capture(mode,6);
    assert(pixel(mode,6,45,25)[0]>100);

    /* 164 x 600 indices cross the stream index cap (98304) with only
     * 656 vertices. Degenerate padding avoids unnecessary raster work. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<164;i++)
        triangle_packet(&opaque,4,600,(i&1)?0:200,(i&1)?200:0,0);
    end_capture(mode,7);
    assert(pixel(mode,7,45,25)[1]>100);

    /* A packet larger than the vertex stream follows a queued draw. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,20,5,70,55,200,0,0,255);
    triangle_packet(&opaque,32769,3,0,0,200);
    end_capture(mode,8);
    assert(pixel(mode,8,45,25)[2]>100);

    /* Runs of fans match one draw per face: packets, draws, triangles and pixels. */
    {
        const uint8_t white[]={255,255,255,255},green[]={0,255,0,255};
        uint32_t texture_a=gp_render_texture_rgba(1,1,white,sizeof white,0);
        uint32_t texture_b=gp_render_texture_rgba(1,1,green,sizeof green,0);
        assert(texture_a&&texture_b);
        gp_render_info one[2],two[2];
        assert(gp_render_get_info(&one[0])&&gp_render_begin(GP_RENDER_GAME,W,H,black));
        fan_faces(0,texture_a,texture_b);end_capture(mode,9);assert(gp_render_get_info(&one[1]));
        assert(gp_render_get_info(&two[0])&&gp_render_begin(GP_RENDER_GAME,W,H,black));
        fan_faces(1,texture_a,texture_b);end_capture(mode,10);assert(gp_render_get_info(&two[1]));
        assert(one[1].submitted_packets-one[0].submitted_packets==two[1].submitted_packets-two[0].submitted_packets);
        assert(one[1].submitted_packets-one[0].submitted_packets==FAN_FACES+2);
        assert(one[1].draw_calls-one[0].draw_calls==two[1].draw_calls-two[0].draw_calls);
        assert(one[1].triangles-one[0].triangles==two[1].triangles-two[0].triangles);
        assert(memcmp(captures[mode][9],captures[mode][10],sizeof captures[mode][9])==0);
        assert(gp_render_texture_release(texture_a));
        assert(gp_render_texture_release(texture_b));
    }

    /* A completed queue must not leak into the following clear frame. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    assert(gp_render_end());
    uint8_t empty[W*H*3];
    assert(gp_render_read_rgb(empty,sizeof empty));
    for(size_t i=0;i<sizeof empty;i++)assert(empty[i]==0);
    gp_render_close();
}
static void deferred_error(SDL_Window *window,int stream_enabled){
    assert(setenv("GP_RENDER_BATCH","1",1)==0);
    assert(setenv("GP_RENDER_STREAM",stream_enabled?"1":"0",1)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_open(window));
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,5,5,25,25,255,0,0,255); /* Valid; stays queued. */
    /* Inject GL_INVALID_ENUM before the queued flush, through the renderer's
     * own table. Called directly, the error fails the end at once; recorded
     * for the render thread, the frame's presentation reports it
     * (docs/RENDER-THREAD.md#errors; this fixture runs with no frame ahead). */
    gp_render_debug_inject_gl_error();
    if(gp_render_end())gp_render_present();
    assert(strstr(gp_render_error(),"OpenGL error"));
    assert(!gp_render_begin(GP_RENDER_GAME,W,H,black));
    assert(strstr(gp_render_error(),"Previous native batch submission failed"));
    gp_render_close();
    assert(gp_render_configure(&options)&&gp_render_open(window));
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    assert(gp_render_end());
    gp_render_close();
}
/* A white 4x4 image makes the actual scene shader's light directly
 * observable. Each texel spans 20 by 15 pixels. Compare protected classes
 * and Original bilinear against a ramp, and check dither in texture space. */
static void hold_pixels(SDL_Window *window,gp_render_filter filter){
    gp_render_options options={0,0,filter,1,0};
    assert(gp_render_configure(&options)&&gp_render_open(window));
    uint8_t white[4*4*4];memset(white,255,sizeof white);
    uint32_t image=gp_render_texture_rgba(4,4,white,sizeof white,0);assert(image);
    const gp_render_vertex v[]={
        {0,0,.5f,1,0,0,{12,6,3,255}},{W,0,.5f,1,1,0,{236,118,59,255}},
        {W,H,.5f,1,1,1,{236,118,59,255}},{0,H,.5f,1,0,1,{12,6,3,255}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    static const unsigned bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
    const int repeats=gp_render_surface_alternate_frames()==1?2:1;
    for(int frame=0;frame<SURFACE_CLASS_COUNT*repeats;frame++){
        const int k=frame/repeats,active=frame%repeats==0;
        assert(gp_render_texture_surface(image,k));
        assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
        assert(gp_render_draw_material(&opaque,image,v,4,indices,6,1,no_fog));
        end_capture(0,0);
        for(int y=0;y<H;y++)for(int x=0;x<W;x++){
            const uint8_t *p=pixel(0,0,x,y);
            double m=12+224*(x+.5)/W;
            if(active&&filter!=GP_RENDER_BILINEAR&&k>=SURFACE_CLASS_MATTE&&k<=SURFACE_CLASS_PANES){
                const int i=x/(W/4),j=y/(H/4);
                const double centre=(12+224*(i+.5)/4)/255.;
                const double u=(centre+((bayer[j][i]+.5)/16-.5)*.05)*10;
                const double f=floor(u),a=fmax(0,fmin(1,(u-f-.4)/.2));
                m=255*(f+a*a*(3-2*a))/10;
            }
            for(int c=0;c<3;c++)assert(fabs(p[c]-m/(1<<c))<=1);
        }
        if(repeats==2){
            assert(gp_render_surface_state()==active);
            gp_render_present();
        }
    }
    /* A flat tint must not be quantised. */
    assert(gp_render_texture_surface(image,SURFACE_CLASS_MATTE));
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,image,0,0,W,H,113,87,45,255);
    end_capture(0,0);
    for(int i=0;i<W*H;i++)assert(!memcmp(captures[0][0]+3*i,(uint8_t[]){113,87,45},3));
    assert(gp_render_texture_release(image));gp_render_close();
}

/* Two scenes per presentation, one state and one timer result. Delay the
 * consumer so a single "latest result" slot would lose most of the test.
 * Alternate flat, corner-lit and flat packets within a single draw. */
static void lamp_batch_pixels(SDL_Window *window){
    assert(setenv("GP_SURFACE","lamps,hold",1)==0);
    assert(setenv("GP_SURFACE_TIMERS","1",1)==0);
    assert(setenv("GP_RENDER_BATCH","1",1)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_open(window));
    uint8_t white[4*4*4];memset(white,255,sizeof white);
    uint32_t image=gp_render_texture_rgba(4,4,white,sizeof white,0);assert(image);
    assert(gp_render_texture_surface(image,SURFACE_CLASS_MATTE));
    const uint32_t indices[]={0,1,2,0,2,3};
    const gp_render_vertex v[]={
        {20,0,.5f,1,0,0,{12,6,3,255}},{60,0,.5f,.7f,1,0,{236,118,59,255}},
        {60,H,.5f,.7f,1,1,{236,118,59,255}},{20,H,.5f,1,0,1,{12,6,3,255}}};
    for(int i=0;i<10;i++){
        gp_render_info before,after;
        assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
        /* A standalone scene with a packet before the world begins. */
        quad(&flat,image,0,0,W,H,0,0,0,255);
        assert(gp_render_end());
        assert(gp_render_get_info(&before));
        assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
        assert(gp_render_surface_frame()==(unsigned)i+1);
        assert(gp_render_surface_state()==!(i&1));
        quad(&flat,image,0,0,20,H,113,87,45,255);
        if(!(i&1))gp_render_surface_corners(2);
        assert(gp_render_draw_material(&flat,image,v,4,indices,6,1,no_fog));
        gp_render_surface_corners(0);
        quad(&flat,image,60,0,W,H,53,91,122,255);
        assert(gp_render_bloom_world_end());
        end_capture(0,0);
        assert(gp_render_get_info(&after));
        assert(after.draw_calls-before.draw_calls==1);
        assert(!memcmp(pixel(0,0,10,30),(uint8_t[]){113,87,45},3));
        assert(!memcmp(pixel(0,0,70,30),(uint8_t[]){53,91,122},3));
        if(i&1)assert(pixel(0,0,55,30)[0]==12);
        else assert(pixel(0,0,55,30)[0]>150);
        gp_render_present();
    }
    double ms=0;
    int n=0,result;
    while((result=gp_render_world_gpu_ms(&ms))>0){
        assert(gp_render_world_gpu_frame()==(unsigned)n+1);
        assert(gp_render_world_gpu_state()==!(n&1)&&ms>=0);
        n++;
    }
    /* Readback synchronises each frame. The final presentation is open
     * until a subsequent begin. Older GL contexts may lack timer queries. */
    assert(result<0||n==9);
    printf("Surface lamps: mixed faces and %d complete timer results passed\n",n);
    assert(gp_render_texture_release(image));gp_render_close();
}

int main(void){
    /* Each presentation completes before the next step checks it. */
    assert(setenv("GP_RENDER_THREAD_AHEAD","0",1)==0);
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native batch pixels",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window);
    if(getenv("GP_SURFACE")&&!strcmp(getenv("GP_SURFACE"),"hold")){
        hold_pixels(window,GP_RENDER_NEAREST);
        hold_pixels(window,GP_RENDER_BILINEAR);
        /* Reopen and present on each iteration to check both programs,
         * including the uniform state when Hold resumes after a flat draw. */
        assert(setenv("GP_SURFACE_ALTERNATE","1",1)==0);
        hold_pixels(window,GP_RENDER_NEAREST);
        hold_pixels(window,GP_RENDER_BILINEAR);
        lamp_batch_pixels(window);
        puts("Surface hold: alternating on and off every presentation passed");
        SDL_DestroyWindow(window);SDL_Quit();
        puts("Surface hold: 4x4 dither, hue, classes, constant tint and Original bilinear passed");
        return 0;
    }
    for(unsigned mode=0;mode<4;mode++)run(window,mode);
    for(unsigned mode=1;mode<4;mode++)
        assert(memcmp(captures[0],captures[mode],sizeof captures[0])==0);
    deferred_error(window,1);
    deferred_error(window,0);
    SDL_DestroyWindow(window);SDL_Quit();
    puts("Native batch pixels: exact RGB equality across batch and stream modes, ordered states, independent caps, oversized packet, lifecycle and deferred error passed");
    puts("Native batch pixels: runs of fans equal one draw per face in packets, draws, triangles and pixels in every mode");
    return 0;
}
