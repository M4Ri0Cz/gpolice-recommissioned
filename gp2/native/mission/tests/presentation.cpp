// HD presentation defaults, availability, grey-out and fallback
// (docs/GRAPHICS-SETUP.md#hd-presentation). No display or disc needed.
// Build: cmake --build build --target woj-presentation-check; run with a
// private scratch directory as its only argument.
#include "display_config.hpp"
#include "graphics_menu.hpp"
#include "presentation.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace woj;
namespace fs=std::filesystem;
namespace {
using G=mission::GraphicsMenu;
namespace hd=mission::presentation;
int checks=0,failures=0;
void expect(bool ok,const std::string& what) {
    ++checks;
    if(!ok){++failures;std::cout<<"FAIL "<<what<<'\n';}
}
void put32(std::ofstream& out,std::uint32_t v) {const char b[4]={char(v),char(v>>8),char(v>>16),char(v>>24)};out.write(b,4);}
// A header followed by a hole up to the stated length. The check reads headers only.
void pack(const fs::path& file,const std::string& magic,std::initializer_list<std::uint32_t> words,std::uintmax_t length) {
    {std::ofstream out(file,std::ios::binary);out.write(magic.data(),std::streamsize(magic.size()));for(auto w:words)put32(out,w);}
    fs::resize_file(file,length);
}
std::uintmax_t menu_size() {std::uintmax_t s=12;for(int i=0;i<=6;++i)s+=4+std::uintmax_t(40<<i)*(30<<i)*3;return s;}
const std::uintmax_t monitor_size=20+std::uintmax_t(5546)*2382*3;
display::Settings saved() {return display::parse(display::default_template()).settings;}
int hud(const display::Settings& s) {return s.hd_instruments==s.hd_hud_fonts?int(s.hd_instruments):-1;}
int menus(const display::Settings& s) {return s.hd_menu_fonts?(s.crt?2:1):s.crt?-1:0;}
}
int main(int argc,char** argv) {
    if(argc!=2){std::cerr<<"Usage: woj-presentation-check PRIVATE_SCRATCH\n";return 2;}
    const fs::path dir=fs::absolute(argv[1])/"presentation";
    fs::remove_all(dir);fs::create_directories(dir/"menu/menu-scenes-v1");fs::create_directories(dir/"empty");

    // 1. Defaults: the shipped template (also the built-in first-run file) and every preset but Original.
    const auto t=saved();
    expect(t.hd_instruments && t.hd_hud_fonts && t.hd_menu_fonts && t.crt,"template: HD HUD and Recommissioned menus");
    expect(display::Settings{}.crt && display::Settings{}.hd_menu_fonts && display::Settings{}.hd_hud_fonts && display::Settings{}.hd_instruments,
           "built-in defaults: HD HUD and Recommissioned menus");
    {
        G m;m.begin(t,{});
        for(int p=0;p<=4;++p) {
            m.select(G::preset,p);
            expect(hud(m.candidate)==(p?1:0) && menus(m.candidate)==(p?2:0),"preset "+std::to_string(p)+" HUD and Menus");
        }
        m.support.post=false;m.begin(t,{});
        for(int p=1;p<=4;++p){m.select(G::preset,p);expect(hud(m.candidate)==1 && menus(m.candidate)==1,"preset without OpenGL 3.0: HD 4:3");}
    }

    // 2. Pack checks: present, missing and damaged.
    pack(dir/"WOJMonitor.bin",std::string("GPCRT01\0",8),{5546,2382,0x5d4bd498},monitor_size);
    pack(dir/"crc.bin",std::string("GPCRT01\0",8),{5546,2382,0x12345678},monitor_size);
    pack(dir/"long.bin",std::string("GPCRT01\0",8),{5546,2382,0x5d4bd498},monitor_size+1);
    expect(hd::check_monitor(dir/"WOJMonitor.bin").empty(),"monitor pack present");
    expect(hd::check_monitor(dir/"absent.bin")=="Monitor pack missing: WOJMonitor.bin","monitor pack missing");
    expect(hd::check_monitor(dir/"crc.bin")=="Monitor pack damaged: WOJMonitor.bin","monitor pack wrong signature");
    expect(hd::check_monitor(dir/"long.bin")=="Monitor pack damaged: WOJMonitor.bin","monitor pack wrong size");
    expect(hd::check_monitor(dir/"empty")=="Monitor pack damaged: WOJMonitor.bin","monitor pack is a folder");
    const auto scenes=dir/"menu/menu-scenes-v1";
    for(int id:{18,272,273,274,1273})pack(scenes/(std::to_string(id)+".bin"),"WOJMENU1",{std::uint32_t(id)},menu_size());
    expect(hd::menu_art_problem(dir/"menu").empty(),"menu art present");
    fs::rename(scenes/"273.bin",dir/"273.bin");
    expect(hd::menu_art_problem(dir/"menu")=="Menu art missing: menu-scenes-v1","one menu picture missing");
    pack(scenes/"273.bin","WOJMENU1",{272},menu_size());
    expect(hd::menu_art_problem(dir/"menu")=="Menu art damaged: menu-scenes-v1","menu picture with the wrong id");
    pack(scenes/"273.bin","WOJMENU1",{273},menu_size()-1);
    expect(hd::menu_art_problem(dir/"menu")=="Menu art damaged: menu-scenes-v1","truncated menu picture");
    fs::rename(dir/"273.bin",scenes/"273.bin");
    expect(hd::menu_art_problem(dir/"menu").empty(),"menu art restored");

    // 3. What is shown, and what the menu greys out, for each case.
    const std::string fonts="HD fonts missing: run ./play to prepare them",art="Menu art missing: menu-scenes-v1",
        monitor="Monitor pack missing: WOJMonitor.bin",gl="Recommissioned needs OpenGL 3.0";
    struct Case {const char* name;hd::State state;int hud,menus;std::string hud_hint,menus_hint;};
    const Case cases[]={
        {"every pack",{},1,2,"",""},
        {"no fonts",{fonts,"","",""},0,0,fonts,fonts},
        {"no menu art",{"",art,"",""},1,0,"",art},
        {"no monitor",{"","",monitor,""},1,1,"",monitor},
        {"OpenGL below 3.0",{"","","",gl},1,1,"",gl},
        {"no monitor, OpenGL below 3.0",{"","",monitor,gl},1,1,"",monitor},
        {"nothing",{fonts,art,monitor,gl},0,0,fonts,fonts},
    };
    for(const auto& c:cases) {
        const auto shown=hd::shown(t,c.state);
        expect(hud(shown)==c.hud && menus(shown)==c.menus,std::string("shown: ")+c.name);
        G m;m.support.post=c.state.opengl.empty();m.support.fonts=c.state.fonts;m.support.menu_art=c.state.menu_art;m.support.monitor=c.state.monitor;
        m.begin(t,{});
        expect(m.hint(G::hud)==c.hud_hint && m.hint(G::menus)==c.menus_hint,std::string("hint: ")+c.name);
        expect(m.enabled(G::hud)==c.hud_hint.empty() && m.enabled(G::menus)==(c.menus>0 || c.menus_hint.empty()),std::string("greyed rows: ")+c.name);
        expect(m.available(G::hud,m.index(G::hud))==(c.hud==1) && m.available(G::menus,m.index(G::menus))==(c.menus==2),
               std::string("saved value dimmed when not shown: ")+c.name);
        // The saved choice is kept: the menu writes nothing it was not asked to.
        expect(m.changes().empty() && m.candidate==t,std::string("saved choice untouched: ")+c.name);
        // Presets still write the HD choice, clamped only for OpenGL.
        m.select(G::preset,2);
        expect(hud(m.candidate)==1 && menus(m.candidate)==(c.state.opengl.empty()?2:1),std::string("preset keeps the HD choice: ")+c.name);
        const auto lines=hd::report(t,c.state);
        expect(lines.size()==size_t(c.hud!=1)+size_t(c.menus!=2),std::string("one log line per fallback: ")+c.name);
    }
    expect(hd::report(t,{"","",monitor,""})==std::vector<std::string>{"Menus = Recommissioned shows HD 4:3 menus: "+monitor},"menus log line");
    expect(hd::report(t,{fonts,"","",""})==std::vector<std::string>{"HUD = HD shows the original HUD: "+fonts,
                                                                       "Menus = Recommissioned shows Original menus: "+fonts},"HUD log line");

    // 4. Original chosen with every pack, and stepping where a choice is missing.
    {
        auto original=t;original.hd_instruments=original.hd_hud_fonts=original.hd_menu_fonts=original.crt=false;
        expect(hud(hd::shown(original,{}))==0 && menus(hd::shown(original,{}))==0 && hd::report(original,{fonts,art,monitor,gl}).empty(),
               "Original chosen: shown as Original, nothing logged");
        G m;m.begin(original,{});
        expect(m.hint(G::menus).empty() && m.can_step(G::hud,1) && m.can_step(G::menus,1),"Original chosen with every pack");
        m.support.monitor=monitor;m.begin(original,{});
        m.step(G::menus,1);expect(menus(m.candidate)==1 && !m.can_step(G::menus,1),"no monitor: HD 4:3 is the last choice");
        m.support.fonts=fonts;m.begin(original,{});
        m.step(G::hud,1);m.step(G::menus,1);expect(hud(m.candidate)==0 && menus(m.candidate)==0,"no fonts: HUD and Menus stay Original");
    }

    // 5. Deliberate INI combinations keep what can be shown.
    {
        auto mixed=t;mixed.hd_hud_fonts=false; // HD + Original Text
        expect(hud(hd::shown(mixed,{fonts,"","",""}))==-1,"HD + Original Text needs no fonts");
        mixed=t;mixed.hd_instruments=false; // Original + HD Text
        expect(hud(hd::shown(mixed,{fonts,"","",""}))==0,"Original + HD Text without fonts is Original");
        mixed=t;mixed.hd_menu_fonts=false; // Original + CRT
        expect(menus(hd::shown(mixed,{}))==-1 && menus(hd::shown(mixed,{"","",monitor,""}))==0 && menus(hd::shown(mixed,{"","","",gl}))==0,
               "Original + CRT keeps the CRT only where it can be shown");
    }

    // 6. A picture that fails its checksum when the menu loads it marks the art
    // damaged for the session, even though the files still pass the start-up check.
    hd::menu_art_failed("Menu art damaged: menu-scenes-v1");
    expect(hd::menu_art_problem(dir/"menu")=="Menu art damaged: menu-scenes-v1","art that failed to load stays damaged");
    expect(hd::current().menu_art=="Menu art damaged: menu-scenes-v1","the failure reaches Graphics Setup");
    expect(menus(hd::shown(t,hd::current()))==0,"Recommissioned shows Original after a picture fails to load");
    fs::remove_all(dir);
    std::cout<<checks-failures<<" of "<<checks<<" presentation checks passed\n";
    return failures?1:0;
}
