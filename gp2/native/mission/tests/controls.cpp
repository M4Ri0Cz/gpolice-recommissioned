// Mouse, keyboard and controller checks (docs/CONTROLS.md). No display or
// real device needed: SDL's dummy video driver, pushed events and an SDL
// virtual controller stand in for the hardware.
// Build: cmake --build build --target woj-controls-check; run it with no arguments.
#include "controls.hpp"
#include "display_config.hpp"
#include "debug_tools.hpp"
#include <SDL.h>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace woj;
using namespace woj::controls;
namespace {
int checks=0, failures=0;
void expect(bool ok,const std::string& what) {
    ++checks;
    if(!ok){++failures;std::cout<<"FAIL "<<what<<'\n';}
}
bool mentions(const Parsed& p,int line,const std::string& text) {
    for(const auto& d:p.problems)if(d.line==line && d.message.find(text)!=std::string::npos)return true;
    return false;
}
void push_key(SDL_Scancode code,bool down) {
    SDL_Event e{};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.keysym.scancode=code;e.key.state=down?SDL_PRESSED:SDL_RELEASED;
    SDL_PushEvent(&e);
}
void push_button(int button,bool down) {
    SDL_Event e{};e.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;e.button.button=Uint8(button);
    SDL_PushEvent(&e);
}
void push_motion(int dx,int dy) {
    SDL_Event e{};e.type=SDL_MOUSEMOTION;e.motion.xrel=dx;e.motion.yrel=dy;
    SDL_PushEvent(&e);
}
void push_wheel(int y) {
    SDL_Event e{};e.type=SDL_MOUSEWHEEL;e.wheel.y=y;e.wheel.direction=SDL_MOUSEWHEEL_NORMAL;
#if SDL_VERSION_ATLEAST(2,0,18)
    e.wheel.preciseY=float(y);
#endif
    SDL_PushEvent(&e);
}
void drain(Controls& c) {SDL_Event e;while(SDL_PollEvent(&e))c.handle(e);}
}

int main() {
    // 1. Arithmetic carried over from the first game.
    {
        std::int64_t r=0;int total=0;
        for(int i=0;i<1000;++i)total+=mouse_angle(1,100,r);
        // 1000 counts at 100% = 150 degrees = 27306.67 units; fractions carry.
        expect(total==27306,"mouse: 1000 single counts at 100% turn 150 degrees ("+std::to_string(total)+")");
        r=0;expect(mouse_angle(1000,100,r)==27306,"mouse: one 1000-count report gives the same turn");
        r=0;expect(mouse_angle(-1000,200,r)==-54613,"mouse: 200% doubles and keeps the sign");
        std::int64_t s=0;int stick=0;
        for(int i=0;i<50;++i)stick+=stick_angle(32767,600,20,s);
        expect(stick==16384,"stick: full deflection at 600 counts a second turns 90 degrees in 50 fields ("+std::to_string(stick)+")");
        expect(stick_value(5120,5120)==0 && stick_value(-32768,5120)==-32767 && stick_value(32767,5120)==32767,
               "stick: dead zone removed and the rest rescaled");
        WheelStep w;
        expect(w.step(120,1000,180)==1,"wheel: one detent is one step");
        expect(w.step(120,1020,180)==0,"wheel: the next field is released");
        expect(w.step(120,1100,180)==0,"wheel: input inside the cooldown is discarded");
        expect(w.step(-120,1200,180)==-1,"wheel: a step after the cooldown");
        expect(w.step(0,1400,180)==0 && w.step(60,1500,180)==0 && w.step(60,1520,180)==1,"wheel: half detents add up (the field after a step is a release)");
    }
    // 2. Configuration.
    {
        const auto tpl=parse(display::default_template());
        expect(tpl.problems.empty(),"template control sections parse without problems");
        for(const auto& p:tpl.problems)std::cout<<"  line "<<p.line<<": "<<p.message<<'\n';
        expect(tpl.settings==defaults(),"template equals the built-in defaults");
        expect(display::parse(display::default_template()).problems.empty(),"display parser ignores the control sections");
        const auto d=defaults();
        expect(d.bindings[IncreaseThrust].key==SDL_SCANCODE_W && d.bindings[Fire].key==SDL_SCANCODE_F &&
               d.bindings[Fire].mouse==1 && d.bindings[Fire].pad==75 && d.bindings[HoverUp].key==SDL_SCANCODE_SPACE &&
               d.bindings[HoverDown].key==SDL_SCANCODE_LCTRL && d.bindings[HoverDown].pad==13 && !d.bindings[HoverDown].mouse &&
               d.bindings[WeaponSelectUp].mouse==9 && d.bindings[WeaponSelectDown].mouse==10 &&
               d.bindings[PitchDown].pad==70 && d.bindings[StrafeLeft].pad==10,"defaults are the first game's");
        const auto rebound=parse("[Keyboard]\nHover_Down=KEY_H\n[PadMap]\nHoverDown=9\n[MouseBindings]\nHoverDown=3\n");
        const auto descent=rebound.settings.bindings[HoverDown];
        expect(rebound.problems.empty() && descent.key==SDL_SCANCODE_H && descent.pad==9 && descent.mouse==3,
               "hover down accepts all three binding columns");
        expect(parse("").settings==defaults(),"an older file without control sections keeps the defaults");
        const auto p=parse("[Keyboard]\nFire = KEY_SPACE\nLeft = KEY_BANANA\nAirbrake = KEY_L_SHIFT\n"
                           "Pause = KEY_F11\n[Mouse]\nSensitivityX = 500\nInvertY = yes\n[PadMap]\nFire = 30\n"
                           "[Controller]\nProfile = weapons-of-justice\n");
        expect(p.settings.bindings[Fire].key==SDL_SCANCODE_SPACE,"a key is rebound");
        expect(mentions(p,2,"Hover up loses it") && p.settings.bindings[HoverUp].key==SDL_SCANCODE_UNKNOWN,
               "a key moved to another flight action is taken from the default one");
        expect(mentions(p,3,"is not a key name") && p.settings.bindings[TurnLeft].key==SDL_SCANCODE_A,"an unknown key name keeps the default");
        expect(mentions(p,4,"first-game action"),"a first-game-only action is reported");
        expect(mentions(p,5,"F11") && p.settings.bindings[Pause].key==SDL_SCANCODE_ESCAPE,"F11 cannot be bound");
        expect(mentions(p,7,"from 1 to 400") && p.settings.sensitivity_x==100,"sensitivity range");
        expect(p.settings.invert_y,"InvertY = yes");
        expect(mentions(p,10,"half axis") && p.settings.bindings[Fire].pad==75,"pad code range");
        expect(p.settings.profile==PadProfile::weapons_of_justice,"profile");
        const auto q=parse("[Keyboard]\nQuit = KEY_Q\nStrafe_Left = KEY_Q\nConfirm = KEY_ESC\n");
        expect(q.problems.size()==2 && mentions(q,4,"Pause loses it") && mentions(q,4,"Back loses it") &&
               q.settings.bindings[Quit].key==SDL_SCANCODE_Q && q.settings.bindings[StrafeLeft].key==SDL_SCANCODE_Q,
               "Q may be both Quit and Strafe left; a panel key moves from Pause and Back");
        expect(key_from_token("key_l_shift")==SDL_SCANCODE_LSHIFT && key_token(SDL_SCANCODE_UP)=="KEY_UP","key names");
        expect(mouse_code(1)==1 && mouse_code(3)==2 && mouse_code(2)==3 && mouse_code(9)==13,"SDL buttons to the first game's mouse codes");
        expect(mouse_label(2)=="Right click" && pad_label(75)=="RT" && pad_label(70)=="Right stick up","labels");
    }
    // 2b. Debug tools: bindings and the demo file.
    {
        const auto d=defaults();
        bool unbound=true;
        for(int a=first_debug_action;a<action_count;++a)
            unbound=unbound && d.bindings[a].key==SDL_SCANCODE_UNKNOWN && !d.bindings[a].mouse && !d.bindings[a].pad;
        expect(unbound && d.fov_numpad && d.free_camera && d.camera_speed==30000 && d.hud_visible,
               "debug tools start unbound with the first game's [Debug], [FreeCamera] and [HUD] defaults");
        const auto p=parse("[DebugKey]\nFreeCamera = KEY_F2\nCamForward = KEY_W\nHUD = KEY_F3\nTimeStop = KEY_F3\n"
                           "[Keyboard]\nRecord = KEY_F5\n[DebugMouse]\nDemoPointer = 3\n[FreeCamera]\nSpeed = 500\n[HUD]\nVisible = false\n");
        expect(p.settings.bindings[FreeCamera].key==SDL_SCANCODE_F2,"[DebugKey] binds a debug tool");
        expect(p.settings.bindings[CamForward].key==SDL_SCANCODE_W && p.settings.bindings[IncreaseThrust].key==SDL_SCANCODE_W,
               "free-camera movement may share W with forward thrust");
        expect(mentions(p,5,"Toggle HUD loses it") && p.settings.bindings[TimeStop].key==SDL_SCANCODE_F3,"two debug tools cannot share a key");
        expect(mentions(p,7,"[DebugKey]") && p.settings.bindings[Record].key==SDL_SCANCODE_UNKNOWN,"debug tools are not bound in [Keyboard]");
        expect(p.settings.bindings[DemoPointer].mouse==3,"[DebugMouse]");
        expect(mentions(p,11,"1000 to 240000") && p.settings.camera_speed==30000,"camera speed range");
        expect(!p.settings.hud_visible,"[HUD] Visible = false");
        expect(display::parse("[Config]\nVersion = 1\n[HUD]\nVisible = false\nLineWidth = thin\n").problems.empty(),"the display parser leaves [HUD] Visible alone");
        expect(fov_degrees(FOV10)==10 && fov_degrees(FOV120)==120,"FOV presets");
        debug::Demo demo;
        demo.mission="7930cef8ddb18df3fee0";demo.identity="Back on Patrol | traffic 2";demo.title="Back on Patrol";
        demo.created="2026-11-27 10:00:00";demo.clip_start=1;demo.clip_end=3;
        for(int i=0;i<3;++i) {
            debug::Entry e;e.in.pad=unsigned(1+i);e.in.look_yaw=-327*i;e.in.look_pitch=5;e.in.previous_weapon=i==2;e.in.hover_down=i==1;
            e.last_pad=unsigned(i);e.extent=1.3333333333333333;e.fov=80;
            if(i==1)e.ammo={{2,17},{3,-1}};
            demo.entries.push_back(e);
        }
        std::string error;
        const auto back=debug::parse_demo(debug::demo_text(demo),error);
        bool same=back && back->entries.size()==3 && back->clip_start==1 && back->clip_end==3 && back->identity==demo.identity;
        for(std::size_t i=0;same && i<3;++i) {
            const auto& x=back->entries[i];const auto& y=demo.entries[i];
            same=x.in.pad==y.in.pad && x.in.look_yaw==y.in.look_yaw && x.in.look_pitch==y.in.look_pitch &&
                 x.in.previous_weapon==y.in.previous_weapon && x.in.hover_down==y.in.hover_down && x.last_pad==y.last_pad && x.extent==y.extent && x.fov==y.fov && x.ammo==y.ammo;
        }
        expect(same,"a demo file reads back exactly "+error);
        auto text=debug::demo_text(demo);text.resize(text.size()-4);
        expect(!debug::parse_demo(text,error) && error=="the file is incomplete","a truncated demo is refused");
        expect(debug::mission_choices().size()==45,"45 mission selections");
    }
    // 3. Live input with pushed events and a virtual controller.
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)) {std::cout<<"FAIL SDL: "<<SDL_GetError()<<'\n';return 1;}
    {
        // Debug actions extend beyond bit 31: keep their log bits distinct
        // from flight actions, including the last action in the table.
        auto settings=defaults();settings.controller=false;
        settings.bindings[DemoPointer].key=SDL_SCANCODE_F12;
        Controls c(settings,nullptr);
        c.field(Context::flight,true);
        push_key(SDL_SCANCODE_KP_1,true);
        push_key(SDL_SCANCODE_F12,true);
        push_key(SDL_SCANCODE_F,true);
        drain(c);
        const auto input=c.field(Context::flight,true);
        expect(c.trace().keys==((std::uint64_t{1}<<FOV10)|(std::uint64_t{1}<<DemoPointer)|(std::uint64_t{1}<<Fire)),
               "input log preserves high debug action bits alongside Fire");
        expect(input.player.pad==2,"high debug log bits do not alter flight input");
        push_key(SDL_SCANCODE_KP_1,false);
        push_key(SDL_SCANCODE_F12,false);
        push_key(SDL_SCANCODE_F,false);
        drain(c);c.field(Context::flight,true);
        expect(c.trace().keys==0,"released debug and flight actions clear the input log");
    }
    {
        Controls c(defaults(),nullptr);
        auto field=[&](Context ctx){drain(c);return c.field(ctx,true);};
        expect(!field(Context::menu).pointer,"panels start without a cursor until mouse input");
        push_motion(1,0);
        expect(field(Context::menu).pointer,"the first real mouse movement shows the cursor");
        push_key(SDL_SCANCODE_RETURN,true);
        auto f=field(Context::menu);
        expect(f.player.confirm,"Enter confirms on a panel");
        expect(!f.pointer,"keyboard navigation hides the cursor");
        push_key(SDL_SCANCODE_RETURN,false);field(Context::menu);
        // A click that starts the mission must be released before it fires.
        push_button(SDL_BUTTON_LEFT,true);
        f=field(Context::menu);
        expect(f.click && !f.player.confirm && f.pointer,"on a panel a left click is a pointer click, not Confirm");
        expect(!field(Context::menu).click,"one click per press");
        push_button(SDL_BUTTON_LEFT,false);field(Context::menu);
        push_button(SDL_BUTTON_LEFT,true);
        expect(field(Context::menu).click,"a second click after release clicks again");
        f=field(Context::flight);
        expect(!(f.player.pad&2),"the confirming click does not fire on entering flight");
        push_button(SDL_BUTTON_LEFT,false);field(Context::flight);
        push_button(SDL_BUTTON_LEFT,true);
        f=field(Context::flight);
        expect(f.player.pad&2,"a new left click fires the cannon (Square)");
        expect(field(Context::flight).player.pad&2 && field(Context::flight).player.pad&2,"a held left button keeps firing");
        push_button(SDL_BUTTON_LEFT,false);
        push_button(SDL_BUTTON_RIGHT,true);
        f=field(Context::flight);
        expect(!(f.player.pad&2) && (f.player.pad&256),"right click fires the secondary (Circle)");
        push_button(SDL_BUTTON_RIGHT,false);field(Context::flight);
        push_key(SDL_SCANCODE_LCTRL,true);
        expect(field(Context::flight).player.hover_down,
               "Left Ctrl engages hover down");
        expect(!field(Context::menu).player.hover_down,"descent stays out of panels");
        push_key(SDL_SCANCODE_LCTRL,false);field(Context::flight);
        // A key tapped between two fields still counts for one field.
        push_key(SDL_SCANCODE_W,true);push_key(SDL_SCANCODE_W,false);
        f=field(Context::flight);
        expect(f.player.pad&1,"a tap between fields is held for one field (W: forward thrust)");
        expect(!(field(Context::flight).player.pad&1),"and released on the next");
        push_key(SDL_SCANCODE_ESCAPE,true);
        expect(field(Context::flight).player.pause,"Esc pauses");
        push_key(SDL_SCANCODE_ESCAPE,false);field(Context::flight);
        // Mouse look: the first field in flight is skipped, then 0.15 degrees a count.
        field(Context::menu);
        push_motion(100,-100);
        f=field(Context::flight);
        expect(c.trace().captured==(SDL_GetRelativeMouseMode()==SDL_TRUE),"flight trace matches the actual SDL capture state");
        expect(f.player.look_yaw==0 && f.player.look_pitch==0,"the first flight field after a panel discards motion");
        push_motion(100,-100);
        f=field(Context::flight);
        push_motion(100,-100);
        const auto g=field(Context::flight);
        expect(f.player.look_yaw+g.player.look_yaw==5461 && f.player.look_pitch+g.player.look_pitch==5461,
               "mouse right turns right and away raises the nose, 0.15 degrees a count ("+std::to_string(f.player.look_yaw+g.player.look_yaw)+")");
        push_key(SDL_SCANCODE_A,true);push_motion(100,0);
        f=field(Context::flight);
        expect(f.player.look_yaw==0 && (f.player.pad&64),"a held turn key overrides mouse turning");
        push_key(SDL_SCANCODE_A,false);field(Context::flight);
        push_motion(5000,0);
        expect(field(Context::flight).player.look_yaw==0,"a jump of more than 4096 counts is discarded");
        // Wheel: next and previous secondary.
        push_wheel(1);
        f=field(Context::flight);
        expect(f.player.pad&2048,"wheel up selects the next secondary (R1)");
        expect(!(field(Context::flight).player.pad&2048),"for one field");
        SDL_Delay(200); // WheelStepMilliseconds is real time
        field(Context::flight);
        push_wheel(-1);
        expect(field(Context::flight).player.previous_weapon,"wheel down selects the previous secondary");
        expect(c.last_device()==Device::keyboard_mouse && c.label(Confirm)=="Enter","keyboard labels");
        field(Context::movie);
        push_button(SDL_BUTTON_LEFT,false);field(Context::movie);
        push_button(SDL_BUTTON_LEFT,true);
        expect(field(Context::movie).click,"in a movie a left click is an explicit skip click");
        push_button(SDL_BUTTON_LEFT,false);field(Context::movie);
        field(Context::menu);push_button(SDL_BUTTON_LEFT,true);expect(field(Context::menu).click,"menu click precedes movie handoff");
        f=field(Context::movie);expect(!f.click && !f.player.confirm,"held menu click cannot skip a movie across the context switch");
        push_button(SDL_BUTTON_LEFT,false);field(Context::movie);push_button(SDL_BUTTON_LEFT,true);
        f=field(Context::movie);expect(f.click && !f.player.confirm,"released and repressed movie click skips only once");
        push_button(SDL_BUTTON_LEFT,false);field(Context::movie);
    }
    {
        // Seamless switching: a virtual controller alongside the keyboard.
        std::array<unsigned,2> motors{};
        SDL_VirtualJoystickDesc desc{};
        desc.userdata=&motors;
        desc.Rumble=[](void* data,Uint16 low,Uint16 high){*static_cast<std::array<unsigned,2>*>(data)={low,high};return 0;};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes=SDL_CONTROLLER_AXIS_MAX;desc.nbuttons=SDL_CONTROLLER_BUTTON_MAX;
        desc.name="woj-controls-check virtual pad";
        const int index=SDL_JoystickAttachVirtualEx(&desc);
        expect(index>=0,std::string("virtual controller attached ")+(index<0?SDL_GetError():""));
        SDL_Joystick* stick=index>=0?SDL_JoystickOpen(index):nullptr;
        Controls c(defaults(),nullptr);
        auto field=[&](Context ctx){SDL_JoystickUpdate();SDL_GameControllerUpdate();drain(c);return c.field(ctx,true);};
        expect(c.connected().find("virtual pad")!=std::string::npos,"the controller is opened: "+c.connected());
        field(Context::flight);
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767);
        auto f=field(Context::flight);
        expect(f.player.pad&2,"RT fires the cannon");
        expect(!(f.player.pad&256),"LT at rest does not fire a secondary");
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERLEFT,32767);
        expect(field(Context::flight).player.pad&256,"LT fires the secondary");
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,1);
        expect(field(Context::flight).player.pad&2048,"D-pad right selects next secondary");
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,0);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_DPAD_LEFT,1);
        expect(field(Context::flight).player.previous_weapon,"D-pad left selects previous secondary");
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_DPAD_LEFT,0);
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,0);
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_RIGHTX,32767);
        f=field(Context::flight);
        expect(f.player.look_yaw==327 && !(f.player.pad&128),
               "right stick right turns 90 degrees a second by look, not the turn button ("+std::to_string(f.player.look_yaw)+")");
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_RIGHTX,0);
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_RIGHTY,-32768);
        f=field(Context::flight);
        expect(f.player.look_pitch>0,"right stick forward raises the nose");
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_RIGHTY,0);
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTY,-32768);
        expect(field(Context::flight).player.pad&1,"left stick forward thrusts");
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTY,0);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_DPAD_DOWN,1);
        auto descent=field(Context::flight).player;
        expect(descent.hover_down && field(Context::flight).player.hover_down && !(descent.pad&1024) && c.label(HoverDown)=="D-pad down",
               "Modern D-pad down engages descent independently of PAL hover");
        expect(!field(Context::menu).player.hover_down && !field(Context::flight).player.hover_down,
               "D-pad down held through a menu stays blocked until release");
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_DPAD_DOWN,0);
        expect(!field(Context::flight).player.hover_down,"releasing D-pad down ends descent");
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,1);
        // Keyboard and controller in the same field.
        push_key(SDL_SCANCODE_SPACE,true);
        f=field(Context::flight);
        expect((f.player.pad&4096) && (f.player.pad&1024),"LB strafes while Space hovers, in the same field");
        expect(c.last_device()==Device::controller || c.last_device()==Device::keyboard_mouse,"last device tracked");
        push_key(SDL_SCANCODE_SPACE,false);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,0);
        field(Context::flight);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_START,1);
        expect(field(Context::flight).player.pause,"Start pauses");
        expect(c.last_device()==Device::controller && c.label(Pause)=="Start" && c.label(Restart)=="Y","controller labels after a press");
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_START,0);
        field(Context::menu);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_B,1);
        f=field(Context::menu);
        expect(f.player.back && !f.pointer,"B goes back on a panel without a mouse cursor");
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_B,0);
        field(Context::menu);
        push_key(SDL_SCANCODE_R,true);
        expect(field(Context::menu).player.restart && c.label(Restart)=="R","a key press switches the labels back to the keyboard");
        push_key(SDL_SCANCODE_R,false);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_A,1);field(Context::menu);
        c.rumble(50000,150);expect(motors==std::array<unsigned,2>{50000,25000},"vibration sends both virtual motor amplitudes");
        auto quiet=defaults();quiet.vibration=false;c.menu_settings(quiet);
        c.rumble(30000,100);expect(motors==std::array<unsigned,2>{50000,25000},"disabled vibration sends no new pulse");
        c.rumble(0,0);expect(motors==std::array<unsigned,2>{0,0},"stop works after vibration is disabled");
        c.menu_settings(defaults());c.rumble(50000,150);
        SDL_Event lost{};lost.type=SDL_WINDOWEVENT;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;c.handle(lost);
        expect(motors==std::array<unsigned,2>{0,0},"focus loss stops both virtual motors");
        if(stick)SDL_JoystickClose(stick);
        if(index>=0)SDL_JoystickDetachVirtual(index);
        drain(c);
        expect(c.connected()=="no controller connected","unplugging closes the controller");
    }
    {
        // The PlayStation Digital layout: A thrusts, X and B fire, left stick looks.
        auto settings=defaults();settings.profile=PadProfile::weapons_of_justice;
        SDL_VirtualJoystickDesc desc{};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes=SDL_CONTROLLER_AXIS_MAX;desc.nbuttons=SDL_CONTROLLER_BUTTON_MAX;desc.name="woj-controls-check digital pad";
        const int index=SDL_JoystickAttachVirtualEx(&desc);
        SDL_Joystick* stick=index>=0?SDL_JoystickOpen(index):nullptr;
        Controls c(settings,nullptr);
        auto field=[&](Context ctx){SDL_JoystickUpdate();SDL_GameControllerUpdate();drain(c);return c.field(ctx,true);};
        field(Context::flight);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_A,1);
        SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_B,1);
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTX,-32768);
        auto f=field(Context::flight);
        expect((f.player.pad&1) && (f.player.pad&256) && f.player.look_yaw<0,"Digital layout: A thrust, B secondary, left stick turns by look");
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERLEFT,32767);
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767);
        f=field(Context::flight);
        expect((f.player.pad&4096) && (f.player.pad&8192),"both triggers press L2 and R2 (the sequel's hover)");
        if(stick)SDL_JoystickClose(stick);
        if(index>=0)SDL_JoystickDetachVirtual(index);
    }
    // Raw codes retain GP1's numeric representation, including every boundary.
    {
        for(int code:{0,1,21,64,75,256,511,512,1023,1024,2047}) {
            const auto p=parse("[PadMap]\nFire="+std::to_string(code)+"\n");
            expect(p.settings.bindings[Fire].pad==code,"raw/semantic code accepted: "+std::to_string(code));
        }
        for(int code:{-1,22,63,76,255,2048}) {
            const auto p=parse("[PadMap]\nFire="+std::to_string(code)+"\n");
            expect(p.problems.size()==1 && p.settings.bindings[Fire].pad==75,"code gap rejected: "+std::to_string(code));
        }
        expect(pad_label(256)=="Button 1" && pad_label(511)=="Button 256" && pad_label(512)=="Axis 1 -" &&
               pad_label(1023)=="Axis 256 +" && pad_label(1024)=="Hat 1 up" && pad_label(2047)=="Hat 256 left","GP1 raw labels");
        const auto p=parse("[PadMap]\nFire=280\nHoverUp=280\nConfirm=280\n");
        expect(p.settings.bindings[Fire].pad==0 && p.settings.bindings[HoverUp].pad==280 && p.settings.bindings[Confirm].pad==280,
               "raw input conflict moves within flight context, shares across panels");
    }
    {
        SDL_VirtualJoystickDesc desc{};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;desc.type=SDL_JOYSTICK_TYPE_FLIGHT_STICK;
        desc.naxes=8;desc.nbuttons=32;desc.nhats=2;desc.name="woj raw stick";
        int index=SDL_JoystickAttachVirtualEx(&desc);
        expect(index>=0 && !SDL_IsGameController(index),"fixture is a genuinely unmapped joystick");
        SDL_Joystick* stick=SDL_JoystickOpen(index);
        auto settings=defaults();settings.mouse=false;
        for(auto& b:settings.bindings)b.pad=0;
        settings.bindings[Fire].pad=280; // raw button 25
        settings.bindings[Pause].pad=281;
        settings.bindings[Confirm].pad=280;
        settings.bindings[TurnLeft].pad=524;settings.bindings[TurnRight].pad=525; // axis 7
        settings.bindings[HoverUp].pad=1028;settings.bindings[StrafeRight].pad=1029; // hat 2
        settings.bindings[Bloom].pad=287;
        Controls c(settings,nullptr);
        auto field=[&](Context context=Context::flight,bool focused=true) {
            SDL_JoystickUpdate();drain(c);return c.field(context,focused);
        };
        field();
        expect(c.connected().find("woj raw stick")!=std::string::npos,"unmapped device opens automatically");
        SDL_JoystickSetVirtualButton(stick,24,1);
        expect(field().player.pad&2,"raw button beyond SDL map fires");
        expect(c.label(Fire)=="Button 25" && c.last_device()==Device::controller,"raw labels and last-device switching");
        expect(!field(Context::menu).player.confirm,"held fire cannot confirm across context switch");
        SDL_JoystickSetVirtualButton(stick,24,0);field(Context::menu);
        SDL_JoystickSetVirtualButton(stick,24,1);
        expect(field(Context::menu).player.confirm,"released and repressed raw button confirms");
        SDL_JoystickSetVirtualButton(stick,24,0);field();
        SDL_JoystickSetVirtualAxis(stick,6,5120);
        expect(field().player.look_yaw==0,"raw axis dead zone");
        SDL_JoystickSetVirtualAxis(stick,6,32767);
        expect(field().player.look_yaw==327,"raw positive half turns at full configured rate");
        SDL_JoystickSetVirtualAxis(stick,6,-32768);
        expect(field().player.look_yaw<0,"raw negative axis endpoint safely turns left");
        SDL_JoystickSetVirtualAxis(stick,6,0);field();
        SDL_JoystickSetVirtualHat(stick,1,SDL_HAT_RIGHTUP);
        auto f=field();
        expect((f.player.pad&1024) && (f.player.pad&8192),"diagonal hat activates its two cardinal bindings");
        SDL_JoystickSetVirtualHat(stick,1,SDL_HAT_CENTERED);field();
        // Press/release fully between fields must survive once, then clear.
        SDL_JoystickSetVirtualButton(stick,24,1);SDL_JoystickUpdate();drain(c);
        SDL_JoystickSetVirtualButton(stick,24,0);SDL_JoystickUpdate();drain(c);
        expect(field().player.pad&2,"short raw button press is latched");
        expect(!(field().player.pad&2),"raw latch releases on the next field");
        SDL_JoystickSetVirtualHat(stick,1,SDL_HAT_UP);SDL_JoystickUpdate();drain(c);
        SDL_JoystickSetVirtualHat(stick,1,SDL_HAT_CENTERED);SDL_JoystickUpdate();drain(c);
        expect(field().player.pad&1024,"short hat press is latched");
        expect(!(field().player.pad&1024),"hat latch releases on the next field");
        SDL_JoystickSetVirtualButton(stick,31,1);field();
        expect(c.pressed(Bloom),"raw input activates a debug binding");
        SDL_JoystickSetVirtualButton(stick,31,0);field();
        SDL_JoystickSetVirtualButton(stick,24,1);field();
        expect(!(field(Context::flight,false).player.pad&2) && !c.held_now(Fire),"focus loss suppresses raw field and held-now input");
        expect(!(field().player.pad&2),"focus return requires held input release");
        SDL_JoystickSetVirtualButton(stick,24,0);field();
        SDL_JoystickSetVirtualButton(stick,24,1);
        expect(field().player.pad&2,"raw input recovers after focus release");
        SDL_JoystickClose(stick);SDL_JoystickDetachVirtual(index);drain(c);
        expect(!(field().player.pad&2) && c.connected()=="no controller connected","unplug clears active input and device latches");
        // A reconnect already deflected/held is blocked per device, not globally.
        index=SDL_JoystickAttachVirtualEx(&desc);stick=SDL_JoystickOpen(index);
        SDL_JoystickSetVirtualButton(stick,24,1);SDL_JoystickSetVirtualAxis(stick,6,32767);
        f=field();expect(!(f.player.pad&2) && !f.player.look_yaw,"held inputs on reconnect are blocked");
        SDL_JoystickSetVirtualButton(stick,24,0);SDL_JoystickSetVirtualAxis(stick,6,0);field();
        SDL_JoystickSetVirtualButton(stick,24,1);SDL_JoystickSetVirtualAxis(stick,6,32767);
        f=field();expect((f.player.pad&2) && f.player.look_yaw>0,"reconnected device works after neutral");
        SDL_JoystickClose(stick);SDL_JoystickDetachVirtual(index);drain(c);
    }
    {
        SDL_VirtualJoystickDesc desc{};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;desc.type=SDL_JOYSTICK_TYPE_FLIGHT_STICK;
        desc.naxes=2;desc.nbuttons=4;desc.nhats=1;desc.name="woj small raw stick";
        const int index=SDL_JoystickAttachVirtualEx(&desc);
        SDL_Joystick* stick=SDL_JoystickOpen(index);
        Controls c(defaults(),nullptr);
        auto field=[&](Context ctx=Context::flight){SDL_JoystickUpdate();drain(c);return c.field(ctx,true);};
        field();
        SDL_JoystickSetVirtualAxis(stick,1,-32768);SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_UP);
        const auto f=field();
        expect((f.player.pad&1) && (f.player.pad&1024),"unmapped semantic fallback uses conventional axis and first hat");
        expect(!f.player.look_yaw && !(f.player.pad&2),"missing axes/buttons do not alias or fire");
        SDL_JoystickSetVirtualAxis(stick,1,0);SDL_JoystickSetVirtualHat(stick,0,0);field(Context::menu);
        SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_RIGHT);SDL_JoystickUpdate();drain(c);
        expect(c.navigation().adjust==1,"unmapped hat navigates existing debug panels");
        SDL_JoystickSetVirtualHat(stick,0,0);field(Context::movie);
        SDL_JoystickSetVirtualButton(stick,0,1);
        expect(field(Context::movie).player.confirm,"unmapped first button confirms/skips movie context");
        expect(c.label(Confirm)=="Button 1" && c.label(HoverUp)=="Hat 1 up","fallback labels name actual raw controls");
        SDL_JoystickSetVirtualButton(stick,0,0);field();
        // Explicit selection waits rather than silently using another stick.
        auto selected=defaults();selected.device="missing-device";
        Controls absent(selected,nullptr);
        expect(absent.connected()=="no controller connected","absent explicit device does not fall back");
        SDL_JoystickClose(stick);SDL_JoystickDetachVirtual(index);drain(c);
    }
    {
        // Raw extras are also available on SDL-mapped controllers.
        SDL_VirtualJoystickDesc desc{};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes=8;desc.nbuttons=32;desc.nhats=2;desc.name="woj mapped extras";
        const int index=SDL_JoystickAttachVirtualEx(&desc);SDL_Joystick* stick=SDL_JoystickOpen(index);
        expect(SDL_IsGameController(index),"extra-input fixture remains mapped");
        auto settings=defaults();settings.bindings[Fire].pad=280;settings.bindings[HoverUp].pad=1028;
        settings.bindings[TurnRight].pad=525;
        Controls c(settings,nullptr);
        auto field=[&](){SDL_JoystickUpdate();drain(c);return c.field(Context::flight,true);};
        field();SDL_JoystickSetVirtualButton(stick,24,1);SDL_JoystickSetVirtualHat(stick,1,SDL_HAT_UP);SDL_JoystickSetVirtualAxis(stick,6,32767);
        const auto f=field();
        expect((f.player.pad&2) && (f.player.pad&1024) && f.player.look_yaw>0,"mapped pad exposes extra raw button, hat and axis");
        SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTX,16300);field();
        expect(c.navigation().adjust==1,"mapped menu navigation retains its original 16000-unit threshold");
        auto notes=c.take_notes();int opened=0;for(const auto& n:notes)if(n.find("controller connected:")==0)++opened;
        expect(opened==1,"mapped joystick/controller add events do not open twice");
        SDL_JoystickClose(stick);SDL_JoystickDetachVirtual(index);drain(c);
        expect(c.connected()=="no controller connected","mapped raw-extra ownership closes once");
    }
    {
        // Same-model devices get distinct GUID ordinals. A selected unit may
        // disappear without switching to the other unit or retaining a pulse.
        SDL_VirtualJoystickDesc desc{};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;desc.type=SDL_JOYSTICK_TYPE_FLIGHT_STICK;
        desc.naxes=2;desc.nbuttons=4;desc.nhats=1;desc.name="woj identical sticks";
        const int first=SDL_JoystickAttachVirtualEx(&desc),second=SDL_JoystickAttachVirtualEx(&desc);
        auto* left=SDL_JoystickOpen(first);auto* right=SDL_JoystickOpen(second);
        char guid[33];SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(second),guid,sizeof guid);
        auto settings=defaults();settings.bindings[Fire].pad=256;
        Controls merged(settings,nullptr);
        settings.device=std::string(guid)+"-1";
        Controls selected(settings,nullptr);
        auto field=[&]() {
            SDL_JoystickUpdate();SDL_Event e;while(SDL_PollEvent(&e)){merged.handle(e);selected.handle(e);}
            return std::array<FieldInput,2>{merged.field(Context::flight,true),selected.field(Context::flight,true)};
        };
        field();
        expect(selected.connected().find(settings.device)!=std::string::npos,"explicit GUID ordinal selects second identical stick");
        SDL_JoystickSetVirtualButton(left,0,1);
        auto f=field();expect((f[0].player.pad&2) && !(f[1].player.pad&2),"auto merges first stick; explicit selection ignores it");
        SDL_JoystickSetVirtualButton(right,0,1);
        f=field();expect((f[0].player.pad&2) && (f[1].player.pad&2),"selected second stick acts");
        SDL_JoystickClose(right);SDL_JoystickDetachVirtual(second);
        f=field();expect((f[0].player.pad&2) && !(f[1].player.pad&2) && selected.connected()=="no controller connected",
                        "selected detach releases its latch while another device remains held");
        SDL_JoystickClose(left);SDL_JoystickDetachVirtual(first);field();
        expect(merged.connected()=="no controller connected","merged devices close cleanly");
    }
    SDL_Quit();
    std::cout<<(checks-failures)<<" of "<<checks<<" control checks passed\n";
    return failures?1:0;
}
