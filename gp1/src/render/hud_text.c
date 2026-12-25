/* User-selected C033/C035 source-authored angular lettering. Original bitmap
 * strings/positions remain the fallback; native GPU receives geometry only. */
#include "hud_text.h"
#include "presentation_memory.h"
#include <string.h>
#include "../../../shared/hud_glyphs.h"
#include "hud_coverage.h"
static int enabled;
static const gp_render_material text_material={.blend=GP_BLEND_ALPHA,.ui_emission_gain=.20f};
static const uint8_t text_fog[3]={0};
void gp_hud_text_configure(int use_vector,unsigned stroke_percent) {
    enabled=!!use_vector;text_stroke_percent=stroke_percent<50?50:stroke_percent>300?300:stroke_percent;
    coverage_scale=0;memset(coverage,0,sizeof coverage);
}
static gp_render_vertex vertex(float x,float y,const uint8_t rgba[4]) {
    gp_render_vertex v={x,y,1,1,0,0,{0}};memcpy(v.rgba,rgba,4);return v;
}
static void rectangle(int x,int y,unsigned w,unsigned h,const uint8_t rgba[4]) {
    gp_render_vertex v[]={vertex(x,y,rgba),vertex(x+w,y,rgba),vertex(x+w,y+h,rgba),vertex(x,y+h,rgba)};
    const uint32_t indices[]={0,1,2,0,2,3};
    if(!gp_render_draw_material(&text_material,0,v,4,indices,6,1,text_fog))gp_presentation_fail(gp_render_error());
}
int gp_hud_text_entry(uint32_t string,uint32_t x_arg,uint32_t y_arg,uint32_t red,uint32_t stack) {
    gp_engine_view view;gp_render_phase phase;
    if(!enabled||!gp_native_engine_view(&view)||!gp_native_engine_phase(&phase)||phase!=GP_RENDER_GAME)return 0;
    if(!(gp_presentation_word(&view,0x5324ac)&1)||gp_presentation_word(&view,0x53256c))return 0;
    unsigned scale=gp_presentation_word(&view,0x509c74),width=gp_presentation_word(&view,0x531938),height=gp_presentation_word(&view,0x53193c);
    if(scale<3||scale>32||width<960||width>8192||height<480||height>8192||stack>UINT32_MAX-16)return 0;
    char text[256];int len=gp_presentation_string(&view,string,text,sizeof text);if(len<0)return 0;
    int x=(int32_t)x_arg,y=(int32_t)y_arg;unsigned cell=scale*6;
    if(x<0||y<0||(uint64_t)(unsigned)x+(uint64_t)(unsigned)len*cell>width||(uint64_t)(unsigned)y+cell>height)return 0;
    unsigned alpha=gp_presentation_word(&view,stack+12)&gp_presentation_word(&view,0x509c60)&1;
    unsigned green=gp_presentation_word(&view,stack+4),blue=gp_presentation_word(&view,stack+8),thickness=text_thickness(scale),lines=0;
    for(int i=0;i<len;++i) {
        unsigned ch=(unsigned char)text[i];if(ch>='a'&&ch<='z')ch-=32;if(ch<42||ch>90)continue;
        if(alpha){struct text_coverage *c=coverage_get(ch-42,scale);if(c->failed)return 0;lines+=c->lines;}
        else lines+=text_glyphs[ch-42].count*thickness;
        if(lines>8192)return 0;
    }
    int ox,oy;gp_presentation_origin(&view,&ox,&oy);x+=ox;y+=oy;
    uint8_t rgba[4]={(uint8_t)red,(uint8_t)green,(uint8_t)blue,alpha?128:255};
    if(!gp_presentation_word(&view,0x579604))rgba[3]=255;
    gp_render_vertex batch[1024];size_t used=0;
    for(int i=0;i<len;++i,x+=(int)cell) {
        unsigned ch=(unsigned char)text[i];if(ch>='a'&&ch<='z')ch-=32;if(ch<42||ch>90)continue;
        if(alpha) {
            const struct text_coverage *c=&coverage[ch-42];
            for(unsigned r=0;r<c->count;++r)rectangle(x+c->rect[r].x,y+c->rect[r].y,c->rect[r].w,c->rect[r].h,rgba);
        } else {
            unsigned first=text_glyphs[ch-42].first,count=text_glyphs[ch-42].count;
            for(unsigned j=0;j<count;++j) {
                const unsigned char *s=text_segments[first+j];
                int x0=x+(int)scale/2+(s[0]*(int)scale+1)/2,y0=y+(int)scale/2+(s[1]*(int)scale+1)/2;
                int x1=x+(int)scale/2+(s[2]*(int)scale+1)/2,y1=y+(int)scale/2+(s[3]*(int)scale+1)/2;
                int dx=abs(x1-x0),dy=abs(y1-y0);
                for(unsigned k=0;k<thickness;++k) {
                    int offset=(int)k-(int)(thickness/2),xx=dy>dx?offset:0,yy=dy>dx?0:offset;
                    batch[used++]=vertex(x0+xx,y0+yy,rgba);batch[used++]=vertex(x1+xx,y1+yy,rgba);
                    if(used==1024){if(!gp_render_lines_material(&text_material,batch,used))gp_presentation_fail(gp_render_error());used=0;}
                }
            }
        }
    }
    if(used&&!gp_render_lines_material(&text_material,batch,used))gp_presentation_fail(gp_render_error());
    return 1;
}
