/* The dome lattice on the graphics card: the distance reveal
 * (docs/DOME-REVEAL-20261219.md) and the High pulse
 * (docs/SURFACE-SHADING.md#dome), over both routes that bring engine faces to
 * the renderer. A wall of lattice stands square across the view, so every
 * pixel's distance and height are known, and the picture is compared with the
 * same sums made here. */
#include "native_render.h"
#include "haze_model.h"
#include "../../shared/surface_shading.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { W=320, H=240, TEXELS=50, FOCAL=320 };
static const float FAR_DEPTH=32768,CAMERA_Y=130000,WALL=100000;
static unsigned char pixels[W*H*3];
static float black[3];
/* The wall's place relative to the camera at a pixel's centre. */
static void place(double x,double y,double at[3]){
    at[0]=(x-W/2)*2/FOCAL*WALL;at[1]=(H/2-y)*2/FOCAL*WALL;at[2]=WALL;
}
static void wall(uint32_t texture,int fans){
    const float z=WALL/16,depth=FAR_DEPTH/(FAR_DEPTH-1)*(1-1/z);
    gp_render_vertex v[4]={{0,0,depth,16/WALL,0,0,{255,255,255,255}},{W,0,depth,16/WALL,1,0,{255,255,255,255}},
        {W,H,depth,16/WALL,1,1,{255,255,255,255}},{0,H,depth,16/WALL,0,1,{255,255,255,255}}};
    const gp_render_material m={.blend=GP_BLEND_ALPHA_ONE,.depth_test=1,.world_haze=1};
    const uint32_t corners[]={0,1,2,0,2,3};const uint8_t fog[3]={0};
    if(fans){const gp_render_fan f={v,4};assert(gp_render_draw_fans(&m,texture,&f,1,1,fog));}
    else assert(gp_render_draw_material(&m,texture,v,4,corners,6,1,fog));
}
static void picture(const gp_haze_frame *f,uint32_t texture,int fans,int scope,uint32_t clock){
    gp_render_surface_clock(clock);
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black)&&gp_render_haze_set(f));
    gp_render_dome_scope(scope);wall(texture,fans);gp_render_dome_scope(0);
    assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&gp_render_read_rgb(pixels,sizeof pixels));
}
static double smooth(double a,double b,double x){x=(x-a)/(b-a);x=x<0?0:x>1?1:x;return x*x*(3-2*x);}
/* docs/SURFACE-SHADING.md#dome: the height is that of the texel's centre. */
static double pulse(int y,uint32_t clock){
    const double centre=(floor((y+.5)/H*TEXELS)+.5)/TEXELS*H;double at[3];place(W/2,centre,at);
    double x=4*fmax(0,sin((CAMERA_Y+at[1])/9000-clock*.0009));const double step=floor(x);
    return 1+SURFACE_DOME_PULSE*(step+smooth(.4,.6,x-step))/4;
}
static void check(SDL_Window *window,const char *elements,int red){
    assert(setenv("GP_SURFACE",elements,1)==0&&gp_render_open(window));
    const int pulses=strstr(elements,"dome")!=NULL;
    static uint8_t image[TEXELS*TEXELS*4];
    for(int i=0;i<TEXELS*TEXELS;i++){image[i*4]=(uint8_t)red;image[i*4+1]=image[i*4+2]=0;image[i*4+3]=255;}
    const uint32_t texture=gp_render_texture_rgba(TEXELS,TEXELS,image,sizeof image,0);
    assert(texture&&gp_render_texture_surface(texture,SURFACE_CLASS_DOME));
    /* Clear air: only the reveal and the pulse can change the lattice. */
    gp_haze_frame f={.camera_y=CAMERA_Y,.origin_x=W/2,.origin_y=H/2,.focal_x=FOCAL,.focal_y=FOCAL,.near_depth=1,.far_depth=FAR_DEPTH,
        .ceiling=65536,.fade_start=800000,.fade_end=900000,.radial=1};
    f.inverse[0]=f.inverse[4]=f.inverse[8]=1;
    for(int fans=0;fans<2;fans++){
        /* The pulse, at four times of its cycle. */
        for(unsigned t=0;t<4;t++){
            const uint32_t clock=1000+t*1745;double low=9,high=0;int wrong=0;
            picture(&f,texture,fans,1,clock);
            for(int y=0;y<H;y++){
                const double got=pixels[(y*W+W/2)*3],want=red*(pulses?pulse(y,clock):1);
                if(fabs(got-want)>1.5){if(!wrong++)fprintf(stderr,"pulse %s fans=%d clock=%u y=%d got %.0f want %.1f\n",elements,fans,clock,y,got,want);}
                low=fmin(low,got/red);high=fmax(high,got/red);
            }
            assert(!wrong);
            /* The wall is 2.6 waves high: at any moment it shows crest and rest. */
            assert(pulses?high>1.2&&low<1.01:high==low);
        }
        /* The reveal: full near the player, gone at the far distance. */
        gp_haze_frame g=f;const double L=400000,roof=262144;
        assert(gp_haze_reveal_coefficients(L,roof,GP_HAZE_REVEAL_NEAR,GP_HAZE_REVEAL_FAR,GP_HAZE_REVEAL_ROOF,g.reveal));
        for(int scope=0;scope<2;scope++){
            const uint32_t clock=1000;int wrong=0,faded=0;
            picture(&g,texture,fans,scope,clock);
            for(int y=0;y<H;y+=3)for(int x=0;x<W;x+=3){
                double at[3];place(x+.5,y+.5,at);
                const double hidden=scope?gp_haze_reveal_hidden(at,L,roof,GP_HAZE_REVEAL_NEAR,GP_HAZE_REVEAL_FAR,GP_HAZE_REVEAL_ROOF):0;
                const double got=pixels[(y*W+x)*3],want=red*(pulses?pulse(y,clock):1)*(1-hidden);
                if(fabs(got-want)>1.5){if(!wrong++)fprintf(stderr,"reveal %s fans=%d scope=%d at %d,%d got %.0f want %.1f\n",elements,fans,scope,x,y,got,want);}
                faded+=hidden>.9;
            }
            assert(!wrong&&(!scope||faded>500));
        }
    }
    assert(gp_render_texture_release(texture));gp_render_close();
    printf("PASS dome lattice, elements %s: packets and fans take the same reveal%s\n",elements,pulses?" and the pulse climbs the wall":"");
}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    /* GP_TEST_LEGACY: the renderer for older cards, which has the reveal and the
     * map light but no element that is drawn per pixel. */
    const int legacy=getenv("GP_TEST_LEGACY")!=NULL;
    if(legacy){gp_render_legacy_configure(1);gp_render_legacy_effects_configure(1);}
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Dome lattice pixels",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window);
    /* Original, Low, Medium and High as the game draws them, then the pulse alone and
     * beside an element that shares its position. */
    check(window,"off",160);check(window,"lamps",160);
    if(legacy){SDL_DestroyWindow(window);SDL_Quit();return 0;}
    check(window,"lamps,hold",160);check(window,"lamps,hold,dome,smoke",160);
    check(window,"dome",160);check(window,"metal,edge,dome",160);
    SDL_DestroyWindow(window);SDL_Quit();return 0;
}
