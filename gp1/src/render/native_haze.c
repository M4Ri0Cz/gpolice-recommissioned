#include "native_haze.h"
#include "engine_geometry.h"
#include "../world_options.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int read_at(const gp_engine_view *v,uint32_t p,void *out,size_t n){return p&&p<=UINT32_MAX-n&&v->read(v->context,p,out,n);}
static int word(const gp_engine_view *v,uint32_t p,uint32_t *out){return read_at(v,p,out,4);}
static int radial_frame;
static int haze_mode=2; /* 0 off, 1 original colour, 2 atmospheric colour */
void gp_native_haze_configure(int mode){if(mode>=0&&mode<=2)haze_mode=mode;}
int gp_native_distance_active(void){return radial_frame&&gp_render_haze_world_pending();}
int gp_native_haze_replaced(void){return haze_mode!=1&&gp_render_haze_active();}
int gp_native_haze_keep_polygon(uint32_t list,unsigned count,uint32_t base){
    gp_engine_view v;uint32_t far,bias;uint16_t scale;
    if(!gp_render_haze_world_pending()||!gp_native_engine_view(&v)||!count||count>(base?256u:32u)||
       !list||list>UINT32_MAX-count*(base?2u:4u)||!word(&v,0x53dff8,&far)||(int32_t)far<=0||
       !word(&v,0x53dfe0,&bias)||!read_at(&v,0x53e068,&scale,2)||!scale)return 0;
    int32_t nearest=32767;
    for(unsigned i=0;i<count;i++){
        uint32_t vertex,q;
        if(base){uint16_t index;if(!read_at(&v,list+i*2,&index,2)||base>UINT32_MAX-index*32u)return 0;vertex=base+index*32u;}
        else if(!word(&v,list+i*4,&vertex))return 0;
        if(!vertex||vertex>UINT32_MAX-0x1e||!word(&v,vertex+0x1a,&q))return 0;
        int32_t z=(int16_t)(q>>16);if(z<nearest)nearest=z;
    }
    /* Match OEM SAR8, including negative depths, without overflowing its product.
     * We change rejection only. Original lighting/fade still runs with its
     * centre clamped just inside far, avoiding negative visibility arithmetic. */
    int64_t product=(int64_t)nearest*scale;
    int64_t depth=product/256-(product<0&&product%256!=0)+(int32_t)bias;
    int keep=depth<(int32_t)far;
    if(keep&&getenv("GP_HAZE_TRACE")){
        static unsigned traces;
        if(traces++<8)fprintf(stderr,"[haze-cull] retained spanning face vertices=%u nearest=%lld far=%u indexed=%d\n",count,(long long)depth,far,!!base);
    }
    return keep;
}
/* Long-range dome model (18 December 2026). Optical depths across the dome's
 * footprint for the layer (tau_l, 0 keeps today's density) and the veil
 * (tau_v), whose optical depth grows with the square of distance and reaches
 * tau_v at one footprint length. Defaults GP_HAZE_TAU_LAYER/VEIL (haze_model.h).
 * Developer overrides, each read once (docs/DOME-REVEAL-20261219.md):
 * GP_HAZE_TUNE="tau_l=2.0,tau_v=2.5", GP_HAZE_REVEAL="near=0.10,far=0.36,roof=0.75"
 * (near and far in footprints L, roof the vertical reach in roof heights H;
 * near=far=0 turns the reveal off) and GP_HAZE_MATCH="t_start=0.545,t_end=0.34"
 * (veil transmissions). A key left out keeps its default. */
static double tune_layer=GP_HAZE_TAU_LAYER,tune_veil=GP_HAZE_TAU_VEIL;
static double reveal_near=GP_HAZE_REVEAL_NEAR,reveal_far=GP_HAZE_REVEAL_FAR,reveal_roof=GP_HAZE_REVEAL_ROOF;
static double match_start=GP_HAZE_MATCH_T_START,match_end=GP_HAZE_MATCH_T_END;
static void haze_override(const char *variable,unsigned count,const char *const name[],double *const out[]){
    const char *text=getenv(variable);if(!text||!*text)return;
    double value[3];for(unsigned k=0;k<count;k++)value[k]=*out[k];
    char copy[256];if(strlen(text)>=sizeof copy){fprintf(stderr,"[haze] ignored %s: too long\n",variable);return;}
    strcpy(copy,text);
    for(char *item=strtok(copy,",");item;item=strtok(NULL,",")){
        char *equals=strchr(item,'='),*end;unsigned k;
        if(!equals){fprintf(stderr,"[haze] ignored %s: no value in '%s'\n",variable,item);return;}
        *equals=0;for(k=0;k<count&&strcmp(item,name[k]);k++){}
        double v=strtod(equals+1,&end);
        if(k==count||end==equals+1||*end||!isfinite(v)||v<0){fprintf(stderr,"[haze] ignored %s: bad '%s'\n",variable,item);return;}
        value[k]=v;
    }
    fprintf(stderr,"[haze] %s",variable);
    for(unsigned k=0;k<count;k++){*out[k]=value[k];fprintf(stderr," %s=%g",name[k],value[k]);}
    fputc('\n',stderr);
}
static void haze_tune(void){
    static int read;if(read)return;read=1;
    static const char *const tune[]={"tau_l","tau_v"},*const reveal[]={"near","far","roof"},*const match[]={"t_start","t_end"};
    haze_override("GP_HAZE_TUNE",2,tune,(double *const[]){&tune_layer,&tune_veil});
    haze_override("GP_HAZE_REVEAL",3,reveal,(double *const[]){&reveal_near,&reveal_far,&reveal_roof});
    haze_override("GP_HAZE_MATCH",2,match,(double *const[]){&match_start,&match_end});
    if(!(match_start>match_end&&match_end>0&&match_start<1)){
        fprintf(stderr,"[haze] ignored GP_HAZE_MATCH: needs 1 > t_start > t_end > 0\n");
        match_start=GP_HAZE_MATCH_T_START;match_end=GP_HAZE_MATCH_T_END;
    }
}
void gp_native_haze_prepare(int world){
    gp_engine_view v;gp_render_phase phase;gp_haze_frame h={0};
    /* Nothing is skipped or culled for the reveal or Furthest unless this
     * frame's profile publishes it below (docs/DOME-REVEAL-20261219.md). */
    gp_world_dome_reveal(0,NULL,0);gp_world_haze_match(0);
    if(gp_render_is_legacy()&&!gp_render_legacy_effects_available()){
        static int said_reveal;GPWorldOptions o=gp_world_options_get();
        /* The reveal needs the haze scene program for its fade; without it
         * no panel is skipped either, so the lattice stays as it always was. */
        if(o.draw_mode==GP_WORLD_UNLIMITED&&!said_reveal++)
            fprintf(stderr,"[haze] dome lattice reveal unavailable: this driver cannot run the haze programs; drawing the whole lattice\n");
        return;
    }
    if(!world||!gp_native_engine_active()||!gp_native_engine_phase(&phase)||phase!=GP_RENDER_GAME||!gp_native_engine_view(&v))return;
    const char *mode=getenv("GP_HAZE_MODE");
    radial_frame=0;
    uint8_t enabled,rgb[3];uint32_t region,grid,table,eye;uint16_t count;int16_t m[9],fx,fy;int32_t pos[3],ox,oy;
    if((mode&&!strcmp(mode,"original"))||!read_at(&v,0x504fdc,&enabled,1))return;
    /* 471884 selects this exact GRD record for world rendering. Do not use
     * the player or detached camera's geometric region as a proxy. */
    if(!word(&v,0x536024,&region)||!region||!word(&v,0x514d38,&grid)||(grid&3)||grid>UINT32_MAX-8||
       !read_at(&v,grid+2,&count,2)||!count||count>128||!word(&v,grid+4,&table)||!table||table>UINT32_MAX-count*4u)return;
    unsigned index;for(index=0;index<count;index++){uint32_t p;if(!word(&v,table+index*4,&p))return;if(p==region)break;}
    if(index==count||region>UINT32_MAX-19||!read_at(&v,region+16,rgb,3)||
       !word(&v,0x541d60,&eye)||eye>UINT32_MAX-0x22||!read_at(&v,eye+0x16,pos,sizeof pos)||
       !read_at(&v,0x53dea4,m,sizeof m)||!read_at(&v,0x53e05c,&fx,2)||!read_at(&v,0x53e05e,&fy,2)||fx<=0||fy<=0||
       !read_at(&v,0x5429d0,&ox,4)||!read_at(&v,0x5429d4,&oy,4))return;
    double a[3][3],co[3][3];
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)a[i][j]=m[j*3+i]/16384.;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)co[i][j]=a[(i+1)%3][(j+1)%3]*a[(i+2)%3][(j+2)%3]-a[(i+1)%3][(j+2)%3]*a[(i+2)%3][(j+1)%3];
    double det=a[0][0]*co[0][0]+a[0][1]*co[0][1]+a[0][2]*co[0][2];
    if(!isfinite(det)||fabs(det)<1e-8)return;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)h.inverse[j*3+i]=(float)(co[j][i]/det);
    for(unsigned i=0;i<3;i++)h.colour[i]=rgb[i]/255.f;
    uint32_t player,transform;int32_t anchor[3];
    if(!word(&v,0x531314,&player)||!player||player>UINT32_MAX-0x30||!word(&v,player+0x2c,&transform)||!transform||transform>UINT32_MAX-0x74||!read_at(&v,transform+0x68,anchor,sizeof anchor))return;
    for(unsigned i=0;i<3;i++)h.camera_from_player[i]=(float)((double)pos[i]-anchor[i]);
    h.camera_x=pos[0];h.camera_z=pos[2];
    h.camera_y=pos[1];h.origin_x=ox;h.origin_y=oy;h.focal_x=fx;h.focal_y=fy;
    h.near_depth=v.near_depth;h.far_depth=v.far_depth;h.region=index;
    uint32_t top=0,far=0,fade=0;
    word(&v,region+8,&top);
    if(top<65536||top>8388608)top=327680;
    /* Elevated atmosphere: clear lower 40%, full density at 80% of dome height. */
    h.base_height=top*.4f;h.ceiling=top*.4f;h.density=enabled&&haze_mode==2?1.f/262144:0;
    /* 49279C adds a pitch-dependent allowance to 53DFF0/4 for city
     * submission. Dome rendering restores the unadjusted 53DFE8/D4 values.
     * Using the city allowance as a visible radius made dome tiles disappear
     * before fading, and made the radius change on pitch alone. These original
     * camera-setup values are already the configured raw world-unit ranges. */
    if(word(&v,0x53dfd4,&far)&&word(&v,0x53dfe8,&fade)&&
       far>0&&far<=8388608&&fade<far){
        h.fade_end=far;h.fade_start=fade;h.radial=1;
        GPWorldDiagnostics range=gp_world_options_diagnostics();
        if(range.atmosphere_active&&range.selected_far==far&&range.atmosphere_black>fade&&range.atmosphere_black<=far)
            h.fade_end=range.atmosphere_black;
    }
    if(!h.radial)return;
    /* Long-range model: t is 0 at View Depth Further (276,736) and below, 1
     * from 1,048,576 (every Unlocked setting). At t=0 nothing changes. */
    haze_tune();
    const double cell=131072;double footprint=0;
    uint8_t size[2]={0};uint16_t lattice[2]={0};uint32_t dome_grid=0,ceiling=0;int32_t corner[2]={0};
    int have_region=read_at(&v,region+12,size,2)&&size[0]>=3&&size[1]>=3&&size[0]<=64&&size[1]<=64;
    int have_lattice=word(&v,0x536064,&dome_grid)&&dome_grid&&dome_grid<=UINT32_MAX-12&&
        read_at(&v,dome_grid+8,lattice,4)&&lattice[0]>=3&&lattice[1]>=3&&lattice[0]<=64&&lattice[1]<=64&&
        read_at(&v,region,corner,sizeof corner)&&word(&v,0x536028,&ceiling)&&ceiling>0&&ceiling<=64*131072u;
    if(have_region)footprint=sqrt((double)size[0]*cell*size[1]*cell);
    else if(have_lattice)footprint=sqrt((double)lattice[0]*cell*lattice[1]*cell);
    /* Furthest uses trade D's radii even with Original or Off. Colour
     * and lattice visibility remain independent of the city range. */
    GPWorldOptions world_options=gp_world_options_get();
    const int matched=world_options.draw_mode==GP_WORLD_UNLIMITED&&world_options.haze_matched&&
        footprint>0&&tune_veil>0&&gp_world_options_diagnostics().selected_far==world_options.draw_units;
    gp_haze_tuning tuning=gp_haze_tune(matched?(double)world_options.draw_units:h.fade_end,footprint,h.density>0,have_lattice,tune_layer,tune_veil);
    double blend=tuning.blend;h.density=(float)tuning.density;h.veil=(float)tuning.veil;
    uint32_t match_far=0;
    if(matched&&blend>=1){
        double start=gp_haze_match_radius(footprint,tune_veil,match_start),end=gp_haze_match_radius(footprint,tune_veil,match_end);
        double cull=fmax(296736.,ceil(end)+20000);
        if(isfinite(start)&&isfinite(end)&&start<end&&cull<world_options.draw_units){
            h.fade_start=(float)start;h.fade_end=(float)end;h.horizon=(float)world_options.draw_units;match_far=(uint32_t)cull;
        }
    }
    /* Lattice reveal (19 December 2026): with the long-range model, the dome's
     * lattice fades in by distance from the player, horizontally on the
     * footprint's scale like the veil, vertically stretched to the roof height.
     * Only while a haze is drawn (Original or Atmospheric): with Haze Off there
     * is nothing to blend into, so the whole lattice is drawn as before. */
    if(blend>=1&&enabled&&haze_mode!=0&&have_lattice&&reveal_far>reveal_near&&
       gp_haze_reveal_coefficients(footprint,ceiling,reveal_near,reveal_far,reveal_roof,h.reveal)){
        /* Panels whose nearest point is past far (+2,048) in the same
         * stretched distance contribute nothing; skip them. */
        gp_world_dome_reveal((uint32_t)fmin(4e9,ceil(reveal_far*footprint)+2048),anchor,h.reveal[2]);
    }
    /* Walls stand one cell inside the footprint of the lattice grid (0x536064
     * +8/+10, as gp_world_dome_begin and the OEM 0x4AA5A0 setup); the roof is
     * the ceiling 0x536028 that 0x47183A copies from the region record. */
    if(tuning.bounded){
        h.dome[0]=(float)((double)corner[0]+cell-pos[0]);h.dome[1]=(float)((double)corner[0]+(lattice[0]-1)*cell-pos[0]);
        h.dome[2]=(float)((double)corner[1]+cell-pos[2]);h.dome[3]=(float)((double)corner[1]+(lattice[1]-1)*cell-pos[2]);
        h.dome[4]=(float)((double)ceiling-pos[1]);h.bounded=1;
    }
    if(!gp_render_haze_set(&h)){fprintf(stderr,"[haze] %s\n",gp_render_error());abort();}
    gp_world_haze_match(match_far);
    radial_frame=1;
    if(getenv("GP_HAZE_TRACE")){
        static unsigned last=~0u;static unsigned frames;
        if(last!=index||frames++<3){fprintf(stderr,"[haze] dome=%u rgb=%u,%u,%u camera=%d,%d,%d base=%.0f full=%.0f fade=%.0f..%.0f density=%g player=%d,%d,%d radial=1"
            " t=%.4f veil=%g footprint=%.0f region_cells=%ux%u lattice_cells=%ux%u top=%u ceiling=%u bounded=%d",
            index,rgb[0],rgb[1],rgb[2],pos[0],pos[1],pos[2],h.base_height,h.base_height+h.ceiling,h.fade_start,h.fade_end,h.density,anchor[0],anchor[1],anchor[2],
            blend,h.veil,footprint,size[0],size[1],lattice[0],lattice[1],top,ceiling,h.bounded);
            if(h.bounded)fprintf(stderr," walls_x=%.0f..%.0f walls_z=%.0f..%.0f roof=%u",h.dome[0]+pos[0],h.dome[1]+pos[0],h.dome[2]+pos[2],h.dome[3]+pos[2],ceiling);
            if(h.reveal[0]>0)fprintf(stderr," reveal=%.2f..%.2fL roof=%.2fH stretch=%.3f",reveal_near,reveal_far,reveal_roof,h.reveal[2]);
            if(h.horizon>0)fprintf(stderr," matched_fade=%.0f..%.0f horizon=%.0f cull=%u",h.fade_start,h.fade_end,h.horizon,match_far);
            fputc('\n',stderr);last=index;}
    }
}
