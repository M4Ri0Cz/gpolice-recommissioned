#include "shadows/native_shadow_live.h"
#include "shadows/native_shadow_mesh.h"
#include "shadows/native_shadow_collision.h"
#include "shadows/native_shadow_project.h"
#include "shadows/native_shadow_surfaces.h"
#include "shadows/native_shadow_casters.h"
#include "shadows/cockpit_shadows.h"
#include "engine_geometry.h"
#include "win32hle.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t g_eax=1,g_ebx=2,g_ecx=3,g_edx=4,g_esi=5,g_edi=6,g_ebp=7,g_esp=8;
uint32_t hle_ticks_ms(void){return 100;}
static unsigned char guest[0x600000];
static float draw_opacity=1;
static int suppressed,packet_count,submit_count,refresh_count,mesh_count,project_count;
static size_t project_indices=3;
static int mesh_success=1,gpu_enabled,gpu_calls,engine_active=1,animation_refreshes;
static void (*world_observer)(const gp_render_vertex *,size_t,const uint32_t *,size_t);
static size_t received_faces;
static double received_area;
static void put32(uint32_t a,uint32_t v){assert(a+4<=sizeof guest);memcpy(guest+a,&v,4);}
int hle_vm_read(uint32_t a,void *out,size_t n){if(a+n>sizeof guest)return 0;memcpy(out,guest+a,n);return 1;}
/* The shadow source reads through the owner path (Rewrite 1, 9 December 2026). */
int hle_vm_read_owned(uint32_t address,void *out,size_t size){return hle_vm_read(address,out,size);}
uint32_t hle_call_guest(uint32_t address,int nargs,const uint32_t *args){
    if(address==0x47a59c){
        assert(nargs==0&&args==NULL&&g_eax==0x10000&&g_edx==77);
        const int32_t current[3]={0,1000,-20000};
        memcpy(guest+g_eax+0x54,current,sizeof current);animation_refreshes++;
        g_eax=g_ebx=g_ecx=g_edx=g_esi=g_edi=g_ebp=g_esp=0;
        return 0;
    }
    assert(nargs==0&&args==NULL&&g_eax==0x3000);
    assert(address==(refresh_count?0x479c34u:0x479b68u));
    if(refresh_count)assert(g_edx==42);
    refresh_count++;return 0;
}
gp_native_shadow_mesh *gp_native_shadow_mesh_create(void){return malloc(1);}
void gp_native_shadow_mesh_destroy(gp_native_shadow_mesh *p){free(p);}
size_t gp_native_shadow_mesh_count(const gp_native_shadow_mesh *p){return p?1:0;}
const GPShadowReceiverStats *gp_native_shadow_mesh_stats(const gp_native_shadow_mesh *p){
    static GPShadowReceiverStats stats={.probes=10};assert(p);return &stats;
}
gp_native_shadow_geometry *gp_native_shadow_geometry_create(void){return malloc(1);}
void gp_native_shadow_geometry_destroy(gp_native_shadow_geometry *p){free(p);}
int gp_native_shadow_geometry_copy(gp_native_shadow_geometry *dst,const gp_native_shadow_geometry *src){
    assert(dst&&src);return 1;
}
int gp_native_shadow_mesh_prepare(gp_native_shadow_mesh *mesh,unsigned craft,
    const int32_t origin[3],const int16_t basis[9],gp_native_shadow_query query,
    void *ctx,unsigned opacity){
    assert(mesh&&craft==GP_NATIVE_SHADOW_HAVOC&&origin[0]==100&&
           basis[0]==16384&&query==gp_native_shadow_collision_query&&
           *(uint32_t *)ctx==3&&opacity==210);
    mesh_count++;return mesh_success;
}
int gp_native_shadow_collision_query(void *ctx,const int32_t o[3],uint32_t d,
    GPShadowReceiverHit *hit){(void)ctx;(void)o;(void)d;(void)hit;return 0;}
int gp_native_engine_active(void){return engine_active;}
int gp_native_engine_phase(gp_render_phase *out){*out=GP_RENDER_GAME;return 1;}
int gp_native_engine_view(gp_engine_view *out){*out=(gp_engine_view){.width=640,.height=480,.near_depth=1,.far_depth=100000};return 1;}
int gp_native_shadow_project_mesh(gp_native_shadow_geometry *geometry,
    const gp_native_shadow_mesh *mesh,const gp_native_shadow_camera *camera){
    assert(geometry&&mesh&&camera->position[2]==-20000&&
           camera->focal_x==320&&camera->view.origin_x==320);
    project_count++;return 1;
}
size_t gp_native_shadow_index_count(const gp_native_shadow_geometry *geometry){assert(geometry);return project_indices;}
size_t gp_native_shadow_vertex_count(const gp_native_shadow_geometry *geometry){assert(geometry);return 3;}
const gp_render_vertex *gp_native_shadow_vertices(const gp_native_shadow_geometry *geometry){
    static const gp_render_vertex vertices[3]={{.x=10,.y=20},{.x=20,.y=20},{.x=10,.y=30}};
    assert(geometry);return vertices;
}
const uint32_t *gp_native_shadow_indices(const gp_native_shadow_geometry *geometry){
    static const uint32_t indices[3]={0,1,2};assert(geometry);return indices;
}
int gp_render_debug_depth_at(float x,float y,float *depth){
    (void)x;(void)y;assert(depth);*depth=.5f;return 1;
}
int gp_render_debug_color_at(float x,float y,uint8_t rgba[4]){
    (void)x;(void)y;assert(rgba);memset(rgba,0,4);return 1;
}
int gp_render_debug_color_region(int x0,int y0,int x1,int y1,
    uint8_t **rgba,size_t *pixels){
    (void)x0;(void)y0;(void)x1;(void)y1;(void)rgba;(void)pixels;return 0;
}
int gp_native_shadow_submit(const gp_native_shadow_geometry *geometry){assert(geometry);submit_count++;return 1;}
void gp_render_suppress_draws(int enabled){suppressed=enabled;if(enabled)packet_count=0;}
void gp_render_draw_opacity(float opacity){draw_opacity=opacity;}
unsigned gp_render_suppressed_draws(void){return (unsigned)packet_count;}
const char *gp_render_error(void){return "mock";}
int main(void){
    put32(0x53dff4,100000);
    put32(0x5324ac,1);put32(0x531314,0x1000);put32(0x531304,0x2000);
    put32(0x1000+0x2c,0x3000);put32(0x1000+0x38,0x5000);
    put32(0x5000+0x28,3);put32(0x2000+0x30,0x4000);
    put32(0x4000+0x28,0x5142c8);
    int16_t basis[9]={16384,0,0,0,16384,0,0,0,16384};
    int32_t origin[3]={100,2000,0},camera[3]={0,1000,-20000};
    memcpy(guest+0x3000+0x36,basis,sizeof basis);
    memcpy(guest+0x3000+0x68,origin,sizeof origin);
    put32(0x541d60,0x7000);memcpy(guest+0x7000+0x16,camera,sizeof camera);
    memcpy(guest+0x53dea4,basis,sizeof basis);
    int16_t focal=320;memcpy(guest+0x53e05c,&focal,2);focal=240;memcpy(guest+0x53e05e,&focal,2);
    put32(0x588afc,640);put32(0x588b00,480);put32(0x5429d0,320);put32(0x5429d4,240);
    put32(0x6000+10,0x4000);put32(0x6000+2,0x5142c8);
    put32(0x6000+6,0x4100);
    put32(0x5142c8,0x9000);
    put32(0x8000+0x14,0x9000);put32(0x8000+0x18,0x4100);
    put32(0x8000+0x1c,0x4000);
    assert(gp_native_shadow_live_configure(5,100,210));
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_update(42);assert(refresh_count==2&&mesh_count==0);
    assert(g_eax==1&&g_ebx==2&&g_ecx==3&&g_edx==4&&g_esi==5&&g_edi==6&&g_ebp==7&&g_esp==8);
    /* The queue itself emits nothing. A direct draw inside it is suppressed. */
    gp_native_shadow_live_queue_begin(0x6000);assert(!suppressed&&mesh_count==1);
    gp_native_shadow_live_draw_begin(0x8000);assert(suppressed);
    gp_native_shadow_live_draw_begin(0x8000);gp_native_shadow_live_draw_end();
    assert(suppressed);packet_count=2;gp_native_shadow_live_draw_end();assert(!suppressed);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_queue_end();assert(!suppressed&&submit_count==0);
    /* Regression: the old flat shadow is consumed AFTER enqueue returns. */
    gp_native_shadow_live_draw_begin(0x8000);assert(suppressed);
    packet_count=3;gp_native_shadow_live_draw_end();assert(!suppressed);
    /* Shared SHP does not make a different model/transform a player shadow. */
    const uint32_t fields[]={0x8000+0x14,0x8000+0x18,0x8000+0x1c,0x531314,0x531304,0x4000+0x28};
    for(unsigned i=0;i<sizeof fields/sizeof fields[0];i++){
        uint32_t old;memcpy(&old,guest+fields[i],4);put32(fields[i],old+4);
        gp_native_shadow_live_draw_begin(0x8000);assert(!suppressed);
        gp_native_shadow_live_draw_end();put32(fields[i],old);
    }
    gp_native_shadow_live_world_complete();assert(submit_count==1&&!suppressed);
    gp_native_shadow_live_world_complete();assert(submit_count==1);
    gp_native_shadow_live_draw_begin(0x8000);assert(!suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_frame_end();
    /* No snapshot from the previous frame may hide a new original draw. */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_draw_begin(0x8000);assert(!suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_frame_end();assert(submit_count==1);
    /* Empty successful geometry (including opacity0) replaces the original. */
    gp_native_shadow_live_frame_begin(1);project_indices=0;
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();assert(submit_count==2);
    gp_native_shadow_live_frame_end();project_indices=3;
    /* Mission identity changes discard the deferred replacement. */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    put32(0x531304,0x2001);gp_native_shadow_live_world_complete();assert(submit_count==2);
    gp_native_shadow_live_frame_end();put32(0x531304,0x2000);
    gp_native_shadow_live_frame_begin(0);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(!suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_frame_end();
    /* F4 off must hide BOTH paths without preparing a replacement. Held
     * keys, focus changes, menus and changed input generations cannot repeat. */
    gp_native_shadow_debug_input(0,1,1);
    gp_native_shadow_debug_input(1,1,1); /* off */
    gp_native_shadow_debug_input(1,1,1); /* held */
    int prior_mesh=mesh_count;
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==2&&mesh_count==prior_mesh);
    gp_native_shadow_debug_input(0,0,1);
    gp_native_shadow_debug_input(1,1,1); /* focus regained while held */
    gp_native_shadow_debug_input(1,1,2); /* generation changed while held */
    gp_native_shadow_debug_input(0,1,2);
    gp_native_shadow_debug_suspend();
    gp_native_shadow_debug_input(1,1,2); /* menu return while held */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==2&&mesh_count==prior_mesh);
    gp_native_shadow_debug_input(0,1,2);
    gp_native_shadow_debug_input(1,1,2); /* on */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==3&&mesh_count==prior_mesh+1);
    /* Failed build preserves the original, as does disabling the option. */
    gp_native_shadow_live_frame_begin(1);mesh_success=0;refresh_count=0;
    gp_native_shadow_live_update(42);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(!suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();assert(submit_count==3);gp_native_shadow_live_frame_end();
    assert(gp_native_shadow_live_configure(1,100,210));refresh_count=0;
    gp_native_shadow_live_frame_begin(1);gp_native_shadow_live_update(42);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(!suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    /* Return to enhanced mode after the vanilla comparison. */
    assert(gp_native_shadow_live_configure(0,100,210));
    gp_native_shadow_debug_input(0,1,3);gp_native_shadow_debug_input(1,1,3);
    mesh_success=1;refresh_count=0;
    gp_native_shadow_live_frame_begin(1);gp_native_shadow_live_update(42);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==4);
    /* NPCs use resolved archive identity, independent of aliased slots and
     * allegiance. The same aircraft source owned by the player is excluded. */
    const uint32_t npc_record=0xa000,npc_model=0xb000,npc_transform=0xc000,npc_payload=0xd000;
    put32(npc_record+0x14,npc_payload);put32(npc_record+0x18,npc_transform);
    put32(npc_record+0x1c,npc_model);put32(npc_model+0x0c,0x9999);
    put32(npc_payload-24,0xdac);put32(npc_payload-20,6);
    put32(npc_payload-12,0x1649a289); /* civilian tax4, copied mission archive */
    memcpy(guest+npc_transform,basis,sizeof basis);
    memcpy(guest+npc_transform+0x16,origin,sizeof origin);
    uint16_t scale=256;memcpy(guest+npc_transform+0x4a,&scale,2);
    int before=submit_count;
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_draw_begin(npc_record);assert(!suppressed);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_draw_begin(npc_record);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==before+1); /* duplicate record, one shadow */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==before+1); /* no ghost next frame */
    put32(npc_payload-24,0x2eb8);put32(npc_payload-12,0x161374c9); /* Havoc body */
    put32(npc_model+0x0c,0x1000); /* existing enhanced player owns it */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_draw_begin(npc_record);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==before+1);
    put32(npc_model+0x0c,0x9999); /* another aircraft of exactly the same type */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_draw_begin(npc_record);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==before+2);
    /* Small catalogued hulls used to be dropped by the scene collector. */
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_draw_begin(npc_record);assert(world_observer);
    const gp_render_vertex face[]={
        {.x=319,.y=241,.reciprocal_w=.0008f},{.x=321,.y=241,.reciprocal_w=.0008f},
        {.x=321,.y=242,.reciprocal_w=.0009f},{.x=319,.y=242,.reciprocal_w=.0009f}};
    const uint32_t idx[]={0,1,2,0,2,3};world_observer(face,4,idx,6);
    gp_native_shadow_live_draw_end();gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(received_faces==2);before++;
    gp_native_shadow_debug_input(0,1,3);gp_native_shadow_debug_input(1,1,3);
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_draw_begin(npc_record);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==before+2); /* F4 suppresses NPC preparation/submission */
    gp_native_shadow_live_detach();assert(!suppressed);
    /* Resolved debris has its own selector at +24 under flag 8000. Check
     * original polygon area, not merely successful shadow submission. */
    assert(gp_native_shadow_live_configure(5,100,210));
    const gp_vehicle_source *hull=gp_vehicle_source_find(0x161374c9,0x2eb2);assert(hull);
    unsigned checked=0;put32(npc_record+2,0x8000);
    for(unsigned f=0;f<hull->nf&&checked<3;f++){
        const gp_vehicle_source *piece=hull->faces+f;double area=0;
        for(unsigned j=0;j<piece->nv;j++){
            const double *a=piece->vertices[j],*b=piece->vertices[(j+1)%piece->nv];
            area+=a[0]*b[2]-a[2]*b[0];
        }
        area=fabs(area)*.5;if(area<1)continue;
        put32(npc_record+0x24,f);int previous=submit_count;
        gp_native_shadow_live_frame_begin(1);
        gp_native_shadow_live_draw_begin(npc_record);gp_native_shadow_live_draw_end();
        gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
        assert(submit_count==previous+1&&fabs(received_area-area)<.01);checked++;
    }
    assert(checked==3);int previous=submit_count;
    put32(npc_record+0x24,hull->nf);
    gp_native_shadow_live_frame_begin(1);
    gp_native_shadow_live_draw_begin(npc_record);gp_native_shadow_live_draw_end();
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(submit_count==previous); /* No whole-hull fallback or stale fragment. */
    put32(npc_record+2,0);gp_native_shadow_live_detach();
    gpu_enabled=1;assert(gp_native_shadow_live_configure(5,100,210));
    int prior_projection=project_count;prior_mesh=mesh_count;refresh_count=0;
    gp_native_shadow_live_frame_begin(1);gp_native_shadow_live_update(42);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(suppressed);gp_native_shadow_live_draw_end();
    gp_render_vertex below[4];memcpy(below,face,sizeof below);
    for(unsigned i=0;i<4;i++)below[i].y+=15;
    assert(world_observer);world_observer(below,4,idx,6);
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    assert(gpu_calls==1&&project_count==prior_projection&&mesh_count==prior_mesh);
    gp_native_shadow_live_detach();gpu_enabled=0;
    /* All six modes: identical asset on ambient traffic vs mission vehicle,
     * plus actual polygon debris. No source-name classification. */
    for(unsigned mode=0;mode<=5;mode++)for(unsigned civilian=0;civilian<2;civilian++)for(unsigned debris=0;debris<2;debris++){
        assert(gp_native_shadow_live_configure(mode,100,210));
        put32(0x9999,civilian?0x50066c:0x5005f4);
        put32(npc_record+2,debris?0x8000:0);put32(npc_record+0x24,0);
        before=submit_count;
        gp_native_shadow_live_frame_begin(1);
        gp_native_shadow_live_draw_begin(npc_record);gp_native_shadow_live_draw_end();
        gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
        int expected=mode>=3&&(!civilian||mode>=4)&&(!debris||mode==5);
        assert(submit_count==before+expected);
    }
    put32(npc_record+2,0);
    /* Player projection suppression differs between true off and vanilla;
     * both queued and delayed consumption must retain that decision. */
    for(unsigned mode=0;mode<=5;mode++){
        assert(gp_native_shadow_live_configure(mode,100,210));refresh_count=0;
        gp_native_shadow_live_frame_begin(1);gp_native_shadow_live_update(42);
        gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
        gp_native_shadow_live_draw_begin(0x8000);assert(suppressed==(mode!=1));gp_native_shadow_live_draw_end();
        before=submit_count;gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
        assert(submit_count==before+(mode>=2));
    }
    /* Vanilla fade is scoped to the projection, never the next draw. */
    int32_t halfway[3]={0,1000,-10750}; /* 9250 / 10000 = midpoint of 15% fade */
    memcpy(guest+0x3000+0x68,halfway,sizeof halfway);put32(0x53dff4,20000);
    assert(gp_native_shadow_live_configure(1,50,210));refresh_count=0;
    gp_native_shadow_live_frame_begin(1);gp_native_shadow_live_update(42);
    gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
    gp_native_shadow_live_draw_begin(0x8000);assert(!suppressed&&fabs(draw_opacity-.5*210/255)<.001);
    gp_native_shadow_live_draw_end();assert(draw_opacity==1);
    gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    memcpy(guest+0x3000+0x68,origin,sizeof origin);
    assert(!gp_native_shadow_live_configure(6,100,210));
    assert(!gp_native_shadow_live_configure(5,101,210));
    /* Vanilla opacity endpoints: zero hides the original, 100% restores its
     * original material; neither leaks an alpha scope into subsequent draws. */
    for(unsigned alpha=0;alpha<=255;alpha+=255){
        assert(gp_native_shadow_live_configure(1,100,alpha));refresh_count=0;
        put32(0x53dff4,100000);
        gp_native_shadow_live_frame_begin(1);gp_native_shadow_live_update(42);
        gp_native_shadow_live_queue_begin(0x6000);gp_native_shadow_live_queue_end();
        gp_native_shadow_live_draw_begin(0x8000);assert(suppressed==(alpha==0));
        assert(draw_opacity==1);gp_native_shadow_live_draw_end();
        gp_native_shadow_live_world_complete();gp_native_shadow_live_frame_end();
    }
    /* Outer animation runs outside the draw frame. An unseen catalogue model
     * in range must advance without changing its real visibility or registers. */
    assert(gp_native_shadow_live_configure(5,100,210));engine_active=0;
    put32(0x10000,0x51e22c);put32(0x10028,0x12000);put32(0x10034,0x11000);
    put32(0x10096,UINT32_MAX);put32(0x12000,0x1649a289);put32(0x509e90,77);put32(0x53dff4,100);
    put32(0x13000,0x51e244);put32(0x13018,0x10000);
    gp_native_shadow_caster_created(0x10000);
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa1);
    assert(animation_refreshes==1&&guest[0x1007d]==0&&guest[0x1307d]==0);
    assert(g_eax==1&&g_ebx==2&&g_ecx==3&&g_edx==4&&g_esi==5&&g_edi==6&&g_ebp==7&&g_esp==8);
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa1)==0xa1);
    put32(0x5324ac,0);assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa0);
    put32(0x5324ac,1);
    gp_native_shadow_debug_input(0,1,99);gp_native_shadow_debug_input(1,1,99);
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa0); /* F4 off */
    assert(animation_refreshes==1);
    gp_native_shadow_live_detach();
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa0);
    /* Eligibility policy applies before hidden pose refresh, not only draw. */
    put32(0x1000c,0x9999);put32(0x9999,0x50066c);
    int nrefresh=animation_refreshes;
    assert(gp_native_shadow_live_configure(3,100,210));
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa0&&animation_refreshes==nrefresh);
    assert(gp_native_shadow_live_configure(4,100,210));
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa1);
    put32(0x10096,0);nrefresh=animation_refreshes;
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa0&&animation_refreshes==nrefresh);
    assert(gp_native_shadow_live_configure(5,100,210));
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa1);
    put32(0x10096,UINT32_MAX);
    int32_t away[3]={0,1000,-20080};memcpy(guest+0x7000+0x16,away,sizeof away);
    assert(gp_native_shadow_live_configure(5,50,210));
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa0);
    assert(gp_native_shadow_live_configure(5,100,210));
    assert(gp_native_shadow_animation_visibility(0x1307c,0xa0)==0xa1);
    gp_native_shadow_live_detach();
    gp_native_shadow_caster_destroyed(0x10000);
    puts("Native shadow suppression, identity, fallback and pre-frame offscreen animation passed");
}

void gp_native_material_depth_layer(unsigned layer){assert(layer<=2);}

void gp_native_material_world_observer(void (*observer)(const gp_render_vertex *,size_t,const uint32_t *,size_t)){world_observer=observer;}
/* Cockpit shadows: never active in these tests (no cockpit draw is bracketed). */
void gp_native_material_cockpit_observer(void (*observer)(uint32_t,int,const gp_render_vertex *,size_t,const uint32_t *,size_t)){(void)observer;}
int gp_render_cockpit_shadows_available(void){return 0;}
int gp_render_cockpit_shadows(const gp_render_vertex *v,size_t nv,const gp_cockpit_shadow_draw *d,size_t nd,
    const gp_cockpit_shadow_run *r,size_t nr,const gp_cockpit_shadow_shade *s,size_t ns){
    (void)v;(void)nv;(void)d;(void)nd;(void)r;(void)nr;(void)s;(void)ns;return 1;}
int gp_render_texture_has_cockpit_lit(uint32_t handle){(void)handle;return 0;}
int gp_render_get_info(gp_render_info *info){memset(info,0,sizeof *info);return 0;}
double gp_native_shadow_caster_floor(unsigned craft,const int32_t origin[3],const int16_t basis[9]){(void)craft;(void)basis;return origin[1]-1256.;}
int gp_native_shadow_craft_bounds(unsigned craft,int16_t low[3],int16_t high[3]){(void)craft;(void)low;(void)high;return 0;}

int gp_native_shadow_mesh_receive_surfaces(gp_native_shadow_mesh *mesh,const struct gp_native_shadow_surfaces *surfaces,unsigned opacity){(void)mesh;(void)surfaces;(void)opacity;return 0;}

int gp_native_shadow_mesh_prepare_visible(gp_native_shadow_mesh *mesh,unsigned craft,
    const int32_t origin[3],const int16_t basis[9],const struct gp_native_shadow_surfaces *surfaces,unsigned opacity){
    (void)mesh;(void)craft;(void)origin;(void)basis;(void)surfaces;(void)opacity;return 0;
}

int gp_native_shadow_mesh_receive_shape(gp_native_shadow_mesh *mesh,
    const struct gp_native_shadow_surfaces *surfaces,const GPShadowSilhouette *shape,
    double ceiling,unsigned opacity){
    (void)mesh;(void)ceiling;(void)opacity;received_faces=gp_native_shadow_surfaces_count(surfaces);
    received_area=0;
    for(size_t i=0;i<shape->count;i++){
        double area=0;
        for(unsigned j=0;j<4;j++){
            const double *a=shape->pieces[i].p[j],*b=shape->pieces[i].p[(j+1)%4];
            area+=a[0]*b[1]-a[1]*b[0];
        }
        received_area+=fabs(area)*.5;
    }
    return 1;}

/* Exercise both dispatcher paths without requiring a GL context. */
int gp_render_shadow_stencil_available(void){return gpu_enabled;}
static int effects_pending,effects_replays;
int gp_render_world_effects_begin(void){assert(!effects_pending);effects_pending=1;return 1;}
int gp_render_world_effects_end(void){
    if(effects_pending){assert(gpu_calls>effects_replays);effects_replays++;}
    effects_pending=0;return 1;
}
/* Counts casters, not batches, so the dispatcher assertions are unchanged. */
int gp_render_shadow_stencil(const gp_native_shadow_camera *c,const gp_shadow_stencil_caster *casters,size_t n,
    const gp_shadow_stencil_receiver *r,size_t total){
    assert(effects_pending&&c&&casters&&n&&r&&total);
    for(size_t i=0;i<n;i++){
        const gp_shadow_stencil_caster *k=casters+i;const double *footprint=k->footprint;
        assert(footprint[0]<=footprint[1] && footprint[2]<=footprint[3]);
        assert(k->source&&k->scale==256&&k->ceiling<k->origin[1]&&k->count&&k->first+k->count<=total&&k->opacity==210);
        gpu_calls++;
    }
    return 1;
}

int gp_render_bloom_active(void){return 0;}
int gp_render_haze_opaque_end(void){return 1;}
int gp_render_shutter_enabled(void){return 0;}
gp_render_part_span gp_render_part_open(void){gp_render_part_span span={0,0};return span;}
void gp_render_part_close(gp_render_part part,gp_render_part_span span){(void)part;(void)span;}
void gp_render_shutter_pose(const gp_shutter_pose *pose){(void)pose;}
int gp_render_bloom_world_end(void){return 1;}

void gp_native_material_shape_begin(uint32_t location,size_t bytes,uint32_t payload){(void)location;(void)bytes;(void)payload;}
void gp_native_material_shape_end(void){}
void gp_weapon_fx_frame_begin(int game_phase){(void)game_phase;}
void gp_weapon_fx_world_complete(void){}
void gp_weapon_fx_lights_apply(void){}
int gp_weapon_fx_lights(void){return 0;}
int gp_weapon_fx_marks(void){return 0;}
int gp_surface_marks_collecting(void){return 0;}
void gp_native_material_shape_moving(void){}
void gp_weapon_fx_shape_begin(uint32_t record){(void)record;}
void gp_weapon_fx_shape_end(void){}
