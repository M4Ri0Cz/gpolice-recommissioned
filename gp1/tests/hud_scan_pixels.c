/* Hidden real-renderer regression. Synthetic texture proves crop boundaries;
 * optional approved pack exercises all 60 audited cells of both OEM sizes. */
#include "native_render.h"
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t read32(FILE *f){uint8_t b[4];assert(fread(b,1,4,f)==4);return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static uint32_t actual_atlas(const char *path,unsigned size){
    FILE *f=fopen(path,"rb");assert(f);char signature[8];assert(fread(signature,1,8,f)==8&&!memcmp(signature,"GPHUD004",8));
    unsigned entries=read32(f);assert(entries<=64);
    for(unsigned e=0;e<entries;e++){
        (void)read32(f);(void)read32(f);uint32_t h[10];for(unsigned i=0;i<10;i++)h[i]=read32(f);
        gp_hud_glyph cells[64];assert(h[9]<=64);
        for(unsigned i=0;i<h[9];i++){
            uint32_t v[12];for(unsigned k=0;k<12;k++)v[k]=read32(f);
            cells[i]=(gp_hud_glyph){v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],{0}};
            for(unsigned k=0;k<4;k++)memcpy(&cells[i].ink[k],&v[8+k],4);
        }
        if(h[7]&&h[1]==size){
            assert(h[9]==60&&h[8]<=64*1024*1024);
            assert(cells[59].sx==size/4&&cells[59].sy==size*11/16&&cells[59].sw==size/8&&cells[59].sh==size*7/32);
            uint8_t *pixels=malloc(h[8]);assert(pixels&&fread(pixels,1,h[8],f)==h[8]);
            uint32_t id=gp_render_texture_rgba(h[4],h[5],pixels,h[8],1);free(pixels);assert(id);
            assert(gp_render_texture_hud(id,h[1],h[2],h[6],1)&&gp_render_texture_hud_glyphs(id,cells,h[9]));
            fclose(f);return id;
        }
        assert(!fseek(f,(long)h[8]*2,SEEK_CUR));
    }
    assert(0);return 0;
}
static int draw_crop(uint32_t id,unsigned size,int pixels_check){
    const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,64,64,black));
    float u0=.25f,v0=11.f/16,u1=u0+3.f/32,v1=v0+7.f/64;
    gp_render_vertex q[4]={{20,20,1,1,u0,v0,{255,255,255,255}},{44,20,1,1,u1,v0,{255,255,255,255}},
        {44,48,1,1,u1,v1,{255,255,255,255}},{20,48,1,1,u0,v1,{255,255,255,255}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    if(!gp_render_draw(GP_RENDER_UI,id,q,4,indices,6)){fprintf(stderr,"FAIL source=%u: %s\n",size,gp_render_error());return 0;}
    assert(gp_render_end());uint8_t pixels[64*64*3];assert(gp_render_read_rgb(pixels,sizeof pixels));
    unsigned lit=0;
    for(unsigned y=0;y<64;y++)for(unsigned x=0;x<64;x++){
        unsigned value=pixels[(y*64+x)*3];if(value)lit++;
        if(pixels_check&&(x>=44||y>=48))assert(value==0);
    }
    assert(lit);printf("PASS source=%u scan crop: %u lit pixels; %s\n",size,lit,pixels_check?"right/bottom edges preserved":"approved pack");return 1;
}
int main(int argc,char **argv){
    assert(argc==1||argc==2);SDL_SetMainReady();assert(!SDL_Init(SDL_INIT_VIDEO));
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Private scan crop regression",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));gp_render_hud_configure(1);
    uint8_t *white=malloc(192*288*4);assert(white);memset(white,255,192*288*4);
    uint32_t id=gp_render_texture_rgba(192,288,white,192*288*4,1);free(white);assert(id);
    const gp_hud_glyph cell={32,88,16,28,0,0,192,288,{0,0,8.875f,12}};
    assert(gp_render_texture_hud(id,128,128,4,1)&&gp_render_texture_hud_glyphs(id,&cell,1));
    int okay=draw_crop(id,128,1);
    if(okay){
        const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,64,64,black));
        gp_render_vertex unknown[4]={{20,20,1,1,31.f/128,88.f/128,{255,255,255,255}},
            {44,20,1,1,44.f/128,88.f/128,{255,255,255,255}},
            {44,48,1,1,44.f/128,102.f/128,{255,255,255,255}},
            {20,48,1,1,31.f/128,102.f/128,{255,255,255,255}}};
        const uint32_t indices[]={0,1,2,0,2,3};
        assert(!gp_render_draw(GP_RENDER_UI,id,unknown,4,indices,6));
        assert(strstr(gp_render_error(),"Unknown HUD font cell: ")&&gp_render_end());
        puts("PASS: unsupported crop still rejected by the real renderer with UV diagnostics");
    }
    assert(gp_render_texture_release(id));
    if(okay&&argc==2)for(unsigned size=64;size<=128;size*=2){id=actual_atlas(argv[1],size);okay=draw_crop(id,size,0);assert(gp_render_texture_release(id));if(!okay)break;}
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return okay?0:1;
}
