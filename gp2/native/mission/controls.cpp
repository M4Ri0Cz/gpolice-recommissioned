#include "controls.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace woj::controls {
namespace {
// PAL digital pad bit for each flight action (player_input.hpp); -1 for none.
constexpr int pad_bit[flight_action_count]={
    4,   // PitchDown: Up, nose down
    5,   // PitchUp: Down, nose up
    6, 7,// TurnLeft, TurnRight
    1,   // Fire: Square, cannon
    8,   // FireSecondary: Circle
    0,   // IncreaseThrust: Cross
    9,   // DecreaseThrust: Triangle
    10,  // HoverUp: L1
    -1,  // HoverDown is independent of the PAL buttons.
    2,   // ChangeView: Select
    11,  // WeaponSelectUp: R1
    -1,  // WeaponSelectDown: the sequel has no previous-weapon button
    12, 13 // StrafeLeft, StrafeRight: L2, R2
};
constexpr int full=32767;
std::string device_id(int index) {
    const SDL_JoystickGUID guid=SDL_JoystickGetDeviceGUID(index);
    char hex[33];SDL_JoystickGetGUIDString(guid,hex,sizeof hex);
    int ordinal=0;
    for(int i=0;i<index;++i) {
        const SDL_JoystickGUID other=SDL_JoystickGetDeviceGUID(i);
        if(!std::memcmp(&guid,&other,sizeof guid))++ordinal;
    }
    return std::string(hex)+"-"+std::to_string(ordinal);
}
bool look_action(Action a) {return a==PitchDown || a==PitchUp || a==TurnLeft || a==TurnRight;}
} // namespace

Controls::Controls(const Settings& settings,SDL_Window* window):settings_(settings),window_(window) {
    // Positional buttons: the bottom face button is A on every pad, as in the first game.
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS,"0");
    refresh_devices();
}
void Controls::refresh_devices() {
    for(auto& p:pads_)close_pad(p);
    pads_.clear();
    if(settings_.controller) {
        if(!(SDL_WasInit(SDL_INIT_GAMECONTROLLER)&SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER))
            notes_.push_back(std::string("controllers unavailable: ")+SDL_GetError());
        else for(int i=0;i<SDL_NumJoysticks();++i)open(i);
    }
}
void Controls::menu_settings(const Settings& next) {
    const bool reopen=settings_.controller!=next.controller || settings_.device!=next.device;
    settings_=next;
    if(reopen)refresh_devices();
    rearm();
}
std::vector<std::pair<std::string,std::string>> Controls::devices() const {
    std::vector<std::pair<std::string,std::string>> list;
    for(int i=0;i<SDL_NumJoysticks();++i) {
        const auto* name=SDL_JoystickNameForIndex(i);
        list.emplace_back(device_id(i), name?name:"Joystick");
    }
    return list;
}
void Controls::arm_binding_capture() {
    for(auto& p:pads_)block_held(p);
}
int Controls::binding_event(const SDL_Event& e) const {
    int code=0; SDL_JoystickID id=-1; bool mapped=false;
    switch(e.type) {
    case SDL_CONTROLLERBUTTONDOWN:
        id=e.cbutton.which; mapped=true; code=1+e.cbutton.button; break;
    case SDL_CONTROLLERAXISMOTION:
        if(std::abs(int(e.caxis.value))<18000)return 0;
        id=e.caxis.which; mapped=true; code=pad_axis_base+2*e.caxis.axis+(e.caxis.value>0); break;
    case SDL_JOYBUTTONDOWN:
        id=e.jbutton.which; code=raw_button_base+e.jbutton.button; break;
    case SDL_JOYAXISMOTION:
        if(std::abs(int(e.jaxis.value))<18000)return 0;
        id=e.jaxis.which; code=raw_axis_base+2*e.jaxis.axis+(e.jaxis.value>0); break;
    case SDL_JOYHATMOTION:
        id=e.jhat.which;
        for(int i=0;i<4 && !code;++i)if(e.jhat.value&(1<<i))code=raw_hat_base+4*e.jhat.hat+i;
        break;
    default:return 0;
    }
    if(!valid_pad_code(code) || !code)return 0;
    for(const auto& p:pads_)if(p.id==id && !p.blocked.test(code)) {
        if(bool(p.handle)==mapped)return code;
        if(mapped)return 0;
        // SDL also sends joystick events for mapped inputs. Prefer their semantic
        // names, while allowing additional physical buttons, axes and hats.
        auto matches=[&](SDL_GameControllerButtonBind b) {
            switch(b.bindType) {
            case SDL_CONTROLLER_BINDTYPE_BUTTON:return code==raw_button_base+b.value.button;
            case SDL_CONTROLLER_BINDTYPE_AXIS:return code>=raw_axis_base && code<raw_hat_base && (code-raw_axis_base)/2==b.value.axis;
            case SDL_CONTROLLER_BINDTYPE_HAT:return code>=raw_hat_base && (code-raw_hat_base)/4==b.value.hat.hat &&
                (b.value.hat.hat_mask&(1<<((code-raw_hat_base)%4)))!=0;
            default:return false;
            }
        };
        for(int i=0;i<SDL_CONTROLLER_BUTTON_MAX;++i)
            if(matches(SDL_GameControllerGetBindForButton(p.handle,SDL_GameControllerButton(i))))return 0;
        for(int i=0;i<SDL_CONTROLLER_AXIS_MAX;++i)
            if(matches(SDL_GameControllerGetBindForAxis(p.handle,SDL_GameControllerAxis(i))))return 0;
        return code;
    }
    return 0;
}
Controls::~Controls() {
    rumble(0,0);
    if(captured_)SDL_SetRelativeMouseMode(SDL_FALSE);
    for(auto& p:pads_)close_pad(p);
}

void Controls::close_pad(Pad& p) {
    if(p.handle)SDL_GameControllerClose(p.handle);
    else if(p.stick)SDL_JoystickClose(p.stick);
}
void Controls::block_held(Pad& p) {
    p.latch.reset();
    for(int code=1;code<=pad_max;++code)
        p.blocked.set(code,valid_pad_code(code) && device_value(p,code,false)>0);
}
void Controls::open(int index) {
    if(!settings_.controller || index<0 || index>=SDL_NumJoysticks())return;
    const SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(index);
    for(const auto& p:pads_)if(p.id==id)return;
    const auto device=device_id(index);
    const char* name=SDL_JoystickNameForIndex(index);
    if(settings_.device!="auto" && device!=settings_.device) {
        notes_.push_back("controller ignored: "+std::string(name?name:"joystick")+" ("+device+"), [Controller] Device = "+settings_.device);
        return;
    }
    Pad p;
    p.handle=SDL_IsGameController(index)?SDL_GameControllerOpen(index):nullptr;
    p.stick=p.handle?SDL_GameControllerGetJoystick(p.handle):SDL_JoystickOpen(index);
    if(!p.stick) {notes_.push_back(std::string("cannot open controller: ")+SDL_GetError());return;}
    p.id=id;p.name=name?name:"joystick";p.device=device;
    block_held(p);
    notes_.push_back("controller connected: "+p.name+" ("+device+") ["+(p.handle?"mapped":"raw")+
        ", "+std::to_string(SDL_JoystickNumButtons(p.stick))+" buttons, "+std::to_string(SDL_JoystickNumAxes(p.stick))+
        " axes, "+std::to_string(SDL_JoystickNumHats(p.stick))+" hats]");
    pads_.push_back(std::move(p));
}
void Controls::close(SDL_JoystickID id) {
    for(auto it=pads_.begin();it!=pads_.end();++it)if(it->id==id) {
        notes_.push_back("controller disconnected: "+it->name);
        close_pad(*it);
        pads_.erase(it);
        stick_rem_x_=stick_rem_y_=0;
        return;
    }
}

void Controls::handle(const SDL_Event& e) {
    switch(e.type) {
    case SDL_KEYDOWN:
        if(!e.key.repeat) {key_latch_.set(e.key.keysym.scancode);last_device_=Device::keyboard_mouse;mouse_navigation_=false;}
        break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP: {
        if(!settings_.mouse)break;
        const int code=mouse_code(e.button.button);
        if(code<1 || code>mouse_max)break;
        if(e.type==SDL_MOUSEBUTTONDOWN) {mouse_held_.set(code);mouse_latch_.set(code);last_device_=Device::keyboard_mouse;mouse_navigation_=true;}
        else mouse_held_.reset(code);
        if(!captured_) {pointer_x_=e.button.x;pointer_y_=e.button.y;pointer_known_=true;}
        break;
    }
    case SDL_MOUSEWHEEL: {
        if(!settings_.mouse)break;
        double y=e.wheel.y,x=e.wheel.x;
#if SDL_VERSION_ATLEAST(2,0,18)
        if(std::isfinite(e.wheel.preciseY) && e.wheel.preciseY)y=e.wheel.preciseY;
        if(std::isfinite(e.wheel.preciseX) && e.wheel.preciseX)x=e.wheel.preciseX;
#endif
        if(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED) {y=-y;x=-x;}
        const double vy=120*y+wheel_fraction_,vx=120*x+wheel_x_fraction_;
        const int uy=int(std::clamp(vy,-1e6,1e6)),ux=int(std::clamp(vx,-1e6,1e6));
        wheel_fraction_=vy-uy;wheel_x_fraction_=vx-ux;
        wheel_+=uy;wheel_x_+=ux;
        if(uy || ux) {last_device_=Device::keyboard_mouse;mouse_navigation_=true;}
        break;
    }
    case SDL_MOUSEMOTION:
        if(!settings_.mouse)break;
        mouse_dx_+=e.motion.xrel;mouse_dy_+=e.motion.yrel;
        if(capture_requested_) {camera_dx_+=e.motion.xrel;camera_dy_+=e.motion.yrel;}
        if(!captured_) {
            pointer_x_=e.motion.x;pointer_y_=e.motion.y;
            if(e.motion.xrel || e.motion.yrel) {last_device_=Device::keyboard_mouse;mouse_navigation_=true;}
            pointer_known_=true;
        }
        if(captured_ && (e.motion.xrel || e.motion.yrel))last_device_=Device::keyboard_mouse;
        break;
    case SDL_JOYDEVICEADDED:
    case SDL_CONTROLLERDEVICEADDED:
        open(e.jdevice.which);
        break;
    case SDL_JOYDEVICEREMOVED:
    case SDL_CONTROLLERDEVICEREMOVED:
        close(e.jdevice.which);
        break;
    case SDL_CONTROLLERBUTTONDOWN:
        for(auto& p:pads_)if(p.handle && p.id==e.cbutton.which && e.cbutton.button<21 && focused_) {
            p.latch.set(e.cbutton.button+1);
            last_device_=Device::controller;last_pad_=p.id;
            mouse_navigation_=false;
        }
        break;
    case SDL_CONTROLLERAXISMOTION:
        for(const auto& p:pads_)if(p.id==e.caxis.which) {
            const bool trigger=e.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT || e.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
            if(std::abs(int(e.caxis.value))>(trigger?16000:std::max(settings_.deadzone,8000))) {
                last_device_=Device::controller;last_pad_=p.id;mouse_navigation_=false;
            }
        }
        break;
    case SDL_JOYBUTTONDOWN:
        for(auto& p:pads_)if(p.id==e.jbutton.which && focused_) {
            p.latch.set(raw_button_base+e.jbutton.button);
            if(!p.handle && e.jbutton.button<21 &&
               !(e.jbutton.button>=11 && e.jbutton.button<=14 && SDL_JoystickNumHats(p.stick)>0))
                p.latch.set(e.jbutton.button+1);
            last_device_=Device::controller;last_pad_=p.id;mouse_navigation_=false;
        }
        break;
    case SDL_JOYHATMOTION:
        for(auto& p:pads_)if(p.id==e.jhat.which && focused_ && e.jhat.value) {
            for(int direction=0;direction<4;++direction)if(e.jhat.value&(1<<direction)) {
                p.latch.set(raw_hat_base+4*e.jhat.hat+direction);
                if(!p.handle && e.jhat.hat==0) {
                    static const int codes[]={12,15,13,14};p.latch.set(codes[direction]);
                }
            }
            last_device_=Device::controller;last_pad_=p.id;mouse_navigation_=false;
        }
        break;
    case SDL_JOYAXISMOTION:
        for(const auto& p:pads_)if(p.id==e.jaxis.which && focused_ &&
                std::abs(int(e.jaxis.value))>std::max(settings_.deadzone,8000)) {
            // Mapped stick/trigger motion already has a semantic event. Only
            // an assigned extra raw half may switch labels through this path;
            // in particular, a trigger resting at raw -32768 is not activity.
            if(p.handle) {
                const int code=raw_axis_base+2*e.jaxis.axis+(e.jaxis.value>0);
                if(p.blocked.test(code) || !std::any_of(settings_.bindings.begin(),settings_.bindings.end(),
                    [&](const auto& b){return b.pad==code;}))continue;
            }
            last_device_=Device::controller;last_pad_=p.id;mouse_navigation_=false;
        }
        break;
    case SDL_WINDOWEVENT:
        if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {focused_=false;release_all();rumble(0,0);}
        if(e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED)focused_=true;
        break;
    default: break;
    }
}

void Controls::release_all() {
    key_latch_.reset();mouse_held_.reset();mouse_latch_.reset();
    for(auto& p:pads_)block_held(p);
    mouse_dx_=mouse_dy_=0;wheel_=wheel_x_=0;wheel_fraction_=wheel_x_fraction_=0;
    wheel_step_.reset();wheel_x_step_.reset();
    look_ready_=false;mouse_rem_x_=mouse_rem_y_=stick_rem_x_=stick_rem_y_=0;
}

void Controls::capture(bool on) {
    const bool changed=on!=capture_requested_;
    capture_requested_=on;
    bool actual=SDL_GetRelativeMouseMode()==SDL_TRUE;
    if(actual!=on) {
        const Uint32 now=SDL_GetTicks();
        if(changed || !last_capture_failure_ || now-*last_capture_failure_>=1000) {
            if(SDL_SetRelativeMouseMode(on?SDL_TRUE:SDL_FALSE)==0)actual=on;
            else {
                if(changed || !last_capture_failure_) {
                    const char* message=on?"mouse capture unavailable: ":"mouse release unavailable: ";
                    notes_.push_back(std::string(message)+SDL_GetError());
                }
                last_capture_failure_=now;
            }
        }
    }
    if(actual==on)last_capture_failure_.reset();
    if(captured_!=actual)pointer_known_=false;
    if(changed || captured_!=actual)look_ready_=false;
    captured_=actual;
}

bool Controls::key_down(SDL_Scancode key) const {
    if(key==SDL_SCANCODE_UNKNOWN)return false;
    const Uint8* state=SDL_GetKeyboardState(nullptr);
    return state[key] || key_latch_.test(key);
}
bool Controls::mouse_down(int code) const {
    if(!settings_.mouse || !settings_.mouse_buttons || code<1 || code>mouse_max)return false;
    if(code==9 || code==10)return pulse_up_==code;
    if(code==11 || code==12)return pulse_horizontal_==code;
    return mouse_held_.test(code) || mouse_latch_.test(code);
}
int Controls::device_value(const Pad& p,int code,bool latched) const {
    if(!valid_pad_code(code) || !code || !SDL_JoystickGetAttached(p.stick))return 0;
    if(latched && p.latch.test(code))return full;
    int axis=-1;
    if(code>=raw_hat_base) {
        const int d=code-raw_hat_base;
        return d/4<SDL_JoystickNumHats(p.stick) && (SDL_JoystickGetHat(p.stick,d/4)&(1<<(d%4)))?full:0;
    }
    if(code>=raw_axis_base)axis=(code-raw_axis_base)/2;
    else if(code>=raw_button_base) {
        const int b=code-raw_button_base;
        return b<SDL_JoystickNumButtons(p.stick) && SDL_JoystickGetButton(p.stick,b)?full:0;
    } else if(p.handle) {
        if(code<pad_axis_base)return SDL_GameControllerGetButton(p.handle,SDL_GameControllerButton(code-1))?full:0;
    } else {
        if(code>=12 && code<=15 && SDL_JoystickNumHats(p.stick)>0) {
            static const int dirs[]={SDL_HAT_UP,SDL_HAT_DOWN,SDL_HAT_LEFT,SDL_HAT_RIGHT};
            return SDL_JoystickGetHat(p.stick,0)&dirs[code-12]?full:0;
        }
        if(code<pad_axis_base)return code<=SDL_JoystickNumButtons(p.stick) && SDL_JoystickGetButton(p.stick,code-1)?full:0;
        axis=(code-pad_axis_base)/2;
    }
    const int raw=axis>=0 ? (axis<SDL_JoystickNumAxes(p.stick)?SDL_JoystickGetAxis(p.stick,axis):0)
                         : SDL_GameControllerGetAxis(p.handle,SDL_GameControllerAxis((code-pad_axis_base)/2));
    const int half=std::max(0,code%2?raw:-raw);
    if(code==73 || code==75)return half>16000?full:0;
    return stick_value(half,settings_.deadzone);
}
int Controls::pad_value(int code) const {
    if(!settings_.controller || !focused_ || !valid_pad_code(code) || !code)return 0;
    int best=0;
    for(const auto& p:pads_)if(!p.blocked.test(code))best=std::max(best,device_value(p,code));
    return best;
}
int profile_binding(const Settings& settings,Action a) {
    if(settings.profile==PadProfile::modern)return settings.bindings[a].pad;
    // The first game's two PlayStation layouts (its positional_actions).
    const bool analog2=settings.profile==PadProfile::weapons_of_justice_analog2;
    switch(a) {
    case PitchDown: return settings.invert_pitch?13:12;
    case PitchUp: return settings.invert_pitch?12:13;
    case TurnLeft: return 14;
    case TurnRight: return 15;
    case Fire: return analog2?75:3;
    case FireSecondary: return analog2?73:2;
    case IncreaseThrust: return analog2?70:1;
    case DecreaseThrust: return analog2?71:4;
    case HoverUp: return 10;
    case ChangeView: return 5;
    case WeaponSelectUp: return 11;
    case StrafeLeft: return analog2?68:73;   // LT alone; both triggers hover in the sequel's flight model
    case StrafeRight: return analog2?69:75;
    case Pause: return 7;
    case Confirm: return 1;
    case Back: return 4;
    case Restart: return 3;
    case Quit: return 5;
    case SaveGame: return 10;
    case LoadGame: return 11;
    default: return 0;
    }
}
int Controls::raw(Action a,Context context) const {
    const auto& b=settings_.bindings[a];
    // On panels the mouse clicks the listed items (FieldInput::click) instead.
    const bool mouse=!((context==Context::menu || context==Context::movie) && !flight_action(a) && !debug_action(a));
    if(key_down(b.key) || (mouse && mouse_down(b.mouse)))return full;
    // [Debug] FOVNumpad: the first game's keypad FOV keys for unbound FOV actions.
    if(settings_.fov_numpad && a>=FOV10 && a<=FOV120 && b.key==SDL_SCANCODE_UNKNOWN) {
        static const SDL_Scancode keypad[12]={SDL_SCANCODE_KP_1,SDL_SCANCODE_KP_2,SDL_SCANCODE_KP_3,SDL_SCANCODE_KP_4,
            SDL_SCANCODE_KP_5,SDL_SCANCODE_KP_6,SDL_SCANCODE_KP_7,SDL_SCANCODE_KP_8,SDL_SCANCODE_KP_9,
            SDL_SCANCODE_KP_MINUS,SDL_SCANCODE_KP_PLUS,SDL_SCANCODE_KP_PERIOD};
        if(key_down(keypad[a-FOV10]))return full;
    }
    return pad_value(profile_binding(settings_,a));
}

FieldInput Controls::field(Context context,bool focused) {
    focused_=focused;
    for(auto& p:pads_) {
        if(!focused)block_held(p);
        else for(int code=1;code<=pad_max;++code)
            if(p.blocked.test(code) && !device_value(p,code,false))p.blocked.reset(code);
    }
    FieldInput out;
    auto& in=out.player;
    const bool changed=first_ || context!=context_;
    context_=context;
    capture(context==Context::flight && focused && settings_.mouse && settings_.capture_flight);
    // Wheel steps: one field of the wheel code, then at least one field released.
    pulse_up_=pulse_horizontal_=0;
    if(settings_.mouse && settings_.mouse_buttons) {
        const auto now=SDL_GetTicks();
        if(const int s=wheel_step_.step(wheel_,now,unsigned(settings_.wheel_step_ms)))pulse_up_=s>0?9:10;
        if(const int s=wheel_x_step_.step(wheel_x_,now,unsigned(settings_.wheel_step_ms)))pulse_horizontal_=s>0?12:11;
    }
    wheel_=wheel_x_=0;
    std::array<int,action_count> value{};
    for(int a=0;a<action_count;++a)value[a]=focused?raw(Action(a),context):0;
    // An input held across a change of screen acts only after it is released,
    // as in the first game: the click that starts a mission does not fire.
    if(changed) {
        // Only inputs already held in the previous field are blocked; a key
        // pressed in the very field the screen changes still counts.
        for(int a=0;a<action_count;++a)blocked_[a]=value[a]>0 && raw_previous_[a];
        look_ready_=false;mouse_rem_x_=mouse_rem_y_=stick_rem_x_=stick_rem_y_=0;
        first_=false;
    }
    std::array<bool,action_count> down{};
    for(int a=0;a<action_count;++a) {
        if(!value[a])blocked_[a]=false;
        down[a]=value[a]>0 && !blocked_[a];
    }
    auto edge=[&](Action a){return down[a] && !previous_[a];};
    trace_={};
    if(context==Context::flight) {
        const bool modern=settings_.profile==PadProfile::modern;
        for(int a=0;a<flight_action_count;++a) {
            if(pad_bit[a]<0)continue;
            bool held=down[a];
            // Modern look bindings steer by look; keyboard and mouse bindings still press.
            if(modern && look_action(Action(a))) {
                const auto& b=settings_.bindings[a];
                held=!blocked_[a] && focused && (key_down(b.key) || mouse_down(b.mouse));
            }
            if(held)in.pad|=1u<<pad_bit[a];
        }
        in.hover_down=down[HoverDown];
        in.previous_weapon=edge(WeaponSelectDown);
        in.pause=edge(Pause);
        const bool turning=in.pad&((1u<<6)|(1u<<7)), pitching=in.pad&((1u<<4)|(1u<<5));
        // Mouse look: the first game's displacement, skipped for the first
        // field after capture and while a turn or pitch key is held.
        int yaw=0,pitch=0;
        if(settings_.mouse && focused) {
            const bool sane=std::abs(mouse_dx_)<=mouse_outlier && std::abs(mouse_dy_)<=mouse_outlier;
            if(look_ready_ && sane) {
                if(!turning)yaw=mouse_angle(mouse_dx_,unsigned(settings_.sensitivity_x),mouse_rem_x_);else mouse_rem_x_=0;
                // Moving the mouse away from you raises the nose unless InvertY.
                if(!pitching)pitch=-mouse_angle(settings_.invert_y?-mouse_dy_:mouse_dy_,unsigned(settings_.sensitivity_y),mouse_rem_y_);
                else mouse_rem_y_=0;
            }
            look_ready_=true;
        }
        trace_.mouse_dx=mouse_dx_;trace_.mouse_dy=mouse_dy_;
        // Stick look: 20 ms of game time per field at the configured counts a second.
        int sx=0,sy=0;
        if(modern) {
            sx=(blocked_[TurnRight]?0:value[TurnRight])-(blocked_[TurnLeft]?0:value[TurnLeft]);
            sy=(blocked_[PitchDown]?0:value[PitchDown])-(blocked_[PitchUp]?0:value[PitchUp]);
            // Key and mouse presses are already in the pad bits, not the stick.
            for(Action a:{TurnLeft,TurnRight,PitchDown,PitchUp}) {
                const auto& b=settings_.bindings[a];
                if(focused && (key_down(b.key) || mouse_down(b.mouse))) {
                    if(a==TurnLeft || a==TurnRight)sx=0;else sy=0;
                }
            }
        } else if(focused) {
            sx=pad_value(65)-pad_value(64);
            sy=pad_value(66)-pad_value(67);
            if(changed) {stick_held_=sx || sy;}
            if(stick_held_ && !sx && !sy)stick_held_=false;
            if(stick_held_)sx=sy=0;
        }
        if(settings_.invert_pitch && modern)sy=-sy;
        trace_.stick_yaw=sx;trace_.stick_pitch=sy;
        if(!turning)yaw+=stick_angle(sx,settings_.counts_per_second,20,stick_rem_x_);else stick_rem_x_=0;
        // A positive stick value lowers the nose (push forward), as in the first game.
        if(!pitching)pitch-=stick_angle(sy,settings_.counts_per_second,20,stick_rem_y_);else stick_rem_y_=0;
        in.look_yaw=yaw;in.look_pitch=pitch;
    } else {
        in.confirm=edge(Confirm);
        in.pause=edge(Pause);
        in.back=edge(Back);
        in.restart=edge(Restart);
        out.quit=edge(Quit);
        out.save_game=edge(SaveGame);out.load_game=edge(LoadGame);
    }
    if((context==Context::menu || context==Context::movie) && settings_.mouse) {
        // The pointer, from the last motion or the current position after capture ends.
        if(!pointer_known_) {SDL_GetMouseState(&pointer_x_,&pointer_y_);pointer_known_=true;}
        const bool left=focused && (mouse_held_.test(1) || mouse_latch_.test(1));
        if(changed)click_blocked_=left;
        if(!left)click_blocked_=false;
        out.pointer_held=left && !click_blocked_;
        out.click=left && !click_previous_ && !click_blocked_;
        click_previous_=left;
        out.pointer_x=pointer_x_;out.pointer_y=pointer_y_;
        out.pointer=focused && mouse_navigation_ && last_device_==Device::keyboard_mouse;
    } else {
        click_previous_=mouse_held_.test(1);
        if(captured_)pointer_known_=false;
    }
    for(int a=0;a<action_count;++a)previous_[a]=down[a];
    for(int a=0;a<action_count;++a)raw_previous_[a]=value[a]>0;
    was_down_=down_;down_=down;
    if(camera_mode_ && context==Context::flight) {
        // The free camera owns the flight inputs and the mouse.
        in.pad=0;in.look_yaw=in.look_pitch=0;in.previous_weapon=false;in.hover_down=false;
        mouse_rem_x_=mouse_rem_y_=stick_rem_x_=stick_rem_y_=0;
    }
    trace_.pad=in.pad;trace_.look_yaw=in.look_yaw;trace_.look_pitch=in.look_pitch;
    trace_.wheel=pulse_up_?(pulse_up_==9?1:-1):0;trace_.captured=captured_;
    static_assert(action_count<=64,"input trace must hold every action");
    for(int a=0;a<action_count;++a)if(down[a])trace_.keys|=std::uint64_t{1}<<a;
    key_latch_.reset();mouse_latch_.reset();
    for(auto& p:pads_)p.latch.reset();
    mouse_dx_=mouse_dy_=0;
    return out;
}

bool Controls::held_now(Action a) const {
    const auto& b=settings_.bindings[a];
    if(key_down(b.key) && SDL_GetKeyboardState(nullptr)[b.key])return true;
    if(settings_.mouse && settings_.mouse_buttons && b.mouse>=1 && b.mouse<=8 && mouse_held_.test(b.mouse))return true;
    return pad_value(profile_binding(settings_,a))>0;
}
Controls::Navigation Controls::navigation() {
    Navigation n;
    const Uint8* k=SDL_GetKeyboardState(nullptr);
    auto pad=[&](SDL_GameControllerButton b) {return pad_value(int(b)+1)>0;};
    auto stick=[&](SDL_GameControllerAxis axis,int sign) {
        if(!settings_.controller || !focused_)return false;
        const int code=pad_axis_base+2*int(axis)+(sign>0);
        for(const auto& p:pads_)if(!p.blocked.test(code) && SDL_JoystickGetAttached(p.stick)) {
            const int value=p.handle?SDL_GameControllerGetAxis(p.handle,axis):
                (int(axis)<SDL_JoystickNumAxes(p.stick)?SDL_JoystickGetAxis(p.stick,int(axis)):0);
            // Preserve the existing menu threshold in raw SDL units. Flight
            // uses dead-zone-rescaled magnitude, which would raise this threshold.
            if(sign*value>16000)return true;
        }
        return false;
    };
    const bool held[8]={
        k[SDL_SCANCODE_UP] || pad(SDL_CONTROLLER_BUTTON_DPAD_UP) || stick(SDL_CONTROLLER_AXIS_LEFTY,-1) || key_latch_.test(SDL_SCANCODE_UP),
        k[SDL_SCANCODE_DOWN] || pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN) || stick(SDL_CONTROLLER_AXIS_LEFTY,1) || key_latch_.test(SDL_SCANCODE_DOWN),
        k[SDL_SCANCODE_LEFT] || pad(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || stick(SDL_CONTROLLER_AXIS_LEFTX,-1) || key_latch_.test(SDL_SCANCODE_LEFT),
        k[SDL_SCANCODE_RIGHT] || pad(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || stick(SDL_CONTROLLER_AXIS_LEFTX,1) || key_latch_.test(SDL_SCANCODE_RIGHT),
        k[SDL_SCANCODE_PAGEUP] || pad(SDL_CONTROLLER_BUTTON_LEFTSHOULDER),
        k[SDL_SCANCODE_PAGEDOWN] || pad(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER),
        bool(k[SDL_SCANCODE_HOME]), bool(k[SDL_SCANCODE_END])};
    const auto now=SDL_GetTicks();
    bool fire[8]{};
    for(int i=0;i<8;++i) {
        if(!held[i]) {nav_since_[i]=0;continue;}
        if(!nav_since_[i]) {nav_since_[i]=now|1;nav_next_[i]=now+400;fire[i]=true;}
        else if(i<6 && std::int32_t(now-nav_next_[i])>=0) {fire[i]=true;nav_next_[i]=now+80;}
    }
    n.scroll=int(held[1])-int(held[0]);
    n.step=(fire[1]?1:0)-(fire[0]?1:0)+(fire[5]?10:0)-(fire[4]?10:0);
    n.adjust=(fire[3]?1:0)-(fire[2]?1:0);
    n.home=fire[6];n.end=fire[7];
    n.shift=k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT];
    n.wheel=trace_.wheel;
    return n;
}
std::array<int,2> Controls::take_camera_mouse() {
    std::array<int,2> out{camera_dx_,camera_dy_};
    camera_dx_=camera_dy_=0;
    if(std::abs(out[0])>mouse_outlier || std::abs(out[1])>mouse_outlier)out={0,0};
    return out;
}

std::string Controls::label(Action a) const {
    const auto& b=settings_.bindings[a];
    if(last_device_==Device::controller && settings_.controller && !pads_.empty()) {
        const auto it=std::find_if(pads_.begin(),pads_.end(),[&](const auto& p){return p.id==last_pad_;});
        const auto& pad=it==pads_.end()?pads_.front():*it;
        int code=profile_binding(settings_,a);
        if(code && !pad.handle && code<raw_button_base) {
            if(code>=12 && code<=15 && SDL_JoystickNumHats(pad.stick)>0) {
                static const int directions[]={0,2,3,1};code=raw_hat_base+directions[code-12];
            } else code=code<pad_axis_base?raw_button_base+code-1:raw_axis_base+code-pad_axis_base;
        }
        if(code)return pad_label(code);
    }
    if(b.key!=SDL_SCANCODE_UNKNOWN)return key_label(b.key);
    if(settings_.mouse && b.mouse)return mouse_label(b.mouse);
    return "";
}

std::vector<std::string> Controls::take_notes() {
    std::vector<std::string> out;
    out.swap(notes_);
    return out;
}
std::string Controls::connected() const {
    if(!settings_.controller)return "controllers off";
    if(pads_.empty())return "no controller connected";
    std::string out;
    for(const auto& p:pads_)out+=(out.empty()?"":", ")+p.name+" ("+p.device+")";
    return out;
}

void Controls::rumble(unsigned strength,unsigned milliseconds) {
    // A stop must reach every open device even after input switches to mouse,
    // or after the player disables the setting.
    if(strength && (!settings_.vibration || last_device_!=Device::controller))return;
    strength=std::min(strength,65535u);
    for(auto& pad:pads_)if(!strength || pad.id==last_pad_) {
        if(pad.handle)SDL_GameControllerRumble(pad.handle,Uint16(strength),Uint16(strength/2),milliseconds);
        else if(pad.stick)SDL_JoystickRumble(pad.stick,Uint16(strength),Uint16(strength/2),milliseconds);
    }
}
} // namespace woj::controls
