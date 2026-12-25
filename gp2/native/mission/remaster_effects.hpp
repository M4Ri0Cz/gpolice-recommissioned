#pragma once
// [Graphics] Effects = low: the first game's remastered weapon effects drawn in
// place of the sequel's weapon shapes (docs/WEAPON-EFFECTS.md).
//
// The meshes, palettes and shading are the first game's own
// (gp1/src/render/weapon_fx_assets.h, baked from Blender; gp1/src/render/
// weapon_fx.c emit()). Each replaced shape is drawn where, and as large as,
// the sequel would draw the original, so collision, timing and sound are the
// sequel's. What the first game adds after a hit (sparks, embers, a hot spot
// or a laser's scar) moves on the game clock as a function of its age alone,
// so it pauses with the game and repeats exactly in a replay.
#include "effects.hpp"
#include <SDL_opengl.h>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace woj::mission {

class RemasterEffects {
public:
    // level: [Graphics] Effects, 0 original (nothing drawn here), 1 low,
    // 2 medium (low with the first game's glare and cast light,
    // docs/WEAPON-EFFECTS.md#medium). gamma: [Graphics] GammaCorrection
    // (-4..10, 0 normal); the palettes follow it as the first game's do.
    void configure(int level,int gamma);
    bool enabled() const {return enabled_;}
    bool medium() const {return medium_;}
    // In space nothing falls: the remastered sparks and embers keep their
    // drag but lose their gravity, as the original's own particles do
    // (gravity=!space in impact_effects.hpp). Set each frame by the renderer.
    void set_space(bool space){space_=space;}
    // A particle's place and speed at an age (ms) from its start: the first
    // game's per-frame drag and gravity solved exactly. Public for the checks.
    static void particle_path(const double origin[3],const float start[3],float gravity,float drag,bool space,
                              double age,double pos[3],float vel[3]);
    // Medium: the screen rectangle (x0, y0, x1, y1 in drawable pixels) of the
    // hot layers drawn this frame, which feed the glare; false when none.
    bool glare_rect(int out[4]) const;
    // Medium: the lights the last frame's effects cast, for this frame's
    // light pass over the opaque world. Lights are gathered while the effects
    // are drawn, which is after that pass, so each frame applies the last
    // frame's lights, moved on by their velocity to now_ms. view: this frame's
    // world view; projection and viewport: the scene's. Fills up to
    // CAST_LIGHTS lights, strongest on the screen first (eye-space position
    // and radius; colour), and their screen rectangle (x0, y0, x1, y1), and
    // returns how many.
    static constexpr unsigned CAST_LIGHTS=16;
    struct CastLight {float position[4],colour[3];};
    unsigned cast_lights(double now_ms,const GLdouble view[16],const GLdouble projection[16],const GLint viewport[4],
                         CastLight out[CAST_LIGHTS],int rect[4]) const;
    // Lights are waiting for this frame's light pass.
    bool lights_pending() const {return medium_ && !lights_.empty();}
    // Once a frame before the effects: the game clock in milliseconds at the
    // presented moment (between fields when frames are interpolated), and the
    // world view (modelview with no model transform).
    void begin(double now_ms,const GLdouble view[16]);
    // A weapon effect, with the modelview already holding the original's
    // placement (origin and orientation, without its roll and scale). Draws
    // the remastered form and returns true, or returns false to have the
    // original drawn. camera_facing: the original is a screen-aligned sprite.
    bool effect(const MeshEffect&,int model,bool camera_facing);
    // A missile's engine glow (SHP 4981-4984, 4987) with the modelview at the
    // tail in the missile's own axes. scale: the glow's Q8 scale.
    // The orbital enemy cannon's round (SHP 5055-5057) as the first game's bolt mesh, in the shape's frame.
    // velocity in units per millisecond (for its light at medium).
    bool orbital_bolt(int model,std::uint32_t seed,const float velocity[3]);
    // The Corsair Warhead's pulsing glows as the mote's round glow (camera-facing modelview at the glow).
    bool mine_glow(int model,int scale);
    bool missile_flame(int model,int scale,std::uint32_t seed);
    // A falling bomb's glow (docs/WEAPON-EFFECTS.md#falls): SHP 4981 at scale
    // 128 or 4983 at 128 (the first game's BMB-500 fall, red-gold or blue) and
    // 4983 at 212 (its BMB-1000 fall). With the modelview at the glow, facing
    // the camera, it draws the first game's beating bomb light and keeps the
    // bomb's thread and shed sparks for aftermath(), and returns true; for any
    // other glow, or with the eye inside the glow, it returns false and the
    // original is drawn. world: the glow's position; velocity in units per
    // millisecond; age: milliseconds since the release.
    bool bomb_fall(int model,int scale,std::uint32_t seed,double age_ms,const double world[3],const float velocity[3]);
    // A missile in flight (docs/WEAPON-EFFECTS.md#flight): with its engine
    // glow's model and scale, keeps the first game's lingering thread and shed
    // sparks for aftermath(). world: the glow's position; velocity in units per
    // millisecond. Draws nothing itself.
    // engine_light: the sequel lights the city around this missile itself for
    // its whole flight (urban_missile_light's wide light), so at medium it
    // casts no travelling light of its own.
    void missile_path(int model,int scale,std::uint32_t seed,const double world[3],const float velocity[3],bool engine_light=false);
    // A cannon round's or a laser's Gouraud bolt, drawn by the caller as the
    // original, gets the first game's tracer treatment in its own colours: a
    // soft halo and a hot line along it with a shimmer running down it, and a
    // white-hot head. The modelview holds the bolt's placement and scale;
    // (x, y, tail_z..head_z) and half_width are one needle's centre line and
    // extent in the mesh (a mesh may hold several). edge, mid, core: its
    // colours, darkest to brightest (0..255). seed sets the shimmer's phase.
    // velocity: the shot's, in units per millisecond (for its light at medium).
    struct BoltLook {std::uint8_t edge[3],mid[3],core[3];bool laser;};
    void bolt(float x,float y,float tail_z,float head_z,float half_width,const BoltLook&,std::uint32_t seed,
              const float* velocity=nullptr);
    // Sparks, embers, hot spots, scars and the tails of thrown bits, in world
    // space with the world view loaded. Call after the effects.
    void aftermath();
    // For the surface marks (surface_marks.hpp, docs/MARKS-DESIGN.md): each
    // bomb blast started and each ground fire left since the last call, so the
    // scorch's char lies under the patches and fires that glowed there.
    // blast: origin, normal, spec and the seed of its patches and fires;
    // otherwise a ground fire of `size` at origin.
    struct CharNote {double origin[3];float normal[3];float size;std::uint32_t seed;std::uint8_t spec;bool blast;};
    std::vector<CharNote> take_char_notes() {std::vector<CharNote> out;out.swap(char_notes_);return out;}
    // An ember's colour at a heat (0..1): the fire palette, or the laser's.
    void ember_colour(bool laser,float heat,std::uint8_t out[3]) const;
    // Forget every particle (a new mission, a replay that went back in time).
    void reset();
    struct Stats {std::uint64_t effects=0,triangles=0,particles=0;};
    const Stats& stats() const {return stats_;}

private:
    struct Particle {
        std::uint8_t kind=0,palette=0,soft=0;
        float heat=0,size=0,gravity=0,drag=1,light=0;
        double born=0,life=0;
        double origin[3]{};
        float vel[3]{},normal[3]{};
        std::uint32_t seed=0;
    };
    struct Event {std::uint8_t kind=0;double time=0;double origin[3]{};};
    // A bomb's blast whose aftermath has started, and the fireballs it runs out (blast_fire).
    struct Blast {double origin[3]{};float normal[3]{};std::uint8_t spec=0;double born=0;};
    struct Fire {double pos[3]{};double time=0,next=0;};
    void spawn_bomb(const Blast& b,std::uint32_t seed);
    void blast_fire(std::uint32_t serial,const GLdouble placed[16]);
    std::vector<Blast> blasts_;
    std::vector<CharNote> char_notes_;
    // The hits of this frame and the last, for light shared among those that stand together (crowd).
    struct Hit {double origin[3]{};float radius=0;std::uint8_t kind=0;int palette=0;};
    unsigned hits_near(const std::vector<Hit>& list,const double origin[3],float radius,unsigned kind,int* palette) const;
    void hit_note(const double origin[3],float radius,unsigned kind,int palette);
    float crowd(const double origin[3],float radius,unsigned kind);
    std::vector<Hit> hits_,old_hits_;
    std::unordered_map<std::uint32_t,Fire> fires_;
    struct Thrown {double origin[3]{};float vel[3]{};float size=0,heat=0;std::uint8_t palette=0;bool laser=false;};
    struct Vertex {float x,y,z;std::uint8_t r,g,b,a;};
    struct Bolt {float tail[3],head[3],width;BoltLook look;std::uint32_t seed;};
    // Something falling: its thread's points (x, y, z, time) and where it is now.
    struct Fall {std::uint32_t seed=0;std::uint8_t spec=0,palette=0;float size=0;double seen=0,spark=0,born=0;
                 double tip[3]{};std::vector<std::array<double,4>> points;};
    void draw_threads(float ppu,float height);
    void follow(std::uint32_t seed,unsigned spec,int palette,float size,const double world[3],const float velocity[3],int model,int scale);
    void bolt_colour(const BoltLook&,float heat,float gain,std::uint8_t out[3]) const;
    void draw_bolts(float ppu,float height);
    struct Batch {float bloom;std::vector<Vertex> vertices;std::vector<std::uint16_t> indices;};

    void layer_colours();
    const std::uint8_t (*palette(unsigned id) const)[3];
    void colour_at(unsigned palette,float heat,float gain,std::uint8_t out[3]) const;
    bool draw_asset(int asset,float progress,unsigned skip,int from,int to,const float* levels);
    bool emit(int asset,int detail,unsigned layer,float progress,int palette,float level);
    Particle* particle_new();
    bool event_new(unsigned kind,const double origin[3],float reach,double window);
    void spawn_impact(const double origin[3],const float normal[3],float size,unsigned palette,std::uint32_t seed);
    void spawn_explosion(const double origin[3],float size,std::uint32_t seed);
    void spawn_laser_hit(const double origin[3],const float normal[3],float first_size,std::uint32_t seed);
    void particle_state(const Particle&,double age,double pos[3],float vel[3]) const;
    void streak(const float head[3],const float dir[3],float length,float width,const std::uint8_t hot[3],const std::uint8_t cold[3],float bloom);
    void disc(const float centre[3],const float n[3],float radius,const std::uint8_t rgb[3],unsigned sides,float bloom);
    void polygon(const float (*at)[3],const std::uint8_t (*rgb)[3],unsigned n,float bloom);
    void flush();
    // A modelview's mesh axis in world space.
    void world_axis(const GLdouble model[16],int axis,float out[3]) const;

    bool enabled_=false,trace_=false;
    int gamma_=0;
    bool built_=false;
    std::uint8_t own_[2][256][3]{};          // the first game's PALETTE_LASER, and hazgrn's PALETTE_HAZE_GREEN
    std::vector<std::array<std::uint8_t,3>> adjusted_;   // every palette under the gamma level
    double now_=0,last_now_=-1;
    GLdouble view_[16]{},eye_[3]{};
    float pixels_per_unit_=0;                 // screen half-height times the projection's cot(fov/2)
    float screen_height_=0;
    std::vector<Particle> particles_;
    std::vector<Event> events_;
    std::vector<Thrown> thrown_;
    std::vector<Bolt> bolts_;
    std::vector<Fall> falls_;
    std::unordered_map<std::uint32_t,double> seen_;   // effects whose aftermath has started
    std::vector<Batch> batches_;
    std::vector<float> positions_;
    std::vector<std::uint8_t> colours_;
    std::vector<std::uint16_t> indices_;
    Stats stats_;

    // Medium (docs/WEAPON-EFFECTS.md#medium).
    struct Light {double world[3];float vel[3],radius,rgb[3];};
    void light_at(const double world[3],float radius,unsigned palette,float heat,float intensity,const float* vel=nullptr);
    void light_rgb(const double world[3],float radius,const float rgb[3],const float* vel);
    // The world position mesh_z along a modelview's own z axis (with its scale).
    void world_at(const GLdouble model[16],double mesh_z,double out[3]) const;
    void note_glare(const double eye[3],double radius);
    bool medium_=false,space_=false;
    std::vector<Light> lights_;               // gathered this frame, applied in the next
    double lights_time_=0;
    GLdouble projection_[16]{};
    GLint viewport_[4]{};
    bool glare_=false;
    float glare_box_[4]{};                    // x0 y0 x1 y1, drawable pixels
};

}
