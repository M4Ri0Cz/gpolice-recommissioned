// Bullet holes and burn marks on the city's surfaces ([Graphics] Effects = low
// and medium; docs/MARKS-DESIGN.md, docs/WEAPON-EFFECTS.md#marks). Each world
// contact of a cannon round, a laser, a bomb or a missile leaves soot drawn in the texels
// of the surface it lies on; the remastered effects' cooling light covers it,
// and the mark's ember texels go out last.
//
// Laying a mark (marks::lay) is pure geometry with no OpenGL, so the check
// (native/mission/tests/surface_marks.cpp) runs it on synthetic surfaces.
// SurfaceMarks keeps the rings, the atlas and the two draw passes.
#pragma once
#include "city_visibility.hpp"
#include "collision.hpp"
#include "graphics.hpp"
#include "../../../shared/mark_patterns.hpp"
#include "remaster_effects.hpp"
#include "world.hpp"
#include <SDL_opengl.h>
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace woj::mission {
// One world contact that leaves a mark (session.cpp fills Panel::marks).
struct MarkHit {
    std::uint8_t kind=0;            // marks::BULLET, LASER, SCORCH or MISSILE
    std::uint8_t type=0;            // the weapon's type: laser 10, 12, 16, 24; bomb 11, 12, 2; a missile's
    double position[3]{};           // world units: where the round's collision box touched
    float normal[3]{};              // unit, from the collision
    float path[3]{};                // the round's direction of travel (zero: none)
    // A cannon hit's spike, whose hot spot the mark cools from, is scattered
    // by the original across the surface: the move along it (zero: none). The
    // mark lies there, or at the contact when nothing lies under the spike.
    float scatter[3]{};
    // A missile's scorch: its reach, cooling::MISSILE_SCORCH of its
    // explosion's size (docs/MARKS-DESIGN.md#missile-scorch).
    float reach=0;
    std::uint32_t serial=0;         // order of the contacts; seeds the pattern
};

namespace marks {
// The faces a mark may lie on: a region's static city.
struct Surface {
    const WorldMesh* mesh=nullptr;
    const std::vector<WorldRegion::PlacedRange>* placed=nullptr;
    const std::set<CollisionData::PlacementKey>* removed=nullptr;
    const std::map<int,WorldTexture>* textures=nullptr;
    const CityVisibility* visibility=nullptr;   // null: every face is a candidate
};
// The part of a mark on faces that share one texel grid.
struct Group {
    int texture=-1;
    double origin[3]{};             // the reference face's first corner
    double to_texel[2][3]{},t0[2]{};    // world -> surface texel: T = t0 + to_texel * (P - origin)
    double to_world[3][2]{};            // surface texel -> world on that face's plane
    int k=1;                        // a mask texel is k x k surface texels
    std::int64_t i0=0,j0=0;         // the mask's first texel, in mask texels on the surface's grid
    int nx=0,ny=0;
    std::vector<float> vertices;    // triangles: x y z, then s t in mask texels
    std::vector<std::int32_t> placements;   // per triangle: index into placed ranges, or -1
    std::vector<std::uint8_t> soot,ember;   // nx*ny RGBA (factor / 2, dissolve rank), nx*ny LA (ember weight)
};
struct Laid {
    std::vector<Group> groups;
    double centre[3]{};             // where the mark lies: the contact carried onto the surface
    unsigned faces=0;               // faces kept
    std::string why;                // when nothing was laid
};
constexpr unsigned MAX_GROUPS=4;
// How far behind a contact the surface is looked for, along the normal.
constexpr double SURFACE_DEPTH=600;
// Lays a mark: finds the surface behind the contact (along `path`, the
// round's direction of travel, when it goes into the surface; else along the
// normal; null for the normal), the faces around that point, clips them to
// the mark's square, groups them by texel grid and fills each group's mask.
// `usable`: the most mask texels across that fit an atlas cell.
Laid lay(const Surface&,const Pattern&,const double contact[3],const float normal[3],const float* path,int usable);
// The surface point behind a contact, found exactly as lay() finds a mark's
// centre: where a cannon hit's remastered spike stands. False for none.
// face: also takes translucent faces (light can lie on a sign's panel, a mark
// cannot) and gives the normal of the one found.
bool find_surface(const Surface&,const double contact[3],const float normal[3],const float* path,double out[3],float* face=nullptr);
// Evaluates the rules into a laid group's mask again (a scorch that took its
// blast's patches and fires). first: the hit's own group.
void fill(Group&,const Pattern&,const double hit[3],const double e1[3],const double e2[3],bool first);
// The mark's own axes in the hit's plane (cooling::plane_axes, in doubles).
bool axes(const float normal[3],double e1[3],double e2[3]);
} // namespace marks

class SurfaceMarks {
public:
    SurfaceMarks()=default;
    ~SurfaceMarks();
    SurfaceMarks(const SurfaceMarks&)=delete;
    SurfaceMarks& operator=(const SurfaceMarks&)=delete;
    // On at Effects = low and medium; needs a current context. framebuffers:
    // the context can bind offscreen targets (the soot pass then writes only
    // the scene colour). A failure turns the marks off for the session with
    // one line on stderr.
    void configure(bool on,bool framebuffers);
    // The scene's TextureFilteringMode, so a mark is filtered as its surface is.
    void set_sampling(const Sampling&);
    bool on() const {return on_;}
    void reset();

    struct Frame {
        double now=0;                   // the remastered effects' clock (ms)
        unsigned region=0;
        const WorldData* world=nullptr;
        marks::Surface surface;
        bool space=false;               // no city: nothing is laid
    };
    // Lays the hits with a serial above the last taken. latest: the session's
    // newest serial (lower than the last taken after a new mission: reset).
    void update(const Frame&,const std::vector<MarkHit>& hits,std::uint32_t latest);
    // The remastered effects' blasts and ground fires since the last frame:
    // a scorch takes its blast's patches and fires, and each ground fire's char.
    void notes(const Frame&,const std::vector<RemasterEffects::CharNote>& notes);
    // After the opaque city: the soot, multiplied into the scene colour.
    // haze: the scene shader's atmosphere this frame, restored afterwards.
    void draw_soot(const Frame&,const GLdouble view[16],const SceneShader::Haze* haze);
    // With the aftermath: the ember texels, added in the fire's colours.
    void draw_embers(const Frame&,const GLdouble view[16],const RemasterEffects&);

    struct Stats {unsigned marks=0,laid=0,merged=0,dropped=0,triangles=0;};
    const Stats& stats() const {return stats_;}
    // For woj-surface-marks-check: on with no OpenGL (no atlas; nothing is
    // drawn), and what each kept mark is.
    void configure_headless() {reset();on_=wanted_=true;}
    struct View {std::uint32_t serial;unsigned kind,hits,groups,ground_fires;bool pushed,aligned;double born,refreshed;
                 const marks::Pattern* pattern;const std::vector<marks::Group>* laid;const double* centre;};
    std::vector<View> list() const {
        std::vector<View> out;
        for(const auto& m:marks_)if(m.used)
            out.push_back({m.hit.serial,m.hit.kind,m.pattern.hits,unsigned(m.groups.size()),unsigned(m.ground_fires.size()),
                           m.pushed>=0,m.aligned,m.born,m.refreshed,&m.pattern,&m.groups,m.centre});
        return out;
    }

private:
    struct Mark {
        bool used=false;
        MarkHit hit;
        marks::Pattern pattern;
        unsigned region=0,spec=0,weight=1;
        double born=0,refreshed=0,ember_from=0,pushed=-1;
        double centre[3]{};             // where it lies on the surface (marks::Laid::centre)
        bool aligned=false;             // a scorch that took its blast's layout
        std::uint32_t seed=0,blast_seed=0;
        double blast_origin[3]{};
        float blast_normal[3]{};
        std::vector<std::array<double,4>> ground_fires;   // x y z in world, char radius
        std::vector<marks::Group> groups;
        std::vector<int> cells;         // per group
        std::vector<float> draw;        // x y z s t in atlas coordinates
        std::vector<std::int32_t> draw_placements;   // per triangle
    };
    bool lay(Mark&,const Frame&);
    void release(Mark&);
    int take_cell(bool large,const Mark* keep);
    void upload(Mark&);
    void layout(Mark&);
    void add(const MarkHit&,const Frame&);
    double threshold(const Mark&,double now) const;
    void fail(const std::string& why);

    bool on_=false,wanted_=false,framebuffers_=false,trace_=false,reported_=false;
    Sampling sampling_;
    GLuint soot_=0,ember_=0;
    std::vector<Mark> marks_;
    std::vector<int> free_small_,free_large_;
    std::uint32_t last_serial_=0;
    double last_now_=-1;
    std::vector<float> batch_;
    Stats stats_;
};
} // namespace woj::mission
