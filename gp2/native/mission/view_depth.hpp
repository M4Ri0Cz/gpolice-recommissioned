#pragma once
// [Camera] ViewDepth, UnlockedDrawDistance and UnlockedDistanceUnits: how far
// the city is drawn before it fades to black. See docs/VIEW-DEPTH.md.
//
// Original is the PAL rule (GP3DGR.BIN, thresholds at 0x801004c0 and
// 0x801004f0): faces darken from 100000 to 110000 units of forward camera
// depth, and the projection ends at 131072. Fixed-function fog in eye depth
// reproduces it, so turning on the spot sweeps the edge across the city.
//
// Further is the first game's Further (its world_options.c, atmosphere scale
// 1), in proportion: that port extends its longest original depth (V. Far,
// black at 195000) to 276736. The same factor gives 156107 here. The older modes
// keeps the original's shape: fading starts at 100/110 of the black distance,
// and the projection ends at 131072/110000 of it. Further, Furthest and Unlocked
// measure the straight-line distance from the player's craft, as the first
// game's player-centred update does (its PLAYER-DISTANCE-20261107.md), so
// turning, pitching, banking and the FOV no longer move the edge.
#include "display_config.hpp"
#include "../../../shared/dome_range.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace woj::mission {

struct ViewRange {
    int fade=100000;        // darkening starts here
    int black=110000;       // fully black (the fog end)
    int far_plane=131072;   // projection far plane; also the force-field draw range
    bool radial=false;      // distance from the player, not forward camera depth
    bool unlocked=false;
    bool furthest=false;    // resolved per urban region when the world is loaded
    double footprint=0;
    // The force field starts darkening earlier: 75000 of the original 110000.
    int field_fade() const {return int(std::int64_t(black)*75000/110000);}
    bool operator==(const ViewRange& o) const {
        return fade==o.fade && black==o.black && far_plane==o.far_plane && radial==o.radial && unlocked==o.unlocked && furthest==o.furthest && footprint==o.footprint;
    }
};

inline constexpr int original_black=110000;
// The first game's Further black distance over its V. Far one.
inline constexpr int first_game_further_black=276736, first_game_very_far_black=195000;

inline ViewRange view_range(int black) {
    ViewRange r;
    r.black=black;
    r.fade=int(std::int64_t(black)*100000/original_black);
    r.far_plane=int((std::int64_t(black)*131072+original_black-1)/original_black);
    r.radial=true;
    return r;
}
inline ViewRange view_range(display::ViewDepth depth,bool unlocked,int units) {
    if(unlocked) {auto range=view_range(units);range.unlocked=true;return range;}
    if(depth==display::ViewDepth::original)return {};
    auto range=view_range(int(std::int64_t(original_black)*first_game_further_black/first_game_very_far_black));
    range.furthest=depth==display::ViewDepth::furthest;
    return range;
}
inline ViewRange view_range(const display::Settings& s) {
    return view_range(s.view_depth,s.unlocked_draw_distance,s.unlocked_distance_units);
}

// Include the perimeter cells in L, as in the first game. The visible walls
// are one cell inside this domain. Keep Further for missing or invalid bounds.
inline ViewRange furthest_range(double width,double depth) {
    auto range=view_range(display::ViewDepth::further,false,0);
    constexpr double cell=131072;
    if(!(width>=3*cell && depth>=3*cell && width<=64*cell && depth<=64*cell))return range;
    range.footprint=std::sqrt(width*depth);
    range.furthest=true;
    range.fade=int(std::round(gp_haze_match_radius(range.footprint,GP_HAZE_TAU_VEIL,GP_HAZE_MATCH_T_START)));
    range.black=int(std::ceil(gp_haze_match_radius(range.footprint,GP_HAZE_TAU_VEIL,GP_HAZE_MATCH_T_END)));
    range.far_plane=range.black+20000;
    return range;
}

// [Camera] ExtendCivilianRange: the first game's rule (its world_options.c,
// TRAFFIC-DISTRIBUTION-20261106.md) that traffic follows the selected range.
// The PAL spawn search (GP3DGR 800c7964) refuses tiles inside a cone ahead
// within 100000 units, picks from a 17x17 grid of 16384-unit tiles (8 each
// way), and the scheduler retires a car more than 120000 units from the eye
// on either horizontal axis. Those sit 10000 below and above the fog's black
// distance. Extended, they keep that shape for a longer range: the cone
// reaches the fade start, retirement scales by black/110000, and the grid
// covers the retirement box, at most 127 tiles each way (255 wide) as in the
// first game. Population caps, the 30 attempts and the 10000-unit near rule
// are unchanged. Inactive at the PAL range.
struct CivilianRange {
    int suppress=100000, retain=120000, radius=8;
    bool extended() const {return radius!=8 || suppress!=100000 || retain!=120000;}
    bool operator==(const CivilianRange& o) const {return suppress==o.suppress && retain==o.retain && radius==o.radius;}
};
inline constexpr int max_civilian_radius=127;
inline CivilianRange civilian_range(const ViewRange& v,bool extend) {
    if(!extend || !v.radial || v.black<=original_black)return {};
    CivilianRange c;
    c.suppress=v.fade;
    c.retain=int(std::min<std::int64_t>(std::int64_t(v.black)*120000/original_black,2147483647));
    c.radius=int(std::min<std::int64_t>((std::int64_t(c.retain)+16383)/16384,max_civilian_radius));
    return c;
}
// [Graphics] TrafficDensity: the PAL car limits (High), or the first game's
// Medium and Low proportions of its High (60 and 20 of 120 per family),
// rounded to nearest. A family the PAL has keeps at least 2, because the PAL
// slot layout gives the ground family one of the airborne family's slots
// (AmbientTraffic::start), so a limit of 1 would leave no airborne car at all.
// docs/TRAFFIC-DENSITY.md.
inline std::array<int,2> density_capacity(std::array<int,2> pal,display::TrafficDensity density) {
    if(density==display::TrafficDensity::high)return pal;
    const int share=density==display::TrafficDensity::medium?60:20;
    std::array<int,2> out{};
    for(int k=0;k<2;++k)out[k]=pal[k]>0?std::max(std::min(pal[k],2),(pal[k]*share+60)/120):0;
    return out;
}
// The car limits for an extended range: the PAL limits times the growth in
// the area cars spawn and stay in (the retirement box, or the search grid if
// that is smaller), so traffic near the craft keeps its PAL density (user
// decision, 26 November 2026; the first game keeps its limits instead). At
// most 128 cars in all, the traffic cache's own limit, shared in the PAL
// proportion.
inline constexpr int max_civilians=128;
inline std::array<int,2> civilian_capacity(std::array<int,2> pal,const CivilianRange& r) {
    if(!r.extended())return pal;
    const std::int64_t half=std::min<std::int64_t>(r.retain,std::int64_t(r.radius)*16384+8192);
    const std::int64_t area=half*half,original=std::int64_t(120000)*120000;
    std::array<int,2> out{};
    for(int k=0;k<2;++k)out[k]=int(std::min<std::int64_t>((std::int64_t(pal[k])*area+original/2)/original,max_civilians));
    const int total=pal[0]+pal[1];
    if(out[0]+out[1]>max_civilians && total>0) {
        out[0]=pal[0]*max_civilians/total;
        out[1]=max_civilians-out[0];
    }
    return out;
}

} // namespace woj::mission
