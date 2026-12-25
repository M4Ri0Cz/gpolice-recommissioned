#include "demo_bar.h"
#include "bindings.h"
#include "demo_tools.h"
#include "render/native_render.h"
#include "../../shared/hud_glyphs.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { KEY_K=0x25,KEY_H=0x23,KEY_LEFT=0xcb,KEY_RIGHT=0xcd,
       KEY_HOME=0xc7,KEY_END=0xcf,KEY_ALT=0x38 };
enum { BAR_X=16,BAR_Y=432,BAR_W=608,BAR_H=40,
       TRACK_X=112,TRACK_Y=458,TRACK_W=376 };
static struct {
    int visible,active,ready,pointer,drag,drag_was_paused;
    unsigned generation,hot,buttons,serial;
    float x,y;
} bar={.visible=1,.x=63,.y=452};

static void cancel_drag(void) {
    if(bar.drag&&gp_demo_tools_mode()==2)gp_demo_tools_set_paused(bar.drag_was_paused);
    bar.drag=0;
}
void gp_demo_bar_reset(void) {
    cancel_drag();bar.active=bar.ready=bar.pointer=0;
    bar.hot=bar.buttons=bar.serial=0;bar.x=63;bar.y=452;
}
void gp_demo_bar_set_visible(int visible) {
    bar.visible=!!visible;
    if(!bar.visible){cancel_drag();bar.pointer=0;}
}
void gp_demo_bar_configure(int visible) {gp_demo_bar_reset();gp_demo_bar_set_visible(visible);}
int gp_demo_bar_visible(void) {return bar.visible;}
static unsigned shortcuts(const uint8_t keys[256]) {
    static const unsigned scans[]={KEY_K,KEY_H,KEY_LEFT,KEY_RIGHT,KEY_HOME,KEY_END};
    unsigned value=0;
    for(unsigned i=0;i<sizeof scans/sizeof *scans;i++)if(keys[scans[i]]&0x80)value|=1u<<i;
    return value;
}
static uint64_t position(void) {
    uint64_t p=gp_demo_tools_position_ms64(),d=gp_demo_tools_duration_ms64();
    return p>d?d:p;
}
static void skip(int forward,uint64_t amount) {
    uint64_t p=position(),d=gp_demo_tools_duration_ms64();
    gp_demo_tools_seek_ms64(forward?(amount>d-p?d:p+amount):(amount>p?0:p-amount));
}
static uint64_t pointer_time(void) {
    uint64_t d=gp_demo_tools_duration_ms64();
    if(bar.x<=TRACK_X)return 0;
    if(bar.x>=TRACK_X+TRACK_W)return d;
    return (uint64_t)((long double)d*(bar.x-TRACK_X)/TRACK_W);
}
static int inside(float x,float y,float w,float h) {
    return bar.x>=x&&bar.x<=x+w&&bar.y>=y&&bar.y<=y+h;
}
int gp_demo_bar_input(const uint8_t keys[256],const struct gp_input_sample *sample,
                      int focused,unsigned generation) {
    if(gp_demo_tools_mode()!=2){if(bar.active)gp_demo_bar_reset();return 0;}
    unsigned hot=shortcuts(keys);
    if(!focused) {
        cancel_drag();bar.ready=bar.pointer=0;bar.hot=hot;return 0;
    }
    if(!bar.active||!bar.ready||bar.generation!=generation) {
        cancel_drag();bar.active=bar.ready=1;bar.generation=generation;
        bar.hot=hot;bar.buttons=sample->buttons;bar.serial=sample->serial;
        bar.pointer=bar.visible&&!!(keys[KEY_ALT]&0x80);
        return bar.pointer; /* Held inputs need release after focus/playback changes. */
    }
    unsigned edges=hot&~bar.hot;bar.hot=hot;
    if(edges&2)gp_demo_bar_set_visible(!bar.visible);
    if(edges&~2u)cancel_drag();
    if(edges&1)gp_demo_tools_set_paused(!gp_demo_tools_paused());
    if(edges&4)skip(0,5000);
    if(edges&8)skip(1,5000);
    if(edges&16)gp_demo_tools_seek_ms64(0);
    if(edges&32)gp_demo_tools_seek_ms64(gp_demo_tools_duration_ms64());
    int pointer=bar.visible&&!!(keys[KEY_ALT]&0x80);
    if(!pointer){cancel_drag();bar.pointer=0;return 0;}
    if(!bar.pointer) {
        bar.pointer=1;bar.buttons=sample->buttons;bar.serial=sample->serial;
        return 1; /* Alt never reuses a camera-motion sample or held click. */
    }
    if(!sample->valid||sample->generation!=generation) {
        cancel_drag();bar.buttons=sample->buttons;bar.serial=sample->serial;return 1;
    }
    if(sample->serial==bar.serial)return 1;
    bar.serial=sample->serial;
    if(sample->x>=-4096&&sample->x<=4096&&sample->y>=-4096&&sample->y<=4096) {
        bar.x=fmaxf(BAR_X,fminf(BAR_X+BAR_W-12,bar.x+sample->x*0.5f));
        bar.y=fmaxf(BAR_Y,fminf(BAR_Y+BAR_H-12,bar.y+sample->y*0.5f));
    }
    unsigned press=sample->buttons&~bar.buttons;
    bar.buttons=sample->buttons;
    if(bar.drag) {
        gp_demo_tools_seek_ms64(pointer_time());
        if(!(sample->buttons&1))cancel_drag();
    } else if(press&1) {
        if(inside(24,440,22,26))skip(0,5000);
        else if(inside(52,440,22,26))gp_demo_tools_set_paused(!gp_demo_tools_paused());
        else if(inside(80,440,22,26))skip(1,5000);
        else if(inside(TRACK_X,450,TRACK_W,18)&&gp_demo_tools_duration_ms64()) {
            bar.drag=1;bar.drag_was_paused=gp_demo_tools_paused();
            gp_demo_tools_set_paused(1);gp_demo_tools_seek_ms64(pointer_time());
        } else if(inside(592,440,24,26))gp_demo_bar_set_visible(0);
    }
    if(sample->wheel&&bar.visible&&!bar.drag) {
        /* Wheel direction is a bounded five-second jog per new sample. */
        skip(sample->wheel>0,5000);
    }
    return 1;
}

static float scale,ox,oy;
static gp_render_vertex vertex(float x,float y,unsigned r,unsigned g,unsigned b) {
    return (gp_render_vertex){ox+x*scale,oy+y*scale,0,1,0,0,{r,g,b,255}};
}
static int rect(float x,float y,float w,float h,unsigned r,unsigned g,unsigned b) {
    gp_render_vertex q[]={vertex(x,y,r,g,b),vertex(x+w,y,r,g,b),vertex(x+w,y+h,r,g,b),vertex(x,y+h,r,g,b)};
    const uint32_t indices[]={0,1,2,0,2,3};
    return gp_render_draw(GP_RENDER_UI,0,q,4,indices,6);
}
static int triangle(float x,float y,float w,float h,int right,unsigned r,unsigned g,unsigned b) {
    float edge=right?x:x+w,point=right?x+w:x;
    gp_render_vertex q[]={vertex(edge,y,r,g,b),vertex(point,y+h/2,r,g,b),vertex(edge,y+h,r,g,b)};
    const uint32_t indices[]={0,1,2};return gp_render_draw(GP_RENDER_UI,0,q,3,indices,3);
}
static int line(float x1,float y1,float x2,float y2,float width,unsigned r,unsigned g,unsigned b) {
    float dx=x2-x1,dy=y2-y1,len=sqrtf(dx*dx+dy*dy);
    if(!len)return 1;
    float nx=-dy/len*width/2,ny=dx/len*width/2;
    gp_render_vertex q[]={vertex(x1+nx,y1+ny,r,g,b),vertex(x2+nx,y2+ny,r,g,b),
        vertex(x2-nx,y2-ny,r,g,b),vertex(x1-nx,y1-ny,r,g,b)};
    const uint32_t indices[]={0,1,2,0,2,3};return gp_render_draw(GP_RENDER_UI,0,q,4,indices,6);
}
static int text(const char *str,float x,float y,float size) {
    for(;*str;str++,x+=6*size) {
        unsigned ch=(unsigned char)*str;if(ch<42||ch>90)continue;
        unsigned first=text_glyphs[ch-42].first,count=text_glyphs[ch-42].count;
        for(unsigned i=0;i<count;i++) {
            const unsigned char *a=text_segments[first+i];
            if(!line(x+a[0]*size/2,y+a[1]*size/2,x+a[2]*size/2,y+a[3]*size/2,.65f,195,214,220))return 0;
        }
    }
    return 1;
}
static void time_label(char out[40],uint64_t ms) {
    uint64_t seconds=ms/1000;
    snprintf(out,40,"%02" PRIu64 ":%02u:%02u",seconds/3600,(unsigned)(seconds/60%60),(unsigned)(seconds%60));
}
int gp_demo_bar_draw(int width,int height) {
    if(gp_demo_tools_mode()!=2||!bar.visible)return 1;
    if(width<=0||height<=0)return 0;
    scale=fminf(width/640.f,height/480.f);ox=(width-640*scale)/2;oy=(height-480*scale)/2;
    if(!rect(BAR_X,BAR_Y,BAR_W,BAR_H,8,17,26)||!rect(BAR_X,BAR_Y,BAR_W,1,56,112,126))return 0;
    static const unsigned buttons[]={24,52,80,592};
    for(unsigned i=0;i<sizeof buttons/sizeof *buttons;i++) {
        int hover=bar.pointer&&inside(buttons[i],440,24,26);
        if(!rect(buttons[i],440,24,26,hover?34:18,hover?67:32,hover?79:43))return 0;
    }
    if(!triangle(28,447,6,12,0,185,214,225)||!triangle(35,447,6,12,0,185,214,225)||
       !triangle(84,447,6,12,1,185,214,225)||!triangle(91,447,6,12,1,185,214,225))return 0;
    if(gp_demo_tools_paused()) {if(!triangle(59,446,10,14,1,240,221,130))return 0;}
    else if(!rect(58,447,4,12,240,221,130)||!rect(65,447,4,12,240,221,130))return 0;
    if(!line(599,448,609,458,1.3f,185,214,225)||!line(609,448,599,458,1.3f,185,214,225))return 0;
    uint64_t d=gp_demo_tools_duration_ms64(),p=position();
    float elapsed=d?(float)((long double)p*TRACK_W/d):0;
    if(!rect(TRACK_X,TRACK_Y,TRACK_W,3,42,65,78)||!rect(TRACK_X,TRACK_Y,elapsed,3,74,181,193)||
       !rect(TRACK_X+elapsed-2,TRACK_Y-3,4,9,240,221,130))return 0;
    char current[40],total[40];time_label(current,p);time_label(total,d);
    char hint[48]="";
    const char *pointer=gp_binding_hint(GP_DemoPointer);
    if(*pointer)snprintf(hint,sizeof hint,"%.16s POINTER",pointer);
    if(!text(current,TRACK_X,440,1.1f)||!text(total,TRACK_X+TRACK_W-strlen(total)*6.6f,440,1.1f)||
       !text(hint,501,441,.75f))return 0;
    if(bar.pointer) {
        gp_render_vertex q[]={vertex(bar.x,bar.y,255,255,255),vertex(bar.x+3,bar.y+12,255,255,255),vertex(bar.x+6,bar.y+7,255,255,255),vertex(bar.x+12,bar.y+5,255,255,255)};
        const uint32_t indices[]={0,1,2,0,2,3};
        if(!gp_render_draw(GP_RENDER_UI,0,q,4,indices,6))return 0;
    }
    return 1;
}
