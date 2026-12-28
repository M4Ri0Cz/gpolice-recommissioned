#include "engine_texture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t tex[32]={4,0,1,0,0,0,1,0,0,0,0,0,1,0,0,0,2,0,0,0,3,0,0,0};
static const uint8_t pal[7]={1,0,1,0,0,0,0};
static const uint8_t bmp[16]={1,0,4,0,1,0,1,0,0,0,0,0,0,0,0,0};
static unsigned leases;
static int acquire(void *context,uint32_t handle,gp_engine_blob *out){
    (void)context;
    if(handle==2)*out=(gp_engine_blob){pal,sizeof pal,0x600002,1};
    else if(handle==3)*out=(gp_engine_blob){bmp,sizeof bmp,0x600003,1};
    else if(handle>=100 && handle<2200)*out=(gp_engine_blob){tex,sizeof tex,0x700000+handle*64u,1};
    else return 0;
    leases++;return 1;
}
static void release(void *context,uint32_t handle){(void)context;(void)handle;assert(leases);leases--;}
uint32_t gp_render_texture_rgba(int width,int height,const uint8_t *pixels,size_t bytes,int nearest){
    (void)width;(void)height;(void)pixels;(void)bytes;(void)nearest;assert(!"stage must not upload");return 0;
}
int gp_render_texture_hud(uint32_t t,unsigned w,unsigned h,unsigned p,int a){(void)t;(void)w;(void)h;(void)p;(void)a;return 1;}
int gp_render_texture_diffuse_smoke(uint32_t t,int e){(void)t;(void)e;assert(!"stage must not classify GPU");return 0;}
int gp_render_texture_tag(uint32_t t,unsigned tag){(void)t;(void)tag;return 1;}
int gp_render_texture_release(uint32_t texture){(void)texture;assert(!"stage must not release GPU");return 0;}
const char *gp_render_error(void){return "unexpected GPU call";}

int main(void){
    gp_engine_resources resources={NULL,acquire,release};
    gp_engine_textures *cache=gp_engine_textures_create(&resources);assert(cache);
    char error[128];int changed;
    for(uint32_t i=0;i<2048;i++){
        assert(gp_engine_texture_stage(cache,100+i,0,&changed,error,sizeof error));
        assert(changed && !leases);
    }
    gp_engine_texture t;
    assert(gp_engine_texture_metadata(cache,100+1024,&t) && t.width==4 && t.height==1);
    assert(!gp_engine_texture_stage(cache,2148,0,&changed,error,sizeof error));
    assert(strstr(error,"capacity") && !leases);
    assert(gp_engine_texture_remove(cache,1100));
    assert(!gp_engine_texture_metadata(cache,1100,&t));
    assert(gp_engine_texture_stage(cache,2148,0,&changed,error,sizeof error) && changed && !leases);
    gp_engine_textures_destroy(cache);
    /* These three handles share one lookup bucket. Removing the first must
     * leave the later probes reachable, then permit a fresh registration. */
    cache=gp_engine_textures_create(&resources);assert(cache);
    const uint32_t collision[]={102,341,874};
    for(unsigned i=0;i<3;i++)
        assert(gp_engine_texture_stage(cache,collision[i],0,&changed,error,sizeof error)&&changed);
    for(unsigned i=0;i<3;i++)
        assert(gp_engine_texture_metadata(cache,collision[i],&t)&&t.width==4);
    assert(gp_engine_texture_remove(cache,collision[0]));
    assert(!gp_engine_texture_metadata(cache,collision[0],&t));
    assert(gp_engine_texture_metadata(cache,collision[1],&t));
    assert(gp_engine_texture_metadata(cache,collision[2],&t));
    assert(gp_engine_texture_stage(cache,collision[0],0,&changed,error,sizeof error)&&changed);
    for(unsigned i=0;i<3;i++)
        assert(gp_engine_texture_metadata(cache,collision[i],&t)&&t.width==4);
    gp_engine_textures_destroy(cache);
    puts("Native TEX metadata cache passes capacity, collision-chain removal, and slot reuse");
    return 0;
}

int gp_render_texture_hud_glyphs(uint32_t t,const gp_hud_glyph *g,unsigned n){(void)t;(void)g;(void)n;return 1;}

int gp_render_texture_emission(uint32_t h,float g,const uint8_t *m,size_t n){(void)h;(void)g;(void)m;(void)n;return 1;}
/* Cockpit screen lit masks (docs/SHADOWS.md#cockpit-shadows): no staged image here is a reviewed cockpit screen. */
int gp_render_texture_cockpit_lit(uint32_t h,const uint8_t *m,size_t n,float g){(void)h;(void)m;(void)n;(void)g;return 1;}

int gp_render_texture_ui_emission(uint32_t h,float g){(void)h;(void)g;return 1;}

int gp_render_is_legacy(void){return 0;}
int gp_render_texture_surface(uint32_t h,int k){(void)h;(void)k;return 1;}
