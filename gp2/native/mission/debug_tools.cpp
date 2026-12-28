#include "platform/windows_host_file.hpp"
#include "debug_tools.hpp"
#include "player_view.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

namespace woj::debug {
namespace fs=std::filesystem;
using namespace woj::controls;
using mission::Screen;
using mission::PlayerInput;
namespace {
constexpr double pi=3.14159265358979323846;
constexpr double count_angle=0.15*pi/180;   // the first game's 0.15 degrees a mouse count
constexpr std::size_t seek_step=250;          // five seconds of 50 Hz fields
std::string clock_text(double seconds) {
    const int t=int(seconds);
    char out[24];std::snprintf(out,sizeof out,"%d:%02d",t/60,t%60);
    return out;
}
std::string read_file(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
unsigned flags(const PlayerInput& in) {
    return unsigned(in.previous_weapon)|unsigned(in.confirm)<<1|unsigned(in.pause)<<2|unsigned(in.back)<<3|unsigned(in.restart)<<4|unsigned(in.hover_down)<<5;
}
} // namespace

const std::vector<MissionChoice>& mission_choices() {
    static const std::vector<MissionChoice> list={
        {"story",1,"Back on Patrol"},{"story",2,"Gang Warfare"},{"story",3,"Remote Control"},{"story",4,"Desperate measures"},
        {"story",5,"Syndicate operations"},{"story",6,"Live Export"},{"story",7,"The Rhino"},{"story",8,"Hostage situation"},
        {"story",9,"Stealth Option"},{"story",10,"Calm before the storm"},{"story",11,"Distress Call"},{"story",12,"Rearguard"},
        {"story",13,"Dasa Kamov"},{"story",14,"Testing Ground"},{"story",15,"Last stand"},{"story",16,"Hit and Run"},
        {"story",17,"The Defector"},{"story",18,"First Assault"},{"story",19,"Planetary Defences"},{"story",20,"Supply Raid"},
        {"story",21,"Colony transmitter"},{"story",22,"Critical Point"},{"story",23,"Back at H.Q"},{"story",24,"Escape attempt"},
        {"story",25,"Low Orbit"},{"story",26,"The Barrosa"},{"story",27,"Asteroid Escort"},{"story",28,"Mining Platform"},
        {"story",29,"Shutdown"},{"story",30,"Final Assault"},
        {"bonus",1,"Simulator"},{"bonus",2,"Urban Race"},{"bonus",3,"Credits"},{"bonus",4,"Traitors"},
        {"bonus",5,"Total Annihilation"},{"bonus",6,"Mining Race"},{"bonus",7,"Ammo Recovery"},{"bonus",8,"Raptor Alternative 1"},
        {"bonus",9,"Raptor Alternative 2"},{"bonus",10,"Tech staff delivery"},{"bonus",11,"Secret Name 11"},
        {"bonus",12,"Secret Name 12"},{"bonus",13,"Secret Name 13"},{"bonus",14,"Secret Name 14"},{"bonus",15,"Secret Name 15"}};
    return list;
}

fs::path demo_directory() {
#ifdef _WIN32
    if(auto path=gp::host::environment_path(L"XDG_DATA_HOME");path && path->is_absolute())return *path/L"gpolice-woj/demos";
    if(auto path=gp::host::environment_path(L"LOCALAPPDATA");path && path->is_absolute())return *path/L"GPoliceWeaponsOfJustice/demos";
    throw std::runtime_error("No private GP2 data directory; set LOCALAPPDATA or XDG_DATA_HOME");
#else
    if(const char* d=std::getenv("XDG_DATA_HOME"); d && *d && fs::path(d).is_absolute())return fs::path(d)/"gpolice-woj/demos";
    if(const char* h=std::getenv("HOME"); h && *h)return fs::path(h)/".local/share/gpolice-woj/demos";
    return fs::current_path()/"demos";
#endif
}

std::string demo_text(const Demo& d) {
    std::ostringstream o;
    o<<"woj-demo 1\n";
    o<<"mission "<<d.mission<<"\n";
    o<<"identity "<<d.identity<<"\n";
    o<<"title "<<d.title<<"\n";
    o<<"created "<<d.created<<"\n";
    o<<"clip "<<d.clip_start<<' '<<d.clip_end<<"\n";
    o<<"fields "<<d.entries.size()<<"\n";
    char extent[40];
    for(const auto& e:d.entries) {
        std::snprintf(extent,sizeof extent,"%.17g",e.extent);
        o<<"e "<<e.in.pad<<' '<<e.last_pad<<' '<<e.in.look_yaw<<' '<<e.in.look_pitch<<' '<<flags(e.in)<<' '<<extent<<' '<<e.fov;
        for(const auto& [slot,value]:e.ammo)o<<" a "<<slot<<' '<<value;
        o<<'\n';
    }
    o<<"end\n";
    return o.str();
}

std::optional<Demo> parse_demo(std::string_view text,std::string& error,bool allow_empty,std::size_t max_fields) {
    Demo d;
    std::istringstream in{std::string(text)};
    std::string line;
    if(!std::getline(in,line) || line!="woj-demo 1") {error="not a Weapons of Justice demo (version 1)";return std::nullopt;}
    std::size_t fields=0;bool ended=false;
    auto rest=[](const std::string& l,std::size_t n){return l.size()>n?l.substr(n):std::string();};
    while(std::getline(in,line)) {
        if(line.rfind("mission ",0)==0)d.mission=rest(line,8);
        else if(line.rfind("identity ",0)==0)d.identity=rest(line,9);
        else if(line.rfind("title ",0)==0)d.title=rest(line,6);
        else if(line.rfind("created ",0)==0)d.created=rest(line,8);
        else if(line.rfind("clip ",0)==0) {
            std::istringstream r(rest(line,5));
            if(!(r>>d.clip_start>>d.clip_end)) {error="invalid clip line";return std::nullopt;}
        } else if(line.rfind("fields ",0)==0) {
            std::istringstream r(rest(line,7));
            if(!(r>>fields) || fields>max_fields) {error="invalid field count";return std::nullopt;}
            d.entries.reserve(fields);
        } else if(line.rfind("e ",0)==0) {
            std::istringstream r(rest(line,2));
            Entry e;unsigned f=0;
            if(!(r>>e.in.pad>>e.last_pad>>e.in.look_yaw>>e.in.look_pitch>>f>>e.extent>>e.fov) || e.in.pad>0x7fff ||
               !std::isfinite(e.extent) || e.extent<1 || e.extent>8) {
                error="invalid field "+std::to_string(d.entries.size());return std::nullopt;
            }
            e.in.previous_weapon=f&1;e.in.confirm=f&2;e.in.pause=f&4;e.in.back=f&8;e.in.restart=f&16;e.in.hover_down=f&32;
            std::string tag;
            while(r>>tag) {
                int slot=0,value=0;
                if(tag!="a" || !(r>>slot>>value) || slot<0 || slot>14) {error="invalid ammunition change";return std::nullopt;}
                e.ammo.push_back({slot,value});
            }
            if(d.entries.size()>=max_fields) {error="too many fields";return std::nullopt;}
            d.entries.push_back(std::move(e));
        } else if(line=="end") {ended=true;break;}
    }
    if(!ended || d.entries.size()!=fields) {error="the file is incomplete";return std::nullopt;}
    if(d.clip_start>d.clip_end || d.clip_end>d.entries.size() || (d.clip_start==d.clip_end && !allow_empty)) {error="invalid clip range";return std::nullopt;}
    return d;
}

DebugTools::DebugTools(const Settings& settings,mission::Session& s,mission::MissionAudio& audio,std::string mission_key,int fov,Host host)
    : settings_(settings),s_(s),audio_(audio),mission_key_(std::move(mission_key)),base_fov_(fov),fov_(fov),host_(std::move(host)) {
    hud_visible_=settings_.hud_visible;
    camera_speed_=settings_.camera_speed;
    last_frame_=std::chrono::steady_clock::now();
}
DebugTools::~DebugTools() {finish();}

void DebugTools::toast(std::string text) {
    notes_.push_back(text);
    toast_=std::move(text);
    toast_until_=std::chrono::steady_clock::now()+std::chrono::milliseconds(2500);
}
std::vector<std::string> DebugTools::take_notes() {
    std::vector<std::string> out;out.swap(notes_);return out;
}
bool DebugTools::hud_hidden() const {return !hud_visible_;}
std::string DebugTools::state() const {
    std::string out;
    auto add=[&](const std::string& s){out+=(out.empty()?"":" ")+s;};
    if(camera_)add("freecam");
    if(time_stopped_)add("timestop");
    if(!hud_visible_)add("nohud");
    if(fov_!=base_fov_)add("fov"+std::to_string(fov_));
    if(record_start_)add("rec");
    if(list_==List::weapons)add("weapons");
    if(list_==List::browser)add("browser");
    if(list_==List::levels)add("levels");
    if(list_==List::save)add("save:"+std::to_string(selected_+1));
    if(list_==List::load)add("load:"+std::to_string(selected_+1));
    if(list_==List::overwrite)add("overwrite");
    if(list_==List::notice)add(save_succeeded_?"save-success":"save-error");
    if(playback_)add("play:"+std::to_string(playback_->position-playback_->demo.clip_start)+(playback_->paused?"p":""));
    if(catching_up_)add("catchup");
    return out.empty()?"-":out;
}

Context DebugTools::context(Screen screen,const Controls& c) const {
    if(list_!=List::none)return Context::menu;
    if(playback_)return c.held_now(DemoPointer)?Context::menu:Context::flight;
    return screen==Screen::flight?Context::flight:Context::menu;
}

void DebugTools::set_fov(int degrees) {
    fov_=degrees;
    if(host_.set_fov)host_.set_fov(degrees);
}

void DebugTools::journal(const PlayerInput& in,unsigned last_pad) {
    Entry e;
    e.in=in;e.last_pad=last_pad;e.extent=s_.presentation_extent();e.fov=s_.fov_degrees();
    e.ammo.swap(pending_ammo_);
    journal_.push_back(std::move(e));
}

void DebugTools::simulate(const Entry& e) {
    s_.set_last_pad(e.last_pad);
    s_.set_presentation_extent(e.extent);
    s_.set_fov_degrees(e.fov);
    if(!e.ammo.empty())s_.set_ammunition(e.ammo);
    s_.field(e.in);
    // A tutorial panel opened by the mission is dismissed, as the player did
    // before the next recorded field (that field restores its button state).
    if(s_.panel.screen==Screen::training) {PlayerInput dismiss;dismiss.confirm=true;s_.field(dismiss);}
}

void DebugTools::begin_catch_up(std::size_t target,bool restart) {
    if(restart) {s_.restart();catch_done_=0;}
    catch_target_=target;
    catching_up_=true;
    audio_.pause(true);
}

void DebugTools::start_recording() {
    if(playback_)return;
    record_start_=journal_.size();
    toast("Recording");
}
void DebugTools::stop_recording(bool announce) {
    if(!record_start_)return;
    const std::size_t start=*record_start_, end=journal_.size();
    record_start_.reset();
    if(end<=start) {if(announce)toast("Recording stopped: nothing was recorded");return;}
    Demo d;
    d.mission=mission_key_;d.identity=s_.simulation_identity();d.title=s_.mission_title();
    const std::time_t now=std::time(nullptr);
    char created[32],name[64];
    std::strftime(created,sizeof created,"%Y-%m-%d %H:%M:%S",std::localtime(&now));
    std::strftime(name,sizeof name,"%Y%m%d-%H%M%S",std::localtime(&now));
    d.created=created;d.clip_start=start;d.clip_end=end;
    d.entries.assign(journal_.begin(),journal_.begin()+std::ptrdiff_t(end));
    const auto dir=demo_directory();
    std::error_code ec;
    fs::create_directories(dir,ec);
    auto path=dir/(mission_key_+"-"+name+".wojdemo");
    for(int n=2;fs::exists(path,ec);++n)path=dir/(mission_key_+"-"+name+"-"+std::to_string(n)+".wojdemo");
    auto temporary=path;
    temporary+=".part";
    {
        std::ofstream out(temporary,std::ios::binary);
        out<<demo_text(d);
        if(!out) {toast("Cannot save the recording in "+dir.u8string());return;}
    }
    fs::rename(temporary,path,ec);
    if(ec) {toast("Cannot save the recording: "+ec.message());return;}
    notes_.push_back("demo saved: "+path.u8string());
    if(announce)toast("Saved "+clock_text(d.seconds())+" demo");
}
void DebugTools::finish() {stop_recording(false);}

void DebugTools::refresh_demos() {
    demos_.clear();
    std::error_code ec;
    const auto dir=demo_directory();
    if(fs::is_directory(dir,ec))for(const auto& f:fs::directory_iterator(dir,ec)) {
        if(f.path().extension()!=".wojdemo")continue;
        std::string error;
        if(auto d=parse_demo(read_file(f.path()),error)) {d->path=f.path();demos_.push_back(std::move(*d));}
        else notes_.push_back("demo skipped: "+f.path().u8string()+": "+error);
    }
    std::sort(demos_.begin(),demos_.end(),[](const Demo& a,const Demo& b){return a.created>b.created;});
}

void DebugTools::open_list(List l) {
    if(l==List::browser)stop_recording();
    list_=l;selected_=0;first_=0;
    if(l==List::weapons) {
        const auto& inv=s_.flight.inventory;
        ammo_edit_.assign(inv.slots.begin(),inv.slots.begin()+std::ptrdiff_t(inv.count));
        selected_=inv.primary==0 && inv.count>1?1:0;
    } else if(l==List::browser)refresh_demos();
    else if(l==List::save || l==List::load) {campaign_parent_=l;refresh_saves();}
}
void DebugTools::close_list() {list_=List::none;}

void DebugTools::refresh_saves() {
    for(int i=0;i<campaign_slot_count;++i) {
        saves_[i].reset();save_labels_[i]="empty";
        try {
            if(fs::exists(save_slot(i+1))) {
                auto saved=read_save(save_slot(i+1));
                save_labels_[i]="used";
                saves_[i]=std::move(saved);
            }
        } catch(const std::exception& e) {save_labels_[i]="invalid";notes_.push_back("Slot "+std::to_string(i+1)+": "+e.what());}
    }
}
void DebugTools::save_game(int slot) {
    try {
        if(!campaign_save_available(s_,host_.kind,host_.number) || playback_)
            throw std::runtime_error("Save after successfully completing a story mission");
        SavedGame save;save.completed=host_.number;
        if(host_.current_profile)save.profile=host_.current_profile();
        const auto now=std::time(nullptr);char stamp[32];
        std::strftime(stamp,sizeof stamp,"%Y-%m-%d %H:%M:%S",std::localtime(&now));save.created=stamp;
        write_save(save_slot(slot),save);
        overwrite_slot_=slot;
        campaign_notice(true,"Saved in slot "+std::to_string(slot)+". Continue from the mission results.");
        notes_.push_back("saved game: "+save_slot(slot).u8string());
    } catch(const std::exception& e) {
        notes_.push_back(std::string("Save failed: ")+e.what());
        campaign_notice(false,"Could not write this slot. The previous save has been kept. Check the save folder and available space.");
    }
}
void DebugTools::campaign_notice(bool success,std::string message) {
    save_succeeded_=success;campaign_message_=std::move(message);list_=List::notice;
}
void DebugTools::campaign_back() {
    if(list_==List::overwrite || (list_==List::notice && !save_succeeded_)) {
        const int slot=std::clamp(overwrite_slot_-1,0,campaign_slot_count-1);
        open_list(campaign_parent_);selected_=slot;
    } else close_list();
}
void DebugTools::activate_row(int row) {
    if(list_==List::notice) {campaign_back();return;}
    if(list_==List::overwrite) {
        if(row==1)save_game(overwrite_slot_);
        else campaign_back();
        return;
    }
    if(list_==List::save || list_==List::load) {
        if(row<0 || row>=campaign_slot_count)return;
        overwrite_slot_=row+1;
        try {
            if(list_==List::save) {
                if(fs::exists(save_slot(row+1))) {overwrite_slot_=row+1;list_=List::overwrite;selected_=first_=0;}
                else save_game(row+1);
            } else {
                if(!fs::exists(save_slot(row+1))) {
                    campaign_notice(false,"This slot is empty. Choose a slot containing a saved game.");return;
                }
                read_save(save_slot(row+1));
                if(host_.launch_save) {finish();host_.launch_save(save_slot(row+1));}
            }
        } catch(const std::exception& e) {
            notes_.push_back(std::string("Campaign slot failed: ")+e.what());
            campaign_notice(false,std::string(campaign_parent_==List::load?"Load failed: ":"Save failed: ")+e.what());
        }
        return;
    }
    if(list_==List::weapons) {
        std::vector<std::pair<int,int>> changes;
        const auto& inv=s_.flight.inventory;
        for(std::size_t i=0;i<ammo_edit_.size();++i)
            if(ammo_edit_[i]!=inv.slots[i])changes.push_back({int(i),ammo_edit_[i]});
        if(!changes.empty()) {
            s_.set_ammunition(changes);
            pending_ammo_.insert(pending_ammo_.end(),changes.begin(),changes.end());
            toast("Ammunition applied");
        }
        close_list();
    } else if(list_==List::browser) {
        if(row<0 || row>=int(demos_.size()))return;
        const auto& d=demos_[std::size_t(row)];
        if(d.mission!=mission_key_ || !s_.compatible_demo(d.identity)) {
            toast(d.mission!=mission_key_?"Recorded in "+d.title+": start that mission to play it":
                  "Recorded with other traffic or view settings");
            return;
        }
        auto demo=d;
        close_list();
        start_playback(std::move(demo));
    } else if(list_==List::levels) {
        if(row<0 || row>=int(mission_choices().size()))return;
        finish();
        close_list();
        if(host_.launch_mission)host_.launch_mission(mission_choices()[std::size_t(row)]);
    }
}

void DebugTools::list_field(Controls& c,FieldInput& in,const Controls::Navigation& nav,const mission::Renderer& renderer) {
    auto& p=in.player;
    if(campaign_open()) {
        const int rows=list_==List::overwrite?2:list_==List::notice?0:campaign_slot_count;
        if(rows) {
            if(nav.home)selected_=0;
            if(nav.end)selected_=rows-1;
            selected_=std::clamp(selected_+nav.step-nav.wheel+nav.adjust,0,rows-1);
        }
        const auto hit=in.pointer?renderer.debug_hit(s_.panel,in.pointer_x,in.pointer_y):mission::Renderer::DebugHit{};
        if(hit.kind==4 && hit.index<rows)selected_=hit.index;
        if(p.back || p.pause || (in.click && hit.kind==5))campaign_back();
        else if(p.confirm || (in.click && (hit.kind==4 || hit.kind==6)))activate_row(selected_);
        p={};in.quit=false;return;
    }
    int rows=0;
    if(list_==List::weapons)rows=int(ammo_edit_.size());
    else if(list_==List::browser)rows=int(demos_.size());
    else rows=int(mission_choices().size());
    const auto& inv=s_.flight.inventory;
    auto editable=[&](int row){return list_!=List::weapons || row!=inv.primary;};
    if(rows) {
        int step=nav.step-nav.wheel;
        if(nav.home)selected_=0;
        if(nav.end)selected_=rows-1;
        selected_=std::clamp(selected_+step,0,rows-1);
        if(in.pointer) {
            const auto hit=renderer.debug_hit(s_.panel,in.pointer_x,in.pointer_y);
            if(hit.kind==1 && hit.index<rows) {
                selected_=hit.index;
                if(in.click && list_!=List::weapons) {activate_row(selected_);p={};in.quit=false;return;}
            }
        }
        if(list_==List::weapons && nav.adjust && editable(selected_)) {
            int& v=ammo_edit_[std::size_t(selected_)];
            v=std::clamp((v<0?0:v)+nav.adjust*(nav.shift?5:1),0,99);
        }
    }
    if(selected_<first_)first_=selected_;
    if(selected_>=first_+mission::Renderer::debug_list_rows)first_=selected_-mission::Renderer::debug_list_rows+1;
    const bool close=p.back || p.pause || (list_==List::levels && c.pressed(Levels)) ||
                     (list_==List::browser && c.pressed(DemoBrowser)) || (list_==List::weapons && c.pressed(Weapons));
    if(p.confirm && rows)activate_row(selected_);
    else if(close) {if(list_==List::weapons)toast("Ammunition unchanged");close_list();}
    p={};in.quit=false;
}

void DebugTools::start_playback(Demo d) {
    Playback pb;
    pb.live=journal_;
    pb.live_hud=hud_visible_;
    pb.live_identity=s_.simulation_identity();
    s_.select_demo_entry(d.identity);
    pb.bar=settings_.demo_show_controls;
    pb.position=d.clip_start;
    pb.demo=std::move(d);
    playback_=std::move(pb);
    hud_visible_=false;
    camera_.reset();time_stopped_=false;
    catch_source_=&playback_->demo.entries;
    begin_catch_up(playback_->position,true);
    notes_.push_back("demo playback: "+playback_->demo.path.u8string());
}
void DebugTools::stop_playback() {
    if(!playback_)return;
    hud_visible_=playback_->live_hud;
    s_.select_demo_entry(playback_->live_identity);
    journal_=std::move(playback_->live);
    playback_.reset();
    camera_.reset();
    pointer_held_=false;
    // Rebuild the live flight and return to the pause panel it was left at.
    catch_source_=&journal_;
    catch_pause_after_=true;
    begin_catch_up(journal_.size(),true);
    toast("Restoring your flight");
}
void DebugTools::seek(long fields) {
    if(!playback_ || catching_up_)return;
    auto& pb=*playback_;
    const long target=std::clamp(long(pb.position)+fields,long(pb.demo.clip_start),long(pb.demo.clip_end));
    if(std::size_t(target)==pb.position)return;
    const bool back=std::size_t(target)<pb.position;
    pb.position=std::size_t(target);
    catch_source_=&pb.demo.entries;
    begin_catch_up(pb.position,back);
}

void DebugTools::playback_field(Controls& c,FieldInput& in,const mission::Renderer& renderer) {
    auto& pb=*playback_;
    auto& p=in.player;
    pointer_held_=c.held_now(DemoPointer);
    // Esc, Start or B leaves (Back is read here too: playback uses the flight context).
    if(p.pause || p.back || c.pressed(Back)) {p={};stop_playback();return;}
    if(c.pressed(DemoPause) || c.pressed(TimeStop))pb.paused=!pb.paused;
    if(c.pressed(DemoBack))seek(-long(seek_step));
    if(c.pressed(DemoForward))seek(long(seek_step));
    if(c.pressed(DemoStart))seek(-long(pb.position));
    if(c.pressed(DemoEnd))seek(long(pb.demo.clip_end));
    if(c.pressed(DemoBar))pb.bar=!pb.bar;
    if(c.pressed(DemoView)) {pb.view=(pb.view+1)%3;pb.look_yaw=pb.look_pitch=0;camera_.reset();}
    if(c.pressed(FreeCamera) && settings_.free_camera) {
        if(camera_)camera_.reset();
        else {
            const auto v=s_.panel.camera?*s_.panel.camera:mission::scene_view(s_.flight,s_.panel.external,s_.scenario.scriptedView());
            camera_=Camera{v.eye,v.yaw,v.pitch};
        }
    }
    bar_hover_=-1;
    if(pointer_held_ && pb.bar && in.pointer) {
        const auto hit=renderer.debug_hit(s_.panel,in.pointer_x,in.pointer_y);
        if(hit.kind==2)bar_hover_=hit.index;
        if(in.click) {
            if(hit.kind==2) {
                switch(hit.index) {
                case 0: seek(-long(pb.position));break;
                case 1: seek(-long(seek_step));break;
                case 2: pb.paused=!pb.paused;break;
                case 3: seek(long(seek_step));break;
                case 4: seek(long(pb.demo.clip_end));break;
                case 5: pb.bar=false;break;
                }
            } else if(hit.kind==3) {
                const auto target=pb.demo.clip_start+std::size_t(std::lround(hit.fraction*double(pb.demo.clip_end-pb.demo.clip_start)));
                seek(long(target)-long(pb.position));
            }
        }
        if(c.trace().wheel)seek(long(c.trace().wheel)*50);
    }
    p={};in.quit=false;
    if(!playback_ || catching_up_ || pb.paused)return;
    if(pb.position>=pb.demo.clip_end) {pb.paused=true;return;}
    simulate(pb.demo.entries[pb.position++]);
}

DebugTools::FieldResult DebugTools::field(Controls& c,FieldInput& in,const Controls::Navigation& nav,
                                          const mission::Renderer& renderer,bool) {
    FieldResult r;
    auto& p=in.player;
    if(catching_up_) {
        // Esc still leaves playback while a seek is rebuilding the mission.
        if(playback_ && (p.pause || p.back || c.pressed(Back)))stop_playback();
        p={};in.quit=false;return r;
    }
    // Debug actions that work on every screen.
    if(c.pressed(HUD)) {hud_visible_=!hud_visible_;toast(hud_visible_?"HUD shown":"HUD hidden");}
    if(c.pressed(Shadows)) {
        if(const auto on=host_.toggle_shadows?host_.toggle_shadows():std::nullopt)toast(*on?"Shadows on":"Shadows off");
        else toast("Stencil shadows unavailable on this renderer");
    }
    if(c.pressed(Bloom)) {
        if(const auto on=host_.toggle_bloom?host_.toggle_bloom():std::nullopt)toast(*on?"Bloom on":"Bloom off");
        else toast("Bloom is off in the settings or unavailable");
    }
    for(int a=FOV10;a<=FOV120;++a)if(c.pressed(Action(a))) {
        set_fov(fov_degrees(Action(a)));
        toast("FOV "+std::to_string(fov_));
    }
    if(list_!=List::none) {list_field(c,in,nav,renderer);return r;}
    if(playback_) {
        const auto before=playback_->position;
        playback_field(c,in,renderer);
        r.simulated=playback_ && playback_->position!=before;
        return r;
    }
    const auto screen=s_.panel.screen;
    if(host_.kind!="custom" && !s_.scenario.cinematic && screen==Screen::briefing && in.load_game) {
        open_list(List::load);p={};in.quit=false;return r;
    }
    if(host_.kind!="custom" && campaign_save_available(s_,host_.kind,host_.number)) {
        if(in.save_game) {open_list(List::save);p={};in.quit=false;return r;}
        if(p.confirm && host_.number<=30 && (host_.continue_campaign || host_.launch_mission)) {
            try {finish();if(host_.continue_campaign)host_.continue_campaign();else if(host_.number==30)host_.launch_mission({"menu",31,"Credits"});else host_.launch_mission(mission_choices().at(std::size_t(host_.number)));}
            catch(const std::exception& e) {toast(std::string("Continue failed: ")+e.what());}
            p={};return r;
        }
    }
    const bool flight=screen==Screen::flight && !s_.scenario.cinematic;
    if(flight && c.pressed(FreeCamera) && settings_.free_camera) {
        if(camera_) {camera_.reset();c.rearm();toast("Camera returned");}
        else {
            const auto v=mission::scene_view(s_.flight,s_.panel.external,s_.scenario.scriptedView());
            camera_=Camera{v.eye,v.yaw,v.pitch};
            toast("Free camera");
        }
    }
    if(flight && c.pressed(TimeStop)) {
        time_stopped_=!time_stopped_;
        if(!time_stopped_)c.rearm();   // held flight inputs must be released first
        toast(time_stopped_?"Time stopped":"Time running");
    }
    if(camera_ && c.pressed(Slower))camera_speed_=std::max(1000,camera_speed_/2);
    if(camera_ && c.pressed(Faster))camera_speed_=std::min(240000,camera_speed_*2);
    if(c.pressed(Record) && (screen==Screen::flight || screen==Screen::pause)) {
        if(record_start_)stop_recording();else start_recording();
    }
    if(screen==Screen::pause && c.pressed(DemoBrowser)) {open_list(List::browser);p={};in.quit=false;return r;}
    if(screen==Screen::pause && c.pressed(Weapons)) {open_list(List::weapons);p={};in.quit=false;return r;}
    if(host_.kind!="custom" && (screen==Screen::pause || screen==Screen::briefing) && settings_.level_selection && c.pressed(Levels)) {
        open_list(List::levels);p={};in.quit=false;return r;
    }
    // Leaving: Quit on the pause panel, Back on the briefing or result panel.
    if((screen==Screen::pause && in.quit) || ((screen==Screen::briefing || screen==Screen::result) && p.back)) {
        finish();r.quit=true;return r;
    }
    // Time-stop: the world waits; Esc still opens the pause panel.
    if(screen==Screen::flight && time_stopped_ && !p.pause)return r;
    const unsigned last_pad=s_.last_pad();
    const bool simulates=screen==Screen::flight && !p.pause;
    const bool restarting=p.restart && (screen==Screen::pause || screen==Screen::result);
    if(restarting)stop_recording();
    s_.field(p);
    r.simulated=true;
    if(restarting) {
        // A new run of the mission: a new journal, and the first game's end-of-mission resets.
        journal_.clear();pending_ammo_.clear();
        camera_.reset();time_stopped_=false;
        if(fov_!=base_fov_)set_fov(base_fov_);
    } else if(simulates)journal(p,last_pad);
    return r;
}

bool DebugTools::frame(Controls& c,mission::Panel& panel) {
    const auto now=std::chrono::steady_clock::now();
    double dt=std::chrono::duration<double>(now-last_frame_).count();
    last_frame_=now;
    if(dt>0.1)dt=0.1;
    bool jumped=false;
    if(catching_up_) {
        // Rebuild in slices so the window stays responsive.
        const auto until=now+std::chrono::milliseconds(25);
        while(catch_done_<catch_target_ && std::chrono::steady_clock::now()<until)simulate((*catch_source_)[catch_done_++]);
        jumped=true;
        if(catch_done_>=catch_target_) {
            catching_up_=false;
            audio_.silence();
            if(catch_pause_after_) {
                catch_pause_after_=false;
                PlayerInput pause;pause.pause=true;
                if(s_.panel.screen==Screen::flight)s_.field(pause);
                s_.set_fov_degrees(fov_);
                // A weapons-editor change made since the last flown field is
                // not in the journal yet: apply it again (it stays pending).
                if(!pending_ammo_.empty())s_.set_ammunition(pending_ammo_);

            }
            const bool quiet=s_.panel.screen==Screen::pause || s_.panel.screen==Screen::training;
            audio_.pause(quiet || (playback_ && playback_->paused));
            c.rearm();
        }
    }
    if(playback_ && !catching_up_)audio_.pause(playback_->paused);
    c.set_camera_mode(camera_.has_value() || playback_.has_value());
    // Mouse counts go to the free camera, or to the spectator's look.
    const auto mouse=pointer_held_ || list_!=List::none ? std::array<int,2>{0,0} : c.take_camera_mouse();
    const double look_sign=settings_.camera_invert_y?1:-1;
    if(camera_ && panel.screen==Screen::flight && list_==List::none) {
        auto& cam=*camera_;
        const double sens=settings_.camera_sensitivity/100.0;
        cam.yaw=std::remainder(cam.yaw+mouse[0]*sens*count_angle,2*pi);
        cam.pitch=std::clamp(cam.pitch+look_sign*mouse[1]*sens*count_angle,-1.5533430342749532,1.5533430342749532);
        auto held=[&](Action a){return c.held_now(a)?1:0;};
        const int right=held(CamRight)-held(CamLeft), forward=held(CamForward)-held(CamBackward), up=held(CamUp)-held(CamDown);
        const double sy=std::sin(cam.yaw),cy=std::cos(cam.yaw),sp=std::sin(cam.pitch),cp=std::cos(cam.pitch);
        double v[3]={right*cy+forward*sy*cp,up+forward*sp,-right*sy+forward*cy*cp};
        const double n=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
        if(n>0) {
            const double distance=camera_speed_*(held(CamBoost)?4:1)*dt/n;
            cam.eye.x+=v[0]*distance;cam.eye.y+=v[1]*distance;cam.eye.z+=v[2]*distance;
        }
    } else if(playback_ && !camera_) {
        const double sens=settings_.camera_sensitivity/100.0;
        playback_->look_yaw=std::remainder(playback_->look_yaw+mouse[0]*sens*count_angle,2*pi);
        playback_->look_pitch=std::clamp(playback_->look_pitch+look_sign*mouse[1]*sens*count_angle,-1.5,1.5);
    }
    // What the frame shows.
    panel.camera.reset();
    if(camera_)panel.camera=mission::SceneView{camera_->eye,camera_->yaw,camera_->pitch,0};
    else if(playback_) {
        const auto& pb=*playback_;
        auto v=pb.view==0?mission::scene_view(s_.flight,panel.external,s_.scenario.scriptedView(),panel.camera_shake.yaw,panel.camera_shake.pitch):
               mission::player_camera(s_.flight,pb.view==2,0,0,pb.view==2?3:2);
        if(pb.view || pb.look_yaw || pb.look_pitch) {
            mission::rotate_camera_axes(v.yaw,v.pitch,v.roll,pb.look_yaw,pb.look_pitch);
            panel.camera=v;
        }
    }
    panel.hud_hidden=!hud_visible_;
    panel.cockpit_hidden=playback_.has_value();
    panel.debug_status.clear();
    if(record_start_)panel.debug_status.push_back("REC "+clock_text(double(journal_.size()-*record_start_)/50));
    if(time_stopped_)panel.debug_status.push_back("TIME STOPPED");
    if(camera_)panel.debug_status.push_back("FREE CAMERA "+std::to_string(camera_speed_));
    if(catching_up_)panel.debug_status.push_back(playback_?"SEEKING":"RESTORING YOUR FLIGHT");
    if(!toast_.empty() && now<toast_until_)panel.debug_status.push_back(toast_);
    panel.debug_list.reset();
    panel.campaign.reset();
    if(campaign_open()) {
        mission::Panel::Campaign menu;
        menu.saving=campaign_parent_==List::save;
        menu.phase=list_==List::overwrite?mission::Panel::Campaign::Phase::overwrite:
            list_==List::notice?(save_succeeded_?mission::Panel::Campaign::Phase::success:mission::Panel::Campaign::Phase::error):
            mission::Panel::Campaign::Phase::slots;
        menu.selected=(list_==List::overwrite || list_==List::notice)?std::clamp(overwrite_slot_-1,0,campaign_slot_count-1):selected_;
        menu.choice=selected_;menu.slots=save_labels_;menu.message=campaign_message_;
        menu.back_key=c.label(Back);menu.select_key=c.label(Confirm);
        if(const auto& save=saves_[menu.selected]) {
            menu.details={save->completed==30?"Campaign complete":"mission "+std::to_string(save->next_mission()),
                mission_choices().at(std::size_t(save->next_mission()-1)).title,"",
                save->created.substr(0,10),save->created.substr(11)};
        } else menu.details={"Slot "+std::to_string(menu.selected+1),"",save_labels_[menu.selected]=="empty"?"No saved game":"Save unavailable"};
        panel.campaign=std::move(menu);
    } else if(list_!=List::none) {
        mission::Panel::DebugList l;
        const auto& inv=s_.flight.inventory;
        if(list_==List::weapons) {
            l.title="WEAPONS EDITOR";
            for(std::size_t i=0;i<ammo_edit_.size();++i) {
                const std::string name=i<panel.weapon_names.size()&&!panel.weapon_names[i].empty()?panel.weapon_names[i]:"SLOT "+std::to_string(i);
                const int v=ammo_edit_[i];
                std::string value=v<0?"SPECIAL":std::to_string(v);
                if(v!=inv.slots[i])value+=" *";
                l.rows.push_back(name+std::string(name.size()<22?22-name.size():1,' ')+value);
                l.dim.push_back(int(i)==inv.primary);
            }
            l.footer="Up/Down choose, Left/Right change (Shift 5). Enter applies, Esc cancels. The cannon is read-only.";
        } else if(list_==List::browser) {
            l.title="DEMO RECORDINGS";
            for(const auto& d:demos_) {
                l.rows.push_back(d.created.substr(0,16)+"  "+clock_text(d.seconds())+"  "+d.title);
                l.dim.push_back(d.mission!=mission_key_ || !s_.compatible_demo(d.identity));
            }
            l.footer=demos_.empty()?"No recordings yet. Bind Record demo in [DebugKey]. Esc closes.":
                     "Enter plays (this mission only). Esc closes.";
        } else {
            l.title="MISSION SELECTION";
            for(const auto& m:mission_choices())
                l.rows.push_back(std::string(m.kind[0]=='s'?"Story ":"Bonus ")+std::to_string(m.number)+"  "+m.title);
            l.footer="Enter starts the mission at its briefing (the game restarts). Esc closes.";
        }
        l.selected=selected_;l.first=first_;
        panel.debug_list=std::move(l);
    }
    panel.demo_bar.reset();
    if(playback_ && playback_->bar) {
        const auto& pb=*playback_;
        mission::Panel::DemoBar b;
        b.position=double(pb.position-pb.demo.clip_start)/50;
        b.total=pb.demo.seconds();
        b.paused=pb.paused || catching_up_;
        b.hover=bar_hover_;
        static const char* const views[]={"recorded view","cockpit","chase"};
        b.label="DEMO  "+pb.demo.title+"  ("+(camera_?"free camera":views[pb.view])+")";
        panel.demo_bar=b;
    }
    return jumped;
}

} // namespace woj::debug
