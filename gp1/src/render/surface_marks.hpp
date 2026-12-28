// The geometry of laying a mark (surface_marks.cpp, docs/WEAPON-EFFECTS.md#marks):
// pure functions with no renderer, so tests/surface_marks.cpp runs them on
// synthetic faces. The rules each mask texel follows are shared with Weapons
// of Justice (the top-level shared/mark_patterns.hpp).
#pragma once
#include "../../../shared/mark_patterns.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace gp1::marks {
using namespace woj::mission::marks;
namespace cooling=woj::mission::cooling;

// One triangle the engine drew this frame, carried back into the world.
struct Face {
    std::uint32_t texture=0;
    int width=0,height=0;           // the texture's size in texels
    double p[3][3]{};               // world corners
    double st[3][2]{};              // texel coordinates: u x width, v x height
    bool moving=false;              // drawn inside a model (a craft, a vehicle): it stops a hit but takes no mark
};
// The part of a mark on faces that share one texture and texel grid. The map
// is fitted to every face in it: T = t0 + to_texel (P - origin), on the plane
// through origin with this normal.
struct Group {
    std::uint32_t texture=0;
    int width=0,height=0;
    double origin[3]{},normal[3]{};
    double to_texel[2][3]{},t0[2]{},to_world[3][2]{};
    int k=1;                        // a mask texel is k x k surface texels
    std::int64_t i0=0,j0=0;         // the mask's first texel, in mask texels on the surface's grid
    int nx=0,ny=0;
    std::vector<std::uint8_t> soot;     // nx*ny RGBA: factor / 2 three times, dissolve rank
    std::vector<std::uint8_t> ember;    // nx*ny ember weight
    unsigned faces=0;
    double residual=0;              // texels: the most a face's own texel coordinates miss the fitted map
};
struct Laid {
    std::vector<Group> groups;
    double centre[3]{};             // the surface point under the hit
    double depth=0;                 // how far in along the normal from the hit it lies (negative: in front)
    unsigned faces=0;               // faces kept
    bool overflow=false;            // more grids than groups_for() allows: the rest are drawn through the first group's map
    std::string why;                // when nothing was laid
};
// The most texel grids one mark is laid on; any more are drawn through the
// first group's map. A scorch is wide, and gp1's streets are made of many
// small tiles, each with its own grid: four cut a bomb's scorch off at the
// fifth, so a scorch may take eight. A hole or a burn is small and takes four
// (docs/WEAPON-EFFECTS.md#marks-groups, 16 December 2026).
constexpr unsigned MAX_GROUPS=8,HIT_GROUPS=4;
constexpr unsigned groups_for(Kind kind) {return kind==SCORCH || kind==MISSILE?MAX_GROUPS:HIT_GROUPS;}
// How far behind a hit the surface is looked for, along the normal, and how
// far in front of it. A blast's (a bomb's or a missile's) is looked for as far
// in front as behind, and the face nearest the blast either way takes it: on
// Mission 1's pad and on flat roofs the original sets a blast's dome under the
// surface it draws there (docs/WEAPON-EFFECTS.md#marks-blast-front, 17 December 2026).
constexpr double SURFACE_DEPTH=600,SURFACE_FRONT=48,BLAST_FRONT=SURFACE_DEPTH;
constexpr bool blast(Kind kind) {return kind==SCORCH || kind==MISSILE;}
constexpr double front_for(Kind kind) {return blast(kind)?BLAST_FRONT:SURFACE_FRONT;}
// The slack a face's own texel coordinates may miss a group's map by and still
// lie on its grid, in texels; and the least share of the texture's period
// allowed besides (the engine's screen corners are whole pixels and its depths
// whole steps of 16 world units, so a face carried back into the world is off
// by a few units; docs/WEAPON-EFFECTS.md#marks-precision).
constexpr double GRID_SLACK=.5,GRID_PERIOD_SLACK=.12;
// How far two faces' texel maps may differ and still be one grid, as a share
// of the larger (a texture turned or scaled differs by half or more).
constexpr double MAP_SLACK=.1;
// A moving face nearer the hit than the static surface by more than this
// means the round struck what moves (surface_marks.cpp, lay).
constexpr double MOVING_CLEAR=64;
// The slab either side of the hit a face's plane may lie in, and the least
// facing towards the hit's normal.
inline double slab_of(double reach) {return std::max(48.,.25*reach);}
constexpr double FACING=.35;

bool axes(const float normal[3],double e1[3],double e2[3]);
// Finds the surface behind the hit along its normal, the faces round that
// point, groups them by texture and texel grid and fills each group's mask.
// usable: the most mask texels across that fit an atlas cell. A hit whose
// nearest surface is a moving model lays nothing.
// within: a hit that says how near its surface has to be is laid on one that near, on either side of it (0: as its kind is).
Laid lay(const std::vector<Face>&,const Pattern&,const double contact[3],const float normal[3],int usable,double within=0);
// Evaluates the rules into a laid group's mask again. first: the hit's own group.
void fill(Group&,const Pattern&,const double hit[3],const double e1[3],const double e2[3],bool first);
// Whether a face lies on a group's texel grid: its own texel coordinates,
// moved by whole periods of the texture (shift), meet the group's map at its
// corners within GRID_SLACK (or GRID_PERIOD_SLACK of a period). worst: the miss.
bool on_grid(const Group&,const double p[3][3],const double st[3][2],double shift[2],double* worst=nullptr);
// Whether a face may take a mark lying at `centre` with this normal: turned
// towards it and its plane within the slab.
bool takes(const double p[3][3],const double centre[3],const float normal[3],double slab);

// Which faces the engine draws are worth copying (18 December 2026,
// docs/WEAPON-EFFECTS.md#marks-pool). Each errs on the side of keeping a face:
// it never refuses one that lay() would find or keep.
//
// What the copy adds to a test's reach, front, depth and slab, in world units,
// so that rounding between these tests and lay()'s own sums never refuses a
// face on the edge. It only lets a few more faces in.
constexpr double COPY_MARGIN=64;
// The half-width of the square round a waiting hit whose faces are copied. A
// mark's mask runs up to two cells past its square, and a mipmapped cell
// filters a little further, so on the frame it is laid gather() may still
// touch a face just beyond the square; a quarter of the reach covers that for
// any face turned more than FACING towards the mark.
constexpr double copy_square(double reach) {return 1.25*reach+COPY_MARGIN;}
// Whether any part of the face can lie in the square of half-width `reach`
// round `centre` across the plane of `normal`: its corners' spans along the
// plane's two axes (axes()) both meet the square's.
bool in_square(const double p[3][3],const double centre[3],const float normal[3],double reach);
// Whether lay() could meet or keep the face for a hit at `contact`: its plane
// comes within `slab` of the line in along -normal, from `front` in front of
// the contact to `along` behind it, and a still face is turned towards the
// normal by more than FACING (a moving one may face any way).
bool near_line(const double p[3][3],bool moving,const double contact[3],const float normal[3],double front,double along,double slab);

} // namespace gp1::marks
