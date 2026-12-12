/* DirectInput 5 ANSI mouse/keyboard host. An optional SDL GameController maps
 * through those OEM devices; joystick/force-feedback formats stay unsupported. */
#include "win32hle.h"
#include "input_host.h"
#include "bindings.h"
#include <SDL2/SDL.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#endif

#define BAD 0x80070057u
#define UNSUPPORTED 0x80004001u
#define NOTACQUIRED 0x8007000cu
#define INPUTLOST 0x8007001eu
#define ACQUIRED 0x800700aau
#define OTHERAPPHASPRIO 0x80070005u
#define MAX_DEVICES 16
#define MAX_EVENTS 1024
typedef struct { uint32_t offset, data, ticks, sequence; } event_t;
typedef struct {
    uint32_t self, kind, format, coop, hwnd, capacity;
    int acquired, lost, overflow;
    uint8_t buttons[256]; int32_t axis[3],wheel_x;
    double wheel_fraction[2];
    event_t queue[MAX_EVENTS]; uint32_t rd, count;
} device_t;
static device_t devices[MAX_DEVICES];
static uint32_t vt_input, vt_device, sequence, event_clock_offset;
static SDL_mutex *input_mutex;
#ifdef _WIN32
typedef struct {
    SDL_Joystick *device;
    uint32_t hwnd, joy_id, period, last_poll;
    int changed_only, x, y, z;
    uint32_t buttons;
} joy_capture_t;
static joy_capture_t joy_capture[2];
#endif
static uint8_t host_keys[256], host_buttons[256];
static uint8_t controller_keys[256];
static SDL_GameController *controller;
static SDL_JoystickID controller_id=-1;
enum pad_profile { PAD_CUSTOM, PAD_WOJ, PAD_WOJ_ANALOG2, PAD_MODERN };
static const char *const profile_names[] = {"custom", "weapons-of-justice", "weapons-of-justice-analog2", "modern"};
static struct {
    enum pad_profile profile;
    int enabled, rescan, invert_pitch, deadzone, counts_per_second;
    int vibration, last_input_pad, rumbling;
    int button[10];
    uint32_t last_ms;
    uint32_t previous_actions, blocked_buttons;
    int rearm, movie_start, movie_active;
    unsigned blocked_axes;
    int look[2];
    int flight_mode;
    int64_t axis_remainder[2];
} pad;
static int host_foreground=1;
static int movie_input_trace_enabled=-1;
static int movie_input_trace(void) {
    if(movie_input_trace_enabled<0) {
        const char *value=getenv("GP_NATIVE_MOVIE_INPUT_TRACE");
        movie_input_trace_enabled=value && !strcmp(value,"1");
    }
    return movie_input_trace_enabled;
}
static int capture_hidden_cursor=1;
static int native_menu_pointer,menu_previous_cursor;
/* SDL's event watch may run outside the frontend/render thread. */
static SDL_atomic_t menu_gamepad;
int gp_menu_uses_gamepad(void) {return SDL_AtomicGet(&menu_gamepad);}
static unsigned capture_generation;
static struct gp_input_sample last_mouse;
#include "pad_mapping.inc"
/* The active device already belongs to the input host. Stops must reach it
 * even after a keyboard press or a settings change. Called with input_mutex. */
static void rumble_locked(uint16_t strength,unsigned milliseconds) {
    if(strength) {
        if(!pad.enabled || !pad.vibration || !host_foreground || !pad.last_input_pad)return;
    } else if(!pad.rumbling)return;
    PadHandle h=active_handle();
    int result=-1;
    if(h.mapped)result=SDL_GameControllerRumble(h.mapped,strength,strength/2,milliseconds);
    else if(h.stick)result=SDL_JoystickRumble(h.stick,strength,strength/2,milliseconds);
    pad.rumbling=strength && result==0;
}
void gp_input_controller_rumble(uint16_t strength,unsigned milliseconds) {
    if(!input_mutex)return;
    SDL_LockMutex(input_mutex);
    rumble_locked(strength,milliseconds);
    SDL_UnlockMutex(input_mutex);
}
static void pad_refresh(void);
static void pad_sync_keys(uint32_t ticks);
#ifdef _WIN32
static void joy_capture_poll(uint32_t now) {
    for (unsigned id = 0; id < 2; ++id) {
        joy_capture_t *capture = &joy_capture[id];
        if (!capture->device) continue;
        if (!hle_is_window(capture->hwnd) || !SDL_JoystickGetAttached(capture->device)) {
            SDL_JoystickClose(capture->device); memset(capture, 0, sizeof *capture); continue;
        }
        if ((uint32_t)(now - capture->last_poll) < capture->period) continue;
        capture->last_poll = now; SDL_JoystickUpdate();
        int axes = SDL_JoystickNumAxes(capture->device);
        int x = axes > 0 ? SDL_JoystickGetAxis(capture->device, 0) : 0;
        int y = axes > 1 ? SDL_JoystickGetAxis(capture->device, 1) : 0;
        int z = axes > 2 ? SDL_JoystickGetAxis(capture->device, 2) : 0;
        uint32_t buttons = 0; int count = SDL_JoystickNumButtons(capture->device);
        if (count > 32) count = 32;
        for (int i = 0; i < count; ++i) if (SDL_JoystickGetButton(capture->device, i)) buttons |= UINT32_C(1) << i;
        int moved = x != capture->x || y != capture->y || z != capture->z;
        uint32_t changed = buttons ^ capture->buttons;
        if (!capture->changed_only || moved || changed) {
            LPARAM position = MAKELONG((SHORT)x, (SHORT)y);
            UINT move = MM_JOY1MOVE + capture->joy_id;
            UINT zmove = MM_JOY1ZMOVE + capture->joy_id;
            hle_post_message(capture->hwnd, move, buttons & 0xffffu, (uint32_t)position);
            hle_post_message(capture->hwnd, zmove, (uint32_t)(SHORT)z, 0);
            for (unsigned bit = 0; bit < 3; ++bit) if (changed & (1u << bit)) {
                UINT base = (buttons & (1u << bit)) ? MM_JOY1BUTTONDOWN : MM_JOY1BUTTONUP;
                UINT message = base + capture->joy_id;
                hle_post_message(capture->hwnd, message, buttons & 0xffffu, (uint32_t)position);
            }
        }
        capture->x = x; capture->y = y; capture->z = z; capture->buttons = buttons;
    }
}
static void joy_set_capture(void) {
    uint32_t hwnd = A32(0), id = A32(1), period = A32(2), changed = A32(3);
    if (id > 15 || !period || !hle_is_window(hwnd)) RET(MMSYSERR_INVALPARAM, 4);
    if (id > 1) RET(JOYERR_NOCANDO, 4); /* WinMM exposes only the JOY1/JOY2 window-message channels. */
    SDL_LockMutex(input_mutex);
    if (joy_capture[id].device) { SDL_UnlockMutex(input_mutex); RET(JOYERR_NOCANDO, 4); }
    if (!(SDL_WasInit(SDL_INIT_JOYSTICK) & SDL_INIT_JOYSTICK) && SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
        SDL_UnlockMutex(input_mutex); RET(MMSYSERR_NODRIVER, 4);
    }
    SDL_JoystickUpdate(); int available = SDL_NumJoysticks();
    if (available <= (int)id) { SDL_UnlockMutex(input_mutex); RET(JOYERR_UNPLUGGED, 4); }
    SDL_Joystick *device = SDL_JoystickOpen((int)id);
    if (!device) { SDL_UnlockMutex(input_mutex); RET(JOYERR_UNPLUGGED, 4); }
    joy_capture_t *capture = &joy_capture[id]; memset(capture, 0, sizeof *capture); capture->device = device;
    capture->hwnd = hwnd; capture->joy_id = id; capture->period = period; capture->changed_only = changed != 0;
    capture->last_poll = SDL_GetTicks() - period;
    SDL_UnlockMutex(input_mutex); RET(JOYERR_NOERROR, 4);
}
static void joy_release_capture(void) {
    uint32_t id = A32(0); SDL_LockMutex(input_mutex);
    if (id > 15) { SDL_UnlockMutex(input_mutex); RET(JOYERR_PARMS, 1); }
    if (id < 2 && joy_capture[id].device) {
        SDL_JoystickClose(joy_capture[id].device); memset(&joy_capture[id], 0, sizeof joy_capture[id]);
    }
    SDL_UnlockMutex(input_mutex); RET(JOYERR_NOERROR, 1);
}
#endif
void gp_input_snapshot(uint8_t keys[256],unsigned *buttons,int *focused,unsigned *generation) {
    SDL_LockMutex(input_mutex);
#ifdef _WIN32
    joy_capture_poll(SDL_GetTicks());
#endif
    if (native_menu_pointer && pad.enabled) {
        pad_refresh();
        pad_sync_keys(hle_ticks_ms());
    }
    *buttons=0;
    for(unsigned i=0;i<256;i++)keys[i]=host_keys[i]|controller_keys[i];
    for(unsigned i=0;i<32;i++)if(host_buttons[i])*buttons|=1u<<i;
    *focused=host_foreground;*generation=capture_generation;
    SDL_UnlockMutex(input_mutex);
}
void gp_input_discard_menu_events(void) {
    SDL_LockMutex(input_mutex);
    for(unsigned i=0;i<MAX_DEVICES;i++) {
        devices[i].rd=devices[i].count=devices[i].overflow=0;
        /* The original frontend still owns its unbuffered mouse poll. Keep
         * pending motion until that poll instead of dropping it each UI tick. */
        if(devices[i].kind!=1)memset(devices[i].axis,0,sizeof devices[i].axis);
    }
    SDL_UnlockMutex(input_mutex);
}
void gp_input_last_mouse(struct gp_input_sample *sample) {
    SDL_LockMutex(input_mutex);*sample=last_mouse;SDL_UnlockMutex(input_mutex);
}
static void update_capture(void) {
    if(!(SDL_WasInit(SDL_INIT_VIDEO)&SDL_INIT_VIDEO))return;
    SDL_Window *window=hle_screen_window();
    if(window&&(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN))return;
    int relative_mouse=0;
    for(unsigned i=0;i<MAX_DEVICES;i++)
        if(devices[i].self && devices[i].kind==1 && devices[i].acquired &&
           ((devices[i].coop&1) || ((devices[i].coop&4) && capture_hidden_cursor && !hle_cursor_shown())))relative_mouse=1;
    /* G-Police uses nonexclusive foreground mouse input, then hides its system
     * cursor and consumes raw relative motion. SDL relative mode supplies that
     * unbounded motion for this state as well as explicit exclusive access.
     * This is host delivery policy, not a claim of DI exclusive ownership. */
    static int failed_request=-1;
    static Uint32 last_attempt;
    SDL_bool requested=relative_mouse?SDL_TRUE:SDL_FALSE;
    if(SDL_GetRelativeMouseMode()==requested) {
        failed_request=-1;
        return;
    }
    /* Device reads poll this path. Keep delivering window motion while a
     * backend refuses capture, and allow transient capture/release failures
     * to recover without retrying or printing on every input poll. */
    Uint32 now=SDL_GetTicks();
    if(failed_request==relative_mouse && now-last_attempt<1000)return;
    last_attempt=now;
    if(SDL_SetRelativeMouseMode(requested)==0) {
        failed_request=-1;
        return;
    }
    if(failed_request!=relative_mouse)
        fprintf(stderr,"[input] Cannot %s relative mouse mode: %s. %s\n",
                relative_mouse?"enable":"release",SDL_GetError(),
                relative_mouse?"Using available window mouse events.":"Will retry release.");
    failed_request=relative_mouse;
}
void gp_input_menu_pointer(int active) {
    active=!!active;if(active==native_menu_pointer)return;
    if(active)menu_previous_cursor=SDL_ShowCursor(SDL_QUERY);
    SDL_LockMutex(input_mutex);
    if(active)rumble_locked(0,0);
    native_menu_pointer=active;++capture_generation;last_mouse.valid=0;
    update_capture();
    SDL_UnlockMutex(input_mutex);
    SDL_ShowCursor(active?SDL_DISABLE:menu_previous_cursor);
}
void gp_input_capture_flight(int enabled) {
    enabled=!!enabled;
    if(capture_hidden_cursor!=enabled) {
        SDL_LockMutex(input_mutex);
        capture_hidden_cursor=enabled;++capture_generation;last_mouse.valid=0;
        update_capture();
        SDL_UnlockMutex(input_mutex);
    }
}
static const uint8_t system_tail[12]={0xa0,0xd5,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0};
static const uint8_t iid_unknown[16]={0,0,0,0,0,0,0,0,0xc0,0,0,0,0,0,0,0x46};
static const uint8_t iid_input[16]={0x60,0x13,0x52,0x89,0x8a,0xaa,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0};
static const uint8_t iid_device[16]={0x80,0xe6,0x44,0x59,0x2e,0xc9,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0};

static device_t *get(uint32_t self) {
    for(unsigned i=0;i<MAX_DEVICES;i++) if(devices[i].self==self) return &devices[i];
    return NULL;
}
static unsigned kind(const void *g) {
    if(!g || memcmp((const uint8_t*)g+4,system_tail,12)) return 0;
    uint32_t n; memcpy(&n,g,4);
    return n==0x6f1d2b60 ? 1 : n==0x6f1d2b61 ? 2 : 0;
}
static unsigned scan(SDL_Scancode s) {
    static const uint8_t alphabet[26]={30,48,46,32,18,33,34,35,23,36,37,38,50,49,24,25,16,19,31,20,22,47,17,45,21,44};
    if(s>=SDL_SCANCODE_A && s<=SDL_SCANCODE_Z) return alphabet[s-SDL_SCANCODE_A];
    if(s>=SDL_SCANCODE_1 && s<=SDL_SCANCODE_9) return 2+s-SDL_SCANCODE_1;
    if(s>=SDL_SCANCODE_F1 && s<=SDL_SCANCODE_F10) return 59+s-SDL_SCANCODE_F1;
    switch(s) {
    case SDL_SCANCODE_0:return 11; case SDL_SCANCODE_ESCAPE:return 1;
    case SDL_SCANCODE_MINUS:return 12;case SDL_SCANCODE_EQUALS:return 13;
    case SDL_SCANCODE_BACKSPACE:return 14;case SDL_SCANCODE_TAB:return 15;
    case SDL_SCANCODE_LEFTBRACKET:return 26;case SDL_SCANCODE_RIGHTBRACKET:return 27;
    case SDL_SCANCODE_RETURN:return 28;case SDL_SCANCODE_LCTRL:return 29;
    case SDL_SCANCODE_SEMICOLON:return 39;case SDL_SCANCODE_APOSTROPHE:return 40;
    case SDL_SCANCODE_GRAVE:return 41;case SDL_SCANCODE_LSHIFT:return 42;
    case SDL_SCANCODE_BACKSLASH:return 43;case SDL_SCANCODE_COMMA:return 51;
    case SDL_SCANCODE_PERIOD:return 52;case SDL_SCANCODE_SLASH:return 53;
    case SDL_SCANCODE_RSHIFT:return 54;case SDL_SCANCODE_KP_MULTIPLY:return 55;
    case SDL_SCANCODE_LALT:return 56;case SDL_SCANCODE_SPACE:return 57;
    case SDL_SCANCODE_CAPSLOCK:return 58;case SDL_SCANCODE_NUMLOCKCLEAR:return 69;
    case SDL_SCANCODE_SCROLLLOCK:return 70;case SDL_SCANCODE_KP_7:return 71;
    case SDL_SCANCODE_KP_8:return 72;case SDL_SCANCODE_KP_9:return 73;
    case SDL_SCANCODE_KP_MINUS:return 74;case SDL_SCANCODE_KP_4:return 75;
    case SDL_SCANCODE_KP_5:return 76;case SDL_SCANCODE_KP_6:return 77;
    case SDL_SCANCODE_KP_PLUS:return 78;case SDL_SCANCODE_KP_1:return 79;
    case SDL_SCANCODE_KP_2:return 80;case SDL_SCANCODE_KP_3:return 81;
    case SDL_SCANCODE_KP_0:return 82;case SDL_SCANCODE_KP_PERIOD:return 83;
    case SDL_SCANCODE_NONUSBACKSLASH:return 86;case SDL_SCANCODE_F11:return 87;
    case SDL_SCANCODE_F12:return 88;case SDL_SCANCODE_KP_ENTER:return 0x9c;
    case SDL_SCANCODE_RCTRL:return 0x9d;case SDL_SCANCODE_KP_DIVIDE:return 0xb5;
    case SDL_SCANCODE_PRINTSCREEN:return 0xb7;case SDL_SCANCODE_RALT:return 0xb8;
    case SDL_SCANCODE_PAUSE:return 0xc5;case SDL_SCANCODE_HOME:return 0xc7;
    case SDL_SCANCODE_UP:return 0xc8;case SDL_SCANCODE_PAGEUP:return 0xc9;
    case SDL_SCANCODE_LEFT:return 0xcb;case SDL_SCANCODE_RIGHT:return 0xcd;
    case SDL_SCANCODE_END:return 0xcf;case SDL_SCANCODE_DOWN:return 0xd0;
    case SDL_SCANCODE_PAGEDOWN:return 0xd1;case SDL_SCANCODE_INSERT:return 0xd2;
    case SDL_SCANCODE_DELETE:return 0xd3;case SDL_SCANCODE_LGUI:return 0xdb;
    case SDL_SCANCODE_RGUI:return 0xdc;case SDL_SCANCODE_APPLICATION:return 0xdd;
    default:return 0;
    }
}
int gp_sdl_scancode(int original) {
    if(original>0)for(int i=1;i<SDL_NUM_SCANCODES;i++)if(scan(i)==(unsigned)original)return i;
    return -1;
}
/* These bindings select the game's existing action keys, including in-game
 * rebinding. Menu navigation remains on fixed D-pad/A/B/Start controls. */
static const struct {const char *name;unsigned mask;int edge;} pad_actions[]={
    {"Fire",0x10,0},{"Scan",0x80,1},{"WeaponSelectUp",0x8000,1},
    {"WeaponSelectDown",0x10000,1},{"Airbrake",4,0},
    {"HoverUp",0x40,0},{"HoverDown",8,0},
    {"IncreaseThrust",0x100,0},{"DecreaseThrust",0x20,0},
    {"ChangeView",0x2000,1}
};
static void queue(device_t *d,uint32_t offset,uint32_t data,uint32_t ticks);
static void axis(device_t *d,unsigned a,int32_t value,uint32_t ticks);
static int pad_button(const char *name) {
    static const struct {const char *name;int button;} names[]={
        {"none",-1},{"a",SDL_CONTROLLER_BUTTON_A},{"b",SDL_CONTROLLER_BUTTON_B},
        {"x",SDL_CONTROLLER_BUTTON_X},{"y",SDL_CONTROLLER_BUTTON_Y},
        {"back",SDL_CONTROLLER_BUTTON_BACK},{"start",SDL_CONTROLLER_BUTTON_START},
        {"leftshoulder",SDL_CONTROLLER_BUTTON_LEFTSHOULDER},
        {"rightshoulder",SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
        {"leftstick",SDL_CONTROLLER_BUTTON_LEFTSTICK},
        {"rightstick",SDL_CONTROLLER_BUTTON_RIGHTSTICK},
        {"lefttrigger",100},{"righttrigger",101}
    };
    for(unsigned i=0;i<sizeof names/sizeof names[0];i++)
        if(!strcmp(name,names[i].name))return names[i].button;
    return -1;
}
void gp_input_controller_configure(const GPConfig *config) {
    if(!config)return;
    SDL_LockMutex(input_mutex);
    rumble_locked(0,0);
    if(active_handle().stick)++capture_generation;
    pad.last_input_pad=0;
    pad.vibration=gp_config_int(config,"Controller","Vibration");
    close_handle(active_handle());controller=NULL;raw_controller=NULL;controller_id=-1;
    snprintf(selected_device,sizeof selected_device,"%s",gp_config_string(config,"Controller","Device"));
    pad.enabled=gp_config_int(config,"Controller","Enabled");
    if(!pad.enabled)SDL_AtomicSet(&menu_gamepad,0);
    for(int i=0;i<GP_ACTION_COUNT;i++) {
        pad_map[i]=gp_config_int(config,"PadMap",gp_actions[i].name);
        if(i>=GP_Pause && i<GP_FreeCamera) {
            debug_key[i]=gp_config_int(config,"MenuKey",gp_actions[i].name);
            debug_mouse[i]=gp_config_int(config,"MenuMouse",gp_actions[i].name);
        }
        if(i>=GP_FreeCamera) {
            debug_key[i]=gp_config_int(config,"DebugKey",gp_actions[i].name);
            debug_mouse[i]=gp_config_int(config,"DebugMouse",gp_actions[i].name);
            int scan=gp_sdl_scancode(debug_key[i]);char *label=debug_labels[i];
            if(scan>0)snprintf(label,48,"%s",SDL_GetScancodeName(scan));
            else if(debug_mouse[i])gp_mouse_label(debug_mouse[i],label,48);
            else gp_pad_label(pad.enabled?pad_map[i]:0,label,48);
        }
    }
    const char *profile=gp_config_string(config,"Controller","Profile");
    pad.profile=PAD_CUSTOM;
    for (unsigned i=0; i<sizeof profile_names/sizeof profile_names[0]; i++)
        if (!strcmp(profile,profile_names[i])) pad.profile=(enum pad_profile)i;
    pad.rescan=1;
    pad.flight_mode=0;
    pad.invert_pitch=gp_config_int(config,"Controller","InvertPitch");
    pad.movie_active=pad.movie_start=0;
    pad.blocked_buttons=0;
    pad.rearm=1;
    pad.deadzone=gp_config_int(config,"Controller","StickDeadzone");
    pad.counts_per_second=gp_config_int(config,"Controller","StickCountsPerSecond");
    for(unsigned i=0;i<sizeof pad_actions/sizeof pad_actions[0];i++)
        pad.button[i]=pad_button(gp_config_string(config,"ControllerBindings",pad_actions[i].name));
    pad.last_ms=pad.previous_actions=0;
    pad.axis_remainder[0]=pad.axis_remainder[1]=0;
    if(!pad.enabled && controller) {
        SDL_GameControllerClose(controller);
        controller=NULL;
        controller_id=-1;
        pad_sync_keys(hle_ticks_ms());
    }
    SDL_UnlockMutex(input_mutex);
    {
        if(pad.profile!=PAD_CUSTOM)
            SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS,"0");
        if(!(SDL_WasInit(SDL_INIT_GAMECONTROLLER)&SDL_INIT_GAMECONTROLLER) &&
           SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)) {
            fprintf(stderr,"[controller] SDL input unavailable: %s\n",SDL_GetError());
            pad.enabled=0;
        }
    }
}
static int pad_pressed(int binding) {
    if(!controller || binding<0)return 0;
    if(binding==100 || binding==101)
        return SDL_GameControllerGetAxis(controller,binding==100?SDL_CONTROLLER_AXIS_TRIGGERLEFT:SDL_CONTROLLER_AXIS_TRIGGERRIGHT)>16000;
    return SDL_GameControllerGetButton(controller,(SDL_GameControllerButton)binding)!=0;
}
/* The PS1 default is a position layout. SDL maps each device's physical
 * controls first; the two PS trigger positions are normalized SDL axes. */
enum { PAD_LT = SDL_CONTROLLER_BUTTON_MAX, PAD_RT };
#define PAD_BIT(button) (UINT32_C(1) << (button))
_Static_assert(PAD_RT<32,"controller button mask width");

static uint32_t pad_buttons(void) {
    uint32_t buttons=0;
    for(int button=SDL_CONTROLLER_BUTTON_A;button<=SDL_CONTROLLER_BUTTON_DPAD_RIGHT;button++) {
        if(SDL_GameControllerGetButton(controller,(SDL_GameControllerButton)button))
            buttons|=PAD_BIT(button);
    }
    if(pad_pressed(100))buttons|=PAD_BIT(PAD_LT);
    if(pad_pressed(101))buttons|=PAD_BIT(PAD_RT);
    if(pad.profile==PAD_CUSTOM)return buttons;
    if(pad.rearm) {
        pad.blocked_buttons=buttons;
        /* Don't carry deflected axes across a focus, menu or device change. */
        pad.blocked_axes=0;
        for(int axis=SDL_CONTROLLER_AXIS_LEFTX;axis<=SDL_CONTROLLER_AXIS_RIGHTY;axis++) {
            int raw=SDL_GameControllerGetAxis(controller,(SDL_GameControllerAxis)axis);
            if(raw>pad.deadzone || raw < -pad.deadzone)pad.blocked_axes|=1u<<axis;
        }
        pad.rearm=0;
    }
    pad.blocked_buttons &= buttons;
    return buttons & ~pad.blocked_buttons;
}
int gp_input_controller_movie_skip(int movie) {
    int skip=0;
    SDL_LockMutex(input_mutex);
    static int trace_hook_reported;
    static int trace_native_escape=-1;
    if(movie && movie_input_trace() && !trace_hook_reported) {
        fprintf(stderr,"[movie-input] pump hook reached movie=%d foreground=%d\n",movie,host_foreground);
        trace_hook_reported=1;
    }
    if(movie && movie_input_trace()) {
        int key_count=0;
        const Uint8 *keyboard=SDL_GetKeyboardState(&key_count);
        int native_escape=keyboard && key_count>SDL_SCANCODE_ESCAPE && keyboard[SDL_SCANCODE_ESCAPE];
        if(native_escape!=trace_native_escape) {
            unsigned host_escape=host_keys[1];
            fprintf(stderr,"[movie-input] SDL keyboard snapshot escape=%d host_key_down=%u foreground=%d\n",
                    native_escape,host_escape,host_foreground);
            trace_native_escape=native_escape;
        }
    }
    if(movie && !pad.movie_active && movie_input_trace()) {
        unsigned key=(unsigned)debug_key[GP_SkipMovie];
        unsigned down=key<sizeof host_keys?host_keys[key]:0;
        fprintf(stderr,"[movie-input] active foreground=%d key=%u key_down=%u mouse=%u pad_enabled=%d profile=%d\n",
                host_foreground,key,down,(unsigned)debug_mouse[GP_SkipMovie],pad.enabled,pad.profile);
    }
    if(movie) {
        rumble_locked(0,0);
        pad_refresh();
        uint32_t buttons=controller && host_foreground ? pad_buttons() : 0;
        int pad_skip=pad.profile==PAD_MODERN?action_value(GP_SkipMovie)>0:pad.profile!=PAD_CUSTOM && (buttons & PAD_BIT(SDL_CONTROLLER_BUTTON_START));
        int key_or_mouse=mouse_or_key(GP_SkipMovie);
        int start=host_foreground && (key_or_mouse || (pad.enabled && pad_skip));
        skip=pad.movie_active && start && !pad.movie_start;
        if(skip && movie_input_trace()) {
            unsigned key=(unsigned)debug_key[GP_SkipMovie];
            unsigned down=key<sizeof host_keys?host_keys[key]:0;
            fprintf(stderr,"[movie-input] skip edge source=%s foreground=%d key=%u key_down=%u pad_enabled=%d pad_skip=%d\n",
                    key_or_mouse?"keyboard-or-mouse":"controller",host_foreground,key,down,pad.enabled,pad_skip);
        }
        if(skip)pad.blocked_buttons|=PAD_BIT(SDL_CONTROLLER_BUTTON_START);
        pad.movie_start=start;
    }
    pad.movie_active=movie;
    SDL_UnlockMutex(input_mutex);
    return skip;
}
static int pad_axis(int value);
/* Use a separate flight accumulator for fixed controller profiles. Rotation is
 * independent of physical mouse sensitivity, capture, invert and enable. */
static int flight_axis(SDL_GameControllerAxis axis) {
    int value=pad_axis(SDL_GameControllerGetAxis(controller,axis));
    if(!value)pad.blocked_axes &= ~(1u<<axis);
    return pad.blocked_axes & (1u<<axis) ? 0 : value;
}
static void accumulate_look(int horizontal,int vertical) {
    uint32_t now=hle_ticks_ms();
    uint32_t elapsed=pad.last_ms ? now-pad.last_ms : 0;
    pad.last_ms=now;
    if(elapsed>100)elapsed=0;
    int stick[2]={horizontal,vertical};
    if(pad.invert_pitch)stick[1]=-stick[1];
    /* 1 count = 0.15 degrees = 65536/2400 game angle units. */
    const int64_t divisor=(int64_t)32767*1000*2400;
    for(int i=0;i<2;i++) {
        int64_t units=(int64_t)stick[i]*pad.counts_per_second*elapsed*65536 + pad.axis_remainder[i];
        pad.look[i]=(int)(units/divisor);
        pad.axis_remainder[i]=units%divisor;
    }
}
void gp_input_controller_look(int *yaw,int *pitch) {
    SDL_LockMutex(input_mutex);
    *yaw=pad.look[0];*pitch=pad.look[1];
    pad.look[0]=pad.look[1]=0;
    SDL_UnlockMutex(input_mutex);
}
static uint32_t mapped_flight(int flight,int skip) {
    if(!active_handle().stick || !host_foreground || (!flight && !skip))return 0;
    if(skip)return action_value(GP_Fire) || action_value(GP_FireSecondary) ? 0x10 : 0;
    accumulate_look(action_value(GP_TurnRight)-action_value(GP_TurnLeft),
                    action_value(GP_PitchDown)-action_value(GP_PitchUp));
    static const uint32_t masks[]={0x10,0x100,0x20,4,0x80,0x40,8,0x2000,0x8000,0x10000,GP_PAD_STRAFE_LEFT,GP_PAD_STRAFE_RIGHT};
    uint32_t mask=0;
    for(int i=GP_Fire;i<=GP_StrafeRight;i++) {
        int down=action_value(i)>0;
        int edge=i==GP_Scan || i==GP_ChangeView || i==GP_WeaponSelectUp || i==GP_WeaponSelectDown;
        if(down && (!edge || !map_previous[i]))mask|=masks[i-GP_Fire];
        map_previous[i]=down;
    }
    if(pad_map[GP_FireSecondary]) {
        uint32_t weapons=GP_PAD_WOJ_ACTIVE;
        if(mask & 0x10)weapons|=GP_PAD_PRIMARY_FIRE;
        if(action_value(GP_FireSecondary))weapons|=GP_PAD_SECONDARY_FIRE;
        if(mask & 0x8000)weapons|=GP_PAD_CYCLE_SECONDARY;
        if(mask & 0x10000)weapons|=GP_PAD_PREV_SECONDARY;
        mask=(mask & ~(0x10u|0x8000u|0x10000u)) | weapons;
    }
    return mask;
}

static uint32_t positional_actions(int flight,int skip) {
    if(!controller || !host_foreground || (!flight && !skip))return 0;
    uint32_t held=pad_buttons();
    uint32_t pressed=held & ~pad.previous_actions;
    pad.previous_actions=held;
    uint32_t common=0;
    if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_LEFTSTICK))common|=4;
    if(pressed & PAD_BIT(SDL_CONTROLLER_BUTTON_RIGHTSTICK))common|=0x80;
    if(pressed & PAD_BIT(SDL_CONTROLLER_BUTTON_BACK))common|=0x2000;
    uint32_t fire_primary=PAD_BIT(pad.profile==PAD_WOJ_ANALOG2 ? PAD_RT : SDL_CONTROLLER_BUTTON_X);
    uint32_t fire_secondary=PAD_BIT(pad.profile==PAD_WOJ_ANALOG2 ? PAD_LT : SDL_CONTROLLER_BUTTON_B);
    if(skip)return held & (fire_primary | fire_secondary) ? 0x10 : 0;
    accumulate_look(flight_axis(SDL_CONTROLLER_AXIS_LEFTX),-flight_axis(SDL_CONTROLLER_AXIS_LEFTY));
    uint32_t mask=common | GP_PAD_WOJ_ACTIVE;
    if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_DPAD_LEFT))mask|=1;
    if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_DPAD_RIGHT))mask|=2;
    if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_DPAD_UP))mask|=pad.invert_pitch ? 0x1000 : 0x400;
    if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_DPAD_DOWN))mask|=pad.invert_pitch ? 0x400 : 0x1000;
    if(pad.profile==PAD_WOJ_ANALOG2) {
        int strafe=flight_axis(SDL_CONTROLLER_AXIS_RIGHTX);
        int thrust=flight_axis(SDL_CONTROLLER_AXIS_RIGHTY);
        if(strafe<0)mask|=GP_PAD_STRAFE_LEFT;
        if(strafe>0)mask|=GP_PAD_STRAFE_RIGHT;
        if(thrust<0)mask|=0x100;
        if(thrust>0)mask|=0x20;
    } else {
        if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_A))mask|=0x100;
        if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_Y))mask|=0x20;
        uint32_t triggers=held & (PAD_BIT(PAD_LT)|PAD_BIT(PAD_RT));
        if(triggers==(PAD_BIT(PAD_LT)|PAD_BIT(PAD_RT)))mask|=0x40;
        else if(triggers & PAD_BIT(PAD_LT))mask|=GP_PAD_STRAFE_LEFT;
        else if(triggers & PAD_BIT(PAD_RT))mask|=GP_PAD_STRAFE_RIGHT;
    }
    if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_LEFTSHOULDER))mask|=0x40;
    if(held & fire_primary)mask|=GP_PAD_PRIMARY_FIRE;
    if(held & fire_secondary)mask|=GP_PAD_SECONDARY_FIRE;
    if(pressed & PAD_BIT(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))mask|=GP_PAD_CYCLE_SECONDARY;
    return mask;
}
uint32_t gp_input_controller_actions(int flight,int skip) {
    SDL_LockMutex(input_mutex);
#ifdef _WIN32
    joy_capture_poll(SDL_GetTicks());
#endif
    int mode=flight ? 1 : skip ? 2 : 0;
    pad.look[0]=pad.look[1]=0;
    if(mode!=pad.flight_mode && pad.profile!=PAD_CUSTOM) {
        rearm_map();
        pad.last_ms=0;
        pad.axis_remainder[0]=pad.axis_remainder[1]=0;
        pad.rearm=1;
        pad.previous_actions=0;
    }
    pad.flight_mode=mode;
    if(pad.enabled)pad_refresh();
    if(pad.profile!=PAD_CUSTOM) {
        uint32_t result=pad.profile==PAD_MODERN?mapped_flight(flight,skip):positional_actions(flight,skip);
        SDL_UnlockMutex(input_mutex);
        return result;
    }
    uint32_t held=0,result=0;
    if(controller && host_foreground && (flight||skip))
        for(unsigned i=0;i<sizeof pad_actions/sizeof pad_actions[0];i++)
            if(pad_pressed(pad.button[i]))held|=1u<<i;
    for(unsigned i=0;i<sizeof pad_actions/sizeof pad_actions[0];i++)
        if((held&(1u<<i))&&(!pad_actions[i].edge||!(pad.previous_actions&(1u<<i))))
            result|=pad_actions[i].mask;
    pad.previous_actions=held;
    SDL_UnlockMutex(input_mutex);
    return skip?result&0x10:result;
}
static int pad_axis(int value) {
    int magnitude=value<0?-value:value;
    if(magnitude<=pad.deadzone)return 0;
    if(magnitude>32767)magnitude=32767;
    return (value<0?-1:1)*(magnitude-pad.deadzone)*32767/(32767-pad.deadzone);
}
static void pad_refresh(void) {
    if(!pad.enabled)return;
    PadHandle h=active_handle();
    if(h.stick && !SDL_JoystickGetAttached(h.stick)) {
        pad.rumbling=pad.last_input_pad=0;
        close_handle(h);controller=NULL;raw_controller=NULL;controller_id=-1;
        SDL_AtomicSet(&menu_gamepad,0);
        pad.last_ms=pad.previous_actions=0;pad.axis_remainder[0]=pad.axis_remainder[1]=0;
        pad.rescan=1;pad.rearm=1;capture_generation++;
    }
    if(active_handle().stick || !pad.rescan)return;
    pad.rescan=0;
    h=open_handle(device_index(selected_device));
    if(!h.stick)return;
    controller=h.mapped;raw_controller=h.mapped?NULL:h.stick;
    controller_id=SDL_JoystickInstanceID(h.stick);
    pad.rearm=1;rearm_map();
    fprintf(stderr,"[controller] %s, profile %s\n",SDL_JoystickName(h.stick),profile_names[pad.profile]);
}
static void pad_sync_keys(uint32_t ticks) {
    uint8_t next[256]={0};
    if(active_handle().stick && host_foreground && pad.profile==PAD_MODERN) {
        int menu=!pad.flight_mode || native_menu_pointer;
        static const uint8_t scans[]={0xc8,0xd0,0xcb,0xcd,28,1,0xc9,0xd1};
        if(menu)for(int i=GP_MenuUp;i<=GP_PageDown;i++) {
            if(i>=GP_PageUp && !native_menu_pointer)continue;
            if(action_value(i))next[scans[i-GP_MenuUp]]=0x80;
        }
        if(action_value(GP_Pause))next[1]=0x80;
    } else if(controller && host_foreground) {
        static const int dpad[]={SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
            SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
        static const unsigned arrows[]={0xc8,0xd0,0xcb,0xcd};
        int menu=!pad.flight_mode || native_menu_pointer;
        uint32_t held=pad_buttons();
        if(menu || pad.profile==PAD_CUSTOM) {
            for(unsigned i=0;i<4;i++)
                if(held & PAD_BIT(dpad[i]))next[arrows[i]]=0x80;
        }
        if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_START))next[1]=0x80;
        if(native_menu_pointer) {
            if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_LEFTSHOULDER))next[0xc9]=0x80;
            if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))next[0xd1]=0x80;
        }
        if(menu) {
            if(held & PAD_BIT(SDL_CONTROLLER_BUTTON_A))next[28]=0x80;
            if(held & PAD_BIT((pad.profile==PAD_WOJ || pad.profile==PAD_WOJ_ANALOG2) ? SDL_CONTROLLER_BUTTON_Y : SDL_CONTROLLER_BUTTON_B))next[1]=0x80;
        }
    }
    if(active_handle().stick && host_foreground && (!pad.flight_mode || native_menu_pointer)) {
        static const int scans[]={0xcb,0xcd,0xc8,0xd0};
        for(int direction=0;direction<4;direction++) {
            int held=pad_value(active_handle(),GP_PAD_AXIS+direction)>16000;
            if(!held)menu_stick_blocked &= ~(1u<<direction);
            else if(!(menu_stick_blocked & (1u<<direction)))next[scans[direction]]=0x80;
        }
    }
    if(host_foreground && !native_menu_pointer) {
        if(mouse_or_key(GP_Pause))next[1]=0x80;
        if(!pad.flight_mode) {
            static const uint8_t navigation[]={0xc8,0xd0,0xcb,0xcd,28,1,0xc9,0xd1};
            for(int a=GP_MenuUp;a<=GP_PageDown;a++)if(mouse_or_key(a))next[navigation[a-GP_MenuUp]]=0x80;
        }
    }
    for(unsigned key=0;key<256;key++)if(controller_keys[key]!=next[key]) {
        controller_keys[key]=next[key];uint8_t value=host_keys[key]|next[key];
        for(unsigned i=0;i<MAX_DEVICES;i++) {
            device_t *d=&devices[i];
            if(d->self&&d->kind==2&&d->acquired&&d->buttons[key]!=value) {
                d->buttons[key]=value;queue(d,key,value,ticks);
            }
        }
    }
}
static void pad_sync_axis(device_t *d,uint32_t ticks) {
    if(d->kind!=1||!controller||!host_foreground||pad.profile!=PAD_CUSTOM)return;
    uint32_t elapsed=pad.last_ms?ticks-pad.last_ms:0;
    pad.last_ms=ticks;
    if(elapsed>100)elapsed=0; /* focus loss or a long stalled frame */
    if(!elapsed)return;
    int x=pad_axis(SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTX));
    int y=pad_axis(SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTY));
    int64_t divisor=(int64_t)32767*1000;
    int64_t nx=(int64_t)x*pad.counts_per_second*elapsed+pad.axis_remainder[0];
    int64_t ny=(int64_t)y*pad.counts_per_second*elapsed+pad.axis_remainder[1];
    axis(d,0,(int32_t)(nx/divisor),ticks);axis(d,1,(int32_t)(ny/divisor),ticks);
    pad.axis_remainder[0]=nx%divisor;pad.axis_remainder[1]=ny%divisor;
}
static void queue(device_t *d,uint32_t offset,uint32_t data,uint32_t ticks) {
    if(!d->capacity) return;
    if(d->count==d->capacity) {d->rd=(d->rd+1)%MAX_EVENTS;d->count--;d->overflow=1;}
    d->queue[(d->rd+d->count++)%MAX_EVENTS]=(event_t){offset,data,ticks,++sequence};
}
static void axis(device_t *d,unsigned a,int32_t value,uint32_t ticks) {
    int64_t sum=(int64_t)d->axis[a]+value;
    d->axis[a]=sum>INT32_MAX ? INT32_MAX : sum<INT32_MIN ? INT32_MIN : (int32_t)sum;
    if(value)queue(d,a*4,(uint32_t)value,ticks);
}
static double wheel_delta(const SDL_MouseWheelEvent *wheel,int horizontal) {
    double delta=horizontal?wheel->x:wheel->y;
#if SDL_VERSION_ATLEAST(2,0,18)
    double precise=horizontal?wheel->preciseX:wheel->preciseY;
    if(isfinite(precise) && precise)delta=precise;
#endif
    return wheel->direction==SDL_MOUSEWHEEL_FLIPPED?-delta:delta;
}
static int wheel_units(device_t *d,const SDL_MouseWheelEvent *wheel,int horizontal) {
    double amount=120*wheel_delta(wheel,horizontal)+d->wheel_fraction[horizontal];
    if(amount>INT_MAX)amount=INT_MAX;
    if(amount<INT_MIN)amount=INT_MIN;
    int units=(int)amount;
    d->wheel_fraction[horizontal]=amount-units;
    return units;
}
static int native_input_trace(void) {
    static int enabled = -1;
    if (enabled < 0) enabled = getenv("GP_NATIVE_INPUT_TRACE") != NULL;
    return enabled;
}
static int watch(void *unused,SDL_Event *e) {
    (void)unused;
    SDL_LockMutex(input_mutex);
    uint32_t ticks=e->common.timestamp+event_clock_offset;
    if(host_foreground) {
        if((e->type==SDL_MOUSEMOTION && (e->motion.xrel || e->motion.yrel)) ||
           e->type==SDL_MOUSEBUTTONDOWN || e->type==SDL_MOUSEWHEEL) {
            SDL_AtomicSet(&menu_gamepad,0);
            pad.last_input_pad=0;
        }
        if(e->type==SDL_KEYDOWN && !e->key.repeat)pad.last_input_pad=0;
        if(pad.enabled && controller_id>=0) {
            int threshold=pad.deadzone>8000?pad.deadzone:8000;
            if((e->type==SDL_CONTROLLERBUTTONDOWN && e->cbutton.which==controller_id) ||
               (e->type==SDL_JOYBUTTONDOWN && e->jbutton.which==controller_id) ||
               (e->type==SDL_JOYHATMOTION && e->jhat.which==controller_id && e->jhat.value) ||
               (e->type==SDL_CONTROLLERAXISMOTION && e->caxis.which==controller_id &&
                abs(e->caxis.value)>(e->caxis.axis>=SDL_CONTROLLER_AXIS_TRIGGERLEFT?16000:threshold)) ||
               (e->type==SDL_JOYAXISMOTION && !controller && e->jaxis.which==controller_id &&
                abs(e->jaxis.value)>threshold)) {
                SDL_AtomicSet(&menu_gamepad,1);
                pad.last_input_pad=1;
            } else if(e->type==SDL_JOYAXISMOTION && e->jaxis.which==controller_id &&
                      abs(e->jaxis.value)>threshold && pad.profile==PAD_MODERN) {
                /* Mapped pads can have extra raw axes assigned to an action.
                 * An unassigned trigger resting at -32768 is not input. */
                int code=GP_RAW_AXIS+2*e->jaxis.axis+(e->jaxis.value>0);
                for(int i=0;i<GP_ACTION_COUNT;i++)
                    if(pad_map[i]==code && !map_blocked[i])pad.last_input_pad=1;
            }
        }
    }
    if(e->type==SDL_JOYDEVICEADDED || e->type==SDL_CONTROLLERDEVICEADDED ||
       e->type==SDL_CONTROLLERDEVICEREMAPPED)pad.rescan=1;
    if((e->type==SDL_JOYDEVICEREMOVED || e->type==SDL_CONTROLLERDEVICEREMOVED) && e->cdevice.which==controller_id)
        ++capture_generation;
    if(e->type==SDL_KEYDOWN || e->type==SDL_KEYUP) {
        unsigned sc=scan(e->key.keysym.scancode);
        static unsigned key_trace_count;
        if(native_input_trace() && key_trace_count++ < 128)
            fprintf(stderr,"[input-diag] key=%s sdl_scan=%u guest_scan=%u foreground=%d repeat=%u\n",
                    e->type==SDL_KEYDOWN?"down":"up",(unsigned)e->key.keysym.scancode,sc,host_foreground,(unsigned)e->key.repeat);
        if(sc==1 && movie_input_trace())
            fprintf(stderr,"[movie-input] SDL Escape %s foreground=%d repeat=%d\n",
                    e->type==SDL_KEYDOWN?"down":"up",host_foreground,e->key.repeat);
        if(sc && host_foreground && capture_kind && e->type==SDL_KEYDOWN && !e->key.repeat && !capture_key)capture_key=sc;
        if(sc)host_keys[sc]=e->type==SDL_KEYDOWN?0x80:0;
    } else if(e->type==SDL_MOUSEBUTTONDOWN || e->type==SDL_MOUSEBUTTONUP) {
        unsigned b=e->button.button;
        static unsigned mouse_trace_count;
        if(native_input_trace() && mouse_trace_count++ < 128)
            fprintf(stderr,"[input-diag] button=%u state=%s foreground=%d\n",b,e->type==SDL_MOUSEBUTTONDOWN?"down":"up",host_foreground);
        if(b && host_foreground && capture_kind && e->type==SDL_MOUSEBUTTONDOWN && !capture_mouse)capture_mouse=gp_mouse_code(b);
        if(b>=SDL_BUTTON_LEFT)
            host_buttons[b==SDL_BUTTON_LEFT?0:b==SDL_BUTTON_RIGHT?1:b==SDL_BUTTON_MIDDLE?2:b-1]=e->type==SDL_MOUSEBUTTONDOWN?0x80:0;
    } else if(e->type==SDL_MOUSEWHEEL && host_foreground) {
        double x=wheel_delta(&e->wheel,1),y=wheel_delta(&e->wheel,0);
        int code=y>0?9:y<0?10:x<0?11:x>0?12:0;
        if(code){wheel_at[code-9]=SDL_GetTicks();if(capture_kind && !capture_mouse)capture_mouse=code;}
    } else if(e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        capture_key=capture_mouse=capture_kind=0;memset(wheel_at,0,sizeof wheel_at);
        rumble_locked(0,0);
        host_foreground=0;++capture_generation;last_mouse.valid=0;
        memset(host_keys,0,sizeof host_keys);memset(host_buttons,0,sizeof host_buttons);
        memset(controller_keys,0,sizeof controller_keys);pad.last_ms=0;pad.previous_actions=0;pad.rearm=1;
        pad.axis_remainder[0]=pad.axis_remainder[1]=0;
    } else if(e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_FOCUS_GAINED){host_foreground=1;rearm_map();}
    for(unsigned i=0;i<MAX_DEVICES;i++) {
        device_t *d=&devices[i];
        if(!d->self || !d->acquired)continue;
        if(e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_FOCUS_LOST && (d->coop&4)) {
            d->acquired=0;d->lost=1;d->count=0;memset(d->buttons,0,sizeof d->buttons);memset(d->axis,0,sizeof d->axis);continue;
        }
        if(d->kind==2 && (e->type==SDL_KEYDOWN || e->type==SDL_KEYUP)) {
            unsigned sc=scan(e->key.keysym.scancode);uint8_t val=host_keys[sc]|controller_keys[sc];
            if(sc && d->buttons[sc]!=val){d->buttons[sc]=val;queue(d,sc,val,ticks);}
        } else if(d->kind==1 && e->type==SDL_MOUSEMOTION) {
            axis(d,0,e->motion.xrel,ticks);axis(d,1,e->motion.yrel,ticks);
        } else if(d->kind==1 && e->type==SDL_MOUSEWHEEL) {
            int64_t horizontal=(int64_t)wheel_units(d,&e->wheel,1)+d->wheel_x;
            d->wheel_x=horizontal>INT_MAX?INT_MAX:horizontal<INT_MIN?INT_MIN:(int)horizontal;
            axis(d,2,wheel_units(d,&e->wheel,0),ticks);
        } else if(d->kind==1 && (e->type==SDL_MOUSEBUTTONDOWN || e->type==SDL_MOUSEBUTTONUP)) {
            unsigned b=e->button.button==SDL_BUTTON_LEFT?0:e->button.button==SDL_BUTTON_RIGHT?1:e->button.button==SDL_BUTTON_MIDDLE?2:e->button.button-1;
            if(e->button.button<SDL_BUTTON_LEFT)continue;
            uint8_t val=e->type==SDL_MOUSEBUTTONDOWN?0x80:0;
            if(d->buttons[b]!=val){d->buttons[b]=val;if(b<4)queue(d,12+b,val,ticks);}
        }
    }
    SDL_UnlockMutex(input_mutex);
    return 1;
}
static void qi(void) {
    uint32_t self=A32(0);const void *iid=APTR(1);
    if(!A32(2) || !iid) RET(BAD,3);
    MEM32(A32(2))=0;
    const uint8_t *supported=get(self)?iid_device:iid_input;
    if(memcmp(iid,iid_unknown,16) && memcmp(iid,supported,16))RET(0x80004002u,3);
    MEM32(self+4)++;MEM32(A32(2))=self;RET(0,3);
}
static void release(void) {
    uint32_t self=A32(0),refs=--MEM32(self+4);
    if(!refs){device_t*d=get(self);if(d)memset(d,0,sizeof *d);update_capture();hle_com_free(self);}
    RET(refs,1);
}
static void create_device(void) {
    if(!A32(2))RET(BAD,4);
    MEM32(A32(2))=0;
    if(A32(3))RET(0x80040110u,4);
    unsigned k=kind(APTR(1));if(!k)RET(0x80040154u,4);
    for(unsigned i=0;i<MAX_DEVICES;i++)if(!devices[i].self) {
        uint32_t self=hle_com_new(vt_device,8);devices[i].self=self;devices[i].kind=k;MEM32(A32(2))=self;RET(0,4);
    }
    RET(0x8007000eu,4);
}
static void enum_devices(void) {
    /* Only system keyboard and mouse are exposed by this host. */
    if(!A32(2))RET(BAD,5);
    uint32_t flags=A32(4);
    if(flags&~0x101u)RET(BAD,5); /* DI5: ATTACHEDONLY and FORCEFEEDBACK */
    if(flags&0x100u)RET(0,5); /* Neither exposed system device has force feedback. */
    uint32_t type=A32(1),cb=A32(2),ctx=A32(3),mark=hle_scratch_mark();
    for(unsigned k=1;k<=2;k++)if(type==0 || type==k+1) {
        uint32_t p=hle_scratch(580);memset(hle_ptr(p),0,580);MEM32(p)=580;
        MEM32(p+4)=0x6f1d2b5f+k;memcpy(hle_ptr(p+8),system_tail,12);memcpy(hle_ptr(p+20),hle_ptr(p+4),16);
        MEM32(p+36)=k==1?0x102:0x403;
        strcpy(hle_ptr(p+40),k==1?"Native SDL mouse":"Native SDL keyboard");strcpy(hle_ptr(p+300),hle_ptr(p+40));
        uint32_t args[]={p,ctx};if(!hle_call_guest(cb,2,args))break;
    }
    hle_scratch_release(mark);RET(0,5);
}
static void status(void){RET(kind(APTR(1))?0:0x80040154u,2);}
static void panel(void){RET(UNSUPPORTED,3);}
static void initialize(void){RET(0,3);}
static void capabilities(void) {
    device_t*d=get(A32(0));uint32_t p=A32(1),n=p?MEM32(p):0;
    if(!d || (n!=24 && n!=44))RET(BAD,2);
    memset(hle_ptr(p+4),0,n-4);MEM32(p+4)=1;MEM32(p+8)=d->kind==1?0x102:0x403;
    MEM32(p+12)=d->kind==1?3:0;MEM32(p+16)=d->kind==1?4:256;RET(0,2);
}
static void enum_objects(void){RET(UNSUPPORTED,4);}
static void property(void) {
    device_t*d=get(A32(0));uint32_t p=A32(2);
    if(!d||!p||MEM32(p)!=20||MEM32(p+4)!=16||MEM32(p+8)||MEM32(p+12))RET(BAD,3);
    if(A32(1)!=1)RET(UNSUPPORTED,3);
    MEM32(p+16)=d->capacity;RET(0,3);
}
static void set_property(void) {
    device_t*d=get(A32(0));uint32_t p=A32(2);
    if(!d||!p||MEM32(p)!=20||MEM32(p+4)!=16||MEM32(p+8)||MEM32(p+12))RET(BAD,3);
    if(d->acquired)RET(ACQUIRED,3);
    if(A32(1)!=1)RET(UNSUPPORTED,3);
    d->capacity=MEM32(p+16)>MAX_EVENTS?MAX_EVENTS:MEM32(p+16);d->count=d->rd=d->overflow=0;RET(0,3);
}
static void acquire(void) {
    device_t*d=get(A32(0));if(!d || !d->format || !d->coop)RET(BAD,1);
    if(d->acquired)RET(1,1);
    if((d->coop&4) && !host_foreground)RET(OTHERAPPHASPRIO,1);
    /* A state snapshot includes held buttons; acquiring starts a fresh event
     * history, not a fictitious all-released keyboard. Event watches also
     * update this cache while a device is explicitly unacquired. */
    int n=0;const uint8_t *physical=SDL_GetKeyboardState(&n);
    for(int i=0;i<n;i++)if(physical[i]) {unsigned sc=scan((SDL_Scancode)i);if(sc)host_keys[sc]=0x80;}
    uint32_t mouse=SDL_GetMouseState(NULL,NULL);
    if(mouse&SDL_BUTTON_LMASK)host_buttons[0]=0x80;
    if(mouse&SDL_BUTTON_RMASK)host_buttons[1]=0x80;
    if(mouse&SDL_BUTTON_MMASK)host_buttons[2]=0x80;
    for(unsigned i=4;i<=32;i++)if(mouse&(1u<<(i-1)))host_buttons[i-1]=0x80;
    if(d->kind==1)++capture_generation;
    d->acquired=1;d->lost=0;d->count=d->rd=d->overflow=0;
    memset(d->buttons,0,sizeof d->buttons);
    memcpy(d->buttons,d->kind==1?host_buttons:host_keys,256);
    if(d->kind==2)for(unsigned i=0;i<256;i++)d->buttons[i]|=controller_keys[i];
    memset(d->axis,0,sizeof d->axis);d->wheel_x=0;memset(d->wheel_fraction,0,sizeof d->wheel_fraction);update_capture();RET(0,1);
}
static void unacquire(void) {device_t*d=get(A32(0));if(!d)RET(BAD,1);int was=d->acquired;d->acquired=d->lost=0;d->count=0;if(d->kind==1){pad.last_ms=0;pad.axis_remainder[0]=pad.axis_remainder[1]=0;}update_capture();RET(was?0:1,1);}
static void state(void) {
    device_t*d=get(A32(0));if(!d || !A32(2) || A32(1)!=(d->kind==1?16u:256u))RET(BAD,3);
    if(!d->acquired)RET(d->lost?INPUTLOST:NOTACQUIRED,3);
    if(d->kind==1) {
        last_mouse=(struct gp_input_sample){d->axis[0],d->axis[1],d->axis[2],0,1,capture_generation,last_mouse.serial+1};
        for(unsigned i=0;i<255;i++)if(d->buttons[i]) {
            last_mouse.extra_buttons[i/8]|=1u<<(i%8);
            if(i<32)last_mouse.buttons|=1u<<i;
        }
        last_mouse.wheel_x=d->wheel_x;d->wheel_x=0;
        memcpy(APTR(2),d->axis,12);memcpy((uint8_t*)APTR(2)+12,d->buttons,4);memset(d->axis,0,12);
    }
    else memcpy(APTR(2),d->buttons,256);
    RET(0,3);
}
static void data(void) {
    device_t*d=get(A32(0));uint32_t n=A32(1),out=A32(2),count=A32(3),flags=A32(4);
    if(!d||n!=16||!count||(flags&~1u))RET(BAD,5);
    if(!d->acquired)RET(d->lost?INPUTLOST:NOTACQUIRED,5);
    if(!d->capacity)RET(0x80070015u,5);
    uint32_t take=MEM32(count)<d->count?MEM32(count):d->count;
    for(uint32_t i=0;out && i<take;i++)memcpy(hle_ptr(out+i*16),&d->queue[(d->rd+i)%MAX_EVENTS],16);
    MEM32(count)=take;uint32_t result=d->overflow?1:0;
    if(!(flags&1)){d->rd=(d->rd+take)%MAX_EVENTS;d->count-=take;d->overflow=0;}
    RET(result,5);
}
static void format(void) {
    device_t*d=get(A32(0));uint32_t p=A32(1);
    if(!d||!p||MEM32(p)!=24||MEM32(p+4)!=16||MEM32(p+8)!=2)RET(BAD,2);
    if(d->acquired)RET(ACQUIRED,2);
    uint32_t size=MEM32(p+12),n=MEM32(p+16),objects=MEM32(p+20);
    if(!objects || size!=(d->kind==1?16u:256u)||n!=(d->kind==1?7u:256u))RET(UNSUPPORTED,2);
    for(uint32_t i=0;i<n;i++) {
        uint32_t o=objects+i*16,offset=MEM32(o+4),type=MEM32(o+8);
        if(d->kind==2) {if(offset!=i || ((type>>8)&0xffff)!=i || (type&0xff)!=12)RET(UNSUPPORTED,2);}
        else if(offset!=(i<3?i*4:9+i) || (type&0xff)!=(i<3?3:12))RET(UNSUPPORTED,2);
    }
    d->format=size;RET(0,2);
}
static void notification(void){RET(A32(1)?UNSUPPORTED:0,2);}
static void cooperative(void) {
    device_t*d=get(A32(0));uint32_t f=A32(2);
    if(!d || (f!=5 && f!=6 && f!=9 && f!=10) || (!(f&8) && !A32(1)))RET(BAD,3);
    if(d->acquired)RET(ACQUIRED,3);
    if(A32(1) && (!hle_is_window(A32(1)) || hle_window_parent(A32(1))))RET(0x80070006u,3);
    if(f==9)RET(UNSUPPORTED,3); /* System mouse/keyboard cannot be background exclusive. */
    d->coop=f;d->hwnd=A32(1);RET(0,3);
}
static void object_info(void){RET(UNSUPPORTED,4);}
static void device_info(void){RET(UNSUPPORTED,2);}
static void device_initialize(void){RET(UNSUPPORTED,4);}
static void create(void) {
    if(!A32(2))RET(BAD,4);MEM32(A32(2))=0;
    if(A32(3))RET(0x80040110u,4);
    if(A32(1)!=0x500)RET(0x8007000au,4);
    MEM32(A32(2))=hle_com_new(vt_input,8);RET(0,4);
}
/* SDL event watches may run on the event producer's thread. Serialize their
 * device state against API calls; SDL mutexes are recursive for callbacks. */
#define LOCKED(fn) static void locked_##fn(void) { SDL_LockMutex(input_mutex); fn(); SDL_UnlockMutex(input_mutex); }
LOCKED(qi) LOCKED(hle_com_AddRef) LOCKED(release) LOCKED(create_device)
LOCKED(enum_devices) LOCKED(capabilities) LOCKED(property) LOCKED(set_property)
LOCKED(unacquire) LOCKED(format) LOCKED(cooperative)
static void locked_acquire(void) {
    if(SDL_WasInit(SDL_INIT_VIDEO)&SDL_INIT_VIDEO)SDL_PumpEvents();
    SDL_LockMutex(input_mutex);pad_refresh();pad_sync_keys(hle_ticks_ms());acquire();SDL_UnlockMutex(input_mutex);
}
static void locked_state(void) {
    hle_screen_pump();SDL_LockMutex(input_mutex);pad_refresh();
    uint32_t ticks=hle_ticks_ms();pad_sync_keys(ticks);
    device_t *d=get(A32(0));if(d&&d->acquired)pad_sync_axis(d,ticks);
    update_capture();state();SDL_UnlockMutex(input_mutex);
}
static void locked_data(void) {
    hle_screen_pump();SDL_LockMutex(input_mutex);pad_refresh();pad_sync_keys(hle_ticks_ms());
    update_capture();data();SDL_UnlockMutex(input_mutex);
}
void gp_register_input(void) {
    if(vt_input)return;
    static const win32hle_shim input[]={
        {"gp.DI.QueryInterface",locked_qi},{"gp.DI.AddRef",locked_hle_com_AddRef},{"gp.DI.Release",locked_release},
        {"gp.DI.CreateDevice",locked_create_device},{"gp.DI.EnumDevices",locked_enum_devices},{"gp.DI.GetDeviceStatus",status},
        {"gp.DI.RunControlPanel",panel},{"gp.DI.Initialize",initialize},{NULL,NULL}};
    static const win32hle_shim dev[]={
        {"gp.DID.QueryInterface",locked_qi},{"gp.DID.AddRef",locked_hle_com_AddRef},{"gp.DID.Release",locked_release},
        {"gp.DID.GetCapabilities",locked_capabilities},{"gp.DID.EnumObjects",enum_objects},
        {"gp.DID.GetProperty",locked_property},{"gp.DID.SetProperty",locked_set_property},{"gp.DID.Acquire",locked_acquire},
        {"gp.DID.Unacquire",locked_unacquire},{"gp.DID.GetDeviceState",locked_state},{"gp.DID.GetDeviceData",locked_data},
        {"gp.DID.SetDataFormat",locked_format},{"gp.DID.SetEventNotification",notification},
        {"gp.DID.SetCooperativeLevel",locked_cooperative},{"gp.DID.GetObjectInfo",object_info},
        {"gp.DID.GetDeviceInfo",device_info},{"gp.DID.RunControlPanel",panel},
        {"gp.DID.Initialize",device_initialize},{NULL,NULL}};
    static const win32hle_shim api[]={
        {"DirectInputCreateA",create},
#ifdef _WIN32
        {"joySetCapture",joy_set_capture},{"joyReleaseCapture",joy_release_capture},
#endif
        {NULL,NULL}};
    vt_input=hle_com_vtable(input);vt_device=hle_com_vtable(dev);win32hle_register(api);
    if(SDL_InitSubSystem(SDL_INIT_EVENTS))hle_fatal("Unable to initialize native input: %s",SDL_GetError());
    input_mutex=SDL_CreateMutex();if(!input_mutex)hle_fatal("Unable to allocate native input mutex");
    event_clock_offset=hle_ticks_ms()-SDL_GetTicks();SDL_AddEventWatch(watch,NULL);
}
