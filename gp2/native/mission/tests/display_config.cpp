// GPoliceWOJ.ini parser, writer and display layout checks. No display needed.
// Build: cmake --build build --target woj-display-check; run with a private
// scratch directory as its only argument.
#include "display_config.hpp"
#include "display_layout.hpp"
#include "effect_visibility.hpp"
#include "field_of_view.hpp"
#include "graphics.hpp"
#include "graphics_menu.hpp"
#include "sky.hpp"
#include "bloom_catalog.hpp"
#include "view_depth.hpp"
#include "city_visibility.hpp"
#include "ambient_traffic.hpp"
#include "palette_gamma.hpp"
#include <gamma_reference.inc>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace woj;
namespace fs=std::filesystem;
namespace {
int checks=0, failures=0;
void expect(bool ok,const std::string& what) {
    ++checks;
    if(!ok){++failures;std::cout<<"FAIL "<<what<<'\n';}
}
bool mentions(const display::Parsed& p,int line,const std::string& text) {
    for(const auto& d:p.problems)if(d.line==line && d.message.find(text)!=std::string::npos)return true;
    return false;
}
void graphics_menu_checks() {
    using G=mission::GraphicsMenu;
    auto initial=display::parse(display::default_template()).settings;
    display::ModeList list;list.modes={{800,600},{1280,720}};
    G menu;
    for(int row=G::preset;row<G::cancel;++row) {
        const auto r=G::Row(row);
        menu.begin(initial,list);
        for(int i=menu.minimum(r);i<=menu.maximum(r);++i) {
            menu.select(r,i);
            const auto text=display::apply_changes(display::default_template(),menu.changes());
            auto saved=display::parse(text);
            expect(menu.index(r)==i && !menu.value(r).empty() && saved.problems.empty() &&
                   saved.settings==menu.candidate,std::string("Graphics Setup round trip: ")+G::label(r)+" "+std::to_string(i));
        }
    }
    auto personal=initial;
    personal.fov_degrees=89;personal.gamma=7;personal.bloom_strength=13;personal.shadow_opacity=27;
    personal.vsync=true;personal.show_fps=false;personal.resolution=display::ResolutionMode::fixed;
    personal.fullscreen=false;personal.width=897;personal.height=623;
    menu.begin(personal,list);
    for(int p=0;p<=4;++p) {
        menu.select(G::preset,p);
        const auto& c=menu.candidate;
        expect(menu.index(G::preset)==p && c.fov_degrees==89 && c.gamma==7 && c.bloom_strength==13 &&
               c.shadow_opacity==27 && c.vsync && !c.show_fps && c.width==897 && c.height==623 &&
               c.resolution==personal.resolution && !c.fullscreen,"all presets preserve personal preferences");
    }
    menu.step(G::depth,1);
    expect(menu.value(G::depth)=="Furthest" && !menu.can_step(G::depth,1) && menu.index(G::preset)==-1,
           "Furthest follows Further and is a custom choice");
    menu.select(G::unlocked,1);const auto depth=menu.candidate.view_depth;
    menu.step(G::depth,-1);
    expect(menu.index(G::preset)==-1 && !menu.enabled(G::depth) && menu.candidate.view_depth==depth &&
           mission::view_range(menu.candidate).unlocked,"unlocked range reaches the renderer and remembers view depth");
    menu.select(G::unlocked,0);
    expect(menu.value(G::depth)=="Furthest" && mission::view_range(menu.candidate).furthest,"unlock off restores Furthest");
    menu.support.haze=false;
    expect(!menu.available(G::depth,2) && menu.can_step(G::depth,-1) && !menu.hint(G::depth).empty(),"saved Furthest unavailable without shaders");
    menu.step(G::depth,-1);menu.step(G::depth,1);
    expect(menu.value(G::depth)=="Further","skip Furthest without shader support");
    menu.support.haze=true;
    menu.select(G::bloom,0);menu.select(G::intensity,99);
    menu.select(G::shadows,0);menu.select(G::opacity,99);
    expect(menu.candidate.bloom_strength==13 && menu.candidate.shadow_opacity==27,"disabled sliders preserve saved values");
    menu.begin(personal,list);
    expect(menu.value(G::resolution)=="897 x 623" && menu.changes().empty(),"windowed resolution outside the monitor list survives opening");
    personal.shadows=1;menu.begin(personal,list);
    expect(menu.value(G::shadows)=="Low" && menu.changes().empty(),"legacy shadow alias is lossless on open");
    // A 1.4 window can offer 4x with no exact 2x pixel format.
    menu.support={false,false,false,false,true,1};
    menu.begin(initial,list);
    const auto retained=menu.candidate;
    menu.select(G::bloom,!retained.bloom);
    menu.select(G::shadows,0);
    expect(menu.candidate==retained && !menu.enabled(G::bloom) && !menu.enabled(G::shadows),
           "an unavailable saved preference survives opening and direct input");
    menu.select(G::aa,0);
    menu.step(G::aa,1);
    expect(menu.index(G::aa)==3,"AA arrows skip unallocated sample counts and unsupported SMAA");
    menu.select(G::aa,2);
    expect(menu.index(G::aa)==3,"direct AA input checks the same supported values");
    menu.step(G::aa,-1);
    expect(menu.index(G::aa)==0 && !menu.available(G::haze,2) && !menu.available(G::menus,2),
           "legacy choices are bounded in both directions");
    {
        // Effects = medium needs OpenGL 3.0 post-processing: greyed out
        // without it, where the Medium and higher presets choose Low.
        const auto effects_before=menu.index(G::effects);
        menu.select(G::effects,2);
        expect(!menu.available(G::effects,2) && menu.index(G::effects)==effects_before && !menu.available(G::effects,3) &&
               menu.available(G::effects,1) && menu.hint(G::effects)=="Medium and High need OpenGL 3.0.",
               "Effects Medium and High are greyed out without OpenGL 3.0 post-processing, and the row says why");
        menu.select(G::preset,2);
        expect(menu.candidate.effects==display::Effects::low,"the Medium preset chooses Low effects without post-processing");
    }
    const auto blur_before=menu.index(G::blur);
    menu.select(G::blur,2);
    expect(!menu.available(G::blur,2) && menu.index(G::blur)==blur_before,
           "Remastered flight blur is greyed out without OpenGL 3.0 post-processing");
    menu.support={true,false,true,true,true,4};
    expect(menu.enabled(G::bloom) && !menu.enabled(G::shadows) && menu.available(G::menus,2) && menu.available(G::blur,2),
           "OpenGL 3.0 post-processing is independent of geometry shadows");
    expect(menu.available(G::effects,2) && menu.available(G::effects,3) && menu.maximum(G::effects)==3 && menu.hint(G::effects).empty(),
           "Effects Medium and High are offered with OpenGL 3.0 post-processing");
    for(const int p:{0,1,2,3,4}) {
        menu.select(G::preset,p);
        const auto want=p==0?display::Effects::original:p==1?display::Effects::low:p==2?display::Effects::medium:display::Effects::high;
        expect(menu.candidate.effects==want,"preset "+std::to_string(p)+" chooses the first game's effects level");
    }
    // Blur Intensity: 10..100 %, 100 the strongest and the default; it sets
    // Remastered's trails only, so Off and Original grey it out.
    menu.begin(initial,list);
    expect(initial.blur_intensity==100 && menu.enabled(G::blur_intensity) && G::slider(G::blur_intensity) &&
           menu.value(G::blur_intensity)=="100%" && !menu.can_step(G::blur_intensity,1),"Blur Intensity starts at its strongest");
    menu.step(G::blur_intensity,-1);menu.select(G::blur_intensity,9);menu.select(G::blur_intensity,101);
    expect(menu.candidate.blur_intensity==99,"Blur Intensity refuses values outside 10..100");
    menu.select(G::blur_intensity,10);menu.step(G::blur_intensity,-1);
    expect(menu.candidate.blur_intensity==10 && !menu.can_step(G::blur_intensity,-1),"Blur Intensity stops at 10 %");
    for(const int mode:{0,1}) {
        menu.select(G::blur,mode);menu.select(G::blur_intensity,60);menu.step(G::blur_intensity,1);
        expect(!menu.enabled(G::blur_intensity) && !menu.can_step(G::blur_intensity,1) && menu.candidate.blur_intensity==10,
               std::string("Blur Intensity is greyed out with Blur Mode ")+(mode?"Original":"Off")+" and keeps its value");
    }
    menu.select(G::blur,2);menu.select(G::blur_intensity,55);
    {
        const auto saved=display::parse(display::apply_changes(display::default_template(),menu.changes()));
        expect(saved.problems.empty() && saved.settings.blur_intensity==55,"Blur Intensity is saved as [Graphics] BlurIntensity");
    }
    menu.support.post=false;
    expect(!menu.enabled(G::blur_intensity),"Blur Intensity is greyed out without OpenGL 3.0 post-processing");
    menu.support.post=true;
    for(const char* bad:{"9","101","strong"}) {
        const auto p=display::parse(std::string("[Graphics]\nBlurIntensity=")+bad+"\n");
        display::Overrides o;
        expect(!p.problems.empty() && p.settings.blur_intensity==100 && display::parse_blur_intensity(bad,o),
               std::string("invalid Blur Intensity diagnosed with the default: ")+bad);
    }
    {
        display::Overrides o;
        expect(!display::parse_blur_intensity("40",o) && o.blur_intensity==40 && o.any(),"--blur-intensity accepted");
        auto s=initial;display::apply(s,o);
        expect(s.blur_intensity==40 && display::describe(s).find("blur remastered 40%")!=std::string::npos,"Blur Intensity reaches the settings line");
    }
    mission::SpaceScenery distant;distant.center={0,0,30000000};distant.radius=100;
    const auto locked=mission::orbital_draw_limit({distant},{},false);
    const auto open=mission::orbital_draw_limit({distant},{},true);
    expect(!mission::space_region_visible(distant,{},0,0,0,1,1,locked) &&
           mission::space_region_visible(distant,{},0,0,0,1,1,open) && open>30000100,
           "unlocked projection and CPU culling both admit far orbital scenery");
    distant.center.z=-distant.center.z;
    expect(!mission::space_region_visible(distant,{},0,0,0,1,1,open),"unlocked range keeps the near plane");
}

}
int main(int argc,char** argv) {
    if(argc!=2){std::cerr<<"usage: woj-display-check SCRATCH_DIR\n";return 64;}
    graphics_menu_checks();
    expect(display::parse("[Config]\nVersion = 1\n[Native]\nRenderer = opengl\n").problems.empty(),"explicit OpenGL backend accepted");
    expect(display::parse("[Config]\nVersion = 1\n[Native]\nRenderer = OpenGL\n").problems.empty(),"renderer spelling is case insensitive");
    expect(mentions(display::parse("[Config]\nVersion = 1\n[Native]\nRenderer = vulkan\n"),4,"using opengl"),"unimplemented backend diagnosed");
    for(const auto name:{"auto","1.4","1.5","2.0","2.1","3.0","3.1","3.2","3.3","4.0","4.1","4.2","4.3","4.4","4.5","4.6"}) {
        const auto p=display::parse(std::string("[Config]\nVersion=1\n[Native]\nOpenGLVersion=")+name+"\n");
        const int expected=std::string(name)=="auto"?0:(name[0]-'0')*10+name[2]-'0';
        expect(p.problems.empty() && p.settings.opengl_version==expected,std::string("OpenGL version parses ")+name);
        display::Overrides o;o.width=800;auto s=p.settings;display::apply(s,o);
        expect(s.opengl_version==expected,"display override preserves selected OpenGL version");
    }
    for(const auto name:{"1.3","2.2","3.4","4.7","5.0","3.20","3","vulkan"}) {
        const auto p=display::parse(std::string("[Config]\nVersion=1\n[Native]\nOpenGLVersion=")+name+"\n");
        expect(p.settings.opengl_version==0 && mentions(p,4,"using auto"),"invalid OpenGL version diagnosed with auto fallback");
    }
    expect(display::parse("[Config]\nVersion=1\n[Native]\nOpenGLVersion=AUTO\n").problems.empty(),"automatic version case insensitive");
    // Absolute, so XDG_CONFIG_HOME is honoured; HOME is private too, so a
    // fallback can never reach the player's own ~/.config.
    const fs::path scratch=fs::absolute(argv[1]);
    fs::create_directories(scratch);
#ifdef _WIN32
    if(!SetEnvironmentVariableW(L"HOME",(scratch/"home").c_str()))return 2;
#else
    ::setenv("HOME",(scratch/"home").c_str(),1);
#endif

    // The tracked template is the documented default file.
    const auto tpl=display::parse(display::default_template());
    expect(tpl.problems.empty(),"template parses without problems");
    expect(tpl.settings==display::Settings{},"template equals built-in defaults");
    expect(tpl.version==1,"template version 1");

    // Frontend values share the existing INI rather than a second settings file.
    {
        const auto changed=display::apply_changes(display::default_template(),{
            {"Audio","MusicVolume","0"},{"Audio","SfxVolume","8"},{"Audio","SpeechVolume","2"},
            {"Audio","SoundMode","dolby"},{"Graphics","BlurMode","off"},{"Game","CommsText","false"},{"Gameplay","CivilianShipCollisions","false"},
            {"Display","ScreenOffsetX","-10"},{"Display","ScreenOffsetY","10"}});
        const auto parsed=display::parse(changed);const auto& settings=parsed.settings;
        expect(parsed.problems.empty() && settings.music_volume==0 && settings.sfx_volume==8 && settings.speech_volume==2 && settings.sound_mode==2,"frontend sound settings survive atomic-writer text transformation");
        expect(settings.blur_mode==display::BlurMode::off && !settings.comms_text && !settings.civilian_ship_collisions && settings.screen_x==-10 && settings.screen_y==10,"frontend game/centering settings round trip");
        expect(!(settings==display::Settings{}),"frontend settings participate in equality");
        for(const auto& bad:std::vector<display::Change>{{"Audio","MusicVolume","9"},{"Audio","SfxVolume","-1"},{"Audio","SpeechVolume","loud"},{"Audio","SoundMode","surround"},{"Graphics","BlurMode","sometimes"},{"Game","CommsText","2"},{"Gameplay","CivilianShipCollisions","2"},{"Display","ScreenOffsetX","-11"},{"Display","ScreenOffsetY","11"}}) {
            const auto invalid=display::parse("["+bad.section+"]\n"+bad.key+"="+bad.value+"\n");
            expect(!invalid.problems.empty() && invalid.settings==display::Settings{},"invalid frontend value retains defaults: "+bad.section+"."+bad.key);
        }
        for(const auto* key:{"true","false"}) {
            const auto expected=std::string(key)=="true"?display::BlurMode::original:display::BlurMode::off;
            const std::string old=std::string("[Game]\nBlurMode=")+key+"\n";
            expect(display::parse(old).settings.blur_mode==expected,"legacy blur selection retained");
            const std::string modern="[Graphics]\nBlurMode=remastered\n";
            for(const auto& text:{old+modern,modern+old})
                expect(display::parse(text).settings.blur_mode==display::BlurMode::remastered,"graphics blur wins in either INI order");
            display::Overrides o;
            expect(!display::parse_blur_mode(key,o) && o.blur_mode==expected,"legacy blur command line");
        }
        const auto mono=display::parse("[Audio]\nSoundMode=mono\n");
        expect(mono.settings.sound_mode==0,"mono mode parse");
        const auto legacy=display::parse("[Graphics]\nFrameRate=50\n");
        expect(legacy.settings.blur_mode==display::BlurMode::remastered && legacy.settings.comms_text && legacy.settings.civilian_ship_collisions && legacy.settings.music_volume==5,"older INI gains original frontend defaults");
    }

    // Existing files keep Comms Text independent. Each menu edit adds only the
    // selected field and preserves comments, line endings and unknown sections.
    {
        const std::string old="[Config]\r\nVersion = 1\r\n[Game]\r\nCommsText = false ; keep\r\n";
        const auto legacy=display::parse(old);
        expect(legacy.problems.empty() && !legacy.settings.subtitles && legacy.settings.subtitle_speakers &&
               legacy.settings.subtitle_size==1 && legacy.settings.subtitle_background==75,"old INI subtitle defaults");
        const auto changed=display::apply_changes(old,{{"Subtitles","Enabled","true"},{"Subtitles","Size","Large"},
            {"Subtitles","Background","0"},{"Subtitles","Speakers","false"}});
        const auto parsed=display::parse(changed);const auto& s=parsed.settings;
        expect(changed.find(old)==0 && parsed.problems.empty() && !s.comms_text && s.subtitles &&
               s.subtitle_size==2 && s.subtitle_background==0 && !s.subtitle_speakers,"independent subtitle changes");
        for(int level:display::subtitle_backgrounds) {
            const auto p=display::parse(display::apply_changes(changed,{{"Subtitles","Background",std::to_string(level)}}));
            expect(p.problems.empty() && p.settings.subtitle_background==level,"subtitle opacity round trip");
        }
        const auto bad=display::parse("[Config]\nVersion=1\n[Subtitles]\nEnabled=maybe\nSize=huge\nBackground=25\nSpeakers=2\n");
        expect(bad.problems.size()==4 && bad.settings==display::Settings{},"invalid subtitle values restore defaults");
    }

    // GP1's independently recorded palette transfer tables, plus GP2's
    // identity default and source-index-zero contract.
    {
        for(int level=-4;level<=10;++level) {
            const auto name=display::gamma_to_string(level);
            const auto parsed=display::parse("[Config]\nVersion=1\n[Graphics]\nGammaCorrection="+name+"\n");
            expect(parsed.problems.empty() && parsed.settings.gamma==level,"gamma parses "+name);
            display::Overrides o;
            expect(!display::parse_gamma(name,o) && o.any(),"gamma override "+name);
            auto settings=display::Settings{};display::apply(settings,o);
            const auto saved=display::parse(display::apply_changes(display::default_template(),display::changes_for(o)));
            expect(saved.problems.empty() && saved.settings==settings && settings.gamma==level,"gamma save roundtrip "+name);
            const auto table=mission::gamma_palette_table(level);
            bool match=true;
            for(int c=0;c<64;++c) {
                const unsigned rgb6=level?std::max(1,int(gp1_gamma_reference[level+4][c])):c;
                match &= table[c]==((rgb6<<2)|(rgb6>>4));
            }
            expect(match,"all 64 palette channels match GP1 reference (PAL expansion), "+name);
        }
        for(const auto name:{"-5","+11","0","1","1.5","nan","bright"}) {
            const auto parsed=display::parse(std::string("[Config]\nVersion=1\n[Graphics]\nGammaCorrection=")+name+"\n");
            display::Overrides o;
            expect(parsed.problems.size()==1 && parsed.settings.gamma==0 && display::parse_gamma(name,o).has_value(),"invalid gamma rejected");
        }
        expect(display::parse("[Graphics]\nGammaCorrection=NoRmAl\n").settings.gamma==0 &&
               display::source99_presentation().gamma==0,"normal gamma case insensitive and replay default");
        const auto path=scratch/"gamma.bin";
        const std::vector<unsigned char> source={65,130,195,255,65,130,195,255,0,0,0,0};
        auto write=[&](int mask=1,bool trailing=false) {
            std::ofstream out(path,std::ios::binary);out.write("WOJGAM1\0",8);
            auto u32=[&](std::uint32_t v){for(int i=0;i<4;++i)out.put(char(v>>(8*i)));};
            u32(1);u32(7);u32(3);u32(1);
            const auto hash=mission::gamma_fingerprint(source.data(),source.size());u32(hash);u32(hash>>32);
            out.put(0);out.put(char(mask));out.put(0);if(trailing)out.put(0);
        };
        write();
        const mission::PaletteGamma normal(path,0),bright(path,10);
        expect(normal.image(7,3,1,source.data()).empty(),"normal gamma returns original image");
        const auto image=bright.image(7,3,1,source.data());
        expect(image.size()==source.size() && std::equal(image.begin(),image.begin()+4,source.begin()) &&
               image[4]>source[4] && image[7]==255 && std::equal(image.begin()+8,image.end(),source.begin()+8),
               "opaque index zero preserved independently of equal nonzero palette entry; keyed texel and alpha unchanged");
        auto changed=source;changed[0]++;
        expect(bright.image(7,3,1,changed.data()).empty() && bright.image(7,1,3,source.data()).empty() &&
               bright.image(8,3,1,source.data()).empty(),"stale hash, dimensions and missing record safely use original");
        write(2);expect(mission::PaletteGamma(path,10).image(7,3,1,source.data()).empty(),"invalid mask safely falls back");
        write(1,true);expect(mission::PaletteGamma(path,10).image(7,3,1,source.data()).empty(),"trailing mask data safely falls back");
        fs::resize_file(path,15);expect(mission::PaletteGamma(path,10).image(7,3,1,source.data()).empty(),"truncated mask safely falls back");
        fs::remove(path);expect(mission::PaletteGamma(path,10).image(7,3,1,source.data()).empty(),"missing metadata safely falls back");
    }

    // GP1 stencil settings and the sequel's no-shadow replay presentation.
    {
        expect(tpl.settings.shadows==5 && tpl.settings.shadow_distance==100 && tpl.settings.shadow_opacity==70 && tpl.settings.shadow_softness==0,"shadow defaults");
        expect(display::source99_presentation().shadows==0,"reference replay has no shadows");
        for(int mode=0;mode<=5;++mode) {
            const auto p=display::parse("[Config]\nVersion = 1\n[Shadows]\nSetting = "+std::to_string(mode)+"\nDrawDistancePercent = 23\nOpacityPercent = 46\nSoftnessPixels = 512\n");
            expect(p.problems.empty() && p.settings.shadows==mode && p.settings.shadow_distance==23 && p.settings.shadow_opacity==46 && p.settings.shadow_softness==512,"shadow settings parse");
        }
        for(const char* value:{"-1","6","1.5","no"}) {
            const auto p=display::parse(std::string("[Config]\nVersion = 1\n[Shadows]\nSetting = ")+value+"\n");
            expect(p.problems.size()==1 && p.settings.shadows==5,"bad shadow setting reported and defaulted");
        }
        const auto bad=display::parse("[Config]\nVersion = 1\n[Shadows]\nDrawDistancePercent = 101\nOpacityPercent = -1\nSoftnessPixels = 513\n");
        expect(bad.problems.size()==3 && bad.settings.shadow_distance==100 && bad.settings.shadow_opacity==70 && bad.settings.shadow_softness==0,"bad shadow percentages/softness default");
        display::Overrides o;
        expect(!display::parse_shadows("3",o) && !display::parse_shadow_distance("0",o) && !display::parse_shadow_opacity("100",o) && !display::parse_shadow_softness("6",o) && o.any(),"shadow overrides accepted");
        auto settings=display::Settings{};display::apply(settings,o);
        const auto p=display::parse(display::apply_changes(display::default_template(),display::changes_for(o)));
        expect(p.problems.empty() && settings==p.settings && p.settings.shadows==3 && p.settings.shadow_distance==0 && p.settings.shadow_opacity==100 && p.settings.shadow_softness==6,"shadow overrides save and roundtrip");
        expect(display::parse_shadow_softness("513",o).has_value() && display::parse_shadow_opacity("101",o).has_value() && display::parse_shadow_distance("-1",o).has_value(),"bad shadow CLI values rejected");
    }
    // Soft shadows were retired on 10 December 2026: SoftnessPixels needs the
    // hidden EnableAbandonedSoftShadows flag, which the template never shows.
    {
        const auto text=std::string(display::default_template());
        expect(text.find("SoftnessPixels")==std::string::npos && text.find("EnableAbandonedSoftShadows")==std::string::npos,
               "template hides the retired soft-shadow keys");
        expect(!tpl.settings.abandoned_soft_shadows && display::effective_shadow_softness(tpl.settings)==0,"soft shadows locked by default");
        const auto locked=display::parse("[Config]\nVersion = 1\n[Shadows]\nSoftnessPixels = 6\n");
        expect(locked.problems.empty() && locked.settings.shadow_softness==6 && display::effective_shadow_softness(locked.settings)==0,
               "SoftnessPixels alone keeps hard edges");
        const auto open=display::parse("[Config]\nVersion = 1\n[Shadows]\nEnableAbandonedSoftShadows = true\nSoftnessPixels = 6\n");
        expect(open.problems.empty() && open.settings.abandoned_soft_shadows && display::effective_shadow_softness(open.settings)==6,
               "hidden flag unlocks the abandoned feather");
        const auto flag_only=display::parse("[Config]\nVersion = 1\n[Shadows]\nEnableAbandonedSoftShadows = true\n");
        expect(flag_only.problems.empty() && display::effective_shadow_softness(flag_only.settings)==0,"flag without a radius stays hard");
        const auto bad_flag=display::parse("[Config]\nVersion = 1\n[Shadows]\nEnableAbandonedSoftShadows = maybe\nSoftnessPixels = 6\n");
        expect(bad_flag.problems.size()==1 && !bad_flag.settings.abandoned_soft_shadows && display::effective_shadow_softness(bad_flag.settings)==0,
               "invalid flag reported and left locked");
        display::Overrides cli;expect(!display::parse_shadow_softness("6",cli),"retired CLI radius still accepted");
        auto s=display::Settings{};display::apply(s,cli);
        expect(s.shadow_softness==6 && display::effective_shadow_softness(s)==0,"CLI radius alone stays hard");
        s.abandoned_soft_shadows=true;expect(display::effective_shadow_softness(s)==6,"CLI radius applies once unlocked");
        expect(display::describe(display::Settings{}).find("hard edges")!=std::string::npos &&
               display::describe(open.settings).find("abandoned soft edges 6 px")!=std::string::npos,"summary reports the effective edge");
    }
    // Accepted spellings, BOM, CRLF, case and inline comments.
    {
        const auto p=display::parse("\xEF\xBB\xBF[config]\r\nversion = 1\r\n[DISPLAY]\r\nresolutionmode = FIXED ; mine\r\n"
                                    "Width=2560\r\nHeight = 1440\t# note\r\nFullscreen = off\r\nAspectRatio = 4:3\r\nMonitor = 1\r\n"
                                    "[hud]\r\nLineWidth = Thin\r\n");
        expect(p.problems.empty(),"BOM/CRLF/case/comments accepted");
        expect(p.settings.resolution==display::ResolutionMode::fixed && p.settings.width==2560 &&
               p.settings.height==1440 && !p.settings.fullscreen && p.settings.aspect==display::AspectRatio::original &&
               p.settings.monitor==1 && p.settings.hud_lines==display::HudLines::thin,"values read");
    }
    // Invalid values fall back predictably, with line numbers.
    {
        const auto p=display::parse("[Config]\nVersion = 1\n[Display]\nResolutionMode = fixed\nWidth = 639\nHeight = 1080\n"
                                    "Fullscreen = ture\nAspectRatio = 16:9\nMonitor = 99\nBogus = 1\nWidth = 1280\n"
                                    "[UnknownSection]\nSetting = 3\nnot a setting\n");
        expect(mentions(p,5,"Width=639"),"out-of-range width reported on line 5");
        expect(p.settings.resolution==display::ResolutionMode::desktop,"invalid fixed size falls back to Desktop");
        expect(p.settings.width==1920 && p.settings.height==1080,"invalid size restores the default last fixed size");
        expect(mentions(p,7,"using true") && p.settings.fullscreen,"invalid boolean uses true");
        expect(mentions(p,8,"using auto") && p.settings.aspect==display::AspectRatio::automatic,"invalid aspect uses auto");
        expect(mentions(p,9,"using 0") && p.settings.monitor==0,"invalid monitor uses 0");
        expect(mentions(p,10,"unknown setting"),"unknown key reported");
        expect(mentions(p,11,"duplicate") && mentions(p,11,"line 5"),"duplicate reports the first line");
        expect(mentions(p,12,"unknown section"),"unknown section reported");
        expect(mentions(p,14,"expected"),"malformed line reported");
    }
    // [Graphics] (25 November 2026): the first game's VSyncMode, AntiAliasing
    // and TextureFilteringMode keys, values and Medium defaults.
    {
        const display::Settings d;
        expect(!d.vsync && d.antialiasing==display::AntiAliasing::smaa && d.filtering==display::TextureFiltering::trilinear,
               "graphics defaults are the first game's Medium: V-Sync off, SMAA, Trilinear");
        const auto r=display::source99_presentation();
        expect(!r.vsync && r.antialiasing==display::AntiAliasing::off && r.filtering==display::TextureFiltering::nearest,
               "source99 replays keep no V-Sync, no anti-aliasing and nearest textures");
        expect(display::parse("[Config]\nVersion = 1\n[Display]\nAspectRatio = auto\n").settings==d,
               "a file without [Graphics] uses the defaults");
        const auto p=display::parse("[Config]\nVersion = 1\n[graphics]\nvsyncmode = ON\nantialiasing = MSAA4\n"
                                    "texturefilteringmode = Anisotropic2\n");
        expect(p.problems.empty() && p.settings.vsync && p.settings.antialiasing==display::AntiAliasing::msaa4 &&
               p.settings.filtering==display::TextureFiltering::anisotropic2,"graphics keys read, any case");
        const char* aa[]={"off","smaa","msaa2","msaa4"};
        for(int i=0;i<4;++i) {
            const auto q=display::parse(std::string("[Config]\nVersion = 1\n[Graphics]\nAntiAliasing = ")+aa[i]+"\n");
            expect(q.problems.empty() && int(q.settings.antialiasing)==i && display::to_string(q.settings.antialiasing)==aa[i],
                   std::string("AntiAliasing = ")+aa[i]+" round-trips");
        }
        const char* tf[]={"nearest","bilinear-original","bilinear-sharp","trilinear","anisotropic2","anisotropic4"};
        for(int i=0;i<6;++i) {
            const auto q=display::parse(std::string("[Config]\nVersion = 1\n[Graphics]\nTextureFilteringMode = ")+tf[i]+"\n");
            expect(q.problems.empty() && int(q.settings.filtering)==i && display::to_string(q.settings.filtering)==tf[i],
                   std::string("TextureFilteringMode = ")+tf[i]+" round-trips");
        }
        const auto bad=display::parse("[Config]\nVersion = 1\n[Graphics]\nVSyncMode = true\nAntiAliasing = fxaa\n"
                                      "TextureFilteringMode = bilinear\nVSync = on\n");
        expect(mentions(bad,4,"one of off,on; using off") && !bad.settings.vsync,"VSyncMode takes off|on only, as in the first game");
        expect(mentions(bad,5,"using smaa") && bad.settings.antialiasing==display::AntiAliasing::smaa,"invalid AntiAliasing uses smaa");
        expect(mentions(bad,6,"using trilinear") && bad.settings.filtering==display::TextureFiltering::trilinear,
               "first-game legacy 'bilinear' is not a value; uses trilinear");
        expect(mentions(bad,7,"unknown setting [Graphics] VSync"),"first-game schema-1 VSync key is reported");
        display::Overrides o;
        expect(display::parse_vsync("yes",o).has_value() && !o.vsync,"V-Sync override takes off|on");
        expect(display::parse_antialiasing("msaa8",o).has_value() && !o.antialiasing,"unsupported AA override rejected");
        expect(display::parse_filtering("anisotropic16",o).has_value() && !o.filtering,"unsupported filter override rejected");
        expect(!display::parse_vsync("on",o) && !display::parse_antialiasing("msaa2",o) && !display::parse_filtering("bilinear-sharp",o) &&
               o.any(),"graphics overrides");
        auto s=display::Settings{};display::apply(s,o);
        expect(s.vsync && s.antialiasing==display::AntiAliasing::msaa2 && s.filtering==display::TextureFiltering::bilinear_sharp,
               "graphics overrides applied");
        const auto saved_text=display::apply_changes(display::default_template(),display::changes_for(o));
        const auto saved=display::parse(saved_text);
        expect(saved.problems.empty() && saved.settings==s,"graphics settings saved in place in the template");
        expect(saved_text.find("VSyncMode = on")!=std::string::npos && saved_text.find("AntiAliasing = msaa2")!=std::string::npos &&
               saved_text.find("TextureFilteringMode = bilinear-sharp")!=std::string::npos,"saved with the first game's spellings");
        const auto added=display::parse(display::apply_changes("[Config]\nVersion = 1\n[Camera]\nFOVDegrees = 90\n",display::changes_for(o)));
        expect(added.problems.empty() && added.settings.antialiasing==display::AntiAliasing::msaa2 && added.settings.fov_degrees==90,
               "[Graphics] appended to an older file");
        const auto text=display::describe(s);
        expect(text.find("V-Sync on")!=std::string::npos && text.find("anti-aliasing msaa2")!=std::string::npos &&
               text.find("texture filtering bilinear-sharp")!=std::string::npos,"graphics described");
        // [Graphics] FrameRate (26 November 2026): original | uncapped | 30..1000.
        expect(d.frame_rate==display::frame_rate_uncapped,"frame rate defaults to uncapped, like the first game");
        expect(r.frame_rate==display::frame_rate_original,"source99 replays draw one frame per field");
        const char* rates[]={"original","uncapped","30","144","1000"};
        const int values[]={display::frame_rate_original,display::frame_rate_uncapped,30,144,1000};
        for(int i=0;i<5;++i) {
            const auto q=display::parse(std::string("[Config]\nVersion = 1\n[Graphics]\nFrameRate = ")+rates[i]+"\n");
            expect(q.problems.empty() && q.settings.frame_rate==values[i] && display::frame_rate_to_string(values[i])==rates[i],
                   std::string("FrameRate = ")+rates[i]+" round-trips");
        }
        expect(display::parse("[Config]\nVersion = 1\n[Graphics]\nFrameRate = UNCAPPED\n").settings.frame_rate==display::frame_rate_uncapped,
               "FrameRate is case-insensitive");
        for(const char* wrong:{"29","1001","0","-1","60fps","50.5","unlimited",""}) {
            const auto q=display::parse(std::string("[Config]\nVersion = 1\n[Graphics]\nFrameRate = ")+wrong+"\n");
            expect(mentions(q,4,"original, uncapped, vrr or a whole number from 30 to 1000; using uncapped") &&
                   q.settings.frame_rate==display::frame_rate_uncapped,std::string("invalid FrameRate '")+wrong+"' reported, uses uncapped");
        }
        {
            display::Overrides f;
            expect(display::parse_frame_rate("10",f).has_value() && !f.frame_rate,"frame-rate override below 30 rejected");
            expect(!display::parse_frame_rate("original",f) && f.frame_rate==display::frame_rate_original && f.any(),"frame-rate override");
            auto fs_=display::Settings{};display::apply(fs_,f);
            expect(fs_.frame_rate==display::frame_rate_original,"frame-rate override applied");
            expect(!display::parse_frame_rate("144",f) && f.frame_rate==144,"numeric frame-rate override");
            const auto ft=display::apply_changes(display::default_template(),display::changes_for(f));
            expect(ft.find("FrameRate = 144")!=std::string::npos && display::parse(ft).settings.frame_rate==144 &&
                   display::parse(ft).problems.empty(),"frame rate saved in place in the template");
            expect(display::describe(display::parse(ft).settings).find("frame rate 144")!=std::string::npos,"frame rate described");
        }
        // FrameRate = vrr and [Overlay] ShowFPS (26 November 2026, frame pacing).
        {
            const auto q=display::parse("[Config]\nVersion = 1\n[Graphics]\nFrameRate = VRR\n");
            expect(q.problems.empty() && q.settings.frame_rate==display::frame_rate_vrr &&
                   display::frame_rate_to_string(display::frame_rate_vrr)=="vrr","FrameRate = vrr round-trips");
            expect(display::vrr_frame_rate(60)==59 && display::vrr_frame_rate(144)==138 && display::vrr_frame_rate(240)==224 &&
                   display::vrr_frame_rate(30)==30 && display::vrr_frame_rate(0)==0,"vrr caps below the refresh rate");
            display::Overrides v;
            expect(!display::parse_frame_rate("vrr",v) && v.frame_rate==display::frame_rate_vrr,"vrr frame-rate override");
            expect(d.show_fps && !r.show_fps,"FPS counter on by default as in the first game's template, off for source99 replays");
            expect(display::parse(display::default_template()).settings.show_fps,"the template turns the FPS counter on");
            const auto off=display::parse("[Config]\nVersion = 1\n[Overlay]\nShowFPS = false\n");
            expect(off.problems.empty() && !off.settings.show_fps,"ShowFPS = false");
            const auto bad=display::parse("[Config]\nVersion = 1\n[Overlay]\nShowFPS = maybe\n");
            expect(mentions(bad,4,"[Overlay] ShowFPS=maybe is not true or false; using true") && bad.settings.show_fps,"invalid ShowFPS reported");
            expect(display::parse("[Config]\nVersion = 1\n").settings.show_fps,"a file without [Overlay] shows the counter");
            display::Overrides o;
            expect(display::parse_show_fps("perhaps",o).has_value() && !o.show_fps,"--show-fps rejects other values");
            expect(!display::parse_show_fps("false",o) && o.show_fps==false && o.any(),"--show-fps false");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(o));
            expect(t.find("ShowFPS = false")!=std::string::npos && display::parse(t).problems.empty() && !display::parse(t).settings.show_fps,
                   "ShowFPS saved in place in the template");
            const auto older=display::apply_changes("[Config]\nVersion = 1\n[Graphics]\nFrameRate = 144\n",display::changes_for(o));
            expect(older.find("[Overlay]\nShowFPS = false")!=std::string::npos && !display::parse(older).settings.show_fps,
                   "[Overlay] appended to an older file");
            expect(display::describe(d).find("FPS counter on")!=std::string::npos,"FPS counter described");
        }
        // [Camera] ViewDepth, UnlockedDrawDistance, UnlockedDistanceUnits (26 November 2026).
        {
            expect(d.view_depth==display::ViewDepth::further && !d.unlocked_draw_distance && d.unlocked_distance_units==8388608,
                   "view depth further, locked, 8388608 by default (the first game's Medium)");
            expect(r.view_depth==display::ViewDepth::original && !r.unlocked_draw_distance,"source99 replays keep the original view depth");
            const auto tp=display::parse(display::default_template());
            expect(tp.problems.empty() && tp.settings.view_depth==display::ViewDepth::further && !tp.settings.unlocked_draw_distance &&
                   tp.settings.unlocked_distance_units==8388608,"the template has the defaults");
            const auto o=display::parse("[Config]\nVersion = 1\n[Camera]\nViewDepth = Original\nUnlockedDrawDistance = true\nUnlockedDistanceUnits = 2097152\n");
            expect(o.problems.empty() && o.settings.view_depth==display::ViewDepth::original && o.settings.unlocked_draw_distance &&
                   o.settings.unlocked_distance_units==2097152,"ViewDepth, UnlockedDrawDistance and UnlockedDistanceUnits read");
            const auto first=display::parse("[Config]\nVersion = 1\n[Camera]\nViewDepth = very-far\n");
            expect(first.settings.view_depth==display::ViewDepth::original && mentions(first,4,"first game's PC depths"),
                   "the first game's very-far reads as original with a note");
            const auto bad=display::parse("[Config]\nVersion = 1\n[Camera]\nViewDepth = endless\nUnlockedDistanceUnits = 1000\nUnlockedDrawDistance = sometimes\n");
            expect(bad.settings.view_depth==display::ViewDepth::further && bad.settings.unlocked_distance_units==8388608 &&
                   !bad.settings.unlocked_draw_distance && mentions(bad,4,"is not one of original,further,furthest; using further") &&
                   mentions(bad,5,"from 1048576 to 8388608") && mentions(bad,6,"true or false"),"invalid view depth values reported");
            expect(display::parse("[Config]\nVersion = 1\n[Camera]\nFurtherScalePercent = 1\n").problems.size()==1,
                   "the first game's FurtherScalePercent is an unknown key");
            display::Overrides v;
            expect(display::parse_view_depth("far",v).has_value() && !v.view_depth,"--view-depth rejects PC-only depths");
            expect(display::parse_unlocked_distance_units("8388609",v).has_value() && !v.unlocked_distance_units,"--unlocked-distance-units range");
            expect(!display::parse_view_depth("original",v) && !display::parse_unlocked_draw_distance("true",v) &&
                   !display::parse_unlocked_distance_units("1048576",v) && v.any(),"view depth overrides");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(v));
            const auto tv=display::parse(t);
            expect(tv.problems.empty() && tv.settings.view_depth==display::ViewDepth::original && tv.settings.unlocked_draw_distance &&
                   tv.settings.unlocked_distance_units==1048576 && t.find("ViewDepth = original")!=std::string::npos,
                   "view depth saved in place in the template");
            const auto older=display::apply_changes("[Config]\nVersion = 1\n[Camera]\nFOVDegrees = 80\n",display::changes_for(v));
            expect(display::parse(older).problems.empty() && older.find("FOVDegrees = 80\nViewDepth = original\n")!=std::string::npos,
                   "view depth keys added to an older [Camera] section");
            expect(display::describe(d).find("view depth further")!=std::string::npos &&
                   display::view_depth_to_string(tv.settings)=="unlocked 1048576 (original when locked)","view depth described");
            // Ranges (view_depth.hpp).
            const auto pal=mission::view_range(r);
            expect(pal.fade==100000 && pal.black==110000 && pal.far_plane==131072 && !pal.radial && pal.field_fade()==75000,
                   "original is the PAL range exactly");
            const auto further=mission::view_range(d);
            expect(further.black==156107 && further.fade==141915 && further.far_plane==186012 && further.radial,
                   "further: the first game's 276736/195000 proportion, from the player");
            expect(std::abs(double(further.black)/110000-276736.0/195000)<1e-5,"further ratio equals the first game's");
            display::Overrides longest;
            expect(!display::parse_view_depth("Furthest",longest) && longest.view_depth==display::ViewDepth::furthest,
                   "Furthest accepted on the command line");
            const auto dome=mission::furthest_range(1048576,1048576);
            expect(dome.furthest && dome.radial && !dome.unlocked && dome.fade>470000 && dome.fade<473000 &&
                   dome.black==628799 && dome.far_plane==648799,"Furthest trade D, eight by eight cells");
            expect(mission::furthest_range(917504,917504).far_plane==570199 &&
                   mission::furthest_range(0,917504)==further,"smaller dome and invalid bounds");
            expect(mission::view_range(display::ViewDepth::furthest,true,1048576).unlocked &&
                   !mission::view_range(display::ViewDepth::furthest,true,1048576).furthest,"unlocked overrides Furthest");
            // A straddling triangle survives even when two corners are out.
            // A roof group is hidden only when the W1 vertical stretch applies.
            mission::WorldMesh mesh;
            mesh.vertices.resize(6);
            mesh.vertices[0].x=2;mesh.vertices[1].x=3;mesh.vertices[2].x=.5f;
            mesh.vertices[3].y=mesh.vertices[4].y=mesh.vertices[5].y=.75f;
            mesh.batches={{-1,0,3},{-1,3,3}};
            mission::CityVisibility boxes(mesh);
            const std::array<double,16> identity={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
            expect(boxes.select(identity,identity,{},1).at(0).end==6 &&
                   boxes.select(identity,identity,{},1,2).at(0).end==3 &&
                   boxes.select(identity,identity,{},.4).empty(),"Furthest keeps partial groups and stretches only the lattice");
            const auto open=mission::view_range(display::ViewDepth::original,true,8388608);
            expect(open.black==8388608 && open.fade==7626007 && open.far_plane==9995561 && open.radial,
                   "unlocked replaces the view depth with its units");
        }
        // [Camera] ExtendCivilianRange (later on 26 November 2026).
        {
            expect(d.extend_civilian_range && !r.extend_civilian_range,"civilian range extended by default, original for source99 replays");
            expect(display::parse(display::default_template()).settings.extend_civilian_range,"the template extends the civilian range");
            const auto off=display::parse("[Config]\nVersion = 1\n[Camera]\nExtendCivilianRange = false\n");
            expect(off.problems.empty() && !off.settings.extend_civilian_range,"ExtendCivilianRange = false");
            const auto bad=display::parse("[Config]\nVersion = 1\n[Camera]\nExtendCivilianRange = lots\n");
            expect(mentions(bad,4,"ExtendCivilianRange=lots is not true or false; using true") && bad.settings.extend_civilian_range,
                   "invalid ExtendCivilianRange reported");
            display::Overrides o;
            expect(display::parse_extend_civilian_range("maybe",o).has_value() && !o.extend_civilian_range,"--extend-civilian-range rejects other values");
            expect(!display::parse_extend_civilian_range("false",o) && o.any(),"--extend-civilian-range false");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(o));
            expect(t.find("ExtendCivilianRange = false")!=std::string::npos && !display::parse(t).settings.extend_civilian_range &&
                   display::parse(t).problems.empty(),"ExtendCivilianRange saved in place in the template");
            expect(display::describe(d).find("civilian range extended")!=std::string::npos,"civilian range described");
            // Ranges.
            const mission::CivilianRange pal;
            expect(pal.suppress==100000 && pal.retain==120000 && pal.radius==8 && !pal.extended(),"the PAL civilian rule");
            expect(mission::civilian_range(mission::view_range(r),true)==pal,"no extension at the original view depth");
            expect(mission::civilian_range(mission::view_range(d),false)==pal,"ExtendCivilianRange = false keeps the PAL rule");
            const auto further=mission::civilian_range(mission::view_range(d),true);
            expect(further.suppress==141915 && further.retain==170298 && further.radius==11 && further.extended(),
                   "further: cone to the fade start, retired beyond 170298, 23x23 grid");
            expect(further.radius*16384+8192>=further.retain,"the grid covers the retirement box");
            const auto open=mission::civilian_range(mission::view_range(display::ViewDepth::original,true,8388608),true);
            expect(open.radius==127 && open.suppress==7626007 && open.retain==9151208,"unlocked: the first game's 255-wide cap");
            expect(mission::civilian_capacity({14,5},pal)==std::array<int,2>{14,5},"PAL car limits unchanged without the extension");
            expect(mission::civilian_capacity({14,5},further)==std::array<int,2>{28,10},"further: car limits doubled with the area");
            expect(mission::civilian_capacity({14,5},open)==std::array<int,2>{94,34},"unlocked: 128 cars at most, in the PAL proportion");
            expect(mission::civilian_capacity({0,0},further)==std::array<int,2>{0,0},"a mission without traffic stays without");
            const auto order=mission::AmbientTraffic::tile_order_for(23);
            std::vector<bool> seen(23);
            for(auto v:order)if(v<23)seen[v]=true;
            expect(order.size()==23 && std::all_of(seen.begin(),seen.end(),[](bool b){return b;}) &&
                   order==mission::AmbientTraffic::tile_order_for(23),"the wide tile order is a fixed permutation");
            const auto big=mission::AmbientTraffic::tile_order_for(255);
            std::vector<bool> all(255);for(auto v:big)all[v]=true;
            expect(big.size()==255 && std::all_of(all.begin(),all.end(),[](bool b){return b;}),"the 255-wide order is a permutation");
        }
        // [Graphics] FullDetail (later on 26 November 2026).
        {
            expect(d.full_detail && !r.full_detail,"full detail on by default as in the first game's template, off for source99 replays");
            expect(display::parse(display::default_template()).settings.full_detail,"the template turns full detail on");
            const auto off=display::parse("[Config]\nVersion = 1\n[Graphics]\nFullDetail = false\n");
            expect(off.problems.empty() && !off.settings.full_detail,"FullDetail = false");
            const auto bad=display::parse("[Config]\nVersion = 1\n[Graphics]\nFullDetail = high\n");
            expect(mentions(bad,4,"[Graphics] FullDetail=high is not true or false; using true") && bad.settings.full_detail,"invalid FullDetail reported");
            display::Overrides o;
            expect(display::parse_full_detail("most",o).has_value() && !o.full_detail,"--full-detail rejects other values");
            expect(!display::parse_full_detail("false",o) && o.any(),"--full-detail false");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(o));
            expect(t.find("FullDetail = false")!=std::string::npos && !display::parse(t).settings.full_detail && display::parse(t).problems.empty(),
                   "FullDetail saved in place in the template");
            expect(display::describe(d).find("full detail on")!=std::string::npos,"full detail described");
        }
        // [Graphics] TrafficDensity (later on 26 November 2026).
        {
            expect(d.traffic_density==display::TrafficDensity::high && r.traffic_density==display::TrafficDensity::high,
                   "traffic density high by default and for source99 replays");
            expect(display::parse(display::default_template()).settings.traffic_density==display::TrafficDensity::high,"the template uses high");
            const auto low=display::parse("[Config]\nVersion = 1\n[Graphics]\nTrafficDensity = Low\n");
            expect(low.problems.empty() && low.settings.traffic_density==display::TrafficDensity::low,"TrafficDensity = Low");
            const auto bad=display::parse("[Config]\nVersion = 1\n[Graphics]\nTrafficDensity = extreme\n");
            expect(mentions(bad,4,"TrafficDensity=extreme is not one of low,medium,high; using high") &&
                   bad.settings.traffic_density==display::TrafficDensity::high,"invalid TrafficDensity reported");
            display::Overrides o;
            expect(display::parse_traffic_density("busy",o).has_value() && !o.traffic_density,"--traffic-density rejects other values");
            expect(!display::parse_traffic_density("medium",o) && o.any(),"--traffic-density medium");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(o));
            expect(t.find("TrafficDensity = medium")!=std::string::npos && display::parse(t).problems.empty() &&
                   display::parse(t).settings.traffic_density==display::TrafficDensity::medium,"TrafficDensity saved in place in the template");
            expect(display::describe(d).find("traffic high")!=std::string::npos,"traffic density described");
            expect(d.effects==display::Effects::medium && r.effects==display::Effects::original,
                   "remastered effects (medium) by default; source99 replays keep the original shapes");
            expect(display::parse(display::default_template()).settings.effects==display::Effects::medium,"the template uses medium effects");
            const auto plain=display::parse("[Config]\nVersion = 1\n[Graphics]\nEffects = Original\n");
            expect(plain.problems.empty() && plain.settings.effects==display::Effects::original,"Effects = Original");
            const auto medium=display::parse("[Config]\nVersion = 1\n[Graphics]\nEffects = medium\n");
            expect(medium.problems.empty() && medium.settings.effects==display::Effects::medium,"Effects = medium");
            const auto high=display::parse("[Config]\nVersion = 1\n[Graphics]\nEffects = high\n");
            expect(high.problems.empty() && high.settings.effects==display::Effects::high,"Effects = high");
            const auto unknown=display::parse("[Config]\nVersion = 1\n[Graphics]\nEffects = ultra\n");
            expect(mentions(unknown,4,"Effects=ultra is not one of original,low,medium,high; using medium") &&
                   unknown.settings.effects==display::Effects::medium,"Effects = ultra (not a level) reported");
            display::Overrides fx;
            expect(display::parse_effects("ultra",fx).has_value() && !fx.effects,"--effects rejects an unknown level");
            expect(!display::parse_effects("high",fx) && fx.effects==display::Effects::high,"--effects high");
            expect(!display::parse_effects("medium",fx) && fx.effects==display::Effects::medium,"--effects medium");
            expect(!display::parse_effects("original",fx) && fx.any(),"--effects original");
            const auto ft=display::apply_changes(display::default_template(),display::changes_for(fx));
            expect(ft.find("Effects = original")!=std::string::npos && display::parse(ft).settings.effects==display::Effects::original,
                   "Effects saved in place in the template");
            expect(display::describe(d).find("effects medium")!=std::string::npos,"effects described");
            using mission::density_capacity;
            expect(density_capacity({14,5},display::TrafficDensity::high)==std::array<int,2>{14,5},"high is the PAL limits");
            expect(density_capacity({14,5},display::TrafficDensity::medium)==std::array<int,2>{7,3},"medium: half, rounded");
            expect(density_capacity({14,5},display::TrafficDensity::low)==std::array<int,2>{2,2},"low: a sixth, at least 2 each");
            expect(density_capacity({0,1},display::TrafficDensity::low)==std::array<int,2>{0,1},"an absent family stays absent; 1 stays 1");
            const auto further=mission::civilian_range(mission::view_range(d),true);
            expect(mission::civilian_capacity(density_capacity({14,5},display::TrafficDensity::medium),further)==std::array<int,2>{14,6},
                   "medium at Further: the area scaling applies after the density");
        }
        // [Graphics] Haze (later on 26 November 2026).
        {
            expect(d.haze==display::Haze::original && r.haze==display::Haze::original,"haze original by default and for source99 replays");
            expect(display::parse(display::default_template()).settings.haze==display::Haze::original,"the template uses original haze");
            const auto at=display::parse("[Config]\nVersion = 1\n[Graphics]\nHaze = Atmospheric\n");
            expect(at.problems.empty() && at.settings.haze==display::Haze::atmospheric,"Haze = Atmospheric");
            const auto bad=display::parse("[Config]\nVersion = 1\n[Graphics]\nHaze = on\n");
            expect(mentions(bad,4,"Haze=on is not one of off,original,atmospheric; using original") && bad.settings.haze==display::Haze::original,
                   "invalid Haze reported");
            display::Overrides o;
            expect(display::parse_haze("thick",o).has_value() && !o.haze,"--haze rejects other values");
            expect(!display::parse_haze("off",o) && o.any(),"--haze off");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(o));
            expect(t.find("Haze = off")!=std::string::npos && display::parse(t).problems.empty() && display::parse(t).settings.haze==display::Haze::off,
                   "Haze saved in place in the template");
            expect(display::describe(d).find("haze original")!=std::string::npos,"haze described");
            // [Graphics] HazeStrength (27 November 2026).
            expect(d.haze_strength==213 && display::parse(display::default_template()).settings.haze_strength==213,
                   "haze strength 213 by default and in the template");
            const auto st=display::parse("[Config]\nVersion = 1\n[Graphics]\nHazeStrength = 100\n");
            expect(st.problems.empty() && st.settings.haze_strength==100,"HazeStrength = 100");
            const auto sb=display::parse("[Config]\nVersion = 1\n[Graphics]\nHazeStrength = 1000\n");
            expect(mentions(sb,4,"HazeStrength=1000 is not a whole number from 50 to 400; using 213") && sb.settings.haze_strength==213,
                   "invalid HazeStrength reported");
            display::Overrides so;
            expect(display::parse_haze_strength("49",so).has_value() && !so.haze_strength,"--haze-strength range");
            expect(!display::parse_haze_strength("300",so) && so.any(),"--haze-strength 300");
            const auto ts=display::apply_changes(display::default_template(),display::changes_for(so));
            expect(ts.find("HazeStrength = 300")!=std::string::npos && display::parse(ts).settings.haze_strength==300 &&
                   display::parse(ts).problems.empty(),"HazeStrength saved in place in the template");
            expect(display::describe(at.settings).find("haze atmospheric 213%")!=std::string::npos,"haze strength described");
        }
        // HD instrument selection and its independent local phosphor strength.
        {
            const auto base=display::parse(display::default_template());
            expect(d.hd_instruments && d.phosphor_intensity==75 && !r.hd_instruments &&
                   base.problems.empty() && base.settings.hd_instruments && base.settings.phosphor_intensity==75,
                   "normal/template HD phosphor at 75, source99 presentation off");
            const char* prefix="[Config]\nVersion=1\n[HUD]\n";
            const auto invalid=display::parse(std::string(prefix)+"HDInstruments=maybe\nPhosphorIntensity=75.5\n");
            expect(invalid.settings.hd_instruments && invalid.settings.phosphor_intensity==75 &&
                   mentions(invalid,4,"using true") && mentions(invalid,5,"using 75"),"invalid HUD values diagnosed and defaulted");
            display::Overrides o;
            expect(display::parse_phosphor_intensity("101",o).has_value() &&
                   display::parse_phosphor_intensity("-1",o).has_value() &&
                   display::parse_hd_instruments("maybe",o).has_value() && !o.any(),"invalid HUD command-line overrides rejected");
            expect(!display::parse_phosphor_intensity("0",o) && !display::parse_hd_instruments("OFF",o) && o.any(),
                   "both zero and off are explicit overrides");
            auto current=d;display::apply(current,o);
            const auto saved=display::parse(display::apply_changes(display::default_template(),display::changes_for(o)));
            expect(!current.hd_instruments && current.phosphor_intensity==0 && saved.settings==current && saved.problems.empty(),
                   "disabled HD and zero strength survive config round-trip");
            const auto maximum=display::parse(std::string(prefix)+"PhosphorIntensity=100\n");
            expect(maximum.problems.empty() && maximum.settings.hd_instruments && maximum.settings.phosphor_intensity==100,
                   "maximum intensity is inclusive");
        }
        // [Bloom] Enabled and Strength (27 November 2026; docs/BLOOM.md).
        {
            expect(d.bloom && d.bloom_strength==35 && !r.bloom,"bloom on at 35 by default, off for source99 replays");
            const auto tp=display::parse(display::default_template()).settings;
            expect(tp.bloom && tp.bloom_strength==35,"the template enables bloom at 35");
            const auto off=display::parse("[Config]\nVersion = 1\n[Bloom]\nEnabled = false\nStrength = 100\n");
            expect(off.problems.empty() && !off.settings.bloom && off.settings.bloom_strength==100,"[Bloom] Enabled = false, Strength = 100");
            const auto bad=display::parse("[Config]\nVersion = 1\n[Bloom]\nEnabled = maybe\nStrength = 101\n");
            expect(mentions(bad,4,"Enabled=maybe is not true or false; using true") && mentions(bad,5,"Strength=101 is not a whole number from 0 to 100; using 35") &&
                   bad.settings.bloom && bad.settings.bloom_strength==35,"invalid bloom values reported");
            display::Overrides o;
            expect(display::parse_bloom("bright",o).has_value() && !o.bloom,"--bloom takes true or false");
            expect(display::parse_bloom_strength("-1",o).has_value() && !o.bloom_strength,"--bloom-strength range");
            expect(!display::parse_bloom("false",o) && !display::parse_bloom_strength("70",o) && o.any(),"--bloom false --bloom-strength 70");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(o));
            const auto saved=display::parse(t);
            expect(t.find("Enabled = false")!=std::string::npos && t.find("Strength = 70")!=std::string::npos && saved.problems.empty() &&
                   !saved.settings.bloom && saved.settings.bloom_strength==70,"bloom saved in place in the template");
            expect(display::describe(d).find("bloom 35")!=std::string::npos && display::describe(saved.settings).find("bloom off")!=std::string::npos,
                   "bloom described");
            // The catalogue: sorted, unique, known gains; rules as the first game's.
            namespace bl=mission::bloom;
            bool sorted=bl::size()>600;
            int previous=-1;
            for(int id=0;id<65536;++id)if(const auto* s=bl::find(id)) {sorted=sorted && s->id==id && id>previous;previous=id;}
            expect(sorted,"bloom catalogue: more than 600 rows, found by id");
            const auto* window=bl::find(5767);
            expect(window && window->kind==bl::Kind::windows && window->gain==.55f && window->rule==bl::Rule::neutral,
                   "TEX 5767: a sequel facade, windows at 0.55, neutral rule");
            const auto* lamp=bl::find(298);
            expect(lamp && lamp->kind==bl::Kind::lights && lamp->gain==.65f,"TEX 298: the first game's hvside14 lamp, 0.65");
            const unsigned char grey[4]={110,110,110,255},dark[4]={90,90,90,255},clear[4]={200,200,200,0};
            expect(bl::selected(*window,0,0,grey) && !bl::selected(*window,0,0,dark) && !bl::selected(*window,0,0,clear),
                   "neutral 104: grey panes glow, darker walls and transparent texels do not");
            std::vector<unsigned char> blank(64*64*4,0);
            bl::Emission e;
            expect(bl::emission_for(5767,64,64,blank.data(),e)==bl::Match::different_image,"a different image under a catalogued id is refused");
            expect(bl::emission_for(1,64,64,blank.data(),e)==bl::Match::none,"an uncatalogued id does not glow");
            const unsigned char low[8]={4,3,0,255,5,4,4,4},zero[8]={0,0,0,255,5,0,0,4};
            expect(bl::fingerprint(low,8)==bl::fingerprint(zero,8),"identity reads colour bytes 0..4 as 0, alpha exactly");
        }
        // [Graphics] FrameQueue (26 November 2026): driver | 1..3, default 1.
        {
            expect(d.frame_queue==1 && r.frame_queue==display::frame_queue_driver,"frame queue 1 by default, driver for source99 replays");
            expect(display::parse(display::default_template()).settings.frame_queue==1,"the template limits the queue to 1");
            expect(display::parse("[Config]\nVersion = 1\n").settings.frame_queue==1,"a file without FrameQueue gets 1");
            const char* names[]={"driver","1","2","3","DRIVER"};
            const int values[]={0,1,2,3,0};
            for(int i=0;i<5;++i) {
                const auto q=display::parse(std::string("[Config]\nVersion = 1\n[Graphics]\nFrameQueue = ")+names[i]+"\n");
                expect(q.problems.empty() && q.settings.frame_queue==values[i],std::string("FrameQueue = ")+names[i]);
            }
            for(const char* wrong:{"0","4","-1","off","1.5",""}) {
                const auto q=display::parse(std::string("[Config]\nVersion = 1\n[Graphics]\nFrameQueue = ")+wrong+"\n");
                expect(mentions(q,4,"is not driver or a whole number from 1 to 3; using 1") && q.settings.frame_queue==1,
                       std::string("invalid FrameQueue '")+wrong+"' reported, uses 1");
            }
            display::Overrides o;
            expect(display::parse_frame_queue("4",o).has_value() && !o.frame_queue,"--frame-queue rejects 4");
            expect(!display::parse_frame_queue("driver",o) && o.frame_queue==0 && o.any(),"--frame-queue driver");
            const auto t=display::apply_changes(display::default_template(),display::changes_for(o));
            expect(t.find("FrameQueue = driver")!=std::string::npos && display::parse(t).problems.empty() &&
                   display::parse(t).settings.frame_queue==0,"FrameQueue saved in place in the template");
            expect(display::describe(d).find("frame queue 1")!=std::string::npos,"frame queue described");
        }
        // The first game's sampler mapping (config.c, native_render.c).
        using F=display::TextureFiltering;
        auto is=[](mission::Sampling s,GLint min,GLint mag,bool mips,int af) {
            return s.min_filter==min && s.mag_filter==mag && s.mipmaps==mips && s.anisotropy==af;
        };
        expect(is(mission::sampling_for(F::nearest),GL_NEAREST,GL_NEAREST,false,1),"nearest: nearest, no mipmaps");
        expect(is(mission::sampling_for(F::bilinear_original),GL_LINEAR,GL_LINEAR,false,1),"bilinear-original: linear both ways");
        expect(is(mission::sampling_for(F::bilinear_sharp),GL_LINEAR,GL_NEAREST,false,1),"bilinear-sharp: linear minification only");
        expect(is(mission::sampling_for(F::trilinear),GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,1),"trilinear: mipmaps, sharp magnification");
        expect(is(mission::sampling_for(F::anisotropic2),GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,2),"anisotropic2: trilinear plus AF 2");
        expect(is(mission::sampling_for(F::anisotropic4),GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,4),"anisotropic4: trilinear plus AF 4");
    }
    // Cockpit (25 November 2026): the first game's completed Havoc cockpit.
    {
        expect(display::Settings{}.cockpit==display::Cockpit::completed,"cockpit defaults to completed");
        expect(display::source99_presentation().cockpit==display::Cockpit::original,"source99 replays keep the PAL cockpit");
        const auto p=display::parse("[Config]\nVersion = 1\n[Display]\nCockpit = original\nAspectRatio = auto\n[HUD]\nLineWidth = thin\n[Display]\n");
        expect(p.settings.cockpit==display::Cockpit::original,"Cockpit = original read beside other settings");
        const auto c=display::parse("[Config]\nVersion = 1\n[Display]\nCockpit = Completed\n");
        expect(c.problems.empty() && c.settings.cockpit==display::Cockpit::completed,"Cockpit = completed read, any case");
        const auto q=display::parse("[Config]\nVersion = 1\n[Display]\nCockpit = original\n");
        expect(q.problems.empty() && q.settings.cockpit==display::Cockpit::original,"Cockpit = original read");
        const auto bad=display::parse("[Config]\nVersion = 1\n[Display]\ncockpit = wide\n");
        expect(mentions(bad,4,"using completed") && bad.settings.cockpit==display::Cockpit::completed,"invalid cockpit uses completed");
        const auto old=display::parse("[Config]\nVersion = 1\n[Display]\nCockpit = auto\n");
        expect(mentions(old,4,"one of completed,original"),"auto is not a cockpit value");
        display::Overrides o;
        expect(display::parse_cockpit("auto",o).has_value() && !o.cockpit,"unsupported cockpit rejected");
        expect(!display::parse_cockpit("original",o) && o.any(),"cockpit override");
        auto s=display::Settings{};display::apply(s,o);
        expect(s.cockpit==display::Cockpit::original,"cockpit override applied");
        const auto saved=display::parse(display::apply_changes(display::default_template(),display::changes_for(o)));
        expect(saved.problems.empty() && saved.settings.cockpit==display::Cockpit::original,"cockpit saved in place");
        expect(display::describe(s).find("cockpit original")!=std::string::npos,"cockpit described");
    }
    // [Camera] FOVDegrees (25 November 2026): the first game's 70..90 range, plus original.
    {
        expect(display::Settings{}.fov_degrees==80,"FOV defaults to the first game's 80");
        expect(display::parse("[Config]\nVersion = 1\n[Display]\nAspectRatio = auto\n").settings.fov_degrees==80,
               "a file without [Camera] uses 80");
        expect(display::source99_presentation().fov_degrees==0,"source99 replays keep the PAL projection");
        const auto p=display::parse("[Config]\nVersion = 1\n[camera]\nfovdegrees = 80\n");
        expect(p.problems.empty() && p.settings.fov_degrees==80,"FOVDegrees = 80 read");
        const auto o=display::parse("[Config]\nVersion = 1\n[Camera]\nFOVDegrees = Original\n");
        expect(o.problems.empty() && o.settings.fov_degrees==0,"FOVDegrees = original read");
        const auto old=display::parse("[Config]\nVersion = 1\n[Camera]\nFOVDegrees = 100\n");
        expect(mentions(old,4,"using 90") && old.settings.fov_degrees==90,"91..100 read as 90, as in the first game");
        const auto low=display::parse("[Config]\nVersion = 1\n[Camera]\nFOVDegrees = 65\n");
        expect(mentions(low,4,"using 80") && low.settings.fov_degrees==80,"below 70 uses the default 80");
        const auto bad=display::parse("[Config]\nVersion = 1\n[Camera]\nFOVDegrees = wide\n");
        expect(mentions(bad,4,"original or a whole number from 70 to 90"),"invalid FOV reported");
        display::Overrides ov;
        expect(display::parse_fov("101",ov).has_value() && !ov.fov_degrees,"out-of-range FOV override rejected");
        expect(!display::parse_fov("original",ov) && ov.any() && *ov.fov_degrees==0,"original FOV override");
        expect(!display::parse_fov("90",ov) && *ov.fov_degrees==90,"FOV override");
        auto st=display::Settings{};display::apply(st,ov);
        expect(st.fov_degrees==90,"FOV override applied");
        const auto saved=display::parse(display::apply_changes(display::default_template(),display::changes_for(ov)));
        expect(saved.problems.empty() && saved.settings.fov_degrees==90,"FOV saved in place");
        const auto added=display::parse(display::apply_changes("[Config]\nVersion = 1\n",display::changes_for(ov)));
        expect(added.problems.empty() && added.settings.fov_degrees==90,"FOV section added to an older file");
        expect(display::describe(st).find("FOV 90")!=std::string::npos,"FOV described");
        // Scales: 1 for original; the first game's focal rule at 80 and 90 degrees.
        expect(mission::fov_scale(0,false)==1 && mission::fov_scale(0,true)==1,"original FOV scale 1");
        expect(std::abs(mission::original_fov_degrees(false)-65.24)<.01 && std::abs(mission::original_fov_degrees(true)-62.13)<.01,
               "PAL views are 65.24 (urban) and 62.13 (orbital) degrees");
        expect(std::abs(mission::fov_scale(90,false)-1.5625)<1e-9,"90 degrees widens the urban view by 1.5625");
        expect(std::abs(160/(160*mission::fov_scale(80,false)/250)-190.68)<.01,"80 degrees: urban focal 190.7 canvas units");
        for(int d=70;d<=90;++d)expect(mission::fov_scale(d,false)>1 && mission::fov_scale(d,true)>1,"every allowed FOV is wider than the PAL view");
        // Classifiers: fov 1 is the original; wider FOVs widen both axes.
        expect(mission::urban_vertical_scale(1)==16384 && mission::civilian_spawn_cone(1,1)==0x2d41,"fov 1 keeps the original classifiers");
        expect(mission::urban_vertical_scale(1.5625)==10486,"urban vertical row at 90 degrees");
        expect(mission::civilian_spawn_cone(1,1.3)<0x2d41 && mission::civilian_spawn_cone(1.333,1.3)<mission::civilian_spawn_cone(1,1.3),
               "spawn cone widens with FOV and Hor+");
        expect(mission::orbital_vertical_scale(1.66)==1 && mission::orbital_vertical_scale(3)<1,"orbital vertical row narrows only beyond 2.4");
    }
    // GameplayView (25 November 2026, source102).
    {
        expect(display::Settings{}.gameplay_view==display::GameplayView::automatic,"gameplay view defaults to auto");
        const auto p=display::parse("[Config]\nVersion = 1\n[Display]\nGameplayView = 4:3\n");
        expect(p.problems.empty() && p.settings.gameplay_view==display::GameplayView::original,"GameplayView = 4:3 read");
        const auto bad=display::parse("[Config]\nVersion = 1\n[Display]\ngameplayview = wide\n");
        expect(mentions(bad,4,"using auto") && bad.settings.gameplay_view==display::GameplayView::automatic,"invalid gameplay view uses auto");
        display::Overrides o;
        expect(display::parse_gameplay_view("16:9",o).has_value() && !o.gameplay_view,"unsupported gameplay view rejected");
        expect(!display::parse_gameplay_view("4:3",o) && o.any(),"gameplay view override");
        auto s=display::Settings{};display::apply(s,o);
        expect(s.gameplay_view==display::GameplayView::original,"gameplay view override applied");
        const auto saved=display::parse(display::apply_changes(display::default_template(),display::changes_for(o)));
        expect(saved.problems.empty() && saved.settings.gameplay_view==display::GameplayView::original,"gameplay view saved in place");
        expect(display::describe(s).find("gameplay view 4:3")!=std::string::npos,"gameplay view described");
    }
    {
        const auto p=display::parse("[Display]\nFullscreen = false\n");
        expect(mentions(p,0,"Version is missing") && !p.settings.fullscreen,"missing version is read as 1");
        const auto newer=display::parse("[Config]\nVersion = 2\n[Display]\nFullscreen = false\n");
        expect(!newer.supported && newer.settings==display::Settings{},"newer schema uses defaults");
        const auto empty=display::parse("");
        expect(empty.settings==display::Settings{},"empty file uses defaults");
    }
    // Overrides and the source99 replay presentation.
    {
        display::Overrides o;
        expect(!display::parse_resolution("1280x1024",o) && o.width==1280 && o.height==1024,"resolution override");
        expect(display::parse_resolution("639x480",o).has_value(),"too-small override rejected");
        expect(display::parse_resolution("1920x",o).has_value(),"incomplete override rejected");
        expect(!display::parse_resolution("Desktop",o) && *o.resolution==display::ResolutionMode::desktop,"desktop override");
        expect(display::parse_aspect("16:9",o).has_value(),"unsupported aspect rejected");
        const auto s=display::source99_presentation();
        expect(s.width==960 && s.height==720 && !s.fullscreen && s.aspect==display::AspectRatio::original &&
               s.hud_lines==display::HudLines::thin && s.gameplay_view==display::GameplayView::original,"source99 presentation");
    }
    // Comment-preserving edits.
    {
        const std::string text(display::default_template());
        display::Overrides o;display::parse_resolution("2560x1440",o);o.fullscreen=false;o.aspect=display::AspectRatio::original;
        const auto edited=display::apply_changes(text,display::changes_for(o));
        const auto p=display::parse(edited);
        expect(p.problems.empty() && p.settings.width==2560 && p.settings.height==1440 &&
               p.settings.resolution==display::ResolutionMode::fixed && !p.settings.fullscreen &&
               p.settings.aspect==display::AspectRatio::original,"edited template");
        std::size_t comments_before=0,comments_after=0;
        for(char c:text)comments_before+=c==';';
        for(char c:edited)comments_after+=c==';';
        expect(comments_before==comments_after && edited.size()>text.size()-10,"comments retained");
        const auto user="; mine\r\n[Display]\r\nWidth = 800 ; keep me\r\nX = y\r\n";
        display::Overrides w;w.width=1024;w.hud_lines=display::HudLines::thin;
        const auto u=display::apply_changes(user,display::changes_for(w));
        expect(u=="; mine\r\n[Display]\r\nWidth = 1024 ; keep me\r\nX = y\r\n\r\n[HUD]\r\nLineWidth = thin\r\n","inline comment, unknown key and CRLF kept");
        display::Overrides m;m.monitor=2;
        const auto added=display::apply_changes("[Display]\nWidth = 800\n\n[HUD]\nLineWidth = thin\n",display::changes_for(m));
        expect(added=="[Display]\nWidth = 800\nMonitor = 2\n\n[HUD]\nLineWidth = thin\n","missing key added to its section");
        const auto noeol=display::apply_changes("[Display]\nWidth = 800",display::changes_for(m));
        expect(noeol=="[Display]\nWidth = 800\nMonitor = 2\n","file without final newline");
        display::Overrides f;f.fullscreen=true;
        expect(display::apply_changes("[Display]\nFullscreen = ;x\n",display::changes_for(f))=="[Display]\nFullscreen = true ;x\n",
               "empty value before comment");
    }
    // Atomic save with external-edit protection, and template creation.
    {
        const auto file=scratch/"GPoliceWOJ.ini";
        fs::remove(file);
        const auto default_file=scratch/"gpolice-woj"/"GPoliceWOJ.ini";
        fs::remove(default_file);
#ifdef _WIN32
        if(!SetEnvironmentVariableW(L"XDG_CONFIG_HOME",scratch.c_str()) ||
           !SetEnvironmentVariableW(L"WOJ_CONFIG",nullptr))return 2;
#else
        ::setenv("XDG_CONFIG_HOME",scratch.c_str(),1);
        ::unsetenv("WOJ_CONFIG");
#endif
        const auto created=display::load(std::nullopt,true);
        expect(created.source==display::Source::created && created.path==default_file &&
               created.text==display::default_template(),"default file created from template");
        const auto again=display::load(std::nullopt,true);
        expect(again.source==display::Source::file && again.text==created.text,"existing file is reused unchanged");
        bool missing=false;
        try{display::load(scratch/"absent.ini",true);}catch(const std::runtime_error&){missing=true;}
        expect(missing,"explicit missing file is an error");
#ifdef _WIN32
        if(!SetEnvironmentVariableW(L"WOJ_CONFIG",(scratch/"absent.ini").c_str()))return 2;
#else
        ::setenv("WOJ_CONFIG",(scratch/"absent.ini").c_str(),1);
#endif
        missing=false;
        try{display::load(std::nullopt,true);}catch(const std::runtime_error&){missing=true;}
        expect(missing,"WOJ_CONFIG missing file is an error");
#ifdef _WIN32
        if(!SetEnvironmentVariableW(L"WOJ_CONFIG",nullptr))return 2;
#else
        ::unsetenv("WOJ_CONFIG");
#endif
        const auto builtin=display::load(std::nullopt,false);
        expect(builtin.source==display::Source::builtin && builtin.path.empty(),"--no-config reads nothing");
        { std::ofstream(file)<<"[Display]\nWidth = 800\n"; }
        const auto read=display::read_text(file);
        display::save_text(file,read,"[Display]\nWidth = 1024\n");
        expect(display::read_text(file)=="[Display]\nWidth = 1024\n","atomic save");
        bool conflict=false;
        try{display::save_text(file,read,"[Display]\nWidth = 640\n");}catch(const std::runtime_error&){conflict=true;}
        expect(conflict && display::read_text(file)=="[Display]\nWidth = 1024\n","external edit protected");
        std::size_t temps=0;for(const auto& e:fs::directory_iterator(scratch))temps+=e.path().filename().string().find(".tmp")!=std::string::npos;
        expect(temps==0,"no temporary files left");
    }
    // Layouts. The 4:3 layout is the source99 rule for every size.
    {
        for(int w=640;w<=4000;w+=37)for(int h=480;h<=2400;h+=53) {
            const auto l=mission::original_layout(w,h);
            const int vw=std::min(w,h*4/3),vh=vw*3/4;
            if(!(l.frame==mission::ViewRect{(w-vw)/2,(h-vh)/2,vw,vh} && l.scene==l.frame && l.output==l.frame && l.extend==1))
                {expect(false,"original layout "+std::to_string(w)+"x"+std::to_string(h));goto done_original;}
        }
        expect(true,"original layout equals source99 across sizes");
        done_original:;
        const auto wide=mission::widescreen_layout(3840,2160);
        expect(wide.scene==mission::ViewRect{0,0,3840,2160} && wide.frame==mission::ViewRect{480,0,2880,2160} &&
               std::abs(wide.extend-4.0/3)<1e-12,"16:9 Hor+ layout");
        const auto wide10=mission::widescreen_layout(3200,2000);
        expect(wide10.frame.h==2000 && wide10.frame.w==2667 && std::abs(wide10.extend-1.2)<1e-12,"16:10 Hor+ layout");
        const auto exact=mission::widescreen_layout(1600,1200);
        expect(exact.scene==exact.frame && exact.extend==1 && exact.output==mission::ViewRect{0,0,1600,1200},"4:3 auto layout");
        const auto tall=mission::widescreen_layout(1280,1024);
        expect(tall.frame==mission::ViewRect{0,32,1280,960} && tall.scene==tall.frame && tall.extend==1 &&
               tall.output==mission::ViewRect{0,0,1280,1024},"5:4 letterbox");
        // Database movie rows 37..217 fill the width of a 16:9 screen at their aspect.
        const auto movie=mission::cinematic_layout(1920,1080);
        const double row=movie.frame.h/252.0;
        // Centred: the bars above and below the active rows are equal.
        expect(movie.frame.w==1920 && std::abs(movie.frame.y+(252-217)*row-(1080-(217-37)*row)/2)<1.5 &&
               std::abs((217-37)*row-1920/(320*252*4/(180.0*320*3)))<1.5,"16:9 in-engine movie rectangle");
        const auto ultra=mission::cinematic_layout(2560,1080);
        expect(std::abs((217-37)*ultra.frame.h/252.0-1080)<1.5,"21:9 in-engine movie uses full height");
        const auto video=mission::video_frame(1920,1080);
        expect(std::abs(192*video.h/252.0-1080)<1.5 && std::abs(video.w-1890)<1.5,"16:9 PAL video picture");
        const auto at4k=mission::widescreen_layout(3840,2160);
        expect(mission::hud_line_width(at4k,true)==9 && mission::hud_line_width(at4k,false)==1,"HUD line widths");
        expect(mission::tracer_line_width(mission::original_layout(960,720),true)==2,"tracer width at 960x720");
    }
    // Presentation-only Hor+ classification: identity camera at the origin,
    // drawables 40,000 units ahead at given horizontal angles, radius zero.
    {
        const mission::steering::Matrix identity{16384,0,0,0,16384,0,0,0,16384};
        auto at=[](double degrees){return mission::steering::Vector{int(std::lround(40000*std::tan(degrees*M_PI/180))),0,40000};};
        const auto urban=mission::effect_view({0,0,0},identity,false), wide=mission::effect_view({0,0,0},identity,false,4.0/3);
        expect(urban.visible(at(30),0) && wide.visible(at(30),0),"urban 30 degrees: original and widened");
        expect(!urban.visible(at(36),0) && wide.visible(at(36),0),"urban 36 degrees: widened only (4:3 edge 32.6)");
        expect(!urban.visible(at(42),0) && !wide.visible(at(42),0),"urban 42 degrees: outside 16:9 (edge 40.5)");
        expect(!wide.visible({0,0,-40000},0) && !wide.visible({30000,0,-40000},0),"urban: behind the camera stays hidden");
        expect(!wide.visible({0,30000,40000},0),"urban: vertical limit unchanged (36.9 degrees above)");
        const auto space=mission::effect_view({0,0,0},identity,true), space169=mission::effect_view({0,0,0},identity,true,4.0/3),
                   space2=mission::effect_view({0,0,0},identity,true,2.0);
        expect(space.visible(at(44),0) && space169.visible(at(44),0),"orbital: original 45-degree cone covers 16:9");
        expect(!space.visible(at(48),0) && !space169.visible(at(48),0) && space2.visible(at(48),0),
               "orbital 48 degrees: widened only beyond 2.2:1");
        for(int i=0;i<9;++i)if(space.orbital.projection[i]!=space169.orbital.projection[i]){expect(false,"orbital 16:9 view equals original");break;}
    }
    // Gameplay view helpers (GameplayView = auto). At 4:3 every value is the original.
    {
        expect(mission::urban_horizontal_scale(1)==13107 && mission::urban_horizontal_scale(0.8)==13107,"urban scale original at 4:3");
        expect(mission::urban_horizontal_scale(16.0/9/(4.0/3))==9830,"urban scale at 16:9");
        expect(mission::civilian_spawn_cone(1)==0x2d41,"spawn cone original at 4:3");
        const auto plane=mission::asteroid_sector_plane(1);
        expect(plane.a==-8473 && plane.b==14067,"asteroid sector planes original at 4:3");
        // The cone keeps the original 5.67-degree margin beyond each screen's corner.
        auto corner=[](double k){return std::atan(std::hypot(0.64*k,0.512))*180/M_PI;};
        auto cone=[](double k){return std::acos(mission::civilian_spawn_cone(k)/16384.0)*180/M_PI;};
        for(double k:{1.2,4.0/3,1.778,2.0}) {
            expect(cone(k)>=45-0.01 && cone(k)-corner(k)>5.6 && cone(k)-corner(k)<5.75,
                   "spawn cone covers the screen corner with the original margin, k="+std::to_string(k));
        }
        // The sector plane passes through the displayed horizontal edge.
        for(double k:{4.0/3,1.778}) {
            const auto w=mission::asteroid_sector_plane(k);
            const double edge=256.0/425*k;
            expect(std::abs(double(-w.a)/w.b-edge)<0.002,"asteroid sector plane at the displayed edge, k="+std::to_string(k));
        }
        expect(mission::orbital_horizontal_scale(4.0/3)==1 && mission::orbital_horizontal_scale(2.0)<1,"orbital cone widens only beyond 2.2:1");
    }
    std::cout<<checks-failures<<" of "<<checks<<" display checks passed\n";
    return failures?1:0;
}
