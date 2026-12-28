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
#include "jet_cards.hpp"
#include "wave_shells.hpp"
#include <SDL_opengl.h>
#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace woj::mission {
struct FireAtlas;struct FireCard;struct FirePlane;struct GroundCard;   // fire_cards.hpp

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
    // The Corsair Plasma's ball (cannon 11, SHP 4903; docs/WEAPON-EFFECTS.md#plasma), with the modelview at
    // the ball, facing the camera, without the shape's scale. Draws the ball and its halo, keeps its tail for
    // aftermath() and, at medium, casts its light; returns false for any other shape, at Original and with
    // the eye inside the ball, where the original is drawn. scale: Q8, 100 for the player's. serial: the
    // ball's number in the burst. age: game clocks since it left. world: its place; velocity in units per
    // millisecond. plasma_note(): each ball of the frame, before the first is drawn.
    void plasma_note(const double world[3]);
    bool plasma_ball(int model,int scale,int serial,double age,const double world[3],const float velocity[3]);
    // What a plasma hit throws and leaves: sparks and, on a hull, a hot spot (one for each place, heated by
    // the hits that follow). drift: the struck craft's velocity in units per millisecond, or null.
    void plasma_hit(const double origin[3],const float normal[3],const float* drift,bool hull,std::uint32_t seed);
    // Its figures, public for the checks. Halo: the halo's level at an age for ball `serial`, one of n that
    // overlap, with a ball of half_pixels on a screen of height pixels. Pop: false when it is over.
    static float plasma_halo(double age,int serial,unsigned n,float halo_half_pixels,float screen_height);
    // Tail: its length, and the part of it drawn this close, from the halo's half-width. Spot: its heat after
    // the part `age` (0 to 1) of its life. Star burst: its radius, with its level at a part of the star's life.
    static float plasma_tail_length(float speed);
    static float plasma_tail_keep(float halo_half_pixels,float screen_height);
    static float plasma_spot_heat(float first,float age);
    // Spot rise: the part of its light it has this long after its first hit. Pop keep: the part of a pop or burst kept this close.
    static float plasma_spot_rise(double since);
    static float plasma_pop_keep(float half_pixels,float screen_height);
    static bool plasma_pop(double age,float* radius,float* level);
    static float plasma_star_radius(int scale);
    static float plasma_star_burst(int scale,float progress,float* level);
    // The part of something this wide that is drawn this close: all under 5% of the screen's height in half-width, none from 18%.
    static float near_keep(float half_pixels,float screen_height);
    struct PlasmaSpot {double origin[3];float heat,size;double until;float rise;};
    std::vector<PlasmaSpot> plasma_spots() const;
    // The EPP and the BBQ-BOMB (docs/WEAPON-EFFECTS.md#epp). energy_contact(): each new contact, before the
    // shots are drawn; surface: the wall or street found behind it. energy_ball(): a shot's ball, drawn in
    // world space; returns false at Original and with the eye inside the ball, where the original is drawn.
    // age: game clocks since it left; surface_clock and pulse_clock: FlightProjectile's (-1: none yet).
    // energy_surface_wanted(): the ball touched a surface whose place is not known yet; energy_surface() gives it.
    // Their glows, hazes, puffs and flames come through effect().
    bool energy_contact_new(const EnergyContact&) const;
    void energy_contact(const EnergyContact&,const double surface[3],const float normal[3],bool found=true);   // found: there is one
    struct EnergyShot {bool bbq=false;std::uint32_t seed=0;double age=0,world[3]{};float velocity[3]{};int surface_clock=-1,pulse_clock=-1;};
    bool energy_ball(const EnergyShot&);
    bool energy_surface_wanted(std::uint32_t seed,int surface_clock) const;
    void energy_surface(std::uint32_t seed,int surface_clock,const double at[3],const float normal[3],bool found=true);
    static std::uint32_t energy_seed(std::uint32_t number) {return number*2654435761u^0x2545f491u;}   // of FlightProjectile::fx_number
    // An EPP ball's added layers, before near_keep: age in clocks, since: clocks since it was first drawn.
    struct EppBall {float bloom=0,bloom_radius=0,turn=0,throb=0,throb_grow=1;};
    static EppBall epp_ball(double age,double since);
    // Their levels over time, in clocks. close: crowd_weight() of the hit's haze.
    static float epp_ball_light(double age);
    static float epp_hit_light(double age,float close);
    static float epp_burn_heat(float heat,double age,double life);
    // A police beacon (docs/WEAPON-EFFECTS.md#beacons; craft glow kind 8, SHP 4981 red and 4983 blue): at medium
    // the lamps a craft shows this frame cast one pool of light, from the lamps' mean place a little above them.
    // beacon_note(): each lamp drawn, before begin(): its craft and slot, this field's scale and its largest, the
    // field's clock, how far (in fields) the frame shows the time before it, its place and the craft's up in eye space.
    // beacon_lights(): begin()'s part, public for the checks. beacon_colour(): a lamp's light for its part of
    // its largest scale. beacon_far(): the part of it left at a distance.
    void beacon_note(std::uint32_t craft,int slot,int model,int scale,int peak,double clock,float lag,const double eye[3],const float up[3]);
    void beacon_lights();
    static void beacon_colour(bool red,float part,float out[3]);
    static float beacon_far(float distance);
    // A missile whose exhaust is the spinning star (types 6, 13, 16, 17, 18; docs/WEAPON-EFFECTS.md#exhausts). The
    // star is exhaust_star()'s; this keeps the wake that aftermath() draws behind it: a thread, sparks and, at medium,
    // its light. launch: the salvo's clock; key: the missile's number in it. velocity in units per millisecond.
    struct Exhaust {int type;float wake,life,reach,level;bool rose;float spark_ms;};
    static const Exhaust* exhaust_spec(int type);
    static float exhaust_fade(float sine);   // what is left of a thread seen at this angle (its sine) to its path
    static float exhaust_far(float part);    // of a thread's heat above EXH_FAR_THREAD, by its star's half-width as a part of the screen's height
    void exhaust(int type,std::uint32_t launch,std::uint32_t key,int scale,const double world[3],const float velocity[3]);
    // The ring of missile 12 (SHP 4902, a Sonic's or a BBQ-ROCKET's third; docs/WEAPON-EFFECTS.md#ring): the factor about the
    // eye that pulls it forward (1 for every other shape and at Original), and its light at medium.
    double ring(const MeshEffect&,int model);
    static double ring_pull(double radius,double distance);
    // Whether a shape is the rays (SHP 5092) of a Sonic's small hit, which are cold (docs/WEAPON-EFFECTS.md#pings).
    static constexpr int RAYS_SHAPE=5092,RING_SHAPE=4902,GLOW_SHAPE=4978,RING_MISSILE=12,PING_MISSILE=15;
    static constexpr int PING_SCALE=1100;   // the glow of missile 15's hit that starts at this scale: a Sonic's ping, a BBQ-ROCKET's puff
    bool cold_rays(const MeshEffect&,int model) const;
    // The ring, the rays, a BBQ-ROCKET's puffs and the glows round a craft the EPP has struck, from cards (hit_parts.hpp).
    // False: the shape is none of them, or the original's is to be drawn. It only gathers, as the jets do.
    enum HitPart {PART_NONE,PART_RING,PART_RAYS,PART_PUFF,PART_ORBIT};
    static HitPart hit_part_of(const MeshEffect&,int model);
    // Whether the renderer draws a shape facing the camera: by its flag, or because it has no direction of its own, as the
    // ring, whose shape has no such flag.
    static bool faces_camera(const MeshEffect& e,std::uint16_t shape_flags) {
        return (shape_flags&0x20) || !(e.use_basis || e.normal.x || e.normal.y || e.normal.z);
    }
    bool hit_part(const MeshEffect&,int model,unsigned age,int turn,double pull=1);
    // A craft's destruction crown (docs/WEAPON-EFFECTS.md#crown): two counter-turning wheels of rays and a glow, in
    // place of the shapes MeshEffect::crown marks (true: not to be drawn), drawn by aftermath(). crown_most(): the most
    // it added to a channel this frame.
    bool crown(const MeshEffect&);
    float crown_most() const {return crown_most_;}
    struct LightNow {double world[3];float radius,rgb[3];bool lamp;};
    std::vector<LightNow> light_list() const;
    void palette_colour(unsigned palette,float heat,std::uint8_t out[3]) const {colour_at(palette,heat,1.f,out);}
    // The checks (woj-remaster-effects-check) have no OpenGL: dry() lists what would be drawn in place of
    // drawing it, seen through `view`; clock() is begin() without OpenGL; dry_end() is aftermath()'s part for
    // these two weapons. pieces(): the particles alive now (share: the part of its heat a BBQ-BOMB's bed spot keeps).
    // asset DRAWN_FIRE: a fire card; layer its type, palette 1 where it sinks into a surface, radius its half-width, level its share of the glare, world in eye space.
    // asset DRAWN_GROUND: a bomb's fire on the ground (GroundCard); layer the atlas' place it shows, radius half its width, level its light, world in eye space.
    // asset DRAWN_JET: a card of jet_cards.hpp; layer its picture (jets::Cell), palette its colour, radius its half-width, world in eye space.
    struct Drawn {int asset;unsigned layer;int palette;float radius,level;double world[3];};
    static constexpr int DRAWN_FIRE=-2;
    static constexpr int DRAWN_JET=-3;
    static constexpr int DRAWN_PART=-4;   // the same for a card of hit_parts.hpp (hit_parts::Cell)
    static constexpr int DRAWN_GROUND=-5;
    struct Piece {int kind,palette;float heat,size,share;double born,life,origin[3];float vel[3];};
    enum PieceKind { SPARK=1,EMBER,HOT_SPOT,AFTERGLOW,FLAME };
    void dry(const double view[16],float pixels_per_unit,float height);
    void clock(double now_ms);
    void dry_end();
    const std::vector<Drawn>& drawn() const {return drawn_;}
    std::vector<Piece> pieces() const;
    std::size_t lights() const {return lights_.size();}
    // A craft's engine glow (descriptor kind 1 or 4 on a bound node; docs/WEAPON-EFFECTS.md#engines) as
    // the first game's engine jet (gp1/src/render/weapon_fx.c engine_jet()), with the modelview at the node
    // in its own axes (hierarchy_pose's position and basis, so the jet runs along the node's -z). shp: the
    // halo's SHP; scale: this field's Q8 scale (the flicker); maximum: the descriptor's; seed: the node's.
    // Draws the jet and returns true, or returns false to have the original halo drawn: at Original, for a
    // halo outside the family, or small on the screen (the halo is the farthest detail version).
    // craft_model: the craft's model (MissionActor::model), for the one model whose round glow has its
    // own level (engine_pod_orb()).
    // layers: which of orb 1, plume 2, core 4 and nozzle 8 are drawn (the player's pods have a plume of their own).
    bool engine_jet(int shp,int scale,int maximum,std::uint32_t seed,int craft_model=0,unsigned layers=15);
    // A run of engine jets (verdict 7, rung 1, 21 December 2026: CPU work only, the same pictures): the
    // additive state the jets draw with is set once for the run instead of for every jet, and the projection
    // and viewport are read once. engine_run_end() restores what engine_jet() restores; call it before
    // anything else is drawn (the original halo) and when the run is over. Without a run engine_jet() sets
    // and restores its state itself, as before.
    void engine_run_begin();
    bool engine_run_end();   // true when a run was open (the caller sets its own state again)
    // The plume's level and heat power (heat' = heat^gamma before the palette is read) for a palette:
    // the four dark-rimmed sequel palettes (5010, 5009, 5008, 5011) have their own (verdict 4).
    static void engine_plume(int palette,float* level,float* gamma);
    // The round glow's level factor for a craft model: 0.5 for model 7234, whose nodes lie inside its
    // pods, 1 for every other model (verdict 6).
    static float engine_pod_orb(int craft_model);
    // The family's palette and size unit R (world units at scale 256) of a halo SHP; false when the SHP
    // is not in the family. Public for the checks.
    static bool engine_family(int shp,int* palette,float* unit);
    // The jet's length factor k for the node's largest U (world units).
    static float engine_length(float unit_peak);
    // The detail version for a size P (the node's largest U on the screen, of the screen's height):
    // 0 near, 1 middle, 2 far, 3 the original halo. now: the node's version so far (above 3: none yet),
    // for the hysteresis.
    static unsigned engine_version(float size,unsigned now);
    // Medium: the screen extent (x0, y0, x1, y1 in drawable pixels) of the engine jets' hot layers drawn
    // this frame, which feed the engines' own glare pass at engine_glare_cut() (graphics.cpp glare());
    // false when none.
    // Once a frame, when the frame's bloom is set up: the extent so far, which it then forgets.
    bool take_engine_glare_rect(int out[4]);
    float engine_glare_cut() const;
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
    // The Corsair Starburst's missile (type 19; docs/WEAPON-EFFECTS.md#tints): its glow in its lock's colour as a flame,
    // with its thread, sparks and, at medium, its share of the salvo's light. tinted_note(): each of them before the first is
    // drawn (only those that burn share their light). turn: the missile's axes in eye space (the modelview's columns, unit length). burning: its engine is lit.
    // Returns false where the original is to be drawn: at Original and with the eye inside the glow.
    // tint_levels(): the layers' levels for n missiles together and these half-widths on the screen (pixels of `height`).
    struct TintShot {int lock=1,scale=0;bool burning=false;std::uint32_t seed=0;double world[3]{};float velocity[3]{};};
    struct TintLevels {float ball=0,halo=0,corona=0,plume=0,nozzle=0,thread_ms=0,spark_gap=1;bool corona_glare=false;};
    void tinted_note(const double world[3],bool burning);
    bool tinted_flame(const TintShot&,const float turn[9],bool engine_light=false);
    static TintLevels tint_levels(bool burning,unsigned n,float half_pixels,float plume_pixels,float height);
    static unsigned tint_palette(int lock);
    static float thread_narrow(float from_end,float length);   // what its thread keeps of its width and light this far from its oldest end
    // A Starburst's (missile 9's) hit on a wall, by the eye's distance: how far its dome is from its close rule (1: whole),
    // and the colour (0..255) of its light at an age, from its usual one.
    static float star_far(float distance);
    static void star_light(double age,const std::uint8_t usual[3],float out[3]);
    static bool star_dome(const MeshEffect&,int model);   // its dome, which lies on the surface as a disc
    static void above(const float middle[3],float distance,float eye[3],float away[3]);
    static void flatten(const float eye[3],const float middle[3],const float towards[3],float keep,float at[3]);
    // The orbital bolt's layers. along: |cos| of the angle between its axis and the line of sight; the half-widths of a disc
    // and of its line in pixels of a screen this high. w: 0 from the side, 1 along; width: the line's, x its own.
    struct OrbitalLook {float w=1,sheath=1,aura=1,line=1,width=1;};
    static OrbitalLook orbital_look(float along,float disc_pixels,float line_pixels,float height);
    // The Warhead: whether both glows are the original's (asked once a mine each frame), and the depth of its balls.
    bool mine_close(std::uint32_t seed,const double red[3],int red_scale,const double blue[3],int blue_scale);
    static float mine_depth(float distance);
    // What the original shows at the player's own muzzles (restored_effects.hpp, docs/WEAPON-EFFECTS.md#restored).
    // The puff at a launch comes through effect() (WeaponFx::launch) as an enemy's does, by launch_levels(): for n puffs
    // that stand together and its half-width in pixels of a screen this high. launch_note(): each of them before the
    // first is drawn. launch_shot(): each missile that left one, every frame: on the first on which its engine burns it
    // throws sparks back. launcher: the craft's velocity and, as `world`, the engine's place; age in clocks.
    // set_inside(): the eye is in the craft, where no sparks are thrown.
    struct LaunchLevels {float cloud=1,heart=1,ignition=1,size=1;};   // size: the cloud's own, against the mesh's
    static LaunchLevels launch_levels(unsigned n,float half_pixels,float height);
    void launch_note(const double world[3]);
    struct LaunchShot {std::uint32_t number=0;int type=0,lock=1;double age=0,world[3]{};float axis[3]{},launcher[3]{};bool burning=false;};
    void launch_shot(const LaunchShot&);
    void set_inside(bool inside) {inside_=inside;}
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
    // The torn cards of the fires bombs left on the ground, gathered for the frame's last fire_cards_flush(). Call it once a
    // frame, after the effects and before that; aftermath() draws their tongues.
    void ground_fires();
    // Sparks, embers, hot spots, scars and the tails of thrown bits, in world
    // space with the world view loaded. Call after the effects.
    void aftermath();
    // Fire cards (fire_cards.hpp): the fire's atlas made or, with `release` or at Original, given back, with the context
    // current (at the start, when the graphics settings change, at the end); and what has gathered of them drawn,
    // before anything that is not added to the picture and after the last effect.
    void fire_textures(bool release=false);
    void fire_cards_flush();
    bool fire_cards_waiting() const {return !fire_batches_.empty();}
    // Jets and flames (jet_cards.hpp), from pictures in the fire atlas; false: they are not there (Original, or a driver
    // that refused the atlas) and the original's shape is to be drawn. The first two take the modelview of the craft, the
    // last that of the world. All of them only gather: fire_cards_flush() draws.
    bool jets_ready() const;
    bool muzzle_flash(const double muzzle[3],int scale,std::uint32_t shot);
    bool jet_plume(const double root[3],const double axis[3],const jets::Plume&,bool middle,std::uint32_t key,double ms);
    bool exhaust_star(int model,int scale,int rotation,const float tint[3],const double eye[3],std::uint32_t key,std::uint32_t field);
    bool raptor_gout(const double muzzle[3],const double axis[3],std::uint32_t shot);
    // The spherical wave's sheet (wave_shells.hpp), at the same times as the fire atlases.
    void wave_texture(bool release=false);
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
    // Engine jets are counted apart: the jets drawn and their triangles, which triangles leaves out.
    struct Stats {std::uint64_t effects=0,triangles=0,particles=0,engines=0,engine_triangles=0;};
    const Stats& stats() const {return stats_;}

private:
    struct Particle {
        std::uint8_t kind=0,palette=0,soft=0;
        bool torn=false;                         // a bomb's hot patch: its rim is torn (disc())
        float heat=0,size=0,gravity=0,drag=1,light=0;
        double born=0,life=0,first=0;            // first: a Corsair Plasma spot's first hit
        double origin[3]{};
        float vel[3]{},normal[3]{};
        std::uint32_t seed=0,bomb=0;             // bomb: a BBQ-BOMB's pieces: its ball's seed
    };
    struct Event {std::uint8_t kind=0;double time=0;double origin[3]{};};
    // A bomb's blast whose aftermath has started, and the fireballs it runs out (blast_fire).
    struct Blast {double origin[3]{};float normal[3]{};std::uint8_t spec=0;double born=0;bool surface=false;};   // surface: on one, not on a craft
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
    // The Corsair Plasma: the balls of this frame, the tails and pops to draw in aftermath().
    struct PlasmaTail {double head[3]{};float dir[3]{},length=0,start=0,level=0;};
    struct PlasmaPop {double origin[3]{};float radius=0,level=0;};
    std::vector<std::array<double,3>> plasma_balls_;
    std::vector<PlasmaTail> plasma_tails_;
    std::vector<PlasmaPop> plasma_pops_;
    bool plasma_effect(const MeshEffect&,int model,double age,float progress,int scale,std::uint32_t seed);
    void draw_plasma(float ppu,float height);
    void draw_plasma_pops();
    // The EPP and the BBQ-BOMB: the balls seen lately, the contacts of the last moments, this frame's flames and puffs
    // and how far each thrown glow has shed its sparks.
    struct EnergyBall {std::uint32_t seed=0;bool bbq=false;double born=0,seen=0,age=0,world[3]{},surface[3]{};
                       float vel[3]{},normal[3]{};int births=0,embers=0,surface_clock=-1,placed_clock=-1,pulse_clock=-1;
                       double searched[3]{};bool on_surface=false;};
    struct EnergyHit {EnergyContact::Kind kind{};std::uint32_t serial=0;double born=0,at[3]{},surface[3]{};float normal[3]{};};
    struct BbqFlame {double at[3]{};float normal[3]{};float level=0,play=0,age=0;std::uint32_t seed=0,bomb=0;};
    struct BbqPuff {double at[3]{};float radius=0,picture=0,level=0;};   // the fire inside one of its puffs
    std::vector<EnergyBall> energy_balls_;
    std::vector<EnergyHit> energy_hits_;
    std::vector<BbqFlame> bbq_flames_;
    std::vector<BbqPuff> bbq_puffs_;
    struct Shed {double seen=0;int births=0;};
    std::unordered_map<std::uint32_t,Shed> shed_;
    bool dry_=false;
    std::vector<Drawn> drawn_;
    float distance_to(const double world[3]) const;
    float keep_near(const double world[3],float radius) const;     // near_keep() at its place
    float weight_large(const double world[3],float radius) const;  // crowd_weight() at its place
    float dome_keep(const double world[3],const Vec3& normal,float reach) const;
    void piece(const double world[3],int asset,unsigned layer,float progress,float radius,int palette,float level,const float* turn=nullptr);
    EnergyBall& energy_follow(const EnergyShot&);
    void epp_heart(const double world[3],const EppBall&,float fade,std::uint32_t seed);
    struct Crackle {float size,slow,fast,life_low,life_high,gravity;};
    void crackle(const double from[3],const float carried[3],double age,const Crackle&,unsigned palette,float heat,std::uint32_t seed);
    void hemisphere(const double at[3],const float normal[3],unsigned count,float low,float speed_low,float speed_high,float life_low,float life_high,
                    float drag,float size,int kind,unsigned palette,float heat,std::uint32_t seed);
    void flame_embers(const double at[3],const float normal[3],unsigned count,double age,std::uint32_t bomb,std::uint32_t seed,bool bed=false);
    unsigned bomb_pieces(std::uint32_t bomb) const;
    void bed_spot(const MeshEffect&,const float normal[3],double age,std::uint32_t bomb,std::uint32_t seed);
    bool bed_glows(const Particle&) const;
    float bed_share(const Particle&) const;
    bool epp_effect(const MeshEffect&,int model,double age,float progress,int scale,std::uint32_t seed);
    bool bbq_effect(const MeshEffect&,int model,double age,float progress,int scale,std::uint32_t seed);
    void draw_energy();
    unsigned particles_free() const;
    // Beacons, exhausts, the Sonic's pings and the destruction crown.
    struct Lamp {std::uint32_t craft;bool red;float part,peak;double eye[3];float up[3];int slot;};
    struct LampScale {double clock=-1;int now=0,before=0;};
    struct LampCraft {double world[3]{},clock=-1;float vel[3]{};};
    std::vector<Lamp> lamps_;
    std::unordered_map<std::uint32_t,LampScale> lamp_scales_;
    std::unordered_map<std::uint32_t,LampCraft> lamp_craft_;
    struct Wake {int type=0;std::uint32_t launch=0,key=0,seed=0;double born=0,seen=0,spark=0,tip[3]{};float vel[3]{},half=0;bool here=false;
                 std::vector<std::array<double,4>> points;};
    std::vector<Wake> wakes_;
    struct Ping {double at[3]{};float normal[3]{},share=1,glow=0;bool wave=false;double age=0;};   // glow: its radius, wave: the ping itself
    struct PingSeen {std::uint32_t serial=0;double born=0,at[3]{};};
    std::vector<Ping> pings_;
    std::vector<PingSeen> pings_seen_;
    std::vector<std::array<double,3>> rings_;   // this frame's, one light each
    struct Crown {std::uint32_t group=0;double at[3]{};float turn[2]{},tip[2]{},left[2]{},glow=0;};
    std::vector<Crown> crowns_;
    float crown_most_=0;
    bool ping(const MeshEffect&,int model,double age,int scale);
    void draw_exhausts(float ppu,float height);
    void draw_pings();
    void draw_crowns();
    // The Corsair Starburst's missiles of this frame (tinted_flame()), those that cast light, and the Warheads whose glows are the original's.
    struct TintSeen {double world[3];float vel[3];unsigned palette;float rise;};
    std::vector<std::array<double,3>> tinted_;
    std::vector<TintSeen> tint_shots_;
    void tinted_path(const TintShot&,const TintLevels&,unsigned palette,bool engine_light);
    void tinted_lights();
    static void tint_colour(int lock,unsigned heat,std::uint8_t out[3]);
    // The player's launches: this frame's puffs, the missiles that left one (n: the most puffs that stood with its own)
    // and the sparks thrown lately.
    struct LaunchSeen {std::uint32_t number=0;double seen=0,first[3]{};unsigned n=1;bool done=false;};
    struct LaunchThrown {double time=0;unsigned count=0;};
    std::vector<std::array<double,3>> launch_puffs_;
    std::vector<LaunchSeen> launch_seen_;
    std::vector<LaunchThrown> launch_thrown_;
    bool inside_=false;
    unsigned launches_near(const double world[3]) const;
    struct Mine {bool sprites=false;double seen=0;};
    std::unordered_map<std::uint32_t,Mine> mines_;
    struct Thrown {double origin[3]{};float vel[3]{};float size=0,heat=0;std::uint8_t palette=0;bool laser=false;};
    struct Vertex {float x,y,z;std::uint8_t r,g,b,a;};
    struct Bolt {float tail[3],head[3],width;BoltLook look;std::uint32_t seed;};
    // Something falling: its thread's points (x, y, z, time) and where it is now.
    struct Fall {std::uint32_t seed=0;std::uint8_t spec=0,palette=0;float size=0;double seen=0,spark=0,born=0;
                 double tip[3]{};std::vector<std::array<double,4>> points;float life=0;};   // life: a tinted missile's thread's, in ms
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
    void disc(const float centre[3],const float n[3],float radius,const std::uint8_t rgb[3],unsigned sides,float bloom,const std::uint32_t* torn=nullptr);
    void polygon(const float (*at)[3],const std::uint8_t (*rgb)[3],unsigned n,float bloom);
    void flush();
    void gamma_curve(std::uint8_t curve[256]) const;
    bool fire_atlas_ready(FireAtlas&,const std::uint8_t* pictures,int size,int cells,int grid) const;
    static void fire_atlas_release(FireAtlas&);
    void fire_card(const double centre[3],const FireCard&);
    void ground_card(const double centre[3],const GroundCard&);
    static jets::View jet_view();
    void jet_cards(const std::vector<jets::Card>&,int cell=jets::BLOCK_CELL);
    // A fire of a type (fire_art.h) at `progress` of its run in place of the original's sprite of this half-width.
    // turn, radians: about the line of sight; plane: the surface it burns on, or null; among: its share of the glare of
    // the fires it stands with (Medium). False: there is no atlas, the original is drawn.
    bool fire(int type,const double centre[3],float half,float progress,float turn,const FirePlane* plane,float among);
    std::shared_ptr<FireAtlas> fire_;
    struct FireVertex {float x,y,z,w,u,v;std::uint8_t rgba[4];};
    struct FireBatch {GLuint texture;float bloom;std::vector<FireVertex> vertices;std::vector<std::uint16_t> indices;bool twice=false;};   // twice: the draw doubles its colours
    std::vector<FireBatch> fire_batches_;
    // The spherical wave (wave_shells.cpp): its sheet, the version each shell got when it started, and room to build one in.
    bool wave_shell(const MeshEffect&,int model,double age);
    struct WaveSeen {std::uint32_t serial=0;double seen=0;int version=0;};
    GLuint wave_sheet_=0;
    int wave_gamma_=0;
    std::vector<WaveSeen> wave_seen_;
    std::vector<wave_shells::Vertex> wave_vertices_;
    std::vector<std::uint16_t> wave_indices_;
    // A modelview's mesh axis in world space.
    void world_axis(const GLdouble model[16],int axis,float out[3]) const;

    bool enabled_=false,trace_=false;
    int gamma_=0;
    bool built_=false;
    std::uint8_t own_[18][256][3]{};          // the first game's PALETTE_LASER, hazgrn's PALETTE_HAZE_GREEN, SHP 4903's PALETTE_CORSAIR, PALETTE_EPP and PALETTE_EPP_PULSE,
                                             // PALETTE_EXHAUST_ROSE, PALETTE_EXHAUST_WHITE, PALETTE_SONIC, PALETTE_CROWN, PALETTE_COLD, PALETTE_TINT's eight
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
    struct Light {double world[3];float vel[3],radius,rgb[3];bool lamp;};   // lamp: a beacon's, never merged and the first to go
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
    // Engine jets (engine_jet): the stretch along z of the layer being drawn (its normals are the
    // unstretched mesh's), the rim fade of its hot layers, the share of the glare gain they write, and
    // whether a hot layer drawn now feeds the engines' own glare extent.
    // heat_gamma_: the power the layer's heat is raised to before its palette is read (engine_plume()).
    float layer_stretch_=1.f,hot_rim_=0.f,glare_scale_=1.f,bloom_scale_=1.f,heat_gamma_=1.f;
    float depth_scale_=1.f;                   // a layer drawn flat towards the eye (mine_glow()),
    bool on_surface_=false;                   // or as a disc on the surface that was hit (star_dome())
    bool engine_hot_=false,engine_glare_=false;
    float engine_box_[4]{};                   // x0 y0 x1 y1, drawable pixels
    GLdouble engine_projection_[16]{};
    GLint engine_viewport_[4]{};
    bool engine_run_=false,engine_run_state_=false;   // inside a run; the run's state is set
    GLboolean engine_run_cull_=GL_FALSE,engine_run_blend_=GL_FALSE,engine_run_depth_mask_=GL_TRUE;
    void engine_state_set();
    void engine_extent(const GLdouble model[16]);
    struct EngineNode {std::uint8_t version=0xff;double seen=0;};
    std::unordered_map<std::uint32_t,EngineNode> engine_nodes_;
};

}
