#include "host_path_io.h"
/* Source-level C032/C052/C055 Mouse setup restoration. The original screen,
 * hit testing, slider, binding capture, popups and CFG writer remain in use. */
#include "win32hle.h"
#include "mouse_menu.h"
#include "config_store.h"
#include "mouse_menu_layout.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static GPConfig accepted,opened;
static char path[4096],last_error[512];
static GPMouseMenuApply apply;static void *apply_context;
static unsigned selector_keys[14],selector_saved[14],keyboard[14],saved[14],initial[14],bindings[16];
static unsigned selector_controller;
static int ready,session,committed,finished,defaults_requested,selector_entered,settings_entered;
static float initial_sensitivity;
static FILE *trace;
static uint32_t traced_ui[2][14];static unsigned traced_ui_ready;
static uint32_t saved_bottom_rectangles[3][4];static int rectangles_entered;
static const char *actions[16]={"PitchDown","PitchUp","TurnLeft","TurnRight","Fire","IncreaseThrust",
    "DecreaseThrust","Airbrake","Scan","HoverUp","HoverDown","ChangeView","WeaponSelectUp","WeaponSelectDown","StrafeLeft","StrafeRight"};
static unsigned *keys(void){return hle_ptr(MEM32(0x5009b4));}
static float sensitivity(void){float value;memcpy(&value,hle_ptr(0x504fcf),4);return value;}
static void set_sensitivity(float value){memcpy(hle_ptr(0x504fcf),&value,4);}
static void event(const char *name) {
    if(trace){fprintf(trace,"mouse_menu %s controller=%x session=%d committed=%d\n",name,MEM32(0x506d48),session,committed);fflush(trace);}
}
static void trace_ui(unsigned after) {
    if(!trace)return;
    uint32_t values[14]={MEM32(0x506ef0),MEM32(0x506f04),MEM32(0x505318),MEM16(0x50694e),
        0,MEM8(0x504fd3),MEM32(0x506d50),MEM32(0x5052e4),MEM32(0x506ee4),MEM32(0x506d48),
        MEM8(0x506953),MEM32(0x5052fc),MEM32(0x5052ec),MEM32(0x5052f0)};
    memcpy(values+4,hle_ptr(0x504fcf),4);
    if((traced_ui_ready&(1u<<after))&&!memcmp(values,traced_ui[after],sizeof values))return;
    memcpy(traced_ui[after],values,sizeof values);traced_ui_ready|=1u<<after;
    fprintf(trace,"mouse_ui %s row=%u hot=%u flags=%08x raw=%04x sensitivity=%.3f reverse=%u mode=%u device=%u active=%u controller=%x selected=%u capture=%u cursor=%u,%u\n",
        after?"after":"before",values[0],values[1],values[2],values[3],(double)sensitivity(),values[5],values[6],values[7],values[8],values[9],values[10],values[11],values[12],values[13]);
    fflush(trace);
}
static void unique(unsigned values[16]) {
    unsigned seen=0;for(unsigned i=0;i<16;++i){unsigned v=values[i];
        if(v>10||(v&&(seen&(1u<<v))))values[i]=0;else if(v)seen|=1u<<v;}
}
static unsigned scan(const char *token) {
    if(!strcmp(token,"KEY_NONE"))return 255;
    uint32_t table=MEM32(0x504d40);if(!table)return 255;
    for(unsigned i=0;i<119;++i){uint32_t at;memcpy(&at,hle_ptr(table+i*5),4);if(!at)continue;
        const char *p=hle_ptr(at);while(*p==' ')++p;size_t n=strcspn(p," \t\r\n");
        if(n==strlen(token)&&!memcmp(p,token,n))return MEM8(table+i*5+4);}
    return 255;
}
static void sanitize(unsigned values[14]) {
    if(!gp_config_int(&accepted,"Strafe","Enabled"))return;
    unsigned left=scan(gp_config_string(&accepted,"Strafe","Left")),right=scan(gp_config_string(&accepted,"Strafe","Right"));
    for(unsigned i=0;i<14;++i)if((left!=255&&values[i]==left)||(right!=255&&values[i]==right))values[i]=255;
}
void gp_mouse_menu_configure(const char *location,const GPConfig *config,GPMouseMenuApply callback,void *context) {
    if(rectangles_entered)memcpy(hle_ptr(0x506314),saved_bottom_rectangles,sizeof saved_bottom_rectangles);
    rectangles_entered=0;ready=session=committed=finished=defaults_requested=selector_entered=settings_entered=0;last_error[0]=0;traced_ui_ready=0;
    if(trace){fclose(trace);trace=NULL;}
    if(!location||!config||strlen(location)>=sizeof path)return;
    strcpy(path,location);accepted=*config;apply=callback;apply_context=context;ready=1;
    char *log=gp_host_getenv_path("GP_MENU_LOG");if(log&&*log)trace=gp_host_fopen(log,"a");free(log);
}
int gp_mouse_menu_available(void){return ready;}
static int native_pointer;
void gp_mouse_menu_native_pointer(int enabled){native_pointer=enabled;}
int gp_mouse_menu_pointer_activity(int dx,int dy,unsigned button_edge){return (session||native_pointer)&&(dx||dy||button_edge);}
const char *gp_mouse_menu_error(void){return last_error;}
void gp_mouse_menu_controller_before(void) {
    if(!ready)return;
    selector_entered=1;selector_controller=MEM32(0x506d48);
    if(selector_controller==0xe0)sanitize(keys());
    sanitize(hle_ptr(0x52cd80));
    memcpy(selector_keys,keys(),sizeof selector_keys);memcpy(selector_saved,hle_ptr(0x52cd80),sizeof selector_saved);
}
void gp_mouse_menu_controller_after(void) {
    if(!ready||!selector_entered)return;
    selector_entered=0;
    if(MEM32(0x506d48)==0xe1){memcpy(keys(),selector_controller==0xe2?selector_saved:selector_keys,sizeof selector_keys);memcpy(hle_ptr(0x52cd80),selector_saved,sizeof selector_saved);}
}
void gp_mouse_menu_settings_before(void) {
    if(!ready)return;
    trace_ui(0);
    settings_entered=1;
    if(!session&&MEM32(0x506d48)==0xe0){sanitize(keys());sanitize(hle_ptr(0x52cd80));sanitize(hle_ptr(0x52cdb8));}
    if(!session&&MEM32(0x506d48)==0xe1) {
        session=1;committed=finished=defaults_requested=0;opened=accepted;
        if(gp_config_read(&opened,path,last_error,sizeof last_error))fprintf(stderr,"[mouse-menu] %s\n",last_error);
        for(unsigned i=0;i<16;++i)bindings[i]=gp_config_int(&opened,"MouseBindings",actions[i]);
        unique(bindings);
        memcpy(keyboard,keys(),sizeof keyboard);memcpy(saved,hle_ptr(0x52cd80),sizeof saved);memcpy(initial,keyboard,sizeof initial);
        for(unsigned i=4;i<14;++i)if(bindings[i]>=1&&bindings[i]<=3)initial[i]=0xef+bindings[i];
        memcpy(hle_ptr(0x52cdb8),initial,sizeof initial);
        unsigned sx=gp_config_int(&opened,"Mouse","SensitivityX");if(sx<50)sx=50;if(sx>150)sx=150;
        initial_sensitivity=sx/100.0f;set_sensitivity(initial_sensitivity);MEM8(0x504fd3)=gp_config_int(&opened,"Mouse","InvertY");event("begin");
    }
    if(session){
        MEM32(0x506d48)=0xe1;memcpy(keys(),initial,sizeof initial);
        /* The hidden OEM table's final entries do not match its own drawn
         * labels; its seventeenth entry overlaps the next screen's table.
         * Borrow corrected layout data only during this menu callback. */
        if(!rectangles_entered){memcpy(saved_bottom_rectangles,hle_ptr(0x506314),sizeof saved_bottom_rectangles);rectangles_entered=1;}
        memcpy(hle_ptr(0x506314),gp_mouse_bottom_rectangles,sizeof gp_mouse_bottom_rectangles);
    }
}
void gp_mouse_menu_settings_after(void) {
    if(!ready||!settings_entered)return;
    trace_ui(1);
    if(rectangles_entered){memcpy(hle_ptr(0x506314),saved_bottom_rectangles,sizeof saved_bottom_rectangles);rectangles_entered=0;}
    settings_entered=0;if(!session)return;
    memcpy(keys(),keyboard,sizeof keyboard);memcpy(hle_ptr(0x52cd80),saved,sizeof saved);MEM32(0x5324b8)=0xe0;
    if(finished){MEM32(0x506d48)=0xe0;session=finished=0;}
}
void gp_mouse_menu_commit(void){if(session){committed=1;event("accept");}}
int gp_mouse_menu_defaults(void) {
    if(!session)return 0;
    defaults_requested=1;
    unsigned defaults[14];memcpy(defaults,keyboard,sizeof defaults);defaults[4]=0xf0;defaults[8]=0xf1;
    memcpy(hle_ptr(0x52cd80),defaults,sizeof defaults);set_sensitivity(1);MEM8(0x504fd3)=0;event("defaults");return 1;
}
static int persist(const unsigned candidate[16]) {
    GPConfigChange changes[16];char numbers[16][24];size_t count=0;
    changes[count++]=(GPConfigChange){"Mouse","Enabled","true"};
    float displayed=sensitivity();if(!isfinite(displayed)){snprintf(last_error,sizeof last_error,"invalid native sensitivity");return 0;}
    if(defaults_requested||displayed!=initial_sensitivity) {
        unsigned percent=displayed<=.5f?50:displayed>=1.5f?150:(unsigned)(displayed*100+.5f);
        snprintf(numbers[count],24,"%u",percent);changes[count]=(GPConfigChange){"Mouse","SensitivityX",numbers[count]};++count;
        snprintf(numbers[count],24,"%u",percent);changes[count]=(GPConfigChange){"Mouse","SensitivityY",numbers[count]};++count;
    }
    const char *inverted=MEM8(0x504fd3)?"true":"false";
    if(defaults_requested||gp_config_int(&opened,"Mouse","InvertY")!=!!MEM8(0x504fd3))changes[count++]=(GPConfigChange){"Mouse","InvertY",inverted};
    for(unsigned i=4;i<16;++i)if(defaults_requested||candidate[i]!=bindings[i]) {
        snprintf(numbers[count],24,"%u",candidate[i]);changes[count]=(GPConfigChange){"MouseBindings",actions[i],numbers[count]};++count;
    }
    GPConfig merged;if(gp_config_store(path,&opened,changes,count,&merged,last_error,sizeof last_error))return 0;
    accepted=merged;if(apply)apply(&accepted,apply_context);return 1;
}
void gp_mouse_menu_save(void) {
    if(!ready)return;
    if(!session){if(MEM32(0x506d48)==0xe0){sanitize(keys());sanitize(hle_ptr(0x52cd80));sanitize(hle_ptr(0x52cdb8));}return;}
    unsigned candidate[16],candidate_keys[14];memcpy(candidate,bindings,sizeof candidate);memcpy(candidate_keys,keyboard,sizeof candidate_keys);
    if(defaults_requested)memset(candidate,0,sizeof candidate);
    unsigned *work=hle_ptr(0x52cdb8);
    if(committed) {
        for(unsigned i=4;i<14;++i) {
            unsigned code=work[i];if(code==initial[i]&&!defaults_requested)continue;
            candidate[i]=(code>=0xf0&&code<=0xf2)?code-0xef:0;
            if(code!=initial[i]&&code>0&&code<0xe0)candidate_keys[i]=code;
        }
        /* Native defaults include wheel cycling, beyond the OEM three-button UI. */
        if(defaults_requested){
            if(work[12]==keyboard[12])candidate[12]=9;
            if(work[13]==keyboard[13])candidate[13]=10;
        }
        unique(candidate);sanitize(candidate_keys);
        if(persist(candidate)) {
            memcpy(bindings,candidate,sizeof bindings);memcpy(keyboard,candidate_keys,sizeof keyboard);memcpy(saved,candidate_keys,sizeof saved);event("saved");
        } else {fprintf(stderr,"[mouse-menu] Save rejected; accepted settings retained: %s\n",last_error);event("save_failed");}
    } else event("cancel");
    memcpy(keys(),keyboard,sizeof keyboard);memcpy(hle_ptr(0x52cd80),saved,sizeof saved);memcpy(hle_ptr(0x52cdb8),keyboard,sizeof keyboard);
    MEM32(0x506d48)=MEM32(0x5324b8)=0xe0;finished=1;
}
