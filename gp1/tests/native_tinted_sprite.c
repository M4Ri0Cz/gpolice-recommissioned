#include "engine_tinted_sprite.h"
#include "engine_texture.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void gp_native_shadow_live_frame_begin(int game_phase){(void)game_phase;}
void gp_native_shadow_live_frame_end(void){}
static unsigned draws,reads,lookups;static gp_engine_face submitted;
static unsigned texture_flags;
static const uint32_t addresses[]={0x53e0b8,0x100c,0x1108,0x110c,0x1118,0x111c,
    0x579604,0x5796a0,0x2004,0x2008,0x200c,0x2010,0x2014,0x2018,0x201c};
static uint32_t words[]={0x1000,0x1100,5,7,640,480,1,1,16,10,20,63,32,17,128};
static int reader(void *unused,uint32_t address,void *out,size_t size){
    (void)unused;assert(size==4);++reads;
    for(unsigned i=0;i<sizeof words/sizeof *words;++i)if(addresses[i]==address){
        uint8_t *b=out;for(unsigned j=0;j<4;++j)b[j]=(uint8_t)(words[i]>>(j*8));return 1;}
    assert(!"Unexpected tinted sprite engine read");return 0;
}
int gp_render_begin(gp_render_phase phase,int w,int h,const float rgb[3]){(void)phase;(void)w;(void)h;(void)rgb;return 1;}
int gp_render_end(void){return 1;}
gp_render_part_span gp_render_part_open(void){gp_render_part_span s={0,0};return s;}
void gp_render_part_close(gp_render_part part,gp_render_part_span span){(void)part;(void)span;}
int gp_render_get_info(gp_render_info *out){(void)out;abort();}
const char *gp_render_error(void){return "Unexpected test renderer failure";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *vertices,size_t n,const uint32_t *indices,size_t count){
    assert(kind==GP_RENDER_UI&&texture==77&&n==4&&count==6);++draws;
    memcpy(submitted.vertices,vertices,n*sizeof *vertices);memcpy(submitted.indices,indices,count*sizeof *indices);submitted.vertex_count=n;submitted.index_count=count;return 1;
}
int gp_engine_texture_find_handle(const gp_engine_textures *cache,uint32_t handle,gp_engine_texture *out){
    assert(cache==(const gp_engine_textures *)(uintptr_t)1&&handle==0x1234);++lookups;
    *out=(gp_engine_texture){77,64,32,texture_flags,1};return 1;
}
/* Other bridge families are linked but must not be consulted by this entry. */
int gp_engine_texture_register(gp_engine_textures*c,uint32_t h,int n,char*e,size_t z){(void)c;(void)h;(void)n;(void)e;(void)z;abort();}
int gp_engine_texture_stage(gp_engine_textures*c,uint32_t h,int n,int*x,char*e,size_t z){(void)c;(void)h;(void)n;(void)x;(void)e;(void)z;abort();}
int gp_engine_texture_metadata(const gp_engine_textures*c,uint32_t h,gp_engine_texture*out){assert(c==(void *)(uintptr_t)1&&h==0x1234);*out=(gp_engine_texture){77,64,32,texture_flags,1};return 1;}
int gp_engine_texture_ensure(gp_engine_textures*c,uint32_t h,char*e,size_t z){(void)e;(void)z;assert(c==(void *)(uintptr_t)1&&h==0x1234);return 1;}
int gp_engine_decode_flat_face(const gp_engine_view*v,uint32_t a,gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_flat_face_for_gpu(const gp_engine_view*v,uint32_t a,gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_textured_face_for_gpu(const gp_engine_view*v,uint32_t a,const uint8_t c[4],gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)c;(void)f;(void)e;(void)z;abort();}
/* Only reached with the map light on, which native_session_stubs.c keeps off. */
int gp_engine_scratch_read(void *context,uint32_t address,void *out,size_t size){(void)context;(void)address;(void)out;(void)size;abort();}
int gp_engine_decode_lit_edges(const gp_engine_view*v,uint32_t a,const uint8_t c[4],uint32_t*k,gp_engine_face*f,char*e,size_t z){(void)v;(void)a;(void)c;(void)k;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_sprite(const gp_engine_sprite*s,const gp_engine_rect*r,unsigned w,unsigned h,gp_engine_face*f,char*e,size_t z){(void)s;(void)r;(void)w;(void)h;(void)f;(void)e;(void)z;abort();}
int gp_engine_decode_flagged_texture_sprite(const gp_engine_sprite*s,const gp_engine_rect*r,unsigned w,unsigned h,uint32_t t,uint32_t flags,int a,gp_engine_face*f,char*e,size_t z){(void)s;(void)r;(void)w;(void)h;(void)t;(void)flags;(void)a;(void)f;(void)e;(void)z;abort();}
int gp_render_draw_fog(gp_render_class c,uint32_t t,const gp_render_vertex*v,size_t n,const uint32_t*i,size_t ni,float f,const uint8_t rgb[3]){(void)c;(void)t;(void)v;(void)n;(void)i;(void)ni;(void)f;(void)rgb;abort();}
int main(void){
    gp_engine_rect view={5,-7,100,80};gp_engine_sprite input={.source_x=2,.source_y=3,.source_width=20,.source_height=16,.x=-4,.y=-5,.rgba={63,32,17,128}};
    gp_engine_tinted_sprite result,before;char error[160];
    assert(gp_engine_decode_tinted_sprite(&input,&view,64,32,0,1,0,&result,error,sizeof error));
    assert(result.face.vertex_count==4&&result.face.index_count==6&&result.blend_enabled&&!result.color_key);
    assert(result.face.vertices[0].x==5&&result.face.vertices[0].y==-7&&result.face.vertices[0].u==6.f/64&&result.face.vertices[0].v==8.f/32);
    assert(result.face.vertices[2].x==21&&result.face.vertices[2].y==4);
    for(unsigned f=0;f<256;++f)for(unsigned o=0;o<2;++o)for(unsigned a=0;a<2;++a){
        assert(gp_engine_decode_tinted_sprite(&input,&view,64,32,f,o,a,&result,error,sizeof error));
        assert(result.blend_enabled==(int)(o||((f&1)&&a))&&result.color_key==(int)(!!(f&1)&&!a));
        for(unsigned i=0;i<4;++i){assert(result.face.vertices[i].depth==1&&result.face.vertices[i].reciprocal_w==1);assert(!memcmp(result.face.vertices[i].rgba,input.rgba,4));}
    }
    memset(&result,0xa5,sizeof result);before=result;input.source_x=63;
    assert(!gp_engine_decode_tinted_sprite(&input,&view,64,32,0,1,0,&result,error,sizeof error)&&*error&&!memcmp(&before,&result,sizeof result));
    input.x=INT_MIN;assert(gp_engine_decode_tinted_sprite(&input,&view,0,0,0,0,0,&result,error,sizeof error)&&!result.face.vertex_count);
    input.x=1000;assert(gp_engine_decode_tinted_sprite(&input,&view,0,0,0,0,0,&result,error,sizeof error)&&!result.face.vertex_count);
    input.x=0;input.source_x=0;input.source_width=0;assert(gp_engine_decode_tinted_sprite(&input,&view,0,0,0,0,0,&result,error,sizeof error)&&!result.face.vertex_count);
    input.source_width=1;view.x=INT_MAX;input.x=1;assert(!gp_engine_decode_tinted_sprite(&input,&view,64,32,0,1,0,&result,error,sizeof error));
    view.width=0;assert(!gp_engine_decode_tinted_sprite(&input,&view,64,32,0,1,0,&result,error,sizeof error));
    assert(!gp_native_tinted_sprite_entry(0,0,0,0,0)&&!reads&&!draws&&!lookups);
    assert(gp_native_engine_textures((gp_engine_textures *)(uintptr_t)1));gp_engine_view scene={.read=reader,.width=640,.height=480};const float black[]={0,0,0};
    assert(gp_native_engine_begin_phase(&scene,black,GP_RENDER_FRONTEND));
    for(unsigned flags=0;flags<256;++flags)for(unsigned opacity=0;opacity<2;++opacity)for(unsigned keyed=0;keyed<2;++keyed){
        texture_flags=flags;words[6]=opacity;words[7]=keyed;unsigned prior=reads;
        assert(gp_native_tinted_sprite_entry(0x1234,2,3,20,0x2000));assert(reads==prior+15);
        assert(submitted.vertices[0].x==15&&submitted.vertices[0].y==27&&submitted.vertices[2].x==35&&submitted.vertices[2].y==43);
        assert(submitted.vertices[0].rgba[0]==63&&submitted.vertices[0].rgba[1]==32&&submitted.vertices[0].rgba[2]==17);
        assert(submitted.vertices[0].rgba[3]==((opacity||((flags&1)&&keyed))?128:255));
    }
    words[14]=0x100;texture_flags=0;words[7]=0;
    for(unsigned opacity=0;opacity<2;++opacity){words[6]=opacity;unsigned prior=reads;
        assert(gp_native_tinted_sprite_entry(0x1234,2,3,20,0x2000)&&reads==prior+15);
        assert(submitted.vertices[0].rgba[3]==(opacity?0:255));
    }
    unsigned olddraws=draws,oldlookups=lookups;words[9]=640;
    assert(gp_native_tinted_sprite_entry(0,UINT32_MAX,UINT32_MAX,20,0x2000));assert(draws==olddraws&&lookups==oldlookups);
    assert(gp_native_engine_end());unsigned oldreads=reads;
    assert(!gp_native_tinted_sprite_entry(0,0,0,0,UINT32_MAX)&&reads==oldreads);
    puts("Native tinted sprite: clipping/empty/depth/RGBA/storage/material/bounds/direct-owned-cache adapter pass");
}
