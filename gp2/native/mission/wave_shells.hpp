#pragma once
// The spherical wave: the three turning, streaked shells of a Harbinger's hit (SHP 3506) and of a Mortar's on a wall or
// street (SHP 3653), drawn with smooth streaks of our own at Effects = low and higher (docs/WEAPON-EFFECTS.md).
//
// A shell is eight strips from pole to pole, one to each bundle of streaks, on the original's sphere (the Mortar's: its
// upper half); between them nothing is drawn, and as of the original's only the side turned outwards. The streaks are one grey sheet, tinted by the corners' colours, which are
// the engine's own with its own fade. Where, how large, how turned and how long is the engine's. The numbers and the
// meshes are the design's (tools/wave-shells/). Here is the part without OpenGL: one shell's corners and triangles.
#include <cstdint>
#include <vector>

namespace woj::mission::wave_shells {
struct Look {
    float level[2];              // the Harbinger's and the Mortar's light, times the engine's fade
    float span;                  // the share of the radius over which a shell rises out of the surface it stands on
    float near_from,far_below;   // the outer shell's last radius as a share of the screen's height: near version from, far below
};
const Look& look();
struct Vertex {float x,y,z,u,v;std::uint8_t rgb[3];};   // eye space
struct Shell {
    bool dome=false;             // SHP 3653
    int number=0;                // 0 the outer, grey; 1 ochre; 2 the inner, orange
    int version=0;               // 0 near, 1 middle, 2 far
    bool twice=false;            // drawn two times (the world hit's second orange shell)
    double placed[16]{};         // the modelview: the hit's place and the shell's turn, no scale
    float scale=1;               // the engine's
    double progress=0;           // its age as a share of its life
    float colour[3]{};           // the engine's at birth, 0 to 255
    bool surface=false;          // it stands on a plane that was found all round the hit (around()), eye space: what lies behind it is cut off
    float normal[3]{},point[3]{};
    float view[4]{},near=0;      // the projection's x and y terms (x scale, x offset, y scale, y offset) and its near plane
};
struct Count {unsigned made=0,sent=0,corners=0,strips=0,again=0;};   // made: of the strips worked out; again: of those sent, the second pass's
// Which version a hit's shells get: `share` is the outer shell's last radius as a share of the screen's height, `eye` the
// eye's distance in those radii. All three get the same, once, when the effect starts; it may be raised, not lowered.
int version(float share,float eye);
// Appends the shell; indices count from the first of `vertices`.
Count build(const Shell&,std::vector<Vertex>& vertices,std::vector<std::uint16_t>& indices);
// The outer shell's last radius, in the world's units.
float last_radius(bool dome);
// A Harbinger's shells are cut at the surface it hit only where that lies all round the hit: from each of these points,
// two rings in front of the plane through `at`, a surface has to be found (surface_marks.hpp find_surface(), straight in).
constexpr int PROBES=16;
constexpr double PROBE_INNER=9300,PROBE_OUTER=18600,PROBE_FRONT=300;
void around(const float normal[3],const double at[3],double out[PROBES][3]);
constexpr int SHEET_LEVELS=11;
// The sheet and its own smaller copies, one channel, one after the other; curve: the Gamma Correction table, or null. Empty: it cannot be unpacked.
std::vector<std::uint8_t> sheet(const std::uint8_t* curve,int& width,int& height);
}
