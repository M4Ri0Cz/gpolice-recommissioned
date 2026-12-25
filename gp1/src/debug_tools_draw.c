#include "debug_tools.h"
#include "bindings.h"
#include "demo_tools.h"
#include <ctype.h>
#include "win32hle.h"
#include "render/native_render.h"
#include "../../shared/hud_glyphs.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
/* A centered 640x480 native UI: no font-resource lifetime or guest text buffer. */
static float scale,ox,oy;
static gp_render_vertex v(float x,float y,unsigned r,unsigned g,unsigned b){
    return (gp_render_vertex){ox+x*scale,oy+y*scale,0,1,0,0,{r,g,b,255}};
}
static int rect(float x,float y,float w,float h,unsigned r,unsigned g,unsigned b){
    gp_render_vertex q[]={v(x,y,r,g,b),v(x+w,y,r,g,b),v(x+w,y+h,r,g,b),v(x,y+h,r,g,b)};
    const uint32_t ix[]={0,1,2,0,2,3};return gp_render_draw(GP_RENDER_UI,0,q,4,ix,6);
}
static int text(const char *str,float x,float y,float size,int highlight){
    /* A stroke is 0.7 units wide, but never under a pixel: at 640x480 parts of letters fell between pixels. */
    const float half=fmaxf(.35f,.55f/scale);
    for(;*str;str++,x+=6*size){unsigned ch=(unsigned char)toupper((unsigned char)*str);if(ch<42||ch>90)continue;
        unsigned first=text_glyphs[ch-42].first,count=text_glyphs[ch-42].count;
        for(unsigned i=0;i<count;i++){
            const unsigned char *a=text_segments[first+i];
            float x1=x+a[0]*size/2,y1=y+a[1]*size/2,x2=x+a[2]*size/2,y2=y+a[3]*size/2;
            float dx=x2-x1,dy=y2-y1,len=sqrtf(dx*dx+dy*dy);
            if(!len)continue;
            float nx=-dy/len*half,ny=dx/len*half;
            unsigned r=highlight?255:170,g=highlight?220:205,b=highlight?80:220;
            gp_render_vertex q[]={v(x1+nx,y1+ny,r,g,b),v(x2+nx,y2+ny,r,g,b),v(x2-nx,y2-ny,r,g,b),v(x1-nx,y1-ny,r,g,b)};
            const uint32_t ix[]={0,1,2,0,2,3};
            const gp_render_material material={.blend=GP_BLEND_ALPHA,.ui_emission_gain=.28f};
            const uint8_t fog[3]={0};
            if(!gp_render_draw_material(&material,0,q,4,ix,6,1,fog))return 0;
        }
    }return 1;
}
static void level_label(char *label,size_t size,unsigned id){
    snprintf(label,size,id<=35?"CAMPAIGN MISSION %02u":id<=41?"TRAINING %u":"SECRET MISSION %u",id<=35?id:id<=41?id-36:id-41);
}
static void add_hint(char line[128],enum gp_action action,const char *label){
    const char *binding=gp_binding_hint(action);
    if(!*binding)return;
    size_t used=strlen(line);
    snprintf(line+used,128-used,"%s%s %s",used?" / ":"",binding,label);
}
/* A recording has just started or stopped: a small plate in the top left corner
 * of the picture, clear of the HUD and the FPS counter, with a red mark while the
 * recording runs. It shows with the HUD hidden too, and never during playback. */
static int recording_sign(void){
    const char *sign=gp_demo_tools_sign(hle_ticks_ms());if(!sign)return 1;
    const float size=1.5f,mark=gp_demo_tools_mode()==1?14:0,x=16,y=16;
    const float left=ox,top=oy;ox=oy=0; /* the corner itself, not the centred 640x480 area */
    int ok=rect(x,y,mark+6*size*strlen(sign)+13,20,8,17,26)&&
        (!mark||rect(x+7,y+6,8,8,230,40,30))&&text(sign,x+7+mark,y+6.25f,size,1);
    ox=left;oy=top;return ok;
}
int gp_debug_tools_draw(int width,int height,int game){
    scale=(float)width/640;if((float)height/480<scale)scale=(float)height/480;
    ox=(width-640*scale)/2;oy=(height-480*scale)/2;
    int page=gp_debug_tools_page();
    if(!page){
        if(game&&!recording_sign())return 0;
        char line[128]="";
        if(game&&MEM32(0x532494)){
            if(gp_demo_tools_mode()==1){strcpy(line,"RECORDING");add_hint(line,GP_Record,"STOP AND SAVE");}
            else {add_hint(line,GP_Weapons,"WEAPONS");add_hint(line,GP_Record,"RECORD");add_hint(line,GP_DemoBrowser,"PLAY DEMO");}
            return text(line,24,455,1.2f,1);
        }
        if(!game&&gp_debug_tools_level_selection_enabled()&&gp_debug_tools_frontend_visible()){
            if(!gp_debug_tools_preview()){
                add_hint(line,GP_Levels,"LEVEL SELECT");add_hint(line,GP_DemoBrowser,"DEMO RECORDINGS");
                return text(line,24,455,1.35f,1);
            }
            char label[64],hint[120];level_label(label,sizeof label,gp_debug_tools_selected_level());
            snprintf(hint,sizeof hint,"%s / CHOOSE NEW MISSION",label);
            return text(hint,24,455,1.4f,1);
        }
        if(!game&&gp_debug_tools_frontend_visible()){add_hint(line,GP_DemoBrowser,"DEMO RECORDINGS");return text(line,24,455,1.35f,1);}
        return 1;
    }
    if(!rect(36,22,568,436,8,17,26)||!rect(36,22,568,3,70,165,180))return 0;
    if(page==3){
        char line[128]="";add_hint(line,GP_DemoPause,"PLAY / PAUSE");add_hint(line,GP_DemoBar,"HIDE CONTROLS");
        if(!text("PLAY DEMO",60,42,2,1)||!text(line,60,76,1.3f,0))return 0;
        unsigned row=gp_debug_tools_row(),count=gp_demo_tools_count(),first=row>4?row-4:0;
        if(!count&&!text("NO SAVED RECORDINGS",60,130,1.4f,0))return 0;
        for(unsigned i=first;i<count&&i<first+8;i++){
            char label[110];snprintf(label,sizeof label,"%s",gp_demo_tools_name(i));
            float y=110+25*(i-first);int selected=i==row;
            if(selected&&!rect(52,y-4,530,22,28,50,65))return 0;
            if(!text(label,60,y,1.25f,selected))return 0;
        }
        return text(gp_demo_tools_status(),60,342,1,0)&&
            text(game?"UP/DOWN SELECT / ENTER PLAY":"OPEN THIS BROWSER FROM THE LISTED MISSION",60,385,1.4f,1)&&
            text("ESC CANCEL / ESC DURING PLAYBACK EXITS",60,421,1.4f,0);
    }
    if(page==1){
        if(!text("WEAPONS EDITOR",60,42,2,1))return 0;
        for(unsigned i=0;i<17;i++){
            char value[64];int a=gp_debug_tools_value(i);
            if(a<0)snprintf(value,sizeof value,"NATIVE SPECIAL");else snprintf(value,sizeof value,"%d",a);
            int selected=i==gp_debug_tools_row();float y=76+18*i;
            if(selected&&!rect(52,y-4,530,16,28,50,65))return 0;
            if(!text(gp_debug_tools_weapon(i),64,y,1.5f,selected)||!text(value,300,y,1.5f,selected))return 0;
            if(i==0&&!text("READ ONLY",450,y,1.25f,0))return 0;
        }
        return text("ARROWS  SELECT / CHANGE   SHIFT  STEP 5",60,397,1.5f,0)&&
            text("ENTER  APPLY     ESC  CANCEL",60,423,1.5f,1);
    }
    if(!text("LEVEL SELECT",60,42,2,1)||!text("CAMPAIGN MISSIONS ADVANCE AND ALLOW SAVING",60,68,1.5f,0))return 0;
    unsigned row=gp_debug_tools_row(),first=row>6?row-6:0;if(first>33)first=33;
    for(unsigned i=first;i<first+13;i++){
        unsigned id=gp_debug_tools_level_id(i);char label[64];
        level_label(label,sizeof label,id);
        float y=104+20*(i-first);int selected=i==row;
        if(selected&&!rect(52,y-4,530,18,28,50,65))return 0;
        if(!text(label,64,y,2,selected))return 0;
    }
    return text("UP/DOWN  SELECT   LEFT/RIGHT  JUMP 10",60,385,1.5f,0)&&
        text("ENTER  SELECT THEN USE NEW MISSION",60,407,1.5f,1)&&
        text("ESC CANCEL / BACKSPACE CLEAR / SPECIALS PRACTICE",60,433,1.2f,0);
}
