#include "host_path_io.h"
/* Native adaptation of the user's C026/C053/C054/C055 mod controls.
 * Original keyboard decoding/physics remain compiled OEM routines; these
 * explicit hooks supply the already-established mouse displacement behavior. */
#include "win32hle.h"
#include "controls.h"
#include "demo_tools.h"
#include "camera_tools.h"
#include "render/shadows/native_shadow_live.h"
#include "render/native_render.h"
#include "input_host.h"
#include "bindings.h"
#include "controller_weapons.h"
#include "controls_mouse_math.h"
#include "controls_wheel.h"
#include "controls_strafe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int configured,enabled,invert,buttons_enabled,capture_flight=1;
static unsigned sensitivity_x=100,sensitivity_y=100,interval=180;
static unsigned bindings[16],strafe_enabled;
static char left_token[48]="KEY_Q",right_token[48]="KEY_E";
static unsigned left_scan=255,right_scan=255,strafe_ready;
static unsigned blocked,was_active,skip_ready,old_generation,last_serial;
static int64_t remainder_x,remainder_y;
static struct gp_wheel_state wheel,horizontal_wheel;
static uint8_t extra_blocked[32];
static struct gp_input_sample sample;
static uint32_t none_string;
static const unsigned masks[14]={0x400,0x1000,1,2,0x10,0x100,0x20,4,0x80,0x40,8,0x2000,0x8000,0x10000};
static FILE *trace;

static struct {
    uint32_t player, primary, secondary[6];
    int32_t hull;
} feedback;

static void reset_feedback(void) {
    if(feedback.player)gp_input_controller_rumble(0,0);
    feedback.player=0;
}

static void sample_feedback(int flight) {
    uint32_t player=MEM32(0x531314), primary, secondary[6];
    int32_t hull;
    /* The original weapon dispatcher stamps these cooldowns on discharge.
     * The adjacent support-request and recharge clocks are separate. */
    if(!flight || !player || player>UINT32_MAX-0x1f7 ||
       !hle_vm_read(player+0x1f3,&hull,sizeof hull) ||
       !hle_vm_read(player+0x19f,&primary,sizeof primary) ||
       !hle_vm_read(player+0x1af,secondary,sizeof secondary)) {
        reset_feedback();
        return;
    }
    if(player!=feedback.player)reset_feedback();
    else if(hull<feedback.hull)gp_input_controller_rumble(50000,150);
    else if(memcmp(secondary,feedback.secondary,sizeof secondary))gp_input_controller_rumble(30000,100);
    else if(primary!=feedback.primary)gp_input_controller_rumble(14000,45);
    feedback.player=player;
    feedback.hull=hull;
    feedback.primary=primary;
    memcpy(feedback.secondary,secondary,sizeof secondary);
}

void gp_controls_init(const char *save) {
    char path[4096];if(snprintf(path,sizeof path,"%s/.native-controls.ini",save)>=(int)sizeof path)hle_fatal("Controls path too long");
    FILE *f=gp_host_fopen(path,"r");if(!f)return;
    char line[160],key[80],value[80];unsigned version=0;
    while(fgets(line,sizeof line,f)) {
        if(sscanf(line,"%79[^=]=%79s",key,value)!=2)continue;
        unsigned v=(unsigned)strtoul(value,NULL,10);
        if(!strcmp(key,"Version"))version=v;
        else if(!strcmp(key,"Enabled"))enabled=!!v;
        else if(!strcmp(key,"InvertY"))invert=!!v;
        else if(!strcmp(key,"Buttons"))buttons_enabled=!!v;
        else if(!strcmp(key,"CaptureFlightMouse"))capture_flight=!!v;
        else if(!strcmp(key,"SensitivityX"))sensitivity_x=v>=1&&v<=400?v:100;
        else if(!strcmp(key,"SensitivityY"))sensitivity_y=v>=1&&v<=400?v:100;
        else if(!strcmp(key,"WheelStepMilliseconds"))interval=v>=60&&v<=500?v:180;
        else if(!strcmp(key,"StrafeEnabled"))strafe_enabled=!!v;
        else if(!strcmp(key,"StrafeLeft"))snprintf(left_token,sizeof left_token,"%.47s",value);
        else if(!strcmp(key,"StrafeRight"))snprintf(right_token,sizeof right_token,"%.47s",value);
        else {unsigned i;char extra;if(sscanf(key,"Button%u%c",&i,&extra)==1&&i<16)bindings[i]=v<=10?v:0;}
    }
    fclose(f);if(version!=1)hle_fatal("Unsupported imported controls version %u",version);
    unsigned used=0;for(unsigned i=0;i<16;i++) {if(bindings[i]&&(used&(1u<<bindings[i])))bindings[i]=0;else used|=1u<<bindings[i];}
    gp_input_capture_flight(capture_flight);
    configured=1;none_string=hle_guest_strdup(" KEY_NONE\n");
    char *log=gp_host_getenv_path("GP_CONTROLS_LOG");if(log&&*log)trace=gp_host_fopen(log,"a");free(log);
    fprintf(stderr,"[controls] Imported mod profile: mouse %s, sensitivity %u/%u, invert %d, strafe %s\n",enabled?"on":"off",sensitivity_x,sensitivity_y,invert,strafe_enabled?"on":"off");
}
void gp_controls_configure(const GPConfig *config) {
    enabled=gp_config_int(config,"Mouse","Enabled");
    invert=gp_config_int(config,"Mouse","InvertY");
    buttons_enabled=gp_config_int(config,"Mouse","Buttons");
    capture_flight=gp_config_int(config,"Mouse","CaptureFlightMouse");
    sensitivity_x=gp_config_int(config,"Mouse","SensitivityX");
    sensitivity_y=gp_config_int(config,"Mouse","SensitivityY");
    interval=gp_config_int(config,"Mouse","WheelStepMilliseconds");
    strafe_enabled=gp_config_int(config,"Strafe","Enabled");strafe_ready=0;
    snprintf(left_token,sizeof left_token,"%s",gp_config_string(config,"Strafe","Left"));
    snprintf(right_token,sizeof right_token,"%s",gp_config_string(config,"Strafe","Right"));
    static const char *names[]={"PitchDown","PitchUp","TurnLeft","TurnRight","Fire","IncreaseThrust","DecreaseThrust","Airbrake","Scan","HoverUp","HoverDown","ChangeView","WeaponSelectUp","WeaponSelectDown","StrafeLeft","StrafeRight"};
    uint8_t used[GP_MOUSE_MAX+1]={0};
    for(unsigned i=0;i<16;i++) {
        bindings[i]=gp_config_int(config,"MouseBindings",names[i]);
        if(bindings[i]&&used[bindings[i]]) {
            fprintf(stderr,"[controls] Duplicate mouse binding %s suppressed\n",names[i]);bindings[i]=0;
        } else used[bindings[i]]=1;
    }
    if(!none_string)none_string=hle_guest_strdup(" KEY_NONE\n");
    gp_input_capture_flight(capture_flight);
    configured=1;
    gp_controls_menu();
    fprintf(stderr,"[controls] Native INI: mouse %s, sensitivity %u/%u, invert %d, strafe %s\n",enabled?"on":"off",sensitivity_x,sensitivity_y,invert,strafe_enabled?"on":"off");
}
int gp_controls_decode_none(uint32_t token,uint32_t table,uint32_t count) {
    if(!configured||count!=119||!table||table!=MEM32(0x504d40)||!token)return 0;
    const char *p=hle_ptr(token);if(strncmp(p,"KEY_NONE",8))return 0;
    for(unsigned i=8;i<80;i++){if(!p[i])return 1;if(!strchr(" \t\r\n",p[i]))return 0;}
    return 0;
}
uint32_t gp_controls_encode_none(uint32_t fallback,uint32_t scan,uint32_t end,uint32_t count) {
    return configured&&(scan&255)==255&&count==119&&MEM32(0x504d40)&&end==MEM32(0x504d40)+119*5?none_string:fallback;
}
static unsigned resolve_scan(const char *token) {
    uint32_t table=MEM32(0x504d40);if(!table)return 255;
    for(unsigned i=0;i<119;i++) {
        uint32_t address;memcpy(&address,hle_ptr(table+i*5),sizeof address);
        const char *p=hle_ptr(address);while(*p==' ')++p;
        size_t n=strcspn(p," \t\r\n");if(n==strlen(token)&&!memcmp(p,token,n))return MEM8(table+i*5+4);
    }
    return 255;
}
void gp_controls_poll(uint32_t result) {
    gp_input_last_mouse(&sample);
    sample.valid=sample.valid && !result && sample.serial!=last_serial;
    last_serial=sample.serial;
    if(sample.x < -4096||sample.x>4096||sample.y < -4096||sample.y>4096)sample.x=sample.y=0;
}
void gp_controls_menu(void) {
    reset_feedback();
    gp_camera_tools_menu();
    gp_native_shadow_debug_suspend();
    gp_input_controller_actions(0,0);
    gp_woj_weapon_actions(0,0);
    if(!configured)return;
    was_active=skip_ready=0;sample.valid=0;remainder_x=remainder_y=0;gp_wheel_reset(&wheel);gp_wheel_reset(&horizontal_wheel);
    gp_controls_strafe_menu();
}
static unsigned mouse_mask(unsigned pressed,unsigned event,unsigned horizontal,unsigned start,unsigned end) {
    unsigned result=0;for(unsigned i=start;i<end;i++) {
        unsigned v=bindings[i];int down=0;
        if(v && v<=8)down=(pressed>>(v-1))&1u;
        else if(v>=9 && v<=12)down=v==event || v==horizontal;
        else if(v>12 && v<=GP_MOUSE_MAX) {
            unsigned index=v-5, bit=1u<<(index%8);
            down=sample.valid && (sample.extra_buttons[index/8]&~extra_blocked[index/8]&bit);
        }
        if(down)result|=i<14?masks[i]:1u<<(i-14);
    }return result;
}
/* The original pause list queries the configured pitch keys directly through
 * 0x48373c: pitch-down decrements the list, pitch-up increments it. Select
 * physical arrows at those four call sites without altering flight bindings,
 * the original key-edge/repeat routine, or the rest of the action mask. */
uint32_t gp_controls_pause_key(uint32_t original,int down) {
    return configured && MEM32(0x5324b8)==0xe0 && MEM32(0x532494)
        ? (down?0xd0u:0xc8u) : original;
}
void gp_controls_apply(uint32_t output) {
    if(!configured)return;
    uint8_t keys[256];unsigned held=0,generation;int focused;
    gp_input_snapshot(keys,&held,&focused,&generation);
    uint8_t tool_keys[256];memcpy(tool_keys,keys,sizeof tool_keys);gp_input_debug_keys(tool_keys,0);
    if(gp_demo_tools_mode()==2){
        reset_feedback();
        gp_woj_weapon_actions(0,0);
        gp_demo_tools_live_input(output,tool_keys,&sample,focused,generation);
        sample.valid=0;return;
    }
    gp_demo_tools_hotkeys(tool_keys,focused,generation);
    if(!strafe_ready&&MEM32(0x504d40)) {
        left_scan=resolve_scan(left_token);right_scan=resolve_scan(right_token);
        if(left_scan==1||left_scan==28||left_scan==156||left_scan>=224)left_scan=255;
        if(right_scan==1||right_scan==28||right_scan==156||right_scan>=224||right_scan==left_scan)right_scan=255;
        gp_controls_strafe_configure(strafe_enabled,left_scan,right_scan);strafe_ready=1;
    }
    uint32_t mask=MEM32(output),gate=MEM32(0x5324ac);
    int keyboard=MEM32(0x5324b8)==0xe0;
    int active=keyboard&&(gate&1)&&!(gate&0x3fe0)&&!MEM32(0x532494)&&!(mask&0x800)&&focused;
    int skip=keyboard&&(gate&1)&&(gate&0xf00)&&!(gate&0x30e0)&&!MEM32(0x532494)&&!(mask&0x800)&&focused;
    unsigned controller_mask=gp_input_controller_actions(active,skip);
    if(generation!=old_generation) {
        reset_feedback();
        was_active=skip_ready=0;sample.valid=0;old_generation=generation;
        gp_controls_strafe_menu();
        gp_woj_weapon_actions(0,0);
    }
    gp_native_shadow_debug_input(!!(tool_keys[0x3e]&0x80),active,generation);
    if(gp_camera_tools_input(&mask,tool_keys,&sample,focused,generation)) {
        reset_feedback();
        if(trace) {
            struct gp_camera_tools_status status;gp_camera_tools_status(&status);
            fprintf(trace,"camera t=%u active=%d hud=%d speed=%u fov=%u position=%.0f,%.0f,%.0f heading=%u pitch=%d\n",hle_ticks_ms(),status.active,status.hud_visible,status.speed,status.fov_degrees,status.position[0],status.position[1],status.position[2],MEM16(0x5095b4),(int16_t)MEM16(0x5095b6));fflush(trace);
        }
        gp_woj_weapon_actions(0,0);
        blocked=held;was_active=skip_ready=0;remainder_x=remainder_y=0;
        gp_wheel_reset(&wheel);gp_wheel_reset(&horizontal_wheel);gp_controls_strafe_menu();
        MEM32(output)=MEM32(0x50b028)=mask;sample.valid=0;return;
    }
    sample_feedback(active && !MEM32(0x53256c) && !MEM32(0x509e64) && !gp_camera_tools_timestopped());
    if(!sample.valid) {was_active=skip_ready=0;}
    unsigned pressed=0,event=0,horizontal=0;int yaw=0,pitch=0;
    if(enabled&&keyboard) {
        if((active&&was_active)||(skip&&skip_ready)) {
            blocked&=sample.buttons;pressed=sample.buttons&~blocked;
            for(unsigned i=0;i<sizeof extra_blocked;i++)extra_blocked[i]&=sample.extra_buttons[i];
            if(buttons_enabled) {
                unsigned pulse=gp_wheel_step(&horizontal_wheel,sample.wheel_x,hle_ticks_ms(),interval);
                horizontal=pulse==9?12:pulse==10?11:0;
            }
            if(buttons_enabled)event=gp_wheel_step(&wheel,sample.wheel,hle_ticks_ms(),interval);
        } else {
            memcpy(extra_blocked,sample.extra_buttons,sizeof extra_blocked);
            blocked=held;remainder_x=remainder_y=0;gp_wheel_reset(&wheel);gp_wheel_reset(&horizontal_wheel);
        }
        if(active&&was_active) {
            if(!(mask&3))yaw=gp_mouse_angle(sample.x,sensitivity_x,&remainder_x);else remainder_x=0;
            if(!(mask&0x1400))pitch=gp_mouse_angle(invert?-sample.y:sample.y,sensitivity_y,&remainder_y);else remainder_y=0;
            MEM16(0x5095b4)=(uint16_t)(MEM16(0x5095b4)+yaw);
            MEM16(0x5095b6)=(uint16_t)gp_mouse_pitch((int16_t)MEM16(0x5095b6),pitch,&remainder_y);
            if(buttons_enabled)mask|=mouse_mask(pressed,event,horizontal,0,14);
        } else if(skip&&skip_ready&&buttons_enabled)mask|=mouse_mask(pressed,event,horizontal,0,14)&0x10;
        MEM32(0x509e5c)=MEM32(0x50afec)=MEM32(0x50aff0)=0;
        if(active)MEM32(0x50b004)=0;
    }
    unsigned strafe_mouse=buttons_enabled?mouse_mask(pressed,event,horizontal,14,16):0;
    int pad_yaw,pad_pitch;
    gp_input_controller_look(&pad_yaw,&pad_pitch);
    if(active) {
        if(!((mask|controller_mask)&3))MEM16(0x5095b4)=(uint16_t)(MEM16(0x5095b4)+pad_yaw);
        if(!((mask|controller_mask)&0x1400) && pad_pitch) {
            int64_t ignored=0;
            MEM16(0x5095b6)=(uint16_t)gp_mouse_pitch((int16_t)MEM16(0x5095b6),pad_pitch,&ignored);
        }
    }
    mask|=controller_mask & ~GP_PAD_EXTENSIONS;
    mask|=gp_woj_weapon_actions(controller_mask,active && !skip);
    unsigned pad_strafe=(controller_mask & GP_PAD_STRAFE_LEFT ? 1u : 0u) |
                        (controller_mask & GP_PAD_STRAFE_RIGHT ? 2u : 0u);
    gp_controls_strafe_input(&mask,keys,pad_strafe,strafe_mouse,sample.valid,focused,active);
    MEM32(output)=MEM32(0x50b028)=mask;
    if(trace&&(sample.x||sample.y||sample.wheel||pressed||(mask&0x3fff)||!active)) {
        fprintf(trace,"input t=%u active=%d skip=%d valid=%u raw=%d,%d buttons=%u wheel=%u mask=%x step=%d,%d heading=%u pitch=%d\n",hle_ticks_ms(),active,skip,sample.valid,sample.x,sample.y,pressed,event,mask,yaw,pitch,MEM16(0x5095b4),(int16_t)MEM16(0x5095b6));fflush(trace);
    }
    was_active=active&&sample.valid;skip_ready=skip&&sample.valid;sample.valid=0;
}
