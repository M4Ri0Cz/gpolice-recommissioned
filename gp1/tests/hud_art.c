#include "engine_texture.h"
#include "hud_geometry.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *p,size_t n,int nearest){(void)w;(void)h;(void)p;(void)n;(void)nearest;return 999;}
int gp_render_texture_release(uint32_t id){(void)id;return 1;}
int gp_render_texture_diffuse_smoke(uint32_t id,int value){(void)id;(void)value;return 1;}
int gp_render_texture_tag(uint32_t t,unsigned tag){(void)t;(void)tag;return 1;}
int gp_render_texture_hud(uint32_t t,unsigned w,unsigned h,unsigned p,int a){(void)t;(void)w;(void)h;(void)p;(void)a;return 1;}
const char *gp_render_error(void){return "fixture";}
#include "../src/render/engine_texture.c"
static void near(float a,float b){assert(fabsf(a-b)<.0001f);}
static void check_glyph_crop(void){
    const gp_hud_glyph glyph={.sx=32,.sy=88,.sw=16,.sh=28,.x=576,.y=2016,
        .w=192,.h=288,.ink={0,0,9,12}};
    /* Reflected interior crop, entirely within the upper half of the tile. */
    gp_render_vertex v[4]={{.x=10,.y=20,.u=42.f/128,.v=91.f/128},
        {.x=30,.y=20,.u=37.f/128,.v=91.f/128},
        {.x=30,.y=60,.u=37.f/128,.v=101.f/128},
        {.x=10,.y=60,.u=42.f/128,.v=101.f/128}},out[4];
    assert(gp_hud_find_glyph(v,128,128,&glyph,1)==&glyph);
    assert(gp_hud_glyph_quad(out,v,128,128,1536,2304,&glyph,0));
    for(unsigned i=0;i<4;i++){
        near(out[i].x,v[i].x);near(out[i].y,v[i].y);
        near(out[i].u,(576+(v[i].u*128-32+4)*8)/1536);
        near(out[i].v,(2016+(v[i].v*128-88+4)*8)/2304);
    }
    assert(gp_hud_glyph_quad(out,v,128,128,1536,2304,&glyph,1));
    near(out[0].x,14);near(out[0].y,20);near(out[2].x,30);near(out[2].y,56);
    v[1].u=v[2].u=41.f/128;
    assert(!gp_hud_glyph_quad(out,v,128,128,1536,2304,&glyph,1));
    v[0].u=v[3].u=49.f/128;
    assert(!gp_hud_find_glyph(v,128,128,&glyph,1));
}
int main(int argc,char **argv){
    check_glyph_crop();
    assert(gp_hud_blend(GP_BLEND_OFF)==GP_BLEND_ALPHA);
    assert(gp_hud_blend(GP_BLEND_ALPHA)==GP_BLEND_ALPHA);
    assert(gp_hud_blend(GP_BLEND_ONE_ONE)==GP_BLEND_ALPHA_ONE);
    assert(gp_hud_blend(GP_BLEND_ALPHA_ONE)==GP_BLEND_ALPHA_ONE);
    const uint8_t glow[4]={100,150,200,64},core[4]={90,140,190,0};uint8_t mixed[4];
    gp_hud_art_set_intensity(0);hud_art_mix(mixed,glow,core,4);assert(!memcmp(mixed,core,4));
    gp_hud_art_set_intensity(50);hud_art_mix(mixed,glow,core,4);assert(!memcmp(mixed,glow,4));
    gp_hud_art_set_intensity(75);hud_art_mix(mixed,glow,core,4);assert(mixed[3]==96);
    gp_hud_art_set_intensity(100);hud_art_mix(mixed,glow,core,4);assert(mixed[3]==128);
    gp_hud_art_set_intensity(50);
    assert(argc==2);assert(!gp_hud_art_configure("/does-not-exist"));assert(!gp_hud_art_enabled());
    assert(gp_hud_art_configure(argv[1])&&hud_art_count==49);
    unsigned fonts=0;
    for(unsigned i=0;i<hud_art_count;i++){
        gp_hud_art *e=&hud_art[i];assert(hud_handle_allowed(e->handle));fonts+=e->atlas;
        if(!e->atlas)assert(e->hw==(e->w+8)*8&&e->hh==(e->h+8)*8);
        else {
            assert(e->glyph_count==60);
            for(unsigned k=0;k<e->glyph_count;k++){
                const gp_hud_glyph *g=&e->glyph[k];assert(gp_hud_glyph_valid(g,e->w,e->h,e->hw,e->hh));
                /* Distant margins may not contain a neighbouring letter or
                 * its baked glow. Inspect every isolated cell in both atlases. */
                for(unsigned y=0;y<g->h;y++)for(unsigned x=0;x<g->w;x++){
                    float sx=(x+.5f)/8-4,sy=(y+.5f)/8-4;
                    if(sx<g->ink[0]-2.25f||sx>g->ink[2]+2.25f||sy<g->ink[1]-2.25f||sy>g->ink[3]+2.25f)
                        assert(e->pixels[((g->y+y)*e->hw+g->x+x)*4+3]<=1);
                }
            }
        }
    }
    assert(fonts==2);
    /* Zero must preserve every exact unfiltered pixel from the actual pack,
       while leaving remastered ownership and glyph metadata enabled. */
    gp_hud_art_set_intensity(0);assert(gp_hud_art_configure(argv[1])&&gp_hud_art_enabled());
    FILE *cores=fopen(argv[1],"rb");assert(cores&&!fseek(cores,12,SEEK_SET));
    uint8_t chunk[65536];
    for(unsigned i=0;i<hud_art_count;i++){
        const gp_hud_art *e=&hud_art[i];assert(!fseek(cores,48+48*e->glyph_count+e->bytes,SEEK_CUR));
        for(size_t pos=0;pos<e->bytes;){size_t n=e->bytes-pos;if(n>sizeof chunk)n=sizeof chunk;
            assert(fread(chunk,1,n,cores)==n&&!memcmp(chunk,e->pixels+pos,n));pos+=n;}
    }
    assert(fgetc(cores)==EOF);fclose(cores);gp_hud_art_set_intensity(50);assert(gp_hud_art_configure(argv[1]));
    const unsigned excluded[]={7065,7104,7085,7086,7087,7088,7108,7109,7110,7111};
    for(unsigned i=0;i<sizeof excluded/sizeof *excluded;i++)assert(!hud_handle_allowed(0x514af0+(excluded[i]&255)*4));
    assert(!hud_handle_allowed(0x500000));assert(!hud_handle_allowed(0x514d51));
    /* Exact owner, dimensions, flags and pixels must all match. */
    uint8_t pixels[]={0,56,0,255};uint8_t payload[16]={0};memcpy(payload+12,pixels,4);gp_engine_blob bitmap={.data=payload,.size=sizeof payload};gp_engine_image im={1,1,1,4,pixels};
    gp_hud_art saved=hud_art[0];hud_art[0].w=hud_art[0].h=1;hud_art[0].flags=1;
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(unsigned i=0;i<4;i++)hash=(hash^pixels[i])*UINT64_C(0x100000001b3);
    hud_art[0].hash=hash;
    assert(hud_art_match(saved.handle,&im,&bitmap)==hud_art);
    assert(!hud_art_match(saved.handle+1,&im,&bitmap));payload[13]++;assert(!hud_art_match(saved.handle,&im,&bitmap));payload[13]--;
    im.flags=0;assert(!hud_art_match(saved.handle,&im,&bitmap));hud_art[0]=saved;
    /* All eight quarter-turn/reflection maps retain the original anchor and
       grow the margin in the correct screen direction, at non-square scale. */
    gp_render_vertex base[4]={ {.x=20,.y=30,.u=0,.v=0},{.x=276,.y=30,.u=1,.v=0},
        {.x=276,.y=94,.u=1,.v=1},{.x=20,.y=94,.u=0,.v=1}},v[4],out[4];
    for(unsigned turn=0;turn<4;turn++)for(unsigned flip=0;flip<2;flip++){
        for(unsigned i=0;i<4;i++){v[i]=base[(i+turn)%4];v[i].u=base[i].u;v[i].v=flip?1-base[i].v:base[i].v;}
        assert(gp_hud_texture_quad(out,v,128,32,4,0));
        for(unsigned i=0;i<4;i++){
            near(out[i].u,v[i].u);near(out[i].v,v[i].v);
            assert(out[i].x<=v[i].x||v[i].x>20);assert(out[i].y<=v[i].y||v[i].y>30);
        }
        assert(gp_hud_texture_quad(out,v,128,32,4,1));
        for(unsigned i=0;i<4;i++){near(out[i].x,v[i].x);near(out[i].y,v[i].y);near(out[i].u,(v[i].u*128+4)/136);}
    }
    /* Internal crop edges must not grow into adjacent glyphs or altitude rows. */
    for(unsigned i=0;i<4;i++){v[i]=base[i];v[i].u=.25f+.5f*v[i].u;v[i].v=.25f+.5f*v[i].v;}
    assert(gp_hud_texture_quad(out,v,128,32,4,0));
    for(unsigned i=0;i<4;i++){near(out[i].x,v[i].x);near(out[i].y,v[i].y);}
    char name[]="/tmp/gp-hud-invalid-XXXXXX";int fd=mkstemp(name);assert(fd>=0);
    assert(write(fd,"GPHUD004\1\0\0\0",12)==12);close(fd);
    assert(!gp_hud_art_configure(name)&&!gp_hud_art_enabled());unlink(name);
    setenv("GP_HUD_PHOSPHOR","0",1);assert(!gp_hud_art_configure(argv[1]));unsetenv("GP_HUD_PHOSPHOR");
    puts("PASS: HUD pack identity, exclusions, fallback, rotated/flipped anchors and crop boundaries");
}

int gp_render_texture_hud_glyphs(uint32_t t,const gp_hud_glyph *g,unsigned n){(void)t;(void)g;(void)n;return 1;}

int gp_render_texture_emission(uint32_t h,float g,const uint8_t *m,size_t n){(void)h;(void)g;(void)m;(void)n;return 1;}
/* Cockpit screen lit masks (docs/SHADOWS.md#cockpit-shadows): no image here is a reviewed cockpit screen. */
int gp_render_texture_cockpit_lit(uint32_t h,const uint8_t *m,size_t n,float g){(void)h;(void)m;(void)n;(void)g;return 1;}

int gp_render_texture_ui_emission(uint32_t h,float g){(void)h;(void)g;return 1;}

int gp_render_is_legacy(void){return 0;}
int gp_render_texture_surface(uint32_t h,int k){(void)h;(void)k;return 1;}
