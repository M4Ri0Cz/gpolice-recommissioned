#include "engine_geometry.h"
#include "engine_texture.h"
#include "engine_tinted_sprite.h"
#include "engine_quad_family.h"
#include "engine_live_material.h"
#include "native_session.h"
#include "engine_textured_variants.h"
#include "engine_textured_material.h"
#include "shadows/native_shadow_live.h"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <time.h>

static uint32_t menu_cursor_handle;
#ifdef GP_LIGHT_PROBE
extern void gp_native_light_probe_begin(int) __attribute__((weak));
extern void gp_native_light_probe_end(void) __attribute__((weak));
extern void gp_native_light_probe_source(uint32_t,uint32_t) __attribute__((weak));
#endif
void gp_native_engine_menu_cursor(uint32_t handle){menu_cursor_handle=handle;}
static gp_engine_view active_view;static gp_render_phase active_phase;static int active;
static struct {
    int initialized,enabled;
    uint64_t start_ns,frames,calls;
    uint64_t decode_ns,texture_ns,material_ns,draw_ns;
} engine_perf;
static uint64_t engine_perf_now(void){
    struct timespec t;
    return clock_gettime(CLOCK_MONOTONIC,&t)==0?
        (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec:0;
}
static void engine_perf_record(uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint64_t e){
    if(!a||!b||!c||!d||!e)return;
    engine_perf.calls++;
    engine_perf.decode_ns+=b-a;engine_perf.texture_ns+=c-b;
    engine_perf.material_ns+=d-c;engine_perf.draw_ns+=e-d;
}
static void engine_perf_frame_end(void){
    if(!engine_perf.enabled||active_phase!=GP_RENDER_GAME)return;
    engine_perf.frames++;
    uint64_t now=engine_perf_now();
    if(!now)return;
    if(!engine_perf.start_ns){engine_perf.start_ns=now;return;}
    if(now-engine_perf.start_ns<10000000000ull)return;
    double calls=engine_perf.calls?engine_perf.calls:1;
    double frames=engine_perf.frames?engine_perf.frames:1;
    /* OEM can complete multiple engine passes per presented frame. */
    fprintf(stderr,"[engine-perf] passes=%llu calls=%llu calls/pass=%.1f "
        "us/call decode=%.2f texture=%.2f material=%.2f draw=%.2f "
        "ms/pass total=%.2f\n",
        (unsigned long long)engine_perf.frames,(unsigned long long)engine_perf.calls,
        engine_perf.calls/frames,
        engine_perf.decode_ns/calls/1000.0,engine_perf.texture_ns/calls/1000.0,
        engine_perf.material_ns/calls/1000.0,engine_perf.draw_ns/calls/1000.0,
        (engine_perf.decode_ns+engine_perf.texture_ns+engine_perf.material_ns+engine_perf.draw_ns)/frames/1000000.0);
    engine_perf.start_ns=now;engine_perf.frames=engine_perf.calls=0;
    engine_perf.decode_ns=engine_perf.texture_ns=engine_perf.material_ns=engine_perf.draw_ns=0;
}
static gp_engine_overlay frame_overlay;
static void (*after_frame)(void);
void gp_native_engine_after_frame(void (*callback)(void)){after_frame=callback;}
static void (*game_pass_observer)(void);
void gp_native_engine_game_pass_observer(void (*callback)(void)){game_pass_observer=callback;}
/* GPU-resident world survey and draw oracle (docs/GPU-RESIDENT-GEOMETRY.md,
 * stages A0 and A1): told the original callback of every world face that
 * reaches the bridge, and the end of every game pass. Unset unless
 * GP_RESIDENT_SURVEY or GP_RESIDENT_ORACLE is set. */
static void (*face_observer)(uint32_t entry,uint32_t address);
static void (*survey_pass_end)(void);
void gp_native_engine_face_observer(void (*observer)(uint32_t,uint32_t),void (*pass_end)(void)){face_observer=observer;survey_pass_end=pass_end;}
/* Rewrite 3 draw oracle (resident_world_draw.c): sees each textured face as
 * the decoder produced it, before the material and the draw, and is told when
 * its submission is done. Off unless GP_RESIDENT_ORACLE is set. */
static void (*decoded_observer)(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded);
static void (*submitted_observer)(void);
void gp_native_engine_decoded_observer(void (*observer)(uint32_t,uint32_t,const gp_engine_textured_variant *),void (*submitted)(void)){
    decoded_observer=observer;submitted_observer=submitted;}
void gp_native_engine_overlay(gp_engine_overlay overlay){frame_overlay=overlay;}
static gp_engine_textures *textures;
static uint8_t fog_colour[3];static int fog_bound;
int gp_native_engine_textures(gp_engine_textures *cache){if(active)return 0;textures=cache;return 1;}
void gp_native_engine_fog_colour(const uint8_t rgb[3]){fog_bound=rgb!=NULL;if(rgb)memcpy(fog_colour,rgb,3);}
static void reject(const char *message){fprintf(stderr,"[native-render] %s; refusing legacy graphics fallback\n",message);abort();}
int gp_native_engine_register_texture(uint32_t handle,uint32_t flags){
    if(gp_native_session_register_texture(handle,flags))return 1;
    if(!textures){if(active)reject("Native frame has no resource owner");return 0;}
    /* Original nonzero registration flag forces a material bit; its meaning
     * is not yet reconstructed. Do not misclassify it as opaque. */
    if(flags)reject("Unsupported original texture registration flags");
    char message[256];int changed=0;
    if(!gp_engine_texture_stage(textures,handle,0,&changed,message,sizeof message))reject(message);
    return 1;
}
static int texture_for_draw(gp_engine_textures *cache,uint32_t handle,gp_engine_texture *out){
    char message[256];
    if(gp_engine_texture_find_handle(cache,handle,out))return 1;
    gp_engine_texture staged;
    if(!gp_engine_texture_metadata(cache,handle,&staged))return 0;
    /* Once uploaded, the direct native image owns its GPU content by stable
     * handle/revision. The OEM CPU loader may evict a tagged descriptor when
     * leaving a mission; that cannot revoke an already-owned native image. */
    if(!gp_engine_texture_ensure(cache,handle,message,sizeof message))reject(message);
    return gp_engine_texture_find_handle(cache,handle,out);
}
static void engine_words(uint32_t address,uint32_t *out,size_t count){
    uint8_t b[32];size_t size=count*4;
    if(count>sizeof b/4 || address>UINT32_MAX-size ||
       !active_view.read(active_view.context,address,b,size))reject("Required native material state is unmapped");
    for(size_t i=0;i<count;i++)out[i]=(uint32_t)b[i*4]|(uint32_t)b[i*4+1]<<8|
        (uint32_t)b[i*4+2]<<16|(uint32_t)b[i*4+3]<<24;
}
/* Surface shading's map light (src/render/surface_lamps.c) registers the
 * side channel that gives a textured face its corner colours. The hook
 * returns 1 when it wrote them, and is called again with no vertices once
 * that face is submitted, so that only such faces are drawn smooth. */
static int (*face_colours)(uint32_t polygon,gp_render_vertex *vertices,unsigned count,const uint32_t *uv_keys);
void gp_native_engine_face_colours(int (*hook)(uint32_t polygon,gp_render_vertex *vertices,unsigned count,const uint32_t *uv_keys)){face_colours=hook;}
static uint32_t engine_word(uint32_t address){
    uint32_t value;engine_words(address,&value,1);return value;
}
static void flat_material(uint32_t entry){
    gp_engine_material_owner *owner=gp_native_material_owner();if(!owner)return;
    gp_engine_polygon_events events;
    if(!gp_engine_material_polygon_variant(&owner->state,&owner->current,entry,engine_word(0x579604),&events))reject("Flat polygon material rejected");
    gp_native_material_commit();
}
static void ui_material(uint32_t entry,uint32_t handle,uint32_t resource_flags,uint32_t alpha,uint32_t flags){
    gp_engine_material_owner *owner=gp_native_material_owner();if(!owner)return;
    gp_engine_texture_slot_link link;if(!gp_native_session_texture_link(handle,0,&link)){
        uint32_t descriptor=engine_word(handle);
        fprintf(stderr,"[native-render] missing UI texture slot entry=%08x handle=%08x descriptor=%08x index=%u active_count=%u\n",entry,handle,descriptor,descriptor&&!(descriptor&3u)?engine_word(descriptor+4)&0xffffu:0,engine_word(0x57964c));
        reject("UI texture registration ownership mismatch");
    }
    if(entry==0x49e9f0){
        gp_engine_polygon_events events;
        if(!gp_engine_material_sprite_49e9f0(&owner->state,&owner->current,link.device_token,engine_word(0x579604),alpha,resource_flags,engine_word(0x5796a0),&events))reject("Sprite material rejected");
    }else{
        gp_engine_ui_material_input input={entry,1,owner->current.current_state_word,owner->current.current_device_texture_token,link.device_token,(uint8_t)resource_flags,engine_word(0x579604),alpha,flags,engine_word(0x5796a0),owner->state.alpha_state_id};
        gp_engine_ui_material_result result;char error[256];
        if(!gp_engine_ui_material_events(&input,&result,error,sizeof error)||!gp_engine_material_apply_ui_result(&owner->state,&owner->current,&input,&result))reject("UI material rejected");
    }
    gp_native_material_commit();
}
static int draw_face(gp_render_class kind,uint32_t texture,unsigned texture_flags,const gp_engine_face *face,float visibility){
    if(gp_native_material_owner()&&!texture&&kind!=GP_RENDER_UI)
        return gp_native_material_draw_plain(face->palette_index,face->vertices,face->vertex_count,face->indices,face->index_count);
    if(gp_native_material_owner())return kind==GP_RENDER_UI?
        gp_native_material_draw(texture,!!(texture_flags&1),face->vertices,face->vertex_count,face->indices,face->index_count,visibility,fog_colour):
        gp_native_material_draw_projected(texture,!!(texture_flags&1),face->vertices,face->vertex_count,face->indices,face->index_count,visibility,fog_colour);
    if(visibility==1)return gp_render_draw(kind,texture,face->vertices,face->vertex_count,face->indices,face->index_count);
    return gp_render_draw_fog(kind,texture,face->vertices,face->vertex_count,face->indices,face->index_count,visibility,fog_colour);
}
int gp_native_engine_begin_phase(const gp_engine_view *view,const float clear_rgb[3],gp_render_phase phase){
    if(active || !view || !view->read)return 0;
    if(!gp_render_begin(phase,view->width,view->height,clear_rgb))return 0;
    if(!engine_perf.initialized){
        const char *enabled=getenv("GP_ENGINE_PERF");
        engine_perf.enabled=enabled&&!strcmp(enabled,"1");engine_perf.initialized=1;
    }
    active_view=*view;active_phase=phase;active=1;
#ifdef GP_LIGHT_PROBE
    if(gp_native_light_probe_begin)gp_native_light_probe_begin(phase==GP_RENDER_GAME);
#endif
    gp_native_material_depth_layer(phase==GP_RENDER_GAME?1:0);
    gp_native_shadow_live_frame_begin(phase==GP_RENDER_GAME);
    return 1;
}
int gp_native_engine_begin(const gp_engine_view *view,const float clear_rgb[3]){return gp_native_engine_begin_phase(view,clear_rgb,GP_RENDER_GAME);}
int gp_native_engine_end(void){
    if(!active)return 0;
    gp_render_part_span span=gp_render_part_open();
    gp_native_shadow_live_frame_end();
    gp_render_part_close(GP_PART_SHADOWS,span);
    span=gp_render_part_open();
    if(frame_overlay){gp_render_info info;if(!gp_render_get_info(&info)||!frame_overlay(&info,active_phase))return 0;}
    active=0;
    gp_native_material_depth_layer(0);
    int ok=gp_render_end();
#ifdef GP_LIGHT_PROBE
    if(ok&&gp_native_light_probe_end)gp_native_light_probe_end();
#endif
    gp_render_part_close(GP_PART_OVERLAY,span);
    if(ok){engine_perf_frame_end();if(game_pass_observer&&active_phase==GP_RENDER_GAME)game_pass_observer();
        if(survey_pass_end&&active_phase==GP_RENDER_GAME)survey_pass_end();if(after_frame)after_frame();}
    return ok;
}
int gp_native_engine_active(void){return active;}
float gp_native_engine_depth_scale(void){
    if(active_phase!=GP_RENDER_GAME||!gp_native_material_owner())return 0;
    /* OEM 496CAA uses this exact saved/restored transform, not the stale
     * last-shape 53E068 global. Source depth * scale/256 is world distance. */
    uint32_t transform=engine_word(0x53e018);uint16_t scale;
    if(!transform||transform>UINT32_MAX-0x4c||
       !active_view.read(active_view.context,transform+0x4a,&scale,2)||!scale)
        reject("Missing projected model depth scale");
    return scale/4096.f; /* Common world/16 domain shared with native shadow. */
}
int gp_native_engine_view(gp_engine_view *out){if(!active||!out)return 0;*out=active_view;return 1;}
int gp_native_engine_phase(gp_render_phase *out){if(!active || !out)return 0;*out=active_phase;return 1;}
/* Queued objects restore53E010 at48DFA9, and source primitives read these
 * projection fields for each draw. Keep only the frame depth domain cached. */
static gp_engine_view current_world_view(void){
    gp_engine_view view=active_view;
    uint32_t dimensions[2],origin[2];
    engine_words(0x588afc,dimensions,2);engine_words(0x5429d0,origin,2);
    view.width=(int32_t)dimensions[0];view.height=(int32_t)dimensions[1];
    view.origin_x=(int32_t)origin[0];view.origin_y=(int32_t)origin[1];
    view.depth_bias=(int32_t)engine_word(0x53e010);
    view.depth_scale=gp_native_engine_depth_scale();return view;
}
const uint8_t *gp_oem_runtime_guest(void);
static int direct_world_view(const uint8_t *g,gp_engine_view *view);
static int linked_lamp_face(uint32_t address,uint32_t descriptor,unsigned alpha);
int gp_native_engine_world_view(gp_engine_view *out){
    if(!active)return 0;
    if(gp_render_surface_lamps() && direct_world_view(gp_oem_runtime_guest(),out))return 1;
    *out=current_world_view();return 1;
}
int gp_native_engine_flat_face(uint32_t face_address){
    if(!active)return 0;
    gp_engine_view view=current_world_view();gp_engine_face face;char message[256];
    if(!gp_engine_decode_flat_face_for_gpu(&view,face_address,&face,message,sizeof message)){
        fprintf(stderr,"[native-render] OEM flat face 0x%08x rejected: %s\n",face_address,message);abort();
    }
    if(face_observer)face_observer(0x496c30,face_address);
    flat_material(0x496c30);if(!draw_face(GP_RENDER_OPAQUE,0,0,&face,1))abort();
    return 1;
}
static unsigned material_alpha(void){
    if(!engine_word(0x579604))return 255;
    uint32_t alpha=engine_word(0x579608);if(alpha>255)reject("Original material opacity exceeds8-bit range");return alpha;
}
int gp_native_engine_flat_alpha(uint32_t address){
    if(!active)return 0;
    gp_engine_view view=current_world_view();gp_engine_face face;char message[256];if(!gp_engine_decode_flat_face_for_gpu(&view,address,&face,message,sizeof message))reject(message);
    if(face_observer)face_observer(0x496fc4,address);
    unsigned alpha=material_alpha();for(size_t i=0;i<face.vertex_count;i++)face.vertices[i].rgba[3]=(uint8_t)alpha;
    flat_material(0x496fc4);if(!draw_face(alpha==255?GP_RENDER_OPAQUE:GP_RENDER_BLEND,0,0,&face,1))reject(gp_render_error());
    return 1;
}
static int textured_face_now(uint32_t address,uint32_t descriptor,int fullbright,unsigned alpha){
    if(!active)return 0;
    if(!fullbright && face_colours && gp_render_surface_lamps() && gp_native_material_owner() &&
       linked_lamp_face(address,descriptor,alpha))return 1;
    uint32_t handle,index=0,record=0;gp_engine_texture_slot_link link={0};
    if(gp_native_material_owner()){
        index=engine_word(descriptor+4)&65535u;record=0x5429e0+index*72u;
        handle=engine_word(record);
        if(!gp_native_session_texture_link(handle,index,&link))reject("Linked polygon texture identity mismatch");
    }else{
        if(descriptor<40)reject("Invalid original TEX resource address");
        handle=engine_word(descriptor-16);
    }
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture))reject("Unregistered native TEX resource handle");
    uint8_t tint[4]={255,255,255,(uint8_t)alpha};float visibility=1;
    if(!fullbright){
        const uint32_t channels[]={0x53e01c,0x53e00c,0x53e004};
        for(unsigned i=0;i<3;i++){uint32_t c=engine_word(channels[i]);if(c>255)reject("Original texture tint exceeds RGB8");tint[i]=(uint8_t)c;}
        if(engine_word(0x579618)){
            if(!fog_bound)reject("Original fog is enabled without a native scene fog colour");
            uint32_t fog=(uint32_t)(int32_t)(int16_t)(engine_word(0x53e06e)>>16)>>6;
            visibility=(fog<255?fog:255)/255.f;
        }
    }
    gp_engine_view view=current_world_view();gp_engine_face face;char message[256];
    uint32_t uv_keys[GP_ENGINE_FACE_VERTICES];
    const int lit=face_colours&&!fullbright&&gp_render_surface_lamps();
    if(!gp_engine_decode_lit_edges(&view,address,tint,lit?uv_keys:NULL,&face,message,sizeof message))reject(message);
    gp_render_class kind=alpha<255?GP_RENDER_BLEND:(texture.flags&1)?GP_RENDER_CUTOUT:GP_RENDER_OPAQUE;
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(owner){
        gp_engine_textured_material_input input={fullbright?(alpha==255?0x49a668:0x49a678):(alpha==255?0x498430:0x498440),(uint32_t)face.vertex_count,owner->current.current_state_word,owner->desired_state_word,owner->current.current_device_texture_token,link.device_token,(uint8_t)(engine_word(record+4)>>8),(uint8_t)(engine_word(descriptor+4)>>16),engine_word(0x579604),alpha,engine_word(0x5796a0),owner->state.alpha_state_id,engine_word(0x5429b8),engine_word(0x5429bc),engine_word(0x5429c0),engine_word(0x5429c4)};
        gp_engine_textured_material_result result;
        if(!gp_engine_textured_material_events(&input,&result,message,sizeof message))reject(message);
        for(size_t i=0;i<result.event_count;i++)if(!gp_engine_material_apply(&owner->state,result.events[i].id,result.events[i].value))reject("Invalid linked polygon material state");
        owner->current.current_state_word=result.cache_word;owner->current.current_device_texture_token=result.bound_texture;gp_native_material_commit();
    }
    const int corners=lit&&face_colours(engine_word(0x53e000),face.vertices,(unsigned)face.vertex_count,uv_keys);
    if(!draw_face(kind,texture.texture,texture.flags,&face,visibility))reject(gp_render_error());
    if(corners)face_colours(0,NULL,0,NULL);
    return 1;
}
static int textured_face(uint32_t address,uint32_t descriptor,int fullbright,unsigned alpha){
    if(face_observer)face_observer(fullbright?(alpha==255?0x49a668:0x49a678):(alpha==255?0x498430:0x498440),address);
    gp_render_part_span span=gp_render_part_open();
    int ok=textured_face_now(address,descriptor,fullbright,alpha);
    gp_render_part_close(GP_PART_BRIDGE,span);
    return ok;
}
int gp_native_engine_textured_face(uint32_t address,uint32_t descriptor,int fullbright){return textured_face(address,descriptor,fullbright,255);}
int gp_native_engine_textured_alpha(uint32_t address,uint32_t descriptor,int fullbright){
    if(!active)return 0;
    /* These wrappers retain the source alpha even when the blend gate is off.
     * A keyed texture can independently enable alpha in the same callback. */
    unsigned alpha=engine_word(0x579608);if(alpha>255)reject("Original texture opacity exceeds8-bit range");
    return textured_face(address,descriptor,fullbright,alpha);
}
/* 49EB22..49EB58 and 49E574..49E5CE shift and OR the full argument
 * words. Extra bits can spill into the next packed channel. The subsequent
 * blend gate compares the original, unshifted alpha word with 0xff. */
static uint32_t sprite_colour(uint32_t stack,unsigned offset,uint8_t rgba[4]){
    uint32_t red=engine_word(stack+offset),green=engine_word(stack+offset+4);
    uint32_t blue=engine_word(stack+offset+8),alpha=engine_word(stack+offset+12);
    uint32_t packed=(alpha<<24)|(red<<16)|(green<<8)|blue;
    rgba[0]=(uint8_t)(packed>>16);rgba[1]=(uint8_t)(packed>>8);
    rgba[2]=(uint8_t)packed;rgba[3]=(uint8_t)(packed>>24);
    return alpha;
}
static int sprite_draw_alpha(uint32_t handle,const gp_engine_sprite *input,uint32_t raw_alpha);
int gp_native_engine_sprite(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t sw,uint32_t stack){
    if(!active)return 0;
    if(stack>UINT32_MAX-40)reject("Invalid original sprite argument stack");
    gp_engine_sprite sprite={(int32_t)sx,(int32_t)sy,(int32_t)sw,(int32_t)engine_word(stack+4),(int32_t)engine_word(stack+8),(int32_t)engine_word(stack+12),(int32_t)engine_word(stack+16),(int32_t)engine_word(stack+20),{0}};
    uint32_t raw_alpha=sprite_colour(stack,24,sprite.rgba);
    return sprite_draw_alpha(handle,&sprite,raw_alpha);
}
int gp_native_engine_sprite_draw(uint32_t handle,const gp_engine_sprite *input){
    if(!active)return 0;
    if(!input)reject("Missing native sprite descriptor");
    return sprite_draw_alpha(handle,input,input->rgba[3]);
}
static int sprite_draw_alpha(uint32_t handle,const gp_engine_sprite *input,uint32_t raw_alpha){
    if(!active)return 0;
    if(!input)reject("Missing native sprite descriptor");
    gp_engine_sprite sprite=*input;
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface || surface>UINT32_MAX-16)reject("Invalid original sprite surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport || viewport>UINT32_MAX-32)reject("Invalid original sprite viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),(int32_t)engine_word(viewport+24),(int32_t)engine_word(viewport+28)};
    /* OEM 49EA0C..49EA88 clips and rejects an invisible destination before
     * 49EAA4 tests/loads a tagged TEX handle. A resource from the previous
     * mode may no longer be resident, yet an offscreen sprite is still a
     * valid no-draw call. */
    int64_t cx=sprite.x,cy=sprite.y,cw=sprite.width,ch=sprite.height;
    int64_t sw=sprite.source_width,sh=sprite.source_height;
    if(cw<=0||ch<=0||sw<=0||sh<=0)return 1;
    if(cx<0){sw+=(sw*cx)/cw;cw+=cx;cx=0;}
    if(cy<0){sh+=(sh*cy)/ch;ch+=cy;cy=0;}
    if(cw<=0||ch<=0||sw<=0||sh<=0||cx>=rectangle.width||cy>=rectangle.height)return 1;
    if(cx+cw>rectangle.width)sw=(sw*(rectangle.width-cx))/cw;
    if(cy+ch>rectangle.height)sh=(sh*(rectangle.height-cy))/ch;
    if(sw<=0||sh<=0)return 1;
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture)){
        fprintf(stderr,"[native-render] missing sprite TEX handle=%08x registration_count=%u\n",handle,engine_word(0x57964c));
        reject("Unregistered native sprite resource");
    }
    if(!engine_word(0x579604))sprite.rgba[3]=255;
    gp_engine_face face;char message[256];if(!gp_engine_decode_sprite(&sprite,&rectangle,texture.width,texture.height,&face,message,sizeof message))reject(message);
    if(face.index_count){ui_material(0x49e9f0,handle,texture.flags,raw_alpha,0);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&face,1))reject(gp_render_error());}
    return 1;
}
int gp_native_engine_flagged_sprite(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t sw,uint32_t stack){
    if(!active)return 0;
    if(stack>UINT32_MAX-16)reject("Invalid original flagged sprite argument stack");
    gp_engine_sprite sprite={.source_x=(int32_t)sx,.source_y=(int32_t)sy,.source_width=(int32_t)sw,
        .source_height=(int32_t)engine_word(stack+4),.x=(int32_t)engine_word(stack+8),.y=(int32_t)engine_word(stack+12)};
    uint32_t flags=engine_word(stack+16);
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture))reject("Unregistered native flagged sprite resource");
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface || surface>UINT32_MAX-16)reject("Invalid original flagged sprite surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport || viewport>UINT32_MAX-32)reject("Invalid original flagged sprite viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),(int32_t)engine_word(viewport+24),(int32_t)engine_word(viewport+28)};
    gp_engine_face face;char message[256];
    if(!gp_engine_decode_flagged_texture_sprite(&sprite,&rectangle,texture.width,texture.height,texture.flags,flags,!!engine_word(0x579604),&face,message,sizeof message))reject(message);
    if(face.index_count){ui_material(0x49c778,handle,texture.flags,255,flags);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&face,1))reject(gp_render_error());}
    return 1;
}
int gp_native_tinted_sprite_entry(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t width,uint32_t stack){
    if(!active)return 0;
    if(stack>UINT32_MAX-32)reject("Invalid original tinted sprite argument stack");
    gp_engine_sprite sprite={.source_x=(int32_t)sx,.source_y=(int32_t)sy,.source_width=(int32_t)width,
        .source_height=(int32_t)engine_word(stack+4),.x=(int32_t)engine_word(stack+8),.y=(int32_t)engine_word(stack+12)};
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface||surface>UINT32_MAX-16)reject("Invalid original tinted sprite surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport||viewport>UINT32_MAX-32)reject("Invalid original tinted sprite viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),
        (int32_t)engine_word(viewport+24),(int32_t)engine_word(viewport+28)};
    /*The OEM rejects empty destination intersections before touching resources
     * or colour arguments. This also permits offscreen unregistered handles. */
    if(rectangle.width>0&&rectangle.height>0&&(sprite.source_width<=0||sprite.source_height<=0||
       sprite.x>=rectangle.width||sprite.y>=rectangle.height||
       (int64_t)sprite.x+sprite.source_width<=0||(int64_t)sprite.y+sprite.source_height<=0))return 1;
    uint32_t raw_alpha=sprite_colour(stack,16,sprite.rgba);
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture))reject("Unregistered native tinted sprite resource");
    gp_engine_tinted_sprite decoded;char message[256];
    int opacity=!!engine_word(0x579604),keyed_alpha=!!engine_word(0x5796a0);
    if(!gp_engine_decode_tinted_sprite(&sprite,&rectangle,texture.width,texture.height,texture.flags,
        opacity,keyed_alpha,&decoded,message,sizeof message))reject(message);
    decoded.blend_enabled=(opacity&&raw_alpha!=255)||((texture.flags&1u)&&keyed_alpha);
    /*UI blending retains canonical keyed texel transparency. Opaque original
     * draws ignore vertex alpha, including when general opacity is disabled. */
    if(!decoded.blend_enabled)for(size_t i=0;i<decoded.face.vertex_count;++i)decoded.face.vertices[i].rgba[3]=255;
    if(decoded.face.index_count){ui_material(0x49e480,handle,texture.flags,raw_alpha,0);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&decoded.face,1))reject(gp_render_error());}
    return 1;
}
int gp_native_direct_quad_entry(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t width,uint32_t stack){
    if(!active)return 0;
    /* The native page draws this same cursor after its panel, using the original menu cursor coordinates. */
    if(active_phase==GP_RENDER_FRONTEND&&menu_cursor_handle&&handle==menu_cursor_handle)return 1;
    if(stack>UINT32_MAX-19)reject("Invalid original direct quad argument stack");
    uint32_t alpha=engine_word(stack+16);
    /* 49C37B shifts the full word into the packed vertex alpha byte;
     * 49C572 compares that same, unshifted word with 0xff. */
    gp_engine_direct_quad quad={(int32_t)sx,(int32_t)sy,(int32_t)width,
        (int32_t)engine_word(stack+4),(int32_t)engine_word(stack+8),
        (int32_t)engine_word(stack+12),(uint8_t)alpha};
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface||surface>UINT32_MAX-15)reject("Invalid original direct quad surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport||viewport>UINT32_MAX-15)reject("Invalid original direct quad viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),0,0};
    gp_engine_texture texture;
    if(!texture_for_draw(textures,handle,&texture))reject("Unregistered original direct quad image");
    gp_engine_quad_result decoded;char message[256];
    int opacity=!!engine_word(0x579604),keyed_alpha=!!engine_word(0x5796a0);
    if(!gp_engine_decode_direct_quad(&quad,&rectangle,texture.width,texture.height,texture.flags,
        opacity,keyed_alpha,&decoded,message,sizeof message))reject(message);
    decoded.blend_enabled=(opacity&&alpha!=255)||((texture.flags&1u)&&keyed_alpha);
    if(!decoded.blend_enabled)for(unsigned i=0;i<4;++i)decoded.face.vertices[i].rgba[3]=255;
    ui_material(0x49c2d4,handle,texture.flags,alpha,0);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&decoded.face,1))reject(gp_render_error());
    return 1;
}
static int textured_variant(uint32_t entry,uint32_t address);
typedef void (*material_words_reader)(uint32_t record,uint32_t address,gp_engine_material_words *out);
static void textured_submit(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,uint16_t fade_word,
                            uint64_t perf_a,uint64_t perf_b,material_words_reader direct);
/* Texture identity memo (Rewrite 1, 9 December 2026). A face's GPU texture
 * and slot link depend only on its owning handle, registration index and
 * device binding, the texture cache and the registration owner. Every change to
 * those bumps gp_engine_resource_generation, so a memo entry made in the same
 * generation is the result the full lookup would return. GP_MATERIAL_ORACLE=1
 * repeats the full lookup for every hit and stops on any difference. */
typedef struct {
    uint64_t generation;const gp_engine_textures *cache;
    uint32_t handle,index,binding;
    gp_engine_texture texture;gp_engine_texture_slot_link link;
} identity_memo;
static identity_memo identity_memos[256];
/* Fixtures that link the bridge without engine_texture.c get a generation that
 * changes on every call, so the memo never hits and every lookup is full. */
__attribute__((weak)) uint64_t gp_engine_resource_generation(void){static uint64_t g;return ++g;}
static int identity_oracle=-1,identity_memo_on=-1;
static identity_memo *identity_slot(const gp_engine_textured_variant *decoded,uint32_t index){
    /* A lamp piece can only enter a run with all its identities ready.
     * Use the registration index directly to avoid conflicts between the
     * ground and buildings. The same generation and binding checks apply. */
    static identity_memo piece_memos[4096];
    if (gp_render_surface_lamps()) return &piece_memos[index & 4095u];
    return &identity_memos[(decoded->resource_handle^(decoded->resource_handle>>9)^index*0x9e37u)&255u];
}
static int identity_hit(const identity_memo *m,const gp_engine_textured_variant *decoded,uint32_t index){
    return m->generation==gp_engine_resource_generation()&&m->cache==textures&&m->handle==decoded->resource_handle&&
       m->index==index&&m->binding==decoded->legacy_texture_binding;
}
/* Resident runs (docs/GPU-RESIDENT-GEOMETRY.md#resident-runs): 1 when the
 * face's texture identity is in the memo, so finding it runs no guest code.
 * 0 before the first lookup has read the switches, and with GP_TEXTURE_MEMO=0. */
int gp_native_engine_identity_ready(const gp_engine_textured_variant *decoded){
    if(identity_memo_on<=0||identity_oracle<0)return 0;
    const uint32_t index=(decoded->texture_record_address-0x5429e0)/72;
    return identity_hit(identity_slot(decoded,index),decoded,index);
}
static void indexed_identity_full(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,
    uint32_t index,gp_engine_texture *texture,gp_engine_texture_slot_link *link){
    if(!texture_for_draw(textures,decoded->resource_handle,texture)){fprintf(stderr,"[native-render] indexed entry=%08x input=%08x index=%u owner=%08x binding=%08x registrations=%u\n",entry,address,index,decoded->resource_handle,decoded->legacy_texture_binding,engine_word(0x57964c));reject("Indexed polygon native texture unavailable");}
    if(!gp_native_session_texture_link(decoded->resource_handle,index,link)||link->device_token!=decoded->legacy_texture_binding)reject("Indexed polygon texture identity mismatch");
}
static void indexed_identity(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,
    gp_engine_texture *texture,gp_engine_texture_slot_link *link){
    const uint32_t index=(decoded->texture_record_address-0x5429e0)/72;
    if(identity_oracle<0){const char *v=getenv("GP_MATERIAL_ORACLE");identity_oracle=v&&!strcmp(v,"1");
        if(identity_oracle)fprintf(stderr,"[material-oracle] comparing memoised texture identities and material events with full lookups\n");}
    /* GP_TEXTURE_MEMO=0 makes every lookup full, so one player can compare. */
    if(identity_memo_on<0){const char *v=getenv("GP_TEXTURE_MEMO");identity_memo_on=!(v&&!strcmp(v,"0"));
        if(!identity_memo_on)fprintf(stderr,"[texture-memo] off: every indexed face takes the full lookup (GP_TEXTURE_MEMO=0)\n");}
    if(!identity_memo_on){indexed_identity_full(entry,address,decoded,index,texture,link);return;}
    identity_memo *m=identity_slot(decoded,index);
    if(identity_hit(m,decoded,index)){
        *texture=m->texture;*link=m->link;
        if(identity_oracle){
            gp_engine_texture t;gp_engine_texture_slot_link l;
            indexed_identity_full(entry,address,decoded,index,&t,&l);
            if(t.texture!=texture->texture||t.width!=texture->width||t.height!=texture->height||t.flags!=texture->flags||
               t.revision!=texture->revision||l.owner_handle!=link->owner_handle||l.registration_index!=link->registration_index||
               l.slot_index!=link->slot_index||l.device_token!=link->device_token){
                fprintf(stderr,"[material-oracle] MISMATCH handle=%08x index=%u memo gpu=%u full gpu=%u\n",decoded->resource_handle,index,texture->texture,t.texture);abort();
            }
        }
        return;
    }
    indexed_identity_full(entry,address,decoded,index,texture,link);
    /* Read the generation after the lookup: a first upload bumps it. */
    *m=(identity_memo){gp_engine_resource_generation(),textures,decoded->resource_handle,index,
        decoded->legacy_texture_binding,*texture,*link};
}
/* Engine-bridge polygon work (decode, texture and material) is a frame part;
 * renderer submission inside it is counted separately (docs/FRAME-PARTS.md). */
int gp_native_textured_variant_entry(uint32_t entry,uint32_t address){
    if(face_observer)face_observer(entry,address);
    gp_render_part_span span=gp_render_part_open();
    int ok=textured_variant(entry,address);
    gp_render_part_close(GP_PART_BRIDGE,span);
    return ok;
}
static int textured_variant(uint32_t entry,uint32_t address){
    if(!active)return 0;
    uint64_t perf_a=engine_perf.enabled&&active_phase==GP_RENDER_GAME?engine_perf_now():0;
    gp_engine_view view=current_world_view();gp_engine_textured_variant decoded;char error[256];
    if(!gp_engine_decode_textured_variant_for_gpu(&view,entry,address,&decoded,error,sizeof error))reject(error);
    if(decoded_observer&&!decoded.face.index_count)decoded_observer(entry,address,&decoded);
    uint64_t perf_b=perf_a?engine_perf_now():0;
    if(!decoded.face.index_count){engine_perf_record(perf_a,perf_b,perf_b,perf_b,perf_b);return 1;}
    const int corners=face_colours&&face_colours(engine_word(0x53e000),decoded.face.vertices,(unsigned)decoded.face.vertex_count,NULL);
    if(decoded_observer)decoded_observer(entry,address,&decoded);
    textured_submit(entry,address,&decoded,(uint16_t)(engine_word(0x53e06e)>>16),perf_a,perf_b,NULL);
    if(corners)face_colours(0,NULL,0,NULL);
    /* The oracle counts the back-edges of guest code the submission ran
     * (a texture's first use resolves its descriptor through 47F8B8). */
    if(submitted_observer)submitted_observer();
    return 1;
}
/* Rewrite 3 stage A2 (11 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#stage-a2):
 * the native face routine 489434 (src/native_faces.c) hands its textured faces
 * here, where the lifted callback's first lines called
 * gp_native_textured_variant_entry. The view, the face and the fade word are
 * read straight from guest memory (gp_engine_decode_textured_variant_direct),
 * which gives the checked decoder's own result or declines; a declined face
 * takes the checked decoder and the checked material words, exactly as before.
 * A direct face reads its material words straight from guest memory too and
 * uses the material memo, as the resident path's faces do. GP_FACES_ORACLE=1
 * also runs the checked view and decoder for every direct face and stops on any
 * difference; with GP_MATERIAL_ORACLE=1 the memo and identity hits are checked
 * as well. */
static int faces_oracle=-1;
static struct {uint64_t direct,declined,checked;} direct_faces;
void gp_native_engine_direct_face_counts(uint64_t *direct,uint64_t *declined,uint64_t *checked){
    *direct=direct_faces.direct;*declined=direct_faces.declined;*checked=direct_faces.checked;
}
static uint32_t guest_word(const uint8_t *g,uint32_t va){uint32_t v;memcpy(&v,g+va,4);return v;}
/* current_world_view and gp_native_engine_depth_scale with direct reads; 0
 * where they would reject. */
static int direct_world_view(const uint8_t *g,gp_engine_view *view){
    *view=active_view;
    view->width=(int32_t)guest_word(g,0x588afc);view->height=(int32_t)guest_word(g,0x588b00);
    view->origin_x=(int32_t)guest_word(g,0x5429d0);view->origin_y=(int32_t)guest_word(g,0x5429d4);
    view->depth_bias=(int32_t)guest_word(g,0x53e010);
    if(active_phase!=GP_RENDER_GAME||!gp_native_material_owner()){view->depth_scale=0;return 1;}
    const uint32_t transform=guest_word(g,0x53e018);
    if(!transform||transform>UINT32_MAX-0x4c)return 0;
    uint16_t scale;memcpy(&scale,g+transform+0x4a,2);
    if(!scale)return 0;
    view->depth_scale=scale/4096.f;return 1;
}
static void direct_material_words(uint32_t record,uint32_t address,gp_engine_material_words *out){
    const uint8_t *g=gp_oem_runtime_guest();
    memcpy(out->opacity_fog,g+0x579604,sizeof out->opacity_fog);
    memcpy(out->blend,g+0x5429b8,sizeof out->blend);
    memcpy(&out->alpha_capability,g+0x5796a0,4);
    out->texture_flags5=g[record+5u];out->face_flags6=g[address+6u];
}
static int same_view(const gp_engine_view *a,const gp_engine_view *b){
    return a->read==b->read&&a->context==b->context&&a->palette==b->palette&&a->width==b->width&&a->height==b->height&&
        a->origin_x==b->origin_x&&a->origin_y==b->origin_y&&a->depth_bias==b->depth_bias&&
        !memcmp(&a->near_depth,&b->near_depth,sizeof a->near_depth)&&!memcmp(&a->far_depth,&b->far_depth,sizeof a->far_depth)&&
        !memcmp(&a->depth_scale,&b->depth_scale,sizeof a->depth_scale);
}
static int same_decoded(const gp_engine_textured_variant *a,const gp_engine_textured_variant *b){
    return a->face.vertex_count==b->face.vertex_count&&a->face.index_count==b->face.index_count&&
        a->resource_handle==b->resource_handle&&a->legacy_texture_binding==b->legacy_texture_binding&&
        a->texture_record_address==b->texture_record_address&&a->texture_state_address==b->texture_state_address&&
        a->opacity==b->opacity&&a->fullbright==b->fullbright&&
        !memcmp(a->face.vertices,b->face.vertices,a->face.vertex_count*sizeof a->face.vertices[0])&&
        !memcmp(a->face.indices,b->face.indices,a->face.index_count*sizeof a->face.indices[0]);
}
static int textured_direct(uint32_t entry,uint32_t address){
    if(!active)return 0;
    if(faces_oracle<0){const char *v=getenv("GP_FACES_ORACLE");faces_oracle=v&&!strcmp(v,"1");
        if(faces_oracle)fprintf(stderr,"[faces-oracle] comparing every direct face with the checked view and decoder\n");}
    uint64_t perf_a=engine_perf.enabled&&active_phase==GP_RENDER_GAME?engine_perf_now():0;
    const uint8_t *g=gp_oem_runtime_guest();
    gp_engine_view view;gp_engine_textured_variant decoded;
    const int direct=direct_world_view(g,&view)&&gp_engine_decode_textured_variant_direct(&view,g,entry,address,&decoded);
    if(!direct||faces_oracle){
        static gp_engine_textured_variant checked;char error[256];
        gp_engine_view checked_view=current_world_view();
        if(!gp_engine_decode_textured_variant_for_gpu(&checked_view,entry,address,&checked,error,sizeof error))reject(error);
        if(!direct){
            decoded.resource_handle=checked.resource_handle;decoded.legacy_texture_binding=checked.legacy_texture_binding;
            decoded.texture_record_address=checked.texture_record_address;decoded.texture_state_address=checked.texture_state_address;
            decoded.opacity=checked.opacity;decoded.fullbright=checked.fullbright;
            decoded.face.vertex_count=checked.face.vertex_count;decoded.face.index_count=checked.face.index_count;
            memcpy(decoded.face.vertices,checked.face.vertices,checked.face.vertex_count*sizeof checked.face.vertices[0]);
            memcpy(decoded.face.indices,checked.face.indices,checked.face.index_count*sizeof checked.face.indices[0]);
            direct_faces.declined++;
        }else{
            if(!same_view(&view,&checked_view)||!same_decoded(&decoded,&checked)){
                fprintf(stderr,"[faces-oracle] MISMATCH entry=%08x texture=%08x polygon=%08x: direct %zu corners handle=%08x, "
                    "checked %zu corners handle=%08x; view %s\n",entry,address,guest_word(g,0x53e000),decoded.face.vertex_count,
                    decoded.resource_handle,checked.face.vertex_count,checked.resource_handle,same_view(&view,&checked_view)?"equal":"differs");
                abort();
            }
            direct_faces.checked++;
        }
    }
    if(direct)direct_faces.direct++;
    if(decoded_observer&&!decoded.face.index_count)decoded_observer(entry,address,&decoded);
    uint64_t perf_b=perf_a?engine_perf_now():0;
    if(!decoded.face.index_count){engine_perf_record(perf_a,perf_b,perf_b,perf_b,perf_b);return 1;}
    /* The map light's corner colours for this polygon (src/render/surface_lamps.c). */
    const int corners=face_colours&&face_colours(guest_word(g,0x53e000),decoded.face.vertices,(unsigned)decoded.face.vertex_count,NULL);
    if(decoded_observer)decoded_observer(entry,address,&decoded);
    uint16_t fade_word;
    if(direct)memcpy(&fade_word,g+0x53e070,2);
    else fade_word=(uint16_t)(engine_word(0x53e06e)>>16);
    textured_submit(entry,address,&decoded,fade_word,perf_a,perf_b,direct?direct_material_words:NULL);
    if(corners)face_colours(0,NULL,0,NULL);
    if(submitted_observer)submitted_observer();
    return 1;
}
int gp_native_textured_direct_entry(uint32_t entry,uint32_t address){
    if(face_observer)face_observer(entry,address);
    gp_render_part_span span=gp_render_part_open();
    int ok=textured_direct(entry,address);
    gp_render_part_close(GP_PART_BRIDGE,span);
    return ok;
}
/* Rewrite 3 (11 December 2026): the resident world path (resident_world_draw.c)
 * hands its predicted faces here, in the lifted loop's order, with the fade
 * word the loop would have left at 53E070 for that face. The draw is then the
 * decoder path's own: identity, material events, fog and submission. Later on
 * 11 December, the resident path also passes a reader for the material words,
 * which it reads straight from guest memory after the texture identity (whose
 * first use can run guest code), and its faces use the material memo below. */
int gp_native_engine_textured_submit(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,uint16_t fade_word,
                                     material_words_reader direct){
    if(!active)return 0;
    /* GP_ENGINE_PERF counts these faces too, with no decode time. */
    const uint64_t perf=engine_perf.enabled&&active_phase==GP_RENDER_GAME?engine_perf_now():0;
    if(decoded->face.index_count)textured_submit(entry,address,decoded,fade_word,perf,perf,direct);
    return 1;
}
/* Material memo (Rewrite 3, later on 11 December 2026). A face's material
 * events depend only on their input words; applying them sets state fields and
 * counts transitions. So a face whose input words and starting state (every
 * field but the transition count) equal the last memoised face's gets that
 * face's events, end state and result, and the count rises by the same number
 * of events. Only the resident path's faces use it; the decoder path is
 * unchanged. GP_MATERIAL_ORACLE=1 also runs the full step for every hit and
 * stops on any difference. */
static struct {
    int valid;
    gp_engine_textured_material_input input;
    gp_engine_material_state before,after;
    gp_engine_textured_material_result result;
    uint64_t hits,misses;
} material_memo;
static int same_input(const gp_engine_textured_material_input *a,const gp_engine_textured_material_input *b){
    return a->entry==b->entry&&a->polygon_count==b->polygon_count&&a->cache_word==b->cache_word&&
        a->desired_word==b->desired_word&&a->bound_texture==b->bound_texture&&a->texture_binding==b->texture_binding&&
        a->texture_flags5==b->texture_flags5&&a->face_flags6==b->face_flags6&&a->opacity_enabled==b->opacity_enabled&&
        a->opacity==b->opacity&&a->alpha_capability==b->alpha_capability&&a->alpha_state_id==b->alpha_state_id&&
        a->blend_primary_src==b->blend_primary_src&&a->blend_primary_dst==b->blend_primary_dst&&
        a->blend_secondary_src==b->blend_secondary_src&&a->blend_secondary_dst==b->blend_secondary_dst;
}
/* Every field before the transition count is a uint32_t, so the bytes compare
 * without padding. */
static int same_state(const gp_engine_material_state *a,const gp_engine_material_state *b){
    return !memcmp(a,b,offsetof(gp_engine_material_state,transition_count));
}
static void material_full(const gp_engine_textured_material_input *input,gp_engine_material_state *state,
                          gp_engine_textured_material_result *result){
    char error[256];
    if(!gp_engine_textured_material_events(input,result,error,sizeof error))reject(error);
    for(size_t i=0;i<result->event_count;i++)if(!gp_engine_material_apply(state,result->events[i].id,result->events[i].value))reject("Invalid indexed polygon material transition");
}
static void material_memoised(const gp_engine_textured_material_input *input,gp_engine_material_state *state,
                              gp_engine_textured_material_result *result){
    /* An opaque 498430 with matching blend state and no override also
     * has no blend transition, like 499138. With
     * shade already flat, no alpha gate and no keyed request, its only
     * possible event is a texture bind. Keep the complete transition
     * path for every other case. The caller consumes only the two words. */
    const int plain_linked=input->entry==0x498430 && !(input->texture_flags5&0x70u) &&
        !((input->desired_word^input->cache_word)&0xc10u);
    if((input->entry==0x499138 || plain_linked) && !(input->cache_word & 10u) && !(input->face_flags6 & 1u) &&
       input->polygon_count>=3 && input->polygon_count<=65535 &&
       (input->alpha_state_id==27 || input->alpha_state_id==33) && gp_render_surface_lamps()){
        const int bind=input->bound_texture!=input->texture_binding;
        gp_engine_material_state check;
        gp_engine_textured_material_result expected;
        if(identity_oracle>0){
            check=*state;
            material_full(input,&check,&expected);
        }
        if(bind&&!gp_engine_material_apply(state,1,input->texture_binding))reject("Invalid lamp texture binding");
        result->bound_texture=input->texture_binding;
        result->cache_word=input->cache_word;
        if(identity_oracle>0 && (!same_state(&check,state) || check.transition_count!=state->transition_count ||
            expected.bound_texture!=result->bound_texture || expected.cache_word!=result->cache_word ||
            expected.event_count!=(size_t)bind))reject("Lamp material prediction disagrees with original");
        return;
    }
    if(material_memo.valid&&same_input(input,&material_memo.input)&&same_state(state,&material_memo.before)){
        if(identity_oracle>0){
            gp_engine_material_state s=*state;gp_engine_textured_material_result r;
            material_full(input,&s,&r);
            const uint64_t count=state->transition_count+material_memo.result.event_count;
            if(!same_state(&s,&material_memo.after)||s.transition_count!=count||r.event_count!=material_memo.result.event_count||
               r.cache_word!=material_memo.result.cache_word||r.bound_texture!=material_memo.result.bound_texture||
               r.vertex_alpha!=material_memo.result.vertex_alpha||r.emits_fan!=material_memo.result.emits_fan||
               memcmp(r.events,material_memo.result.events,r.event_count*sizeof r.events[0])){
                fprintf(stderr,"[material-oracle] MISMATCH memoised material events entry=%08x\n",input->entry);abort();
            }
        }
        const uint64_t count=state->transition_count+material_memo.result.event_count;
        *state=material_memo.after;state->transition_count=count;
        *result=material_memo.result;material_memo.hits++;
        return;
    }
    gp_engine_material_state before=*state;
    material_full(input,state,result);
    material_memo.valid=1;material_memo.input=*input;material_memo.before=before;material_memo.after=*state;
    material_memo.result=*result;material_memo.misses++;
}
void gp_native_engine_material_memo_counts(uint64_t *hits,uint64_t *misses){
    *hits=material_memo.hits;*misses=material_memo.misses;
}
/* Direct submissions can compare the live block at the fixed OEM
 * material address, including after a guest callback. If the bytes are
 * already right, a checked write would leave the same mirror. */
static void commit_draw(gp_engine_material_owner *owner,material_words_reader direct){
    if(direct && gp_render_surface_lamps()){
        const uint32_t words[]={owner->current.current_state_word,owner->current.current_device_texture_token,
                                owner->desired_state_word,owner->desired_device_texture_token};
        if(!memcmp(gp_oem_runtime_guest()+0x57963c,words,sizeof words)){
            owner->scene_globals.cache_word=words[0];
            owner->scene_globals.desired_word=words[2];
            return;
        }
    }
    gp_native_material_commit();
}
/* On an opaque, unkeyed lamp run, 499138 can only bind the texture.
 * 498430 can do the same when it has no blend transition. Read the
 * two state bits and the live keyed flag before taking this short path.
 * The full lookup and per-event path handles first use and tracing. */
static int lamp_fans(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,
                     const gp_engine_run_face *run,size_t count,uint16_t fade_word){
    if((entry!=0x499138 && entry!=0x498430) || identity_memo_on<=0 || identity_oracle<0 ||
       gp_native_material_effect_trace() || !gp_render_surface_lamps())return 0;
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(!owner || (owner->state.alpha_state_id!=27&&owner->state.alpha_state_id!=33))return 0;
    const uint32_t cache=owner->current.current_state_word;
    const uint8_t *g=gp_oem_runtime_guest();
    if((cache&10u) || (g[address+6u]&1u) ||
       (entry!=0x499138 && ((g[decoded->texture_record_address+5u]&0x70u) ||
         ((owner->desired_state_word^cache)&0xc10u))))return 0;
    const uint32_t index=(decoded->texture_record_address-0x5429e0u)/72;
    const identity_memo *m=identity_slot(decoded,index);
    if(!identity_hit(m,decoded,index))return 0;
    const int fog=!!guest_word(g,0x579618);
    if(fog && !fog_bound)return 0;
    gp_render_fan fans[GP_ENGINE_RUN_FACES];
    if(run){
        fade_word=run[0].fade_word;
        for(size_t i=0;i<count;i++){
            if(run[i].count<3 || run[i].count>8 || (fog && fade_word!=run[i].fade_word))return 0;
            fans[i]=(gp_render_fan){run[i].vertices,run[i].count};
        }
    }else{
        if(decoded->face.vertex_count<3 || decoded->face.vertex_count>8)return 0;
        fans[0]=(gp_render_fan){decoded->face.vertices,decoded->face.vertex_count};
    }
    const uint32_t token=m->link.device_token,texture=m->texture.texture;
    const int keyed=!!(m->texture.flags&1);
    if(faces_oracle>0 && identity_oracle<=0)return 0;
    const int bind=owner->current.current_device_texture_token!=token;
    gp_engine_material_state checked;
    if(identity_oracle>0){
        gp_engine_texture ref;
        gp_engine_texture_slot_link link;
        indexed_identity(entry,address,decoded,&ref,&link);
        checked=owner->state;
        gp_engine_material_words w;
        direct_material_words(decoded->texture_record_address,address,&w);
        for(size_t i=0;i<count;i++){
            gp_engine_textured_material_input input={entry,(uint32_t)fans[i].count,cache,owner->desired_state_word,
                i?token:owner->current.current_device_texture_token,link.device_token,w.texture_flags5,w.face_flags6,
                w.opacity_fog[0],w.opacity_fog[1],w.alpha_capability,checked.alpha_state_id,
                w.blend[0],w.blend[1],w.blend[2],w.blend[3]};
            gp_engine_textured_material_result result;
            material_full(&input,&checked,&result);
            if(result.bound_texture!=token || result.cache_word!=cache || result.event_count!=(size_t)(!i&&bind))
                reject("Lamp fan events differ from full material");
        }
    }
    if(bind){
        if(!gp_engine_material_apply(&owner->state,1,token))reject("Invalid lamp texture binding");
        owner->current.current_device_texture_token=token;
    }
    if(identity_oracle>0 && (!same_state(&checked,&owner->state) ||
        checked.transition_count!=owner->state.transition_count))reject("Lamp fan state differs from full material");
    if(!run)commit_draw(owner,direct_material_words);
    const uint32_t level=(uint32_t)(int32_t)(int16_t)fade_word>>6;
    float visibility=!fog || level>=255 ? 1.f : level/255.f;
    const gp_render_material mat=gp_native_material_projected(texture,keyed);
    if(!gp_native_material_draw_projected_fans(&mat,texture,keyed,fans,count,visibility,fog_colour))reject(gp_render_error());
    if(run)commit_draw(owner,direct_material_words);
    return 1;
}
static void textured_submit(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,uint16_t fade_word,
                            uint64_t perf_a,uint64_t perf_b,material_words_reader direct){
    if(direct && !perf_a && lamp_fans(entry,address,decoded,NULL,1,fade_word))return;
    gp_engine_texture texture;gp_engine_texture_slot_link link;
    indexed_identity(entry,address,decoded,&texture,&link);
    uint64_t perf_c=perf_a?engine_perf_now():0;
    gp_engine_material_owner *owner=gp_native_material_owner();if(!owner)reject("Indexed polygon material owner absent");
    /* Read adjacent live OEM words together. This is a per-draw snapshot,
     * never a frame cache: queued objects can change material and fog. */
    gp_engine_material_words words;
    if(direct){
        direct(decoded->texture_record_address,address,&words);
        if(faces_oracle>0&&direct==direct_material_words){
            gp_engine_material_words checked;
            engine_words(0x579604,checked.opacity_fog,6);engine_words(0x5429b8,checked.blend,4);
            checked.alpha_capability=engine_word(0x5796a0);
            checked.texture_flags5=(uint8_t)(engine_word(decoded->texture_record_address+4)>>8);
            checked.face_flags6=(uint8_t)(engine_word(address+4)>>16);
            if(memcmp(checked.opacity_fog,words.opacity_fog,sizeof words.opacity_fog)||memcmp(checked.blend,words.blend,sizeof words.blend)||
               checked.alpha_capability!=words.alpha_capability||checked.texture_flags5!=words.texture_flags5||
               checked.face_flags6!=words.face_flags6){
                fprintf(stderr,"[faces-oracle] MISMATCH material words entry=%08x texture=%08x\n",entry,address);abort();
            }
        }
    }else{
        engine_words(0x579604,words.opacity_fog,6);engine_words(0x5429b8,words.blend,4);
        words.alpha_capability=engine_word(0x5796a0);
        words.texture_flags5=(uint8_t)(engine_word(decoded->texture_record_address+4)>>8);
        words.face_flags6=(uint8_t)(engine_word(address+4)>>16);
    }
    const uint32_t *opacity_fog=words.opacity_fog,*blend=words.blend;
    gp_engine_textured_material_input input={entry,(uint32_t)decoded->face.vertex_count,owner->current.current_state_word,owner->desired_state_word,owner->current.current_device_texture_token,link.device_token,
        words.texture_flags5,words.face_flags6,opacity_fog[0],opacity_fog[1],words.alpha_capability,owner->state.alpha_state_id,blend[0],blend[1],blend[2],blend[3]};
    gp_engine_textured_material_result result;
    if(direct)material_memoised(&input,&owner->state,&result);
    else material_full(&input,&owner->state,&result);
    owner->current.current_state_word=result.cache_word;owner->current.current_device_texture_token=result.bound_texture;commit_draw(owner,direct);
    float visibility=1;
    if(!decoded->fullbright&&opacity_fog[5]){
        if(!fog_bound)reject("Fog colour unavailable");
        uint32_t fog=(uint32_t)(int32_t)(int16_t)fade_word>>6;
        visibility=(fog<255?fog:255)/255.f;
    }
    uint64_t perf_d=perf_a?engine_perf_now():0;
#ifdef GP_LIGHT_PROBE
    if(gp_native_light_probe_source)gp_native_light_probe_source(entry,address);
#endif
    /* The resident renderer already accepts these 3..8 corner fans.
     * Preserve per-face observer order and the effect tracing path. */
    if(direct && decoded->face.vertex_count>=3 && decoded->face.vertex_count<=8 && gp_render_surface_lamps() &&
       !gp_native_material_effect_trace()){
        const int keyed=!!(texture.flags&1);
        const gp_render_material mat=gp_native_material_projected(texture.texture,keyed);
        const gp_render_fan fan={decoded->face.vertices,decoded->face.vertex_count};
        if(!gp_native_material_draw_projected_fans(&mat,texture.texture,keyed,&fan,1,visibility,fog_colour))reject(gp_render_error());
    }else if(!gp_native_material_draw_projected(texture.texture,!!(texture.flags&1),decoded->face.vertices,decoded->face.vertex_count,decoded->face.indices,decoded->face.index_count,visibility,fog_colour))reject(gp_render_error());
    if(perf_a)engine_perf_record(perf_a,perf_b,perf_c,perf_d,engine_perf_now());
}
/* The clipper has already written the UV identities needed for the
 * side channel. Read the linked vertices once, then take the indexed
 * submission path with the original linked material entry (not 499138).
 * Only use a proven resident texture. A first use can call the guest and
 * must stay in its original order. As in the direct indexed decoder, the
 * texture record and bounded device slot lie inside the engine image. */
static int linked_lamp_face(uint32_t address,uint32_t descriptor,unsigned alpha){
    const uint8_t *g=gp_oem_runtime_guest();
    gp_engine_view view;
    if(!descriptor || descriptor>UINT32_MAX-8 || !direct_world_view(g,&view))return 0;
    uint32_t index=engine_word(descriptor+4)&65535u;
    uint32_t record=0x5429e0u+index*72u,slot=guest_word(g,record+0x44u);
    if(!index || slot>(0x800000u-12u-0x5694d0u)/24u)return 0;
    gp_engine_textured_variant face;
    face.texture_record_address=record;face.texture_state_address=0x5694d0u+slot*24u;
    face.legacy_texture_binding=guest_word(g,face.texture_state_address+8);
    face.resource_handle=guest_word(g,record);
    if(!gp_native_engine_identity_ready(&face))return 0;
    face.opacity=(uint8_t)alpha;face.fullbright=0;
    const uint32_t red=guest_word(g,0x53e01c),green=guest_word(g,0x53e00c),blue=guest_word(g,0x53e004);
    if((red|green|blue)>255)return 0;
    uint8_t tint[4]={(uint8_t)red,(uint8_t)green,(uint8_t)blue,(uint8_t)alpha};
    uint32_t keys[GP_ENGINE_FACE_VERTICES];
    /* 4C1F04..4C1F22 puts the allocator base and end in 526D58 and
     * 526D60. Only the prefix below the current cursor belongs to live
     * draws. Do not keep pointers across a callback or cursor restore. */
    const uint32_t base=guest_word(g,0x526d58),top=guest_word(g,0x526d60);
    const uint32_t cursor=guest_word(g,0x800644);
    int direct=0;
    if(base && base<cursor && cursor<=top && top==guest_word(g,0x800640) &&
       address==guest_word(g,0x53e014)){
        gp_engine_scratch arena={g+base,base,cursor};
        gp_engine_view local=view;
        local.context=&arena;
        local.read=gp_engine_scratch_read;
        direct=gp_engine_decode_lit_edges(&local,address,tint,keys,&face.face,NULL,0);
    }
    if(!direct){
        if(!gp_engine_decode_lit_edges(&view,address,tint,keys,&face.face,NULL,0))return 0;
    }else if(faces_oracle>0){
        uint32_t ref_keys[GP_ENGINE_FACE_VERTICES];
        gp_engine_face checked;
        const gp_engine_view checked_view=current_world_view();
        if(!same_view(&view,&checked_view)||
           !gp_engine_decode_lit_edges(&checked_view,address,tint,ref_keys,&checked,NULL,0)||
           checked.vertex_count!=face.face.vertex_count||checked.index_count!=face.face.index_count||
           memcmp(checked.vertices,face.face.vertices,checked.vertex_count*sizeof *checked.vertices)||
           memcmp(checked.indices,face.face.indices,checked.index_count*sizeof *checked.indices)||
           memcmp(ref_keys,keys,checked.vertex_count*sizeof *keys))
            reject("Clipped lamp fan differs from checked decoder");
        static unsigned verified;
        if(!(++verified%100000))fprintf(stderr,"[faces-oracle] %u clipped lamp fans checked\n",verified);
    }
    int corners=face_colours(guest_word(g,0x53e000),face.face.vertices,(unsigned)face.face.vertex_count,keys);
    textured_submit(alpha==255?0x498430:0x498440,descriptor,&face,
                    (uint16_t)(guest_word(g,0x53e06e)>>16),0,0,direct_material_words);
    if(corners)face_colours(0,NULL,0,NULL);
    return 1;
}
/* Resident runs (Rewrite 3, 12 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#resident-runs).
 * Consecutive faces of one city cell with the same callback, texture object,
 * texture record, slot and opacity, drawn where textured_submit would draw
 * them one by one, with nothing between them that reads or writes what the
 * submission uses: the caller guarantees that no guest code can run (no
 * back-edge hand-over can fall due in the cell, and the identity is in the
 * memo). The texture identity and the material words are then the same for
 * every face, so they are found once. Each face's material events still run
 * in order from the owner's state, as textured_submit runs them; the guest
 * mirror of the cache words is written once, after the last face, with the
 * values the last face's commit would write. Faces whose state after their
 * events and whose fog visibility are equal form a group, whose material is
 * resolved once and which the renderer takes in one call, packet for packet.
 * GP_MATERIAL_ORACLE=1 also resolves every face's own material and stops on
 * any difference from its group's. */
int gp_native_engine_textured_run(uint32_t entry,uint32_t address,const gp_engine_textured_variant *shared,
                                  const gp_engine_run_face *faces,size_t count,material_words_reader direct){
    if(!active)return 0;
    if(!count)return 1;
    if(count>GP_ENGINE_RUN_FACES)reject("Resident run longer than a city shape");
    if(direct && lamp_fans(entry,address,shared,faces,count,0))return 1;
    if(!gp_native_engine_identity_ready(shared))reject("Resident run without a ready texture identity");
    gp_engine_texture texture;gp_engine_texture_slot_link link;
    indexed_identity(entry,address,shared,&texture,&link);
    gp_engine_material_owner *owner=gp_native_material_owner();if(!owner)reject("Indexed polygon material owner absent");
    gp_engine_material_words words;
    if(direct)direct(shared->texture_record_address,address,&words);
    else{
        engine_words(0x579604,words.opacity_fog,6);engine_words(0x5429b8,words.blend,4);
        words.alpha_capability=engine_word(0x5796a0);
        words.texture_flags5=(uint8_t)(engine_word(shared->texture_record_address+4)>>8);
        words.face_flags6=(uint8_t)(engine_word(address+4)>>16);
    }
    const uint32_t *opacity_fog=words.opacity_fog,*blend=words.blend;
    const int fogged=!shared->fullbright&&opacity_fog[5];
    if(fogged&&!fog_bound)reject("Fog colour unavailable");
    const int keyed=!!(texture.flags&1);
    gp_render_fan fans[GP_ENGINE_RUN_FACES];size_t grouped=0;
    gp_engine_material_state group_state;gp_render_material group_material;float group_visibility=1;
    for(size_t i=0;i<count;i++){
        gp_engine_textured_material_input input={entry,faces[i].count,owner->current.current_state_word,owner->desired_state_word,owner->current.current_device_texture_token,link.device_token,
            words.texture_flags5,words.face_flags6,opacity_fog[0],opacity_fog[1],words.alpha_capability,owner->state.alpha_state_id,blend[0],blend[1],blend[2],blend[3]};
        gp_engine_textured_material_result result;
        if(direct)material_memoised(&input,&owner->state,&result);
        else material_full(&input,&owner->state,&result);
        owner->current.current_state_word=result.cache_word;owner->current.current_device_texture_token=result.bound_texture;
        float visibility=1;
        if(fogged){
            uint32_t fog=(uint32_t)(int32_t)(int16_t)faces[i].fade_word>>6;
            visibility=(fog<255?fog:255)/255.f;
        }
        if(grouped&&(memcmp(&visibility,&group_visibility,sizeof visibility)||!same_state(&owner->state,&group_state))){
            if(!gp_native_material_draw_projected_fans(&group_material,texture.texture,keyed,fans,grouped,group_visibility,fog_colour))reject(gp_render_error());
            grouped=0;
        }
        if(!grouped){
            group_state=owner->state;group_visibility=visibility;
            group_material=gp_native_material_projected(texture.texture,keyed);
        }else if(identity_oracle>0){
            const gp_render_material own=gp_native_material_projected(texture.texture,keyed);
            if(memcmp(&own,&group_material,sizeof own)){
                fprintf(stderr,"[material-oracle] MISMATCH resident run face %zu of %zu entry=%08x texture=%08x\n",i,count,entry,address);abort();
            }
        }
        fans[grouped++]=(gp_render_fan){faces[i].vertices,faces[i].count};
    }
    if(!gp_native_material_draw_projected_fans(&group_material,texture.texture,keyed,fans,grouped,group_visibility,fog_colour))reject(gp_render_error());
    commit_draw(owner,direct);
    return 1;
}
void gp_native_engine_require_primitive(uint32_t entry){
    if(active){fprintf(stderr,"[native-render] Unimplemented direct engine primitive 0x%08x; refusing legacy graphics fallback\n",entry);abort();}
}
