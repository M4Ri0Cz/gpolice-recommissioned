#define _DEFAULT_SOURCE 1
/* Exercise the real chooser callbacks and the on-disk transaction. Host input
 * and the two enumerated pad handles are deterministic in this fixture. */
#include "../src/control_menu.c"
#include <assert.h>
#include <unistd.h>
#include "private_arena.h"
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static float mx,my;
static unsigned left,applies;
static uint8_t key_held;
static int captured_key,captured_mouse,captured_pad;
static char preview_id[64];
static const char id0[]="00000000000000000000000000000001-0";
static const char id1[]="00000000000000000000000000000002-0";
void gp_mouse_menu_native_pointer(int enabled){(void)enabled;}
int gp_menu_uses_gamepad(void){return 0;}
void gp_input_menu_pointer(int active){(void)active;}
void gp_render_menu_controls(int active){(void)active;}
void gp_native_engine_menu_cursor(uint32_t handle){(void)handle;}
void gp_input_discard_menu_events(void){}
void gp_input_snapshot(uint8_t out[256],unsigned *buttons,int *focus,unsigned *gen){
    memset(out,0,256);if(key_held)out[key_held]=1;*buttons=left;*focus=1;*gen=1;
}
int gp_settings_pointer(float *x,float *y,unsigned *buttons){*x=mx;*y=my;*buttons=left;return 1;}
int gp_settings_scroll_to(float y,float top,float h,int total_rows,int visible){
    (void)top;(void)h;return y>=200?total_rows-visible:0;
}
int gp_pad_devices(GPPadDevice *out,int size){
    const char *ids[]={id0,id1};
    for(int i=0;i<size && i<2;i++){snprintf(out[i].id,sizeof out[i].id,"%s",ids[i]);out[i].instance=i;}
    return 2;
}
int gp_pad_preview(const char *id){snprintf(preview_id,sizeof preview_id,"%s",id);return 1;}
void gp_pad_end_preview(void){preview_id[0]=0;}
void gp_binding_capture_begin(int pad){(void)pad;captured_key=captured_mouse=captured_pad=0;}
void gp_binding_capture_end(void){}
int gp_binding_capture_read(int *key,int *mouse,int *pad){
    *key=captured_key;*mouse=captured_mouse;*pad=captured_pad;return *key || *mouse || *pad;
}
static void apply(const GPConfig *c,void *context){(void)c;(void)context;applies++;}
static void click_at(float x,float y){
    mx=x;my=y;left=0;assert(gp_control_menu_tick()==1);left=1;gp_control_menu_tick();left=0;
    if(gp_control_menu_active())gp_control_menu_tick();
}
static void check_debug_heading(void){
    int header=debug_heading();
    assert(action_at(header-1)==GP_PageDown && action_at(header+1)==GP_FreeCamera);
    ui.first=header-FIRST-3;
    ui.row=header-1;
    click_at(363,TOP+3*HEIGHT+10);
    assert(!ui.capture && ui.row==header-1);
    key_held=208;gp_control_menu_tick();assert(ui.row==header+1);
    key_held=200;gp_control_menu_tick();assert(ui.row==header-1);
    key_held=0;gp_control_menu_tick();
    ui.first=0;
}
static void open_page(void){left=0;assert(gp_control_menu_tick()==1);gp_control_menu_tick();}
static void check_style(const char *style){
    char path[4096];const char *private_temp=getenv("TMPDIR");int temporary_n=snprintf(path,sizeof path,"%s/gp-native-control-menu-XXXXXX",private_temp?private_temp:".");assert(temporary_n>0&&(size_t)temporary_n<sizeof path);int fd=mkstemp(path);assert(fd>=0);
    FILE *f=fdopen(fd,"w");assert(f);
    fprintf(f,"[Native]\nConfigVersion=2\n[Frontend]\nStyle=%s\n",style);fclose(f);
    gp_control_menu_configure(path,apply);open_page();check_debug_heading();
    click_at(363,TOP+GP_Fire*HEIGHT+11);assert(ui.capture);
    captured_mouse=259;gp_control_menu_tick();
    assert(!ui.capture && gp_config_int(&ui.draft,"MouseBindings","Fire")==259);
    click_at(468,208);assert(ui.first==total()-VISIBLE);
    click_at(363,TOP+(VISIBLE-1)*HEIGHT+10);assert(ui.capture);
    captured_mouse=11;gp_control_menu_tick();
    assert(gp_config_int(&ui.draft,"DebugMouse","DemoPointer")==11);
    click_at(325,34);check_debug_heading();click_at(447,TOP+10);click_at(447,TOP+10);assert(!strcmp(preview_id,id1));
    assert(gp_config_int(&ui.draft,"Controller","Vibration"));
    click_at(250,TOP+4*HEIGHT+10);
    click_at(415,230);assert(!ui.active && !*preview_id);
    GPConfig saved;assert(!gp_config_read(&saved,path,NULL,0));
    assert(!strcmp(gp_config_string(&saved,"Frontend","Style"),style));
    assert(!strcmp(gp_config_string(&saved,"Controller","Device"),id1));
    assert(!gp_config_int(&saved,"Controller","Vibration"));
    assert(gp_config_int(&saved,"MouseBindings","Fire")==259);
    assert(gp_config_int(&saved,"DebugMouse","DemoPointer")==11);
    unsigned before=applies;open_page();click_at(202,230);
    assert(gp_config_int(&ui.draft,"MouseBindings","Fire")==1);
    click_at(52,230);assert(!ui.active && applies==before);
    assert(!gp_config_read(&saved,path,NULL,0) && gp_config_int(&saved,"MouseBindings","Fire")==259);
    /* A sparse single-trigger configuration keeps its implicit cycling keys
     * through a pad edit and can then restore the full two-trigger layout. */
    f=fopen(path,"a");assert(f);fputs("\n[PadMap]\nScan = 3\n",f);fclose(f);
    open_page();click_at(325,34);
    assert(!gp_config_int(&ui.draft,"PadMap","FireSecondary"));
    assign(GP_Scan,PAD,4);
    click_at(415,230);
    assert(!gp_config_read(&saved,path,NULL,0));
    assert(gp_config_int(&saved,"PadMap","WeaponSelectUp")==73);
    assert(gp_config_int(&saved,"PadMap","WeaponSelectDown")==0);
    open_page();click_at(325,34);click_at(202,230);click_at(415,230);
    assert(!gp_config_read(&saved,path,NULL,0));
    assert(gp_config_int(&saved,"Controller","Vibration"));
    assert(gp_config_int(&saved,"PadMap","FireSecondary")==73);
    assert(gp_config_int(&saved,"PadMap","WeaponSelectUp")==15);
    assert(gp_config_int(&saved,"PadMap","WeaponSelectDown")==14);
    assert(!strcmp(gp_config_string(&saved,"Controller","Device"),id1));
    unlink(path);
}
int main(void){
    gp_test_arena_begin(0x600000);
    char label[32];gp_mouse_label(1,label,sizeof label);assert(!strcmp(label,"Left Click"));
    gp_mouse_label(2,label,sizeof label);assert(!strcmp(label,"Right Click"));
    check_style("original");check_style("recommissioned");
    gp_test_arena_end(0x600000);
    puts("Both menu styles: mouse OK/Cancel, extra buttons, debug wheel, device selection and persistence passed.");
}

#ifdef _WIN32
/* Rendering is outside this deterministic input/persistence fixture. */
int gp_settings_panel(int w,int h){abort();}
void gp_settings_title(const char *text,float y,unsigned c){abort();}
void gp_settings_center(const char *text,float x,float y,float s,unsigned c){abort();}
void gp_settings_text(const char *text,float x,float y,float s,unsigned c){abort();}
void gp_settings_arrow(float x,float y,int right,unsigned c){abort();}
void gp_settings_scrollbar(float top,float h,int count,int visible,int first){abort();}
int gp_settings_cursor(float x,float y){abort();}
int gp_pad_preview_instance(void){abort();}
int gp_sdl_scancode(int original){abort();}
#endif
