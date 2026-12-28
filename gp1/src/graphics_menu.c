#include "graphics_menu.h"
#include "gameplay_menu.h"
#include "subtitle_pc.h"
#include "../../shared/subtitle_s1.h"
#include "mouse_menu.h"
#include "settings_ui.h"
#include "../../shared/settings_type.h"
#include "../../shared/settings_layout.h"
#include "graphics_settings.h"
#include "input_host.h"
#include "win32hle.h"
#include "render/native_render.h"
#include "render/frontend_background.h"
#include "render/engine_geometry.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>

/* UI state belongs to the native page, never to the overlapping OEM row bytes.
 * Candidate edits do not touch the renderer or guest configuration. */
static struct {
 int gameplay;
 int ready,capabilities_known,active,closing,release,row,first,drag,slider,request,confirmation,focus,seen,hover,pointer_mode,pointer_inside;
 float pointer_x,pointer_y,scroll_grab;
 int mode_count,modes[128][2],desktop_w,desktop_h;
 unsigned generation,previous_buttons,deadline;
 uint8_t previous[256];
 SDL_SpinLock input_lock;int wheel;
 char path[PATH_MAX],message[512];
 GPConfig accepted,opened,candidate,preview;
 GPGraphicsApply apply;
 int opening_fullscreen;
 SDL_DisplayMode old_mode;int old_w,old_h;Uint32 old_flags;
} s;
static struct {uint32_t texture,title;int attempted,title_attempted;} font;
enum { VISIBLE_ROWS=GP_LIST_VISIBLE, CANCEL_ROW=GP_GRAPHICS_COUNT, OK_ROW=GP_GRAPHICS_COUNT+1,
       DISPLAY_HEADING=-1, ADVANCED_HEADING=-2, MORE_HEADING=-3,
       TRACK_TOP=GP_LIST_Y, TRACK_HEIGHT=GP_LIST_PITCH*GP_LIST_VISIBLE, SLIDER_WIDTH=GP_SLIDER_WIDTH };
static const int rows[]={DISPLAY_HEADING,GP_GRAPHICS_WINDOW_MODE,GP_GRAPHICS_RESOLUTION,GP_GRAPHICS_BLUR,GP_GRAPHICS_BLUR_INTENSITY,GP_GRAPHICS_FOV,
 GP_GRAPHICS_VSYNC,GP_GRAPHICS_AA,GP_GRAPHICS_FILTER,GP_GRAPHICS_GAMMA,ADVANCED_HEADING,
 GP_GRAPHICS_VIEW,GP_GRAPHICS_BLOOM,GP_GRAPHICS_BLOOM_STRENGTH,GP_GRAPHICS_SHADOWS,
 GP_GRAPHICS_SHADOW_OPACITY,GP_GRAPHICS_HAZE,GP_GRAPHICS_TRAFFIC,GP_GRAPHICS_LENSFLARE,
 GP_GRAPHICS_ANIMATIONS,GP_GRAPHICS_EFFECTS,MORE_HEADING,GP_GRAPHICS_HUD,GP_GRAPHICS_MENUS,GP_GRAPHICS_DETAIL,GP_GRAPHICS_UNLOCKED,GP_GRAPHICS_FPS};
enum { LIST_COUNT=sizeof rows/sizeof *rows, LAST_FIRST=LIST_COUNT-VISIBLE_ROWS };
static const float slider_left=GP_VALUE_X;
static int row_index(int row){for(int i=0;i<LIST_COUNT;i++)if(rows[i]==row)return i;return 0;}
static float row_y(int row){return row==GP_GRAPHICS_PRESET?GP_PRESET_Y:TRACK_TOP+(row_index(row)-s.first)*GP_LIST_PITCH;}
static int hit_row(float x,float y){
 if(s.confirmation && y>=163 && y<184){if(x>=139 && x<=209)return CANCEL_ROW;if(x>=313 && x<=383)return OK_ROW;}
 if(s.confirmation)return -1;
 if(y>=GP_FOOTER_Y-3&&y<GP_FOOTER_Y+15){if(x>=64&&x<134)return CANCEL_ROW;if(x>=401&&x<471)return OK_ROW;}
 if(x<42||x>456)return -1;
 if(y>=GP_PRESET_Y-2&&y<GP_PRESET_Y+15)return GP_GRAPHICS_PRESET;
 if(y>=TRACK_TOP && y<TRACK_TOP+TRACK_HEIGHT)return rows[s.first+(int)(y-TRACK_TOP)/GP_LIST_PITCH];
 return -1;
}
static int highlighted(int row){return row==(s.pointer_mode?s.hover:s.row);}
static void set(GPConfig *c,const char *section,const char *key,const char *value){gp_config_set(c,section,key,value,NULL,0);}
static int index_of(const char *value,const char *const *list,int n){for(int i=0;i<n;i++)if(!strcmp(value,list[i]))return i;return 0;}
void gp_graphics_menu_project(const GPConfig *c){
 if(!c||gp_config_int(c,"Native","ConfigVersion")<2)return;
 const char *const views[]={"near","mid","far","very-far","further","furthest"};
 const char *const traffic[]={"low","medium","high"};const char *const animation[]={"low","normal","high","extreme"};
 int view=index_of(gp_config_string(c,"Camera","ViewDepth"),views,6)+1;
 if(view>4)view=4;
 MEM8(0x504fd8)=0; /* Legacy renderer filtering is never the native sampler. */
 MEM8(0x504fd9)=gp_config_int(c,"Graphics","Lensflare");
 MEM8(0x504fdc)=strcmp(gp_config_string(c,"Graphics","Haze"),"off")!=0;
 MEM8(0x504fdd)=2+index_of(gp_config_string(c,"Graphics","TrafficDensity"),traffic,3);
 MEM8(0x504fde)=view;MEM8(0x504fdf)=10+gp_config_int(c,"Graphics","GammaCorrection");
 MEM8(0x504fe0)=0;MEM8(0x504fe1)=index_of(gp_config_string(c,"Graphics","AnimatedTextures"),animation,4);
}
void gp_graphics_menu_config_loaded(void){if(s.ready){gp_graphics_menu_project(&s.accepted);fprintf(stderr,"[graphics-menu] INI projected after original profile load\n");}}
void gp_graphics_menu_accept_external(const GPConfig *c){if(c)s.accepted=*c;}
static void modes(void){
 SDL_Window *win=gp_render_window();int display=win?SDL_GetWindowDisplayIndex(win):0;if(display<0)display=0;
 SDL_DisplayMode desktop={0};if(!SDL_GetDesktopDisplayMode(display,&desktop)){s.desktop_w=desktop.w;s.desktop_h=desktop.h;}
 if(s.desktop_w<640||s.desktop_h<480){s.desktop_w=1280;s.desktop_h=960;}
 s.mode_count=0;int n=SDL_GetNumDisplayModes(display);
 for(int i=0;i<n&&s.mode_count<128;i++){SDL_DisplayMode m;if(SDL_GetDisplayMode(display,i,&m)||m.w<640||m.h<480||m.w>8192||m.h>8192)continue;
  int duplicate=0;for(int j=0;j<s.mode_count;j++)if(s.modes[j][0]==m.w&&s.modes[j][1]==m.h)duplicate=1;
  if(!duplicate){s.modes[s.mode_count][0]=m.w;s.modes[s.mode_count++][1]=m.h;}
 }
 /* Deterministic increasing pixel area, then width; refresh rates share a row. */
 for(int i=0;i<s.mode_count;i++)for(int j=i+1;j<s.mode_count;j++)if((long long)s.modes[j][0]*s.modes[j][1]<(long long)s.modes[i][0]*s.modes[i][1]){
  int w=s.modes[i][0],h=s.modes[i][1];s.modes[i][0]=s.modes[j][0];s.modes[i][1]=s.modes[j][1];s.modes[j][0]=w;s.modes[j][1]=h;
 }
}
void gp_graphics_display_startup(GPConfig *c){
 if(gp_config_int(c,"Native","ConfigVersion")<2)return;
 if(!(SDL_WasInit(SDL_INIT_VIDEO)&SDL_INIT_VIDEO)&&SDL_InitSubSystem(SDL_INIT_VIDEO))return;
 modes();int w=gp_config_int(c,"Display","Width"),h=gp_config_int(c,"Display","Height"),found=!gp_config_int(c,"Display","Fullscreen");
 for(int i=0;i<s.mode_count;i++)if(s.modes[i][0]==w&&s.modes[i][1]==h)found=1;
 if(!strcmp(gp_config_string(c,"Display","ResolutionMode"),"desktop")||!found){
  char value[32];set(c,"Display","ResolutionMode","desktop");snprintf(value,sizeof value,"%d",s.desktop_w);set(c,"Display","Width",value);snprintf(value,sizeof value,"%d",s.desktop_h);set(c,"Display","Height",value);gp_config_resolve(c);
  fprintf(stderr,"[graphics-menu] Desktop display %dx%d%s\n",s.desktop_w,s.desktop_h,found?"":" (saved mode unavailable or first launch)");
 }
}
void gp_graphics_display_open(GPConfig *c){
 if(gp_config_int(c,"Native","ConfigVersion")<2||!gp_config_int(c,"Display","Fullscreen")||!strcmp(gp_config_string(c,"Display","ResolutionMode"),"desktop"))return;
 SDL_Window *w=gp_render_window();if(!w)return;SDL_DisplayMode want={0},got;want.w=gp_config_int(c,"Display","Width");want.h=gp_config_int(c,"Display","Height");
 int display=SDL_GetWindowDisplayIndex(w);
 hle_screen_fullscreen(1);
 if(SDL_GetClosestDisplayMode(display,&want,&got)&&got.w==want.w&&got.h==want.h&&!SDL_SetWindowDisplayMode(w,&got)&&!SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN))return;
 set(c,"Display","ResolutionMode","desktop");gp_graphics_display_startup(c);SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN_DESKTOP);fprintf(stderr,"[graphics-menu] Saved display mode failed; restored Desktop\n");
}
static int events(void *unused,SDL_Event *e){
 (void)unused;if(!s.active)return 1;SDL_Window *win=gp_render_window();if(!win||SDL_GetKeyboardFocus()!=win)return 1;
 SDL_AtomicLock(&s.input_lock);
 if(e->type==SDL_MOUSEWHEEL&&e->wheel.windowID==SDL_GetWindowID(win))s.wheel+=(e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1)*e->wheel.y;
 SDL_AtomicUnlock(&s.input_lock);return 1;
}
void gp_graphics_menu_configure(const char *path,const GPConfig *c,GPGraphicsApply apply){
 if(s.ready)SDL_DelEventWatch(events,NULL);memset(&s,0,sizeof s);if(!path||!c||!apply)return;
 snprintf(s.path,sizeof s.path,"%s",path);
 s.accepted=*c;s.apply=apply;s.ready=1;SDL_AddEventWatch(events,NULL);
}
int gp_graphics_menu_active(void){return s.active;}
static void consume(void){gp_input_discard_menu_events();memset(hle_ptr(0x53bd08),0,256);MEM32(0x505318)=0;}
static void follow_row(void){
 if(s.row<=0||s.row>=GP_GRAPHICS_COUNT)return;
 int i=row_index(s.row);
 if(i<s.first)s.first=i;
 if(i>=s.first+VISIBLE_ROWS)s.first=i-VISIBLE_ROWS+1;
}
static int resolution_index(void){
 if(!strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),"desktop"))return -1;
 int w=gp_config_int(&s.candidate,"Display","Width"),h=gp_config_int(&s.candidate,"Display","Height");
 for(int i=0;i<s.mode_count;i++)if(s.modes[i][0]==w&&s.modes[i][1]==h)return i;
 return -1;
}
static int can_change(int row,int direction){
 if(row==GP_GRAPHICS_RESOLUTION){int at=resolution_index();return direction>0?at<s.mode_count-1:at>=0;}
 return gp_graphics_can_step(&s.candidate,row,direction);
}
static void resolution_step(int direction){
 int at=resolution_index()+(direction>0?1:-1);
 char v[32];set(&s.candidate,"Display","ResolutionMode",at<0?"desktop":"fixed");
 snprintf(v,sizeof v,"%d",at<0?s.desktop_w:s.modes[at][0]);set(&s.candidate,"Display","Width",v);
 snprintf(v,sizeof v,"%d",at<0?s.desktop_h:s.modes[at][1]);set(&s.candidate,"Display","Height",v);gp_config_resolve(&s.candidate);
}
static void change(int direction){if(!can_change(s.row,direction))return;s.message[0]=0;if(s.row==GP_GRAPHICS_RESOLUTION)resolution_step(direction);else gp_graphics_step(&s.candidate,s.row,direction);}
int gp_settings_available(void){return s.ready;}
int gp_settings_pointer(float *x,float *y,unsigned *buttons){
 if(gp_menu_uses_gamepad())return 0;
 SDL_Window *w=gp_render_window();if(!w||SDL_GetMouseFocus()!=w)return 0;
 *buttons=SDL_GetMouseState(NULL,NULL);
 /* 42CA08 already accumulated this tick's DI motion, with the same units and
  * bounds as every original menu. Never switch to accelerated desktop pixels. */
 *x=(int32_t)MEM32(0x5052ec)+16;*y=(int32_t)MEM32(0x5052f0)+16;
 *x*=GP_PAGE_W/640.f;*y*=GP_PAGE_H/480.f;
 return *x>=0&&*x<GP_PAGE_W&&*y>=0&&*y<GP_PAGE_H;
}
static void slider_change(int row,float x){
 const GPGraphicsOption *o=&gp_graphics_options[row];
 if((!o->high && row!=GP_GRAPHICS_GAMMA)||gp_graphics_disabled(&s.candidate,row))return;
 float fraction=(x-slider_left)/SLIDER_WIDTH;if(fraction<0)fraction=0;if(fraction>1)fraction=1;
 char value[24];
 if(row==GP_GRAPHICS_GAMMA){int gamma=-4+(int)lroundf(fraction*14);if(gamma)snprintf(value,sizeof value,"%+d",gamma);else strcpy(value,"normal");}
 else snprintf(value,sizeof value,"%d",o->low+(int)lroundf(fraction*(o->high-o->low)));
 set(&s.candidate,o->section,o->key,value);gp_config_resolve(&s.candidate);s.message[0]=0;
}
/* Game Setup shares the OEM Graphics page transition, but its controls
 * commit individually. Never run a Graphics preset or write display keys. */
enum { GAME_CONTACTS, GAME_SPEECH, GAME_SIZE, GAME_BACKING, GAME_NAMES, GAME_BACK };
static const int game_y[] = {42, 72, 92, 112, 132, GP_FOOTER_Y};
static const char *const game_labels[] = {
    "Civilian Vehicle Collisions", "English subtitles", "Text size",
    "Background opacity", "Speaker names"
};
static const char *const game_keys[] = {NULL, "Enabled", "Size", "Background", "Speakers"};
static const char *const subtitle_sizes[] = {"small", "medium", "large"};
static const char *const subtitle_levels[] = {"0", "50", "75", "100"};

static int game_hit(float x, float y) {
    if (x >= 60 && x <= 450) {
        for (int i = 0; i < GAME_BACK; ++i)
            if (y >= game_y[i]-3 && y < game_y[i]+16) return i;
        if (x < 150 && y >= GP_FOOTER_Y-5 && y < GP_FOOTER_Y+17) return GAME_BACK;
    }
    return -1;
}
static int game_index(int row) {
    if (row == GAME_CONTACTS) return gp_gameplay_enabled();
    const char *value = gp_config_string(&s.opened, "Subtitles", game_keys[row]);
    if (row == GAME_SIZE) return index_of(value, subtitle_sizes, 3);
    if (row == GAME_BACKING) return index_of(value, subtitle_levels, 4);
    return gp_config_int(&s.opened, "Subtitles", game_keys[row]);
}
static void game_change(int row, int dir) {
    if (row == GAME_CONTACTS) {
        gp_gameplay_toggle();
        return;
    }
    if (row <= GAME_CONTACTS || row >= GAME_BACK) return;
    int n = row == GAME_SIZE ? 3 : row == GAME_BACKING ? 4 : 2;
    int next = (game_index(row) + n + dir) % n;
    const char *value = row == GAME_SIZE ? subtitle_sizes[next] :
                        row == GAME_BACKING ? subtitle_levels[next] : next ? "true" : "false";
    GPConfigChange change = {"Subtitles", game_keys[row], value};
    GPConfig merged;
    if (gp_config_store(s.path, &s.opened, &change, 1, &merged, s.message, sizeof s.message)) {
        fprintf(stderr, "[subtitles] Save failed: %s\n", s.message);
        return;
    }
    s.opened = merged;
    gp_subtitle_pc_configure(&merged);
    fprintf(stderr, "[subtitles] %s=%s\n", game_keys[row], value);
}
static void game_draw(void) {
    static const char *const sizes[] = {"Small", "Medium", "Large"};
    static const char *const levels[] = {"Clear", "50%", "75%", "100%"};
    gp_settings_title("GAME SETUP", 12, 0xffffffff);
    gp_settings_box(64, 62, 384, 0.7f, 0x78bddc66u);
    for (int row = 0; row < GAME_BACK; ++row) {
        int id = game_index(row);
        const char *value = row == GAME_SIZE ? sizes[id] : row == GAME_BACKING ? levels[id] :
                            id ? "On" : "Off";
        unsigned ink = highlighted(row) ? GP_INK_HOT : GP_INK;
        int y = game_y[row];
        if (highlighted(row)) {
            gp_settings_box(64, y-2, 384, 17, 0x4da3d72bu);
            gp_settings_box(64, y-2, 2, 17, GP_INK_HOT);
        }
        gp_settings_text(game_labels[row], 76, y, 12, ink);
        gp_settings_arrow(273, y, 0, ink);
        gp_settings_center(value, 354, y, 12, ink);
        gp_settings_arrow(425, y, 1, ink);
    }
    int available = s2_available();
    gp_settings_center(available ? "Preview   /   English sample" : "Preview   /   English pack unavailable",
                       256, 155, 10, available ? GP_INK_DIM : GP_INK_HOT);
    gp_settings_text("Back", GP_CANCEL_X, GP_FOOTER_Y, 12, highlighted(GAME_BACK) ? GP_INK_HOT : GP_INK);
    if (*s.message || gp_gameplay_failed())
        gp_settings_center("Save failed. Reopen Game Setup.", 280, GP_FOOTER_Y, 10, GP_INK_HOT);
}
static int next_game_page;
void gp_graphics_game_page_next(void){next_game_page=1;}
static void begin(void){
 s.gameplay=next_game_page;next_game_page=0;
 if(!s.capabilities_known && gp_render_window()){ /* open renderer; its context may be on the render thread */
  gp_graphics_capabilities(gp_render_max_anisotropy(),gp_render_msaa_supported(2),gp_render_msaa_supported(4),gp_render_scene_shaders(),gp_render_atmosphere_shaders());
  s.capabilities_known=1;
 }
 s.opened=s.accepted;s.message[0]=0;
 if(gp_config_read(&s.opened,s.path,s.message,sizeof s.message))s.opened=s.accepted;
 if(s.gameplay) {
    gp_subtitle_pc_configure(&s.opened);
    s2_preview(1);
 }
 s.candidate=s.opened;gp_graphics_upgrade(&s.candidate);s.preview=s.accepted;
 s.opening_fullscreen=(SDL_GetWindowFlags(gp_render_window())&SDL_WINDOW_FULLSCREEN)!=0;
 set(&s.candidate,"Display","Fullscreen",s.opening_fullscreen?"true":"false");
 s.active=1;gp_native_engine_menu_cursor(MEM32(0x506404));gp_render_menu_controls(1);gp_input_menu_pointer(1);s.release=1;s.row=0;s.first=0;s.drag=s.slider=0;s.request=s.confirmation=s.closing=0;s.hover=-1;s.pointer_inside=s.pointer_mode=0;s.seen=0;s.previous_buttons=0;modes();
 if(!strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),"desktop")){char v[32];snprintf(v,sizeof v,"%d",s.desktop_w);set(&s.candidate,"Display","Width",v);snprintf(v,sizeof v,"%d",s.desktop_h);set(&s.candidate,"Display","Height",v);gp_config_resolve(&s.candidate);}
 fprintf(stderr,"[graphics-menu] opened preset=%s\n",gp_config_string(&s.candidate,"Graphics","Preset"));
}
static void close_page(void){
 if(s.gameplay)s2_preview(0);
 if(s.pointer_inside){int x=(int)(s.pointer_x*640/GP_PAGE_W)-16,y=(int)(s.pointer_y*480/GP_PAGE_H)-16;if(x<0)x=0;if(x>607)x=607;if(y<0)y=0;if(y>447)y=447;MEM32(0x5052ec)=x;MEM32(0x5052f0)=y;}
 gp_native_engine_menu_cursor(0);s.closing=0;s.active=0;gp_render_menu_controls(0);gp_input_menu_pointer(0);consume();MEM8(0x50697e)|=6;MEM8(0x506983)=0x80;}
int gp_graphics_menu_tick(void){
 if(!s.ready)return 0;
 if(s.closing){close_page();return 2;}
 if(!s.active)begin();
 uint8_t held[256],p[256]={0};unsigned buttons=0,generation;int focus;gp_input_snapshot(held,&buttons,&focus,&generation);
 int boundary=!s.seen||!focus||!s.focus||generation!=s.generation;
 if(!boundary)for(int i=0;i<256;i++)p[i]=(held[i]&0x80)&&!(s.previous[i]&0x80);
 memcpy(s.previous,held,256);s.seen=1;s.focus=focus;s.generation=generation;
 if(boundary){s.release=1;s.drag=s.slider=0;}
 int wheel;SDL_AtomicLock(&s.input_lock);wheel=s.wheel;s.wheel=0;SDL_AtomicUnlock(&s.input_lock);
 if(s.confirmation&&(!focus||(int32_t)(SDL_GetTicks()-s.deadline)>=0))s.request=3;
 if(s.release){int any=buttons!=0;for(int i=0;i<256;i++)any|=held[i]&0x80;if(focus&&!any)s.release=0;consume();return 1;}
 float x=0,y=0;unsigned mouse=0;int inside=gp_settings_pointer(&x,&y,&mouse),click=inside&&(mouse&SDL_BUTTON_LMASK)&&!(s.previous_buttons&SDL_BUTTON_LMASK);s.previous_buttons=mouse;
 int moved=inside && (!s.pointer_inside||x!=s.pointer_x||y!=s.pointer_y||click);
 if(moved)s.pointer_mode=1;
 s.pointer_inside=inside;s.pointer_x=x;s.pointer_y=y;s.hover=inside?hit_row(x,y):-1;
 if(s.gameplay){
    s.hover = inside ? game_hit(x,y) : -1;
    int confirm = p[0x1c] || p[0x9c];
    if (gp_menu_uses_gamepad() || p[0xc8] || p[0xd0] || p[0x0f] || p[0xcb] || p[0xcd] || confirm)
        s.pointer_mode = 0;
    if (p[0xc8] && s.row > 0) --s.row;
    if ((p[0xd0] || p[0x0f]) && s.row < GAME_BACK) ++s.row;
    if (click && s.hover >= 0) s.row = s.hover;
    if (p[1] || (confirm && s.row == GAME_BACK) || (click && s.hover == GAME_BACK)) {
        close_page();
        return 2;
    }
    if (click && s.hover >= 0) game_change(s.row, x >= 263 && x < 300 ? -1 : 1);
    else if (p[0xcb] || p[0xcd] || confirm) game_change(s.row, p[0xcb] ? -1 : 1);
    consume();return 1;
 }
 if(moved && !s.drag && !s.slider && s.hover>=0)s.row=s.hover;
 if(s.request){consume();return 1;}
 if(s.confirmation){
  if(p[0xcb]||p[0xcd]||p[0xc8]||p[0xd0])s.row=s.row==OK_ROW?CANCEL_ROW:OK_ROW;
  if(p[1])s.request=3;
  else if(click && (s.hover==CANCEL_ROW || s.hover==OK_ROW))s.request=s.hover==OK_ROW?2:3;
  else if(p[0x1c]||p[0x9c])s.request=s.row==OK_ROW?2:3;
  consume();return 1;
 }
 if(*s.message){if(p[1]||p[0x1c]||p[0x9c]||click)s.message[0]=0;consume();return 1;}
 if(p[1]){close_page();return 2;}
 int navigation=p[0xc8]||p[0xd0]||p[0x0f]||p[0xc9]||p[0xd1]||p[0xc7]||p[0xcf];
 if(gp_menu_uses_gamepad()||navigation||p[0xcb]||p[0xcd]||p[0x1c]||p[0x9c])s.pointer_mode=0;
 if(p[0xc8])s.row=s.row>0?s.row-1:0;if(p[0xd0]||p[0x0f])s.row=s.row<OK_ROW?s.row+1:OK_ROW;
 if(p[0xc9])s.row=s.row>VISIBLE_ROWS?s.row-VISIBLE_ROWS:0;if(p[0xd1])s.row=s.row+VISIBLE_ROWS<OK_ROW?s.row+VISIBLE_ROWS:OK_ROW;
 if(p[0xc7])s.row=0;if(p[0xcf])s.row=OK_ROW;
 if(navigation)follow_row();
 if(wheel&&!s.slider){s.first-=wheel;if(s.first<0)s.first=0;if(s.first>LAST_FIRST)s.first=LAST_FIRST;}
 if(p[0xcb])change(-1);if(p[0xcd])change(1);
 if(p[0x1c]||p[0x9c]){if(s.row==CANCEL_ROW){close_page();return 2;}if(s.row==OK_ROW)s.request=1;}
 if(click){
  if(x>=459&&x<=475&&y>=TRACK_TOP&&y<TRACK_TOP+TRACK_HEIGHT){
     float thumb=(float)TRACK_HEIGHT*VISIBLE_ROWS/LIST_COUNT;
     float pos=TRACK_TOP+(TRACK_HEIGHT-thumb)*s.first/LAST_FIRST;
     s.drag=1;s.scroll_grab=y>=pos && y<pos+thumb?y-pos:thumb/2;
  }else if(s.hover==CANCEL_ROW){close_page();return 2;}
  else if(s.hover==OK_ROW)s.request=1;
  else if(s.hover>=0&&s.hover<GP_GRAPHICS_COUNT){
   s.row=s.hover;
   /* Labels and values only select. Arrows step; enabled tracks drag. */
   if(x>=232&&x<253)change(-1);else if(x>=431&&x<455)change(1);
   else if((gp_graphics_options[s.row].high||s.row==GP_GRAPHICS_GAMMA)&&!gp_graphics_disabled(&s.candidate,s.row)&&x>=slider_left-5&&x<=slider_left+SLIDER_WIDTH+5){s.slider=s.row+1;slider_change(s.row,x);}
  }
 }
 if(!(mouse&SDL_BUTTON_LMASK))s.drag=s.slider=0;
 if(s.slider&&inside)slider_change(s.slider-1,x);
 if(s.drag){
    float thumb=(float)TRACK_HEIGHT*VISIBLE_ROWS/LIST_COUNT;
    s.first=(int)lroundf((y-TRACK_TOP-s.scroll_grab)*LAST_FIRST/(TRACK_HEIGHT-thumb));
    if(s.first<0)s.first=0;if(s.first>LAST_FIRST)s.first=LAST_FIRST;
 }
 s.hover=inside?hit_row(x,y):-1;
 consume();return 1;
}
static int display_changed(void){return gp_config_int(&s.candidate,"Display","Fullscreen")!=s.opening_fullscreen||gp_config_int(&s.candidate,"Display","Width")!=gp_config_int(&s.accepted,"Display","Width")||gp_config_int(&s.candidate,"Display","Height")!=gp_config_int(&s.accepted,"Display","Height")||strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),gp_config_string(&s.accepted,"Display","ResolutionMode"));}
/* The host owns the F11 toggle. Keep its state in step with SDL when
 * applying or reverting a menu change, including exclusive display modes. */
static void sync_host_fullscreen(int fullscreen){
 int current=0;
 hle_screen_settings(NULL,&current);
 if(current!=fullscreen)hle_screen_fullscreen(fullscreen);
}
static void restore_display(void){SDL_Window *w=gp_render_window();if(!w)return;sync_host_fullscreen((s.old_flags&SDL_WINDOW_FULLSCREEN)!=0);SDL_SetWindowFullscreen(w,0);SDL_SetWindowDisplayMode(w,&s.old_mode);SDL_SetWindowSize(w,s.old_w,s.old_h);SDL_SetWindowFullscreen(w,s.old_flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_FULLSCREEN_DESKTOP));}
static int preview_display(void){
 SDL_Window *w=gp_render_window();if(!w)return 0;SDL_GetWindowSize(w,&s.old_w,&s.old_h);SDL_GetWindowDisplayMode(w,&s.old_mode);s.old_flags=SDL_GetWindowFlags(w);
 int width=gp_config_int(&s.candidate,"Display","Width"),height=gp_config_int(&s.candidate,"Display","Height");
 int fullscreen=gp_config_int(&s.candidate,"Display","Fullscreen");
 sync_host_fullscreen(fullscreen);
 if(!fullscreen){
  if(SDL_SetWindowFullscreen(w,0))return 0;
  int monitor=SDL_GetWindowDisplayIndex(w);
  SDL_RestoreWindow(w);SDL_SetWindowSize(w,width,height);
  if(monitor>=0)SDL_SetWindowPosition(w,SDL_WINDOWPOS_CENTERED_DISPLAY(monitor),SDL_WINDOWPOS_CENTERED_DISPLAY(monitor));
  return 1;
 }
 if(!strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),"desktop"))return SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN_DESKTOP)==0;
 SDL_DisplayMode want={0},got;want.w=width;want.h=height;int display=SDL_GetWindowDisplayIndex(w);
 if(!SDL_GetClosestDisplayMode(display,&want,&got)||got.w!=width||got.h!=height)return 0;
 return !SDL_SetWindowDisplayMode(w,&got)&&!SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN);
}

static void persist(void){
 GPConfigChange changes[32];GPConfig merged;size_t n=gp_graphics_changes(&s.candidate,changes,32);
 size_t edited=0;
 for(size_t i=0;i<n;i++){
  /* F11 is session-only unless Window Mode itself was edited. */
  if(!strcmp(changes[i].key,"Fullscreen") && gp_config_int(&s.candidate,"Display","Fullscreen")==s.opening_fullscreen)continue;
  if(strcmp(changes[i].value,gp_config_string(&s.opened,changes[i].section,changes[i].key)))changes[edited++]=changes[i];
 }
 if(gp_config_store(s.path,&s.opened,changes,edited,&merged,s.message,sizeof s.message)){
  if(s.confirmation)restore_display();s.apply(&s.preview,NULL,0);s.confirmation=0;fprintf(stderr,"[graphics-menu] save rejected: %s\n",s.message);return;
 }
 s.accepted=merged;s.candidate=merged;gp_graphics_menu_project(&merged);s.confirmation=0;
 fprintf(stderr,"[graphics-menu] saved preset=%s restart_msaa=%d\n",gp_config_string(&merged,"Graphics","Preset"),
         gp_render_is_legacy() && strcmp(gp_config_string(&s.opened,"Graphics","AntiAliasing"),gp_config_string(&merged,"Graphics","AntiAliasing"))!=0);
 s.closing=1; /* Close on the next OEM input tick, just like Cancel, without a second click. */
}
void gp_graphics_menu_present(void){
 if(!s.active||!s.request)return;int request=s.request;s.request=0;
 if(request==3){restore_display();s.apply(&s.preview,NULL,0);s.confirmation=0;s.candidate=s.preview;snprintf(s.message,sizeof s.message,"Display change reverted. Previous settings restored.");fprintf(stderr,"[graphics-menu] resolution reverted\n");return;}
 if(request==2){persist();return;}
 s.preview=s.accepted;set(&s.preview,"Display","Fullscreen",s.opening_fullscreen?"true":"false");gp_config_resolve(&s.candidate);
 if(!s.apply(&s.candidate,s.message,sizeof s.message)){s.apply(&s.preview,NULL,0);if(!*s.message)snprintf(s.message,sizeof s.message,"Graphics change failed. Previous settings retained.");return;}
 if(display_changed()){
  if(!preview_display()){restore_display();s.apply(&s.preview,NULL,0);snprintf(s.message,sizeof s.message,"Display mode unavailable. Previous settings restored.");return;}
  s.confirmation=1;s.row=CANCEL_ROW;s.deadline=SDL_GetTicks()+15000;s.release=1;fprintf(stderr,"[graphics-menu] resolution preview, 15 second confirmation\n");
 }else persist();
}
#include "settings_title_data.h"

/* GP1 metallic title widths on the 512 by 256 settings canvas. */
static inline float gp_title_advance(unsigned char c){
    return c>='A' && c<='Z'?gp_settings_titles[8+c-'A']*.243f+1.5f:10.f;
}
static inline float gp_title_width(const char *str){
    float width=0;
    while(*str)width+=gp_title_advance((unsigned char)*str++);
    return width;
}

/* One small atlas for all settings pages. A failed read or driver allocation is
 * recorded once per graphics context, never retried by individual labels. */
static int atlas(void){
 if(font.attempted)return font.texture!=0;
 font.attempted=1;
 enum {W=1024,H=432};
 _Static_assert(sizeof gp_settings_face==104+W*H,"settings face size");
 uint8_t *rgba=malloc(W*H*4);
 if(rgba){
    for(int i=0;i<W*H;i++){rgba[i*4]=rgba[i*4+1]=rgba[i*4+2]=255;rgba[i*4+3]=gp_settings_face[104+i];}
    font.texture=gp_render_texture_rgba(W,H,rgba,W*H*4,GP_SAMPLE_UI_LINEAR);
    free(rgba);
 }
 if(!font.texture)fprintf(stderr,"[settings] Cannot upload compact settings font\n");
 return font.texture!=0;
}
static float sx,sy,xscale,yscale;
static void rectangle(gp_render_vertex *v,float x,float y,float w,float h,float u,float t,float uw,float th,unsigned c){
 const uint8_t r=c>>24,g=c>>16,b=c>>8,a=c;
 float l=sx+x*xscale,top=sy+y*yscale,right=l+w*xscale,bottom=top+h*yscale;
 v[0]=(gp_render_vertex){l,top,0,1,u,t,{r,g,b,a}};
 v[1]=(gp_render_vertex){right,top,0,1,u+uw,t,{r,g,b,a}};
 v[2]=(gp_render_vertex){right,bottom,0,1,u+uw,t+th,{r,g,b,a}};
 v[3]=(gp_render_vertex){l,bottom,0,1,u,t+th,{r,g,b,a}};
}
static int box(float x,float y,float w,float h,unsigned c){
 gp_render_vertex v[4];const uint32_t ix[]={0,1,2,0,2,3};
 rectangle(v,x,y,w,h,0,0,0,0,c);return gp_render_draw(GP_RENDER_UI,0,v,4,ix,6);
}
static unsigned glyph(unsigned char c){return (c>=32 && c<128?c:'?')-32;}
static float text_width(const char *str,float size){
 if(!atlas())return 0;
 float w=0;for(;*str;str++)w+=gp_body_advance(glyph(*str),size);return w;
}
void gp_settings_text(const char *str,float x,float y,float size,unsigned colour){
 if(!atlas())return;
 enum { LIMIT=64 };
 gp_render_vertex v[LIMIT*4];uint32_t ix[LIMIT*6];
 while(*str){
    unsigned n=0;
    while(*str && n<LIMIT){
       unsigned id=glyph(*str++);
       if(id){unsigned i=n*4;rectangle(v+i,x,y,size*1.14f,size*1.125f,(id%16)/16.f,(id/16)/6.f,1/16.f,1/6.f,colour);
          uint32_t tri[]={i,i+1,i+2,i,i+2,i+3};memcpy(ix+n*6,tri,sizeof tri);++n;}
       x+=gp_body_advance(id,size);
    }
    if(n && !gp_render_draw(GP_RENDER_UI,font.texture,v,n*4,ix,n*6))return;
 }
}
void gp_settings_title(const char *str,float y,unsigned colour){
 enum {W=1024,H=384};
 _Static_assert(sizeof gp_settings_titles==34+W*H*2,"title atlas size");
 if(!font.title_attempted){
    font.title_attempted=1;
    uint8_t *rgba=malloc(W*H*4);
    if(rgba){
        for(int i=0;i<W*H;i++){rgba[i*4]=rgba[i*4+1]=rgba[i*4+2]=gp_settings_titles[34+i*2];rgba[i*4+3]=gp_settings_titles[35+i*2];}
        font.title=gp_render_texture_rgba(W,H,rgba,W*H*4,GP_SAMPLE_UI_LINEAR);
        free(rgba);
    }
 }
 if(!font.title){gp_settings_center(str,256,y,18,colour);return;}
 float x=(GP_PAGE_W-gp_title_width(str))/2;
 gp_render_vertex vertices[128];uint32_t indices[192];unsigned n=0;
 for(;*str;str++){
    unsigned char c=(unsigned char)*str;
    if(c>='A' && c<='Z'){
        int i=c-'A',w=gp_settings_titles[8+i];
        rectangle(vertices+n*4,x,y,w*.243f,14,(i%8*128+2)/1024.f,(i/8*96+2)/384.f,w/1024.f,88/384.f,colour);
        unsigned b=n*4;uint32_t six[]={b,b+1,b+2,b,b+2,b+3};memcpy(indices+n*6,six,sizeof six);
        if(++n==32){gp_render_draw(GP_RENDER_UI,font.title,vertices,4*n,indices,6*n);n=0;}
    }
    x+=gp_title_advance(c);
 }
 if(n)gp_render_draw(GP_RENDER_UI,font.title,vertices,4*n,indices,6*n);
}
void gp_settings_center(const char *str,float x,float y,float size,unsigned colour){
 gp_settings_text(str,x-text_width(str,size)/2,y,size,colour);
}
void gp_settings_arrow(float x,float y,int right,unsigned colour){gp_settings_text(right?">":"<",x,y,12,colour);}
void gp_settings_box(float x,float y,float w,float h,unsigned colour){box(x,y,w,h,colour);}
int gp_settings_cursor(float x,float y){
 uint32_t handle=MEM32(0x506404);if(!handle)return 1;
 float scale=xscale/1.25f;
 gp_engine_sprite cursor={0,0,32,32,(int)(sx+x*xscale-16*scale),(int)(sy+y*yscale-16*scale),
      (int)(32*scale),(int)(32*scale),{255,255,255,255}};
 return gp_native_engine_sprite_draw(handle,&cursor);
}
void gp_settings_scrollbar(float top,float height,int total,int visible,int first){
 float thumb=height*visible/total;
 box(GP_BAR_X,top,4,height,0x647783bd);
 box(GP_BAR_X-1,top+(total>visible?first*(height-thumb)/(total-visible):0),6,thumb,GP_INK_HOT);
}
int gp_settings_scroll_to(float y,float top,float height,int total,int visible){
 if(total<=visible)return 0;
 float thumb=height*visible/total;
 int first=(int)lroundf((y-top-thumb/2)*(total-visible)/(height-thumb));
 return first<0?0:first>total-visible?total-visible:first;
}
void gp_settings_layout(int width,int height){
 float scale=fminf(width/640.f,height/480.f);
 sx=(width-640*scale)/2;sy=(height-480*scale)/2;xscale=scale*640/GP_PAGE_W;yscale=scale*480/GP_PAGE_H;
}
int gp_settings_panel(int width,int height){
 gp_settings_layout(width,height);
 uint32_t backdrop=gp_frontend_settings_backdrop();
 if(backdrop){
    gp_render_vertex v[4];const uint32_t ix[]={0,1,2,0,2,3};
    rectangle(v,0,0,GP_PAGE_W,GP_PAGE_H,0,0,1,1,0xffffffff);
    gp_render_draw(GP_RENDER_UI,backdrop,v,4,ix,6);
 }else box(0,0,GP_PAGE_W,GP_PAGE_H,0x071321ff);
 return box(GP_PAGE_PLATE_X,GP_PAGE_PLATE_Y,GP_PAGE_PLATE_W,GP_PAGE_PLATE_H,0x061424b8);
}
static void row_draw(int row,float y){
 const GPGraphicsOption *o=&gp_graphics_options[row];
 int disabled=gp_graphics_disabled(&s.candidate,row);
 unsigned c=disabled?GP_INK_DIM:highlighted(row)?GP_INK_HOT:GP_INK;
 gp_settings_text(o->label,GP_LABEL_X,y,12,c);
 char label[96];gp_graphics_label(&s.candidate,row,label,sizeof label);
 if(o->high || row==GP_GRAPHICS_GAMMA){
    int value=gp_config_int(&s.candidate,o->section,o->key);
    int low=o->low,high=o->high;
    if(row==GP_GRAPHICS_GAMMA){low=-4;high=10;}
    else snprintf(label,sizeof label,row==GP_GRAPHICS_FOV?"%d":"%d%%",value);
    float pos=slider_left+SLIDER_WIDTH*(float)(value-low)/(high-low);
    box(slider_left,y+5,SLIDER_WIDTH,2,GP_INK_DIM);box(pos-2,y+1,4,10,c);
    gp_settings_text(label,GP_NUMBER_X,y,12,c);
 }else gp_settings_text(label,GP_VALUE_X,y,12,gp_graphics_value_available(&s.candidate,row)?c:GP_INK_DIM);
 gp_settings_arrow(GP_ARROW_LEFT,y,0,can_change(row,-1)?c:GP_INK_DIM);
 gp_settings_arrow(GP_ARROW_RIGHT,y,1,can_change(row,1)?c:GP_INK_DIM);
}
int gp_graphics_menu_draw(int width,int height){
 if(!s.active)return 1;
 if(!gp_settings_panel(width,height))return 0;
 if(s.gameplay){
    game_draw();
    return !s.pointer_inside||!s.focus||gp_settings_cursor(s.pointer_x,s.pointer_y);
 }
 gp_settings_title("GRAPHICS SETUP",11,0xffffffff);
 if(s.confirmation){
    char msg[64];int left=(int32_t)(s.deadline-SDL_GetTicks());
    snprintf(msg,sizeof msg,"Reverts in %d seconds",(left>0?left+999:0)/1000);
    gp_settings_center("Keep these display settings?",256,94,12,GP_INK);
    gp_settings_center(msg,256,120,12,GP_INK);
    gp_settings_text("Revert",147,166,12,s.row==CANCEL_ROW?GP_INK_HOT:GP_INK);
    gp_settings_text("Keep",321,166,12,s.row==OK_ROW?GP_INK_HOT:GP_INK);
 }else if(*s.message){
    char line[58];const char *p=s.message;float y=92;
    while(*p && y<200){size_t n=strlen(p);if(n>56){n=56;while(n && p[n]!=' ')--n;if(!n)n=56;}
       snprintf(line,sizeof line,"%.*s",(int)n,p);gp_settings_center(line,256,y,12,GP_INK);p+=n;while(*p==' ')++p;y+=16;}
    gp_settings_text("Back",GP_CANCEL_X,GP_FOOTER_Y,12,GP_INK_HOT);
 }else{
    row_draw(GP_GRAPHICS_PRESET,GP_PRESET_Y);
    for(int k=0;k<VISIBLE_ROWS;k++){int r=rows[s.first+k];float y=TRACK_TOP+k*GP_LIST_PITCH;
       if(r<0)gp_settings_center(r==DISPLAY_HEADING?"Display":r==ADVANCED_HEADING?"Advanced":"More",256,y,12,GP_INK_HOT);
       else row_draw(r,y);
    }
    gp_settings_scrollbar(TRACK_TOP,TRACK_HEIGHT,LIST_COUNT,VISIBLE_ROWS,s.first);
    gp_settings_text("Cancel",GP_CANCEL_X,GP_FOOTER_Y,12,highlighted(CANCEL_ROW)?GP_INK_HOT:GP_INK);
    gp_settings_text("OK",GP_OK_X,GP_FOOTER_Y,12,highlighted(OK_ROW)?GP_INK_HOT:GP_INK);
    /* Say why a HUD, Menus or Effects choice is greyed out while that row is highlighted
     * (docs/GRAPHICS-MENU.md#hd-presentation). */
    char hint[96];
    if(gp_graphics_hint(&s.candidate,s.pointer_mode?s.hover:s.row,hint,sizeof hint))
        gp_settings_center(hint,256,GP_FOOTER_Y,10,GP_INK_DIM);
    else if(gp_render_is_legacy() && strcmp(gp_config_string(&s.opened,"Graphics","AntiAliasing"),gp_config_string(&s.candidate,"Graphics","AntiAliasing")))
        gp_settings_center("Restart to apply MSAA",256,GP_FOOTER_Y,10,GP_INK_DIM);
 }
 return !s.pointer_inside || !s.focus || gp_settings_cursor(s.pointer_x,s.pointer_y);
}
void gp_graphics_menu_close(void){
 if(s.gameplay)s2_preview(0);
 if(s.ready)SDL_DelEventWatch(events,NULL);gp_native_engine_menu_cursor(0);gp_input_menu_pointer(0);if(font.title)gp_render_texture_release(font.title);if(font.texture)gp_render_texture_release(font.texture);memset(&font,0,sizeof font);s.ready=s.active=0;gp_render_menu_controls(0);
}
