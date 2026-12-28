#include "main_menu.hpp"
#include "../../../shared/subtitle_s1.h"
#include "../../../shared/window_msaa.h"
#include "debug_tools.hpp"
#include <algorithm>
#include <fstream>
#include <ctime>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace woj::mission {
namespace {
constexpr unsigned white=0xffffff,red=0xff3030,gold=0xffb52b,dim=0x454545,green=0x00b000;
const char* categories[]={"Movies","Music","Missions","Artwork 1","Artwork 2","Artwork 3","Artwork 4","Artwork 5"};
const char* options[]={"SOUND SETUP","CONTROLS","GAME SETUP","SCREEN ADJUST","GRAPHICS SETUP","PASSWORD"};
}
MainMenu::MainMenu(const std::filesystem::path& assets,campaign::Profile& profile,display::Settings& settings,controls::Settings& controls,Host host)
:assets_(assets),profile_(profile),settings_(settings),controls_(controls),host_(std::move(host)) {
    std::ifstream in(assets_/"menu.txt");if(!in)throw std::runtime_error("Original menu catalogue missing; launch with ./play");
    std::string line;
    while(std::getline(in,line)) {
        std::istringstream row(line);std::string kind,text;int index=0,selector=0;row>>kind;
        if(kind=="loadout") {std::string category;int number,position;Weapon weapon;
            if(!(row>>std::quoted(category)>>number>>position>>weapon.index>>weapon.fresh>>weapon.group>>weapon.model))throw std::runtime_error("Invalid weapon review metadata");
            auto& list=loadouts_[{category,number}];if(position!=int(list.size()))throw std::runtime_error("Invalid weapon review order");list.push_back(weapon);continue;
        }
        if(kind=="briefing") {std::string category;int number;BriefingModel model;
            if(!(row>>std::quoted(category)>>number>>model.group>>model.model))throw std::runtime_error("Invalid briefing preview metadata");
            briefing_models_[{category,number}]=model;continue;
        }
        row>>index;
        if(kind=="credit" && row>>std::quoted(text)) {if(index!=int(credits_.size()))throw std::runtime_error("Invalid credit order");credits_.push_back(text);}
        else if(kind=="label" && row>>std::quoted(text))labels_[index]=text;
        else if(kind=="weapon") {std::string description;if(row>>std::quoted(text)>>std::quoted(description)){weapon_labels_[index]=text;weapon_descriptions_[index]=description;}}
        else if(kind=="movie" && row>>selector>>std::quoted(text))movies_[index]=text;
        else if(kind=="music" && row>>std::quoted(text))music_labels_[index]=text;
        else if((kind=="story" || kind=="bonus") && row>>selector>>std::quoted(text))
            (kind=="story"?story_:bonus_)[index]=text;
    }
    if(story_.size()!=30 || bonus_.size()!=15 || labels_.size()<300)throw std::runtime_error("Invalid original menu catalogue");
}
void MainMenu::open(const std::string& page) {
    if(page=="controls" && page_!="notice")control_editor_.begin(host_.controls_begin());
    if(page=="graphics" && page_!="notice") {
        auto s=host_.graphics_begin();
        const auto caps=query_caps();
        auto supports_msaa=[&](display::AntiAliasing aa) -> bool {
            if(!caps.framebuffers)return gp_window_msaa_supported(aa==display::AntiAliasing::msaa2?2:4);
            SceneTarget probe(aa,caps,false);
            return probe.effective()==aa;
        };
        // HD presentation files found at start-up (presentation.hpp).
        const auto& files=presentation::current();
        graphics_.support={caps.post_processing,caps.stencil_bits>=2,caps.atmosphere_shaders,
            supports_msaa(display::AntiAliasing::msaa2),supports_msaa(display::AntiAliasing::msaa4),caps.max_anisotropy,
            files.fonts,files.menu_art,files.monitor};
        graphics_.begin(s,display::modes_for(s.monitor));
        graphics_top_=0;drag_=-1;preview_until_=0;
    }
    if(page=="newgame" && page_!="newgame"){selection_original_story_=profile_.selected_story;selection_original_difficulty_=profile_.difficulty;}if(page_=="password" && page!="password")SDL_StopTextInput();if(page=="screen"){screen_original_x_=settings_.screen_x;screen_original_y_=settings_.screen_y;}active_=true;page_=page;selected_=0;ticks_=idle_=0;notice_.clear();
    s2_preview(page_=="subtitles");
    if(page_=="briefing" && !mission_kind_.empty()) {craft_preview_.reset(briefing_models_.at({mission_kind_,mission_number_}).model);briefing_line_=scroll_target_=0;}
    if(page_=="debrief0" || page_=="debrief1")scroll_target_=0;
    if(page_=="loadout")weapon_yaw_=0;
    const auto at=page_.find('@');if(at!=std::string::npos){attract_next_=std::clamp(std::stoi(page_.substr(at+1)),0,3);page_.resize(at);}
    if(page_.rfind("database:",0)==0) {std::istringstream parts(page_.substr(9));char colon;parts>>category_>>colon>>db_selected_;category_=std::clamp(category_,0,7);db_selected_=std::clamp(db_selected_,0,database_count()-1);db_items_=true;selected_=db_selected_;page_="database";}}
void MainMenu::show_error(std::string message) {s2_preview(false);notice_parent_=page_;notice_row_=selected_;notice_=std::move(message);page_="notice";selected_=0;}
int MainMenu::database_count() const {return category_==0?10:category_==1?8:category_==2?15:18;}
std::string MainMenu::database_label(int i) const {
    if(category_==0) {auto found=movies_.find(i);return found==movies_.end()?"Movie "+std::to_string(i):found->second;}
    if(category_==1) {auto found=music_labels_.find(i);return found==music_labels_.end()?"Music "+std::to_string(i+1):found->second;}
    if(category_==2) {const auto it=bonus_.find(i+1);return it==bonus_.end()?"":it->second;}
    return "Image "+std::to_string(i+1);
}
int MainMenu::count() const {
    if(page_=="root")return 4;
    if(page_=="briefing")return 1;
    if(page_=="loadout")return int(equipped_.size());
    if(page_=="newgame")return 2;
    if(page_=="options")return int(std::size(options));
    if(page_=="sound")return 5;
    if(page_=="game" || page_=="subtitles")return 4;
    if(page_=="load" || page_=="save")return 4;
    if(page_=="password")return 27;
    if(page_=="database")return db_items_?database_count():8;
    if(page_=="quit" || page_=="overwrite")return 2;
    return 1;
}
void MainMenu::change(const std::string& section,const std::string& key,const std::string& value) {
    host_.setting(section,key,value);
}
void MainMenu::back() {
    if(page_=="newgame") {profile_.selected_story=selection_original_story_;profile_.difficulty=selection_original_difficulty_;}
    if(page_=="screen") {settings_.screen_x=screen_original_x_;settings_.screen_y=screen_original_y_;}
    if(host_.sound)host_.sound("back");
    if(page_=="credits") {music_=-1;open("root");return;}
    if(page_=="briefing") {if(mission_kind_=="bonus")host_.launch("menu",0,"database:2:"+std::to_string(mission_number_-1));else open("newgame");return;}
    if(page_=="loadout") {open("briefing");return;}
    if(page_=="load" && load_from_briefing_) {load_from_briefing_=false;open("briefing");return;}
    if(page_=="root") {open("quit");return;}
    if(page_=="title") {open("root");return;}
    if(page_=="database" && db_items_) {if(category_==1)music_=-4;db_items_=false;selected_=category_;return;}
    if(page_=="database")music_=-1;
    if(page_=="artwork") {open("database");db_items_=true;selected_=db_selected_;return;}
    if(page_=="subtitles") {open("game");selected_=3;return;}
    if(page_=="sound" || page_=="game" || page_=="screen" || page_=="password") {open("options");return;}
    if(page_=="notice") {const auto parent=notice_parent_;const auto row=notice_row_;open(parent);selected_=row;return;}
    if(page_=="overwrite") {open("save");selected_=overwrite_slot_-1;return;}
    if(page_=="boot") {ticks_+=150;return;}
    open("root");
}
void MainMenu::adjust(int delta) {
    if(!delta)return;
    if(page_=="newgame") {
        if(selected_==0) {
            profile_.selected_story=std::clamp(profile_.selected_story+delta,1,profile_.mission_limit());
            while(profile_.difficulty>0 && profile_.selected_story>profile_.story_limit[profile_.difficulty])--profile_.difficulty;
        } else {
            const int candidate=std::clamp(profile_.difficulty+delta,0,2);
            if(profile_.selected_story<=profile_.story_limit[candidate])profile_.difficulty=candidate;
        }
    } else if(page_=="sound") {
        int* v=selected_==0?&settings_.music_volume:selected_==1?&settings_.sfx_volume:&settings_.speech_volume;
        if(selected_<3)change("Audio",selected_==0?"MusicVolume":selected_==1?"SfxVolume":"SpeechVolume",std::to_string(std::clamp(*v+delta,0,8)));
        else if(selected_==4)change("Audio","RemasteredSound",settings_.remastered_sound?"false":"true");
        else {const char* modes[]={"mono","stereo","dolby"};change("Audio","SoundMode",modes[(settings_.sound_mode+delta+3)%3]);}
    } else if(page_=="game") {
        if(selected_==0)change("Game","CommsText",settings_.comms_text?"false":"true");
        else if(selected_==1)change("Graphics","GammaCorrection",display::gamma_to_string(std::clamp(settings_.gamma+delta,0,8)));
        else if(selected_==2)change("Gameplay","CivilianShipCollisions",settings_.civilian_ship_collisions?"false":"true");
        else if(delta>0)open("subtitles");
    } else if(page_=="subtitles") {
        if(selected_==0)change("Subtitles","Enabled",settings_.subtitles?"false":"true");
        else if(selected_==1)change("Subtitles","Size",display::subtitle_sizes[(settings_.subtitle_size+delta+3)%3]);
        else if(selected_==2) {
            const auto& levels=display::subtitle_backgrounds;
            const auto index=std::find(std::begin(levels),std::end(levels),settings_.subtitle_background)-std::begin(levels);
            change("Subtitles","Background",std::to_string(levels[(index+delta+4)%4]));
        } else change("Subtitles","Speakers",settings_.subtitle_speakers?"false":"true");
    } else if(page_=="database") {
        if(!db_items_ && delta>0) {db_items_=true;selected_=db_selected_;}
        else if(db_items_) {
            const int rows=(database_count()+1)/2;
            selected_=std::clamp(selected_+delta*rows,0,database_count()-1);db_selected_=selected_;
        }
    } else if(page_=="password")selected_=(selected_+delta+27)%27;
    else if(page_=="artwork") {
        int candidate=art_;
        for(int i=0;i<18;++i) {candidate=(candidate+delta+18)%18;if(profile_.unlocked(category_,candidate)){art_=candidate;db_selected_=candidate;break;}}
    }
}
void MainMenu::activate(int row) {
    if(host_.sound)host_.sound("select");
    selected_=std::clamp(row,0,count()-1);
    if(page_=="credits") {back();return;}
    if(page_=="briefing") {open("loadout");for(std::size_t i=0;i<equipped_.size();++i)if(equipped_[i].fresh){selected_=int(i);break;}return;}
    if(page_=="loadout") {deploy();return;}
    if(page_=="title") {open("root");return;}
    if(page_=="root") {
        int choice=selected_;
        if(profile_.started) {if(choice==0){open("newgame");return;}if(choice==1){open("save");return;}}
        if(choice==0)open("newgame");
        else if(choice==1)open("load");
        else if(choice==2) {open("database");db_items_=false;category_=0;db_selected_=0;}
        else open("options");
    } else if(page_=="newgame") {
        const int mission=profile_.selected_story;profile_.new_game(profile_.difficulty);profile_.selected_story=mission;
        host_.launch("story",mission,"");
    } else if(page_=="save") {
        if(profile_.last_completed==0) {show_error("Complete a story mission before saving.");return;}
        overwrite_slot_=selected_+1;
        if(std::filesystem::exists(woj::debug::save_slot(overwrite_slot_)))open("overwrite");
        else save(overwrite_slot_);
    } else if(page_=="overwrite") {
        if(selected_==1)save(overwrite_slot_);else {open("save");selected_=overwrite_slot_-1;}
    } else if(page_=="load") {
        std::optional<woj::debug::SavedGame> save;
        try {save=woj::debug::read_save(woj::debug::save_slot(selected_+1));}
        catch(const std::exception&) {show_error("No valid saved game in this slot.");return;}
        profile_=save->effective_profile();
        if(load_from_briefing_) {
            const int next=save->next_mission();
            if(next==31)open("credits");else host_.launch("story",next,"root");
            load_from_briefing_=false;
        } else open("root");
    } else if(page_=="options") {
        const char* pages[]={"sound","controls","game","screen","graphics","password"};
        open(pages[selected_]);
        if(page_=="password") {password_.clear();SDL_StartTextInput();}
    } else if(page_=="sound" || page_=="game" || page_=="subtitles")adjust(1);
    else if(page_=="password") {
        if(selected_<26) {if(password_.size()<8)password_+=char('A'+selected_);}
        else {
            const int accepted=profile_.apply_password(password_);
            if(accepted)open("root");else {notice_="Invalid Password";password_.clear();}
        }
    } else if(page_=="database") {
        if(!db_items_) {category_=selected_;db_selected_=0;db_items_=true;selected_=0;}
        else if(profile_.unlocked(category_,selected_)) {
            db_selected_=selected_;
            if(category_==0)host_.launch("movie",selected_,"database:"+std::to_string(category_)+":"+std::to_string(selected_));
            else if(category_==1) {music_=selected_;++music_revision_;}
            else if(category_==2)host_.launch("bonus",selected_+1,"database:"+std::to_string(category_)+":"+std::to_string(selected_));
            else {art_=selected_;page_="artwork";}
        }
    } else if(page_=="quit") {if(selected_==1)active_=false;else open("root");}
    else if(page_=="screen") {
        const int x=settings_.screen_x,y=settings_.screen_y;
        try {host_.screen_position(x,y);}
        catch(...) {settings_.screen_x=screen_original_x_;settings_.screen_y=screen_original_y_;throw;}
        open("options");
    }
    else if(page_=="notice")back();
}
void MainMenu::begin(Session& mission,const std::string& kind,int number) {
    begin(mission.panel.briefing,kind,number);
    mission_=&mission;
}
void MainMenu::begin(const std::string& text,const std::string& kind,int number) {
    mission_=nullptr;mission_kind_=kind;mission_number_=number;deployed_=false;
    lines(text);
    equipped_=loadouts_.at({kind,number});
    briefing_line_=0;
    open("briefing");
}
void MainMenu::lines(std::string text) {
    briefing_lines_.clear();for(auto& c:text)if(c=='^')c='\n';
    std::istringstream paragraphs(text);std::string paragraph;
    while(std::getline(paragraphs,paragraph)) {
        const auto wrapped=fonts::menu_lines(paragraph,421);
        briefing_lines_.insert(briefing_lines_.end(),wrapped.begin(),wrapped.end());
    }
}
void MainMenu::begin_debrief(Session& mission,const std::string& kind,int number) {
    mission_=&mission;mission_kind_=kind;mission_number_=number;
    std::ostringstream text;
    text<<"Enemy Kills: "<<mission.scenario.enemy_kills<<"^Civilian Kills: "<<mission.scenario.civilian_kills
        <<"^Hit Ratio: "<<(mission.flight.statistic_shots?mission.flight.statistic_hits*100u/mission.flight.statistic_shots:0)<<"%^^Primary Objectives^";
    for(int half=0;half<2;++half) {
        if(half)text<<"^Secondary Objectives^";
        for(int i=half*16;i<(half+1)*16;++i) {
            const auto state=mission.scenario.objective[i];if(state==ObjectiveState::hidden)continue;
            text<<mission.scenario.objective_text[i]<<" - "<<((state==ObjectiveState::complete || (half==0 && mission.scenario.result==MissionResult::success))?"Complete":state==ObjectiveState::failed?"Failed":"Incomplete")<<'^';
        }
    }
    lines(text.str());briefing_line_=0;music_=-1;open("debrief0");
}
void MainMenu::next_debrief() {
    if(page_=="debrief0" && mission_->scenario.result==MissionResult::success) {
        lines(mission_->debrief());briefing_line_=0;open("debrief1");
    } else host_.launch(mission_->scenario.result==MissionResult::success && mission_number_==30?"movie":"menu",mission_number_==30?9:0,"root");
}
void MainMenu::deploy() {host_.launch("deploy",0,"");deployed_=true;active_=false;}
void MainMenu::save(int slot) {
    try {
        woj::debug::SavedGame save;save.completed=profile_.last_completed;save.profile=profile_;
        const auto now=std::time(nullptr);char stamp[32];std::strftime(stamp,sizeof stamp,"%Y-%m-%d %H:%M:%S",std::localtime(&now));save.created=stamp;
        woj::debug::write_save(woj::debug::save_slot(slot),save);
        open("save");selected_=slot-1;show_error("Save successful");
    } catch(const std::exception& e) {open("save");selected_=slot-1;show_error(e.what());}
}
void MainMenu::text_input(const SDL_Event& event) {
    if((page_=="graphics" || page_=="keep-display") && event.type==SDL_WINDOWEVENT &&
       event.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        drag_=-1;
        if(preview_until_)finish_graphics(false);
    }
    const bool reserved=event.type==SDL_KEYDOWN && (event.key.keysym.scancode==controls_.bindings[controls::Confirm].key ||
        event.key.keysym.scancode==controls_.bindings[controls::Pause].key || event.key.keysym.scancode==controls_.bindings[controls::Back].key);
    if(active_ && (page_=="briefing" || page_=="debrief0" || page_=="debrief1") && event.type==SDL_KEYDOWN && !event.key.repeat && !reserved &&
       (event.key.keysym.sym==SDLK_SPACE || event.key.keysym.sym==SDLK_PAGEDOWN)) {
        page_down();
    }
    if(!active_ || page_!="password")return;
    if(event.type==SDL_TEXTINPUT)for(const char* p=event.text.text;*p;++p) {
        char c=*p;if(c>='a' && c<='z')c-=32;
        if(c>='A' && c<='Z' && password_.size()<8)password_+=c;
    }
    if(event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_BACKSPACE && !password_.empty())password_.pop_back();
}
bool MainMenu::field(const controls::FieldInput& in,const controls::Controls::Navigation& nav,controls::Controls& controls,const Renderer& renderer) {
    ++ticks_;++idle_;
    if(page_=="controls") {
        try {
            const auto result=control_editor_.field(in,nav,controls,renderer);
            if(result!=ControlEditor::editing) {
                if(result==ControlEditor::accept)host_.controls_save(control_editor_);
                controls.menu_settings(controls_);
                open("options");selected_=1;
            }
        } catch(const std::exception& e) {
            std::cerr<<"[controls] "<<e.what()<<'\n';
            control_editor_.message="Save failed. Reopen Controls and try again.";
        }
        return false;
    }
    if(page_=="briefing" && in.load_game) {
        load_from_briefing_=true;
        open("load");controls.rearm();return false;
    }
    if(page_=="graphics" || page_=="keep-display") {
        try {graphics_field(in,nav,controls,renderer);}
        catch(const std::exception& e) {
            if(preview_until_) {host_.finish_preview(false);preview_until_=0;}
            drag_=-1;page_="graphics";selected_=GraphicsMenu::ok;show_error(e.what());
        }
        return false;
    }
    if(page_=="briefing")craft_preview_.field();
    if(page_=="loadout")weapon_yaw_=std::uint16_t(weapon_yaw_+356);
    if(page_=="boot") {
        if(ticks_>2)host_.launch("movie",10,"boot:11");
        return false;
    }

    if((page_=="title" || (page_=="root" && !profile_.started)) && std::uint64_t(idle_)*1040>=30001*50) {
        host_.launch("attract",attract_next_+1,page_+"@"+std::to_string((attract_next_+1)%4));
    }
    if(in.pointer && (in.pointer_x!=last_x_ || in.pointer_y!=last_y_)) {
        const int hit=renderer.frontend_hit(view(controls),in.pointer_x,in.pointer_y);
        if(hit>=0) {
            if(page_=="database" && hit>=100) {db_items_=true;selected_=hit-100;db_selected_=selected_;}
            else if(page_=="database") {db_items_=false;selected_=hit;category_=selected_;}
            else if(hit<count())selected_=hit;
        }
        last_x_=in.pointer_x;last_y_=in.pointer_y;idle_=0;
    }
    try {
        if(page_=="briefing" || page_=="debrief0" || page_=="debrief1") {
            const bool debrief=page_!="briefing";
            if(nav.scroll || nav.wheel) {briefing_line_=std::clamp(briefing_line_+(nav.scroll<0?-2:nav.scroll>0?1:0)-11*nav.wheel,0,scroll_limit());scroll_target_=briefing_line_;idle_=0;}
            else if(scroll_target_>briefing_line_)briefing_line_=std::min(briefing_line_+3,scroll_target_);
            if(in.player.pause && (!in.player.back || controls.last_device()==controls::Device::controller)) {if(debrief)next_debrief();else activate(0);controls.rearm();return false;}
            if(in.player.confirm && controls.last_device()==controls::Device::controller) {page_down();return false;}
            // FRONT77de8/7cd18: after >10000 source clocks, a line advances
            // every 66 callbacks (11 source pixels, each held six callbacks).
            constexpr unsigned auto_start=10000u*50/1040+1;
            if(idle_>auto_start && (idle_-auto_start)%6==0)
                briefing_line_=std::min(briefing_line_+1,scroll_limit());
        } else if(page_=="screen") {
            if(nav.adjust)settings_.screen_x=std::clamp(settings_.screen_x+nav.adjust,-10,10);
            if(nav.step)settings_.screen_y=std::clamp(settings_.screen_y+nav.step,-10,10);
        } else {
            int step=nav.step-nav.wheel;
            if(page_=="password")step*=9;
            if(step) {if(host_.sound)host_.sound("move");selected_=(selected_+step%count()+count())%count();idle_=0;}
            if(nav.home)selected_=0;if(nav.end)selected_=count()-1;
            if(page_=="database") {if(db_items_)db_selected_=selected_;else category_=selected_;}
            if(nav.adjust) {if(host_.sound)host_.sound("move");adjust(nav.adjust);idle_=0;}
        }
        if(page_=="debrief0" || page_=="debrief1") {
            if(in.click) {const int hit=renderer.frontend_hit(view(controls),in.pointer_x,in.pointer_y);if(hit==-3)next_debrief();else if(hit==10)page_down();controls.rearm();}
            else if(in.player.confirm && controls.last_device()!=controls::Device::controller) {next_debrief();controls.rearm();}
            return false;
        }
        if(page_=="loadout" && in.player.pause && controls.last_device()==controls::Device::controller) {controls.rearm();return false;}
        if(in.player.back || in.player.pause) {back();controls.rearm();return false;}
        if(in.click) {
            const int hit=renderer.frontend_hit(view(controls),in.pointer_x,in.pointer_y);
            if(hit==-2)back();
            else if(hit==-3)activate(selected_);
            else if(hit>=0) {
                if(page_=="root" && hit==900)open("quit");
                else if(page_=="sound" && hit>=1100 && hit<1103) {
                    selected_=3;const char* modes[]={"mono","stereo","dolby"};
                    if(host_.sound)host_.sound("select");
                    change("Audio","SoundMode",modes[hit-1100]);
                }
                else if(hit>=1000 && (page_=="sound" || page_=="game" || page_=="subtitles")) {selected_=(hit-1000)/2;adjust((hit-1000)%2?1:-1);}
                else if(page_=="briefing" && hit==10)page_down();
                else if(page_=="loadout" && hit>=100)selected_=std::clamp(hit-100,0,int(equipped_.size())-1);
                else if(page_=="newgame" && hit>=100) {if(profile_.selected_story<=profile_.story_limit[hit-100])profile_.difficulty=hit-100;selected_=1;}
                else if(page_=="newgame" && (hit==10 || hit==11)) {selected_=0;adjust(hit==10?-1:1);}
                else if(page_=="screen" && hit>=10) {
                    if(hit<12)settings_.screen_x=std::clamp(settings_.screen_x+(hit==10?-1:1),-10,10);
                    else settings_.screen_y=std::clamp(settings_.screen_y+(hit==12?-1:1),-10,10);
                }
                else if(page_=="artwork")adjust(1);
                else if(page_=="database" && hit>=100){db_items_=true;activate(hit-100);}
                else if(page_=="database"){db_items_=false;activate(hit);}
                else activate(hit);
            } else if(hit==-1 && (page_=="title" || page_=="artwork"))activate(selected_);
            idle_=0;controls.rearm();
        } else if(in.player.confirm) {
            if(page_=="password" && controls.last_device()==controls::Device::keyboard_mouse)selected_=26;
            activate(selected_);idle_=0;controls.rearm();
        }
    } catch(const std::exception& e) {show_error(e.what());}
    return !active_ && !deployed_;
}
Panel::Frontend MainMenu::view(const controls::Controls& input) const {
    Panel::Frontend p;p.root=page_=="root";p.assets=assets_;p.back_key=input.label(controls::Back);p.select_key=input.label(controls::Confirm);
    p.settings_page=page_=="options" || page_=="graphics" || page_=="keep-display" || page_=="controls" ||
                    page_=="game" || page_=="subtitles" || page_=="sound" || page_=="screen" || page_=="password";
    auto text=[&](std::string s,float x,float y,bool large=false,unsigned colour=white){p.text.push_back({std::move(s),x,y,large,colour});};
    auto hit=[&](int id,float x,float y,float w,float h){p.hits.push_back({id,x,y,w,h});};
    auto heading=[&](const std::string& title){text(title,-1,48,true);};
    auto row=[&](int i,const std::string& label,float x,float y,bool large=false){text(label,x,y,large,i==selected_?(large?gold:red):white);hit(i,x<0?100:x,y, x<0?312:340,large?22:15);};
    auto arrows=[&](int i,float left,float right,float y){text("<",left,y);text(">",right,y);hit(1000+i*2,left-5,y-4,20,22);hit(1001+i*2,right-5,y-4,20,22);};
    if(page_=="controls") {control_editor_.view(p,input);return p;}
    if(page_=="graphics" || page_=="keep-display") {graphics_view(p);return p;}
    if(page_=="boot") {p.image=7;p.prompts=false;return p;}
    if(page_=="title") {
        p.image=18;p.prompts=false;
        if((ticks_/35)%2==0)text(input.label(controls::Confirm)+"  START",-1,225);
        hit(0,0,0,512,256);return p;
    }
    if(page_=="briefing" || page_=="debrief0" || page_=="debrief1") {
        const bool debrief=page_!="briefing";
        p.image=274;p.prompts=false;
        text((debrief?"MISSION DEBRIEF ":"MISSION BRIEF ")+std::to_string(mission_number_),34,13,false,0xffdb35);
        p.text.back().auxiliary=fonts::Auxiliary::briefing;
        for(int i=briefing_line_/11;i<int(briefing_lines_.size()) && 25+11*i-briefing_line_<124;++i) {
            text(briefing_lines_[i],40,float(25+11*i-briefing_line_));
            p.text.back().clip_top=25;p.text.back().clip_bottom=124;p.text.back().tracking=fonts::menu_copy_tracking;
        }
        if(const int limit=scroll_limit();limit>0) {
            constexpr float track=90;
            const float thumb=std::clamp(track*99/(limit+99),6.f,28.f);
            p.fills.push_back({477,27+(track-thumb)*briefing_line_/limit,6,thumb,white,.95f});
        }
        text("Up/Down  Scroll",218,207);
        const bool space_free=controls_.bindings[controls::Confirm].key!=SDL_SCANCODE_SPACE && controls_.bindings[controls::Pause].key!=SDL_SCANCODE_SPACE && controls_.bindings[controls::Back].key!=SDL_SCANCODE_SPACE;
        text((input.last_device()==controls::Device::controller?input.label(controls::Confirm):space_free?"Space":"PgDn")+std::string("  Page Down"),360,207);hit(10,351,200,154,19);
        if(!debrief) {text(input.label(controls::Back)+"  Back",218,229);hit(-2,205,220,127,30);}
        text(input.label(input.last_device()==controls::Device::controller?controls::Pause:controls::Confirm)+"  Next Screen",360,229);hit(-3,351,220,154,30);
        if(!mission_kind_.empty() && !debrief) {const auto model=briefing_models_.at({mission_kind_,mission_number_});p.preview_group=model.group;p.preview_model=craft_preview_.model;p.preview_angle=craft_preview_.angle();p.preview_depth=craft_preview_.depth;}
        return p;
    }
    if(page_=="loadout") {
        p.image=273;p.prompts=false;
        if(!equipped_.empty()) {const auto& weapon=equipped_.at(selected_);p.preview_group=weapon.group;p.preview_model=weapon.model;p.preview_angle=float(weapon_yaw_)*(360.f/65536.f);}
        text("Primary",252,14);if(equipped_.size()>1)text("Secondary",252,28);
        for(std::size_t i=0;i<equipped_.size() && i<7;++i) {
            const float y=14+14.f*float(i);
            const auto& name=weapon_labels_.at(equipped_[i].index);
            constexpr float tracking=.45f;
            text(name,341,y,false,0x48f848);p.text.back().tracking=tracking;
            hit(100+int(i),247,y-1,245,14);
            if(int(i)==selected_)p.boxes.push_back({338,y-1,6+fonts::menu_body_width(name,tracking),13,true});
        }
        if(!equipped_.empty()) {
            int y=138;
            for(const auto& line:fonts::menu_lines(weapon_descriptions_.at(equipped_[selected_].index),423)) {
                text(line,38,float(y));p.text.back().tracking=fonts::menu_copy_tracking;y+=11;
            }
        }
        text("Up/Down  Next Weapon",160,232);text(input.label(controls::Back)+"  Back",30,232);hit(-2,20,220,120,30);
        text(input.label(controls::Confirm)+"  Start Mission",350,232);hit(-3,335,220,175,30);
        return p;
    }
    if(page_=="credits") {
        p.image=272;p.prompts=false;
        // FRONT79168: start at270, one pixel each two callbacks, reset below-1500.
        const int origin=270-int((ticks_/2)%1771);
        for(std::size_t i=0;i<credits_.size();++i) {
            const float y=float(origin+16*int(i));if(y<-15 || y>224)continue;
            const auto& line=credits_[i];const auto split=line.find("  ");
            p.text.push_back({line.substr(0,split),40,y,false,white,true});
            if(split!=std::string::npos)p.text.push_back({line.substr(split+2),270,y,false,white,true});
        }
        text(input.label(controls::Back)+"  Back",415,227);hit(-2,370,220,142,36);return p;
    }
    if(page_=="root") {
        std::vector<std::string> rows={"NEW GAME","LOAD GAME","DATABASE","OPTIONS"};
        if(profile_.started)rows={"CONTINUE","SAVE GAME","DATABASE","OPTIONS"};
        for(std::size_t i=0;i<rows.size();++i)row(int(i),rows[i],-1,48+30*float(i),true);
        text(input.label(controls::Back)+"  Quit",400,228);hit(900,385,218,120,30);
        p.prompts=false;return p;
    }
    if(page_=="options") {
        for(int i=0;i<count();++i)row(i,options[i],-1,GP_OPTIONS_Y+float(GP_OPTIONS_PITCH)*i,true);
    } else if(page_=="newgame") {
        heading(profile_.started?"CONTINUE":"NEW GAME");row(0,"Mission "+std::to_string(profile_.selected_story),120,106);
        const auto name=story_.find(profile_.selected_story);if(name!=story_.end())text(name->second,180,126);else if(profile_.selected_story==31)text("Credits",180,126);
        row(1,"Difficulty",120,156);
        for(int i=0;i<3;++i) {text(campaign::difficulty_name(i),120+60.f*i,176,false,profile_.selected_story>profile_.story_limit[i]?dim:i==profile_.difficulty?red:white);hit(100+i,116+60.f*i,172,58,20);}
        text("<",100,106);text(">",310,106);hit(10,90,100,25,23);hit(11,305,100,25,23);
    } else if(page_=="database") {
        heading("DATABASE");p.boxes.push_back({108,80,91,135,false});p.boxes.push_back({208,80,222,135,false});
        for(int i=0;i<8;++i) {
            text(categories[i],112,84+14.f*i,false,i==category_?white:0x999999);hit(i,110,82+14.f*i,87,14);
            if(!db_items_ && i==selected_)p.boxes.push_back({110,82+14.f*i,87,14,true});
        }
        const int rows=(database_count()+1)/2;
        for(int i=0;i<database_count();++i) {
            const float x=218+108.f*(i/rows),y=84+14.f*(i%rows);
            auto label=database_label(i);if(label.size()>22)label.resize(22);
            text(label,x,y,false,profile_.unlocked(category_,i)?green:dim);hit(100+i,x-2,y-2,106,14);
            if(db_items_ && i==selected_)p.boxes.push_back({x-2,y-2,104,14,true});
        }
        if(db_items_ && !profile_.unlocked(category_,selected_))text("Not Available",-1,203,false,red);
    } else if(page_=="artwork") {
        p.image=22+(category_-3)*18+art_;p.prompts=false;
        hit(-2,0,0,80,256);hit(200,80,0,432,256);
    } else if(page_=="load" || page_=="save") {
        heading(page_=="save"?"SAVE GAME":"LOAD GAME");text(page_=="save"?"save game":"load game",215,94,false,red);
        p.boxes.push_back({215,130,60,77,false});p.boxes.push_back({285,109,170,98,false});
        for(int i=0;i<4;++i) {
            std::string label="empty";
            try {if(std::filesystem::exists(woj::debug::save_slot(i+1))) {auto save=woj::debug::read_save(woj::debug::save_slot(i+1));label="used";
                if(i==selected_) {const auto profile=save.effective_profile();
                    if(profile.performance_present) {const auto summary=profile.summary();
                        for(int d=2;d>=0;--d) {const auto secs=summary.seconds[d];std::ostringstream time;time<<secs/60<<':'<<std::setfill('0')<<std::setw(2)<<secs%60;
                            text(campaign::difficulty_name(d),290,114+29.f*(2-d));text("Level "+std::to_string(summary.levels[d])+"  "+time.str(),290,125+29.f*(2-d));}
                    } else {text("Mission "+std::to_string(save.next_mission()),290,114);text(save.created.substr(0,10),290,150);text("No recorded statistics",290,174);}
                }
            }}catch(const std::exception&) {label="invalid";}
            text(label,219,131+18.f*i,false,i==selected_?red:white);hit(i,215,129+18.f*i,60,18);
        }
    } else if(page_=="sound") {
        constexpr float label_x=250, meter_x=365, right_arrow_x=444;
        heading("SOUND SETUP");const char* names[]={"bgm volume","sfx volume","speech volume","sound mode"};
        const int values[]={settings_.music_volume,settings_.sfx_volume,settings_.speech_volume};
        for(int i=0;i<3;++i) {row(i,names[i],label_x,92+21.f*i);for(int j=0;j<9;++j)text("I",meter_x+8.f*j,92+21.f*i,false,j<=values[i]?red:white);arrows(i,348,right_arrow_x,92+21.f*i);}
        row(3,names[3],label_x,168);const char* modes[]={"mono","stereo","dolby"};
        const float mode_x[]={label_x,315,390};
        for(int i=0;i<3;++i) {
            text(modes[i],mode_x[i],184,false,i==settings_.sound_mode?red:white);
            hit(1100+i,mode_x[i]-3,182,60,16);
        }
        arrows(3,235,460,184);
        row(4,"Remastered Sound",label_x,205);
        text(settings_.remastered_sound?"On":"Off",399,205,false,gold);
        arrows(4,meter_x,right_arrow_x,205);
    } else if(page_=="game") {
        heading("GAME SETUP");row(0,"Comms Text",220,98);text(settings_.comms_text?"On":"Off",370,98,false,red);
        row(1,"Gamma Correction",220,132);
        for(int i=0;i<9;++i)text("I",270+8.f*i,153,false,i<=settings_.gamma?red:white);
        arrows(0,350,405,98);arrows(1,250,345,153);
        row(2,"Civilian Vehicle Collisions",190,186);
        text(settings_.civilian_ship_collisions?"On":"Off",402,186,false,red);arrows(2,380,441,186);
        row(3,"Subtitles",190,205);text(">",441,205,false,selected_==3?gold:white);
    } else if(page_=="subtitles") {
        // Leave the lower panel clear for the final-resolution sample and the original prompts.
        text("SUBTITLES",-1,17,true,gold);
        text(s2_available()?"English sample":"No subtitle pack   -   Preview only",-1,47,false,0xb8dce8);
        const char* names[]={"Show subtitles","Text size","Background opacity","Speaker names"};
        const char* sizes[]={"Small","Medium","Large"};
        const std::string values[]={settings_.subtitles?"On":"Off",sizes[settings_.subtitle_size],
                                    std::to_string(settings_.subtitle_background)+"%",settings_.subtitle_speakers?"On":"Off"};
        for(int i=0;i<count();++i) {
            const float y=74+24.f*i;
            const bool active=i==selected_;
            if(active) {
                p.fills.push_back({89,y-4,334,21,0x253e50,.76f});
                p.fills.push_back({89,y-4,3,21,gold,1});
            }
            text(names[i],104,y,false,active?gold:white);
            text(values[i],308,y,false,active?gold:0xb8dce8);
            hit(i,89,y-4,334,21);
            arrows(i,276,397,y);
        }
    } else if(page_=="screen") {
        heading("SCREEN ADJUST");text("Use directional buttons to",-1,110);text("Centre Screen",-1,130);
        text("<",100,128);text(">",400,128);text("^",250,94);text("v",250,164);
        hit(10,80,110,60,45);hit(11,380,110,60,45);hit(12,220,75,70,40);hit(13,220,155,70,45);
    } else if(page_=="password") {
        heading("PASSWORD");text(password_+"_",-1,90,false,red);
        for(int i=0;i<27;++i) {const std::string label=i==26?"End":std::string(1,char('A'+i));row(i,label,130+29.f*(i%9),120+25.f*(i/9));p.hits.back().w=28;
            if(i<26)p.text.back().auxiliary=fonts::Auxiliary::password;}
        if(!notice_.empty())text(notice_,-1,200,false,red);
    } else if(page_=="quit" || page_=="overwrite") {
        heading(page_=="quit"?"QUIT GAME":"SAVE GAME");text(page_=="quit"?"Really Quit ?":"Overwrite?",-1,110);row(0,"No",205,150);p.hits.back().w=45;row(1,"Yes",280,150);p.hits.back().w=45;
    } else {
        heading("G POLICE");text(notice_.substr(0,62),70,118,false,red);
        if(notice_.size()>62)text(notice_.substr(62,62),70,134);
    }
    return p;
}
} // namespace woj::mission
