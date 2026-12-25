#include "native_render.h"
#include "../../shared/opengl_version.h"
#include "engine_geometry.h"
#include "engine_texture.h"
#include "engine_quad_family.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static const uint32_t quad_indices[]={0,1,2,0,2,3};
static uint8_t engine_data[4096];
static void engine_word(uint32_t address,uint32_t value);
static uint32_t engine_tint[3]={255,255,255},engine_fog_enabled,engine_fog_amount,engine_alpha=128,engine_alpha_enabled=1;
static int engine_read(void *context,uint32_t address,void *out,size_t bytes){
    (void)context;
    const uint32_t state_addresses[]={0x53e01c,0x53e00c,0x53e004,0x579618,0x53e06e,0x579604,0x579608,0x53e0b8,0x588afc,0x588b00,0x5429d0,0x5429d4,0x53e010,0x5796a0};
    const uint32_t values[]={engine_tint[0],engine_tint[1],engine_tint[2],engine_fog_enabled,engine_fog_amount,engine_alpha_enabled,engine_alpha,2400,160,120,80,60,0,0};
    if(bytes==8&&(address==0x588afc||address==0x5429d0)){
        uint32_t first=address==0x588afc?160:80,second=address==0x588afc?120:60;
        for(unsigned j=0;j<4;j++){((uint8_t *)out)[j]=(uint8_t)(first>>(j*8));((uint8_t *)out)[j+4]=(uint8_t)(second>>(j*8));}
        return 1;
    }
    for(unsigned i=0;i<sizeof state_addresses/sizeof state_addresses[0];i++)if(bytes==4 && address==state_addresses[i]){uint8_t *b=out;for(unsigned j=0;j<4;j++)b[j]=(uint8_t)(values[i]>>(j*8));return 1;}
    if(address>sizeof engine_data || bytes>sizeof engine_data-address)return 0;
    memcpy(out,engine_data+address,bytes);return 1;
}
static uint8_t descriptor[32]={4,0,1,0,0,0,5,0,255,255,255,0,4,0,0,0,2,0,0,0,3,0,0,0};
static uint8_t palette[16]={1,0,4,128,0,0,0,63,0,0,0,63,0,0,0,63};
static uint8_t bitmap[14]={1,0,4,0,1,0,4,0,9,0,2,0,0x10,0x32};
static uint64_t revisions[3]={1,1,1};static unsigned leases[3],acquires,releases;static uint32_t descriptor_address=1600,missing_handle;
static int resource_acquire(void *context,uint32_t handle,gp_engine_blob *out){
    (void)context;if(handle<1||handle>3||handle==missing_handle)return 0;
    const uint8_t *data[]={descriptor,palette,bitmap};size_t size[]={sizeof descriptor,sizeof palette,sizeof bitmap};
    *out=(gp_engine_blob){data[handle-1],size[handle-1],handle==1?descriptor_address:handle*2048,revisions[handle-1]};leases[handle-1]++;acquires++;return 1;
}
static void resource_release(void *context,uint32_t handle){(void)context;assert(handle>=1&&handle<=3&&leases[handle-1]);leases[handle-1]--;releases++;}
static void resources_balanced(void){assert(!leases[0]&&!leases[1]&&!leases[2]&&acquires==releases);}
static void texture_fixture(void){
    engine_word(64,1100);engine_word(1600-16,1);engine_word(1700-16,1);
    for(unsigned i=0;i<4;i++){
        uint32_t e=1100+i*20;engine_word(e,i==3?0:e+20);engine_word(e+4,200+i*40);engine_word(e+8,200+(i+1)%4*40);
        engine_word(e+12,1500+i*8);engine_word(e+16,1500+(i+1)%4*8);
        engine_word(1500+i*8,i==1||i==2?16711425:0);engine_word(1504+i*8,i>=2?16711425:0);
        int16_t x=i==0||i==3?-60:60,y=i<2?40:-40;
        engine_word(200+i*40,(uint16_t)x|(uint32_t)(uint16_t)y<<16);engine_word(226+i*40,100u<<16);
    }
}
static void engine_word(uint32_t address,uint32_t value){for(unsigned i=0;i<4;i++)engine_data[address+i]=(uint8_t)(value>>(i*8));}
static void engine_fixture(void){
    engine_word(64,100);engine_data[68]=1;engine_data[1003]=63;engine_data[1004]=20;engine_data[1005]=5;
    for(unsigned i=0;i<4;i++){
        engine_word(100+i*12,i==3?0:112+i*12);engine_word(104+i*12,200+i*40);engine_word(108+i*12,200+(i+1)%4*40);
        int16_t x=i==0||i==3?-10:10,y=i<2?10:-10;
        engine_word(200+i*40,(uint16_t)x|(uint32_t)(uint16_t)y<<16);engine_word(226+i*40,100u<<16);
    }
}
static void quad(gp_render_class kind,uint32_t texture,float x,float y,float w,float h,float depth,
                 unsigned red,unsigned green,unsigned blue,unsigned alpha){
    gp_render_vertex vertices[4]={
        {x,y,depth,1,0,0,{red,green,blue,alpha}},
        {x+w,y,depth,1,1,0,{red,green,blue,alpha}},
        {x+w,y+h,depth,1,1,1,{red,green,blue,alpha}},
        {x,y+h,depth,1,0,1,{red,green,blue,alpha}}};
    assert(gp_render_draw(kind,texture,vertices,4,quad_indices,6));
}
static void pixel(const uint8_t *image,int width,int x,int y,int red,int green,int blue,int tolerance){
    const uint8_t *p=image+((size_t)y*width+x)*3;
    if(abs(p[0]-red)>tolerance || abs(p[1]-green)>tolerance || abs(p[2]-blue)>tolerance){
        fprintf(stderr,"pixel %d,%d was %u,%u,%u expected %d,%d,%d\n",x,y,p[0],p[1],p[2],red,green,blue);abort();
    }
}
int main(int argc,char **argv){
    const char* version=getenv("GP_TEST_GL_VERSION");
    if(version){const int v=gp_gl_version_parse(version);assert(v==0 || v>=32);gp_render_version_configure(v);}
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    gp_render_options options={samples,0,GP_RENDER_CRISP,2,1};
    assert(gp_render_configure(&options));assert(!gp_render_prepare_window());
    assert(SDL_Init(SDL_INIT_VIDEO)==0);assert(gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("G-Police native renderer fixture",0,0,160,120,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window);assert(gp_render_open(window));assert(!gp_render_prepare_window());
    const float black[]={0,0,0};
    if(!gp_render_begin(GP_RENDER_GAME,160,120,black)){
        /* An exact requested sample count can be unavailable. It must fail
         * explicitly, never claim 2x while actually rendering at 4x. */
        assert(samples && strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    const uint8_t mask[]={255,255,255,0,255,255,255,255};
    uint32_t texture=gp_render_texture_rgba(2,1,mask,sizeof mask,1);assert(texture);
    quad(GP_RENDER_OPAQUE,0,0,0,100,100,.2f,0,0,255,255);
    quad(GP_RENDER_OPAQUE,0,0,0,160,120,.8f,255,0,0,255);
    quad(GP_RENDER_BLEND,0,0,0,32,32,.1f,0,255,0,128);
    quad(GP_RENDER_OPAQUE,0,16,16,8,8,.15f,255,255,0,255);
    quad(GP_RENDER_CUTOUT,texture,100,0,60,40,.1f,255,255,255,255);
    quad(GP_RENDER_UI,0,0,100,20,20,1,0,255,255,255);
    quad(GP_RENDER_OPAQUE,0,50,50,10,10,.1f,17,98,203,255);
    assert(gp_render_end());uint8_t pixels[160*120*3];assert(gp_render_read_rgb(pixels,sizeof pixels));
    pixel(pixels,160,80,80,0,0,255,0); /* near opaque beats later far geometry */
    pixel(pixels,160,150,80,255,0,0,0);
    pixel(pixels,160,8,8,0,128,127,1); /* classified blending */
    pixel(pixels,160,20,20,255,255,0,0); /* transparency did not write depth */
    pixel(pixels,160,108,20,255,0,0,0);pixel(pixels,160,148,20,255,255,255,0);
    pixel(pixels,160,10,110,0,255,255,0);pixel(pixels,160,54,54,17,98,203,0); /* RGB8, not 565 */
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples);
    assert(!info.presented_frames && !info.last_present_ns);
    gp_render_present();assert(gp_render_get_info(&info));uint64_t first_present=info.last_present_ns;
    assert(first_present && first_present%1000000u==0);gp_render_present();assert(gp_render_get_info(&info));
    assert(info.presented_frames==1 && info.last_present_ns==first_present);
    /* Frontend chooses a true 4:3 viewport and disables gameplay AA. */
    assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
    quad(GP_RENDER_UI,texture,0,0,640,480,0,255,255,255,255);assert(gp_render_end());
    assert(gp_render_get_info(&info));assert(info.samples==0 && info.logical_width==640 && info.width==160 && info.height==120);
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,20,60,0,0,0,0);pixel(pixels,160,140,60,255,255,255,0);
    int x,y,w,h;gp_render_fit_view(3200,2000,GP_RENDER_FRONTEND,&x,&y,&w,&h);
    assert(x==268 && y==1 && w==2664 && h==1998);
    /* Real direct engine slice: only projected polygon/palette data enters
     * the renderer. No hardware vertex or command buffer is constructed. */
    engine_fixture();gp_engine_view view={engine_read,NULL,1000,160,120,80,60,0,1,1000};
    assert(!gp_native_engine_flat_face(64)); /* disabled reference selection */
    assert(gp_native_engine_begin(&view,black));assert(gp_native_engine_flat_face(64));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,80,60,252,80,20,0);pixel(pixels,160,50,50,0,0,0,0);
    gp_engine_resources resources={NULL,resource_acquire,resource_release};gp_engine_textures *cache=gp_engine_textures_create(&resources);assert(cache);char error[256];gp_engine_texture original,current;
    /* OEM registration accepts descriptor identity before it reads pixels.
     * The inconsistent packed span is rejected only at first image use. */
    int changed=0;descriptor[6]=1;
    assert(gp_engine_texture_stage(cache,1,1,&changed,error,sizeof error)&&changed);resources_balanced();
    assert(gp_engine_texture_metadata(cache,1,&current)&&!current.texture);
    assert(!gp_engine_texture_find_handle(cache,1,&current));
    assert(!gp_engine_texture_register(cache,1,1,error,sizeof error)&&strstr(error,"BMP"));resources_balanced();
    descriptor[6]=5;revisions[0]++;
    assert(gp_engine_texture_stage(cache,1,1,&changed,error,sizeof error)&&changed);resources_balanced();
    assert(gp_engine_texture_register(cache,1,1,error,sizeof error));resources_balanced();assert(gp_engine_texture_find(cache,1600,&original));
    assert(gp_engine_texture_stage(cache,1,1,&changed,error,sizeof error)&&!changed);resources_balanced();
    assert(gp_engine_texture_find_handle(cache,1,&current)&&current.texture==original.texture);
    assert(gp_engine_texture_register(cache,1,1,error,sizeof error));resources_balanced();assert(gp_engine_texture_find(cache,1600,&current)&&current.texture==original.texture);
    assert(gp_native_engine_textures(cache));texture_fixture();
    assert(gp_native_engine_begin(&view,black));assert(gp_native_engine_textured_face(64,1600,1));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,30,60,0,0,0,0);pixel(pixels,160,65,60,252,0,0,0);pixel(pixels,160,100,60,0,252,0,0);pixel(pixels,160,130,60,0,0,252,0);
    /* Palette replacement changes native pixels without stale handles. */
    palette[7]=31;revisions[1]++;assert(gp_engine_texture_register(cache,1,1,error,sizeof error));resources_balanced();
    assert(gp_engine_texture_find(cache,1600,&current)&&current.texture!=original.texture);
    missing_handle=3;assert(!gp_engine_texture_register(cache,1,1,error,sizeof error));resources_balanced();missing_handle=0;
    gp_engine_texture unchanged;assert(gp_engine_texture_find(cache,1600,&unchanged)&&unchanged.texture==current.texture);
    /* Allocation moves are reflected even when the owned content is unchanged. */
    descriptor_address=1700;assert(gp_engine_texture_register(cache,1,1,error,sizeof error));resources_balanced();
    assert(!gp_engine_texture_find(cache,1600,&unchanged));assert(gp_engine_texture_find(cache,1700,&unchanged)&&unchanged.texture==current.texture);
    engine_tint[0]=128;engine_fog_enabled=1;engine_fog_amount=(128u*64)<<16;const uint8_t fog[]={0,0,252};gp_native_engine_fog_colour(fog);
    assert(gp_native_engine_begin(&view,black));assert(gp_native_engine_textured_face(64,1700,0));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,65,60,31,0,126,1);
    engine_fog_enabled=0;engine_tint[0]=255;gp_native_engine_fog_colour(NULL);
    assert(gp_native_engine_begin(&view,black));assert(gp_native_engine_textured_alpha(64,1700,1));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,65,60,62,0,0,1);
    assert(gp_native_engine_begin(&view,black));assert(gp_native_engine_flat_alpha(64));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,65,60,126,40,10,1);
    /* Original sprite entry: source pixel rectangle, nested viewport, stack
     * colours/size, left clipping and frontend presentation. */
    engine_word(2412,2600);engine_word(2608,10);engine_word(2612,5);engine_word(2624,150);engine_word(2628,115);
    const uint32_t args[]={1,(uint32_t)-30,20,120,80,255,255,255,255};for(unsigned i=0;i<9;i++)engine_word(2004+i*4,args[i]);
    assert(gp_native_engine_begin_phase(&view,black,GP_RENDER_FRONTEND));assert(gp_native_engine_sprite(1,0,0,4,2000));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,25,60,124,0,0,0);pixel(pixels,160,55,60,0,252,0,0);pixel(pixels,160,85,60,0,0,252,0);pixel(pixels,160,5,60,0,0,0,0);
    /* Full original colour words spill into adjacent packed channels. */
    engine_word(2024,0x1f0);engine_word(2028,0x200);engine_word(2032,0x300);
    assert(gp_native_engine_begin_phase(&view,black,GP_RENDER_FRONTEND));assert(gp_native_engine_sprite(1,0,0,4,2000));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,25,60,118,0,0,2);pixel(pixels,160,55,60,0,3,0,1);pixel(pixels,160,85,60,0,0,0,0);
    engine_word(2024,255);engine_word(2028,255);engine_word(2032,255);engine_word(2036,0x100);
    assert(gp_native_engine_begin_phase(&view,black,GP_RENDER_FRONTEND));assert(gp_native_engine_sprite(1,0,0,4,2000));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,25,60,0,0,0,0);
    /* 49C2D4 also shifts a full alpha word; 0x100 packs to transparent. */
    engine_word(2004,1);engine_word(2008,20);engine_word(2012,20);engine_word(2016,0x100);
    assert(gp_native_engine_begin_phase(&view,black,GP_RENDER_FRONTEND));assert(gp_native_direct_quad_entry(1,0,0,4,2000));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,20,20,0,0,0,0);
    /* 49C778's fourth stack argument is flags, not alpha. Verify real keyed
     * pixels, horizontal mirror and the original opacity-enable override. */
    engine_word(2004,1);engine_word(2008,20);engine_word(2012,20);engine_word(2016,2);
    assert(!gp_native_engine_flagged_sprite(1,0,0,4,2000));
    assert(gp_native_engine_begin_phase(&view,black,GP_RENDER_FRONTEND));assert(gp_native_engine_flagged_sprite(1,0,0,4,2000));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,30,25,0,0,252,0);pixel(pixels,160,31,25,0,252,0,0);pixel(pixels,160,32,25,124,0,0,0);pixel(pixels,160,33,25,0,0,0,0);
    engine_word(2016,3);
    assert(gp_native_engine_begin_phase(&view,black,GP_RENDER_FRONTEND));assert(gp_native_engine_flagged_sprite(1,0,0,4,2000));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,30,25,0,0,126,1);pixel(pixels,160,32,25,62,0,0,1);
    engine_alpha_enabled=0;
    assert(gp_native_engine_begin_phase(&view,black,GP_RENDER_FRONTEND));assert(gp_native_engine_flagged_sprite(1,0,0,4,2000));assert(gp_native_engine_end());
    assert(gp_render_read_rgb(pixels,sizeof pixels));pixel(pixels,160,30,25,0,0,252,0);engine_alpha_enabled=1;
    assert(gp_engine_textures_suspend(cache));assert(!gp_engine_texture_find_handle(cache,1,&unchanged));
    assert(!gp_render_texture_release(current.texture)); /* suspended handle is stale */
    assert(gp_engine_textures_prepare(cache,error,sizeof error));resources_balanced();
    assert(gp_engine_texture_find_handle(cache,1,&unchanged));assert(unchanged.texture!=current.texture);
    assert(gp_engine_texture_remove(cache,1));assert(!gp_engine_texture_find(cache,1700,&unchanged));assert(!gp_engine_texture_remove(cache,1));
    assert(gp_engine_texture_register(cache,1,1,error,sizeof error));resources_balanced();assert(gp_native_engine_textures(NULL));gp_engine_textures_destroy(cache);
    assert(gp_render_texture_release(texture));assert(!gp_render_texture_release(texture));
    uint32_t replacement=gp_render_texture_rgba(2,1,mask,sizeof mask,1);assert(replacement && replacement!=texture);
    assert(gp_render_begin(GP_RENDER_GAME,160,120,black));
    gp_render_vertex triangle[3]={{0,0,0,1,0,0,{255,0,0,255}},{10,0,0,1,0,0,{255,0,0,255}},{0,10,0,1,0,0,{255,0,0,255}}};
    uint32_t bad[]={0,1,3};assert(!gp_render_draw(GP_RENDER_OPAQUE,0,triangle,3,bad,3));
    uint32_t good[]={0,1,2};assert(!gp_render_draw(GP_RENDER_OPAQUE,texture,triangle,3,good,3));
    triangle[0].depth=NAN;assert(!gp_render_draw(GP_RENDER_OPAQUE,0,triangle,3,good,3));
    assert(gp_render_end());assert(gp_render_texture_release(replacement));
    /* The renderer must leave room beyond the old 1023 GPU slots for the
     * source-backed 2047 TEX registrations and separate frontend images. */
    uint8_t tiny[4]={255,0,0,255};uint32_t expanded[1100];
    for(unsigned i=0;i<1100;i++){
        expanded[i]=gp_render_texture_rgba(1,1,tiny,sizeof tiny,1);
        assert(expanded[i]);
    }
    assert((expanded[1099]&65535u)>1023u);
    for(unsigned i=0;i<1100;i++)assert(gp_render_texture_release(expanded[i]));
    printf("PASS direct OpenGL: RGB8, depth, classified alpha, original indexed textures, native cache replacement and leases, engine UV/tint/fog/opacity, original clipped sprites, frontend, stale handles, bounded packets; samples=%u; renderer=%s\n",samples,info.renderer);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
