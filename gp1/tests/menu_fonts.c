#include "engine_texture.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned releases;
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *p,size_t n,int nearest){(void)w;(void)h;(void)p;(void)n;(void)nearest;return 999;}
int gp_render_texture_release(uint32_t id){assert(id);releases++;return 1;}
int gp_render_texture_hud(uint32_t t,unsigned w,unsigned h,unsigned p,int a){(void)t;(void)w;(void)h;(void)p;(void)a;return 1;}
int gp_render_texture_diffuse_smoke(uint32_t id,int value){(void)id;(void)value;return 1;}
int gp_render_texture_tag(uint32_t t,unsigned tag){(void)t;(void)tag;return 1;}
const char *gp_render_error(void){return "fixture";}
#include "../src/render/engine_texture.c"
int main(int argc,char **argv){
    assert(argc==2);
    assert(!gp_menu_fonts_configure("/does-not-exist"));
    char name[]="/tmp/gp-font-invalid-XXXXXX";int fd=mkstemp(name);assert(fd>=0);
    FILE *bad=fdopen(fd,"wb");assert(bad);
    assert(fwrite("GPFONT01\\xff\\xff\\xff\\xff",1,12,bad)==12);fclose(bad);
    assert(!gp_menu_fonts_configure(name));assert(!menu_font_count);unlink(name);
    assert(gp_menu_fonts_configure(argv[1]));
    assert(menu_font_count>=94);
    for(unsigned i=0;i<menu_font_count;i++){
        const gp_menu_font *f=&menu_fonts[i];
        assert(f->hw>f->w && f->hh>f->h);
        assert(f->bytes==(size_t)f->hw*f->hh*4);
    }
    uint8_t p[4]={1,2,3,4};gp_engine_image im={1,1,0,4,p};
    assert(!menu_font_match(&im));
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(unsigned i=0;i<4;i++)hash=(hash^p[i])*UINT64_C(0x100000001b3);
    menu_fonts[0].hash=hash;menu_fonts[0].w=menu_fonts[0].h=1;
    assert(menu_font_match(&im)==&menu_fonts[0]);
    p[0]++;assert(!menu_font_match(&im));
    menu_fonts_free();assert(!menu_font_count && !menu_font_data && !menu_font_match(&im));
    gp_engine_textures *cache=calloc(1,sizeof *cache);assert(cache);
    cache->menu_shadow_gpu=99;
    cache->entries[0]=(texture_entry){.handle=100,.address=1000,.gpu=12,.width=32,.height=32,.menu_word=1};
    cache->entries[1]=(texture_entry){.handle=112,.address=1100,.gpu=13,.width=32,.height=16};
    cache->entries[2]=(texture_entry){.handle=124,.address=1200,.gpu=14,.width=32,.height=32};
    rebuild_handle_index(cache);gp_engine_texture t;
    assert(gp_engine_texture_find_handle(cache,112,&t)&&t.texture==99&&t.width==32&&t.height==16);
    assert(gp_engine_texture_find(cache,1100,&t)&&t.texture==99);
    assert(gp_engine_texture_find_handle(cache,124,&t)&&t.texture==14);
    assert(gp_engine_texture_remove(cache,100));
    assert(gp_engine_texture_find_handle(cache,112,&t)&&t.texture==13);
    assert(gp_engine_textures_suspend(cache)&&!cache->menu_shadow_gpu);
    assert(releases==4);gp_engine_textures_destroy(cache);assert(releases==4);
    puts("PASS: text pack bounds, exact identity, original dimensions and cleanup");
}

int gp_render_texture_hud_glyphs(uint32_t t,const gp_hud_glyph *g,unsigned n){(void)t;(void)g;(void)n;return 1;}

int gp_render_texture_emission(uint32_t h,float g,const uint8_t *m,size_t n){(void)h;(void)g;(void)m;(void)n;return 1;}
/* Cockpit screen lit masks (docs/SHADOWS.md#cockpit-shadows): no image here is a reviewed cockpit screen. */
int gp_render_texture_cockpit_lit(uint32_t h,const uint8_t *m,size_t n,float g){(void)h;(void)m;(void)n;(void)g;return 1;}

int gp_render_texture_ui_emission(uint32_t h,float g){(void)h;(void)g;return 1;}

int gp_render_is_legacy(void){return 0;}
int gp_render_texture_surface(uint32_t h,int k){(void)h;(void)k;return 1;}
