#include "controls_page.hpp"
#include "../../../shared/settings_layout.h"
#include <algorithm>
#include <cmath>

namespace woj::mission {
namespace {
using namespace controls;
constexpr int visible=GP_LIST_VISIBLE,first_y=GP_LIST_Y,pitch=GP_LIST_PITCH,bar_x=GP_BAR_X+2;
constexpr unsigned ink=0xffffff,gold=0xffbc55,dim=0xababab;
enum OptionID {mouse_enabled,capture_mouse,mouse_buttons,invert_mouse,sensitivity_x,sensitivity_y,wheel,
               device,layout,pad_enabled,invert_pitch,vibration,dead_zone,look_speed,option_count};
struct Option {
    const char *name,*key;
    bool Settings::*flag=nullptr;
    int Settings::*number=nullptr;
    int low=0,high=0,step=1;
};
constexpr Option options[]={
    {"Mouse input","Enabled",&Settings::mouse},{"Capture flight mouse","CaptureFlightMouse",&Settings::capture_flight},
    {"Mouse buttons","Buttons",&Settings::mouse_buttons},{"Invert mouse Y","InvertY",&Settings::invert_y},
    {"Sensitivity X","SensitivityX",nullptr,&Settings::sensitivity_x,1,400,5},
    {"Sensitivity Y","SensitivityY",nullptr,&Settings::sensitivity_y,1,400,5},
    {"Wheel interval (ms)","WheelStepMilliseconds",nullptr,&Settings::wheel_step_ms,60,500,10},
    {"Device","Device"},{"Layout","Profile"},{"Gamepad input","Enabled",&Settings::controller},
    {"Invert pitch","InvertPitch",&Settings::invert_pitch},{"Vibration","Vibration",&Settings::vibration},
    {"Stick dead zone","StickDeadzone",nullptr,&Settings::deadzone,0,32000,256},
    {"Look speed","StickCountsPerSecond",nullptr,&Settings::counts_per_second,1,10000,50}
};
static_assert(std::size(options)==option_count);
constexpr const char* layout_names[]={"Modern / editable","Weapons of Justice","WoJ Analog 2"};
constexpr int debug_heading=action_count;
std::string option_token(const Settings& s,int id) {
    const auto& o=options[id];
    if(id==device)return s.device;
    if(id==layout)return to_string(s.profile);
    if(o.flag)return s.*o.flag?"true":"false";
    return std::to_string(s.*o.number);
}
int binding(const Binding& b,int column) {return column==0?int(b.key):column==1?b.mouse:b.pad;}
void set_binding(Binding& b,int column,int code) {
    if(column==0)b.key=SDL_Scancode(code);
    else if(column==1)b.mouse=code;
    else b.pad=code;
}
}
void ControlEditor::begin(std::string ini) {
    opened=std::move(ini);
    if(!display::parse(opened).supported)throw std::runtime_error("Unsupported controls configuration version.");
    initial_=draft=controls::parse(opened).settings;
    message.clear();capture_=consumed_=delete_=enter_=escape_=false;
    tab(false);
}
void ControlEditor::tab(bool gamepad) {
    pad_=gamepad;row_=gamepad?1:0;column_=gamepad?2:0;top_=0;drag_=false;
    items_.clear();
    auto add_options=[&](int first,int end){for(int i=first;i<end;++i)items_.push_back(-1-i);};
    if(pad_)add_options(device,option_count);
    for(int i=0;i<action_count;++i) {
        if(i==Pause && !pad_)add_options(0,device);
        if(i==FreeCamera)items_.push_back(debug_heading);
        items_.push_back(i);
    }
}
void ControlEditor::preview(Controls& input) {
    auto settings=initial_;
    if(pad_) {settings.controller=true;settings.device=draft.device;}
    input.menu_settings(settings);
}
std::string ControlEditor::option_value(int id) const {
    if(id==device)return device_label_;
    if(id==layout)return layout_names[int(draft.profile)];
    if(options[id].flag)return draft.*options[id].flag?"On":"Off";
    return option_token(draft,id);
}
void ControlEditor::adjust(int id,int direction,Controls& input) {
    const auto& o=options[id];
    if(id==device) {
        auto list=input.devices();
        list.insert(list.begin(),{"auto","Auto"});
        const auto it=std::find_if(list.begin(),list.end(),[&](const auto& d){return d.first==draft.device;});
        const int index=it==list.end()?0:std::clamp(int(it-list.begin())+direction,0,int(list.size())-1);
        draft.device=list[index].first;preview(input);
    } else if(id==layout)draft.profile=PadProfile((int(draft.profile)+direction+3)%3);
    else if(o.flag)draft.*o.flag=!(draft.*o.flag);
    else draft.*o.number=std::clamp(draft.*o.number+direction*o.step,o.low,o.high);
}
void ControlEditor::defaults() {
    const auto stock=controls::defaults();
    for(int item:items_) {
        if(item<0) {
            const int id=-1-item;
            const auto& o=options[id];
            if(o.flag)draft.*o.flag=stock.*o.flag;
            else if(o.number)draft.*o.number=stock.*o.number;
            else if(id==layout)draft.profile=stock.profile;
        } else if(item<action_count) {
            for(int c=pad_?2:0;c<=(pad_?2:1);++c)set_binding(draft.bindings[item],c,binding(stock.bindings[item],c));
        }
    }
}
void ControlEditor::assign(int column,int code) {
    const auto a=Action(items_.at(row_-2));
    for(int i=0;code && i<action_count;++i) {
        if(conflicting_bindings(a,Action(i)) && binding(draft.bindings[i],column)==code)
            set_binding(draft.bindings[i],column,0);
    }
    set_binding(draft.bindings[a],column,code);
    column_=column;
}
bool ControlEditor::event(const SDL_Event& e,const Controls& input,const Renderer& renderer) {
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        capture_=drag_=enter_=escape_=delete_=false;consumed_=true;
        return false;
    }
    if(!capture_) {
        if(e.type==SDL_KEYDOWN && !e.key.repeat) {
            delete_|=e.key.keysym.scancode==SDL_SCANCODE_DELETE;
            enter_|=e.key.keysym.scancode==SDL_SCANCODE_RETURN;
            escape_|=e.key.keysym.scancode==SDL_SCANCODE_ESCAPE;
        }
        return false;
    }
    if(!capture_ready_)return false;
    int code=0,col=column_;
    if(e.type==SDL_KEYDOWN && !e.key.repeat) {
        const auto scan=e.key.keysym.scancode;
        if(scan==SDL_SCANCODE_ESCAPE) {capture_=false;consumed_=true;return true;}
        if(scan!=SDL_SCANCODE_BACKSPACE) {
            if(pad_)return true;
            if(key_token(scan)=="KEY_NONE") {message="Choose another key";return true;}
            col=0;code=scan;
        }
    } else if(e.type==SDL_MOUSEBUTTONDOWN) {
        const auto pos=renderer.frontend_point(e.button.x,e.button.y);
        const bool footer=e.button.button==SDL_BUTTON_LEFT && pos[1]>=213 && pos[1]<245;
        if(footer && pos[0]>=120 && pos[0]<221) {capture_=false;consumed_=true;return true;}
        if(!(footer && pos[0]>=270 && pos[0]<404)) {
            if(pad_)return true;
            col=1;code=mouse_code(e.button.button);
        }
    } else if(!pad_ && e.type==SDL_MOUSEWHEEL) {
        int x=e.wheel.x,y=e.wheel.y;
        if(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED){x=-x;y=-y;}
        if(!x && !y)return true;
        col=1;code=y?(y>0?9:10):(x<0?11:12);
    } else if(pad_ && (code=input.binding_event(e)))col=2;
    else return false;
    assign(col,code);
    capture_=false;consumed_=true;message.clear();
    return true;
}
ControlEditor::Result ControlEditor::field(const FieldInput& in,const Controls::Navigation& nav,Controls& input,const Renderer& renderer) {
    const bool enter=enter_ || in.player.confirm, back=escape_ || in.player.back || in.player.pause, del=delete_;
    escape_=enter_=delete_=false;
    if(consumed_){consumed_=false;input.rearm();return editing;}
    if(capture_) {
        if(pad_ && !input.has_pad()) {
            capture_=false;message="Gamepad disconnected";input.rearm();
        } else if(!input.down(Confirm) && !in.pointer_held && !SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_RETURN])capture_ready_=true;
        return editing;
    }
    if(back)return cancel;
    const int last=footer();
    const auto xy=renderer.frontend_point(in.pointer_x,in.pointer_y);
    const double x=xy[0],y=xy[1];
    const auto devices=pad_?input.devices():std::vector<std::pair<std::string,std::string>>{};
    if(pad_) {
        device_label_=draft.device=="auto"?(devices.empty()?"Auto (no gamepad)":"Auto"):"Disconnected";
        for(const auto& d:devices)if(d.first==draft.device)device_label_=d.second.substr(0,22);
    }
    auto select=[&](int r,int direction) {
        row_=std::clamp(r,0,last+2);
        if(row_>=2 && row_<last) {
            if(items_[row_-2]==debug_heading)row_+=direction<0?-1:1;
            top_=std::clamp(top_,row_-2-visible+1,row_-2);
        }
    };
    if(nav.home || nav.end || nav.step) {
        const int step=std::abs(nav.step)==10?(nav.step<0?-visible:visible):nav.step;
        select(nav.home?0:nav.end?last+2:row_+step,step);
    }
    if(!in.pointer_held)drag_=false;
    if(in.click && x>=bar_x-6 && x<=bar_x+8 && y>=first_y && y<first_y+visible*pitch)drag_=true;
    const int max_top=int(items_.size())-visible;
    if(drag_) {top_=std::clamp(int(std::lround((y-first_y)*max_top/(visible*pitch))),0,max_top);return editing;}
    top_=std::clamp(top_-nav.wheel*2,0,max_top);
    bool click=false;
    int direction=nav.adjust;
    if(in.click && x>=38 && x<464) {
        if(y>=29 && y<49){row_=x<260?0:1;click=true;}
        else if(y>=218 && y<247){row_=last+(x<159?0:x<357?1:2);click=true;}
        else if(y>=first_y && y<first_y+visible*pitch) {
            const int item=top_+int(y-first_y)/pitch;
            if(items_[item]!=debug_heading) {
                row_=item+2;click=true;
                if(items_[item]<0)direction=x<284?-1:1;
                else column_=pad_?2:(x<346?0:1);
            }
        }
    }
    if(row_<2 && (enter || click || direction)) {
        tab(direction?direction>0:row_==1);preview(input);message.clear();return editing;
    }
    if(row_>=last) {
        if(enter || click) {
            if(row_==last)return cancel;
            if(row_==last+2)return accept;
            defaults();message="Defaults loaded";input.rearm();
        }
        return editing;
    }
    if(row_<2)return editing;
    const int item=items_[row_-2];
    if(item<0) {
        if(direction || enter || click){adjust(-1-item,direction?direction:1,input);message.clear();}
        return editing;
    }
    if(direction && !pad_)column_=direction>0?1:0;
    if(!enter && !click && !del)return editing;
    if(pad_ && draft.profile!=PadProfile::modern)message="Choose Modern / editable to change a binding";
    else if(del){assign(column_,0);message.clear();}
    else if(pad_ && !input.has_pad())message="Connect or select a gamepad";
    else {capture_=true;capture_ready_=false;input.arm_binding_capture();message.clear();}
    return editing;
}
void ControlEditor::view(Panel::Frontend& page,const Controls&) const {
    page.prompts=false;
    auto text=[&](std::string s,float x,float y,unsigned colour=ink,bool title=false) {
        page.text.push_back({std::move(s),x,y,title,colour});
    };
    auto colour=[&](int row){return row_==row?gold:ink;};
    text("CONTROLS",-1,9,gold,true);
    text("Mouse and keyboard",72,33,row_==0?gold:pad_?dim:ink);
    text("Gamepad",325,33,row_==1?gold:pad_?ink:dim);
    text(items_[top_]>=first_debug_action?"Debug controls":"Action",44,52,gold);
    text(pad_?"Gamepad":"Keyboard",249,52,gold);
    if(!pad_)text("Mouse",356,52,gold);
    for(int k=0;k<visible;++k) {
        const int idx=top_+k,item=items_[idx],r=2+idx;
        const float y=first_y+k*pitch;
        if(item==debug_heading){text("Debug controls",44,y,gold);continue;}
        if(item<0) {
            const int id=-1-item;
            text(options[id].name,44,y,colour(r));
            text("<",249,y,colour(r));text(option_value(id),280,y,colour(r));text(">",447,y,colour(r));
        } else {
            const auto a=Action(item);
            const auto& b=draft.bindings[a];
            text(info(a).label,44,y,colour(r));
            auto cell=[&](int c,float x,const std::string& value) {
                text(value.empty()?"-":value,x,y,row_==r && column_==c?gold:ink);
            };
            if(pad_)cell(2,249,pad_label(profile_binding(draft,a)));
            else {cell(0,249,key_label(b.key));cell(1,356,mouse_label(b.mouse));}
        }
    }
    const float track=visible*pitch,thumb=track*visible/items_.size();
    page.fills.push_back({bar_x,first_y,3,track,dim,.65f});
    page.fills.push_back({bar_x-1,first_y+(track-thumb)*top_/(items_.size()-visible),5,thumb,gold,1});
    text("Cancel",49,228,colour(footer()));text("Restore defaults",195,228,colour(footer()+1));text("OK",414,228,colour(footer()+2));
    if(!message.empty() && !capture_)text(message,-1,211,gold);
    if(capture_) {
        // This modal must be drawn after table ink, not just after its background.
        page.text.clear();page.fills.clear();
        text("CONTROLS",-1,24,gold,true);text(info(Action(items_[row_-2])).label,-1,72,gold);
        text(pad_?"Press a button or move an axis":"Press a key, mouse button or scroll",-1,109);
        text("Esc cancels     Backspace clears",-1,143);
        if(!message.empty())text(message,-1,174,gold);
        text("Cancel",148,221);text("Clear binding",284,221);
    }
}
std::vector<display::Change> ControlEditor::changes() const {
    std::vector<display::Change> result;
    for(int id=0;id<option_count;++id)
        if(option_token(initial_,id)!=option_token(draft,id))
            result.push_back({id<device?"Mouse":"Controller",options[id].key,option_token(draft,id)});
    for(int i=0;i<action_count;++i) {
        const auto a=Action(i);
        for(int c=0;c<3;++c) {
            const int code=binding(draft.bindings[i],c);
            if(code==binding(initial_.bindings[i],c))continue;
            const char* section=c==2?"PadMap":c==0?(debug_action(a)?"DebugKey":"Keyboard"):(debug_action(a)?"DebugMouse":"MouseBindings");
            result.push_back({section,c==0 && !debug_action(a)?info(a).keyboard:info(a).binding,
                              c==0?key_token(SDL_Scancode(code)):std::to_string(code)});
        }
    }
    return result;
}
}
