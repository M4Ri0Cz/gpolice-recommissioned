#include "engine_texture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t tex[32]={4,0,1,0,0,0,1,0,0,0,0,0,4,0,0,0,2,0,0,0,3,0,0,0};
static uint8_t tex_reused[32]={4,0,1,0,0,0,5,0,0,0,0,0,4,0,0,0,2,0,0,0,3,0,0,0};
static uint8_t pal[]={1,0,4,0,0,0,0,63,0,0,0,63,0,0,0,63};
static uint8_t bmp[]={1,0,4,0,1,0,4,0,0,0,2,0,0x10,0x32};
static uint64_t revisions[]={1,1,1};
static unsigned leases[4],uploads,releases;
static int old_address_current=1;
static uint32_t next_texture=10;
static int acquire(void *context,uint32_t handle,gp_engine_blob *out){
    (void)context;if(handle<1||handle>4)return 0;
    const uint8_t *data[]={tex,pal,bmp,tex_reused};const size_t sizes[]={sizeof tex,sizeof pal,sizeof bmp,sizeof tex_reused};
    *out=(gp_engine_blob){data[handle-1],sizes[handle-1],handle==4?0x601000:0x600000+handle*4096,handle==4?7:revisions[handle-1]};
    leases[handle-1]++;return 1;
}
static void release(void *context,uint32_t handle){(void)context;assert(handle>=1&&handle<=4&&leases[handle-1]);leases[handle-1]--;}
static int address_current(void *context,uint32_t handle,uint32_t address){
    (void)context;assert(address==0x601000);return handle==1?old_address_current:1;
}
uint32_t gp_render_texture_rgba(int width,int height,const uint8_t *rgba,size_t bytes,int nearest){
    assert(width==4&&height==1&&rgba&&bytes==16&&nearest);
    assert(rgba[0]==0&&rgba[4]==252&&rgba[9]==252&&rgba[14]==252);
    uploads++;return next_texture++;
}
int gp_render_texture_hud(uint32_t t,unsigned w,unsigned h,unsigned p,int a){(void)t;(void)w;(void)h;(void)p;(void)a;return 1;}
int gp_render_texture_diffuse_smoke(uint32_t t,int e){(void)t;(void)e;return 1;}
int gp_render_texture_tag(uint32_t t,unsigned tag){(void)t;(void)tag;return 1;}
int gp_render_texture_release(uint32_t texture){assert(texture>=10&&texture<next_texture);releases++;return 1;}
const char *gp_render_error(void){return "test upload error";}
int main(void){
    gp_engine_resources resources={NULL,acquire,release,address_current};
    gp_engine_textures *cache=gp_engine_textures_create(&resources);assert(cache);
    char error[256];gp_engine_texture t;int changed=0;
    /* This descriptor declares indexed8, but the source BMP has packed4
     * length. OEM registration accepts it; actual upload remains rejected. */
    assert(gp_engine_texture_stage(cache,1,1,&changed,error,sizeof error)&&changed);
    assert(gp_engine_texture_metadata(cache,1,&t)&&!t.texture&&t.width==4&&t.flags==1);
    assert(!gp_engine_texture_find_handle(cache,1,&t)&&uploads==0);
    assert(!gp_engine_texture_ensure(cache,1,error,sizeof error));
    assert(strstr(error,"BMP")&&uploads==0);
    tex[6]=5;revisions[0]++;
    assert(gp_engine_texture_stage(cache,1,1,&changed,error,sizeof error)&&changed);
    assert(gp_engine_texture_ensure(cache,1,error,sizeof error)&&uploads==1);
    assert(gp_engine_texture_find_handle(cache,1,&t)&&t.texture==10);
    assert(gp_engine_texture_stage(cache,1,1,&changed,error,sizeof error)&&!changed);
    assert(gp_engine_texture_ensure(cache,1,error,sizeof error)&&uploads==1);
    assert(gp_engine_texture_find_handle(cache,1,&t)&&t.texture==10&&releases==0);
    revisions[2]++;
    assert(gp_engine_texture_stage(cache,1,1,&changed,error,sizeof error)&&changed);
    assert(gp_engine_texture_metadata(cache,1,&t)&&!t.texture&&releases==1);
    assert(gp_engine_texture_ensure(cache,1,error,sizeof error)&&uploads==2);
    assert(gp_engine_texture_find_handle(cache,1,&t)&&t.texture==11);
    /* OEM can reuse a TEX descriptor's CPU address while a retained slot
     * still owns the previously uploaded native image. Ambiguous aliasing
     * rejects; proven replacement revokes only the old address lookup. */
    assert(!gp_engine_texture_stage(cache,4,1,&changed,error,sizeof error));
    assert(strstr(error,"reused a live TEX address"));
    old_address_current=0;
    assert(gp_engine_texture_stage(cache,4,1,&changed,error,sizeof error)&&changed);
    assert(!gp_engine_texture_find(cache,0x601000,&t));
    assert(gp_engine_texture_find_handle(cache,1,&t)&&t.texture==11);
    assert(gp_engine_texture_ensure(cache,4,error,sizeof error));
    assert(gp_engine_texture_find(cache,0x601000,&t)&&t.texture==12);
    assert(gp_engine_texture_find_handle(cache,1,&t)&&t.texture==11);
    assert(!leases[0]&&!leases[1]&&!leases[2]&&!leases[3]);
    gp_engine_textures_destroy(cache);assert(releases==3);
    /* Direct upload takes the same guarded replacement path, without a
     * preceding metadata-only stage. */
    old_address_current=1;
    cache=gp_engine_textures_create(&resources);assert(cache);
    assert(gp_engine_texture_register(cache,1,1,error,sizeof error));
    assert(!gp_engine_texture_register(cache,4,1,error,sizeof error));
    assert(strstr(error,"reused a live TEX address"));
    old_address_current=0;
    assert(gp_engine_texture_register(cache,4,1,error,sizeof error));
    assert(gp_engine_texture_find_handle(cache,1,&t)&&t.texture==13);
    assert(gp_engine_texture_find(cache,0x601000,&t)&&t.texture==14);
    assert(!leases[0]&&!leases[1]&&!leases[2]&&!leases[3]);
    gp_engine_textures_destroy(cache);assert(releases==5);
    cache=gp_engine_textures_create(&resources);assert(cache);
    assert(gp_engine_texture_register(cache,1,1,error,sizeof error));
    assert(gp_engine_texture_find_handle(cache,1,&t));
    uint32_t retired=t.texture;
    assert(gp_engine_texture_remove(cache,1));
    assert(!gp_engine_texture_metadata(cache,1,&t));
    assert(!gp_engine_texture_find_handle(cache,1,&t));
    assert(!gp_engine_texture_ensure(cache,1,error,sizeof error));
    assert(gp_engine_texture_register(cache,1,1,error,sizeof error));
    assert(gp_engine_texture_find_handle(cache,1,&t)&&t.texture!=retired);
    assert(!leases[0]&&!leases[1]&&!leases[2]&&!leases[3]);
    gp_engine_textures_destroy(cache);assert(releases==7);
    puts("Native texture metadata-only registration, strict first-use decode, and replacement passed");
}

int gp_render_texture_hud_glyphs(uint32_t t,const gp_hud_glyph *g,unsigned n){(void)t;(void)g;(void)n;return 1;}

int gp_render_texture_emission(uint32_t h,float g,const uint8_t *m,size_t n){(void)h;(void)g;(void)m;(void)n;return 1;}
/* Cockpit screen lit masks (docs/SHADOWS.md#cockpit-shadows): no staged image here is a reviewed cockpit screen. */
int gp_render_texture_cockpit_lit(uint32_t h,const uint8_t *m,size_t n,float g){(void)h;(void)m;(void)n;(void)g;return 1;}

int gp_render_texture_ui_emission(uint32_t h,float g){(void)h;(void)g;return 1;}

int gp_render_is_legacy(void){return 0;}
int gp_render_texture_surface(uint32_t h,int k){(void)h;(void)k;return 1;}
