#include "engine_texture.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "fixtures/original_billboard.h"
static unsigned uploads,releases,leases;
static int archive_closed,fail_upload;
static unsigned char tex[32]={64,0,64,0,0,0,4,0,255,255,255,0,16,0,0,0,2,0,0,0,3,0,0,0};
static unsigned char palette[52],bitmap[sizeof gp_sumo_bitmap],expected[64*64*4];
static unsigned revision=1;
static uint32_t source_handle;
static int acquire(void *c,uint32_t h,gp_engine_blob *b){
 (void)c;assert(!archive_closed);if(h==source_handle)h=1;else if(h<2||h>3)return 0;
 const unsigned char *p[]={tex,palette,bitmap};size_t n[]={sizeof tex,sizeof palette,sizeof bitmap};
 *b=(gp_engine_blob){p[h-1],n[h-1],0x1000+h*0x1000,revision};leases++;return 1;
}
static void release(void *c,uint32_t h){(void)c;(void)h;assert(leases);leases--;}
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *p,size_t n,int nearest){
 (void)nearest;if(fail_upload)return 0;assert(w==64&&h==64&&n==sizeof expected);assert(!memcmp(p,expected,n));return ++uploads;
}
int gp_render_texture_release(uint32_t t){assert(t&&t<=uploads);releases++;return 1;}
int gp_render_texture_hud(uint32_t t,unsigned w,unsigned h,unsigned p,int a){(void)t;(void)w;(void)h;(void)p;(void)a;return 1;}
int gp_render_texture_diffuse_smoke(uint32_t t,int x){(void)t;(void)x;return 1;}
int gp_render_texture_tag(uint32_t t,unsigned tag){(void)t;(void)tag;return 1;}
const char *gp_render_error(void){return "fixture";}
int main(void){
 memcpy(bitmap,gp_sumo_bitmap,sizeof bitmap);
 const uint32_t handles[]={0x5134fc,0x5161d8,0x5161dc,0x5161e0,0x5161e4};
 const unsigned char *palettes[]={gp_sumo_palette_5512,gp_sumo_palette_8126,gp_sumo_palette_8127,gp_sumo_palette_8128,gp_sumo_palette_8129};
 for(unsigned h=0;h<5;h++){
  source_handle=handles[h];gp_engine_resources r={NULL,acquire,release,NULL};gp_engine_textures *c=gp_engine_textures_create(&r);assert(c);
  char error[256];gp_engine_texture t;
  for(unsigned pal=0;pal<5;pal++){
   memcpy(palette,palettes[pal],sizeof palette);
   for(unsigned i=0;i<4096;i++){unsigned index=(bitmap[12+i/2]>>(4*(i&1)))&15;for(unsigned k=0;k<3;k++)expected[4*i+k]=palette[4+3*index+k]*4;expected[4*i+3]=255;}
   unsigned before=uploads;revision++;assert(gp_engine_texture_register(c,source_handle,0,error,sizeof error));assert(uploads==before+1&&!leases);
   assert(gp_engine_texture_find_handle(c,source_handle,&t)&&t.texture==uploads);
   assert(gp_engine_texture_register(c,source_handle,0,error,sizeof error));assert(uploads==before+1);
   assert(gp_engine_textures_suspend(c));assert(releases==uploads);
   assert(gp_engine_textures_prepare(c,error,sizeof error));assert(uploads==before+2);
   assert(gp_engine_texture_find(c,0x2000,&t)&&t.texture==uploads);
   /* Returned-to-menu sources may be evicted, overwritten, and inaccessible.
    * A style refresh must use the exact snapshot, with zero archive calls. */
   archive_closed=1;memset(palette,0,sizeof palette);memset(bitmap,0,sizeof bitmap);
   uint32_t old=t.texture;fail_upload=1;
   assert(!gp_engine_textures_refresh(c,error,sizeof error));
   assert(gp_engine_texture_find_handle(c,source_handle,&t)&&t.texture==old);
   fail_upload=0;
   assert(gp_engine_textures_refresh(c,error,sizeof error));
   assert(gp_engine_textures_refresh(c,error,sizeof error));
   assert(uploads==before+4&&!leases);
   assert(gp_engine_texture_find_handle(c,source_handle,&t)&&t.texture==uploads);
   archive_closed=0;memcpy(bitmap,gp_sumo_bitmap,sizeof bitmap);

  }
  gp_engine_textures_destroy(c);assert(releases==uploads&&!leases);
 }
 puts("Original billboard pixels: all 5 slots x 5 palettes, no extra image, cache refresh and balanced GPU ownership passed");
}
int gp_render_texture_hud_glyphs(uint32_t t,const gp_hud_glyph *g,unsigned n){(void)t;(void)g;(void)n;return 1;}

int gp_render_texture_emission(uint32_t h,float g,const uint8_t *m,size_t n){(void)h;(void)g;(void)m;(void)n;return 1;}
/* Cockpit screen lit masks (docs/SHADOWS.md#cockpit-shadows): no image here is a reviewed cockpit screen. */
int gp_render_texture_cockpit_lit(uint32_t h,const uint8_t *m,size_t n,float g){(void)h;(void)m;(void)n;(void)g;return 1;}

int gp_render_texture_ui_emission(uint32_t h,float g){(void)h;(void)g;return 1;}

int gp_render_is_legacy(void){return 0;}
int gp_render_texture_surface(uint32_t h,int k){(void)h;(void)k;return 1;}
