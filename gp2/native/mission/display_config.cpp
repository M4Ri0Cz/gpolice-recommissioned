#include "display_config.hpp"
#include "../../../shared/opengl_version.h"
#include "config_template.hpp"
#include "controls_config.hpp"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include "platform/windows_host_file.hpp"
#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace woj::display {
namespace fs=std::filesystem;
namespace {
std::string lower(std::string_view text) {
    std::string out(text);
    for(auto& c:out)c=char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
bool blank(char c) {return c==' ' || c=='\t';}
std::string_view trim(std::string_view s) {
    while(!s.empty() && (blank(s.front()) || s.front()=='\r'))s.remove_prefix(1);
    while(!s.empty() && (blank(s.back()) || s.back()=='\r'))s.remove_suffix(1);
    return s;
}

enum class Kind { integer, boolean, choice, fov, frame_rate, frame_queue };
struct Key { const char* section; const char* key; Kind kind; int low, high; const char* choices; const char* fallback; };
// The schema. `fallback` describes what an invalid value becomes.
constexpr Key keys[]={
    {"Audio","MusicVolume",Kind::integer,0,8,"","5"},
    {"Audio","SfxVolume",Kind::integer,0,8,"","6"},
    {"Audio","SpeechVolume",Kind::integer,0,8,"","5"},
    {"Audio","RemasteredSound",Kind::boolean,0,1,"","true"},
    {"Audio","SoundMode",Kind::choice,0,0,"mono|stereo|dolby","stereo"},
    {"Game","BlurMode",Kind::boolean,0,1,"","original"}, // schema-1 legacy alias
    {"Graphics","BlurMode",Kind::choice,0,0,"off|original|remastered","remastered"},
    {"Graphics","BlurIntensity",Kind::integer,min_blur_intensity,max_blur_intensity,"","100"},
    {"Gameplay","CivilianShipCollisions",Kind::boolean,0,1,"","true"},
    {"Game","CommsText",Kind::boolean,0,1,"","true"},
    {"Subtitles","Enabled",Kind::boolean,0,1,"","false"},
    {"Subtitles","Size",Kind::choice,0,0,"small|medium|large","medium"},
    {"Subtitles","Background",Kind::choice,0,0,"0|50|75|100","75"},
    {"Subtitles","Speakers",Kind::boolean,0,1,"","true"},
    {"Display","ScreenOffsetX",Kind::integer,-10,10,"","0"},
    {"Display","ScreenOffsetY",Kind::integer,-10,10,"","0"},
    {"Config","Version",Kind::integer,1,999,"","version 1"},
    {"Native","Renderer",Kind::choice,0,0,"opengl","opengl"},
    {"Native","OpenGLVersion",Kind::choice,0,0,GP_OPENGL_VERSIONS,"auto"},
    {"Display","ResolutionMode",Kind::choice,0,0,"desktop|fixed","desktop"},
    {"Display","Width",Kind::integer,min_width,max_dimension,"","Desktop resolution"},
    {"Display","Height",Kind::integer,min_height,max_dimension,"","Desktop resolution"},
    {"Display","Fullscreen",Kind::boolean,0,1,"","true"},
    {"Display","AspectRatio",Kind::choice,0,0,"auto|4:3","auto"},
    {"Display","Monitor",Kind::integer,0,max_monitor,"","0"},
    {"Display","GameplayView",Kind::choice,0,0,"auto|4:3","auto"},
    {"Display","Cockpit",Kind::choice,0,0,"completed|original","completed"},
    {"Camera","FOVDegrees",Kind::fov,min_fov,max_fov,"","80"},
    {"Camera","ViewDepth",Kind::choice,0,0,"original|further|furthest","further"},
    {"Camera","UnlockedDrawDistance",Kind::boolean,0,1,"","false"},
    {"Camera","UnlockedDistanceUnits",Kind::integer,min_unlocked_distance,max_unlocked_distance,"","8388608"},
    {"Camera","ExtendCivilianRange",Kind::boolean,0,1,"","true"},
    {"HUD","HDInstruments",Kind::boolean,0,1,"","true"},
    {"HUD","PhosphorIntensity",Kind::integer,0,100,"","75"},
    {"HUD","LineWidth",Kind::choice,0,0,"scaled|thin","scaled"},
    {"Graphics","VSyncMode",Kind::choice,0,0,"off|on","off"},
    {"Graphics","AntiAliasing",Kind::choice,0,0,"off|smaa|msaa2|msaa4","smaa"},
    {"Graphics","TextureFilteringMode",Kind::choice,0,0,
     "nearest|bilinear-original|bilinear-sharp|trilinear|anisotropic2|anisotropic4","trilinear"},
    {"Graphics","FrameRate",Kind::frame_rate,min_frame_rate,max_frame_rate,"","uncapped"},
    {"Graphics","FrameQueue",Kind::frame_queue,1,max_frame_queue,"","1"},
    {"Graphics","FullDetail",Kind::boolean,0,1,"","true"},
    {"Graphics","TrafficDensity",Kind::choice,0,0,"low|medium|high","high"},
    {"Graphics","Haze",Kind::choice,0,0,"off|original|atmospheric","original"},
    {"Graphics","Effects",Kind::choice,0,0,"original|low|medium|high","medium"},
    {"Graphics","GammaCorrection",Kind::choice,0,0,"-4|-3|-2|-1|normal|+1|+2|+3|+4|+5|+6|+7|+8|+9|+10","normal"},
    {"Graphics","HazeStrength",Kind::integer,min_haze_strength,max_haze_strength,"","213"},
    {"Graphics","HDMenuFonts",Kind::boolean,0,1,"","true"},
    {"HUD","HDFonts",Kind::boolean,0,1,"","true"},
    {"CRT","Enabled",Kind::boolean,0,1,"","true"},
    {"Overlay","ShowFPS",Kind::boolean,0,1,"","true"},
    {"Shadows","Setting",Kind::integer,0,5,"","5"},
    {"Shadows","DrawDistancePercent",Kind::integer,0,100,"","100"},
    {"Shadows","OpacityPercent",Kind::integer,0,100,"","70"},
    {"Shadows","SoftnessPixels",Kind::integer,0,512,"","0"},
    // Hidden: not in the template. docs/SHADOWS.md#retired-soft-shadows.
    {"Shadows","EnableAbandonedSoftShadows",Kind::boolean,0,1,"","false"},
    {"Bloom","Enabled",Kind::boolean,0,1,"","true"},
    {"Bloom","Strength",Kind::integer,min_bloom_strength,max_bloom_strength,"","35"},
};
// Value tables shared by the INI, the command line and saving.
constexpr const char* blur_names[]={"off","original","remastered"};
constexpr const char* antialiasing_names[]={"off","smaa","msaa2","msaa4"};
constexpr const char* filtering_names[]={"nearest","bilinear-original","bilinear-sharp","trilinear","anisotropic2","anisotropic4"};
constexpr const char* view_depth_names[]={"original","further","furthest"};
constexpr const char* traffic_density_names[]={"low","medium","high"};
constexpr const char* gamma_names[]={"-4","-3","-2","-1","normal","+1","+2","+3","+4","+5","+6","+7","+8","+9","+10"};
constexpr const char* haze_names[]={"off","original","atmospheric"};
constexpr const char* effects_names[]={"original","low","medium","high"};
// The first game's original PC depths. The PAL sequel has a single original
// depth, so a value copied from that game's INI reads as `original`.
bool first_game_depth(std::string_view value) {
    const auto v=lower(value);
    return v=="near" || v=="mid" || v=="far" || v=="very-far";
}
template<class Enum,std::size_t N>
std::optional<Enum> named(std::string_view value,const char* const (&names)[N]) {
    const auto v=lower(value);
    for(std::size_t i=0;i<N;++i)if(v==names[i])return Enum(i);
    return std::nullopt;
}
std::optional<bool> parse_switch(std::string_view value) {
    const auto v=lower(value);
    if(v=="on")return true;
    if(v=="off")return false;
    return std::nullopt;
}
const Key* find_key(std::string_view section,std::string_view key) {
    for(const auto& k:keys)
        if(lower(section)==lower(k.section) && lower(key)==lower(k.key))return &k;
    return nullptr;
}
bool known_section(std::string_view section) {
    for(const auto& k:keys)if(lower(section)==lower(k.section))return true;
    return controls::controls_section(section);
}

struct Line {
    enum Type { blank, comment, header, entry, other } type=blank;
    std::size_t begin=0, end=0, next=0;     // content [begin,end); next line starts at `next`
    std::string section;                    // current section name as written
    bool header_ok=true;
    std::string key;
    std::size_t value_begin=0, value_end=0; // value without any inline comment
};
std::size_t content_start(std::string_view text) {
    return text.substr(0,3)=="\xEF\xBB\xBF" ? 3 : 0;
}
std::vector<Line> scan(std::string_view text) {
    std::vector<Line> lines;
    std::string section;
    for(std::size_t at=content_start(text);at<text.size();) {
        Line line;line.begin=at;
        std::size_t newline=text.find('\n',at);
        line.next=newline==std::string_view::npos ? text.size() : newline+1;
        line.end=newline==std::string_view::npos ? text.size() : newline;
        if(line.end>line.begin && text[line.end-1]=='\r')--line.end;
        const auto content=trim(text.substr(line.begin,line.end-line.begin));
        if(content.empty())line.type=Line::blank;
        else if(content.front()==';' || content.front()=='#')line.type=Line::comment;
        else if(content.front()=='[') {
            line.type=Line::header;
            line.header_ok=content.back()==']';
            section=std::string(trim(content.substr(1,content.size()-(line.header_ok?2:1))));
        } else {
            const auto raw=text.substr(line.begin,line.end-line.begin);
            const auto equals=raw.find('=');
            if(equals==std::string_view::npos)line.type=Line::other;
            else {
                line.type=Line::entry;
                line.key=std::string(trim(raw.substr(0,equals)));
                std::size_t v=equals+1;
                while(v<raw.size() && blank(raw[v]))++v;
                std::size_t e=v;
                // A ';' or '#' at the start of a value or after whitespace begins a comment.
                for(;e<raw.size();++e)
                    if((raw[e]==';' || raw[e]=='#') && (e==v || blank(raw[e-1])))break;
                while(e>v && blank(raw[e-1]))--e;
                line.value_begin=line.begin+v;line.value_end=line.begin+e;
            }
        }
        line.section=section;
        lines.push_back(line);
        at=line.next;
        if(newline==std::string_view::npos)break;
    }
    return lines;
}
std::optional<int> parse_int(std::string_view value,int low,int high) {
    if(value.empty() || value.size()>9)return std::nullopt;
    const auto digits=low<0 && value.front()=='-'?value.substr(1):value;
    if(digits.empty() || !std::all_of(digits.begin(),digits.end(),[](char c){return c>='0' && c<='9';}))return std::nullopt;
    const int parsed=std::atoi(std::string(value).c_str());
    if(parsed<low || parsed>high)return std::nullopt;
    return parsed;
}
std::optional<bool> parse_bool(std::string_view value) {
    const auto v=lower(value);
    if(v=="true" || v=="on" || v=="yes" || v=="1")return true;
    if(v=="false" || v=="off" || v=="no" || v=="0")return false;
    return std::nullopt;
}
// original | uncapped | vrr | 30..1000 frames a second.
std::optional<int> parse_frame_rate_value(std::string_view value) {
    const auto v=lower(trim(value));
    if(v=="original")return frame_rate_original;
    if(v=="uncapped")return frame_rate_uncapped;
    if(v=="vrr")return frame_rate_vrr;
    return parse_int(v,min_frame_rate,max_frame_rate);
}
// driver | 1..3 frames.
std::optional<int> parse_frame_queue_value(std::string_view value) {
    const auto v=lower(trim(value));
    if(v=="driver")return frame_queue_driver;
    return parse_int(v,1,max_frame_queue);
}
std::string allowed(const Key& k) {
    if(k.kind==Kind::boolean)return "true or false";
    if(k.kind==Kind::integer)return "a whole number from "+std::to_string(k.low)+" to "+std::to_string(k.high);
    if(k.kind==Kind::fov)return "original or a whole number from "+std::to_string(k.low)+" to "+std::to_string(k.high);
    if(k.kind==Kind::frame_queue)return "driver or a whole number from 1 to "+std::to_string(k.high);
    if(k.kind==Kind::frame_rate)return "original, uncapped, vrr or a whole number from "+std::to_string(k.low)+" to "+std::to_string(k.high);
    std::string out=k.choices;std::replace(out.begin(),out.end(),'|',',');
    return "one of "+out;
}
} // namespace

std::vector<IniEntry> ini_entries(std::string_view text) {
    std::vector<IniEntry> out;
    const auto lines=scan(text);
    for(std::size_t i=0;i<lines.size();++i) {
        const auto& l=lines[i];
        if(l.type!=Line::entry || l.section.empty())continue;
        out.push_back({int(i)+1,l.section,l.key,std::string(text.substr(l.value_begin,l.value_end-l.value_begin))});
    }
    return out;
}

bool Settings::operator==(const Settings& o) const {
    return subtitles==o.subtitles && subtitle_speakers==o.subtitle_speakers &&
           subtitle_size==o.subtitle_size && subtitle_background==o.subtitle_background &&
           remastered_sound==o.remastered_sound && music_volume==o.music_volume && sfx_volume==o.sfx_volume && speech_volume==o.speech_volume && sound_mode==o.sound_mode && crt==o.crt && hd_menu_fonts==o.hd_menu_fonts && hd_hud_fonts==o.hd_hud_fonts && blur_mode==o.blur_mode && blur_intensity==o.blur_intensity && comms_text==o.comms_text && civilian_ship_collisions==o.civilian_ship_collisions && screen_x==o.screen_x && screen_y==o.screen_y && resolution==o.resolution && width==o.width && height==o.height && fullscreen==o.fullscreen &&
           aspect==o.aspect && monitor==o.monitor && hud_lines==o.hud_lines &&
           hd_instruments==o.hd_instruments && phosphor_intensity==o.phosphor_intensity &&
           gameplay_view==o.gameplay_view && cockpit==o.cockpit && fov_degrees==o.fov_degrees &&
           vsync==o.vsync && antialiasing==o.antialiasing && filtering==o.filtering && frame_rate==o.frame_rate && frame_queue==o.frame_queue && show_fps==o.show_fps &&
           view_depth==o.view_depth && unlocked_draw_distance==o.unlocked_draw_distance && unlocked_distance_units==o.unlocked_distance_units &&
           extend_civilian_range==o.extend_civilian_range && full_detail==o.full_detail &&
           traffic_density==o.traffic_density && gamma==o.gamma && haze==o.haze && haze_strength==o.haze_strength && effects==o.effects &&
           shadows==o.shadows && shadow_distance==o.shadow_distance && shadow_opacity==o.shadow_opacity && shadow_softness==o.shadow_softness &&
           abandoned_soft_shadows==o.abandoned_soft_shadows &&
           bloom==o.bloom && bloom_strength==o.bloom_strength;
}
Settings source99_presentation() {
    Settings s;s.blur_mode=BlurMode::off;s.crt=false;
    s.resolution=ResolutionMode::fixed;s.width=960;s.height=720;s.fullscreen=false;
    s.aspect=AspectRatio::original;s.hud_lines=HudLines::thin;s.hd_instruments=false;
    s.gameplay_view=GameplayView::original;
    s.cockpit=Cockpit::original;
    s.fov_degrees=0;
    s.vsync=false;s.antialiasing=AntiAliasing::off;s.filtering=TextureFiltering::nearest;
    s.frame_rate=frame_rate_original;
    s.frame_queue=frame_queue_driver;
    s.show_fps=false;
    s.view_depth=ViewDepth::original;s.unlocked_draw_distance=false;s.extend_civilian_range=false;
    s.full_detail=false;
    s.shadows=0;
    s.bloom=false;
    s.effects=Effects::original;
    return s;
}

Parsed parse(std::string_view text) {
    Parsed out;
    Settings& s=out.settings;
    std::map<std::string,int> seen;
    bool size_invalid=false;
    std::optional<BlurMode> legacy_blur;
    auto problem=[&](int line,std::string message){out.problems.push_back({line,std::move(message)});};
    const auto lines=scan(text);
    for(std::size_t i=0;i<lines.size();++i) {
        const auto& line=lines[i];
        const int number=int(i)+1;
        if(line.type==Line::header) {
            if(!line.header_ok)problem(number,"section header is missing its closing ']'");
            if(!known_section(line.section))
                problem(number,"unknown section ["+line.section+"]; its settings are ignored");
            continue;
        }
        if(line.type==Line::other) {problem(number,"expected 'Key = Value' or a [Section] header; line ignored");continue;}
        if(line.type!=Line::entry)continue;
        if(line.section.empty()) {problem(number,"setting '"+line.key+"' is outside a section; ignored");continue;}
        if(!known_section(line.section) || controls::controls_section(line.section) ||
           controls::controls_key(line.section,line.key))continue;
        const Key* key=find_key(line.section,line.key);
        if(!key) {problem(number,"unknown setting ["+line.section+"] "+line.key+"; ignored");continue;}
        const std::string id=std::string(key->section)+"."+key->key;
        if(const auto previous=seen.find(id);previous!=seen.end()) {
            problem(number,"duplicate ["+std::string(key->section)+"] "+key->key+"; the value on line "+
                    std::to_string(previous->second)+" is used");
            continue;
        }
        seen[id]=number;
        const auto value=text.substr(line.value_begin,line.value_end-line.value_begin);
        const std::string name="["+std::string(key->section)+"] "+key->key+"="+std::string(value);
        auto invalid=[&]{problem(number,name+" is not "+allowed(*key)+"; using "+key->fallback);};
        if(id=="Audio.MusicVolume" || id=="Audio.SfxVolume" || id=="Audio.SpeechVolume" || id=="Display.ScreenOffsetX" || id=="Display.ScreenOffsetY") {
            int* target=id=="Audio.MusicVolume"?&s.music_volume:id=="Audio.SfxVolume"?&s.sfx_volume:id=="Audio.SpeechVolume"?&s.speech_volume:id=="Display.ScreenOffsetX"?&s.screen_x:&s.screen_y;
            if(const auto v=parse_int(value,key->low,key->high))*target=*v;else invalid();
        } else if(id=="Audio.RemasteredSound") {
            if(const auto v=parse_bool(value))s.remastered_sound=*v;else invalid();
        } else if(id=="Audio.SoundMode") {
            const auto v=lower(value);if(v=="mono")s.sound_mode=0;else if(v=="stereo")s.sound_mode=1;else if(v=="dolby")s.sound_mode=2;else invalid();
        } else if(id=="Game.BlurMode") {
            if(const auto v=parse_bool(value))legacy_blur=*v?BlurMode::original:BlurMode::off;
            else {legacy_blur=BlurMode::original;invalid();}
        } else if(id=="Graphics.BlurMode") {
            if(const auto v=named<BlurMode>(value,blur_names))s.blur_mode=*v;else invalid();
        } else if(id=="Graphics.BlurIntensity") {
            if(const auto v=parse_int(value,key->low,key->high))s.blur_intensity=*v;
            else invalid();
        } else if(id=="Gameplay.CivilianShipCollisions") {
            if(const auto v=parse_bool(value))s.civilian_ship_collisions=*v;else invalid();
        } else if(id=="Game.CommsText") {
            if(const auto v=parse_bool(value))s.comms_text=*v;else invalid();
        } else if(id=="Subtitles.Enabled" || id=="Subtitles.Speakers") {
            if(const auto v=parse_bool(value))(id=="Subtitles.Enabled"?s.subtitles:s.subtitle_speakers)=*v;
            else invalid();
        } else if(id=="Subtitles.Size") {
            if(const auto v=named<int>(value,subtitle_sizes))s.subtitle_size=*v;
            else invalid();
        } else if(id=="Subtitles.Background") {
            const auto v=parse_int(value,0,100);
            if(v && std::find(std::begin(subtitle_backgrounds),std::end(subtitle_backgrounds),*v)!=std::end(subtitle_backgrounds))
                s.subtitle_background=*v;
            else invalid();
        } else if(id=="Config.Version") {
            if(const auto v=parse_int(value,1,999))out.version=*v;
            else invalid();
        } else if(id=="Native.Renderer") {
            if(lower(value)!="opengl")invalid();
        } else if(id=="Native.OpenGLVersion") {
            const int version=gp_gl_version_parse(lower(value).c_str());
            if(version<0)invalid();else s.opengl_version=version;
        } else if(id=="Display.ResolutionMode") {
            const auto v=lower(value);
            if(v=="desktop")s.resolution=ResolutionMode::desktop;
            else if(v=="fixed")s.resolution=ResolutionMode::fixed;
            else invalid();
        } else if(id=="Display.Width" || id=="Display.Height") {
            if(const auto v=parse_int(value,key->low,key->high))(id=="Display.Width"?s.width:s.height)=*v;
            else {problem(number,name+" is not "+allowed(*key));size_invalid=true;}
        } else if(id=="Display.Fullscreen") {
            if(const auto v=parse_bool(value))s.fullscreen=*v;
            else invalid();
        } else if(id=="Display.AspectRatio") {
            const auto v=lower(value);
            if(v=="auto")s.aspect=AspectRatio::automatic;
            else if(v=="4:3")s.aspect=AspectRatio::original;
            else invalid();
        } else if(id=="Display.Monitor") {
            if(const auto v=parse_int(value,key->low,key->high))s.monitor=*v;
            else invalid();
        } else if(id=="Display.GameplayView") {
            const auto v=lower(value);
            if(v=="auto")s.gameplay_view=GameplayView::automatic;
            else if(v=="4:3")s.gameplay_view=GameplayView::original;
            else invalid();
        } else if(id=="Display.Cockpit") {
            const auto v=lower(value);
            if(v=="completed")s.cockpit=Cockpit::completed;
            else if(v=="original")s.cockpit=Cockpit::original;
            else invalid();
        } else if(id=="Camera.FOVDegrees") {
            if(lower(value)=="original")s.fov_degrees=0;
            else if(const auto v=parse_int(value,key->low,key->high))s.fov_degrees=*v;
            else if(const auto old=parse_int(value,key->high+1,100)) {
                // The first game reads its older 91..100 values as 90.
                s.fov_degrees=key->high;
                problem(number,name+" is above "+std::to_string(key->high)+"; using "+std::to_string(key->high));
            } else invalid();
        } else if(id=="Camera.ViewDepth") {
            if(const auto v=named<ViewDepth>(value,view_depth_names))s.view_depth=*v;
            else if(first_game_depth(value)) {
                s.view_depth=ViewDepth::original;
                problem(number,name+" is one of the first game's PC depths; this game has one original depth, so using original");
            } else invalid();
        } else if(id=="Camera.UnlockedDrawDistance") {
            if(const auto v=parse_bool(value))s.unlocked_draw_distance=*v;
            else invalid();
        } else if(id=="Shadows.Setting") {
            if(const auto v=parse_int(value,key->low,key->high))s.shadows=*v;
            else invalid();
        } else if(id=="Shadows.DrawDistancePercent") {
            if(const auto v=parse_int(value,key->low,key->high))s.shadow_distance=*v;
            else invalid();
        } else if(id=="Shadows.OpacityPercent") {
            if(const auto v=parse_int(value,key->low,key->high))s.shadow_opacity=*v;
            else invalid();
        } else if(id=="Shadows.SoftnessPixels") {
            if(const auto v=parse_int(value,key->low,key->high))s.shadow_softness=*v;
            else invalid();
        } else if(id=="Shadows.EnableAbandonedSoftShadows") {
            if(const auto v=parse_bool(value))s.abandoned_soft_shadows=*v;
            else invalid();
        } else if(id=="Bloom.Enabled") {
            if(const auto v=parse_bool(value))s.bloom=*v;
            else invalid();
        } else if(id=="Bloom.Strength") {
            if(const auto v=parse_int(value,key->low,key->high))s.bloom_strength=*v;
            else invalid();
        } else if(id=="Graphics.GammaCorrection") {
            if(const auto v=named<int>(value,gamma_names))s.gamma=*v-4;
            else invalid();
        } else if(id=="Graphics.HazeStrength") {
            if(const auto v=parse_int(value,key->low,key->high))s.haze_strength=*v;
            else invalid();
        } else if(id=="Graphics.Effects") {
            if(const auto v=named<Effects>(value,effects_names))s.effects=*v;else invalid();
        } else if(id=="Graphics.Haze") {
            if(const auto v=named<Haze>(value,haze_names))s.haze=*v;
            else invalid();
        } else if(id=="Graphics.TrafficDensity") {
            if(const auto v=named<TrafficDensity>(value,traffic_density_names))s.traffic_density=*v;
            else invalid();
        } else if(id=="Graphics.FullDetail") {
            if(const auto v=parse_bool(value))s.full_detail=*v;
            else invalid();
        } else if(id=="Camera.ExtendCivilianRange") {
            if(const auto v=parse_bool(value))s.extend_civilian_range=*v;
            else invalid();
        } else if(id=="Camera.UnlockedDistanceUnits") {
            if(const auto v=parse_int(value,key->low,key->high))s.unlocked_distance_units=*v;
            else invalid();
        } else if(id=="HUD.HDInstruments") {
            if(const auto v=parse_bool(value))s.hd_instruments=*v;else invalid();
        } else if(id=="HUD.PhosphorIntensity") {
            if(const auto v=parse_int(value,key->low,key->high))s.phosphor_intensity=*v;else invalid();
        } else if(id=="HUD.LineWidth") {
            const auto v=lower(value);
            if(v=="scaled")s.hud_lines=HudLines::scaled;
            else if(v=="thin")s.hud_lines=HudLines::thin;
            else invalid();
        } else if(id=="Graphics.VSyncMode") {
            if(const auto v=parse_switch(value))s.vsync=*v;
            else invalid();
        } else if(id=="Graphics.AntiAliasing") {
            if(const auto v=named<AntiAliasing>(value,antialiasing_names))s.antialiasing=*v;
            else invalid();
        } else if(id=="Graphics.TextureFilteringMode") {
            if(const auto v=named<TextureFiltering>(value,filtering_names))s.filtering=*v;
            else invalid();
        } else if(id=="Graphics.FrameRate") {
            if(const auto v=parse_frame_rate_value(value))s.frame_rate=*v;
            else invalid();
        } else if(id=="Graphics.FrameQueue") {
            if(const auto v=parse_frame_queue_value(value))s.frame_queue=*v;
            else invalid();
        } else if(id=="Graphics.HDMenuFonts" || id=="HUD.HDFonts") {
            if(const auto v=parse_bool(value))(id=="HUD.HDFonts"?s.hd_hud_fonts:s.hd_menu_fonts)=*v;else invalid();
        } else if(id=="CRT.Enabled") {
            if(const auto v=parse_bool(value))s.crt=*v;else invalid();
        } else if(id=="Overlay.ShowFPS") {
            if(const auto v=parse_bool(value))s.show_fps=*v;
            else invalid();
        }
    }
    if(legacy_blur && !seen.count("Graphics.BlurMode"))s.blur_mode=*legacy_blur;
    if(size_invalid) {
        const Settings defaults;
        s.width=defaults.width;s.height=defaults.height;
        if(s.resolution==ResolutionMode::fixed) {
            s.resolution=ResolutionMode::desktop;
            problem(0,"the fixed resolution needs a valid Width and Height; using Desktop");
        }
    }
    if(out.version==0 && !seen.count("Config.Version"))
        problem(0,"[Config] Version is missing; reading the file as version 1");
    if(out.version>config_version) {
        out.supported=false;
        problem(0,"configuration version "+std::to_string(out.version)+" is newer than this game supports ("+
                std::to_string(config_version)+"); using built-in defaults and leaving the file unchanged");
        out.settings=Settings{};
    }
    return out;
}

bool Overrides::any() const {
    return resolution || width || height || fullscreen || aspect || monitor || hud_lines || hd_instruments || phosphor_intensity || gameplay_view || cockpit || fov_degrees ||
           vsync || blur_mode || blur_intensity || antialiasing || filtering || frame_rate || frame_queue || show_fps || crt ||
           view_depth || unlocked_draw_distance || unlocked_distance_units || extend_civilian_range || full_detail || traffic_density || haze || haze_strength || effects || gamma ||
           shadows || shadow_distance || shadow_opacity || shadow_softness || bloom || bloom_strength;
}
void apply(Settings& s,const Overrides& o) {
    if(o.resolution)s.resolution=*o.resolution;
    if(o.width)s.width=*o.width;
    if(o.height)s.height=*o.height;
    if(o.fullscreen)s.fullscreen=*o.fullscreen;
    if(o.aspect)s.aspect=*o.aspect;
    if(o.monitor)s.monitor=*o.monitor;
    if(o.hud_lines)s.hud_lines=*o.hud_lines;
    if(o.hd_instruments)s.hd_instruments=*o.hd_instruments;
    if(o.phosphor_intensity)s.phosphor_intensity=*o.phosphor_intensity;
    if(o.gameplay_view)s.gameplay_view=*o.gameplay_view;
    if(o.cockpit)s.cockpit=*o.cockpit;
    if(o.fov_degrees)s.fov_degrees=*o.fov_degrees;
    if(o.vsync)s.vsync=*o.vsync;
    if(o.blur_mode)s.blur_mode=*o.blur_mode;
    if(o.blur_intensity)s.blur_intensity=*o.blur_intensity;
    if(o.antialiasing)s.antialiasing=*o.antialiasing;
    if(o.filtering)s.filtering=*o.filtering;
    if(o.frame_rate)s.frame_rate=*o.frame_rate;
    if(o.frame_queue)s.frame_queue=*o.frame_queue;
    if(o.crt)s.crt=*o.crt;
    if(o.show_fps)s.show_fps=*o.show_fps;
    if(o.view_depth)s.view_depth=*o.view_depth;
    if(o.unlocked_draw_distance)s.unlocked_draw_distance=*o.unlocked_draw_distance;
    if(o.unlocked_distance_units)s.unlocked_distance_units=*o.unlocked_distance_units;
    if(o.extend_civilian_range)s.extend_civilian_range=*o.extend_civilian_range;
    if(o.full_detail)s.full_detail=*o.full_detail;
    if(o.traffic_density)s.traffic_density=*o.traffic_density;
    if(o.gamma)s.gamma=*o.gamma;
    if(o.haze)s.haze=*o.haze;
    if(o.effects)s.effects=*o.effects;
    if(o.haze_strength)s.haze_strength=*o.haze_strength;
    if(o.shadows)s.shadows=*o.shadows;
    if(o.shadow_distance)s.shadow_distance=*o.shadow_distance;
    if(o.shadow_opacity)s.shadow_opacity=*o.shadow_opacity;
    if(o.shadow_softness)s.shadow_softness=*o.shadow_softness;
    if(o.bloom)s.bloom=*o.bloom;
    if(o.bloom_strength)s.bloom_strength=*o.bloom_strength;
}
std::optional<std::string> parse_resolution(std::string_view text,Overrides& o) {
    const auto v=lower(trim(text));
    if(v=="desktop") {o.resolution=ResolutionMode::desktop;return std::nullopt;}
    const auto x=v.find('x');
    const auto w=x==std::string::npos?std::nullopt:parse_int(std::string_view(v).substr(0,x),min_width,max_dimension);
    const auto h=x==std::string::npos?std::nullopt:parse_int(std::string_view(v).substr(x+1),min_height,max_dimension);
    if(!w || !h)
        return "resolution must be 'desktop' or WIDTHxHEIGHT from 640x480 to 8192x8192, not '"+std::string(text)+"'";
    o.resolution=ResolutionMode::fixed;o.width=*w;o.height=*h;
    return std::nullopt;
}
std::optional<std::string> parse_aspect(std::string_view text,Overrides& o) {
    const auto v=lower(trim(text));
    if(v=="auto")o.aspect=AspectRatio::automatic;
    else if(v=="4:3")o.aspect=AspectRatio::original;
    else return "aspect ratio must be 'auto' or '4:3', not '"+std::string(text)+"'";
    return std::nullopt;
}
std::optional<std::string> parse_gameplay_view(std::string_view text,Overrides& o) {
    const auto v=lower(trim(text));
    if(v=="auto")o.gameplay_view=GameplayView::automatic;
    else if(v=="4:3")o.gameplay_view=GameplayView::original;
    else return "gameplay view must be 'auto' or '4:3', not '"+std::string(text)+"'";
    return std::nullopt;
}
std::optional<std::string> parse_cockpit(std::string_view text,Overrides& o) {
    const auto v=lower(trim(text));
    if(v=="completed")o.cockpit=Cockpit::completed;
    else if(v=="original")o.cockpit=Cockpit::original;
    else return "cockpit must be 'completed' or 'original', not '"+std::string(text)+"'";
    return std::nullopt;
}
std::optional<std::string> parse_fov(std::string_view text,Overrides& o) {
    const auto v=lower(trim(text));
    if(v=="original") {o.fov_degrees=0;return std::nullopt;}
    if(const auto d=parse_int(v,min_fov,max_fov)) {o.fov_degrees=*d;return std::nullopt;}
    return "FOV must be 'original' or a whole number of degrees from "+std::to_string(min_fov)+" to "+
           std::to_string(max_fov)+", not '"+std::string(text)+"'";
}
std::optional<std::string> parse_vsync(std::string_view text,Overrides& o) {
    const auto v=parse_switch(trim(text));
    if(!v)return "V-Sync must be 'off' or 'on', not '"+std::string(text)+"'";
    o.vsync=*v;
    return std::nullopt;
}
std::optional<std::string> parse_blur_mode(std::string_view text,Overrides& o) {
    if(auto v=named<BlurMode>(trim(text),blur_names))o.blur_mode=*v;
    else if(auto v=parse_bool(trim(text)))o.blur_mode=*v?BlurMode::original:BlurMode::off;
    else return "Blur Mode must be off, original or remastered";
    return std::nullopt;
}
std::optional<std::string> parse_antialiasing(std::string_view text,Overrides& o) {
    const auto v=named<AntiAliasing>(trim(text),antialiasing_names);
    if(!v)return "anti-aliasing must be 'off', 'smaa', 'msaa2' or 'msaa4', not '"+std::string(text)+"'";
    o.antialiasing=*v;
    return std::nullopt;
}
std::optional<std::string> parse_filtering(std::string_view text,Overrides& o) {
    const auto v=named<TextureFiltering>(trim(text),filtering_names);
    if(!v)return "texture filtering must be 'nearest', 'bilinear-original', 'bilinear-sharp', 'trilinear', "
                 "'anisotropic2' or 'anisotropic4', not '"+std::string(text)+"'";
    o.filtering=*v;
    return std::nullopt;
}
std::optional<std::string> parse_frame_rate(std::string_view text,Overrides& o) {
    const auto v=parse_frame_rate_value(text);
    if(!v)return "frame rate must be 'original', 'uncapped', 'vrr' or a whole number from "+std::to_string(min_frame_rate)+
                 " to "+std::to_string(max_frame_rate)+", not '"+std::string(text)+"'";
    o.frame_rate=*v;
    return std::nullopt;
}
std::optional<std::string> parse_frame_queue(std::string_view text,Overrides& o) {
    const auto v=parse_frame_queue_value(text);
    if(!v)return "frame queue must be 'driver' or a whole number from 1 to "+std::to_string(max_frame_queue)+
                 ", not '"+std::string(text)+"'";
    o.frame_queue=*v;
    return std::nullopt;
}
std::optional<std::string> parse_show_fps(std::string_view text,Overrides& o) {
    const auto v=parse_bool(trim(text));
    if(!v)return "the FPS counter must be 'true' or 'false', not '"+std::string(text)+"'";
    o.show_fps=*v;
    return std::nullopt;
}
std::optional<std::string> parse_view_depth(std::string_view text,Overrides& o) {
    const auto v=named<ViewDepth>(trim(text),view_depth_names);
    if(!v)return "view depth must be 'original', 'further' or 'furthest', not '"+std::string(text)+"'";
    o.view_depth=*v;
    return std::nullopt;
}
std::optional<std::string> parse_unlocked_draw_distance(std::string_view text,Overrides& o) {
    const auto v=parse_bool(trim(text));
    if(!v)return "the unlocked draw distance must be 'true' or 'false', not '"+std::string(text)+"'";
    o.unlocked_draw_distance=*v;
    return std::nullopt;
}
std::optional<std::string> parse_unlocked_distance_units(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),min_unlocked_distance,max_unlocked_distance);
    if(!v)return "the unlocked distance must be a whole number of units from "+std::to_string(min_unlocked_distance)+
                 " to "+std::to_string(max_unlocked_distance)+", not '"+std::string(text)+"'";
    o.unlocked_distance_units=*v;
    return std::nullopt;
}
std::optional<std::string> parse_extend_civilian_range(std::string_view text,Overrides& o) {
    const auto v=parse_bool(trim(text));
    if(!v)return "the civilian range must be 'true' or 'false', not '"+std::string(text)+"'";
    o.extend_civilian_range=*v;
    return std::nullopt;
}
std::optional<std::string> parse_full_detail(std::string_view text,Overrides& o) {
    const auto v=parse_bool(trim(text));
    if(!v)return "full detail must be 'true' or 'false', not '"+std::string(text)+"'";
    o.full_detail=*v;
    return std::nullopt;
}
std::optional<std::string> parse_traffic_density(std::string_view text,Overrides& o) {
    const auto v=named<TrafficDensity>(trim(text),traffic_density_names);
    if(!v)return "traffic density must be 'low', 'medium' or 'high', not '"+std::string(text)+"'";
    o.traffic_density=*v;
    return std::nullopt;
}
std::optional<std::string> parse_effects(std::string_view text,Overrides& o) {
    const auto v=named<Effects>(trim(text),effects_names);
    if(!v)return "effects must be 'original', 'low', 'medium' or 'high', not '"+std::string(text)+"'";
    o.effects=*v;
    return std::nullopt;
}
std::optional<std::string> parse_haze(std::string_view text,Overrides& o) {
    const auto v=named<Haze>(trim(text),haze_names);
    if(!v)return "haze must be 'off', 'original' or 'atmospheric', not '"+std::string(text)+"'";
    o.haze=*v;
    return std::nullopt;
}
std::string gamma_to_string(int gamma) { return gamma_names[gamma+4]; }
std::optional<std::string> parse_gamma(std::string_view text,Overrides& o) {
    const auto value=named<int>(trim(text),gamma_names);
    if(!value)return "gamma must be -4..-1, normal or +1..+10, not '"+std::string(text)+"'";
    o.gamma=*value-4;return {};
}
std::optional<std::string> parse_haze_strength(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),min_haze_strength,max_haze_strength);
    if(!v)return "haze strength must be a whole number from "+std::to_string(min_haze_strength)+" to "+
                 std::to_string(max_haze_strength)+" (percent), not '"+std::string(text)+"'";
    o.haze_strength=*v;
    return std::nullopt;
}
std::optional<std::string> parse_shadows(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),0,5);
    if(!v)return "shadows must be a whole number from 0 to 5, not '"+std::string(text)+"'";
    o.shadows=*v;return {};
}
std::optional<std::string> parse_shadow_distance(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),0,100);
    if(!v)return "shadow distance must be a whole number from 0 to 100, not '"+std::string(text)+"'";
    o.shadow_distance=*v;return {};
}
std::optional<std::string> parse_shadow_opacity(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),0,100);
    if(!v)return "shadow opacity must be a whole number from 0 to 100, not '"+std::string(text)+"'";
    o.shadow_opacity=*v;return {};
}
std::optional<std::string> parse_shadow_softness(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),0,512);
    if(!v)return "shadow softness must be a whole number from 0 to 512, not '"+std::string(text)+"'";
    o.shadow_softness=*v;return {};
}
std::optional<std::string> parse_crt(std::string_view text,Overrides& o) {
    const auto value=parse_bool(trim(text));
    if(!value)return "CRT must be true or false";
    o.crt=*value;
    return {};
}
std::optional<std::string> parse_bloom(std::string_view text,Overrides& o) {
    const auto v=parse_bool(trim(text));
    if(!v)return "bloom must be 'true' or 'false', not '"+std::string(text)+"'";
    o.bloom=*v;
    return std::nullopt;
}
std::optional<std::string> parse_blur_intensity(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),min_blur_intensity,max_blur_intensity);
    if(!v)return "blur intensity must be a whole number from "+std::to_string(min_blur_intensity)+" to "+
                 std::to_string(max_blur_intensity)+", not '"+std::string(text)+"'";
    o.blur_intensity=*v;
    return std::nullopt;
}
std::optional<std::string> parse_bloom_strength(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),min_bloom_strength,max_bloom_strength);
    if(!v)return "bloom strength must be a whole number from "+std::to_string(min_bloom_strength)+" to "+
                 std::to_string(max_bloom_strength)+", not '"+std::string(text)+"'";
    o.bloom_strength=*v;
    return std::nullopt;
}
std::optional<std::string> parse_hd_instruments(std::string_view text,Overrides& o) {
    const auto value=parse_switch(trim(text));
    if(!value)return "HD instruments must be 'on' or 'off'";
    o.hd_instruments=*value;return {};
}
std::optional<std::string> parse_phosphor_intensity(std::string_view text,Overrides& o) {
    const auto value=parse_int(trim(text),0,100);
    if(!value)return "phosphor intensity must be a whole number from 0 to 100";
    o.phosphor_intensity=*value;return {};
}
std::optional<std::string> parse_hud_lines(std::string_view text,Overrides& o) {
    const auto v=lower(trim(text));
    if(v=="scaled")o.hud_lines=HudLines::scaled;
    else if(v=="thin")o.hud_lines=HudLines::thin;
    else return "HUD line width must be 'scaled' or 'thin', not '"+std::string(text)+"'";
    return std::nullopt;
}
std::optional<std::string> parse_monitor(std::string_view text,Overrides& o) {
    const auto v=parse_int(trim(text),0,max_monitor);
    if(!v)return "monitor must be a whole number from 0 to "+std::to_string(max_monitor);
    o.monitor=*v;
    return std::nullopt;
}

std::vector<Change> changes_for(const Overrides& o) {
    std::vector<Change> out;
    if(o.resolution)out.push_back({"Display","ResolutionMode",to_string(*o.resolution)});
    if(o.width)out.push_back({"Display","Width",std::to_string(*o.width)});
    if(o.height)out.push_back({"Display","Height",std::to_string(*o.height)});
    if(o.fullscreen)out.push_back({"Display","Fullscreen",*o.fullscreen?"true":"false"});
    if(o.aspect)out.push_back({"Display","AspectRatio",to_string(*o.aspect)});
    if(o.monitor)out.push_back({"Display","Monitor",std::to_string(*o.monitor)});
    if(o.gameplay_view)out.push_back({"Display","GameplayView",to_string(*o.gameplay_view)});
    if(o.cockpit)out.push_back({"Display","Cockpit",to_string(*o.cockpit)});
    if(o.fov_degrees)out.push_back({"Camera","FOVDegrees",fov_to_string(*o.fov_degrees)});
    if(o.view_depth)out.push_back({"Camera","ViewDepth",to_string(*o.view_depth)});
    if(o.unlocked_draw_distance)out.push_back({"Camera","UnlockedDrawDistance",*o.unlocked_draw_distance?"true":"false"});
    if(o.unlocked_distance_units)out.push_back({"Camera","UnlockedDistanceUnits",std::to_string(*o.unlocked_distance_units)});
    if(o.extend_civilian_range)out.push_back({"Camera","ExtendCivilianRange",*o.extend_civilian_range?"true":"false"});
    if(o.hd_instruments)out.push_back({"HUD","HDInstruments",*o.hd_instruments?"true":"false"});
    if(o.phosphor_intensity)out.push_back({"HUD","PhosphorIntensity",std::to_string(*o.phosphor_intensity)});
    if(o.hud_lines)out.push_back({"HUD","LineWidth",to_string(*o.hud_lines)});
    if(o.vsync)out.push_back({"Graphics","VSyncMode",vsync_to_string(*o.vsync)});
    if(o.blur_mode)out.push_back({"Graphics","BlurMode",to_string(*o.blur_mode)});
    if(o.blur_intensity)out.push_back({"Graphics","BlurIntensity",std::to_string(*o.blur_intensity)});
    if(o.antialiasing)out.push_back({"Graphics","AntiAliasing",to_string(*o.antialiasing)});
    if(o.filtering)out.push_back({"Graphics","TextureFilteringMode",to_string(*o.filtering)});
    if(o.frame_rate)out.push_back({"Graphics","FrameRate",frame_rate_to_string(*o.frame_rate)});
    if(o.frame_queue)out.push_back({"Graphics","FrameQueue",frame_queue_to_string(*o.frame_queue)});
    if(o.full_detail)out.push_back({"Graphics","FullDetail",*o.full_detail?"true":"false"});
    if(o.traffic_density)out.push_back({"Graphics","TrafficDensity",to_string(*o.traffic_density)});
    if(o.gamma)out.push_back({"Graphics","GammaCorrection",gamma_to_string(*o.gamma)});
    if(o.haze)out.push_back({"Graphics","Haze",to_string(*o.haze)});
    if(o.effects)out.push_back({"Graphics","Effects",to_string(*o.effects)});
    if(o.haze_strength)out.push_back({"Graphics","HazeStrength",std::to_string(*o.haze_strength)});
    if(o.crt)out.push_back({"CRT","Enabled",*o.crt?"true":"false"});
    if(o.show_fps)out.push_back({"Overlay","ShowFPS",*o.show_fps?"true":"false"});
    if(o.shadows)out.push_back({"Shadows","Setting",std::to_string(*o.shadows)});
    if(o.shadow_distance)out.push_back({"Shadows","DrawDistancePercent",std::to_string(*o.shadow_distance)});
    if(o.shadow_opacity)out.push_back({"Shadows","OpacityPercent",std::to_string(*o.shadow_opacity)});
    if(o.shadow_softness)out.push_back({"Shadows","SoftnessPixels",std::to_string(*o.shadow_softness)});
    if(o.bloom)out.push_back({"Bloom","Enabled",*o.bloom?"true":"false"});
    if(o.bloom_strength)out.push_back({"Bloom","Strength",std::to_string(*o.bloom_strength)});
    return out;
}

std::string apply_changes(std::string_view original,const std::vector<Change>& changes) {
    std::string text(original);
    const std::string newline=text.find("\r\n")!=std::string::npos ? "\r\n" : "\n";
    for(const auto& change:changes) {
        const auto lines=scan(text);
        const Line* target=nullptr;
        const Line* last_in_section=nullptr;
        for(const auto& line:lines) {
            if(lower(line.section)!=lower(change.section))continue;
            if(line.type==Line::header && !last_in_section)last_in_section=&line;
            if(line.type==Line::entry) {
                last_in_section=&line;
                if(!target && lower(line.key)==lower(change.key))target=&line;
            }
        }
        if(target) {
            std::string value=change.value;
            // Keep an inline comment that directly follows '=' separate from the value.
            if(target->value_begin==target->value_end && target->value_begin<target->end &&
               (text[target->value_begin]==';' || text[target->value_begin]=='#'))value+=' ';
            text.replace(target->value_begin,target->value_end-target->value_begin,value);
        } else if(last_in_section) {
            std::string insert=change.key+" = "+change.value+newline;
            std::size_t at=last_in_section->next;
            if(at==text.size() && last_in_section->end==text.size()) {text+=newline;at=text.size();}
            text.insert(at,insert);
        } else {
            if(!text.empty() && text.back()!='\n')text+=newline;
            if(!text.empty())text+=newline;
            text+="["+change.section+"]"+newline+change.key+" = "+change.value+newline;
        }
    }
    return text;
}

std::string to_string(ResolutionMode m) {return m==ResolutionMode::desktop?"desktop":"fixed";}
std::string to_string(AspectRatio a) {return a==AspectRatio::automatic?"auto":"4:3";}
std::string to_string(HudLines h) {return h==HudLines::scaled?"scaled":"thin";}
std::string to_string(GameplayView g) {return g==GameplayView::automatic?"auto":"4:3";}
std::string fov_to_string(int degrees) {return degrees?std::to_string(degrees):"original";}
std::string to_string(Cockpit c) {return c==Cockpit::completed?"completed":"original";}
std::string to_string(BlurMode b) {return blur_names[int(b)];}
std::string to_string(AntiAliasing a) {return antialiasing_names[int(a)];}
std::string to_string(TextureFiltering f) {return filtering_names[int(f)];}
std::string vsync_to_string(bool on) {return on?"on":"off";}
std::string frame_rate_to_string(int rate) {
    return rate==frame_rate_original?"original":rate==frame_rate_uncapped?"uncapped":rate==frame_rate_vrr?"vrr":std::to_string(rate);
}
std::string to_string(ViewDepth d) {return view_depth_names[int(d)];}
std::string to_string(TrafficDensity d) {return traffic_density_names[int(d)];}
std::string to_string(Haze h) {return haze_names[int(h)];}
std::string to_string(Effects e) {return effects_names[int(e)];}
std::string view_depth_to_string(const Settings& s) {
    if(!s.unlocked_draw_distance)return to_string(s.view_depth);
    return "unlocked "+std::to_string(s.unlocked_distance_units)+" ("+to_string(s.view_depth)+" when locked)";
}
std::string frame_queue_to_string(int frames) {return frames<=0?"driver":std::to_string(frames);}
int vrr_frame_rate(int refresh_hz) {
    if(refresh_hz<=0)return 0;
    return std::max(min_frame_rate,refresh_hz-(refresh_hz*refresh_hz+3599)/3600);
}
int effective_shadow_softness(const Settings& s) {return s.abandoned_soft_shadows?s.shadow_softness:0;}
std::string describe(const Settings& s) {
    std::ostringstream out;
    out<<(s.resolution==ResolutionMode::desktop?std::string("Desktop"):std::to_string(s.width)+"x"+std::to_string(s.height))
       <<(s.fullscreen?" fullscreen":" windowed")<<", aspect "<<to_string(s.aspect)
       <<", monitor "<<s.monitor<<", HUD lines "<<to_string(s.hud_lines)
       <<", HD instruments "<<(s.hd_instruments?"on":"off")<<", phosphor "<<s.phosphor_intensity
       <<", gameplay view "<<to_string(s.gameplay_view)<<", cockpit "<<to_string(s.cockpit)<<", FOV "<<fov_to_string(s.fov_degrees)
       <<", view depth "<<view_depth_to_string(s)<<", civilian range "<<(s.extend_civilian_range?"extended":"original")
       <<", V-Sync "<<vsync_to_string(s.vsync)<<", anti-aliasing "<<to_string(s.antialiasing)
       <<", gamma "<<gamma_to_string(s.gamma)<<", texture filtering "<<to_string(s.filtering)<<", frame rate "<<frame_rate_to_string(s.frame_rate)<<", frame queue "<<frame_queue_to_string(s.frame_queue)<<", full detail "<<(s.full_detail?"on":"off")<<", traffic "<<to_string(s.traffic_density)<<", haze "<<to_string(s.haze)<<(s.haze==Haze::atmospheric?" "+std::to_string(s.haze_strength)+"%":std::string())<<", effects "<<to_string(s.effects)
       <<", shadows "<<s.shadows<<" (distance "<<s.shadow_distance<<"%, opacity "<<s.shadow_opacity<<"%, "
       <<(effective_shadow_softness(s)?"abandoned soft edges "+std::to_string(s.shadow_softness)+" px":std::string("hard edges"))<<")"
       <<", bloom "<<(s.bloom?std::to_string(s.bloom_strength):std::string("off"))
       <<", blur "<<to_string(s.blur_mode)<<(s.blur_mode==BlurMode::remastered?" "+std::to_string(s.blur_intensity)+"%":std::string())
       <<", CRT "<<(s.crt?"on":"off")
       <<", FPS counter "<<(s.show_fps?"on":"off")
       <<", subtitles "<<(s.subtitles?"on":"off")<<" ("<<subtitle_sizes[s.subtitle_size]
       <<", background "<<s.subtitle_background<<"%, speakers "<<(s.subtitle_speakers?"on":"off")<<")";
    if(s.resolution==ResolutionMode::desktop)out<<" (last fixed size "<<s.width<<"x"<<s.height<<")";
    return out.str();
}

std::string_view default_template() {return generated::config_template;}

std::optional<fs::path> default_path() {
#ifdef _WIN32
    if(auto path=gp::host::environment_path(L"XDG_CONFIG_HOME");path && path->is_absolute())return *path/L"gpolice-woj/GPoliceWOJ.ini";
    if(auto path=gp::host::environment_path(L"LOCALAPPDATA");path && path->is_absolute())return *path/L"GPoliceWeaponsOfJustice/GPoliceWOJ.ini";
    return std::nullopt;
#else
    const char* xdg=std::getenv("XDG_CONFIG_HOME");
    if(xdg && *xdg && fs::path(xdg).is_absolute())return fs::path(xdg)/"gpolice-woj"/"GPoliceWOJ.ini";
    const char* home=std::getenv("HOME");
    if(home && *home)return fs::path(home)/".config"/"gpolice-woj"/"GPoliceWOJ.ini";
    return std::nullopt;
#endif
}

std::string read_text(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("Cannot read configuration "+path.string());
    std::ostringstream bytes;bytes<<in.rdbuf();
    if(in.bad())throw std::runtime_error("Cannot read configuration "+path.string());
    return bytes.str();
}

namespace {
#ifndef _WIN32
void write_all(int fd,const std::string& text,const fs::path& path) {
    std::size_t done=0;
    while(done<text.size()) {
        const auto n=::write(fd,text.data()+done,text.size()-done);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)throw std::runtime_error("Cannot write "+path.string()+": "+std::strerror(errno));
        done+=std::size_t(n);
    }
    if(::fsync(fd))throw std::runtime_error("Cannot flush "+path.string()+": "+std::strerror(errno));
}
#endif
// Creates `path` only if it does not exist. Returns false if another process won the race.
bool create_exclusive(const fs::path& path,const std::string& text) {
#ifdef _WIN32
    if(!path.parent_path().empty())fs::create_directories(path.parent_path());
    return gp::host::atomic_write(path,text,false);
#else
    std::error_code ec;
    fs::create_directories(path.parent_path(),ec);
    const int fd=::open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0644);
    if(fd<0) {
        if(errno==EEXIST)return false;
        throw std::runtime_error("Cannot create "+path.string()+": "+std::strerror(errno));
    }
    try {write_all(fd,text,path);}
    catch(...) {::close(fd);::unlink(path.c_str());throw;}
    ::close(fd);
    return true;
#endif
}
}

Loaded load(const std::optional<fs::path>& explicit_path,bool use_file) {
    Loaded loaded;
    if(!use_file) {loaded.parsed.version=config_version;return loaded;}
    std::optional<fs::path> path=explicit_path;
    bool requested=bool(path);
    if(!path) {
#ifdef _WIN32
        if(auto env=gp::host::environment_path(L"WOJ_CONFIG")){path=*env;requested=true;}
#else
        const char* env=std::getenv("WOJ_CONFIG");
        if(env && *env) {path=fs::path(env);requested=true;}
#endif
    }
    if(!path)path=default_path();
#ifdef _WIN32
    if(!path)throw std::runtime_error("No absolute LOCALAPPDATA or XDG_CONFIG_HOME; pass --config PATH");
#else
    if(!path)throw std::runtime_error("Neither XDG_CONFIG_HOME nor HOME is set; pass --config PATH");
#endif
    loaded.path=*path;
    std::error_code ec;
    if(!fs::exists(*path,ec)) {
        if(requested)throw std::runtime_error("Configuration file not found: "+path->string());
        if(create_exclusive(*path,std::string(default_template())))loaded.source=Source::created;
    }
    if(fs::is_directory(*path,ec))throw std::runtime_error("Configuration path is a directory: "+path->string());
    if(loaded.source!=Source::created)loaded.source=Source::file;
    loaded.text=read_text(*path);
    loaded.parsed=parse(loaded.text);
    loaded.settings=loaded.parsed.settings;
    return loaded;
}

void save_text(const fs::path& path,const std::string& expected,const std::string& text) {
    std::error_code ec;
    const fs::path target=fs::is_symlink(path,ec)?fs::canonical(path):path;
    if(read_text(target)!=expected)
        throw std::runtime_error(target.u8string()+" changed after it was read; nothing was saved");
#ifdef _WIN32
    gp::host::atomic_write(target,text);
#else
    struct stat info{};
    const mode_t mode=::stat(target.c_str(),&info)==0 ? (info.st_mode&0777) : 0644;
    const fs::path temp=target.parent_path()/("."+target.filename().string()+"."+std::to_string(::getpid())+".tmp");
    const int fd=::open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,mode);
    if(fd<0)throw std::runtime_error("Cannot create "+temp.string()+": "+std::strerror(errno));
    try {write_all(fd,text,temp);}
    catch(...) {::close(fd);::unlink(temp.c_str());throw;}
    ::close(fd);
    if(::rename(temp.c_str(),target.c_str())) {
        const int error=errno;::unlink(temp.c_str());
        throw std::runtime_error("Cannot replace "+target.string()+": "+std::strerror(error));
    }
#endif
}

} // namespace woj::display
