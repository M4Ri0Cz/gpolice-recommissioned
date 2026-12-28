#include "graphics_menu.hpp"
#include <algorithm>
#include <array>
#include <tuple>

namespace woj::mission {
using namespace display;
namespace {
using Row=GraphicsMenu::Row;
constexpr const char* labels[]={"Preset","Window Mode","Resolution","Blur Mode","Blur Intensity","Field of View","V-Sync","Anti-Aliasing","Texture Filtering",
    "Gamma Correction","View Depth","Bloom","Bloom Intensity","Shadows","Shadow Opacity","Haze","Effects",
    "Traffic Density","HUD","Menus","Orbital Detail","Unlocked Draw Distance","Display FPS","Cancel","OK"};
constexpr const char* presets[]={"Original","Low","Medium","High","Extreme"};
constexpr const char* filters[]={"Original","Bilinear","Bilinear (Sharp)","Trilinear","Anisotropic 2x","Anisotropic 4x"};
constexpr const char* aa_names[]={"Off","SMAA","MSAA 2x","MSAA 4x"};
// The first game's tier names (gp1/src/graphics_settings.c) for the same
// caster sets. WOJ has no original flat shadow, so its 0 is Off and its
// INI 1 shows as Low (docs/GRAPHICS-SETUP.md).
constexpr const char* shadow_names[]={"Off","Low","Medium","High","Extreme"};
constexpr const char* haze_names[]={"Original","Off","Atmospheric"};
constexpr const char* effects_names[]={"Original","Low","Medium","High"};
constexpr const char* traffic_names[]={"Original","Half Density","One Sixth Density"};
constexpr const char* menu_names[]={"Original","HD 4:3","Recommissioned"};

void apply_preset(Settings& s,int p,const GraphicsMenu::Support& caps) {
    constexpr AntiAliasing aa[]={AntiAliasing::off,AntiAliasing::smaa,AntiAliasing::smaa,AntiAliasing::msaa2,AntiAliasing::msaa4};
    constexpr TextureFiltering filters[]={TextureFiltering::nearest,TextureFiltering::bilinear_sharp,
        TextureFiltering::trilinear,TextureFiltering::anisotropic2,TextureFiltering::anisotropic4};
    s.antialiasing=aa[p];
    if(s.antialiasing==AntiAliasing::msaa4 && !caps.msaa4)s.antialiasing=AntiAliasing::msaa2;
    if(s.antialiasing==AntiAliasing::msaa2 && !caps.msaa2)s.antialiasing=AntiAliasing::smaa;
    if(s.antialiasing==AntiAliasing::smaa && !caps.post)s.antialiasing=AntiAliasing::off;
    s.filtering=filters[p];
    if(s.filtering==TextureFiltering::anisotropic4 && caps.anisotropy<4)s.filtering=TextureFiltering::anisotropic2;
    if(s.filtering==TextureFiltering::anisotropic2 && caps.anisotropy<2)s.filtering=TextureFiltering::trilinear;
    s.view_depth=p>=2?ViewDepth::further:ViewDepth::original;
    s.unlocked_draw_distance=false;
    if(caps.post)s.bloom=p>=2;
    if(caps.shadows)s.shadows=p?p+1:0;
    s.haze=p>=3 && caps.haze?Haze::atmospheric:Haze::original;
    // The first game's presets: Original, Low, Medium, then High twice (Low without post-processing).
    s.effects=p==0?Effects::original:p==1 || !caps.post?Effects::low:p==2?Effects::medium:Effects::high;
    s.traffic_density=TrafficDensity::high;
    s.hd_instruments=s.hd_hud_fonts=s.hd_menu_fonts=s.full_detail=p!=0;
    s.crt=p!=0 && caps.post;
}
int shadow_index(int setting) {return setting==0?0:std::max(1,setting-1);}
auto quality(const Settings& s) {
    return std::make_tuple(s.antialiasing,s.filtering,s.view_depth,s.unlocked_draw_distance,s.bloom,
        shadow_index(s.shadows),s.haze,s.effects,s.traffic_density,s.hd_instruments,s.hd_hud_fonts,s.hd_menu_fonts,s.crt,s.full_detail);
}
int preset_index(const Settings& s,const GraphicsMenu::Support& caps) {
    for(int p=0;p<5;++p) {
        Settings profile=s;apply_preset(profile,p,caps);
        if(quality(profile)==quality(s))return p;
    }
    return -1;
}
}
void GraphicsMenu::begin(const Settings& settings,ModeList list) {
    initial=candidate=settings;
    modes_=std::move(list.modes);
    if(!settings.fullscreen && settings.resolution==ResolutionMode::fixed &&
       std::find(modes_.begin(),modes_.end(),Mode{settings.width,settings.height})==modes_.end()) {
        modes_.push_back({settings.width,settings.height});
        std::sort(modes_.begin(),modes_.end(),[](Mode a,Mode b) {
            return std::make_pair(a.w*a.h,a.w)<std::make_pair(b.w*b.h,b.w);
        });
    }
}
const char* GraphicsMenu::label(Row row) {return labels[row];}
int GraphicsMenu::index(Row row) const {
    const auto& s=candidate;
    switch(row) {
    case window_mode:return s.fullscreen;
    case preset:return preset_index(s,support);
    case resolution: {
        if(s.resolution==ResolutionMode::desktop)return 0;
        auto it=std::find(modes_.begin(),modes_.end(),Mode{s.width,s.height});
        return it==modes_.end()?-1:int(it-modes_.begin())+1;
    }
    case blur:return int(s.blur_mode);
    case blur_intensity:return s.blur_intensity;
    case fov:return s.fov_degrees?s.fov_degrees-min_fov+1:0;
    case vsync:return s.vsync;
    case aa:return int(s.antialiasing);
    case filtering:return int(s.filtering);
    case gamma:return s.gamma+4;
    case depth:return int(s.view_depth);
    case bloom:return s.bloom;
    case intensity:return s.bloom_strength;
    case shadows:return shadow_index(s.shadows);
    case opacity:return s.shadow_opacity;
    case haze:return s.haze==Haze::original?0:s.haze==Haze::off?1:2;
    case effects:return int(s.effects);
    case traffic:return 2-int(s.traffic_density);
    case hud:return s.hd_instruments==s.hd_hud_fonts?int(s.hd_instruments):-1;
    case menus:return s.crt?(s.hd_menu_fonts?2:-1):int(s.hd_menu_fonts);
    case detail:return s.full_detail;
    case unlocked:return s.unlocked_draw_distance;
    case fps:return s.show_fps;
    default:return 0;
    }
}
int GraphicsMenu::minimum(Row row) const {return row==blur_intensity?min_blur_intensity:0;}
int GraphicsMenu::maximum(Row row) const {
    switch(row) {
    case preset:case shadows:return 4;
    case effects:return 3;
    case resolution:return int(modes_.size());
    case fov:return max_fov-min_fov+1;
    case aa:return 3;
    case filtering:return 5;
    case gamma:return 14;
    case intensity:case opacity:return 100;
    case blur_intensity:return max_blur_intensity;
    case depth:case blur:case haze:case traffic:case menus:return 2;
    default:return 1;
    }
}
bool GraphicsMenu::enabled(Row row) const {
    if(row==bloom || row==intensity)return support.post && (row==bloom || candidate.bloom);
    // The intensity sets Remastered's trails only: Off and Original grey it out.
    if(row==blur_intensity)return support.post && candidate.blur_mode==BlurMode::remastered;
    if(row==shadows || row==opacity)return support.shadows && (row==shadows || candidate.shadows!=0);
    if(row==aa)return support.post || support.msaa2 || support.msaa4;
    // HD presentation: a row whose HD choice cannot be shown is greyed out.
    if(row==hud || row==menus)return presentation::unavailable(support.state(),row==menus,1).empty();
    return row!=depth || !candidate.unlocked_draw_distance;
}
bool GraphicsMenu::available(Row row,int choice) const {
    if(row==aa && choice>0)return choice==1?support.post:choice==2?support.msaa2:support.msaa4;
    if(row==filtering && choice>=4)return support.anisotropy>=(choice==4?2:4);
    if((row==haze || row==depth) && choice==2)return support.haze;
    // Medium effects' glare and cast light, and High with them: OpenGL 3.0 post-processing.
    if(row==effects && choice>=2)return support.post;
    // Remastered flight blur records motion vectors: OpenGL 3.0 post-processing.
    if(row==blur && choice==2)return support.post;
    if(row==hud && (choice==1 || (choice<0 && candidate.hd_hud_fonts)))return support.fonts.empty();
    if(row==menus && choice<0 && candidate.crt)return support.post && support.monitor.empty();
    if(row==menus && choice>0)return presentation::unavailable(support.state(),true,choice).empty();
    return true;
}
std::string GraphicsMenu::hint(Row row) const {
    if(row==depth && !support.haze)return "Furthest needs the atmospheric shader. Further is used instead.";
    if(row==effects && !support.post)return "Medium and High need OpenGL 3.0.";
    if(row!=hud && row!=menus)return {};
    const auto state=support.state();
    for(int choice=1;choice<=(row==menus?2:1);++choice)
        if(auto why=presentation::unavailable(state,row==menus,choice);!why.empty())return why;
    return {};
}
int GraphicsMenu::next(Row row,int direction) const {
    if(!enabled(row) || !direction || row>=cancel)return -1;
    const int i=index(row);
    if(i<0)return row==preset?2:row==hud && direction>0?1:0;
    const int delta=direction>0?1:-1;
    for(int value=i+delta;value>=minimum(row) && value<=maximum(row);value+=delta)
        if(available(row,value))return value;
    return -1;
}
bool GraphicsMenu::can_step(Row row,int dir) const {return next(row,dir)>=0;}
bool GraphicsMenu::slider(Row row) {return row==blur_intensity || row==fov || row==gamma || row==intensity || row==opacity;}
void GraphicsMenu::step(Row row,int direction) {
    const int value=next(row,direction);
    if(value>=0)select(row,value);
}
void GraphicsMenu::select(Row row,int i) {
    if(!enabled(row) || i<minimum(row) || i>maximum(row) || !available(row,i))return;
    auto& s=candidate;
    switch(row) {
    case window_mode:s.fullscreen=i!=0;break;
    case preset:apply_preset(s,i,support);break;
    case resolution:
        s.resolution=i?ResolutionMode::fixed:ResolutionMode::desktop;
        if(i) {s.width=modes_[i-1].w;s.height=modes_[i-1].h;}
        break;
    case blur:s.blur_mode=BlurMode(i);break;
    case blur_intensity:s.blur_intensity=i;break;
    case fov:s.fov_degrees=i?min_fov+i-1:0;break;
    case vsync:s.vsync=i;break;
    case aa:s.antialiasing=AntiAliasing(i);break;
    case filtering:s.filtering=TextureFiltering(i);break;
    case gamma:s.gamma=i-4;break;
    case depth:s.view_depth=ViewDepth(i);break;
    case bloom:s.bloom=i;break;
    case intensity:s.bloom_strength=i;break;
    case shadows:s.shadows=i?i+1:0;break;
    case opacity:s.shadow_opacity=i;break;
    case haze:s.haze=i==0?Haze::original:i==1?Haze::off:Haze::atmospheric;break;
    case effects:s.effects=Effects(i);break;
    case traffic:s.traffic_density=TrafficDensity(2-i);break;
    case hud:s.hd_instruments=s.hd_hud_fonts=i;break;
    case menus:s.hd_menu_fonts=i!=0;s.crt=i==2;break;
    case detail:s.full_detail=i;break;
    case unlocked:s.unlocked_draw_distance=i;break;
    case fps:s.show_fps=i;break;
    default:break;
    }
}
std::string GraphicsMenu::value(Row row) const {
    const int i=index(row);
    switch(row) {
    case window_mode:return i?"Fullscreen":"Windowed";
    case preset:return i<0?"Custom":presets[i];
    case resolution:return candidate.resolution==ResolutionMode::desktop?"Desktop":
        std::to_string(candidate.width)+" x "+std::to_string(candidate.height);
    case blur:return i==0?"Off":i==1?"Original":"Remastered (Beta)";
    case fov:return i?std::to_string(candidate.fov_degrees):"Original";
    case aa:return aa_names[i];
    case filtering:return filters[i];
    case gamma:return candidate.gamma?gamma_to_string(candidate.gamma):"Normal";
    case depth:return i==2?"Furthest":i?"Further":"Original";
    case blur_intensity:case intensity:case opacity:return std::to_string(i)+"%";
    case shadows:return shadow_names[i];
    case haze:return haze_names[i];
    case effects:return effects_names[i];
    case traffic:return traffic_names[i];
    case hud:return i<0?(candidate.hd_instruments?"HD + Original Text":"Original + HD Text"):i?"HD":"Original";
    case menus:return i<0?"Original + CRT":menu_names[i];
    case detail:return i?"Full":"Original";
    default:return i?"On":"Off";
    }
}
std::vector<Change> GraphicsMenu::changes() const {
    Overrides edits;
    auto changed=[&](auto Settings::*member,auto& out) {
        if(initial.*member!=candidate.*member)out=candidate.*member;
    };
    changed(&Settings::blur_mode,edits.blur_mode);changed(&Settings::blur_intensity,edits.blur_intensity);
    changed(&Settings::fullscreen,edits.fullscreen);
    changed(&Settings::resolution,edits.resolution);
    if(candidate.resolution==ResolutionMode::fixed) {
        changed(&Settings::width,edits.width);changed(&Settings::height,edits.height);
    }
    changed(&Settings::fov_degrees,edits.fov_degrees);changed(&Settings::vsync,edits.vsync);
    changed(&Settings::antialiasing,edits.antialiasing);changed(&Settings::filtering,edits.filtering);
    changed(&Settings::gamma,edits.gamma);changed(&Settings::view_depth,edits.view_depth);
    changed(&Settings::bloom,edits.bloom);changed(&Settings::bloom_strength,edits.bloom_strength);
    changed(&Settings::shadows,edits.shadows);changed(&Settings::shadow_opacity,edits.shadow_opacity);
    changed(&Settings::haze,edits.haze);changed(&Settings::effects,edits.effects);changed(&Settings::traffic_density,edits.traffic_density);
    changed(&Settings::hd_instruments,edits.hd_instruments);changed(&Settings::crt,edits.crt);
    changed(&Settings::full_detail,edits.full_detail);changed(&Settings::unlocked_draw_distance,edits.unlocked_draw_distance);
    changed(&Settings::show_fps,edits.show_fps);
    auto changes=changes_for(edits);
    if(candidate.hd_hud_fonts!=initial.hd_hud_fonts)
        changes.push_back({"HUD","HDFonts",candidate.hd_hud_fonts?"true":"false"});
    if(candidate.hd_menu_fonts!=initial.hd_menu_fonts)
        changes.push_back({"Graphics","HDMenuFonts",candidate.hd_menu_fonts?"true":"false"});
    return changes;
}
}
