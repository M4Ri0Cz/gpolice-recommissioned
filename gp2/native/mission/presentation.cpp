// HD presentation availability (docs/GRAPHICS-SETUP.md#hd-presentation).
#include "presentation.hpp"
#include "ui_art_pack.hpp"
#include <SDL.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>

namespace woj::mission::presentation {
namespace fs=std::filesystem;
namespace {
std::uint32_t le32(const unsigned char* p) {return p[0]|p[1]<<8|p[2]<<16|std::uint32_t(p[3])<<24;}
// The formats are the loaders' own: crt/monitor.cpp and ui_art_pack.hpp.
constexpr std::uint32_t room_width=5546,room_height=2382,room_crc=0x5d4bd498;
constexpr int menu_pictures[]={18,272,273,274,1273};
std::uintmax_t menu_plane_size() {
    std::uintmax_t size=12;
    for(int i=0;i<=6;++i)size+=4+std::uintmax_t(40<<i)*(30<<i)*3;
    return size;
}
bool menus_hd(const display::Settings& s) {return s.hd_menu_fonts;}
int menus_choice(const display::Settings& s) {return s.hd_menu_fonts?(s.crt?2:1):0;}
std::string& monitor_state() {
    static std::string state=[] {
        std::unique_ptr<char,decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
        return base?check_monitor(fs::u8path(base.get())/"WOJMonitor.bin"):std::string("Monitor pack missing: WOJMonitor.bin");
    }();
    return state;
}
}
State& current() {static State state;return state;}
std::string check_monitor(const fs::path& file) {
    std::error_code ec;
    if(!fs::exists(file,ec))return "Monitor pack missing: WOJMonitor.bin";
    std::ifstream in(file,std::ios::binary);
    std::array<unsigned char,20> h{};
    const auto size=fs::file_size(file,ec);
    if(ec || size!=20+std::uintmax_t(room_width)*room_height*3 || !in.read(reinterpret_cast<char*>(h.data()),h.size()) ||
       std::memcmp(h.data(),"GPCRT01",8) || le32(&h[8])!=room_width || le32(&h[12])!=room_height || le32(&h[16])!=room_crc)
        return "Monitor pack damaged: WOJMonitor.bin";
    return {};
}
const std::string& monitor_problem() {return monitor_state();}
void monitor_failed(const std::string& why) {monitor_state()=why;current().monitor=why;}
namespace {std::string& failed_art() {static std::string why;return why;}}
void menu_art_failed(const std::string& why) {failed_art()=why;current().menu_art=why;}
std::string menu_art_problem(const fs::path& menu) {
    if(!failed_art().empty())return failed_art();
    // The renderer's own search: the menu, its native-menu cache, then the launcher.
    const auto pack=ui_art::installed_pack(menu,"menu-scenes-v1");
    bool missing=false;
    for(int picture:menu_pictures) {
        const auto file=pack/(std::to_string(picture)+".bin");
        std::error_code ec;
        if(pack.empty() || !fs::exists(file,ec)) {missing=true;continue;}
        std::ifstream in(file,std::ios::binary);
        std::array<unsigned char,12> h{};
        if(fs::file_size(file,ec)!=menu_plane_size() || ec || !in.read(reinterpret_cast<char*>(h.data()),h.size()) ||
           std::memcmp(h.data(),"WOJMENU1",8) || le32(&h[8])!=std::uint32_t(picture))
            return "Menu art damaged: menu-scenes-v1";
    }
    return missing?"Menu art missing: menu-scenes-v1":"";
}
std::string unavailable(const State& s,bool menus,int choice) {
    if(choice<1)return {};
    if(!s.fonts.empty())return s.fonts;
    if(!menus)return {};
    if(!s.menu_art.empty())return s.menu_art;
    if(choice<2)return {};
    if(!s.monitor.empty())return s.monitor;
    return s.opengl;
}
display::Settings shown(display::Settings s,const State& state) {
    // HUD: HD is the instruments with the GP1 lettering. Without the lettering
    // the pair becomes Original; "Original + HD Text" loses the text it cannot show.
    if(s.hd_hud_fonts && !unavailable(state,false,1).empty()) {
        if(s.hd_instruments)s.hd_instruments=false;
        s.hd_hud_fonts=false;
    }
    // Menus: Recommissioned, then HD 4:3, then Original.
    if(menus_hd(s)) {
        int choice=menus_choice(s);
        while(choice && !unavailable(state,true,choice).empty())--choice;
        s.hd_menu_fonts=choice>0;s.crt=choice==2;
    } else if(s.crt && (!state.monitor.empty() || !state.opengl.empty())) {
        s.crt=false; // "Original + CRT", an INI-only combination
    }
    return s;
}
std::vector<std::string> report(const display::Settings& saved,const State& state) {
    static constexpr const char* hud_names[]={"the original HUD","the HD HUD"};
    static constexpr const char* menu_choices[]={"Original","HD 4:3","Recommissioned"};
    static constexpr const char* menu_names[]={"Original menus","HD 4:3 menus","Recommissioned menus"};
    const auto now=shown(saved,state);
    std::vector<std::string> lines;
    if(saved.hd_hud_fonts!=now.hd_hud_fonts || saved.hd_instruments!=now.hd_instruments)
        lines.push_back(std::string("HUD = ")+(saved.hd_instruments==saved.hd_hud_fonts?"HD":"Original + HD Text")+" shows "+
                        hud_names[now.hd_instruments && now.hd_hud_fonts]+": "+unavailable(state,false,1));
    if(saved.hd_menu_fonts!=now.hd_menu_fonts || saved.crt!=now.crt) {
        const int want=saved.hd_menu_fonts?menus_choice(saved):0;
        const auto why=want?unavailable(state,true,want):!state.monitor.empty()?state.monitor:state.opengl;
        lines.push_back(std::string("Menus = ")+(want?menu_choices[want]:"Original + CRT")+" shows "+menu_names[menus_choice(now)]+": "+why);
    }
    return lines;
}
}
