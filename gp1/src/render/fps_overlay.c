/* Prior overlay/fps.c timing and spacing, with direct native HUD glyphs.
 * This module neither presents a frame nor inspects/copies a framebuffer. */
#include "fps_overlay.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../shared/hud_glyphs.h"

static gp_fps_diagnostics state={.enabled=1,.vector_text=1,.stroke_percent=150,.label="FPS --"};
static uint64_t epoch_ms,epoch_frames,previous_ms;

static void clear_measurement(void) {
    state.tracking=state.ready=0;state.fps_tenths=0;
    epoch_ms=epoch_frames=previous_ms=0;strcpy(state.label,"FPS --");
}
void gp_fps_overlay_reset(void) {
    clear_measurement();state.presented_frames=state.last_present_ns=0;
    state.layout=(gp_fps_layout){0};++state.resets;
}
int gp_fps_overlay_configure(int enabled,unsigned stroke_percent,int vector_text) {
    if(stroke_percent<50 || stroke_percent>300)return 0;
    state.enabled=!!enabled;state.stroke_percent=stroke_percent;state.vector_text=!!vector_text;
    gp_fps_overlay_reset();return 1;
}
static void start_sample(uint64_t frames,uint64_t now_ms) {
    clear_measurement();state.tracking=1;epoch_frames=frames;
    epoch_ms=previous_ms=now_ms;++state.resets;
}
static uint64_t rate_tenths(uint64_t frames,uint64_t elapsed) {
    /* The interval is at most1999ms: previous samples below500ms plus a
     * successful-present gap no greater than1500ms. Avoid multiplying an
     * untrusted cumulative frame counter before division. */
    uint64_t whole=frames/elapsed,remainder=frames%elapsed;
    if(whole>UINT64_MAX/10000)return UINT64_MAX;
    uint64_t result=whole*10000,part=(remainder*10000+elapsed/2)/elapsed;
    return part>UINT64_MAX-result?UINT64_MAX:result+part;
}
void gp_fps_overlay_presented(const gp_render_info *info,int gameplay) {
    if(!info){gp_fps_overlay_reset();return;}
    if(!state.enabled || !gameplay) {
        clear_measurement();state.presented_frames=info->presented_frames;
        state.last_present_ns=info->last_present_ns;return;
    }
    if(info->presented_frames==state.presented_frames)return;
    uint64_t now=info->last_present_ns/1000000;
    int restart=!state.tracking || info->presented_frames<state.presented_frames ||
        info->last_present_ns<state.last_present_ns || now-previous_ms>1500;
    state.presented_frames=info->presented_frames;state.last_present_ns=info->last_present_ns;
    if(restart){start_sample(info->presented_frames,now);return;}
    uint64_t elapsed=now-epoch_ms;
    if(elapsed>=500) {
        state.fps_tenths=rate_tenths(info->presented_frames-epoch_frames,elapsed);
        snprintf(state.label,sizeof state.label,"FPS %" PRIu64 ".%" PRIu64,state.fps_tenths/10,state.fps_tenths%10);
        state.ready=1;++state.updates;epoch_frames=info->presented_frames;epoch_ms=now;
    }
    previous_ms=now;
}
int gp_fps_overlay_layout(const gp_render_info *info,unsigned font_scale,gp_fps_layout *out) {
    if(!info || !out || info->drawable_width<1 || info->drawable_height<1 ||
       info->width<320 || info->width>8192 || info->height<200 || info->height>8192 ||
       info->x<0 || info->y<0 || (int64_t)info->x+info->width>info->drawable_width ||
       (int64_t)info->y+info->height>info->drawable_height ||
       info->logical_width<1 || info->logical_width>16384 || info->logical_height<1 || info->logical_height>16384 ||
       font_scale>32)return 0;
    /* Fixed physical glyph cells: resizing the game or changing its logical
     * viewport never scales this overlay. Map to logical vertices only at draw. */
    unsigned scale=font_scale?font_scale:4;
    unsigned margin=8,width=(unsigned)strlen(state.label)*6*scale,height=6*scale;
    if(width+margin>=(unsigned)info->width || height+margin>(unsigned)info->height)return 0;
    *out=(gp_fps_layout){.x=info->x+info->width-(int)margin-(int)width,.y=info->y+(int)margin,
        .width=(int)width,.height=(int)height,.scale=scale};
    return 1;
}
static gp_render_vertex vertex(const gp_render_info *info,int x,int y) {
    return (gp_render_vertex){(float)((double)(x-info->x)*info->logical_width/info->width),
        (float)((double)(y-info->y)*info->logical_height/info->height),1,1,0,0,{255,255,255,255}};
}
int gp_fps_overlay_draw(const gp_render_info *info,int gameplay,int hud_visible,unsigned font_scale) {
    if(!state.enabled || !gameplay || !hud_visible)return 1;
    gp_fps_layout layout;if(!gp_fps_overlay_layout(info,font_scale,&layout))return 0;
    unsigned scale=layout.scale,thickness=(((scale+2)/3)*state.stroke_percent+50)/100;
    gp_render_vertex batch[1024];size_t used=0;int x=layout.x,y=layout.y;
    for(size_t i=0;state.label[i];i++,x+=(int)(6*scale)) {
        unsigned ch=(unsigned char)state.label[i];if(ch<42 || ch>90)continue;
        unsigned first=text_glyphs[ch-42].first,count=text_glyphs[ch-42].count;
        for(unsigned j=0;j<count;j++) {
            const unsigned char *segment=text_segments[first+j];
            int x0=x+(int)scale/2+(segment[0]*(int)scale+1)/2,y0=y+(int)scale/2+(segment[1]*(int)scale+1)/2;
            int x1=x+(int)scale/2+(segment[2]*(int)scale+1)/2,y1=y+(int)scale/2+(segment[3]*(int)scale+1)/2;
            int dx=abs(x1-x0),dy=abs(y1-y0);
            for(unsigned k=0;k<thickness;k++) {
                int offset=(int)k-(int)(thickness/2),ox=dy>dx?offset:0,oy=dy>dx?0:offset;
                batch[used++]=vertex(info,x0+ox,y0+oy);batch[used++]=vertex(info,x1+ox,y1+oy);
                if(used==1024){if(!gp_render_lines(GP_RENDER_UI,batch,used))return 0;used=0;}
            }
        }
    }
    if(used && !gp_render_lines(GP_RENDER_UI,batch,used))return 0;
    state.layout=layout;++state.drawn_frames;return 1;
}
gp_fps_diagnostics gp_fps_overlay_diagnostics(void) {return state;}
