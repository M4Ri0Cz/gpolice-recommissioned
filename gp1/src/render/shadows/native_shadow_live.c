#include "native_shadow_live.h"
#include "native_shadow_collision.h"
#include "native_shadow_mesh.h"
#include "native_shadow_project.h"
#include "native_shadow_surfaces.h"
#include "vehicle_shadows.h"
#include "cockpit_shadows.h"
#include "shadow_distance.h"
#include "models.h"
#include "native_shadow_casters.h"
#include "engine_geometry.h"
#include "engine_live_material.h"
#include "native_render.h"
#include "weapon_fx.h"
#include "surface_marks.h"
#include "win32hle.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
/* The shared Havoc/Venom interior is drawn larger than either hull. As in
 * the sequel (gp2 render.cpp cockpit_world_scale), its scale is the drawn
 * cockpit's half-width over the exterior cabin's: the original interior
 * spans x -2,186.9..2,182.7 in the camera's axes (half-width 2,184.8; the
 * widescreen braces of cockpit_extension.c reach 2,334.8 and are left out),
 * and the cabins are 373.80 (Havoc) and 374.06 (Venom) either side of the
 * centre line in models.h. Measured 10 December 2026 (docs/SHADOWS.md). */
#define GP_COCKPIT_HALF_WIDTH 2184.8
#define GP_COCKPIT_SCALE_HAVOC (GP_COCKPIT_HALF_WIDTH/373.8046875)
#define GP_COCKPIT_SCALE_VENOM (GP_COCKPIT_HALF_WIDTH/374.0625)
/* Every cockpit point lies within this many world units of the eye along
 * each axis. The drawn cockpit spans x -2,334.8..2,334.8, y -7,569.1..3,426.7
 * and z 1,021.0..7,933.4 in the camera's axes, at most 11,212 units from
 * the eye, or 1,920 world units at the Venom's scale, the smaller. As in the
 * sequel, a frame with no caster within this reach skips the capture. A
 * cockpit found to reach farther switches the test off for the session. */
#define GP_COCKPIT_REACH 2048.

static struct {
    int enabled,muted,ready,mesh_attempted,mesh_ready,scoped,trace,frame_open,pending_ready,world_complete;
    unsigned queue_depth,draw_depth;
    int draw_suppressed,vehicle_camera_ready,gpu;
    gp_vehicle_shadows *vehicles;
    unsigned opacity,setting,distance_percent;
    int draw_faded;
    uint32_t last_report;
    uint64_t updates,prepared,queue_calls,queue_ready,shadow_matches,model_matches,
        record_matches,camera_ready,
        projected,matched,omitted,staged,submitted,build_ms,original_draws,original_packets;
    uint32_t player,shadow,model,world,projected_slot,pending_slot,receiver_owner;
    uint32_t projected_transform,pending_transform;
    int32_t origin[3];int16_t basis[9];
    gp_native_shadow_mesh *mesh;
    gp_native_shadow_surfaces *surfaces;
    int surfaces_started;
    gp_native_shadow_geometry *geometry,*pending;
    gp_native_shadow_camera projected_camera,pending_camera;
    /* Cockpit shadows (docs/SHADOWS.md#cockpit-shadows). */
    gp_cockpit_shadows *cockpit;int cockpit_active,cockpit_failed,cockpit_off;
    gp_cockpit_caster *cockpit_casters;size_t cockpit_capacity;uint64_t cockpit_frames;double cockpit_scale,cockpit_reach;
    float trace_x[3],trace_y[3];uint8_t trace_before[3][4],trace_after[3][4];
    int trace_valid[3],trace_after_valid[3];
} live;
static unsigned debug_generation;
static int debug_seen,debug_armed;
void gp_native_shadow_debug_suspend(void){debug_armed=0;}
void gp_native_shadow_debug_input(int down,int active,unsigned generation){
    if(!debug_seen||generation!=debug_generation){
        debug_seen=1;debug_generation=generation;debug_armed=0;
    }
    if(!active){debug_armed=0;return;}
    if(!down){debug_armed=1;return;}
    if(!debug_armed)return;
    debug_armed=0;
    if(live.queue_depth||live.draw_depth||live.scoped)return;
    if(!live.enabled||live.setting==0){
        if(!gp_native_engine_active()||
           !gp_native_shadow_live_configure(5,live.distance_percent,live.opacity))return;
    }else live.muted=!live.muted;
    live.pending_ready=live.mesh_attempted=live.mesh_ready=0;
    fprintf(stderr,"[native-shadow-debug] F4 vehicle shadows %s (session only)\n",
        live.muted?"OFF":"ON");
}
static int read_bytes(uint32_t address,void *out,size_t n){
    static int owned=-1; /* GP_OWNED_READS=0: the checked path, as in oem_runtime.c */
    if(owned<0){const char *v=getenv("GP_OWNED_READS");owned=!(v&&!strcmp(v,"0"));}
    if(!owned)return address && address<=UINT32_MAX-n && hle_vm_read(address,out,n);
    return address && address<=UINT32_MAX-n && hle_vm_read_owned(address,out,n);
}
static int word(uint32_t address,uint32_t *out){
    uint8_t b[4];if(!read_bytes(address,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    return 1;
}
static int source_craft(uint32_t slot){
    return slot==0x5142c8?GP_NATIVE_SHADOW_HAVOC:
           slot==0x5144a4?GP_NATIVE_SHADOW_VENOM:0;
}
static int enhanced(void){return live.enabled&&!live.muted&&live.setting>=2;}
static int caster_allowed(uint32_t model,const gp_vehicle_source *source){
    return enhanced()&&gp_native_shadow_caster_allowed(read_bytes,model,source,live.setting);
}
/* caster_allowed rejects the model whatever its source: without enhanced
 * shadows, and for ambient traffic at Medium (setting 3). */
static int caster_excluded(uint32_t model){
    return !enhanced()||gp_native_shadow_caster_excluded(read_bytes,model,live.setting);
}
static uint32_t shadow_range(void){
    uint32_t overall;
    return word(0x53dff4,&overall)?gp_shadow_distance_limit(overall,live.distance_percent):0;
}
static double player_fade(const gp_native_shadow_camera *c){
    return gp_shadow_distance_fade(live.origin,c->position,shadow_range(),live.distance_percent<100);
}
static unsigned player_opacity(const gp_native_shadow_camera *c){
    return (unsigned)lround(live.opacity*player_fade(c));
}
static void capture_surface(const gp_render_vertex *,size_t,const uint32_t *,size_t);
static void capture_cockpit(uint32_t,int,const gp_render_vertex *,size_t,const uint32_t *,size_t);
static void collect_casters(void);
static void vehicle_camera(void);
static void trace_depth(void);
static void trace_colour_after(void);
int gp_native_shadow_live_configure(unsigned setting,unsigned distance_percent,unsigned opacity){
    if(opacity>255||setting>5||distance_percent>100)return 0;
    gp_native_shadow_live_detach();
    live.opacity=opacity;live.setting=setting;live.distance_percent=distance_percent;
    /* The receiver worker (docs/GPU-RESIDENT-GEOMETRY.md#receiver-thread),
     * configured before the receiver sets are created. */
    gp_native_shadow_surfaces_thread_configure();
    live.vehicles=gp_vehicle_shadows_create();
    live.surfaces=gp_native_shadow_surfaces_create();
    live.mesh=gp_native_shadow_mesh_create();
    live.geometry=gp_native_shadow_geometry_create();
    live.pending=gp_native_shadow_geometry_create();
    if(!live.vehicles||!live.surfaces||!live.mesh||!live.geometry||!live.pending){gp_native_shadow_live_detach();return 0;}
    const char *backend=getenv("GP_SHADOW_BACKEND");
    if(backend&&strcmp(backend,"cpu")&&strcmp(backend,"stencil")){
        fprintf(stderr,"[native-shadow] GP_SHADOW_BACKEND must be cpu or stencil\n");gp_native_shadow_live_detach();return 0;
    }
    live.gpu=(!backend||strcmp(backend,"cpu"))&&gp_render_shadow_stencil_available();
    if(live.gpu&&!gp_vehicle_shadows_stencil(live.vehicles,gp_render_shadow_stencil)){
        gp_native_shadow_live_detach();return 0;
    }
    fprintf(stderr,"[native-shadow] backend=%s\n",live.gpu?"gpu-stencil":"cpu");
    gp_native_material_world_observer(capture_surface);
    live.cockpit_scale=GP_COCKPIT_SCALE_HAVOC;live.cockpit_reach=GP_COCKPIT_REACH;
    live.cockpit=gp_cockpit_shadows_create();
    if(!live.cockpit){gp_native_shadow_live_detach();return 0;}
    {const char *v=getenv("GP_COCKPIT_SHADOWS");live.cockpit_off=v&&(!strcmp(v,"0")||!strcmp(v,"off"));}
    gp_native_material_cockpit_observer(capture_cockpit);
    live.opacity=opacity;live.enabled=1;
    live.trace=getenv("GP_SHADOW_TRACE")!=NULL;
    return 1;
}
void gp_native_shadow_live_detach(void){
    if(live.draw_suppressed)gp_render_suppress_draws(0);
    if(live.draw_faded)gp_render_draw_opacity(1);
    gp_native_material_world_observer(NULL);
    gp_native_material_cockpit_observer(NULL);
    gp_cockpit_shadows_destroy(live.cockpit);free(live.cockpit_casters);
    gp_vehicle_shadows_destroy(live.vehicles);
    gp_native_shadow_surfaces_destroy(live.surfaces);
    gp_native_shadow_surfaces_thread_stop(); /* after the last receiver set */
    gp_native_shadow_mesh_destroy(live.mesh);
    gp_native_shadow_geometry_destroy(live.geometry);
    gp_native_shadow_geometry_destroy(live.pending);
    memset(&live,0,sizeof live);
}
void gp_native_shadow_live_frame_begin(int game_phase){
    if(live.queue_depth||live.scoped||live.draw_depth){
        fprintf(stderr,"[native-shadow] Frame began inside original queue\n");abort();
    }
    live.pending_ready=0;
    live.world_complete=0;
    live.surfaces_started=0;
    live.receiver_owner=0;live.vehicle_camera_ready=0;gp_vehicle_shadows_begin(live.vehicles);
    memset(live.trace_after_valid,0,sizeof live.trace_after_valid);
    live.frame_open=live.enabled&&game_phase;
    gp_weapon_fx_frame_begin(game_phase);
    /* Cast light (docs/WEAPON-EFFECTS.md#cast-light) falls on the opaque world
     * alone, so the blended effects wait for it as they do for the shadows,
     * and for the soot of the surface marks (docs/WEAPON-EFFECTS.md#marks). */
    if(((live.frame_open&&live.gpu&&enhanced())||gp_render_bloom_active()||(game_phase&&(gp_weapon_fx_lights()||gp_weapon_fx_marks())))&&
       !gp_render_world_effects_begin()){
        fprintf(stderr,"[native-shadow] Cannot defer world effects: %s\n",gp_render_error());abort();
    }
}
static int camera(gp_native_shadow_camera *out);
static void shutter_camera(void){
    gp_native_shadow_camera c;
    gp_shutter_pose pose={0};
    uint32_t paused,gate;
    gp_render_phase phase;
    if(!gp_native_engine_phase(&phase)||phase!=GP_RENDER_GAME)return;
    if(!word(0x5324ac,&gate)||gate!=1||!word(0x532494,&paused)||paused||
       !word(0x531314,&pose.player)||!pose.player||!word(0x509e90,&pose.time_ms)||
       !read_bytes(0x509e88,&pose.mission,1)||pose.player>UINT32_MAX-0x1f7||
       !read_bytes(pose.player+0x1f3,&pose.health,sizeof pose.health)||!camera(&c)){
        gp_render_shutter_pose(NULL);
        return;
    }
    memcpy(pose.position,c.position,sizeof pose.position);
    memcpy(pose.basis,c.matrix,sizeof pose.basis);
    pose.origin_x=c.view.origin_x;pose.origin_y=c.view.origin_y;
    pose.focal_x=c.focal_x;pose.focal_y=c.focal_y;
    pose.near_z=c.view.near_depth;pose.far_z=c.view.far_depth;
    /* The player's craft: its root position and basis, and the Havoc or
     * Venom mesh bounds (models.h) about it. */
    uint32_t root,shadow,model,slot;
    if(word(pose.player+0x2c,&root)&&root&&read_bytes(root+0x68,pose.craft,sizeof pose.craft)&&
       read_bytes(root+0x36,pose.craft_basis,sizeof pose.craft_basis)&&
       word(0x531304,&shadow)&&shadow&&word(shadow+0x30,&model)&&model&&word(model+0x28,&slot)&&
       gp_native_shadow_craft_bounds(source_craft(slot),pose.craft_low,pose.craft_high)){
        /* A margin for the depth buffer's precision at a chase-view distance. */
        for(int i=0;i<3;i++){pose.craft_low[i]-=64;pose.craft_high[i]+=64;}
    }
    gp_render_shutter_pose(&pose);
}
/* The enhanced-shadow work here is GP_FRAME_PARTS's shadows part, less any
   renderer submission made inside it (docs/FRAME-PARTS.md). Its only exit is the
   end of the function. */
void gp_native_shadow_live_world_complete(void){
    gp_render_part_span parts_span=gp_render_part_open();
    gp_weapon_fx_world_complete();
    if(live.queue_depth||live.scoped||live.draw_depth){
        fprintf(stderr,"[native-shadow] Frame ended inside original queue\n");abort();
    }
    if(!live.gpu&&live.frame_open&&enhanced()&&!live.world_complete&&live.pending_ready&&player_opacity(&live.pending_camera)){
        gp_render_phase phase;uint32_t gate,player,shadow,model,slot;
        if(gp_native_engine_active()&&gp_native_engine_phase(&phase)&&
           phase==GP_RENDER_GAME&&word(0x5324ac,&gate)&&gate==1&&
           word(0x531314,&player)&&player==live.player&&
           word(0x531304,&shadow)&&shadow==live.shadow&&
           word(shadow+0x30,&model)&&model==live.model&&
           word(model+0x28,&slot)&&slot==live.pending_slot){
            int refined=1;
            if(live.surfaces_started&&gp_native_shadow_surfaces_count(live.surfaces)){
                refined=gp_native_shadow_mesh_receive_surfaces(live.mesh,live.surfaces,player_opacity(&live.pending_camera))&&
                    gp_native_shadow_project_mesh(live.geometry,live.mesh,&live.pending_camera);
                if(refined){
                    gp_native_shadow_geometry_copy(live.pending,live.geometry);
                    if(live.trace&&live.submitted<3)fprintf(stderr,"[native-shadow-surfaces] retained=%zu triangles=%zu\n",
                        gp_native_shadow_surfaces_count(live.surfaces),gp_native_shadow_mesh_count(live.mesh));
                }else if(live.trace)fprintf(stderr,"[native-shadow-surfaces] first-hit refinement failed; omitted this frame\n");
            }
            /* Never reuse an earlier/unoccluded mesh after a failed refinement. */
            if(refined){
            trace_depth();
            uint8_t *crop_before=NULL,*crop_after=NULL;
            size_t crop_pixels=0,after_pixels=0;
            int x0=0,y0=0,x1=0,y1=0;
            if(live.trace&&live.submitted==0){
                const gp_render_vertex *v=gp_native_shadow_vertices(live.pending);
                size_t n=gp_native_shadow_vertex_count(live.pending);
                if(v&&n){
                    float minx=v[0].x,maxx=v[0].x,miny=v[0].y,maxy=v[0].y;
                    for(size_t i=1;i<n;i++){
                        if(v[i].x<minx)minx=v[i].x;if(v[i].x>maxx)maxx=v[i].x;
                        if(v[i].y<miny)miny=v[i].y;if(v[i].y>maxy)maxy=v[i].y;
                    }
                    x0=(int)fmaxf(0,floorf(minx));y0=(int)fmaxf(0,floorf(miny));
                    x1=(int)fminf(live.pending_camera.view.width,ceilf(maxx)+1);
                    y1=(int)fminf(live.pending_camera.view.height,ceilf(maxy)+1);
                    if(x1>x0&&y1>y0)
                        (void)gp_render_debug_color_region(x0,y0,x1,y1,
                            &crop_before,&crop_pixels);
                }
            }
            if(!gp_native_shadow_submit(live.pending)){
                fprintf(stderr,"[native-shadow] Enhanced C060 draw failed: %s\n",gp_render_error());
                abort();
            }
            if(crop_before&&gp_render_debug_color_region(x0,y0,x1,y1,
                    &crop_after,&after_pixels)&&after_pixels==crop_pixels){
                size_t changed=0,darkened=0,brightened=0;
                for(size_t i=0;i<crop_pixels;i++){
                    const uint8_t *a=crop_before+i*4,*b=crop_after+i*4;
                    int before=a[0]+a[1]+a[2],after=b[0]+b[1]+b[2];
                    if(before!=after)changed++;
                    if(after<before)darkened++;
                    if(after>before)brightened++;
                }
                fprintf(stderr,"[native-shadow-footprint] rect=%d,%d..%d,%d pixels=%zu changed=%zu darkened=%zu brightened=%zu\n",
                    x0,y0,x1,y1,crop_pixels,changed,darkened,brightened);
            }
            free(crop_before);free(crop_after);
            trace_colour_after();
            live.submitted++;
            }
        }
    }
    if(live.gpu&&live.frame_open&&enhanced()&&!live.world_complete&&live.ready){
        uint32_t gate,player,shadow,model,slot;
        if(word(0x5324ac,&gate)&&gate==1&&word(0x531314,&player)&&player==live.player&&
           word(0x531304,&shadow)&&shadow==live.shadow&&word(shadow+0x30,&model)&&model==live.model&&
           word(model+0x28,&slot)&&source_craft(slot)){
            static gp_vehicle_source player_sources[2];
            unsigned index=source_craft(slot)==GP_NATIVE_SHADOW_VENOM;
            const GPShadowSource *p=index?&venom_source:&havoc_source;
            live.cockpit_scale=index?GP_COCKPIT_SCALE_VENOM:GP_COCKPIT_SCALE_HAVOC;
            player_sources[index]=(gp_vehicle_source){0,0,index?"player Venom":"player Havoc",p->v,p->t,p->nv,p->nt};
            vehicle_camera();
            gp_vehicle_shadows_add(live.vehicles,live.model,&player_sources[index],live.origin,live.basis,256);
            gp_vehicle_shadows_owner(live.vehicles,live.model,live.player);
            gp_vehicle_shadows_player(live.vehicles,live.model);
        }
    }
    if(live.frame_open&&enhanced()&&!live.world_complete)collect_casters();
    if(live.frame_open&&enhanced()&&!live.world_complete&&
       !gp_vehicle_shadows_submit(live.vehicles,live.opacity,live.trace)){
        fprintf(stderr,"[native-shadow] Vehicle shadow draw failed: %s\n",gp_render_error());abort();
    }
    live.pending_ready=0;
    live.world_complete=1;
    if(!gp_render_haze_opaque_end()){fprintf(stderr,"[haze] %s\n",gp_render_error());abort();}
    gp_weapon_fx_lights_apply();
    if(!gp_render_world_effects_end()){
        fprintf(stderr,"[native-shadow] World effects replay failed: %s\n",gp_render_error());abort();
    }
    if(gp_render_shutter_enabled())shutter_camera();
    if(!gp_render_bloom_world_end()){fprintf(stderr,"[bloom] %s\n",gp_render_error());abort();}
    gp_native_material_depth_layer(2);
    gp_render_part_close(GP_PART_SHADOWS,parts_span);
}
void gp_native_shadow_live_frame_end(void){
    if(live.queue_depth||live.scoped||live.draw_depth){
        fprintf(stderr,"[native-shadow] Frame ended inside original queue\n");abort();
    }
    if(live.trace){
        for(unsigned band=0;band<3;band++)if(live.trace_after_valid[band]){
            uint8_t final[4];
            if(gp_render_debug_color_at(live.trace_x[band],live.trace_y[band],final))
                fprintf(stderr,"[native-shadow-final-colour] band=%u xy=%.1f,%.1f after=%u,%u,%u final=%u,%u,%u retained=%d\n",
                    band,live.trace_x[band],live.trace_y[band],
                    live.trace_after[band][0],live.trace_after[band][1],live.trace_after[band][2],
                    final[0],final[1],final[2],
                    memcmp(final,live.trace_after[band],3)==0);
        }
    }
    memset(live.trace_after_valid,0,sizeof live.trace_after_valid);
    live.pending_ready=live.frame_open=live.world_complete=0;live.cockpit_active=0;
}
/* Original C060 refreshed the player transform at the update tick before
 * reading its basis/position. Preserve exactly that source order. */
static void refresh(uint32_t root,uint32_t tick){
    uint32_t a=g_eax,b=g_ebx,c=g_ecx,d=g_edx,si=g_esi,di=g_edi,bp=g_ebp,sp=g_esp;
    g_eax=root;(void)hle_call_guest(0x479b68,0,NULL);
    g_eax=root;g_edx=tick;(void)hle_call_guest(0x479c34,0,NULL);
    g_eax=a;g_ebx=b;g_ecx=c;g_edx=d;g_esi=si;g_edi=di;g_ebp=bp;g_esp=sp;
}
static void report(void){
    if(!live.trace)return;
    uint32_t now=hle_ticks_ms();
    if(live.last_report && (uint32_t)(now-live.last_report)<1000)return;
    live.last_report=now;
        fprintf(stderr,"[native-shadow] updates=%llu prepared=%llu queue=%llu ready=%llu shadow=%llu model=%llu record=%llu camera=%llu projected=%llu matched=%llu omitted=%llu staged=%llu submitted=%llu build_ms=%llu probes=%u triangles=%zu\n",
        (unsigned long long)live.updates,(unsigned long long)live.prepared,
        (unsigned long long)live.queue_calls,(unsigned long long)live.queue_ready,
        (unsigned long long)live.shadow_matches,(unsigned long long)live.model_matches,
        (unsigned long long)live.record_matches,(unsigned long long)live.camera_ready,
        (unsigned long long)live.projected,
        (unsigned long long)live.matched,(unsigned long long)live.omitted,
        (unsigned long long)live.staged,
        (unsigned long long)live.submitted,(unsigned long long)live.build_ms,
        live.mesh?gp_native_shadow_mesh_stats(live.mesh)->probes:0,
        gp_native_shadow_mesh_count(live.mesh));
    fprintf(stderr,"[native-shadow-original] draws=%llu packets=%llu\n",
        (unsigned long long)live.original_draws,(unsigned long long)live.original_packets);
}
void gp_native_shadow_live_update(uint32_t tick){
    live.ready=live.mesh_attempted=live.mesh_ready=0;
    live.pending_ready=0;
    if(!live.enabled)return;
    live.updates++;report();
    uint32_t gate,player,shadow,root,model,slot,world_holder,world;
    int32_t origin[3];int16_t basis[9];
    if(!word(0x5324ac,&gate)||gate!=1||
       !word(0x531314,&player)||!player||
       !word(0x531304,&shadow)||!shadow||
       !word(player+0x2c,&root)||!root||
       !word(shadow+0x30,&model)||!model||
       !word(model+0x28,&slot)||!source_craft(slot)||
       !word(player+0x38,&world_holder)||!world_holder||
       !word(world_holder+0x28,&world))return;
    refresh(root,tick);
    if(!read_bytes(root+0x36,basis,sizeof basis)||
       !read_bytes(root+0x68,origin,sizeof origin))return;
    memcpy(live.origin,origin,sizeof origin);
    memcpy(live.basis,basis,sizeof basis);
    live.player=player;live.shadow=shadow;live.model=model;live.world=world;
    live.ready=1;
}
static int camera(gp_native_shadow_camera *out){
    gp_render_phase phase;uint32_t view,width,height,x,y;
    if(!gp_native_engine_active()||!gp_native_engine_phase(&phase)||
       phase!=GP_RENDER_GAME||!gp_native_engine_view(&out->view)||
       !word(0x541d60,&view)||!view||
       !read_bytes(view+0x16,out->position,sizeof out->position)||
       !read_bytes(0x53dea4,out->matrix,sizeof out->matrix)||
       !read_bytes(0x53e05c,&out->focal_x,2)||
       !read_bytes(0x53e05e,&out->focal_y,2)||
       !word(0x588afc,&width)||!word(0x588b00,&height)||
       !word(0x5429d0,&x)||!word(0x5429d4,&y))return 0;
    out->view.width=(int32_t)width;out->view.height=(int32_t)height;
    out->view.origin_x=(int32_t)x;out->view.origin_y=(int32_t)y;
    return 1;
}
static void vehicle_camera(void){
    if(live.vehicle_camera_ready)return;
    gp_native_shadow_camera c;
    if(camera(&c)){
        uint32_t overall=0;word(0x53dff4,&overall);
        gp_vehicle_shadows_distance(live.vehicles,overall,live.distance_percent);
        gp_vehicle_shadows_camera(live.vehicles,&c);live.vehicle_camera_ready=1;
    }
}
static void refresh_caster(uint32_t model,uint32_t tick){
    uint32_t a=g_eax,b=g_ebx,c=g_ecx,d=g_edx,si=g_esi,di=g_edi,bp=g_ebp,sp=g_esp;
    g_eax=model;g_edx=tick;(void)hle_call_guest(0x47a59c,0,NULL);
    g_eax=a;g_ebx=b;g_ecx=c;g_edx=d;g_esi=si;g_edi=di;g_ebp=bp;g_esp=sp;
}
static int caster_seen(void *context,uint32_t model){return gp_vehicle_shadows_seen(context,model);}
uint8_t gp_native_shadow_animation_visibility(uint32_t flags,uint8_t current){
    /* Animation runs before engine_begin. live.enabled belongs to the native
     * session; requiring an open draw frame here would skip every outer tick. */
    if((current&1)||!enhanced()||live.setting<3||flags<0x7c)return current;
    uint32_t player,tick,distance,view,gate;int32_t eye[3];
    if(!word(0x5324ac,&gate)||gate!=1||!word(0x531314,&player)||!player||
       !word(0x509e90,&tick)||!word(0x53dff4,&distance)||
       !word(0x541d60,&view)||!view||view>UINT32_MAX-0x22||
       !read_bytes(view+0x16,eye,sizeof eye))return current;
    distance=gp_shadow_distance_limit(distance,live.distance_percent);
    const gp_native_shadow_caster_io io={.read=read_bytes,.refresh=refresh_caster,.allowed=caster_allowed,
        .excluded=caster_excluded};
    uint32_t model=gp_native_shadow_caster_needs_animation(&io,flags-0x7c,player,tick,eye,distance);
    if(!model)return current;
    if(live.trace){
        static unsigned hits;
        if(hits++<32||hits%1200==0){
            int16_t basis[9];int32_t origin[3];
            if(read_bytes(model+0x3e,basis,sizeof basis)&&read_bytes(model+0x54,origin,sizeof origin))
                fprintf(stderr,"[shadow-animation] tick=%u model=%08x raw=%02x origin=%d,%d,%d basis=%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                    tick,model,current,origin[0],origin[1],origin[2],basis[0],basis[1],basis[2],basis[3],basis[4],basis[5],basis[6],basis[7],basis[8]);
        }
    }
    return (uint8_t)(current|1u);
}
typedef struct {uint32_t distance;unsigned added;} Collection;
static Collection collection;
static void trace_fragment(const char *path,uint32_t model,const gp_vehicle_source *source,
    const int32_t origin[3]){
    if(!live.trace||!source->shape_scale||source->nf)return;
    static unsigned samples;uint32_t face;
    if((samples++<64||samples%480==0)&&word(model+0x96,&face))
        fprintf(stderr,"[shadow-debris] path=%s model=%08x face=%u vertices=%u triangles=%u origin=%d,%d,%d\n",
            path,model,face,source->nv,source->nt,origin[0],origin[1],origin[2]);
}
static void emit_caster(void *context,uint32_t model,const gp_vehicle_source *source,
    const int32_t origin[3],const int16_t basis[9],uint16_t scale){
    if(caster_allowed(model,source)&&gp_vehicle_shadows_add_offscreen(context,model,source,origin,basis,scale,collection.distance)){
        gp_vehicle_shadows_owner(context,model,gp_native_shadow_caster_owner(read_bytes,model));
        trace_fragment("registry",model,source,origin);
        collection.added++;
    }
}
static void collect_casters(void){
    if(live.setting<3)return;
    uint32_t tick,gate,player;
    if(!word(0x5324ac,&gate)||gate!=1||!word(0x531314,&player)||!player||
       !word(0x53b8b8,&tick)||!word(0x53dff4,&collection.distance)||
       !collection.distance||collection.distance>8388608)return;
    collection.distance=gp_shadow_distance_limit(collection.distance,live.distance_percent);
    if(!collection.distance)return;
    vehicle_camera();collection.added=0;
    const gp_native_shadow_caster_io io={read_bytes,refresh_caster,caster_seen,emit_caster,live.vehicles,caster_allowed,
        caster_excluded};
    size_t examined=gp_native_shadow_casters_collect(&io,player,tick);
    if(live.trace){static unsigned frame,hits;if(++frame%120==0||(collection.added&&hits++<12))fprintf(stderr,
        "[vehicle-shadow-offscreen] registered=%zu candidates=%zu added=%u distance=%u\n",
        gp_native_shadow_casters_count(),examined,collection.added,collection.distance);}
}
static void capture_surface(const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t count){
    if(!live.frame_open||!enhanced()||live.world_complete||live.draw_suppressed)return;
    if(!live.gpu&&live.ready&&!live.surfaces_started){
        gp_native_shadow_camera c;uint32_t slot;
        if(camera(&c)&&word(live.model+0x28,&slot)){
            gp_native_shadow_surfaces_begin(live.surfaces,&c,live.origin,
                gp_native_shadow_caster_floor(source_craft(slot),live.origin,live.basis));
            gp_native_shadow_surfaces_exclude(live.surfaces,live.player);
            live.surfaces_started=1;
        }
    }
    gp_native_shadow_surfaces *player=live.surfaces_started?live.surfaces:NULL;
    vehicle_camera();
    gp_native_shadow_surfaces_owner(player,live.receiver_owner);
    gp_vehicle_shadows_receiver_owner(live.vehicles,live.receiver_owner);
    gp_vehicle_shadows_surface_pair(live.vehicles,player,v,n,idx,count);
}
void gp_native_shadow_live_queue_begin(uint32_t record){
    if(live.enabled)live.queue_calls++;
    if(live.queue_depth==UINT32_MAX){
        fprintf(stderr,"[native-shadow] Original queue nesting exceeded bound\n");abort();
    }
    if(live.queue_depth++)return;
    live.scoped=0;
    if(!live.enabled||!live.frame_open||live.world_complete||!live.ready||!record)return;
    live.queue_ready++;
    uint32_t shadow,model,slot,record_model,record_slot,record_transform;
    gp_native_shadow_camera c;
    if(!word(0x531304,&shadow)||shadow!=live.shadow)return;
    live.shadow_matches++;
    if(!word(shadow+0x30,&model)||model!=live.model)return;
    live.model_matches++;
    if(!word(model+0x28,&slot)||!source_craft(slot)||
       !word(record+10,&record_model)||
       !word(record+2,&record_slot)||!word(record+6,&record_transform)||!record_transform)return;
    if(live.trace&&live.queue_ready<=8)
        fprintf(stderr,"[native-shadow-record] record=%08x model=%08x expected=%08x slot=%08x expected_slot=%08x\n",
            record,record_model,model,record_slot,slot);
    if(record_model!=model||record_slot!=slot)return;
    live.record_matches++;
    if(!enhanced()){
        if(live.setting==1&&!live.muted&&!camera(&live.projected_camera))return;
        live.projected_slot=slot;live.projected_transform=record_transform;
        live.scoped=1;return;
    }
    if(!camera(&c))return;
    live.camera_ready++;
    if(live.gpu||!player_opacity(&c)){
        live.projected_camera=c;live.projected_slot=slot;live.projected_transform=record_transform;
        live.scoped=1;live.matched++;return;
    }
    if(!live.mesh_attempted){
        uint32_t started=hle_ticks_ms();
        live.mesh_attempted=1;
        live.mesh_ready=live.surfaces_started&&gp_native_shadow_surfaces_count(live.surfaces)&&
            gp_native_shadow_mesh_prepare_visible(live.mesh,(unsigned)source_craft(slot),
                live.origin,live.basis,live.surfaces,player_opacity(&c));
        if(!live.mesh_ready)live.mesh_ready=gp_native_shadow_mesh_prepare(live.mesh,
            (unsigned)source_craft(slot),live.origin,live.basis,
            gp_native_shadow_collision_query,&live.world,player_opacity(&c));
        live.build_ms+=(uint32_t)(hle_ticks_ms()-started);
        if(live.mesh_ready)live.prepared++;
    }
    if(!live.mesh_ready)return;
    if(!gp_native_shadow_project_mesh(live.geometry,live.mesh,&c))return;
    live.projected_camera=c;
    live.projected_slot=slot;
    live.projected_transform=record_transform;
    live.projected++;
    if(live.trace&&live.projected<=8){
        float min_x=0,max_x=0,min_y=0,max_y=0;
        const gp_render_vertex *vertices=gp_native_shadow_vertices(live.geometry);
        size_t vertex_count=gp_native_shadow_vertex_count(live.geometry);
        if(vertex_count){
            min_x=max_x=vertices[0].x;min_y=max_y=vertices[0].y;
            for(size_t i=1;i<vertex_count;i++){
                if(vertices[i].x<min_x)min_x=vertices[i].x;
                if(vertices[i].x>max_x)max_x=vertices[i].x;
                if(vertices[i].y<min_y)min_y=vertices[i].y;
                if(vertices[i].y>max_y)max_y=vertices[i].y;
            }
        }
        fprintf(stderr,"[native-shadow-projection] vertices=%zu indices=%zu bounds=%.1f,%.1f..%.1f,%.1f view=%dx%d origin=%d,%d near=%.0f far=%.0f\n",
            gp_native_shadow_vertex_count(live.geometry),
            gp_native_shadow_index_count(live.geometry),
            min_x,min_y,max_x,max_y,
            c.view.width,c.view.height,c.view.origin_x,c.view.origin_y,
            c.view.near_depth,c.view.far_depth);
    }
    /* A successful empty/zero-opacity replacement also owns the original.
     * Failure still falls back, but transparent shadows must not reveal it. */
    if(!gp_native_shadow_index_count(live.geometry))live.omitted++;
    live.scoped=1;live.matched++;
}
void gp_native_shadow_live_draw_begin(uint32_t record){
    /* This existing bracket owns every resolved shape, even with shadows off.
     * Match archive ownership, never a guessed resource handle or RGB value. */
    uint32_t bloom_payload=0,bloom_capacity=0,bloom_padding=0,bloom_location=0;
    if(!record||!word(record+0x14,&bloom_payload)||bloom_payload<=40||
       !word(bloom_payload-24,&bloom_capacity)||!word(bloom_payload-20,&bloom_padding)||
       bloom_padding>bloom_capacity||!word(bloom_payload-12,&bloom_location))bloom_location=0;
    gp_native_material_shape_begin(bloom_location,bloom_location?bloom_capacity-bloom_padding:0,bloom_payload);
    gp_weapon_fx_shape_begin(record); /* docs/WEAPON-EFFECTS.md */
    /* The surface marks (docs/WEAPON-EFFECTS.md#marks) take the city's cells
     * and buildings, not what moves: a model owned by an actor of its own
     * class (a craft, a vehicle, the player). The city's buildings are owned
     * by the plain world object class 4FF554, or by nothing. */
    if(record&&gp_surface_marks_collecting()){
        uint32_t model,owner,type;
        if(word(record+0x1c,&model)&&model&&(owner=gp_native_shadow_caster_owner(read_bytes,model))&&owner!=model&&
           word(owner,&type)&&type!=0x4ff554)gp_native_material_shape_moving();
    }
    if(live.draw_depth==UINT32_MAX)abort();
    if(live.draw_depth++)return;
    live.draw_suppressed=live.draw_faded=0;
    live.receiver_owner=0;
    if(live.enabled&&live.frame_open&&enhanced()&&!live.world_complete&&record){
        uint32_t payload,model,transform,owner,capacity,padding,location,face=UINT32_MAX;
        int32_t origin[3];int16_t basis[9];uint16_t scale,flags;
        if(word(record+0x14,&payload)&&payload>40&&
           word(record+0x18,&transform)&&transform&&word(record+0x1c,&model)&&model&&
           word(payload-24,&capacity)&&word(payload-20,&padding)&&padding<=capacity&&
           word(payload-12,&location)){
            live.receiver_owner=gp_native_shadow_caster_owner(read_bytes,model);
            const gp_vehicle_source *source=gp_vehicle_source_find(location,capacity-padding);
            if(source){
                if((owner=live.receiver_owner)&&owner!=live.player&&
                   read_bytes(transform, basis,sizeof basis)&&
                   read_bytes(transform+0x16,origin,sizeof origin)&&
                   read_bytes(transform+0x4a,&scale,sizeof scale)&&
                   read_bytes(record+2,&flags,sizeof flags)&&
                   (!(flags&0x8000)||word(record+0x24,&face))&&
                   (source=gp_native_shadow_caster_shape(read_bytes,source,face,transform,basis,scale,origin))&&
                   caster_allowed(model,source)){
                    vehicle_camera();
                    if(gp_vehicle_shadows_add(live.vehicles,model,source,origin,basis,scale))
                        trace_fragment("draw",model,source,origin);
                    gp_vehicle_shadows_owner(live.vehicles,model,owner);
                }
            }
        }
    }
    if(!live.enabled||!live.frame_open||live.world_complete||
       (!live.scoped&&!live.pending_ready))return;
    uint32_t gate,player,shadow,model,slot,payload,draw_payload,draw_model,transform;
    uint32_t expected_slot=live.scoped?live.projected_slot:live.pending_slot;
    uint32_t expected_transform=live.scoped?live.projected_transform:live.pending_transform;
    /* 48F944/954/964 retain slot, transform and model in the queued record.
     * 48FB99 resolves its slot to a payload before 487988. Match all identities
     * at consumption, keeping unrelated models using the same SHP visible. */
    if(!word(0x5324ac,&gate)||gate!=1||!word(0x531314,&player)||player!=live.player||
       !word(0x531304,&shadow)||shadow!=live.shadow||
       !word(shadow+0x30,&model)||model!=live.model||
       !word(model+0x28,&slot)||slot!=expected_slot||
       !word(slot,&payload)||!payload||(payload&3)||
       !word(record+0x14,&draw_payload)||draw_payload!=payload||
       !word(record+0x18,&transform)||transform!=expected_transform||
       !word(record+0x1c,&draw_model)||draw_model!=model)return;
    if(live.setting==1&&!live.muted){
        double fade=player_fade(live.scoped?&live.projected_camera:&live.pending_camera)*live.opacity/255.;
        if(fade>0){
            if(fade<1){gp_render_draw_opacity((float)fade);live.draw_faded=1;}
            return;
        }
    }
    live.draw_suppressed=1;live.original_draws++;gp_render_suppress_draws(1);
}
void gp_native_shadow_live_draw_end(void){
    gp_weapon_fx_shape_end();
    gp_native_material_shape_end();
    if(!live.draw_depth||--live.draw_depth)return;
    live.receiver_owner=0;
    if(live.draw_faded){gp_render_draw_opacity(1);live.draw_faded=0;}
    if(live.draw_suppressed){
        live.original_packets+=gp_render_suppressed_draws();
        gp_render_suppress_draws(0);live.draw_suppressed=0;
    }
}
static void trace_depth(void){
    if(!live.trace||live.submitted>=3)return;
    memset(live.trace_valid,0,sizeof live.trace_valid);
    const gp_render_vertex *v=gp_native_shadow_vertices(live.pending);
    const uint32_t *indices=gp_native_shadow_indices(live.pending);
    size_t count=gp_native_shadow_index_count(live.pending);
    const gp_native_shadow_camera *c=&live.pending_camera;
    if(!v||!indices)return;
    fprintf(stderr,"[native-shadow-camera] position=%d,%d,%d matrix=%d,%d,%d,%d,%d,%d,%d,%d,%d focal=%d,%d\n",
        c->position[0],c->position[1],c->position[2],c->matrix[0],c->matrix[1],c->matrix[2],c->matrix[3],c->matrix[4],c->matrix[5],c->matrix[6],c->matrix[7],c->matrix[8],c->focal_x,c->focal_y);

    float area[3]={0},x[3]={0},y[3]={0},z[3]={0};
    for(size_t i=0;i+2<count;i+=3){
        const gp_render_vertex *a=&v[indices[i]],*b=&v[indices[i+1]],
                               *d=&v[indices[i+2]];
        float cx=(a->x+b->x+d->x)/3.f,cy=(a->y+b->y+d->y)/3.f;
        if(cx<0||cy<0||cx>=c->view.width||cy>=c->view.height)continue;
        float twice=fabsf((b->x-a->x)*(d->y-a->y)-(b->y-a->y)*(d->x-a->x));
        if(twice<4.f)continue;
        unsigned band=(unsigned)(3.f*cy/c->view.height);
        if(band>2)band=2;
        if(twice>area[band]){area[band]=twice;x[band]=cx;y[band]=cy;
            z[band]=(a->depth+b->depth+d->depth)/3.f;}
    }
    for(unsigned band=0;band<3;band++)if(area[band]){
        live.trace_x[band]=x[band];live.trace_y[band]=y[band];
        live.trace_valid[band]=gp_render_debug_color_at(x[band],y[band],
            live.trace_before[band]);
        float scene;
        if(gp_render_debug_depth_at(x[band],y[band],&scene))
            fprintf(stderr,"[native-shadow-depth] match=%llu band=%u xy=%.1f,%.1f shadow=%.8f scene=%.8f pass=%d area=%.1f\n",
                (unsigned long long)live.matched,band,x[band],y[band],z[band],scene,
                z[band]<=scene,area[band]);
        else fprintf(stderr,"[native-shadow-depth] match=%llu band=%u sample unavailable\n",
            (unsigned long long)live.matched,band);
    }
}
static void trace_colour_after(void){
    if(!live.trace||live.submitted>=3)return;
    for(unsigned band=0;band<3;band++)if(live.trace_valid[band]){
        uint8_t after[4];
        if(gp_render_debug_color_at(live.trace_x[band],live.trace_y[band],after)){
            memcpy(live.trace_after[band],after,4);
            live.trace_after_valid[band]=1;
            fprintf(stderr,"[native-shadow-colour] match=%llu band=%u xy=%.1f,%.1f before=%u,%u,%u after=%u,%u,%u changed=%d\n",
                (unsigned long long)live.matched,band,
                live.trace_x[band],live.trace_y[band],
                live.trace_before[band][0],live.trace_before[band][1],live.trace_before[band][2],
                after[0],after[1],after[2],
                memcmp(after,live.trace_before[band],3)!=0);
        }
    }
}
void gp_native_shadow_live_queue_end(void){
    if(!live.queue_depth)return;
    if(--live.queue_depth)return;
    if(!live.scoped)return;
    live.scoped=0;
    /* C060 supplies its own geometry at this exact record. The OEM placeholder
     * can emit no packet; that is diagnostic, not a visibility decision for
     * the larger receiver mesh. The original queue still runs in full. */
    if(!live.gpu&&enhanced()&&player_opacity(&live.projected_camera)&&!gp_native_shadow_geometry_copy(live.pending,live.geometry)){
        fprintf(stderr,"[native-shadow] Bounded C060 snapshot failed\n");
        abort();
    }
    live.pending_camera=live.projected_camera;
    live.pending_slot=live.projected_slot;
    live.pending_transform=live.projected_transform;
    live.pending_ready=1;live.staged++;
}

/* Cockpit shadows (docs/SHADOWS.md#cockpit-shadows). The integration brackets
 * the original cockpit draw (call 450400 at 458A85), after the world is
 * complete and before the HUD. At Medium and above, every opaque cockpit
 * triangle drawn in between is captured; finish() shades the parts under a
 * caster and draws them. A failure disables the cockpit pass for the session
 * and leaves the world shadows as they are. GP_COCKPIT_SHADOWS=0 is a
 * diagnostic opt-out. */
static void capture_cockpit(uint32_t texture,int cutout,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni){
    if(live.cockpit_active)gp_cockpit_shadows_capture(live.cockpit,texture,cutout,
        texture&&gp_render_texture_has_cockpit_lit(texture),v,n,idx,ni);
}
void gp_native_shadow_live_cockpit_begin(void){
    live.cockpit_active=0;
    if(!live.cockpit||live.cockpit_failed||live.cockpit_off||!live.frame_open||!enhanced()||live.setting<3||
       !live.world_complete||!live.vehicle_camera_ready)return;
    if(!gp_render_cockpit_shadows_available())return;
    /* Most frames have no caster near enough: skip capturing the cockpit. */
    gp_native_shadow_camera c;
    if(isfinite(live.cockpit_reach)&&(!camera(&c)||
       !gp_vehicle_shadows_cockpit_near(live.vehicles,live.opacity,live.player,c.position,live.cockpit_reach)))return;
    gp_cockpit_shadows_begin(live.cockpit);live.cockpit_active=1;
}
void gp_native_shadow_live_cockpit_finish(void){
    if(!live.cockpit_active)return;
    live.cockpit_active=0;
    gp_render_part_span span=gp_render_part_open();
    gp_native_shadow_camera c;gp_render_info info;
    if(camera(&c)&&gp_render_get_info(&info)&&info.logical_width>0&&info.logical_height>0){
        size_t n=gp_vehicle_shadows_cockpit_casters(live.vehicles,live.opacity,live.player,live.cockpit_casters,live.cockpit_capacity);
        if(n>live.cockpit_capacity){
            gp_cockpit_caster *p=realloc(live.cockpit_casters,n*sizeof *p);
            if(p){live.cockpit_casters=p;live.cockpit_capacity=n;n=gp_vehicle_shadows_cockpit_casters(live.vehicles,live.opacity,live.player,p,n);}
            else n=0,live.cockpit_failed=1,fprintf(stderr,"[native-shadow] cockpit shadows: allocation failed; cockpit shadows disabled for this session, world shadows unchanged\n");
        }
        gp_cockpit_shadow_stats stats;const char *error=NULL;
        if(n&&!gp_cockpit_shadows_finish(live.cockpit,&c,(double)info.width/info.logical_width,(double)info.height/info.logical_height,
            live.cockpit_scale,live.cockpit_casters,n,gp_vehicle_shadows_cockpit_blockers,live.vehicles,gp_render_cockpit_shadows,&stats,&error)){
            live.cockpit_failed=1;
            fprintf(stderr,"[native-shadow] cockpit shadows: %s%s%s; cockpit shadows disabled for this session, world shadows unchanged\n",
                error?error:"failed",error&&!strcmp(error,"cockpit shadow draw failed")?": ":"",
                error&&!strcmp(error,"cockpit shadow draw failed")?gp_render_error():"");
        }else if(n&&stats.faces&&isfinite(live.cockpit_reach)){
            /* The reach test assumes the cockpit stays within GP_COCKPIT_REACH. */
            double far=0;
            for(unsigned a=0;a<3;a++)far+=fmax((double)stats.box[a]*stats.box[a],(double)stats.box[a+3]*stats.box[a+3]);
            far=sqrt(far)/live.cockpit_scale;
            if(!(far<=live.cockpit_reach)){
                fprintf(stderr,"[native-shadow] cockpit reaches %.0f world units from the eye, beyond %.0f; capturing it every frame for this session\n",
                    far,live.cockpit_reach);
                live.cockpit_reach=INFINITY;
            }
        }
        if(!live.cockpit_failed&&n&&live.trace&&(live.cockpit_frames<4||live.cockpit_frames%120==0))
            fprintf(stderr,"[cockpit-shadows] frame=%llu casters=%zu near=%u faces=%u shades=%u pieces=%u runs=%u draws=%u"
                " box=%.1f,%.1f,%.1f..%.1f,%.1f,%.1f\n",
                (unsigned long long)live.cockpit_frames,n,stats.casters,stats.faces,stats.shades,stats.pieces,stats.runs,stats.draws,
                stats.box[0],stats.box[1],stats.box[2],stats.box[3],stats.box[4],stats.box[5]);
        live.cockpit_frames++;
    }
    gp_render_part_close(GP_PART_SHADOWS,span);
}
