#include "engine_live_material.h"
#include "engine_material_resolve.h"
#include "bloom_plain_catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static gp_engine_material_owner *bound;
static gp_oem_memory memory;
typedef struct {uint32_t texture;int blend,cutout;} effect_draw_key;
static effect_draw_key effect_seen[4096];
static unsigned effect_seen_count;
static int effect_trace,bloom_trace;
static unsigned depth_layer;
typedef struct { const gp_bloom_plain_source *source; uint32_t indices[8]; int moving; } plain_scope;
static plain_scope plain_stack[32];
static unsigned plain_depth;
void gp_native_material_shape_begin(uint32_t location,size_t bytes,uint32_t payload){
    if(plain_depth==sizeof plain_stack/sizeof *plain_stack)abort();
    plain_scope *scope=&plain_stack[plain_depth++];memset(scope,0,sizeof *scope);
    scope->source=gp_bloom_plain_match(location,bytes);
    if(!scope->source)return;
    /* OEM resource loading remaps local colour slots into the active global
     * palette. Read that mapping from the reviewed source faces at draw time. */
    for(unsigned i=0;i<scope->source->count;i++){
        uint8_t b[2];uint32_t offset=scope->source->offsets[i];
        if(!payload||payload>UINT32_MAX-offset||!memory.read||
           !memory.read(memory.context,payload+offset,b,2)){scope->source=NULL;return;}
        unsigned index=b[0]|(unsigned)b[1]<<8;
        if(index>=256){scope->source=NULL;return;}
        scope->indices[index/32]|=1u<<(index%32);
    }
}
void gp_native_material_shape_end(void){if(!plain_depth)abort();--plain_depth;}
static gp_world_surface_observer world_observer;
void gp_native_material_world_observer(gp_world_surface_observer observer){world_observer=observer;}
static gp_world_face_observer marks_observer;
void gp_native_material_marks_observer(gp_world_face_observer observer){marks_observer=observer;}
void gp_native_material_shape_moving(void){if(plain_depth)plain_stack[plain_depth-1].moving=1;}
static int shape_moving(void){
    for(unsigned i=0;i<plain_depth;i++)if(plain_stack[i].moving)return 1;
    return 0;
}
static gp_cockpit_surface_observer cockpit_observer;
void gp_native_material_cockpit_observer(gp_cockpit_surface_observer observer){cockpit_observer=observer;}
void gp_native_material_cockpit_draw(uint32_t texture,int cutout,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni){
    if(cockpit_observer)cockpit_observer(texture,cutout,v,n,idx,ni);
}
void gp_native_material_depth_layer(unsigned layer){depth_layer=layer;}
void gp_native_material_bind(gp_engine_material_owner *owner,const gp_oem_memory *m){
    if(owner && !bound)effect_seen_count=0;
    bound=owner;if(m)memory=*m;else memset(&memory,0,sizeof memory);
    if(!owner)plain_depth=0;
    if(owner){const char *value=getenv("GP_EFFECT_TRACE");effect_trace=value&&value[0]&&strcmp(value,"0")!=0;
        value=getenv("GP_BLOOM_TRACE");bloom_trace=value&&value[0]&&strcmp(value,"0")!=0;}
}
gp_engine_material_owner *gp_native_material_owner(void){return bound&&bound->initialized?bound:NULL;}
static void reject(const char *why){fprintf(stderr,"[native-material] %s\n",why);abort();}
void gp_native_material_commit(void){
    if(!bound||!bound->initialized)reject("Material owner missing");
    /* The four OEM cache words are contiguous. Validate and copy one block
     * instead of acquiring the checked reader's lock four times. */
    const uint32_t values[]={bound->current.current_state_word,bound->current.current_device_texture_token,
        bound->desired_state_word,bound->desired_device_texture_token};
    uint8_t bytes[sizeof values];
    for(unsigned i=0;i<4;i++)for(unsigned j=0;j<4;j++)bytes[i*4+j]=(uint8_t)(values[i]>>(j*8));
    if(!memory.write||!memory.write(memory.context,0x57963c,bytes,sizeof bytes))reject("Unmapped material mirror");
    bound->scene_globals.cache_word=bound->current.current_state_word;
    bound->scene_globals.desired_word=bound->desired_state_word;
}
static gp_render_material resolved(uint32_t texture,int keyed_texture,const gp_render_vertex *v,size_t n){
    if(!bound||!bound->initialized)reject("Draw without initialized material owner");
    if(gp_engine_material_owner_missing(bound))reject("Incomplete native material state");
    (void)v;(void)n;
    /* gp_engine_material_resolve ignores its vertex-colour argument (the
     * native flat varying uses the first vertex), so the former per-vertex
     * colour scan is not repeated for every face (Rewrite 1, 9 December 2026). */
    gp_render_material material;char error[256];
    if(!gp_engine_material_resolve(&bound->state,!!texture,keyed_texture,1,&material,error,sizeof error))reject(error);
    return material;
}
static gp_render_material draw_material(uint32_t texture,int keyed_texture,const gp_render_vertex *v,size_t n,int projected,float emission){
    gp_render_material material=resolved(texture,keyed_texture,v,n);
    /* Preserve OEM state 4 in the logical material tracker. Native projected
     * world callbacks separately choose GL perspective UV mapping from their
     * supplied RHW; UI/sprite callbacks keep the translated source policy. */
    if(projected&&texture)material.affine_texture=0;
    if(projected&&depth_layer){
        material.depth_test=depth_layer==1;
        material.depth_write=depth_layer==1&&material.blend==GP_BLEND_OFF;
    }
    material.world_haze=projected&&depth_layer==1&&material.depth_test&&!material.depth_write;
    if(projected&&depth_layer==1&&!texture)material.emission_gain=emission;
    return material;
}
static void observe(const gp_render_material *material,uint32_t texture,int keyed_texture,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni,int projected,float visibility){
    if(projected&&depth_layer==1&&material->depth_write&&(!material->cutout||!keyed_texture)){
        if(world_observer)world_observer(v,n,idx,ni);
        if(marks_observer)marks_observer(texture,v,n,idx,ni,visibility,shape_moving());
    }
    /* Opaque cockpit triangles, in drawing order (docs/SHADOWS.md#cockpit-shadows). */
    if(projected&&depth_layer==2&&material->blend==GP_BLEND_OFF&&!material->hud_width&&cockpit_observer)
        cockpit_observer(texture,material->cutout,v,n,idx,ni);
}
static int draw(uint32_t texture,int keyed_texture,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni,float visibility,const uint8_t fog[3],int projected,float emission){
    gp_render_material material=draw_material(texture,keyed_texture,v,n,projected,emission);const uint8_t black[3]={0};
    observe(&material,texture,keyed_texture,v,n,idx,ni,projected,visibility);
    if(effect_trace&&texture&&material.blend!=GP_BLEND_OFF&&n){
        unsigned i=0;
        for(;i<effect_seen_count;i++)if(effect_seen[i].texture==texture&&effect_seen[i].blend==material.blend&&effect_seen[i].cutout==material.cutout)break;
        if(i==effect_seen_count&&effect_seen_count<sizeof effect_seen/sizeof effect_seen[0]){
            effect_seen[effect_seen_count++]=(effect_draw_key){texture,material.blend,material.cutout};
            fprintf(stderr,"[effect-draw] gpu=%u blend=%d cutout=%d alpha_state=%u key_state=%u verts=%zu first_xy=%.1f,%.1f first_rgba=%u,%u,%u,%u\n",
                texture,material.blend,material.cutout,bound->state.alpha_state_id,bound->state.color_key_enabled,n,
                v[0].x,v[0].y,v[0].rgba[0],v[0].rgba[1],v[0].rgba[2],v[0].rgba[3]);
        }
    }
    return gp_render_draw_material(&material,texture,v,n,idx,ni,visibility,fog?fog:black);
}
int gp_native_material_draw(uint32_t texture,int keyed_texture,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni,float visibility,const uint8_t fog[3]){
    return draw(texture,keyed_texture,v,n,idx,ni,visibility,fog,0,0);
}
int gp_native_material_draw_projected(uint32_t texture,int keyed_texture,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni,float visibility,const uint8_t fog[3]){
    return draw(texture,keyed_texture,v,n,idx,ni,visibility,fog,1,0);
}
/* Resident runs (Rewrite 3, 12 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#resident-runs).
 * A group of projected faces whose material state, texture, visibility and
 * fog are equal gives each face the same material, so it is resolved once,
 * from the state at the group's first face; each face still reaches the
 * observers in order, and the renderer takes the group in one call that
 * submits it packet for packet. GP_EFFECT_TRACE prints the state at each
 * draw, so the caller keeps per-face draws while it is set. */
int gp_native_material_effect_trace(void){return effect_trace;}
gp_render_material gp_native_material_projected(uint32_t texture,int keyed_texture){
    return draw_material(texture,keyed_texture,NULL,0,1,0);
}
int gp_native_material_draw_projected_fans(const gp_render_material *material,uint32_t texture,int keyed_texture,
    const gp_render_fan *fans,size_t count,float visibility,const uint8_t fog[3]){
    static const uint32_t fan[18]={0,1,2,0,2,3,0,3,4,0,4,5,0,5,6,0,6,7};
    const uint8_t black[3]={0};
    for(size_t i=0;i<count;i++){
        const size_t n=fans[i].count;
        observe(material,texture,keyed_texture,fans[i].vertices,n,fan,n>=3&&n<=8?(n-2)*3:0,1,visibility);
    }
    return gp_render_draw_fans(material,texture,fans,count,visibility,fog?fog:black);
}
int gp_native_material_draw_plain(unsigned palette_index,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni){
    const plain_scope *scope=plain_depth?&plain_stack[plain_depth-1]:NULL;
    const gp_bloom_plain_source *source=scope?scope->source:NULL;
    float gain=source&&palette_index<256&&(scope->indices[palette_index/32]&(1u<<(palette_index%32)))?source->gain:0;
    if(gain&&depth_layer==1&&bloom_trace){
        static unsigned count;
        if(count++<64)fprintf(stderr,"[bloom-plain] location=%08x palette=%u gain=%.2f xy=%.1f,%.1f rgb=%u,%u,%u\n",
            source->location,palette_index,gain,n?v[0].x:0,n?v[0].y:0,n?v[0].rgba[0]:0,n?v[0].rgba[1]:0,n?v[0].rgba[2]:0);
    }
    return draw(0,0,v,n,idx,ni,1,NULL,1,gain);
}
int gp_native_material_lines(const gp_render_vertex *v,size_t n){gp_render_material material=resolved(0,0,v,n);return gp_render_lines_material(&material,v,n);}
