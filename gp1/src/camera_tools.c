/* Native C042/C043/C047 tools. Original camera submission, projection rebuild
 * and cockpit selection remain AOT compiled OEM calls. No DLL/byte patches. */
#include "demo_film.h"
#include "win32hle.h"
#include "camera_tools.h"
#include "camera_tools_state.h"
#include <string.h>
#include <stdio.h>
static struct gp_camera_state camera={.speed=30000,.sensitivity=100,.hud_visible=1};
static uint32_t render_copy;
static unsigned clock_held;
static unsigned playback,saved_hud,look_ready,view_down,view_generation,view_seen;
static GPCameraPose look;
/* The OEM clock supports nested pause owners. Hold exactly one reference so
 * Escape can add/remove its own pause without unfreezing the scene. Camera
 * motion continues to use the independent host monotonic clock. */
static void sync_time(void) {
    unsigned desired=camera.timestopped&&!playback;
    if(clock_held==desired)return;
    hle_call_guest(desired?0x4824f0:0x482514,0,NULL);
    clock_held=desired;
    fprintf(stderr,"[camera] time-stop %s (clock owners %u)\n",clock_held?"on":"off",MEM32(0x525120));
}

static int ordinary(void) {
    if(playback)return !!MEM32(0x531314);
    uint32_t mode=MEM32(0x5324ac);
    return (mode&1)&&!(mode&0x3fe0)&&!MEM32(0x53256c)&&!MEM32(0x509e64);
}
static void copies(void) {
    if(render_copy)return;
    void *p=hle_alloc(44);if(!p)hle_fatal("Cannot allocate native camera render state");
    render_copy=hle_va(p); /* position12,matrix18,padding2,velocity12 */
}
void gp_camera_tools_configure(int enabled,unsigned speed,unsigned sensitivity,int invert,int hud_visible,int fov) {
    gp_camera_tools_playback(0);
    gp_camera_state_configure(&camera,enabled,speed,sensitivity,invert,hud_visible,fov);
    sync_time();
    if(enabled)copies();
}
void gp_camera_tools_menu(void) {gp_camera_state_suspend(&camera);look_ready=0;view_down=1;}
void gp_camera_tools_end(void) {
    gp_camera_state_end(&camera);memset(&look,0,sizeof look);look_ready=view_seen=0;sync_time();
}
void gp_camera_tools_playback(int enabled) {
    if(playback==!!enabled)return;
    gp_camera_tools_end();
    if(enabled){saved_hud=camera.hud_visible;camera.hud_visible=0;playback=1;}
    else {playback=0;camera.hud_visible=saved_hud;}
    sync_time();
}
void gp_camera_tools_playback_paused(int paused) {
    if(!playback)return;
    camera.timestopped=!!paused;sync_time();
}
int gp_camera_tools_active(void) {return camera.active;}
int gp_camera_tools_timestopped(void) {return camera.timestopped;}
int gp_camera_tools_hud_visible(void) {return camera.hud_visible;}
int gp_camera_tools_hide_hud(void) {
    return !camera.hud_visible&&ordinary()&&!MEM32(0x532494);
}
int gp_camera_tools_hide_cockpit(void) {
    return camera.active||(playback&&(!camera.hud_visible||look.yaw||look.pitch));
}
static void select_view(unsigned view) {
    uint32_t saved=g_eax;g_eax=view;hle_call_guest(0x43ea78,0,NULL);g_eax=saved;
    hle_call_guest(0x43ea44,0,NULL);
    /* Match the OEM view-change branch at 4662CB..466349. This selects the
     * aircraft's render model only; position, orientation and physics stay
     * exclusively under the recorded simulation's control. */
    uint32_t player=MEM32(0x531314),model=player?MEM32(player+0x30):0;
    unsigned gate=MEM32(0x5324ac);
    if(model)MEM32(model+0x28)=view==2?0x5142c4:
        (gate&8)?(MEM32(player+0x21b)==2?0x5177e0:0x514c20):
        (gate&4)?0x5144b0:(gate&0x4000)?0x518024:0x514160;
}
void gp_camera_tools_film_lens(unsigned mm) {
    static unsigned saved;
    if(mm && !saved){
        saved=MEM32(0x541d28);
        MEM32(0x531240)=0;
        select_view(1);
    }
    if(!saved)return;
    unsigned focal=mm?(mm*MEM32(0x531938)+18)/36:saved;
    if(MEM32(0x541d28)!=focal){
        MEM32(0x541d28)=focal;
        hle_call_guest(0x458e10,0,NULL);
    }
    if(!mm)saved=0;
}
static void cycle_view(void) {
    camera.active=0;camera.mouse_ready=camera.clock_ready=0;
    memset(&look,0,sizeof look);look_ready=0;
    unsigned view=MEM32(0x531184);
    if(view==2&&MEM32(0x531240)){MEM32(0x531240)=0;return;}
    view=(view+1)%8;if(view==3)view=4;else if(view>5)view=1;
    MEM32(0x531240)=view==2;select_view(view);
}
int gp_camera_tools_input(uint32_t *mask,const uint8_t keys[256],const struct gp_input_sample *sample,int focused,unsigned generation) {
    struct gp_camera_context c={hle_ticks_ms(),ordinary()&&(playback||MEM32(0x5324b8)==0xe0),
        !!MEM32(0x532494),!!focused,
        playback|| (MEM32(0x531180)&&MEM32(0x531180)==MEM32(0x531314)),!!(*mask&0x800),playback||!MEM32(0x531a1c)};
    unsigned view_key=!!(keys[0x2e]&0x80),view_edge=view_key&&!view_down;
    if(!view_seen||view_generation!=generation){view_seen=1;view_generation=generation;view_edge=0;look_ready=0;}
    view_down=view_key;
    if(playback&&view_edge&&c.ordinary&&!c.paused&&c.focused&&!c.pause_action)cycle_view();
    unsigned was_detached=camera.active;
    struct gp_camera_action a=gp_camera_state_input(&camera,keys,sample,generation,c);
    sync_time();
    if(a.return_cockpit) {
        /* hle_call_guest saves/restores every guest register, flags and x87
         * lane. Set the Watcom EAX argument explicitly and restore it too. */
        if(playback)select_view(2);
        else {
            uint32_t saved=g_eax;g_eax=2;
            hle_call_guest(0x43ea78,0,NULL);g_eax=saved;
            hle_call_guest(0x43ea44,0,NULL);
        }
        memset(&look,0,sizeof look);look_ready=0;
    }
    if(playback) {
        /* Mouse look is a local rotation of the submitted camera, never a
         * write to the player's heading/pitch or the recorded input stream. */
        if(camera.active||was_detached||!c.ordinary||c.paused||!focused||c.pause_action||
            !sample->valid||sample->generation!=generation)look_ready=0;
        else if(!look_ready)look_ready=1;
        else {
            int dx=sample->x,dy=sample->y;
            if(dx < -4096||dx>4096||dy < -4096||dy>4096)dx=dy=0;
            if(camera.invert)dy=-dy;
            gp_camera_step(&look,dx,dy,camera.sensitivity/100.0,0,0,0,0);
        }
        a.suppress=1;
    }
    if(a.fov_slot>=0&&MEM32(0x525724)==0x541d20) {
        unsigned w=MEM32(0x531938),h=MEM32(0x53193c),focal=gp_camera_focal(w,(unsigned)a.fov_slot);
        if(h>=480&&h<=8192&&focal) {
            MEM32(0x541d28)=focal;
            /* Rebuild the original projection; focal alone only changes culling. */
            hle_call_guest(0x458e10,0,NULL);camera.fov_degrees=((unsigned)a.fov_slot+1)*10;
        }
    }
    if(a.suppress) {
        *mask&=0x800u;MEM32(0x50b028)=*mask;
        MEM32(0x509e5c)=MEM32(0x50b004)=0;
        memset(hle_ptr(0x50afec),0,16);
    }
    return a.suppress;
}
struct gp_camera_view gp_camera_tools_view(uint32_t position,uint32_t matrix,uint32_t velocity) {
    struct gp_camera_view result={position,matrix,velocity};
    if((!camera.enabled&&!playback)||!position||!matrix)return result;
    int32_t p[3];int16_t m[9];memcpy(p,hle_ptr(position),sizeof p);memcpy(m,hle_ptr(matrix),sizeof m);
    const GPFilmRow *film=playback?gp_film_view():NULL;
    if(film){
        copies();
        for(int i=0;i<3;i++)p[i]=(int32_t)lround(film->pose.position[i]);
        gp_camera_matrix(&film->pose,m);
        memcpy(hle_ptr(render_copy),p,sizeof p);
        memcpy(hle_ptr(render_copy+12),m,sizeof m);
        memset(hle_ptr(render_copy+32),0,12);
        return (struct gp_camera_view){render_copy,render_copy+12,render_copy+32};
    }
    gp_camera_state_pose(&camera,p,m,hle_ticks_ms());
    if(!camera.active) {
        if(!playback||(!look.yaw&&!look.pitch))return result;
        int16_t local[9],rotated[9];gp_camera_matrix(&look,local);
        for(unsigned row=0;row<3;++row)for(unsigned col=0;col<3;++col) {
            int64_t sum=0;for(unsigned k=0;k<3;++k)sum+=(int32_t)local[row*3+k]*m[k*3+col];
            rotated[row*3+col]=(int16_t)lround((double)sum/16384.0);
        }
        memcpy(m,rotated,sizeof m);
        gp_camera_state_pose(&camera,p,m,hle_ticks_ms());
        copies();memcpy(hle_ptr(render_copy),p,sizeof p);memcpy(hle_ptr(render_copy+12),m,sizeof m);
        if(velocity)memcpy(hle_ptr(render_copy+32),hle_ptr(velocity),12);else memset(hle_ptr(render_copy+32),0,12);
        return (struct gp_camera_view){render_copy,render_copy+12,render_copy+32};
    }
    if(!MEM32(0x532494)&&!ordinary()) {
        camera.active=camera.timestopped=0;camera.release_gate=1;sync_time();gp_camera_state_suspend(&camera);return result;
    }
    copies();for(unsigned i=0;i<3;++i)p[i]=(int32_t)lround(camera.pose.position[i]);
    gp_camera_matrix(&camera.pose,m);
    memcpy(hle_ptr(render_copy),p,sizeof p);memcpy(hle_ptr(render_copy+12),m,sizeof m);
    memset(hle_ptr(render_copy+32),0,12);
    result=(struct gp_camera_view){render_copy,render_copy+12,render_copy+32};return result;
}
void gp_camera_tools_status(struct gp_camera_tools_status *out) {
    *out=(struct gp_camera_tools_status){(int)camera.active,(int)camera.hud_visible,(int)camera.release_gate,
        camera.speed,camera.fov_degrees,{camera.pose.position[0],camera.pose.position[1],camera.pose.position[2]},camera.pose.yaw,camera.pose.pitch,(int)camera.timestopped};
}
