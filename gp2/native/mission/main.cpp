#include "session.hpp"
#if !defined(_WIN32) || defined(GPED_WINDOWS_PLAYER)
#include "gped_connections.hpp"
#include "gped_session.hpp"
#endif
#include "gped_profile.hpp"
#include "player_entry.hpp"
#include "crash_log.hpp"
#include "video.hpp"
#include "display.hpp"
#include "frame_interpolation.hpp"
#include "frame_pacing.hpp"
#include "frame_queue.hpp"
#include "fps_counter.hpp"
#include "controls.hpp"
#include "debug_tools.hpp"
#include "main_menu.hpp"
#include "../../../shared/subtitle_s1.h"
#include "crt/monitor.hpp"
#include "frontend_blur.hpp"
#include "mission_loading.hpp"
#include "loading_art.hpp"
#include "presentation.hpp"
#include <future>
#include "windows_platform.hpp"
#ifndef _WIN32
#include <unistd.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif
#include <algorithm>
#include <chrono>
#include <cerrno>
#include <cstring>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <thread>

using namespace woj::mission;
namespace fs=std::filesystem;
namespace display=woj::display;
namespace {
fs::path native_executable() {
#ifdef _WIN32
    return gp::host::executable_path();
#else
    return fs::read_symlink("/proc/self/exe");
#endif
}
fs::path native_launcher(const fs::path& executable) {
#ifdef _WIN32
    if(auto path=gp::host::environment_path(L"WOJ_LAUNCHER")) {
        if(!path->is_absolute())throw std::runtime_error("WOJ_LAUNCHER must be absolute");
        return *path;
    }
#else
    if(const char* path=std::getenv("WOJ_LAUNCHER"))return fs::path(path);
#endif
    return executable.parent_path().parent_path()/"play";
}
// HD presentation (docs/GRAPHICS-SETUP.md#hd-presentation). The runtime
// settings take what this system can show; the INI keeps the player's choice.
// parsed: the settings were just read from the INI and hold the saved choice.
void settle_presentation(display::Settings& s,bool parsed) {
    static display::Settings saved;
    if(parsed)saved=s;
    display::Settings want=s;
    want.crt=saved.crt;want.hd_menu_fonts=saved.hd_menu_fonts;want.hd_hud_fonts=saved.hd_hud_fonts;want.hd_instruments=saved.hd_instruments;
    static std::vector<std::string> reported;
    const auto lines=presentation::report(want,presentation::current());
    if(lines!=reported) {
        for(const auto& line:lines)std::cerr<<"[presentation] "<<line<<'\n';
        reported=lines;
    }
    s=presentation::shown(want,presentation::current());
}
// The lettering the renderer loaded beside its hud.bin.
std::string font_problem(const Renderer& renderer,const fs::path& hud) {
    if(renderer.has_font_pack())return {};
    std::error_code ec;
    return fs::exists(hud.parent_path()/"fonts.bin",ec)?"HD fonts damaged: run ./play to prepare them":
                                                       "HD fonts missing: run ./play to prepare them";
}
struct SDLGuard {
    explicit SDLGuard(Uint32 flags=SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER) {
        // Set before SDL video initialization so GP2 groups separately from GP1.
        SDL_setenv("SDL_VIDEO_X11_WMCLASS","gpolice-woj",1);
        SDL_SetHint("SDL_APP_NAME","G-Police 2: Weapons of Justice");
        if (SDL_Init(flags)!=0)
            throw std::runtime_error(SDL_GetError());
    }
    ~SDLGuard() { SDL_Quit(); }
};

// Leading display options, accepted in any order before the command. See docs/DISPLAY.md.
struct LaunchOptions {
    MonitorCamera camera;
    std::optional<fs::path> config;
    bool no_config=false;
    bool pal_loading=false;
    std::optional<fs::path> load_save;
    std::string save_route;
    std::string menu_page,return_menu,campaign_state;
    fs::path menu_assets;
    int difficulty=1;
    bool replay_to_menu=false; // Private verification: hand a completed pad replay to the live UI.
    display::Overrides overrides;
    std::optional<fs::path> frame_log;   // --frame-log PATH: one CSV row per frame (never saved)
    std::optional<fs::path> controls_log; // --controls-log PATH: one CSV row per field (never saved)
    // --virtual-controller PATH: verification only. Attaches an SDL virtual
    // game controller and moves it at the listed fields (docs/CONTROLS.md).
    std::optional<fs::path> virtual_controller;
    bool virtual_raw=false;
    // Private verification (docs/EARNED-CAMPAIGN.md): after the player deploys
    // from a frontend briefing, flight input comes from DIR/story-NN.pad (or
    // bonus-NN.pad) in the --replay format; menus stay live. Forwarded through
    // every menu, mission and load transition.
    std::optional<fs::path> mission_inputs,mission_captures;
};
std::vector<std::string> parse_options(int argc,char** argv,LaunchOptions& o) {
    std::vector<std::string> args(argv+1,argv+argc);
    std::size_t i=0;
    auto value=[&](const std::string& option) {
        if(i+1>=args.size())throw std::runtime_error(option+" needs a value");
        return args[++i];
    };
    auto check=[](const std::optional<std::string>& error) {if(error)throw std::runtime_error(*error);};
    for(;i<args.size();++i) {
        const auto& a=args[i];
        if(a=="--config") {o.config=fs::u8path(value(a));o.no_config=false;}
        else if(a=="--pal-loading")o.pal_loading=true;
        else if(a=="--load-save")o.load_save=fs::absolute(fs::u8path(value(a)));
        else if(a=="--save-route")o.save_route=value(a);
        else if(a=="--menu-page")o.menu_page=value(a);
        else if(a=="--return-menu")o.return_menu=value(a);
        else if(a=="--menu-assets")o.menu_assets=fs::absolute(fs::u8path(value(a)));
        else if(a=="--campaign-state")o.campaign_state=value(a);
        else if(a=="--blur-mode")check(display::parse_blur_mode(value(a),o.overrides));
        else if(a=="--blur-intensity")check(display::parse_blur_intensity(value(a),o.overrides));
        else if(a=="--difficulty") {o.difficulty=std::stoi(value(a));if(o.difficulty<0 || o.difficulty>2)throw std::runtime_error("Difficulty must be 0..2");}
        else if(a=="--replay-to-menu")o.replay_to_menu=true;
        else if(a=="--no-config") {o.no_config=true;o.config.reset();}
        else if(a=="--resolution")check(display::parse_resolution(value(a),o.overrides));
        else if(a=="--fullscreen")o.overrides.fullscreen=true;
        else if(a=="--windowed")o.overrides.fullscreen=false;
        else if(a=="--aspect")check(display::parse_aspect(value(a),o.overrides));
        else if(a=="--hd-instruments")check(display::parse_hd_instruments(value(a),o.overrides));
        else if(a=="--phosphor-intensity")check(display::parse_phosphor_intensity(value(a),o.overrides));
        else if(a=="--hud-lines")check(display::parse_hud_lines(value(a),o.overrides));
        else if(a=="--monitor")check(display::parse_monitor(value(a),o.overrides));
        else if(a=="--gameplay-view")check(display::parse_gameplay_view(value(a),o.overrides));
        else if(a=="--cockpit")check(display::parse_cockpit(value(a),o.overrides));
        else if(a=="--fov")check(display::parse_fov(value(a),o.overrides));
        else if(a=="--vsync")check(display::parse_vsync(value(a),o.overrides));
        else if(a=="--anti-aliasing")check(display::parse_antialiasing(value(a),o.overrides));
        else if(a=="--texture-filtering")check(display::parse_filtering(value(a),o.overrides));
        else if(a=="--frame-rate")check(display::parse_frame_rate(value(a),o.overrides));
        else if(a=="--crt")check(display::parse_crt(value(a),o.overrides));
        else if(a=="--show-fps")check(display::parse_show_fps(value(a),o.overrides));
        else if(a=="--frame-queue")check(display::parse_frame_queue(value(a),o.overrides));
        else if(a=="--view-depth")check(display::parse_view_depth(value(a),o.overrides));
        else if(a=="--unlocked-draw-distance")check(display::parse_unlocked_draw_distance(value(a),o.overrides));
        else if(a=="--unlocked-distance-units")check(display::parse_unlocked_distance_units(value(a),o.overrides));
        else if(a=="--extend-civilian-range")check(display::parse_extend_civilian_range(value(a),o.overrides));
        else if(a=="--full-detail")check(display::parse_full_detail(value(a),o.overrides));
        else if(a=="--traffic-density")check(display::parse_traffic_density(value(a),o.overrides));
        else if(a=="--gamma")check(display::parse_gamma(value(a),o.overrides));
        else if(a=="--haze")check(display::parse_haze(value(a),o.overrides));
        else if(a=="--effects")check(display::parse_effects(value(a),o.overrides));
        else if(a=="--haze-strength")check(display::parse_haze_strength(value(a),o.overrides));
        else if(a=="--shadows")check(display::parse_shadows(value(a),o.overrides));
        else if(a=="--shadow-distance")check(display::parse_shadow_distance(value(a),o.overrides));
        else if(a=="--shadow-opacity")check(display::parse_shadow_opacity(value(a),o.overrides));
        else if(a=="--shadow-softness")check(display::parse_shadow_softness(value(a),o.overrides));
        else if(a=="--bloom")check(display::parse_bloom(value(a),o.overrides));
        else if(a=="--bloom-strength")check(display::parse_bloom_strength(value(a),o.overrides));
        else if(a=="--frame-log")o.frame_log=fs::absolute(fs::u8path(value(a)));
        else if(a=="--controls-log")o.controls_log=fs::absolute(fs::u8path(value(a)));
        else if(a=="--mission-inputs")o.mission_inputs=fs::absolute(fs::u8path(value(a)));
        else if(a=="--mission-captures")o.mission_captures=fs::absolute(fs::u8path(value(a)));
        else if(a=="--virtual-controller" || a=="--virtual-joystick") {o.virtual_controller=fs::absolute(fs::u8path(value(a)));o.virtual_raw=a=="--virtual-joystick";}
        else break;
    }
    return {args.begin()+std::ptrdiff_t(i),args.end()};
}

// --virtual-controller: an SDL virtual controller driven by a script of
// `FIELD button NAME 0|1` and `FIELD axis NAME VALUE` lines, with SDL's
// controller names (a, b, start, rightshoulder, leftx, righty,
// righttrigger, ...). It reaches the game through SDL like a real pad.
// A line `origin live` counts FIELD from the first field of the mission's
// live loop instead, so loading time on a slower PC cannot shift the input
// (the T43 benchmark, docs/THINKPAD-FLIGHT-PERFORMANCE.md).
class VirtualController {
public:
    explicit VirtualController(const fs::path& path,bool raw=false):raw_(raw) {
        std::ifstream in(path);
        if(!in)throw std::runtime_error("Cannot read the virtual controller script "+path.u8string());
        for(std::string line;std::getline(in,line);) {
            line=line.substr(0,line.find('#'));
            std::istringstream row(line);
            Step s;std::string name,extra;
            if(std::istringstream directive(line);directive>>name && name=="origin") {
                if(!(directive>>name) || name!="live" || directive>>extra)throw std::runtime_error("Use 'origin live' in a virtual controller script");
                live_origin_=true;continue;
            }
            if(!(row>>s.field))continue;
            if(!(row>>s.kind>>name>>s.value) || row>>extra)throw std::runtime_error("Invalid virtual controller line: "+line);
            if(s.kind=="device") {
                if(name!="attach" && name!="detach")throw std::runtime_error("Unknown virtual device operation");
                s.index=name=="attach";
            } else if(!raw_ && s.kind=="button") {
                s.index=SDL_GameControllerGetButtonFromString(name.c_str());
                if(s.index<0)throw std::runtime_error("Unknown controller button "+name);
            } else if(!raw_ && s.kind=="axis") {
                s.index=SDL_GameControllerGetAxisFromString(name.c_str());
                if(s.index<0)throw std::runtime_error("Unknown controller axis "+name);
            } else {
                if(s.kind=="raw-button")s.kind="button";
                if(s.kind=="raw-axis")s.kind="axis";
                if(s.kind=="raw-hat")s.kind="hat";
                const int limit=s.kind=="button"?32:s.kind=="axis"?8:s.kind=="hat"?2:0;
                std::istringstream number(name);
                if(!(number>>s.index) || number>>extra || s.index<0 || s.index>=limit)throw std::runtime_error("Invalid raw input: "+line);
            }
            if((s.kind=="button" && (s.value<0 || s.value>1)) ||
               (s.kind=="axis" && (s.value<-32768 || s.value>32767)) ||
               (s.kind=="hat" && (s.value<0 || s.value>15)))throw std::runtime_error("Invalid virtual input value: "+line);
            steps_.push_back(s);
        }
        attach();
    }
    ~VirtualController() {detach();}
    // The live loop's first field, for scripts with `origin live`.
    void start_live(std::uint64_t field) {if(live_origin_ && !live_started_){origin_=field;live_started_=true;}}
    void field(std::uint64_t field) {
        if(live_origin_ && !live_started_) {SDL_JoystickUpdate();return;}
        field-=origin_;
        for(const auto& s:steps_)if(s.field==field) {
            if(s.kind=="device") {if(s.index)attach();else detach();}
            else if(stick_) {
                if(s.kind=="button")SDL_JoystickSetVirtualButton(stick_,s.index,Uint8(s.value));
                else if(s.kind=="hat")SDL_JoystickSetVirtualHat(stick_,s.index,Uint8(s.value));
                else SDL_JoystickSetVirtualAxis(stick_,s.index,Sint16(s.value));
            }
        }
        SDL_JoystickUpdate();
    }
private:
    void attach() {
        if(stick_)return;
        const auto type=raw_?SDL_JOYSTICK_TYPE_FLIGHT_STICK:SDL_JOYSTICK_TYPE_GAMECONTROLLER;
#if SDL_VERSION_ATLEAST(2,24,0)
        SDL_VirtualJoystickDesc desc{};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type=type;
        desc.naxes=8;desc.nbuttons=32;desc.nhats=2;
        desc.name=raw_?"Weapons of Justice unmapped virtual joystick":"Weapons of Justice virtual controller";
        const int index=SDL_JoystickAttachVirtualEx(&desc);
#else
        const int index=SDL_JoystickAttachVirtual(type,8,32,2);
#endif
        if(index<0 || !(stick_=SDL_JoystickOpen(index)))throw std::runtime_error(std::string("Cannot attach a virtual controller: ")+SDL_GetError());
        if(!raw_) {
            SDL_JoystickSetVirtualAxis(stick_,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);
            SDL_JoystickSetVirtualAxis(stick_,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);
        }
        SDL_JoystickUpdate();
    }
    void detach() {
        if(!stick_)return;
        const auto id=SDL_JoystickInstanceID(stick_);
        int index=-1;
        for(int i=0;i<SDL_NumJoysticks();++i)if(SDL_JoystickGetDeviceInstanceID(i)==id)index=i;
        SDL_JoystickClose(stick_);stick_=nullptr;
        if(index>=0)SDL_JoystickDetachVirtual(index);
    }
    struct Step {std::uint64_t field=0;std::string kind;int index=0,value=0;};
    std::vector<Step> steps_;
    bool raw_=false,live_origin_=false,live_started_=false;
    std::uint64_t origin_=0;
    SDL_Joystick* stick_=nullptr;
};

void report_problems(const display::Loaded& loaded) {
    for(const auto& p:loaded.parsed.problems)
        std::cerr<<"[display] "<<loaded.path.u8string()<<(p.line?":"+std::to_string(p.line):std::string())<<": "<<p.message<<'\n';
}
// Mouse, keyboard and controller settings from the same file (docs/CONTROLS.md).
struct LaunchControls { woj::controls::Settings settings=woj::controls::defaults(); fs::path controller_db, config; };
LaunchControls read_controls(const display::Loaded& loaded) {
    LaunchControls out;
    if(loaded.source==display::Source::builtin)return out;
    const auto parsed=woj::controls::parse(loaded.text);
    for(const auto& p:parsed.problems)
        std::cerr<<"[controls] "<<loaded.path.u8string()<<(p.line?":"+std::to_string(p.line):std::string())<<": "<<p.message<<'\n';
    out.settings=parsed.settings;
    out.config=loaded.path;
    // An SDL mapping file beside the INI adds controllers SDL does not know, as in the first game.
    out.controller_db=loaded.path.parent_path()/"gamecontrollerdb.txt";
    return out;
}
void configure_subtitles(const display::Settings& s) {
    s2_configure("gp2",s.subtitles,s.subtitle_size,s.subtitle_background,s.subtitle_speakers);
}
// Settings for a game or movie launch: the INI (created from the template
// when the default file is missing), then session overrides.
display::Settings launch_settings(const LaunchOptions& o,LaunchControls* controls,const std::string& mode) {
    const auto loaded=display::load(o.config,!o.no_config);
    if(loaded.source==display::Source::builtin)std::cerr<<"[display] settings: built-in defaults (no configuration file)\n";
    else std::cerr<<"[display] settings: "<<loaded.path.u8string()
                  <<(loaded.source==display::Source::created?" (created from the template)":"")<<'\n';
    report_problems(loaded);
    auto settings=loaded.settings;
    display::apply(settings,o.overrides);
    configure_subtitles(settings);
    install_crash_log(crash_log_path(loaded.path));
    crash_launch(mode+" route="+(o.save_route.empty()?"unspecified":o.save_route)+" config="+(loaded.path.empty()?"built-in":loaded.path.filename().u8string())
                 +" load_save="+(o.load_save?"yes":"no")+"\nsettings="+display::describe(settings));
    select_opengl_version(settings.opengl_version);
    std::cerr<<"[display] requested: "<<display::describe(settings)<<(o.overrides.any()?" (with session options)":"")<<'\n';
    if(controls) {
        *controls=read_controls(loaded);
        std::cerr<<"[controls] "<<woj::controls::describe(controls->settings)<<'\n';
    }
    return settings;
}
// Reads the configuration without creating anything, for listings and checks.
display::Loaded peek(const LaunchOptions& o) {
    display::Loaded loaded;
    if(o.no_config)return loaded;
    std::optional<fs::path> path=o.config;
#ifdef _WIN32
    if(!path)path=gp::host::environment_path(L"WOJ_CONFIG");
#else
    if(!path) if(const char* env=std::getenv("WOJ_CONFIG"); env && *env)path=fs::path(env);
#endif
    if(!path)path=display::default_path();
    if(!path)return loaded;
    loaded.path=*path;
    std::error_code ec;
    if(!fs::exists(*path,ec))return loaded;
    loaded.source=display::Source::file;
    loaded.text=display::read_text(*path);
    loaded.parsed=display::parse(loaded.text);
    loaded.settings=loaded.parsed.settings;
    return loaded;
}

int check_config(const LaunchOptions& o) {
    const auto loaded=peek(o);
    if(loaded.source==display::Source::builtin) {
        std::cout<<(loaded.path.empty()?std::string("No configuration file"):loaded.path.u8string()+" does not exist")
                 <<"; the game uses built-in defaults: "<<display::describe(loaded.settings)<<'\n';
        return o.config?2:0;
    }
    for(const auto& p:loaded.parsed.problems)
        std::cout<<loaded.path.u8string()<<(p.line?":"+std::to_string(p.line):std::string())<<": "<<p.message<<'\n';
    const auto controls=woj::controls::parse(loaded.text);
    for(const auto& p:controls.problems)
        std::cout<<loaded.path.u8string()<<(p.line?":"+std::to_string(p.line):std::string())<<": "<<p.message<<'\n';
    std::cout<<loaded.path.u8string()<<": "<<display::describe(loaded.settings)<<'\n';
    std::cout<<loaded.path.u8string()<<": controls: "<<woj::controls::describe(controls.settings)<<'\n';
    return loaded.parsed.problems.empty() && controls.problems.empty()?0:2;
}

int list_modes(const LaunchOptions& o) {
    const auto loaded=peek(o);
    auto settings=loaded.settings;
    display::apply(settings,o.overrides);
    SDLGuard sdl(SDL_INIT_VIDEO);
    std::cout<<"Settings: "<<(loaded.path.empty()?std::string("built-in defaults"):loaded.path.u8string()+
               (loaded.source==display::Source::builtin?" (not created yet; defaults shown)":""))<<'\n'
             <<"Current: "<<display::describe(settings)<<'\n'
             <<"Video driver: "<<SDL_GetCurrentVideoDriver()<<'\n';
    display::print_modes(std::cout,settings);
    std::cout<<"Windowed play also accepts any size from 640x480 to 8192x8192.\n";
    return 0;
}

int set_display(const LaunchOptions& o) {
    if(o.no_config)throw std::runtime_error("--set-display needs a configuration file");
    if(!o.overrides.any())throw std::runtime_error("--set-display needs --resolution, --fullscreen, --windowed, --aspect, --hud-lines, --hd-instruments, --phosphor-intensity, --monitor, --gameplay-view, --cockpit, --fov, --vsync, --anti-aliasing, --texture-filtering, --frame-rate, --frame-queue, --show-fps, --view-depth, --unlocked-draw-distance, --unlocked-distance-units, --extend-civilian-range, --full-detail, --traffic-density, --gamma, --haze, --haze-strength, --effects, --blur-mode, --blur-intensity, --bloom, --bloom-strength, --shadows, --shadow-distance or --shadow-opacity");
    const auto loaded=display::load(o.config,true);
    report_problems(loaded);
    if(!loaded.parsed.supported)throw std::runtime_error(loaded.path.u8string()+" uses a newer schema; it was not changed");
    auto settings=loaded.settings;
    display::apply(settings,o.overrides);
    if(settings.resolution==display::ResolutionMode::fixed && settings.fullscreen) {
        if(SDL_Init(SDL_INIT_VIDEO)==0) {
            const auto list=display::modes_for(settings.monitor);
            const bool offered=list.offers(settings.width,settings.height);
            SDL_Quit();
            if(!offered)throw std::runtime_error("Monitor "+std::to_string(settings.monitor)+" does not offer "+
                std::to_string(settings.width)+"x"+std::to_string(settings.height)+
                " fullscreen. Choose a size from ./play --display-modes, or add --windowed. Nothing was saved.");
        } else std::cerr<<"[display] cannot check display modes ("<<SDL_GetError()
                        <<"); an unavailable size falls back to Desktop at launch\n";
    }
    auto changes=display::changes_for(o.overrides);
    // Desktop keeps the last fixed size, so only the mode key changes.
    const auto text=display::apply_changes(loaded.text,changes);
    if(text==loaded.text) {std::cout<<"Unchanged "<<loaded.path.u8string()<<": "<<display::describe(settings)<<'\n';return 0;}
    display::save_text(loaded.path,loaded.text,text);
    const auto check=display::parse(text);
    std::cout<<"Saved "<<loaded.path.u8string()<<": "<<display::describe(check.settings)<<'\n';
    return 0;
}

void forward_launch_options(const LaunchOptions& options,const fs::path& config,const fs::path& executable,
                            std::vector<std::string>& words) {
    if(executable.parent_path().filename()=="build32")words.push_back("--32");
    if(!config.empty())words.insert(words.end(),{"--config",fs::absolute(config).u8string()});
    if(options.controls_log)words.insert(words.end(),{"--controls-log",options.controls_log->u8string()});
    if(options.mission_inputs)words.insert(words.end(),{"--mission-inputs",options.mission_inputs->string()});
    if(options.mission_captures)words.insert(words.end(),{"--mission-captures",options.mission_captures->string()});
    if(options.frame_log)words.insert(words.end(),{"--frame-log",options.frame_log->string()});
    if(options.pal_loading)words.push_back("--pal-loading");
    if(options.no_config)words.push_back("--no-config");
    // Preserve every explicit presentation override without writing it to the INI.
    static const std::map<std::string,std::string> flags{
        {"AspectRatio","--aspect"},{"Monitor","--monitor"},{"GameplayView","--gameplay-view"},
        {"Cockpit","--cockpit"},{"FOVDegrees","--fov"},{"ViewDepth","--view-depth"},
        {"UnlockedDrawDistance","--unlocked-draw-distance"},{"UnlockedDistanceUnits","--unlocked-distance-units"},
        {"ExtendCivilianRange","--extend-civilian-range"},{"LineWidth","--hud-lines"},{"PhosphorIntensity","--phosphor-intensity"},
        {"BlurMode","--blur-mode"},{"BlurIntensity","--blur-intensity"},{"VSyncMode","--vsync"},{"AntiAliasing","--anti-aliasing"},{"TextureFilteringMode","--texture-filtering"},
        {"FrameRate","--frame-rate"},{"FrameQueue","--frame-queue"},{"FullDetail","--full-detail"},
        {"TrafficDensity","--traffic-density"},{"GammaCorrection","--gamma"},{"Haze","--haze"},{"Effects","--effects"},
        {"HazeStrength","--haze-strength"},{"ShowFPS","--show-fps"},{"Setting","--shadows"},
        {"DrawDistancePercent","--shadow-distance"},{"OpacityPercent","--shadow-opacity"},
        {"SoftnessPixels","--shadow-softness"},{"Enabled","--bloom"},{"Strength","--bloom-strength"}
    };
    for(const auto& change:display::changes_for(options.overrides)) {
        const std::string key=change.key;
        if(key=="Width" || key=="Height")continue;
        if(key=="ResolutionMode") {if(change.value=="desktop")words.insert(words.end(),{"--resolution","desktop"});}
        else if(key=="HDInstruments")words.insert(words.end(),{"--hd-instruments",change.value=="true"?"on":"off"});
        else if(key=="Fullscreen")words.push_back(change.value=="true"?"--fullscreen":"--windowed");
        else words.insert(words.end(),{change.section=="CRT"?"--crt":flags.at(key),change.value});
    }
    if(options.overrides.resolution!=display::ResolutionMode::desktop && options.overrides.width && options.overrides.height)words.insert(words.end(),{"--resolution",std::to_string(*options.overrides.width)+"x"+std::to_string(*options.overrides.height)});
}

// --mission-inputs: one recorded flight per mission, fed field by field
// after a frontend deployment (docs/EARNED-CAMPAIGN.md).
struct MissionInput {
    std::vector<unsigned> pads;                      // one entry per field
    std::vector<std::pair<std::size_t,std::string>> snaps;  // after N fields
    std::size_t next=0;std::size_t next_snap=0;unsigned last=0;bool active=false;
    // `start flight`: the recording begins with the first flight field (a
    // direct --replay without --briefing); otherwise its first field is the
    // deploying Cross press at the briefing.
    bool from_flight=false;
    fs::path source;
    static std::optional<MissionInput> open(const std::optional<fs::path>& dir,const std::string& kind,int number) {
        if(!dir || (kind!="story" && kind!="bonus"))return std::nullopt;
        char name[32];std::snprintf(name,sizeof name,"%s-%02d.pad",kind.c_str(),number);
        const auto path=*dir/name;
        std::error_code ec;if(!fs::exists(path,ec))return std::nullopt;
        std::ifstream in(path);if(!in)throw std::runtime_error("Cannot read mission input "+path.u8string());
        MissionInput m;m.source=path;
        for(std::string line;std::getline(in,line);) {
            line=line.substr(0,line.find('#'));
            std::istringstream row(line);std::string op,extra;if(!(row>>op))continue;
            if(op=="run") {
                int count=0;unsigned pad=0;
                if(!(row>>count>>std::hex>>pad) || row>>extra || count<1 || count>1000000 || pad>0x3fff)
                    throw std::runtime_error("Invalid mission input line in "+path.u8string()+": "+line);
                m.pads.insert(m.pads.end(),std::size_t(count),pad);
            } else if(op=="snap") {
                std::string snap;if(!(row>>snap) || row>>extra)throw std::runtime_error("Invalid snapshot in "+path.u8string());
                m.snaps.emplace_back(m.pads.size(),snap);
            } else if(op=="start") {
                std::string where;if(!(row>>where) || row>>extra || (where!="flight" && where!="briefing"))throw std::runtime_error("Use 'start flight' or 'start briefing' in "+path.u8string());
                m.from_flight=where=="flight";
            } else if(op=="blend")continue;
            else throw std::runtime_error("Unknown mission input command "+op+" in "+path.u8string());
        }
        if(m.pads.empty() || (!m.from_flight && !(m.pads.front()&1)))throw std::runtime_error("Mission input must start with a Cross (deploy) field: "+path.u8string());
        return m;
    }
};

void launch_route(const LaunchOptions& options,const fs::path& config,const woj::campaign::Profile& profile,
                  const std::string& kind,int number,const std::string& page,bool movie_skipped=false) {
    options.camera.pass_to_next_route(movie_skipped);
    const auto executable=native_executable();
    const auto play=native_launcher(executable);
#ifdef _WIN32
    woj::platform::environment("WOJ_NATIVE_BINARY",executable.u8string().c_str());
#else
    setenv("WOJ_NATIVE_BINARY",executable.c_str(),1);
#endif
    std::vector<std::string> words={"python3",play.u8string(),"--campaign-state",woj::campaign::encode(profile)};
    if(kind=="story" && number==31) {words.insert(words.end(),{"--menu-page","credits"});}
    else if(kind=="menu")words.insert(words.end(),{"--menu-page",page});
    else {
        words.insert(words.end(),{kind=="movie"?"--movie":kind=="attract"?"--attract":kind=="bonus"?"--bonus":"--mission",std::to_string(number)});
        if(kind!="movie" && kind!="attract")words.push_back("--briefing");
        words.insert(words.end(),{"--return-menu",page.empty()?"root":page});
    }
    forward_launch_options(options,config,executable,words);
    std::vector<char*> args;for(auto& word:words)args.push_back(word.data());args.push_back(nullptr);
    std::cerr.flush();std::cout.flush();SDL_SetRelativeMouseMode(SDL_FALSE);
#ifdef _WIN32
    woj::platform::launch(words);
#else
    execvp("python3",args.data());
#endif
    throw std::runtime_error(std::string("Cannot open menu selection: ")+std::strerror(errno));
}

// Live play passes `controls`: Esc is then the first game's Pause and Back,
// and only closing the window (or the Quit and Back panel actions) ends the
// game. Replays keep Esc as an immediate stop.
bool pump(display::Window& window,const Renderer* renderer,woj::controls::Controls* controls=nullptr,MainMenu* menu=nullptr) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type==SDL_QUIT || (!controls && e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE)) return false;
        if (controls) controls->handle(e);
        if(menu && controls && renderer && menu->control_event(e,*controls,*renderer))continue;
        if(menu)menu->text_input(e);
        window.handle(e);
        if(renderer && e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED) {
            const auto l=renderer->layout_for(false);
            std::cerr<<"[display] gameplay: scene "<<l.scene.w<<"x"<<l.scene.h<<", 4:3 frame "<<l.frame.w<<"x"<<l.frame.h
                     <<", Hor+ "<<l.extend<<'\n';
        }
    }
    return true;
}
// Presentation state that follows the current drawable: the dust field, the
// Hor+ side-area effects and, with GameplayView = auto, the gameplay view.
// All are 1 (original) at 4:3 and during movies.
void sync_presentation(Session& s,const Renderer& renderer) {
    const double extend=renderer.layout_for(s.scenario.cinematic).extend;
    s.panel.space_dust.set_horizontal_extent(extend);
    s.set_presentation_extent(extend);
}
void mission_activity(const Session& s,const std::string& mode,unsigned pad) {
    static constexpr const char* screens[]={"briefing","flight","tutorial","pause","result"};
    std::ostringstream text;
    text<<mode<<" mission="<<s.mission_title()<<" screen="<<screens[static_cast<size_t>(s.panel.screen)]
        <<" field="<<s.fields<<" mission_clock="<<s.scenario.source_clock()
        <<" vehicle="<<std::array<const char*,5>{"havoc","venom","rhino","raptor","corsair"}.at(size_t(s.flight.inventory.vehicle))
        <<" position="<<s.flight.position.x<<','<<s.flight.position.y<<','<<s.flight.position.z
        <<" pad=0x"<<std::hex<<pad;
    crash_activity(text.str());
}
void replay(const fs::path& path,const fs::path& captures,Session& s,Renderer& renderer,display::Window& window,const display::Settings& settings,MissionAudio& audio) {
    woj::frontend::Blur feedback;
    FrameInterpolation blend;
    auto last_screen=s.panel.screen;int last_view=s.flight.view_mode;
    auto draw=[&](double alpha=1.) {
        if(last_screen!=s.panel.screen || last_view!=s.flight.view_mode){feedback.reset();last_screen=s.panel.screen;last_view=s.flight.view_mode;}
        const auto radio=s.panel.radio;if(!settings.comms_text)s.panel.radio.clear();
        crash_operation("replay rendering");
        renderer.set_blur_intensity(settings.blur_intensity);
        blend.draw(s,renderer,settings.blur_mode,alpha);s.panel.radio=radio;
        const auto rect=renderer.layout_for(s.scenario.cinematic).output;
        feedback.composite(rect.x,rect.y,rect.w,rect.h,s.fields,settings.blur_mode==display::BlurMode::original && s.panel.screen==Screen::flight && !s.scenario.cinematic,s.panel.camera_shake.blur_shock);
        audio.draw_subtitles(window.get());
    };
    // `blend NAME ALPHA` draws the frame between the last two fields that
    // [Graphics] FrameRate would show (docs/FRAME-RATE.md). Capturing never
    // changes the simulation: the drawn values are restored afterwards.
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open native input sequence");
    std::string line;
    while (std::getline(in,line)) {
        crash_operation("replay command");
        line=line.substr(0,line.find('#'));
        std::istringstream row(line);
        std::string op,extra; if (!(row>>op)) continue;
        if (op=="run") {
            int count=0;unsigned pad=0;
            if (!(row>>count>>std::hex>>pad) || row>>extra || count<1 || count>1000000 || pad>0x7fff)
                throw std::runtime_error("Invalid digital pad sequence");
            for (int i=0;i<count;++i) {
                if(i%25==0)mission_activity(s,"replay",pad);
                if (!(i%50) && !pump(window,&renderer)) return;
                sync_presentation(s,renderer);
                blend.before_field(s,settings.blur_mode==display::BlurMode::remastered);
                crash_operation("replay simulation");
                s.field(pad & 16383,pad & 16384);
                if(settings.blur_mode==display::BlurMode::original && !s.scenario.cinematic)draw();
            }
        } else if (op=="blend") {
            std::string name;double alpha=-1;
            if (!(row>>name>>alpha) || row>>extra || alpha<0 || alpha>1 ||
                name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=std::string::npos ||
                captures.empty()) throw std::runtime_error("Invalid blend snapshot: use 'blend NAME ALPHA' with ALPHA 0..1");
            draw(alpha);
            renderer.capture(captures/(name+".ppm"));
            const auto& st=blend.stats();
            std::cout<<name<<" alpha "<<alpha<<(st.blended?" blended":" unblended")<<" actors "<<st.actors
                     <<" snapped "<<st.snapped<<" effects "<<st.effects<<" pieces "<<st.pieces<<" shots "<<st.shots<<' ';
            s.report(std::cout);
        } else if (op=="snap") {
            std::string name;
            if (!(row>>name) || row>>extra || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=std::string::npos ||
                captures.empty()) throw std::runtime_error("Invalid snapshot destination");
            draw();
            renderer.capture(captures/(name+".ppm"));
            std::cout<<name<<" ";s.report(std::cout);
            if(!s.scenario.civilians.slots.empty()) {
                // Diagnostics: traffic near the craft and spawns/retirements in plain view.
                const auto& c=s.scenario.civilianStats();
                int active=0,near=0;
                for(const auto& slot:s.scenario.civilians.slots)if(slot.road.active) {
                    ++active;
                    const double dx=slot.road.position[0]-s.flight.position.x,dz=slot.road.position[2]-s.flight.position.z;
                    if(dx*dx+dz*dz<100000.0*100000.0)++near;
                }
                std::cerr<<"[civilians] "<<name<<" field "<<s.fields<<" active "<<active<<" within 100000 "<<near
                         <<" spawned "<<c.spawned<<" in sight "<<c.spawned_in_sight<<" retired "<<c.retired<<" in sight "<<c.retired_in_sight<<'\n';
            }
            if(renderer.layout().extend>1)
                std::cerr<<"[wide] "<<name<<" field "<<s.fields<<" spawned "<<s.panel.wide_spawned<<" side-area effects "<<s.panel.wide_effects.size()
                         <<" fragments "<<s.panel.wide_fragments.size()<<" lights "<<s.panel.wide_lights.size()
                         <<" | original effects "<<s.panel.effects.size()<<" fragments "<<s.panel.fragments.size()<<'\n';
        } else throw std::runtime_error("Unknown input command " + op);
    }
    // A pad that ends while a mission success is pending finishes the original
    // success tail (docs/native-mission-scenario.md#success-tail--1-december-2026) with no input,
    // so recordings made when success ended the flight at once still conclude.
    if(s.scenario.result==MissionResult::flying && s.scenario.success_request_clock>=0) {
        const int from=s.fields;
        for(int i=0;i<3000 && s.scenario.result==MissionResult::flying;++i) {
            if(!(i%50) && !pump(window,&renderer)) return;
            sync_presentation(s,renderer);
            blend.before_field(s,settings.blur_mode==display::BlurMode::remastered);
            s.field(0u,false);
        }
        std::cerr<<"[replay] success tail ran with no input for "<<s.fields-from<<" fields\n";
    }
    s.report(std::cout);
}
void bind_menu_settings(MainMenu::Host& menu_host,LaunchOptions& options,LaunchControls& control_config,
                        display::Settings& settings,display::Window& window,Monitor& monitor,Renderer& renderer,
                        woj::controls::Controls& controls,MissionAudio& audio,std::string& graphics_ini,bool& graphics_pacing_changed) {
    menu_host.controls_begin=[&] {
        if(control_config.config.empty())throw std::runtime_error("Controls needs a configuration file.");
        return display::read_text(control_config.config);
    };
    menu_host.controls_save=[&](const ControlEditor& editor) {
        const auto changes=editor.changes();
        if(changes.empty())return;
        const auto updated=display::apply_changes(editor.opened,changes);
        const auto parsed=woj::controls::parse(updated);
        if(!(parsed.settings==editor.draft))throw std::runtime_error("Bindings could not be saved. Review the controls.");
        display::save_text(control_config.config,editor.opened,updated);
        control_config.settings=parsed.settings;
    };
    menu_host.graphics_begin=[&] {
        if(control_config.config.empty())throw std::runtime_error("Graphics Setup needs a configuration file.");
        graphics_ini=display::read_text(control_config.config);
        auto parsed=display::parse(graphics_ini);
        if(!parsed.supported)throw std::runtime_error("Unsupported configuration version.");
        display::apply(parsed.settings,options.overrides);
        parsed.settings.fullscreen=window.state().fullscreen;
        parsed.settings.monitor=window.state().monitor;
        return parsed.settings;
    };
    menu_host.graphics_validate=[&](const GraphicsMenu& g) {
        const auto& a=g.initial;const auto& b=g.candidate;
        const auto changes=g.changes();
        if(changes.empty())return;
        const auto locks=display::changes_for(options.overrides);
        for(const auto& edit:changes)for(const auto& locked:locks) {
            if(edit.section==locked.section && edit.key==locked.key)
                throw std::runtime_error(edit.key+" is set by a launch option.");
        }
        const auto caps=query_caps();
        if(a.shadows!=b.shadows && b.shadows && caps.stencil_bits<2)throw std::runtime_error("Projected shadows require two stencil bits.");
        if(!a.crt && b.crt && !caps.post_processing)throw std::runtime_error("CRT requires OpenGL 3.0.");
        if(!a.crt && b.crt)monitor.prepare_resources();
        if(((!a.hd_menu_fonts && b.hd_menu_fonts) || (!a.hd_hud_fonts && b.hd_hud_fonts)) && !renderer.has_font_pack())
            throw std::runtime_error("HD fonts unavailable. Run ./play to prepare the font cache.");
        if(a.view_depth!=b.view_depth && b.view_depth==display::ViewDepth::furthest && !caps.atmosphere_shaders)
            throw std::runtime_error("Furthest needs the atmospheric shader.");
        if(a.haze!=b.haze && b.haze==display::Haze::atmospheric && !caps.atmosphere_shaders)
            throw std::runtime_error(caps.scene_shaders?"Atmospheric haze needs 512 native fragment instructions.":"Atmospheric haze needs scene shaders.");
        if(a.filtering!=b.filtering && sampling_for(b.filtering).anisotropy>caps.max_anisotropy)
            throw std::runtime_error("This anisotropy level is unavailable.");
        if(a.antialiasing!=b.antialiasing || (a.bloom!=b.bloom && b.bloom)) {
            const auto requested=a.antialiasing!=b.antialiasing?b.antialiasing:display::AntiAliasing::off;
            // The legacy path allocates MSAA in the next route's window.
            const bool window_msaa=!caps.framebuffers && (requested==display::AntiAliasing::msaa2 || requested==display::AntiAliasing::msaa4);
            const auto target_aa=window_msaa?display::AntiAliasing::off:requested;
            SceneTarget probe(target_aa,caps,a.bloom!=b.bloom && b.bloom);
            if(probe.effective()!=target_aa || (a.bloom!=b.bloom && b.bloom && !probe.bloom()))
                throw std::runtime_error(probe.notes().empty()?"Unsupported graphics setting.":probe.notes().back());
        }
    };
    menu_host.preview_resolution=[&](const display::Settings& s){window.preview_resolution(s);};
    menu_host.finish_preview=[&](bool keep){window.finish_preview(keep);};
    menu_host.graphics_save=[&](const GraphicsMenu& g) {
        const auto changes=g.changes();
        if(changes.empty())return;
        const auto updated=display::apply_changes(graphics_ini,changes);
        auto next_settings=display::parse(updated).settings;
        display::apply(next_settings,options.overrides);
        const bool sync_changed=next_settings.vsync!=settings.vsync;
        try {
            if(sync_changed)set_vsync(next_settings.vsync);
            if(sync_changed && SDL_GL_GetSwapInterval()!=int(next_settings.vsync))
                throw std::runtime_error("The requested V-Sync interval is unavailable.");
            display::save_text(control_config.config,graphics_ini,updated);
        } catch(...) {
            if(sync_changed)set_vsync(settings.vsync);
            throw;
        }
        graphics_pacing_changed|=sync_changed;
        settings=next_settings;
        configure_subtitles(settings);
        settle_presentation(settings,true);
        monitor.set_enabled(settings.crt);
        renderer.set_menu_fonts(settings.hd_menu_fonts);
        std::cerr<<"[graphics] Graphics Setup saved "<<changes.size()<<" settings; view depth "
                 <<display::view_depth_to_string(settings)<<'\n';
    };
    menu_host.setting=[&](const std::string& section,const std::string& key,const std::string& value) {
        if(control_config.config.empty())throw std::runtime_error("Settings need a configuration file");
        const auto old=display::read_text(control_config.config);
        const auto updated=display::apply_changes(old,{{section,key,value}});
        const auto parsed=display::parse(updated);
        if(!parsed.supported)throw std::runtime_error("Unsupported configuration version.");
        if(section=="Subtitles") {
            // A reading preference never switches audio editions or rebuilds the mixer.
            display::save_text(control_config.config,old,updated);
            settings.subtitles=parsed.settings.subtitles;
            settings.subtitle_size=parsed.settings.subtitle_size;
            settings.subtitle_background=parsed.settings.subtitle_background;
            settings.subtitle_speakers=parsed.settings.subtitle_speakers;
            configure_subtitles(settings);
            return;
        }
        const bool remastered=parsed.settings.remastered_sound;
        audio.select_remaster(remastered);
        try {display::save_text(control_config.config,old,updated);}
        catch(...) {audio.select_remaster(settings.remastered_sound);throw;}
        settings=parsed.settings;display::apply(settings,options.overrides);settle_presentation(settings,true);
        configure_subtitles(settings);
        control_config.settings=woj::controls::parse(updated).settings;controls.menu_settings(control_config.settings);
        audio.levels(settings.music_volume,settings.sfx_volume,settings.speech_volume,settings.sound_mode);
    };
    menu_host.screen_position=[&](int x,int y) {
        if(control_config.config.empty())throw std::runtime_error("Settings need a configuration file");
        const auto old=display::read_text(control_config.config);
        const auto updated=display::apply_changes(old,{{"Display","ScreenOffsetX",std::to_string(x)},
                                                     {"Display","ScreenOffsetY",std::to_string(y)}});
        display::save_text(control_config.config,old,updated);
        settings=display::parse(updated).settings;display::apply(settings,options.overrides);settle_presentation(settings,true);
        configure_subtitles(settings);
    };
}
void frontend_movie(int number,const std::string& page,LaunchOptions& options,display::Settings& settings,
                    display::Window& window,Monitor& monitor,woj::controls::Controls& controls,MissionAudio& audio,
                    MainMenu& menu,int& menu_music) {
    const auto launcher=native_launcher(native_executable());
    const bool boot=page.rfind("boot:",0)==0;
    // Play successive startup logos and the intro on the same piece of glass.
    for(;;) {
        const auto directory=prepare_menu_video(launcher,number);
        audio.release_device();
        int result;
        try {result=play_menu_video(directory,window,monitor,controls,settings);}
        catch(...) {audio.open_device();throw;}
        audio.open_device();
        controls.rearm();
        if(result==3) {
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
            return;
        }
        if(result==2)options.camera.movie_skipped();
        if(!boot || number==0 || result==2)break;
        number=number==12?0:number+1;
    }
    menu_music=-999;
    menu.open(boot?"title":page);
}
struct WindowClosed {};

class LoadDisplay {
public:
    LoadDisplay(display::Window& window,woj::controls::Controls& controls,const display::Settings& settings,Monitor& monitor,const fs::path& menu,bool pal_loading)
        : window_(window),controls_(controls),settings_(settings),monitor_(monitor),menu_(menu),hd_emblem_(!pal_loading) {}
    void suppress(bool value) { suppressed_=value; }
    void show(int picture,bool orbital=false) {
        if(suppressed_)return;
        art_=std::make_unique<LoadingArt>(menu_,picture,orbital,hd_emblem_ && settings_.hd_menu_fonts);
        stage_=-1;
        std::cerr<<"[loading] picture "<<picture<<'\n';
        service(0);
    }
    void service(int stage) {
        if(!art_)return;
        const auto now=SDL_GetTicks64();
        if(stage==stage_ && now<next_)return;
        if(!pump(window_,nullptr,&controls_))throw WindowClosed{};
        controls_.field(woj::controls::Context::menu,SDL_GetWindowFlags(window_.get())&SDL_WINDOW_INPUT_FOCUS);
        if(stage!=stage_)std::cerr<<"[loading] stage "<<stage<<"/14\n";
        int w,h;
        SDL_GL_GetDrawableSize(window_.get(),&w,&h);
        monitor_.begin(GP_CRT_LOADING,w,h);
        art_->draw(window_.get(),stage/14.f,settings_.screen_x,settings_.screen_y);
        if(monitor_.active())monitor_.compose();
        SDL_GL_SwapWindow(window_.get());
        stage_=stage;next_=now+16;
    }
    void catalogue(const fs::path& menu) {menu_=menu;}
    void finish() {art_.reset();controls_.rearm();}
private:
    display::Window& window_;
    woj::controls::Controls& controls_;
    const display::Settings& settings_;
    Monitor& monitor_;
    fs::path menu_;
    std::unique_ptr<LoadingArt> art_;
    int stage_=-1;
    bool suppressed_=false;
    bool hd_emblem_;
    Uint64 next_=0;
};

int loading_picture(const std::string& kind,int number,int briefing_model) {
    // The Rhino is the featured player vehicle in Story 7. Event 22 trades
    // the Venom seen in its briefing for the Rhino used against the droids.
    if(kind=="story" && number==7)return 12;
    switch(briefing_model) {
    case 782:return 12; // Rhino
    case 953:return 13; // Corsair
    case 278:return 14; // Havoc
    case 651:return 15; // Raptor
    case 409:return 16; // Venom
    default:throw std::runtime_error("Unknown PAL player preview "+std::to_string(briefing_model));
    }
}

fs::path preflight(const std::string& mode,LaunchOptions& options,LaunchControls& config,
                   display::Settings& settings,display::Window& window,Monitor& monitor,
                   woj::controls::Controls& controls,VirtualController* pad,std::ostream* trace,
                   woj::campaign::Profile& campaign,LoadDisplay& loading,std::uint64_t& ticks) {
    const fs::path launcher=native_launcher(native_executable());
    const bool boot=mode=="prepare-menu" && options.menu_page=="boot";
    loading.suppress(boot);
    loading.show(7);
    options.menu_assets=prepare_selection(launcher,options.menu_assets,"catalogue","story",1,[&](int stage){loading.service(stage);});
    const auto& catalogue=options.menu_assets;
    loading.catalogue(catalogue);
    WorldData empty;
    MissionAudio audio;
    audio.select_remaster(settings.remastered_sound);
    audio.levels(settings.music_volume,settings.sfx_volume,settings.speech_volume,settings.sound_mode);
    Renderer renderer(window.get(),empty,catalogue/"hud.bin",0,false,true);
    presentation::current().fonts=font_problem(renderer,catalogue/"hud.bin");
    presentation::current().menu_art=presentation::menu_art_problem(catalogue);
    settle_presentation(settings,false);
    monitor.set_enabled(settings.crt);
    renderer.set_menu_fonts(settings.hd_menu_fonts);
    renderer.set_presentation({settings.aspect==display::AspectRatio::automatic,settings.hud_lines==display::HudLines::scaled,
        settings.cockpit==display::Cockpit::completed,settings.fov_degrees,settings.full_detail,settings.hd_instruments,settings.phosphor_intensity});
    renderer.use_monitor(monitor);
    MainMenu::Host host;
    std::string graphics_ini;
    bool pacing_changed=false;
    bind_menu_settings(host,options,config,settings,window,monitor,renderer,controls,audio,graphics_ini,pacing_changed);
    std::unique_ptr<MainMenu> menu;
    auto colon=options.save_route.find(':');
    std::string kind=options.save_route.substr(0,colon);
    int number=std::stoi(options.save_route.substr(colon+1));
    int music=-999;
    unsigned revision=0;
    fs::path world,voice;
    auto deploy=[&] {
        audio.menu_stop();
        loading.show(7);
        const int picture=loading_picture(kind,number,menu->craft(kind,number));
        bool ready=false;
        std::cerr<<"[loading] world "<<kind<<" "<<number<<'\n';
        world=prepare_selection(launcher,catalogue,"world",kind,number,[&](int stage) {
            if(stage>=0 && !ready) {
                loading.show(options.pal_loading?5:picture,picture==13);
                ready=true;
            }
            loading.service(std::max(0,stage));
        });
        options.save_route=kind+":"+std::to_string(number);
    };
    auto brief=[&](const std::string& category,int index) {
        loading.show(7);
        audio.menu_stop();
        std::cerr<<"[loading] briefing "<<category<<" "<<index<<'\n';
        const auto file=prepare_selection(launcher,catalogue,"briefing",category,index,[&](int stage){loading.service(stage);});
        const auto name=category+"-"+std::to_string(index)+".txt";
        auto text=display::read_text(catalogue/"briefings"/name);
        voice=file.extension()==".pcm"?file:fs::path{};
        if(s1_enabled())audio.subtitle_story(category=="story"?index:0);
        menu->begin(text,category,index);kind=category;number=index;
        music=-999;
        loading.finish();
    };
    host.sound=[&](const std::string& name){audio.play("menu-"+name,1);};
    host.launch=[&](const std::string& route,int index,const std::string& page) {
        controls.rumble(0,0);
        if(route=="deploy") {deploy();return;}
        if(route=="menu") {menu->open(page);return;}
        if((route=="story" && index<=30) || route=="bonus") {
            brief(route,index);
            options.return_menu=page.empty()?"root":page;
            return;
        }
        if(route=="movie" && (index==0 || index>=9)) {
            frontend_movie(index,page,options,settings,window,monitor,controls,audio,*menu,music);
            return;
        }
        launch_route(options,config.config,campaign,route,index,page);
    };
    menu=std::make_unique<MainMenu>(catalogue,campaign,settings,config.settings,host);
    loading.suppress(false);
    if(mode=="prepare-direct") {deploy();return world;}
    audio.menu_sounds(catalogue/"audio");
    if(mode=="prepare-menu")menu->open(options.menu_page);
    else brief(kind,number);
    options.menu_page.clear();
    auto next=std::chrono::steady_clock::now();
    Panel panel;
    while(world.empty()) {
        if(ticks%25==0)crash_activity("frontend page="+menu->state()+" route="+kind+"-"+std::to_string(number)+" field="+std::to_string(ticks));
        crash_operation("frontend");
        if(!pump(window,&renderer,&controls,menu.get()))throw WindowClosed{};
        if(pad)pad->field(ticks);
        const auto nav=controls.navigation();
        const auto in=controls.field(woj::controls::Context::menu,SDL_GetWindowFlags(window.get())&SDL_WINDOW_INPUT_FOCUS);
        if(music!=menu->music() || revision!=menu->music_revision()) {
            music=menu->music();revision=menu->music_revision();
            if(music>=-1)audio.menu_track(catalogue/"audio"/("music-"+std::to_string(music)+".pcm"),music==-1 || music==8);
            else if(music==-2)audio.briefing_voice(voice);
            else audio.menu_stop();
        }
        if(menu->field(in,nav,controls,renderer))throw WindowClosed{};
        if(!world.empty())break;
        audio.field(-1);
        panel.frontend=menu->view(controls);panel.elapsed_fields=ticks;
        renderer.set_screen_offset(settings.screen_x,settings.screen_y);
        const SDL_Point cursor{in.pointer_x,in.pointer_y};
        if(menu->state()=="boot") {
            glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        } else {
            renderer.menu_frame(panel,in.pointer?&cursor:nullptr);
            if(!monitor.active() && in.pointer)renderer.pointer(cursor.x,cursor.y);
        }
        audio.draw_subtitles(window.get());
        SDL_GL_SwapWindow(window.get());
        if(trace) {
            const auto& t=controls.trace();
            *trace<<"0,menu,"<<(controls.last_device()==woj::controls::Device::controller?"controller":"keyboard-mouse")
                  <<','<<t.keys<<','<<t.pad<<','<<t.mouse_dx<<','<<t.mouse_dy<<','<<t.wheel
                  <<",0,0,0,0,0,0,0,0,0,0,0,"<<int(in.pointer)<<",-1,"<<int(in.click)
                  <<",menu,"<<menu->state()<<",0,0,0,0,"<<ticks<<",0,0,0,menu\n"<<std::flush;
        }
        ++ticks;
        next=std::max(next+std::chrono::milliseconds(20),std::chrono::steady_clock::now());
        std::this_thread::sleep_until(next);
    }
    return world;
}

int run_flight(LaunchOptions&,std::vector<std::string>&,const std::string&);

int run(int argc,char** argv) {
    LaunchOptions options;
    auto args=parse_options(argc,argv,options);
    // WOJ_FRAME_PARTS and WOJ_SKIP_PARTS apply to live play and replays alike.
    frame_parts::configure();
    const auto arg=[&](std::size_t i){return i<args.size()?args[i]:std::string();};
    if(arg(0)=="--inspect-save" && args.size()==2) {
        const auto save=woj::debug::read_save(fs::u8path(args[1]));
        std::cout<<(save.next_mission()==31?"menu credits":"story "+std::to_string(save.next_mission()))<<'\n';return 0;
    }
    if(arg(0)=="--validate-save-assets" && args.size()==3) {
        const auto save=woj::debug::read_save(fs::u8path(args[1]));
        if(save.next_mission()==31)return 0; // Credits is a frontend page, not a mission asset set.
        const auto files=load_mission_files(fs::u8path(args[2]));
        const auto& expected=woj::debug::mission_choices().at(std::size_t(save.next_mission()-1));
        auto lower=[](std::string t) {for(char& c:t)if(c>='A' && c<='Z')c+=32;return t;};
        if(lower(files.title).rfind(lower(expected.title),0)!=0)throw std::runtime_error("Wrong mission assets for campaign save");
        load_world(fs::u8path(args[2])/"world.bin");
        return 0;
    }
    if(arg(0)=="--check-config" && args.size()<=2) {
        if(args.size()==2)options.config=fs::u8path(args[1]),options.no_config=false;
        return check_config(options);
    }
    if(arg(0)=="--display-modes" && args.size()==1) return list_modes(options);
    if(arg(0)=="--set-display" && args.size()==1) return set_display(options);
    if(args.size()==4 && arg(0)=="--video") {
        LaunchControls controls;
        auto settings=launch_settings(options,&controls,"movie cache="+fs::u8path(args[1]).filename().u8string());
        // The movie window has no lettering to check; the monitor checks its OpenGL.
        presentation::current().monitor=presentation::monitor_problem();
        presentation::current().menu_art=presentation::menu_art_problem(options.menu_assets);
        settle_presentation(settings,true);
        crash_activity("movie startup cache="+fs::u8path(args[1]).filename().u8string());
        crash_operation("movie");
        const int result=run_video(fs::u8path(args[1]),fs::u8path(args[2]),fs::u8path(args[3]),settings,controls.settings,options.camera);
        if(result!=3 && !options.return_menu.empty()) {
            auto profile=options.campaign_state.empty()?woj::campaign::Profile{}:woj::campaign::decode(options.campaign_state);
            if(options.return_menu.rfind("boot:",0)==0 && result!=2) {
                const int next=std::stoi(options.return_menu.substr(5));
                launch_route(options,controls.config,profile,"movie",next,next==11?"boot:12":next==12?"boot:0":"title");
            } else launch_route(options,controls.config,profile,"menu",0,options.return_menu.rfind("boot:",0)==0?"title":options.return_menu,result==2);
        }
        return 0;
    }
    if (args.size()==2 && arg(0)=="--check-placed") {
        const auto source=load_mission_files(fs::u8path(args[1]));
        const Scenario s(source.script,source.objectives,source.profiles);
        for(const auto& a:s.actors) if(a.actor_class==6) {
            std::cout<<a.id<<' '<<a.model<<' '<<a.max_hull<<' '<<a.hull<<' '
                <<int(a.collision_half.x)<<' '<<int(a.collision_half.y)<<' '<<int(a.collision_half.z)
                <<' '<<a.collision_class<<'\n';
        }
        return 0;
    }
    if (args.size()==2 && arg(0)=="--check-scenario") {
        auto source=load_mission_files(fs::u8path(args[1]));
        Scenario scenario(source.script,source.objectives,source.profiles);
        const auto at=scenario.actors.at(scenario.player_id).position;
        for (int f=0;f<100;++f) scenario.tick(.02,at);
        std::cout<<source.title<<" player "<<scenario.player_id<<" fired "<<scenario.fired.size()<<"\n";
        return 0;
    }
    if (args.size()==2 && arg(0)=="--check-world") {
        const auto world=load_world(fs::u8path(args[1]));
        std::size_t triangles=0;
        for (const auto& region:world.regions) triangles+=region.geometry.vertices.size()/3;
        // Disc materials only; bundled cockpit completion textures are counted separately.
        const auto disc_textures=std::count_if(world.textures.begin(),world.textures.end(),
                                               [](const auto& t){return t.first<cockpit_texture_base;});
        std::cout<<world.regions.size()<<' '<<world.spawn_region<<' '<<triangles
                 <<' '<<world.models.size()<<' '<<disc_textures<<' '<<world.sky.stars.size()<<'\n';
        return 0;
    }
    if (args.size()==2 && arg(0)=="--check-script") {
        std::ifstream input(fs::u8path(args[1]),std::ios::binary);
        if (!input) throw std::runtime_error("Cannot read PAL mission script");
        MissionBytes bytes{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
        const auto program=decode_program(bytes);
        std::size_t actions=0;
        for (const auto& event:program.events) actions+=event.actions.size();
        std::cout<<program.objects.size()<<' '<<program.messages.size()<<' '
                 <<program.events.size()<<' '<<actions<<'\n';
        return 0;
    }
    if (args.size()!=4) throw std::runtime_error("Use ./play --native [--first-mission | --replay INPUT]");
    return run_flight(options,args,{});
}

// The campaign dispatcher above is never entered by gped-player.
int run_flight(LaunchOptions& options,std::vector<std::string>& args,const std::string& custom_world) {
    const bool custom=!custom_world.empty();
    fs::path assets=fs::u8path(args[0]);
    std::optional<woj::debug::SavedGame> loaded_save;
    LaunchControls control_config;
    auto settings=launch_settings(options,&control_config,args[1]+" assets="+assets.filename().u8string());
    crash_activity("launch mode="+args[1]+" route="+options.save_route+" assets="+assets.filename().u8string());
    if(!custom && options.load_save) {
        if(!args[2].empty())throw std::runtime_error("Load game cannot be combined with a verification replay");
        loaded_save=woj::debug::read_save(*options.load_save);
    }
    crash_operation("SDL initialization");
    SDLGuard sdl;
    // The unenhanced path uses OpenGL 1.4. A compatibility context may expose
    // newer features, which the individual enhancements probe independently.
    request_opengl_context();
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    request_colour_depth();
    // Panels draw their own pointer, including the initial menu preflight.
    SDL_ShowCursor(SDL_DISABLE);
    crash_activity("creating mission window mode="+args[1]+" route="+options.save_route);
    display::Window window("G-Police: Weapons of Justice — Recommissioned",settings);
    for(const auto& note:window.notes())std::cerr<<"[display] "<<note<<'\n';
    crash_activity("creating mission OpenGL context mode="+args[1]);
    crash_operation("OpenGL context creation");
    auto ctx=create_opengl_context(window.get());
    std::unique_ptr<void,decltype(&SDL_GL_DeleteContext)> context(ctx,SDL_GL_DeleteContext);
    // Old drivers without framebuffer objects can multisample the window.
    // Probe first so modern drivers keep their existing scene-only FBO route.
    if(!query_caps().framebuffers && (settings.antialiasing==display::AntiAliasing::msaa2 || settings.antialiasing==display::AntiAliasing::msaa4)) {
        const int samples=settings.antialiasing==display::AntiAliasing::msaa2?2:4;
        context.reset();SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,1);SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,samples);
        try {window=display::Window("G-Police: Weapons of Justice — Recommissioned",settings);}
        catch(const std::exception& e){std::cerr<<"[graphics] Window MSAA unavailable: "<<e.what()<<"; using AA off\n";}
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,0);SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,0);
        context.reset(create_opengl_context(window.get()));
    }
    set_vsync(settings.vsync);
    prepare_colour_output();
    // Cover the desktop while startup assets are prepared.
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);SDL_GL_SwapWindow(window.get());
    std::cerr<<"[display] opened: "<<window.state().text()<<'\n';
    // The first game's mouse, keyboard and controller handling (docs/CONTROLS.md).
    {
        std::error_code ec;
        if(!control_config.controller_db.empty() && fs::exists(control_config.controller_db,ec)) {
            const int added=SDL_GameControllerAddMappingsFromFile(control_config.controller_db.u8string().c_str());
            std::cerr<<"[controls] "<<control_config.controller_db.u8string()<<": "
                     <<(added<0?std::string("cannot read: ")+SDL_GetError():std::to_string(added)+" controller mappings")<<'\n';
        }
    }
    std::unique_ptr<VirtualController> virtual_pad;
    if(options.virtual_controller) {
        virtual_pad=std::make_unique<VirtualController>(*options.virtual_controller,options.virtual_raw);
        std::cerr<<"[controls] virtual controller script: "<<options.virtual_controller->string()<<'\n';
    }
    woj::controls::Controls controls(control_config.settings,window.get());
    for(const auto& note:controls.take_notes())std::cerr<<"[controls] "<<note<<'\n';
    std::cerr<<"[controls] "<<controls.connected()<<'\n';
    std::unique_ptr<std::ofstream> controls_log;
    if(options.controls_log) {
        controls_log=std::make_unique<std::ofstream>(*options.controls_log);
        if(!*controls_log)throw std::runtime_error("Cannot write the controls log "+options.controls_log->u8string());
        *controls_log<<"field,screen,device,actions,pad,mouse_dx,mouse_dy,wheel,stick_yaw,stick_pitch,look_yaw,look_pitch,captured,yaw_degrees,pitch_degrees,speed,cannon,secondary_slot,secondary_amount,pointer,hover,click,vehicle,debug,journal,x,y,z,tick,mission_clock,elapsed_fields,objectives,entry\n";
        std::cerr<<"[controls] controls log: "<<options.controls_log->u8string()<<'\n';
    }
    woj::campaign::Profile campaign=options.campaign_state.empty()?woj::campaign::Profile{}:woj::campaign::decode(options.campaign_state);
    if(loaded_save)campaign=loaded_save->effective_profile();
    if(options.campaign_state.empty() && !loaded_save)campaign.difficulty=options.difficulty;
    {
        auto& files=presentation::current();
        files.opengl=query_caps().post_processing?"":"Recommissioned needs OpenGL 3.0";
        files.monitor=presentation::monitor_problem();
        files.menu_art=presentation::menu_art_problem(options.menu_assets);
        settle_presentation(settings,true);
    }
    Monitor monitor(options.camera,settings.crt);
    const bool deferred=args[1].rfind("prepare-",0)==0;
    const bool from_review=deferred && args[1]!="prepare-direct";
    std::uint64_t frontend_ticks=0;
    LoadDisplay loading(window,controls,settings,monitor,options.menu_assets,options.pal_loading);
    if(deferred) {
        crash_activity("preflight mode="+args[1]+" route="+options.save_route);
        assets=preflight(args[1],options,control_config,settings,window,monitor,controls,virtual_pad.get(),
                         controls_log.get(),campaign,loading,frontend_ticks);
        args[1]="flight";
    }
    std::optional<MissionInput> mission_input;
    if(from_review) {
        const auto split=options.save_route.find(':');
        mission_input=MissionInput::open(options.mission_inputs,options.save_route.substr(0,split),std::stoi(options.save_route.substr(split+1)));
    }
    const bool play_entry=from_review && !mission_input;
    crash_activity("loading world route="+options.save_route+" assets="+assets.filename().u8string());
    crash_operation("world loading");
    auto read_world=[&]{return load_world(assets/"world.bin");};
    auto world=[&]{
        if(!deferred)return read_world();
        auto pending=std::async(std::launch::async,read_world);
        while(pending.wait_for(std::chrono::milliseconds(12))!=std::future_status::ready)loading.service(9);
        return pending.get();
    }();
    if(custom && custom_world!=(world.sky.stars.empty()?"City":"Orbital"))
        throw std::runtime_error("GPed world does not match its session. Rebuild the map.");
    loading.service(10);
    crash_activity("loading mission audio assets="+assets.filename().u8string());
    crash_operation("mission audio loading");
    MissionAudio audio(assets/"audio",settings.remastered_sound);
    audio.levels(settings.music_volume,settings.sfx_volume,settings.speech_volume,settings.sound_mode);
    // GPed writes these per-run preferences beside the compiled combined map.
    // Never apply them to a campaign, or read them from portable map JSON.
#ifdef _WIN32
    #ifdef GPED_WINDOWS_PLAYER
    const auto map=custom?map_profile(assets,settings):MapProfile{view_range(settings),1,0};
#else
    const MapProfile map{view_range(settings),1,0};
#endif
#else
    const auto map=map_profile(assets,settings);
#endif
    auto range_for_play=map.range;
    const int animation_step=map.step,flare=map.flare;
    loading.service(11);
    std::function<void()> service;
    if(deferred)service=[&]{loading.service(11);};
    Renderer renderer(window.get(),world,assets/"hud.bin",settings.gamma,settings.hd_hud_fonts,false,service);
    presentation::current().fonts=font_problem(renderer,assets/"hud.bin");
    settle_presentation(settings,false);
    monitor.set_enabled(settings.crt);
    renderer.set_menu_fonts(settings.hd_menu_fonts);
    renderer.use_monitor(monitor);
    std::cerr<<"[graphics] Gamma correction: "<<display::gamma_to_string(settings.gamma)<<" (texture palettes)\n";
    renderer.set_presentation({settings.aspect==display::AspectRatio::automatic,settings.hud_lines==display::HudLines::scaled,
                               settings.cockpit==display::Cockpit::completed,settings.fov_degrees,settings.full_detail,settings.hd_instruments,settings.phosphor_intensity});
    loading.service(12);
    if(deferred)service=[&]{loading.service(12);};
    renderer.set_graphics(settings.antialiasing,settings.filtering,range_for_play,settings.haze,settings.bloom || flare,
                          settings.bloom?settings.bloom_strength:0,service,settings.effects);
    // The simulation takes a single range at mission load. Cover every
    // dome without changing the traffic population on a gate crossing.
    range_for_play=renderer.view_range();
    const auto civilians=civilian_range(range_for_play,settings.extend_civilian_range);
    renderer.set_map_effects(animation_step,flare!=0);
    if(flare && !renderer.bloom())std::cerr<<"[graphics] Lens flare unavailable without the emission buffer\n";
    renderer.set_haze_strength(settings.haze_strength);
    // [Graphics] Effects (docs/WEAPON-EFFECTS.md): fixed-function client
    // arrays, available at every OpenGL level the game runs on.
    renderer.set_effects(settings.effects,settings.gamma);
    std::cerr<<"[graphics] Effects: "<<display::to_string(renderer.effects())
             <<(renderer.effects()>=display::Effects::medium?" (the first game's remastered weapon effects, glare and cast light; bullet holes and burn marks)":
                renderer.effects()==display::Effects::low?" (the first game's remastered weapon effects; bullet holes and burn marks)":" (the PlayStation's weapon shapes)")<<'\n';
    for(const auto& note:renderer.graphics_notes())std::cerr<<"[graphics] "<<note<<'\n';
    {
        // Soft shadows were retired on 10 December 2026. SoftnessPixels reaches
        // the renderer only with the hidden EnableAbandonedSoftShadows flag;
        // otherwise every shadow keeps its hard edge. docs/SHADOWS.md#retired-soft-shadows.
        auto shadow_settings=settings;
        shadow_settings.shadow_softness=display::effective_shadow_softness(settings);
        if(settings.shadow_softness && !shadow_settings.shadow_softness)
            std::cerr<<"[shadows] SoftnessPixels "<<settings.shadow_softness<<" ignored: soft shadows were retired on 10 December 2026 "
                       "and need [Shadows] EnableAbandonedSoftShadows = true (docs/SHADOWS.md#retired-soft-shadows)\n";
        else if(shadow_settings.shadow_softness)
            std::cerr<<"[shadows] abandoned soft shadows unlocked by [Shadows] EnableAbandonedSoftShadows; this unfinished feature is unsupported\n";
        renderer.set_shadows(shadow_settings);
        const auto caps=query_caps();
        std::cerr<<"[graphics] Detected features: scene-shaders="<<caps.scene_shaders<<" atmosphere-shaders="<<caps.atmosphere_shaders<<" (fragment limit "<<caps.fragment_alu<<")"<<" crisp-sampling="<<caps.crisp_sampling<<" framebuffers="<<caps.framebuffers<<" post-processing="<<caps.post_processing<<" full-effects="<<caps.geometry_shaders<<'\n';
        std::cerr<<"[graphics] OpenGL "<<caps.version<<", "<<caps.renderer<<"; anti-aliasing "
                 <<display::to_string(renderer.antialiasing())
                 <<(renderer.antialiasing_samples()?" ("+std::to_string(renderer.antialiasing_samples())+" samples)":std::string())
                 <<(renderer.antialiasing()!=settings.antialiasing?" (requested "+display::to_string(settings.antialiasing)+")":std::string())
                 <<", texture filtering "<<display::to_string(renderer.filtering())
                 <<(renderer.crisp_sampling()?" (crisp: exact base texels when magnified)":"")
                 <<(renderer.filtering()!=settings.filtering?" (requested "+display::to_string(settings.filtering)+")":std::string())<<'\n';
        const auto& range=renderer.view_range();
        std::cerr<<"[graphics] View depth: "<<display::view_depth_to_string(settings)<<"; city fades "<<range.fade<<".."<<range.black
                 <<" units "<<(renderer.radial_distance()?"from the player":"ahead of the camera")
                 <<(range.radial && !renderer.radial_distance()?" (distance from the player is unavailable)":"")
                 <<", far plane "<<range.far_plane<<(world.sky.stars.empty()?"":range.unlocked?"; orbital scenery range unlocked":"; not used in space")<<'\n';
        std::cerr<<"[graphics] Haze: "<<display::to_string(renderer.haze())
                 <<(renderer.haze()==display::Haze::atmospheric?" at "+std::to_string(settings.haze_strength)+"% of the dome colour":std::string())
                 <<(renderer.haze()!=settings.haze?" (requested "+display::to_string(settings.haze)+")":std::string());
        if(!world.sky.stars.empty())std::cerr<<"; not used in space";
        else for(std::size_t i=0;i<world.regions.size();++i) {
            const auto& r=world.regions[i];
            std::cerr<<(i?", ":"; domes ")<<i<<" rgb("<<int(r.sky_colour[0])<<","<<int(r.sky_colour[1])<<","<<int(r.sky_colour[2])
                     <<") top "<<int(r.play_bounds.max.y);
        }
        std::cerr<<'\n';
        // [Bloom] (docs/BLOOM.md): what is in effect and how much of the
        // catalogue this mission's textures matched.
        if(!settings.bloom)std::cerr<<"[graphics] Bloom: off\n";
        else if(!renderer.bloom())std::cerr<<"[graphics] Bloom: unavailable (requested on, strength "<<settings.bloom_strength<<")\n";
        else {
            const auto& c=renderer.bloom_catalogue();
            std::cerr<<"[graphics] Bloom: on, strength "<<settings.bloom_strength<<"; "<<c.matched<<" of this mission's "
                     <<world.textures.size()<<" world textures glow ("<<c.masked<<" with a texel mask)";
            if(c.different)std::cerr<<"; "<<c.different<<" catalogued id(s) refused: different image";
            std::cerr<<"; interface halo on HUD markings 0.20, panel text 0.28\n";
        }
        int compounds=0,pieces=0;
        for(const auto& region:world.sky.regions)for(const auto& compound:region.compounds)
            if(!compound.empty() && compound.front().lods.size()>1) {++compounds;pieces+=int(compound.size());}
        std::cerr<<"[graphics] Full detail: "<<(settings.full_detail?"on":"off")<<"; "<<compounds
                 <<" orbital scenery groups ("<<pieces<<" pieces) here change with distance"<<(world.sky.stars.empty()?" (a city: none)":"")<<'\n';
    }
    loading.service(13);
    crash_activity("creating mission session assets="+assets.filename().u8string());
    crash_operation("session construction");
    auto create_session=[&]{return std::make_unique<Session>(world,assets,audio,from_review || loaded_save.has_value() || args[1]=="briefing",
        civilians,range_for_play.fade,settings.traffic_density,campaign.difficulty,play_entry);};
    std::unique_ptr<Session> session;
    if(deferred) {
        auto pending=std::async(std::launch::async,create_session);
        while(pending.wait_for(std::chrono::milliseconds(12))!=std::future_status::ready)loading.service(13);
        session=pending.get();
    } else session=create_session();
    auto& s=*session;
    if(custom) {
        if(s.scenario.custom_required<0)throw std::runtime_error("Missing GPed mission rules");
        std::cerr<<"[gped-player] ready "<<custom_world<<" primary\n";
    }
    mission_activity(s,"mission ready",0);
    // Historical pad routes were recorded with the original PAL contact rules.
    s.set_civilian_collisions(settings.civilian_ship_collisions && args[2].empty() && !mission_input && !s.scenario.cinematic);
    // Verification reads this line to confirm the attract/movie exemption (docs/ATTRACT-DEMOS.md).
    auto log_civilian_collisions=[&] {
        std::cerr<<"[traffic] Civilian vehicle collisions: "<<(s.civilian_collisions()?"on":"off")<<" (setting "
                 <<(settings.civilian_ship_collisions?"on":"off")
                 <<(!settings.civilian_ship_collisions || s.civilian_collisions()?"":s.scenario.cinematic?
                    "; scripted scene uses the original PAL rules":"; recorded route uses the original PAL rules")<<")\n";
    };
    log_civilian_collisions();
    s.set_fov_degrees(settings.fov_degrees);
    {
        const auto cars=s.civilian_capacity();
        std::cerr<<"[traffic] Density: "<<display::to_string(settings.traffic_density)<<"\n";
        std::cerr<<"[traffic] Civilian range: "<<(civilians.extended()?"extended":"original")
                 <<(settings.extend_civilian_range && !civilians.extended()?" (the view depth is original)":"")
                 <<"; spawn cone within "<<civilians.suppress<<", retired beyond "<<civilians.retain<<" on either axis, search grid "
                 <<2*civilians.radius+1<<"x"<<2*civilians.radius+1<<" tiles, up to "<<cars[0]<<" ground and "<<cars[1]<<" airborne cars\n";
    }
    s.set_gameplay_follows_display(settings.gameplay_view==display::GameplayView::automatic);
    {
        const auto l=renderer.layout_for(s.scenario.cinematic);
        std::cerr<<"[display] "<<(s.scenario.cinematic?"movie":"gameplay")<<": scene "<<l.scene.w<<"x"<<l.scene.h
                 <<", 4:3 frame "<<l.frame.w<<"x"<<l.frame.h<<", capture "<<l.output.w<<"x"<<l.output.h<<", Hor+ "<<l.extend
                 <<", gameplay view "<<(settings.gameplay_view==display::GameplayView::automatic && l.extend>1?"Hor+":"4:3")<<'\n';
        std::cerr<<"[display] FOV: "<<display::fov_to_string(settings.fov_degrees)<<" (scale "
                 <<fov_scale(settings.fov_degrees,!world.sky.stars.empty())<<")\n";
        std::cerr<<"[display] cockpit: "<<display::to_string(settings.cockpit)<<", completion "
                 <<(world.cockpit_completion.empty()?"not in this mission cache":
                    std::to_string(world.cockpit_completion.size())+" pieces ("+
                    std::to_string(std::count_if(world.cockpit_completion.begin(),world.cockpit_completion.end(),
                                                 [](const auto& p){return p.shape==3044;}))+" Havoc, "+
                    std::to_string(std::count_if(world.cockpit_completion.begin(),world.cockpit_completion.end(),
                                                 [](const auto& p){return p.shape==3851;}))+" Corsair, "+
                    std::to_string(std::count_if(world.cockpit_completion.begin(),world.cockpit_completion.end(),
                                                 [](const auto& p){return p.shape==3494;}))+" Raptor, "+
                    std::to_string(std::count_if(world.cockpit_completion.begin(),world.cockpit_completion.end(),
                                                 [](const auto& p){return p.shape==3658;}))+" Rhino)")<<'\n';
    }
    std::cout<<s.mission_title()<<", PAL SCES-01625. Native SDL/OpenGL, "
             <<world.regions.at(world.spawn_region).geometry.vertices.size()/3<<" city triangles, "<<world.models.size()<<" models.\n";
    if(options.replay_to_menu && args[2].empty())throw std::runtime_error("--replay-to-menu requires a verification pad replay");
    if (!args[2].empty()) {
        renderer.set_screen_offset(settings.screen_x,settings.screen_y);
        crash_operation("replay");
        replay(fs::u8path(args[2]),fs::u8path(args[3]),s,renderer,window,settings,audio);
        if(!options.replay_to_menu)return 0;
        s.set_civilian_collisions(settings.civilian_ship_collisions && !s.scenario.cinematic);
        log_civilian_collisions();
        audio.silence();s.set_last_pad(0);
    }
    woj::debug::DebugTools::Host debug_host;
    debug_host.assets=assets;
    if(!custom)debug_host.current_profile=[&]{return campaign;};
    debug_host.kind="unknown";
    if(custom)debug_host.kind="custom";
    else if(loaded_save && !deferred) {debug_host.kind=loaded_save->next_mission()==31?"menu":"story";debug_host.number=loaded_save->next_mission();}
    else if(!options.save_route.empty()) {
        const auto colon=options.save_route.find(':');
        debug_host.kind=options.save_route.substr(0,colon);
        debug_host.number=std::stoi(options.save_route.substr(colon+1));
    } else {
        // Direct executable callers can use --save-route; ordinary ./play always supplies it.
        auto lower=[](std::string t) {for(char& c:t)if(c>='A' && c<='Z')c+=32;return t;};
        for(const auto& m:woj::debug::mission_choices())
            if(lower(s.mission_title()).rfind(lower(m.title),0)==0) {debug_host.kind=m.kind;debug_host.number=m.number;break;}
    }
    // Panel hints and tutorial button names follow the device used last.
    auto update_hints=[&](Panel& p) {
        using namespace woj::controls;
        auto pair=[&](Action a,const char* what){const auto l=controls.label(a);return l.empty()?std::string():l+"  "+what;};
        auto join=[](std::initializer_list<std::string> parts){
            std::string out;for(const auto& s:parts)if(!s.empty())out+=(out.empty()?"":"    ")+s;return out;};
        p.hints.briefing=join({pair(Confirm,"Start mission"),pair(Back,"Quit")});
        p.hints.training=pair(Confirm,"Continue");
        p.hints.pause=join({pair(Pause,"Resume"),pair(Restart,"Restart"),pair(Quit,"Quit")});
        p.hints.result=join({pair(Restart,"Fly again"),pair(Back,"Exit")});
        p.hints.movie_result=join({pair(Restart,"Play again"),pair(Back,"Exit")});
        constexpr Action tokens[9]={Confirm,IncreaseThrust,DecreaseThrust,Fire,FireSecondary,WeaponSelectUp,HoverUp,StrafeRight,StrafeLeft};
        for(int i=1;i<9;++i)p.button_names[i]=controls.label(tokens[i]);
        // The same instructions as clickable items for the mouse.
        auto item=[&](Action a,const char* what){return Panel::Item{controls.label(a),what,int(a)};};
        p.items.clear();
        switch(p.screen) {
        case Screen::briefing:
            if(s.scenario.custom_required>=0) {
                p.items={item(Confirm,"Start mission"),item(Back,"Quit")};
                break;
            }
            p.items={item(Confirm,loaded_save && !loaded_save->profile && loaded_save->completed==30?"Replay final mission":"Start mission"),item(LoadGame,"Load game"),item(Back,"Quit")};break;
        case Screen::training: p.items={item(Confirm,"Continue")};break;
        case Screen::pause: p.items={item(Pause,"Resume"),item(Restart,"Restart"),item(Quit,"Quit")};break;
        case Screen::result: p.items={item(Restart,s.scenario.cinematic?"Play again":"Fly again"),item(Back,"Exit")};
            if(s.scenario.custom_required<0 && woj::debug::campaign_save_available(s,debug_host.kind,debug_host.number)) {
                p.items.insert(p.items.begin(),item(SaveGame,"Save game"));
                p.items.insert(p.items.begin(),item(Confirm,"Continue"));
            }
            break;
        default: break;
        }
    };
    update_hints(s.panel);
    // The first game's debug tools (docs/DEBUG-TOOLS.md).
    if(!custom)debug_host.launch_save=[&](const fs::path& path) {
        controls.rumble(0,0);
        const auto executable=native_executable();
        const auto play=native_launcher(executable);
#ifdef _WIN32
    woj::platform::environment("WOJ_NATIVE_BINARY",executable.u8string().c_str());
#else
    setenv("WOJ_NATIVE_BINARY",executable.c_str(),1);
#endif
        std::vector<std::string> words={"python3",play.u8string(),"--load",fs::absolute(path).u8string()};
        forward_launch_options(options,control_config.config,executable,words);
        if(!options.return_menu.empty())words.insert(words.end(),{"--return-menu",options.return_menu});
        if(controls_log)controls_log->flush();
        std::cerr.flush();std::cout.flush();
        std::vector<char*> args;for(auto& w:words)args.push_back(w.data());args.push_back(nullptr);
        // Preflight in a child: bad/missing assets must not destroy the current flight.
        std::string check_option="--check-save";
        auto check_args=args;check_args.insert(check_args.end()-1,check_option.data());
#ifdef _WIN32
        auto check_words=words;check_words.erase(check_words.begin());check_words.push_back("--check-save");
        if(woj::platform::python(check_words)!=0)
            throw std::runtime_error("Saved mission assets are unavailable or incompatible; current flight kept");
#else
        pid_t child=0;const int spawned=posix_spawnp(&child,"python3",nullptr,nullptr,check_args.data(),environ);
        if(spawned)throw std::runtime_error("Cannot check saved mission");
        int status=0;pid_t waited;
        do {waited=waitpid(child,&status,0);}while(waited<0 && errno==EINTR);
        if(waited<0 || !WIFEXITED(status) || WEXITSTATUS(status)!=0)
            throw std::runtime_error("Saved mission assets are unavailable or incompatible; current flight kept");
#endif
        SDL_SetRelativeMouseMode(SDL_FALSE);
#ifdef _WIN32
    woj::platform::launch(words);
#else
    execvp("python3",args.data());
#endif
        throw std::runtime_error(std::string("Cannot launch saved mission: ")+std::strerror(errno));
    };
    debug_host.set_fov=[&](int degrees) {
        renderer.set_presentation({settings.aspect==display::AspectRatio::automatic,settings.hud_lines==display::HudLines::scaled,
                                   settings.cockpit==display::Cockpit::completed,degrees,settings.full_detail,settings.hd_instruments,settings.phosphor_intensity});
        s.set_fov_degrees(degrees);
    };
    debug_host.toggle_shadows=[&]()->std::optional<bool> {
        const auto on=renderer.toggle_shadows();
        if(on)std::cerr<<"[shadows] "<<(*on?"on":"off")<<" (session only)\n";
        return on;
    };
    debug_host.toggle_bloom=[&]()->std::optional<bool> {
        if(!renderer.bloom())return std::nullopt;
        renderer.set_bloom_on(!renderer.bloom_on());
        std::cerr<<"[bloom] selective bloom "<<(renderer.bloom_on()?"on":"off")<<" (strength "<<renderer.bloom_strength()<<", session only)\n";
        return renderer.bloom_on();
    };
    if(!custom)debug_host.launch_mission=[&](const woj::debug::MissionChoice& m) {
        controls.rumble(0,0);
        if(controls_log)controls_log->flush();
        launch_route(options,control_config.config,campaign,m.kind,m.number,std::string_view(m.kind)=="menu"?"credits":"root");
    };
    const auto mission_key=(assets.filename().empty()?assets.parent_path():assets).filename().u8string();
    woj::debug::DebugTools tools(control_config.settings,s,audio,mission_key,settings.fov_degrees,debug_host);
    if(!from_review)mission_input=MissionInput::open(options.mission_inputs,debug_host.kind,debug_host.number);
    FrameInterpolation blend;
    auto mission_snap=[&](const std::string& name) {
        std::cout<<name<<' ';s.report(std::cout);std::cout.flush();
        if(!options.mission_captures)return;
        std::error_code ec;fs::create_directories(*options.mission_captures,ec);
        char prefix[40];std::snprintf(prefix,sizeof prefix,"%s-%02d-",debug_host.kind.c_str(),debug_host.number);
        renderer.set_blur_intensity(settings.blur_intensity);
        blend.draw(s,renderer,settings.blur_mode,1);
        audio.draw_subtitles(window.get());
        renderer.capture(*options.mission_captures/(std::string(prefix)+name+".ppm"));
    };
    auto start_flight=[&] {
        audio.leave_menu();
        if(mission_input && !mission_input->active && mission_input->next==0) {
            // The recording's first field is the deploying Cross press.
            mission_input->active=true;
            if(mission_input->from_flight) {PlayerInput start;start.confirm=true;s.field(start);}
            else {mission_input->last=mission_input->pads[0];s.field(mission_input->pads[0]);mission_input->next=1;}
            std::cerr<<"[mission-input] "<<mission_input->source.u8string()<<": "<<mission_input->pads.size()<<" fields from deployment\n";
        } else {PlayerInput start;start.confirm=true;s.field(start);}
        controls.rearm();
    };
    if(from_review)start_flight();
    std::unique_ptr<MainMenu> menu;
    int menu_music=-999;unsigned menu_music_revision=0;
    MainMenu::Host menu_host;
    std::string graphics_ini;
    bool graphics_pacing_changed=false;
    if(!custom) {
    menu_host.sound=[&](const std::string& name){audio.play("menu-"+name,1);};
    menu_host.launch=[&](const std::string& kind,int number,const std::string& page) {
        controls.rumble(0,0);
        if(kind=="deploy") {start_flight();return;}
        if(kind=="movie" && (number==0 || number>=9)) {
            frontend_movie(number,page,options,settings,window,monitor,controls,audio,*menu,menu_music);
            return;
        }
        if(controls_log)controls_log->flush();
        launch_route(options,control_config.config,campaign,kind,number,page);
    };
    bind_menu_settings(menu_host,options,control_config,settings,window,monitor,renderer,controls,audio,graphics_ini,graphics_pacing_changed);
    if(!options.menu_assets.empty() && (!deferred || !options.return_menu.empty())) {
        menu=std::make_unique<MainMenu>(options.menu_assets,campaign,settings,control_config.settings,menu_host);
        audio.menu_sounds(options.menu_assets/"audio");
        if(!options.menu_page.empty()) {menu->open(options.menu_page);audio.silence();}
        else if(!options.return_menu.empty() && !s.scenario.cinematic && args[1]=="briefing")menu->begin(s,debug_host.kind,debug_host.number);
    }
    }
    auto intermediate_movie=[&](int number) {
        const auto executable=native_executable();
        const auto play=native_launcher(executable);
    #ifdef _WIN32
    woj::platform::environment("WOJ_NATIVE_BINARY",executable.u8string().c_str());
#else
    setenv("WOJ_NATIVE_BINARY",executable.c_str(),1);
#endif
        std::vector<std::string> words={"python3",play.u8string(),"--movie",std::to_string(number),"--return-menu","parent-debrief"};
        forward_launch_options(options,control_config.config,executable,words);
        // Child logging must not truncate the parent's field trace.
        for(auto it=words.begin();it!=words.end();)if(*it=="--controls-log")it=words.erase(it,it+2);else ++it;
        std::vector<char*> argv;for(auto& word:words)argv.push_back(word.data());argv.push_back(nullptr);
        audio.silence();audio.pause(true);controls.rumble(0,0);SDL_SetRelativeMouseMode(SDL_FALSE);SDL_HideWindow(window.get());
#ifdef _WIN32
        bool closing=false;DWORD status=1;
        auto child_words=words;child_words.erase(child_words.begin());
        try {status=woj::platform::python(child_words,{},[&]{if(!woj::platform::pump_helper()){closing=true;return false;}return true;});}
        catch(const std::exception& e){std::cerr<<"[menu] "<<e.what()<<'\n';}
        SDL_ShowWindow(window.get());SDL_RaiseWindow(window.get());audio.pause(false);controls.rearm();
        if(status>2)std::cerr<<"[menu] Intermediate movie could not finish; retained mission debrief restored\n";
        return !closing && status!=3;
#else
        pid_t child=0;int status=0;bool closing=false;const int error=posix_spawnp(&child,"python3",nullptr,nullptr,argv.data(),environ);
        if(!error) {
            for(;;) {
                const auto done=waitpid(child,&status,WNOHANG);
                if(done==child || (done<0 && errno!=EINTR))break;
                SDL_Event event;while(SDL_PollEvent(&event))if(event.type==SDL_QUIT) {closing=true;kill(child,SIGTERM);}
                SDL_Delay(20);
            }
        }
        SDL_ShowWindow(window.get());SDL_RaiseWindow(window.get());audio.pause(false);controls.rearm();
        if(error || !WIFEXITED(status) || WEXITSTATUS(status)>2)
            std::cerr<<"[menu] Intermediate movie could not finish; retained mission debrief restored\n";
        return !closing && !(WIFEXITED(status) && WEXITSTATUS(status)==3);
#endif
    };
    bool campaign_completed=false;
    bool pointer_visible=false;
    int pointer_x=0,pointer_y=0;
    using Clock=std::chrono::steady_clock;
    constexpr auto step=std::chrono::milliseconds(20);
    // [Graphics] FrameRate (docs/FRAME-RATE.md). The fields keep their 20 ms
    // schedule in every mode; only how often a frame is drawn changes.
    const bool smooth=settings.frame_rate!=display::frame_rate_original;
    const bool vrr=settings.frame_rate==display::frame_rate_vrr;
    // The refresh rate of the display the window is on (0 when unknown).
    auto refresh_rate=[&] {
        SDL_DisplayMode mode{};
        const int index=SDL_GetWindowDisplayIndex(window.get());
        return index>=0 && !SDL_GetCurrentDisplayMode(index,&mode) && mode.refresh_rate>0 ? mode.refresh_rate : 0;
    };
    int refresh=refresh_rate();
    int frame_rate=settings.frame_rate;
    Clock::duration frame_interval{};
    FramePacer pacer;
    auto choose_rate=[&](bool announce) {
        frame_rate=settings.frame_rate;
        if(vrr)frame_rate=display::vrr_frame_rate(refresh)?display::vrr_frame_rate(refresh):display::frame_rate_uncapped;
        frame_interval=frame_rate>0 ? std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0/frame_rate))
                                    : Clock::duration::zero();
        pacer.configure(settings.vsync,refresh,frame_rate>0?1.0/frame_rate:0);
        if(!announce)return;
        std::cerr<<"[frame-rate] "<<(smooth?(frame_rate>0?"capped at "+std::to_string(frame_rate)+" frames a second":std::string("uncapped"))+
                                       ", motion blended between 50 Hz fields":std::string("original: one frame per 50 Hz field"))
                 <<(vrr?(refresh?" (vrr: "+std::to_string(refresh)+" Hz display)":std::string(" (vrr: the display reports no refresh rate)")):"")
                 <<(smooth && settings.vsync?" (V-Sync on: at most one frame per display refresh)":"")
                 <<"; display refresh "<<(refresh?std::to_string(refresh)+" Hz":std::string("unknown"))<<'\n';
    };
    choose_rate(true);
    if(settings.show_fps)std::cerr<<"[frame-rate] FPS counter on ([Overlay] ShowFPS)\n";
    std::unique_ptr<FrameLog> frame_log;
    if(options.frame_log) {
        frame_log=std::make_unique<FrameLog>(options.frame_log->string());
        if(!frame_log->good())throw std::runtime_error("Cannot write the frame log "+options.frame_log->string());
        std::cerr<<"[frame-rate] frame log: "<<options.frame_log->string()<<'\n';
    }
    woj::frontend::Blur frontend_blur;
    Screen blur_screen=s.panel.screen;int blur_view=s.flight.view_mode;bool blur_free_camera=tools.camera_active();
    FpsCounter fps;
    FrameTimes flight_times,finish_times;
    // Draw the first world at clock zero, before the field clock starts.
    // Driver allocation and first-use shaders happen while the last completed
    // loading frame is on screen (or, launched straight into flight, before
    // the window shows anything). With Remastered blur a discarded motion
    // frame comes first, so its targets and shaders are ready too. Otherwise
    // the first flight frame can take longer than the 120 ms resume guard
    // below, which then drops the fields that frame missed
    // (docs/FRAME-RATE.md#first-flight-frame). The plain frame is drawn last,
    // so the picture shown at the end of loading is unchanged. A replay that
    // continues live has already drawn its frames.
    if(deferred || args[2].empty()) {
        if(deferred)loading.service(14);
        sync_presentation(s,renderer);
        renderer.set_screen_offset(settings.screen_x,settings.screen_y);
        if(settings.blur_mode==display::BlurMode::remastered)renderer.warm_motion(s.scenario,s.flight,s.panel);
        renderer.frame(s.scenario,s.flight,s.panel);
    }
    if(deferred) {
        if(!pump(window,nullptr,&controls))throw WindowClosed{};
        // Mode 1 chooses the entry camera on the first mission field. A
        // prepared live scene stays in the back buffer until that choice.
        if(!play_entry)SDL_GL_SwapWindow(window.get());
        std::cerr<<"[loading] world ready at clock "<<s.scenario.source_clock()<<" fields "<<s.panel.elapsed_fields<<'\n';
        loading.finish();
    }
    const auto started=Clock::now();
    auto seconds=[&](Clock::time_point t){return std::chrono::duration<double>(t-started).count();};
    // [Graphics] FrameQueue: fences after each swap (frame_queue.hpp).
    FrameQueue queue(settings.frame_queue,[&]{return seconds(Clock::now());});
    if(!queue.note().empty())std::cerr<<"[frame-rate] "<<queue.note()<<'\n';
    std::cerr<<"[frame-rate] frame queue: "<<describe_frame_queue(queue.limit())
             <<(queue.limit()?" (the game waits for older frames to finish after each swap)":" (left to the graphics driver)")<<'\n';
    std::uint64_t unfinished_total=0,unfinished_frames=0;
    auto record_finished=[&](const std::vector<FrameQueue::Finished>& done,bool counted) {
        if(counted)for(const auto& f:done)finish_times.add(f.finished-f.start);
    };
    std::uint64_t frames=0,fields_run=frontend_ticks;
    if(virtual_pad)virtual_pad->start_live(fields_run);
    auto next=started,next_frame=started,next_camera=started;
    double previous_present=-1;
    bool previous_counted=false;
    bool quit=false;
    bool captured_entry=false;
    const bool attract_playback=fs::exists(assets/"attract");
#ifndef _WIN32
    const char* editor_state_path=std::getenv("GPED_PLAYTEST_STATE");
    std::string previous_editor_state;
#endif
    while (!quit && pump(window,&renderer,&controls,menu.get())) {
        if(graphics_pacing_changed) {choose_rate(false);graphics_pacing_changed=false;}
        for(const auto& note:controls.take_notes())std::cerr<<"[controls] "<<note<<'\n';
        auto now=Clock::now();
        // A suspended or moved window resumes without replaying seconds of stale input.
        if (next+step*6<now) {next=now;blend.reset();pacer.reset();}
        // A recorded flight runs as fast as the renderer allows, eight fields a frame.
        if(mission_input && mission_input->active && !(menu && menu->active()))next=std::min(next,now-step*7);
        // Menus, briefings and pauses do not move: one frame per field is enough.
        const bool moving=smooth && s.panel.screen==Screen::flight && !(menu && menu->active());
        const bool camera_moving=monitor.animating();
        if (!moving && now<next && (!camera_moving || now<next_camera)) {
            std::this_thread::sleep_until(camera_moving?std::min(next,next_camera):next);
            continue;
        }
        double field_late=0;
        if (now>=next) {
            sync_presentation(s,renderer);
            do {
                field_late=std::max(field_late,std::chrono::duration<double>(now-next).count());
                if(smooth || settings.blur_mode==display::BlurMode::remastered)blend.before_field(s,settings.blur_mode==display::BlurMode::remastered);
                if(virtual_pad)virtual_pad->field(fields_run);
                const bool focused=(SDL_GetWindowFlags(window.get())&SDL_WINDOW_INPUT_FOCUS)!=0;
                const auto screen=s.panel.screen;
                crash_operation("input");
                const auto navigation=controls.navigation();
                auto in=controls.field(menu && menu->active()?woj::controls::Context::menu:
                    s.scenario.cinematic?woj::controls::Context::movie:tools.context(screen,controls),focused);
                if(fields_run%25==0)mission_activity(s,menu && menu->active()?"menu "+menu->state():
                    s.scenario.cinematic?"cinematic":"live",controls.trace().pad);
                // Mouse menus: the item under the pointer, and a click on it.
                pointer_visible=in.pointer && ((menu && menu->active()) || screen!=Screen::flight || tools.owns_pointer()) && !s.scenario.cinematic;
                pointer_x=in.pointer_x;pointer_y=in.pointer_y;
                s.panel.hover=pointer_visible && !tools.owns_pointer()?renderer.panel_item_at(s.panel,pointer_x,pointer_y):-1;
                if(!(menu && menu->active()) && in.click && s.panel.hover>=0 && s.panel.hover<int(s.panel.items.size())) {
                    switch(woj::controls::Action(s.panel.items[std::size_t(s.panel.hover)].action)) {
                    case woj::controls::Confirm: in.player.confirm=true;break;
                    case woj::controls::Back: in.player.back=true;break;
                    case woj::controls::Pause: in.player.pause=true;break;
                    case woj::controls::Restart: in.player.restart=true;break;
                    case woj::controls::Quit: in.quit=true;break;
                    case woj::controls::SaveGame: in.save_game=true;break;
                    case woj::controls::LoadGame: in.load_game=true;break;
                    default: break;
                    }
                }
                crash_operation("game field");
                if(mission_input && mission_input->active) {
                    if((menu && menu->active()) || s.panel.screen==Screen::result || mission_input->next>=mission_input->pads.size()) {
                        mission_input->active=false;
                        std::cout<<"mission-input-end ";s.report(std::cout);std::cout.flush();
                        std::cerr<<"[mission-input] live controls resume at field "<<s.fields<<'\n';
                    } else {
                        const unsigned pad=mission_input->pads[mission_input->next++];
                        const unsigned pressed=pad&~mission_input->last;mission_input->last=pad;
                        decltype(in) recorded{};
                        recorded.player.pad=pad;recorded.player.confirm=pressed&1;recorded.player.pause=pressed&8;
                        in=recorded;pointer_visible=false;
                    }
                }
                const int prior_hull=s.scenario.player_id>=0?s.scenario.actors.at(s.scenario.player_id).hull:0;
                const int prior_primary=s.flight.primary_shots,prior_secondary=s.flight.secondary_shots;
                // Debug tools, quitting and the session field (debug_tools.cpp).
                if(menu && menu->active()) {
                    if(menu_music!=menu->music() || menu_music_revision!=menu->music_revision()) {
                        const int next_music=menu->music();
                        if(next_music>=-1)audio.menu_track(options.menu_assets/"audio"/("music-"+std::to_string(next_music)+".pcm"),next_music==-1 || next_music==8);
                        else if(next_music==-3 || next_music==-4)audio.menu_stop();
                        else if(next_music==-5) {audio.silence();audio.menu_stop();audio.play("debrief",.94,true);}
                        else if(menu_music!=-999) {audio.leave_menu();audio.play("briefing",.94,true);}
                        menu_music=next_music;menu_music_revision=menu->music_revision();
                    }
                    if(menu->field(in,navigation,controls,renderer)) {quit=true;break;}
                    audio.field(-1);
                    s.panel.frontend=menu->view(controls);
                } else {
                    const bool attract_input=attract_playback && (navigation.step || navigation.adjust || navigation.wheel || controls.trace().keys);
                    if(s.scenario.cinematic && !options.return_menu.empty() && (in.player.confirm || in.player.back || in.player.pause || in.click || attract_input || s.panel.screen==Screen::result)) {
                        std::cerr<<(attract_playback?"[attract] Scene":"[movie] Scene")<<" ends at field "<<s.fields<<", clock "<<s.scenario.source_clock()<<": "
                                 <<(s.panel.screen!=Screen::result?"player input":s.scenario.result==MissionResult::success?"scripted success":
                                    s.scenario.result==MissionResult::failure?"scripted failure":"scripted end")<<'\n';
                        if(options.return_menu=="parent-debrief") {quit=true;break;}
                        launch_route(options,control_config.config,campaign,"menu",0,options.return_menu);
                    }
                    if(tools.field(controls,in,navigation,renderer,focused).quit) {
                        if(menu && !options.return_menu.empty()) {
                            audio.menu_stop();controls.rumble(0,0);
                            SDL_SetRelativeMouseMode(SDL_FALSE);
                            menu_music=-999;menu->open(options.return_menu);controls.rearm();
                            break;
                        }
                        quit=true;break;
                    }
                    if(!custom && !campaign_completed && s.panel.screen==Screen::result && s.scenario.result==MissionResult::success && !s.scenario.cinematic) {
                        if(debug_host.kind=="story") {campaign.record_story(debug_host.number,s.performance());campaign.complete_story(debug_host.number,s.scenario.flag(33));}
                        else if(debug_host.kind=="bonus")campaign.complete_bonus(debug_host.number);
                        campaign_completed=true;
                    }
                    if(menu && !options.return_menu.empty() && s.panel.screen==Screen::result && !s.scenario.cinematic) {
                        if(debug_host.kind=="bonus")launch_route(options,control_config.config,campaign,"menu",0,options.return_menu);
                        if(debug_host.kind=="story") {
                            const bool no_failed=std::none_of(s.scenario.objective.begin(),s.scenario.objective.end(),[](auto o){return o==ObjectiveState::failed;});
                            const int movie=s.scenario.result==MissionResult::success?woj::campaign::intermission_movie(debug_host.number,no_failed):0;
                            if(movie && movie!=9 && !intermediate_movie(movie)) {quit=true;break;}
                            audio.silence();menu_music=-999;menu->begin_debrief(s,debug_host.kind,debug_host.number);controls.rearm();
                        }
                    }
                    if((screen==Screen::pause || screen==Screen::result) && s.panel.screen==Screen::flight)campaign_completed=false;
                }
                // PC haptic adaptation: only actual shot counters or lost hull
                // trigger a pulse; menu/focus transitions stop both motors.
                if(!focused || (menu && menu->active()) || s.panel.screen!=Screen::flight || s.scenario.cinematic)
                    controls.rumble(0,0);
                else if(s.scenario.player_id>=0 && s.scenario.actors.at(s.scenario.player_id).hull<prior_hull)controls.rumble(50000,150);
                else if(s.flight.secondary_shots>prior_secondary)controls.rumble(30000,100);
                else if(s.flight.primary_shots>prior_primary)controls.rumble(14000,45);
                for(const auto& note:tools.take_notes())std::cerr<<"[debug] "<<note<<'\n';
                if(mission_input && mission_input->next_snap<mission_input->snaps.size() && (mission_input->active || mission_input->next>0)
                   && mission_input->snaps[mission_input->next_snap].first<=mission_input->next)
                    mission_snap(mission_input->snaps[mission_input->next_snap++].second);
                update_hints(s.panel);
                if(controls_log) {
                    const auto& t=controls.trace();
                    const char* name=menu && menu->active()?"menu":s.scenario.cinematic?"movie":screen==Screen::flight?"flight":screen==Screen::briefing?"briefing":
                                     screen==Screen::training?"tutorial":screen==Screen::pause?"pause":"result";
                    *controls_log<<s.fields<<','<<name<<','<<(controls.last_device()==woj::controls::Device::controller?"controller":"keyboard-mouse")
                                 <<','<<t.keys<<','<<t.pad<<','<<t.mouse_dx<<','<<t.mouse_dy<<','<<t.wheel<<','<<t.stick_yaw<<','<<t.stick_pitch
                                 <<','<<t.look_yaw<<','<<t.look_pitch<<','<<int(t.captured)<<','<<std::fixed<<std::setprecision(3)
                                 <<s.flight.yaw*57.29577951308232<<','<<s.flight.pitch*57.29577951308232<<','
                                 <<std::hypot(s.flight.velocity.x,s.flight.velocity.y,s.flight.velocity.z)<<std::defaultfloat<<','<<s.flight.cannon_charge
                                 <<','<<s.flight.inventory.secondary<<','<<s.flight.seekers
                                 <<','<<int(pointer_visible)<<','<<s.panel.hover<<','<<int(in.click)
                                 <<','<<std::array<const char*,5>{"havoc","venom","rhino","raptor","corsair"}[std::size_t(s.flight.inventory.vehicle)]
                                 <<','<<(menu && menu->active()?menu->state():tools.state())<<','<<tools.journal_size()
                                 <<','<<std::setprecision(17)<<s.flight.position.x<<','<<s.flight.position.y<<','<<s.flight.position.z
                                 <<std::setprecision(6)<<','<<fields_run<<','<<s.scenario.source_clock()<<','<<s.panel.elapsed_fields<<','
                                 <<std::count(s.scenario.objective.begin(),s.scenario.objective.end(),ObjectiveState::active)<<','
                                 <<(play_entry?std::array<const char*,5>{"playing","prepared","tracking","chase","cockpit"}.at(size_t(s.scenario.entry)):"direct")<<'\n'
                                 <<std::flush; // whole rows, for tools reading it during play
                }
#ifndef _WIN32
                if(editor_state_path && fields_run%10==0) {
                    std::ostringstream state;
                    s.scenario.editor_state(state);
                    const auto current=state.str();
                    if(current!=previous_editor_state) {
                        const std::string pending=std::string(editor_state_path)+".tmp";
                        std::ofstream stream(pending);stream<<current;stream.close();
                        if(stream && std::rename(pending.c_str(),editor_state_path)==0)
                            previous_editor_state=current;
                    }
                }
#endif
                ++fields_run;
                next+=step;
                // The window may have moved to a display with another refresh rate.
                if(!(fields_run%50)) if(const int r=refresh_rate();r!=refresh) {
                    refresh=r;
                    std::cerr<<"[frame-rate] display refresh now "<<(r?std::to_string(r)+" Hz":std::string("unknown"))<<'\n';
                    choose_rate(vrr);
                }
            } while (next<=now);
        }
        if (moving && frame_interval>Clock::duration::zero() && now<next_frame) {
            // A capped rate waits for its next frame, waking early for a field.
            std::this_thread::sleep_until(std::min(next_frame,next));
            continue;
        }
        record_finished(queue.poll(),s.panel.screen==Screen::flight && !s.scenario.cinematic);
        // Debug tools: seek and restore work, the free camera and their overlays.
        if(!(menu && menu->active()) && tools.frame(controls,s.panel))blend.reset();
        renderer.set_screen_offset(settings.screen_x,settings.screen_y);
        const auto radio_text=s.panel.radio;
        if(!settings.comms_text)s.panel.radio.clear();
        if(menu && menu->active())s.panel.frontend=menu->view(controls);else s.panel.frontend.reset();
        for(const auto& note:tools.take_notes())std::cerr<<"[debug] "<<note<<'\n';
        const auto start=Clock::now();
        frame_parts::begin_frame();
        double alpha=1,shown=seconds(start);
        bool blended=false;
        if (moving) {
            // The latest field is shown in full at `next`; draw the fraction of
            // the way to it at the time this frame stands for on screen.
            shown=pacer.blend_time(seconds(start),seconds(next_frame));
            alpha=std::clamp(1-(seconds(next)-shown)/std::chrono::duration<double>(step).count(),0.0,1.0);
        }
        const SDL_Point cursor{pointer_x,pointer_y};
        // WOJ_SURFACE_ALTERNATE counts presented game frames (docs/SURFACE-SHADING.md#alternate).
        if(s.panel.screen==Screen::flight && !s.scenario.cinematic && !(menu && menu->active()))renderer.surface_next_frame();
        crash_operation("mission rendering");
        blended=blend.draw(s,renderer,tools.time_stopped()?display::BlurMode::off:settings.blur_mode,alpha,
                                  !moving && pointer_visible?&cursor:nullptr);
        s.panel.radio=radio_text;
        if(s.panel.screen!=blur_screen || s.flight.view_mode!=blur_view || tools.camera_active()!=blur_free_camera) {frontend_blur.reset();blur_screen=s.panel.screen;blur_view=s.flight.view_mode;blur_free_camera=tools.camera_active();}
        const auto blur_rect=renderer.layout_for(s.scenario.cinematic).output;
        frontend_blur.composite(blur_rect.x,blur_rect.y,blur_rect.w,blur_rect.h,s.fields,settings.blur_mode==display::BlurMode::original && s.panel.screen==Screen::flight && !(menu && menu->active()) && !s.scenario.cinematic,s.panel.camera_shake.blur_shock);
        // [Overlay] ShowFPS counts and shows flight only, as the first game counts gameplay only.
        const bool counted=s.panel.screen==Screen::flight && !s.scenario.cinematic && !(menu && menu->active());
        if(settings.show_fps && counted && !tools.hud_hidden())renderer.fps_counter(fps.label());
        if(!monitor.active() && pointer_visible && (s.panel.screen!=Screen::flight || tools.owns_pointer()))renderer.pointer(pointer_x,pointer_y);
        audio.draw_subtitles(window.get());
        if(play_entry && !captured_entry && options.mission_captures && s.scenario.entry==Scenario::Entry::none &&
           s.panel.screen==Screen::flight && !s.scenario.scriptedView() && s.flight.view_mode==2) {
            fs::create_directories(*options.mission_captures);
            renderer.capture(*options.mission_captures/(debug_host.kind+"-"+std::to_string(debug_host.number)+"-first-controllable.ppm"));
            captured_entry=true;
        }
        frame_parts::mark(frame_parts::Part::post);
        const auto swap_start=Clock::now();
        crash_operation("buffer swap");
        SDL_GL_SwapWindow(window.get());
        const auto swapped=Clock::now();
        if(deferred && frames==0)std::cerr<<"[loading] first flight swap at clock "<<s.scenario.source_clock()
            <<" fields "<<s.panel.elapsed_fields<<'\n';
        if(monitor.animating())next_camera=start+std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double>(1.0/(refresh>=24 && refresh<=1000?refresh:60)));
        const auto queued=queue.after_swap(frames,seconds(start));
        record_finished(queued.finished,counted);
        if(counted){unfinished_total+=std::uint64_t(queued.unfinished);++unfinished_frames;}
        const auto presented=Clock::now();
        const double present=seconds(presented);
        pacer.presented(present);
        // Whole milliseconds of the time the frame log records (microsecond resolution).
        fps.presented(counted,std::uint64_t(std::llround(present*1e6))/1000);
        if(counted && previous_counted && previous_present>=0)flight_times.add(present-previous_present);
        previous_present=present;previous_counted=counted;
        if(frame_log) {
            FrameLog::Row row;
            row.frame=frames;row.field=s.fields;
            row.screen=s.scenario.cinematic?"movie":s.panel.screen==Screen::flight?"flight":s.panel.screen==Screen::briefing?"briefing":
                       s.panel.screen==Screen::training?"tutorial":s.panel.screen==Screen::pause?"pause":"result";
            row.start=seconds(start);row.present=present;
            row.draw=std::chrono::duration<double>(swap_start-start).count();
            row.swap=std::chrono::duration<double>(swapped-swap_start).count();
            row.queue_wait=queued.waited;row.unfinished=queued.unfinished;
            if(!queued.finished.empty()) {
                row.finished_frame=std::int64_t(queued.finished.back().frame);
                row.finished_latency=queued.finished.back().finished-queued.finished.back().start;
            }
            row.blend_time=shown;row.alpha=alpha;row.blended=blended;row.field_late=field_late;
            row.pacing=moving?FramePacer::name(pacer.mode()):"field";row.refresh_hz=refresh;
            row.counter_tenths=settings.show_fps && fps.ready()?fps.tenths():0;
            const auto city=renderer.take_city_stats();
            row.city_triangles=city.triangles;row.city_colour_bytes=city.colour_bytes;row.city_draws=city.draws;
            const auto shadow=renderer.take_shadow_stats();
            row.shadow_casters=shadow.casters;row.shadow_groups=shadow.groups;row.shadow_receivers=shadow.receivers;
            row.shadow_draws=shadow.draws;row.shadow_culled=shadow.culled;
            row.parts=frame_parts::take();
            row.surface_state=renderer.surface_state();
            renderer.take_world_gpu(row.world_gpu_ms,row.world_gpu_state);
            frame_log->write(row);
        }
        ++frames;
        // A tutorial, menu or pause redraws at field rate. At a lower
        // flight cap, carrying those deadlines into flight can suppress
        // every swap for the whole opening call. Rebase only the pilot's
        // presentation deadline. Leave next (simulation) and audio intact.
        if(!moving && s1_enabled())next_frame=now;
        else if(frame_interval>Clock::duration::zero())next_frame=std::max(next_frame+frame_interval,now);
    }
    const double total=std::chrono::duration<double>(Clock::now()-started).count();
    if(total>0)std::cerr<<"[frame-rate] "<<frames<<" frames and "<<fields_run-frontend_ticks<<" fields in "<<total<<" s: "
                        <<frames/total<<" frames and "<<(fields_run-frontend_ticks)/total<<" fields a second\n";
    if(const auto t=flight_times.summary();t.frames) {
        std::ostringstream line;
        line<<std::fixed<<"[frame-rate] flight frame times: median "<<std::setprecision(2)<<t.median*1000<<" ms ("
            <<std::setprecision(1)<<1/t.median<<" a second), 99th percentile "<<std::setprecision(2)<<t.p99*1000
            <<" ms, longest "<<std::setprecision(1)<<t.longest*1000<<" ms, "<<t.hitches<<" of "<<t.frames
            <<" over twice the median; blend times from "<<(smooth?FramePacer::name(pacer.mode()):"fields");
        if(pacer.locked())line<<" ("<<std::setprecision(2)<<1/pacer.period()<<" Hz tracked)";
        std::cerr<<line.str()<<'\n';
    }
    if(const auto t=finish_times.summary();t.frames && unfinished_frames) {
        std::ostringstream line;
        line<<std::fixed<<"[frame-rate] frame queue "<<describe_frame_queue(queue.limit())<<": drawing start to GPU finish median "
            <<std::setprecision(1)<<t.median*1000<<" ms, 99th percentile "<<t.p99*1000<<" ms; "<<std::setprecision(2)
            <<double(unfinished_total)/double(unfinished_frames)<<" frames unfinished after each swap on average";
        std::cerr<<line.str()<<'\n';
    }
    s.report(std::cout);return 0;
}
}
#if !defined(_WIN32) || defined(GPED_WINDOWS_PLAYER)
namespace {
bool player_query(int argc,char** argv,bool custom) {
    if(argc==2 && std::string_view(argv[1])=="--gped-capabilities") {
        player_capabilities(custom);
        return true;
    }
    if(argc==2 && std::string_view(argv[1])=="--gped-graphics-version") {std::cout<<"1\n";return true;}
    // Construction projects are lowered into the existing world, road and sector
    // streams by the matched importer. Older toolchains must reject v3 at load.
    if(argc==2 && std::string_view(argv[1])=="--gped-terrain-version") {std::cout<<"3\n";return true;}
    if(argc==2 && std::string_view(argv[1])=="--custom-map-version") {
        std::cout<<"2\n";
        return true;
    }
    return false;
}
}

int woj::mission::custom_entry(int argc,char** argv) {
    if(player_query(argc,argv,true))return 0;
    try {
        if(argc==3 && std::string_view(argv[1])=="--gped-probe-seams")return probe_connections(fs::u8path(argv[2]));
#ifndef _WIN32
        if(argc>1 && std::string_view(argv[1])=="--gped-preview")return live_preview(argc,argv);
#endif
        // Only the private launch shape and bounded verification options.
        // Check the raw arguments before the general parser can interpret them.
        int i=1;
        while(i<argc-4) {
            const std::string_view flag(argv[i++]);
            if(flag=="--windowed")continue;
            if(flag=="--config" || flag=="--resolution" || flag=="--blur-mode" ||
               flag=="--controls-log" || flag=="--frame-log") {++i;continue;}
            throw std::runtime_error("Unsupported GPed option. Use F5 in GPed.");
        }
        if(i!=argc-4 || std::string_view(argv[i+1])!="flight" || !fs::u8path(argv[i]).is_absolute())
            throw std::runtime_error("Use F5 in GPed to start a custom mission.");
        LaunchOptions options;
        auto args=parse_options(argc,argv,options);
        if(!options.config || args.size()!=4)throw std::runtime_error("Missing private GPed configuration");
#ifdef _WIN32
        s1_init();
#endif
        const auto kind=check_gped_session(fs::u8path(args[0]),*options.config);
        frame_parts::configure();
        return run_flight(options,args,kind);
    }
    catch(const WindowClosed&) {return 0;}
    catch(const std::exception& error) {std::cerr<<"GPed Custom Player: "<<error.what()<<"\n";return 1;}
}

#endif

int woj::mission::campaign_entry(int argc,char** argv) {
#if !defined(_WIN32) || defined(GPED_WINDOWS_PLAYER)
    if(player_query(argc,argv,false))return 0;
#endif
    try {
#ifndef _WIN32
        if(argc==3 && std::string_view(argv[1])=="--gped-probe-seams")return probe_connections(fs::u8path(argv[2]));
#endif
        s1_init();
        return run(argc,argv);
    }
#ifdef _WIN32
    catch(const woj::platform::RouteComplete& route){
        try{return int(woj::platform::python(route.words,{},{}));}
        catch(const std::exception& error){log_fatal_error(error.what());std::cerr<<error.what()<<'\n';return 1;}
    }
#endif
    catch (const WindowClosed&) {return 0;}
    catch (const std::exception& error) {log_fatal_error(error.what());std::cerr<<"Weapons of Justice: "<<error.what()<<"\n";return 1;}
}
