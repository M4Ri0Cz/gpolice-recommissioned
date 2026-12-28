#include "engine_quad_family.h"
#include "engine_texture.h"
#include "engine_tinted_sprite.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void gp_native_shadow_live_frame_begin(int game_phase){(void)game_phase;}
void gp_native_shadow_live_frame_end(void){}
static unsigned reads,draws,lookups,texture_flags;static gp_engine_face submitted;
static const uint32_t addresses[]={0x53e0b8,0x100c,0x1108,0x110c,0x579604,0x5796a0,0x2004,0x2008,0x200c,0x2010};
static uint32_t words[]={0x1000,0x1100,5,7,1,1,12,10,20,128};
static int reader(void *unused,uint32_t address,void *out,size_t size){
    (void)unused;assert(size==4);++reads;
    for(unsigned i=0;i<sizeof words/sizeof *words;++i)if(addresses[i]==address){
        uint8_t *b=out;for(unsigned j=0;j<4;++j)b[j]=(uint8_t)(words[i]>>(j*8));return 1;}
    assert(!"Unexpected direct quad read");return 0;
}
int gp_render_begin(gp_render_phase phase,int w,int h,const float rgb[3]){(void)phase;(void)w;(void)h;(void)rgb;return 1;}
int gp_render_end(void){return 1;}
gp_render_part_span gp_render_part_open(void){gp_render_part_span s={0,0};return s;}
void gp_render_part_close(gp_render_part part,gp_render_part_span span){(void)part;(void)span;}
int gp_render_get_info(gp_render_info *out){(void)out;abort();}
const char *gp_render_error(void){return "Unexpected direct quad draw failure";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *vertices,size_t n,const uint32_t *indices,size_t count){
    assert(kind==GP_RENDER_UI&&texture==77&&n==4&&count==6);++draws;
    memcpy(submitted.vertices,vertices,n*sizeof *vertices);memcpy(submitted.indices,indices,count*sizeof *indices);
    submitted.vertex_count=n;submitted.index_count=count;return 1;
}
int gp_engine_texture_find_handle(const gp_engine_textures *cache,uint32_t handle,gp_engine_texture *out){
    assert(cache==(const gp_engine_textures *)(uintptr_t)1&&handle==0x1234);++lookups;
    *out=(gp_engine_texture){77,64,32,texture_flags,1};return 1;
}
/* Only reached with the map light on, which native_session_stubs.c keeps off. */
int gp_engine_scratch_read(void *context,uint32_t address,void *out,size_t size){(void)context;(void)address;(void)out;(void)size;abort();}
int gp_engine_decode_lit_edges(const gp_engine_view*v,uint32_t a,const uint8_t c[4],uint32_t*k,gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)c;(void)k;(void)f;(void)e;(void)z;abort();}
int gp_engine_texture_register(gp_engine_textures*c,uint32_t h,int n,char*e,size_t z){(void)c;(void)h;(void)n;(void)e;(void)z;abort();}
int gp_engine_texture_stage(gp_engine_textures*c,uint32_t h,int n,int*x,char*e,size_t z){(void)c;(void)h;(void)n;(void)x;(void)e;(void)z;abort();}
int gp_engine_texture_metadata(const gp_engine_textures*c,uint32_t h,gp_engine_texture*out){assert(c==(void *)(uintptr_t)1&&h==0x1234);*out=(gp_engine_texture){77,64,32,texture_flags,1};return 1;}
int gp_engine_texture_ensure(gp_engine_textures*c,uint32_t h,char*e,size_t z){(void)e;(void)z;assert(c==(void *)(uintptr_t)1&&h==0x1234);return 1;}
int gp_engine_decode_flat_face(const gp_engine_view*v,uint32_t a,gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_flat_face_for_gpu(const gp_engine_view*v,uint32_t a,gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_textured_face_for_gpu(const gp_engine_view*v,uint32_t a,const uint8_t c[4],gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)c;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_sprite(const gp_engine_sprite*s,const gp_engine_rect*r,unsigned w,unsigned h,gp_engine_face*f,char*e,size_t z){(void)s;(void)r;(void)w;(void)h;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_flagged_texture_sprite(const gp_engine_sprite*s,const gp_engine_rect*r,unsigned w,unsigned h,uint32_t t,uint32_t flags,int a,gp_engine_face*f,char*e,size_t z){(void)s;(void)r;(void)w;(void)h;(void)t;(void)flags;(void)a;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_tinted_sprite(const gp_engine_sprite*s,const gp_engine_rect*r,unsigned w,unsigned h,uint32_t t,int o,int a,gp_engine_tinted_sprite*f,char*e,size_t z){(void)s;(void)r;(void)w;(void)h;(void)t;(void)o;(void)a;(void)f;(void)e;(void)z;abort();}
int gp_render_draw_fog(gp_render_class c,uint32_t t,const gp_render_vertex*v,size_t n,const uint32_t*i,size_t ni,float f,const uint8_t rgb[3]){(void)c;(void)t;(void)v;(void)n;(void)i;(void)ni;(void)f;(void)rgb;abort();}
int main(void){
    assert(!gp_native_direct_quad_entry(0,0,0,0,0)&&!reads&&!draws&&!lookups);
    assert(gp_native_engine_textures((gp_engine_textures *)(uintptr_t)1));
    gp_engine_view scene={.read=reader,.width=640,.height=480};const float black[]={0,0,0};
    assert(gp_native_engine_begin_phase(&scene,black,GP_RENDER_FRONTEND));
    for(unsigned flags=0;flags<256;++flags)for(unsigned opacity=0;opacity<2;++opacity)for(unsigned keyed=0;keyed<2;++keyed){
        texture_flags=flags;words[4]=opacity;words[5]=keyed;unsigned prior=reads;
        assert(gp_native_direct_quad_entry(0x1234,2,3,20,0x2000));
        assert(reads==prior+10&&submitted.vertex_count==4);
        assert(submitted.vertices[0].x==15&&submitted.vertices[0].y==27);
        assert(submitted.vertices[2].x==35&&submitted.vertices[2].y==39);
        assert(submitted.vertices[0].u==2.f/64&&submitted.vertices[0].v==3.f/32);
        assert(submitted.vertices[0].rgba[0]==255&&submitted.vertices[0].rgba[3]==((opacity||((flags&1)&&keyed))?128:255));
    }
    words[9]=0x100;texture_flags=0;words[5]=0;
    for(unsigned opacity=0;opacity<2;++opacity){words[4]=opacity;unsigned prior=reads;
        assert(gp_native_direct_quad_entry(0x1234,2,3,20,0x2000)&&reads==prior+10);
        assert(submitted.vertices[0].rgba[3]==(opacity?0:255));
    }
    assert(gp_native_engine_end());unsigned oldreads=reads;
    assert(!gp_native_direct_quad_entry(0,0,0,0,UINT32_MAX)&&reads==oldreads);
    assert(draws==1026&&lookups==1026);
    puts("Native direct quad adapter: owned handle, viewport, original stack/opacity and 256 texture flags pass");
}
