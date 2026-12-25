/* Remastered effects (docs/WEAPON-EFFECTS.md), [Graphics] Effects.
 *
 * The original draws each weapon effect as a small textured shape: a
 * three-sided tracer needle, crossed quads, billboards and flipbook frames.
 * This module recognises those shapes as the engine draws them, by archive
 * location (weapon_fx_catalog.h), and draws an animated 3D mesh authored in
 * Blender (weapon_fx_assets.h) at the same transform, in the same place in the
 * draw order, while the original shape's own packets are held back. The
 * engine still decides when and where every effect appears.
 *
 * Around those events the module keeps a little of its own (the aftermath,
 * below): sparks thrown from a hit, embers out of an explosion, a hot spot
 * left on the surface, an afterglow, and a ribbon that joins the glows a
 * missile leaves behind. They start from an engine effect, live for a second
 * or two on the game clock and touch nothing in the game. At the medium level
 * each effect also names a light, which the renderer casts on the world
 * already drawn (gp_render_fx_lights), and its hot layers drive the bloom
 * harder. Low is everything here that every renderer can draw.
 *
 * Since 15 December 2026 a missile in flight is followed from frame to frame
 * (the flight, below): it leaves a thread that cools for a few seconds, sheds
 * sparks, throws a short back-blast when its engine lights and, at medium,
 * lights what it passes in its own colour. The engine's lens flare discs are
 * drawn as smooth discs in the engine's place, size and tint (the flare).
 *
 * Later on 15 December 2026 what falls is followed as well (the bombs, below):
 * a bomblet, whose body the engine still draws, carries a small burning fuse,
 * leaves a thread that cools in under a second and sheds sparks; its burst
 * throws debris along the ground, sends a faint ripple out in the haze's own
 * blue-grey and leaves a scorch that cools for a few seconds with small
 * flames on it. A 500 kg or 1000 kg bomb's glow is a round light that beats
 * faster as it falls, leaves a thread and sheds sparks; its blast throws a
 * fan of debris and embers that rain back, and leaves a scorch and lines of
 * small fires where its own fire ran along the ground.
 *
 * On 16 December 2026 the laser was added (the laser, below): its bolt is
 * the bolt mesh in the engine glow's red-gold, with a short afterimage, a
 * flare at the gun and, at medium, a red light that travels with it; where it
 * strikes, the red haze is a dome in the haze's own colours, sparks fly off
 * the surface, and a scar is left that grows hotter the longer the stream
 * stays on it and cools for two seconds after. */
#include "weapon_fx.h"
#include "surface_marks.h"
#include "weapon_fx_assets.h"
#include "weapon_fx_catalog.h"
#include "engine_geometry.h"
#include "native_render.h"
#include "win32hle.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_VERTICES=GP_WEAPON_FX_MAX_VERTICES, MAX_INDICES=GP_WEAPON_FX_MAX_INDICES, INSTANCES=160 };
typedef struct {
    uint32_t model,last_tick,frame_tick,seed,serial;
    uint16_t first_scale,last_scale;
    uint8_t kind,frame,used,fresh; /* fresh: first drawn by this call of track() */
    float frame_ms;
    /* Where the engine last put it and how fast it is moving it, in world
     * units per millisecond of game clock (see drift()). */
    int32_t origin[3];uint32_t origin_tick;float vel[3];uint8_t placed;
    uint8_t burst; /* a flash: it is a Starburst submunition's (see crowd()) */
    uint8_t bomb;  /* a burst, a fireball or a shock ring: what fell there (FALL_*, see the bombs) */
    uint32_t fire_tick; /* a fireball of a bomb's blast: when it next leaves a fire on the ground (0: it has left none) */
    uint8_t laser; /* a spike or a thrown bit: it is a laser hit's (see the laser) */
    /* A cannon or laser world hit's spike or thrown bit stands on the surface
     * (stand()): the serial of its hit's anchor (0: none), where it stands
     * once that is known (stood: STOOD_ON or STOOD_OFF), and, for a spike
     * whose aftermath waits with it, the hit's own moment. */
    uint32_t anchor,hit_tick;float shift[3];uint8_t stood,waits;
} instance;
enum { STOOD_ON=1, STOOD_OFF };
/* Cannon and laser world hits stand on the surface, at the point their marks
 * lie (docs/WEAPON-EFFECTS.md#marks-surface). One anchor per hit, kept at the
 * place the original put it: its spike, its haze and a laser's thrown bits
 * find it there. Its surface is known a frame after the hit (surface_marks.h),
 * and until then the hit waits (ANCHOR_WAIT). */
typedef struct {
    int32_t origin[3];   /* where the original put the hit */
    float shift[3];      /* from there to the surface point (ANCHOR_ON) */
    uint32_t serial,seed;
    uint32_t follow;     /* a second spike of one hit (event_new): the first's anchor, whose answer it takes */
    uint32_t born,used;  /* the frames it was made and last used */
    uint8_t state,laser,asked;
} anchor;
enum { ANCHORS=64, ANCHOR_WAIT=1, ANCHOR_ON, ANCHOR_OFF };
/* What the engine's camera is in this frame: where it is, its matrix (world
 * to camera, with the field of view in its columns) and the projection. */
typedef struct {
    int ok;int32_t eye[3];float c[9];
    float near_z,far_z,focal_x,focal_y,origin_x,origin_y,depth_k;
} view_state;
typedef struct {
    float a[9],t[3];     /* camera = t + v . a (v in mesh units) */
    float eye[3];        /* camera position in mesh units */
    float near_z,far_z,focal_x,focal_y,origin_x,origin_y,depth_k;
} placement;
/* A round layer is drawn from the version of its mesh that suits its radius on
 * screen, in pixels (docs/WEAPON-EFFECTS.md#detail). */
enum { NEAR_PIXELS=96, MIDDLE_PIXELS=20 };
/* The aftermath (docs/WEAPON-EFFECTS.md#aftermath). World units are the
 * engine's. +Y is up: hovering over Mission 1's pad the craft's muzzle flash
 * is at Y 35,475 and its shots strike the pad below at Y 24,465, where the
 * hit's normal is +Y (GP_WEAPON_FX_TRACE=2, 13 December 2026). So things fall
 * towards -Y (GRAVITY_Y). Speeds are per millisecond of game clock. */
enum { PARTICLES=512, EVENTS=24, BEADS=96, FLAMES=12, MOTES=48, LIGHTS=48, BATCH_VERTICES=6144, BATCH_INDICES=9216 };
enum { P_FREE, P_SPARK, P_EMBER, P_HOTSPOT, P_AFTERGLOW, P_WISP, P_FLAME, P_GLINT };
#define GRAVITY_Y -1.f
#define SHELL_CLEAR 1.3f      /* a bomb's glow: the camera sees it from inside until it is this many radii from its centre, */
#define SHELL_INSIDE .7f      /* in a shell grown to keep the camera no more than this far out from the centre */
#define SCORCH_LIGHT .45f     /* the light a bomb's scorch casts as it starts to cool (medium) */
#define RIBBON_REACH 22000.f /* trail glows are dropped about 9,375 units apart */
#define SPRITE_HALF 3323.f   /* half-width of a camera-facing sprite at scale 256 */
/* The launch haze starts at scale 124; in a Firestreak's explosion the same
 * shape starts at 764 and 1,100. A Firestreak drops its trail glows at scale
 * 164 and its explosion throws the same glow at 20 (GP_WEAPON_FX_TRACE=2,
 * 13 December 2026). */
enum { EXPLOSION_HAZE_SCALE=300, TRAIL_GLOW_SCALE=100 };
/* GpHazebom is a quad of half-width 2,001 (measured with GP_WEAPON_FX_TRACE=3
 * at scale 1,200, 13 December 2026); the impact dome stands for one of 3,012. */
#define BURST_HAZE_SIZE .664f
/* The shock ring seen from near its own plane: below this sine of the angle
 * between the view and the plane it is flattened to SHOCK_EDGE_DEPTH of its
 * depth and dimmed to SHOCK_EDGE_LEVEL of its light at edge-on. */
#define SHOCK_GRAZE .5f
#define SHOCK_EDGE_DEPTH .12f
#define SHOCK_EDGE_LEVEL .12f
typedef struct {
    double pos[3];float vel[3],normal[3];
    float size,heat,gravity,drag;
    float light; /* a hot spot: the reach of the light it casts at medium (a bomb's scorch); 0 for none */
    uint32_t born,seed;uint16_t life;uint8_t kind,palette;
    uint8_t soft; /* it fades as it comes close to the camera (near_keep): what a bomb throws, sheds and leaves; 2: and it stays thin there (thin).
                   * An afterglow: 1 a bomblet's, which lies on the surface; 2 a blast's, which does where it is large on the screen.
                   * A hot spot: 3 a laser's scar (see the laser) */
} particle;
typedef struct { int32_t origin[3];uint32_t tick;uint8_t kind; } event;
/* palette: its colour. line: which missile's trail it belongs to (the
 * variant of its engine glow), so two kinds of missile never share a ribbon. */
typedef struct { int32_t origin[3];float size,heat;uint32_t serial;uint8_t palette,line; } bead;
/* A glowing bit the engine is throwing: it gets a tail (see aftermath()). */
typedef struct { int32_t origin[3];float vel[3],size,heat;uint8_t palette,soft; /* soft: its tail fades and stays thin near the camera (a laser hit's) */ } mote;
typedef struct { float cam[3],radius,rgb[3],score; } light;
/* The flight (docs/WEAPON-EFFECTS.md#flight). A missile is known by the model
 * of its engine flame; a record gives it an age and a velocity, which one draw
 * of the flame does not have. Speeds are world units per millisecond of game
 * clock: a Firestreak flies at about 55, a hypervelocity missile at about 530
 * (docs/WEAPON-EFFECTS.md#sizes-missiles). */
enum { LAYER_SLOTS=8, MISSILES=32, WAKES=448, PUFFS=8, HITS=64 };
enum { WAKE_STEP_MS=70, WAKE_LIFE_MS=2600, SPLIT_MS=260, PUFF_WINDOW_MS=450 };
/* The lingering trail keeps a point of the path every WAKE_STEP_MS, or sooner
 * for a missile that has covered WAKE_STEP_UNITS since the last one (the
 * hypervelocity missile crosses the view in a tenth of a second). */
#define WAKE_STEP_UNITS 6000.f
#define MISSILE_SPEED 1200.f   /* no missile is faster */
#define MISSILE_LEAP 6000.f    /* how far a record may be off before it is another missile */
/* The travelling light: its reach is LIGHT_REACH plus LIGHT_REACH_SCALE for
 * each unit of the flame's scale, its strength LIGHT_LEVEL, less for a small
 * flame. It comes up over LIGHT_RISE_MS once the engine's own launch light is
 * over (docs/WEAPON-EFFECTS.md#travelling-light). */
#define LIGHT_REACH 20000.f
#define LIGHT_REACH_SCALE 60.f
#define LIGHT_LEVEL 1.3f
#define LIGHT_RISE_MS 400.f
typedef struct {
    uint32_t model,born,last_tick,lit_tick,drop_tick,spark_tick,serial,seed;
    int32_t origin[3];float vel[3],size;
    uint16_t newest;       /* its newest point of the lingering trail, plus one: it rides with the missile */
    uint8_t used,palette,moved,blasted;
    uint8_t fall;          /* it is a bomb: FALL_* (see the bombs); 0 for a missile */
} missile;
/* A point of the path a missile has flown. older: the point before it, plus one.
 * life: how long it takes to cool, in ms (0: WAKE_LIFE_MS); heat: where on its
 * palette it starts, in 255ths (0: TRAIL_HEAT). A missile's are 0 and 0. */
typedef struct { int32_t origin[3];uint32_t born,serial;float size;uint16_t older;uint8_t palette,used;uint16_t life;uint8_t heat; } wake;
/* A launch puff the engine has just started: where a back-blast belongs. */
typedef struct { int32_t origin[3];uint32_t tick;float size; } puff;
/* The haze of a large explosion, followed from its first frame until it is
 * known whose it is (see the bombs). kind: BLAST_OPEN, BLAST_NOT, BLAST_STRIKE
 * or FALL_BOMB*. first: its scale when first seen. */
enum { BLASTS=8 };
typedef struct { uint32_t model,born,seen,seed;int32_t origin[3];float normal[3];uint16_t first;uint8_t kind; } blast;
/* A missile's blast on a wall or street (docs/WEAPON-EFFECTS.md#missile-scorch):
 * its dome or the explosion a fireball of it starts, whichever is seen first,
 * waiting for the other. kind: STRIKE_DOME or STRIKE_EXPLOSION. pairs: the
 * domes an explosion has paired with (normal: the first one's), or 1 for a
 * dome that has paired. */
enum { STRIKES=48, STRIKE_DOME=1, STRIKE_EXPLOSION=2 };
typedef struct { int32_t origin[3];float normal[3],size;uint32_t model,tick,seed;uint8_t kind,pairs; } strike;
/* Where a hit's flash stands and how far it reaches, this frame or the last. */
typedef struct { int32_t origin[3];float radius;uint8_t kind; } hit;
/* ----------------------------------------------------------------- laser --
 * The LASER (docs/WEAPON-EFFECTS.md) fires a stream of bolts while Fire is
 * held, one every 105 ms from two guns in turn, each flying straight at 273
 * units per ms. A bolt is a shape of its own (GpNewLaser, the red one of the
 * three bolt shapes: its ten discs carry the engine glow's texture), and
 * where it strikes the engine draws a red haze of its own (GpHazemag: a flat
 * quad on the surface with the laser's glow texture, shrinking from scale
 * 1,100 to nothing in 1.6 s), the cannon's impact spike in gold (GpSpike1,
 * from scale 400, gone in 0.3 s) and four star-shaped bits it throws outward
 * (GpPart2, from scale 96, for 0.6 s). The original shows nothing at the gun
 * and nothing once those are over. The spike and the bits are other weapons'
 * shapes as well: they are a laser's when the red haze stands at their place
 * (LASER_COMPANY), and are drawn as before in every other case.
 *
 * In flight the bolt is the bolt mesh in the engine glow's colours: the
 * original's ten discs on a hot filament, in a sheath and an aura, with a
 * bright head in a soft round glow, shimmering on the game clock. Behind it
 * lies an afterimage of
 * the path its tail has just covered (laser_threads): a hot line in a soft
 * red band, about as long as the bolt, so a stream stays single bolts. Where
 * it is first seen a flare stands at the gun for LASER_MUZZLE_MS
 * (spawn_muzzle). At medium a red light travels with it and lights what it
 * passes: the craft's own hull as it leaves, the wall as it arrives.
 *
 * Its hit keeps the original's shapes: the haze is the impact dome in the
 * haze's own colours (PALETTE_LASER, the texture's radial profile), the spike
 * the cannon's in gold. Around them: the spike's pop of light in the laser's
 * colours, shared among the hits of a stream; a shower of sparks off the
 * surface that cool from gold to red; and a scar on the surface. A hit on a scar heats it
 * (LASER_SCAR_STEP), so the longer a stream stays on one place the larger
 * and hotter its scar is, from dull red to gold with embers in it, and a hot
 * scar drips. It cools for LASER_SCAR_MS after the last hit, which is 1.8 s
 * longer than the engine's haze lasts, and at medium lights what is around
 * it meanwhile. Close to the camera the sparks and drips are thin lines that
 * fade, the pop and the scar are taken back and the thrown stars lose most of
 * their star. A ripple along the surface was tried and left out: its rings
 * were hard lines at every distance. */
enum { LASERS=64, LASER_GAP_MS=250 };
#define LASER_SHIMMER_MS 300.f   /* the bolt's shimmer runs out and back once in this long, */
#define LASER_COOL .35f          /* between the bolt mesh's hottest frame and this far into its cooling */
#define LASER_DISCS 1.f          /* the bolt's layers against the bake: the original's discs, */
#define LASER_CORE 1.5f          /* the filament, */
#define LASER_SHEATH 1.8f        /* the sheath, */
#define LASER_AURA 2.5f          /* the aura */
#define LASER_HEAD 3.2f          /* and the head */
#define LASER_ORB 2000.f         /* the glow around its head: radius, */
#define LASER_ORB_AT 8100.f      /* how far ahead of the bolt's centre its middle is (the head is at BOLT_HEAD), */
#define LASER_ORB_HEAT .64f      /* where on the glow's colours its middle is (red), */
#define LASER_ORB_GAIN 2.f       /* and its light */
#define LASER_SPEED_MIN 60.f     /* units per ms: a bolt slower than this leaves no afterimage */
#define LASER_SLACK 2500.f       /* how far off its line a bolt may be seen before it is another bolt */
#define LASER_THREAD_MS 50.f     /* the afterimage covers what the bolt's tail flew in this long, and lingers this long after the bolt */
#define LASER_BACK 6800.f        /* it starts this far behind the bolt's centre, just inside its tail (BOLT_TAIL), */
#define LASER_FRONT 8200.f       /* and runs on to where its head was (BOLT_HEAD) once the bolt is gone */
#define LASER_LINE_WIDTH 220.f   /* its hot line: half-width at the bolt, */
#define LASER_LINE_HEAT .9f      /* where on the glow's colours it starts (gold), */
#define LASER_LINE_GAIN .9f      /* and its light */
#define LASER_GLOW_WIDTH 700.f   /* the soft band around the line: half-width (a disc of the bolt is 817 units in radius), */
#define LASER_GLOW_HEAT .68f     /* where it starts (red), */
#define LASER_GLOW_GAIN .4f      /* and its light */
#define LASER_LIGHT_REACH 10000.f /* the light that travels with a bolt (medium) */
#define LASER_LIGHT_LEVEL .6f
#define LASER_FLARE_FRAME .88f   /* a bolt first seen further out than this share of the half-screen flew into view: no flare */
#define LASER_MUZZLE 1400.f      /* the flare's radius at the gun, */
#define LASER_MUZZLE_MS 70.f     /* how long it stands */
#define LASER_MUZZLE_GAIN 1.2f   /* and its light */
#define LASER_COMPANY 1500.f     /* a spike or a thrown bit this near a laser's haze is that hit's */
#define LASER_CROWD 2600.f       /* hits whose pops overlap share one pop's light: within 4,160 units, the pop's radius (two guns strike 2,700 apart) */
#define LASER_HAZE 1.15f         /* the haze's dome against the bake */
#define LASER_HIT_SIZE 2600.f    /* the hit's aftermath against the spike's first size (a spike from scale 400: 4,060 units) */
#define LASER_SPIKE 1.7f         /* the spike's own layers (gold) against the bake */
#define LASER_POP 1.f            /* the spike's pop of light, in the laser's colours, against the bake; */
#define LASER_POP_SHARE .5f      /* among n overlapping hits each keeps 1/n to this power, */
#define LASER_POP_CLOSE .7f      /* and loses this share where it is large on the screen */
#define LASER_POP_RADIUS 2625.f  /* the pop's radius in mesh units (scripts/weapon_fx_model.py) */
#define LASER_HIT_REACH 9000.f   /* the hit's light (medium): reach for each unit of the spike's first size, and strength */
#define LASER_HIT_LIGHT 1.5f
#define LASER_SPARKS 14.f        /* sparks off the surface for each hit, */
#define LASER_SPARK_SPEED 2.f    /* how fast they leave, against the cannon's, */
#define LASER_SPARK_SIZE .06f    /* their half-width against the aftermath's size, */
#define LASER_SPARK_MS 380.f     /* and their shortest life (the longest is twice this) */
#define LASER_SCAR .55f          /* the scar's radius against the aftermath's size, */
#define LASER_SCAR_GROW .6f      /* and how much larger it is at full heat */
#define LASER_SCAR_MS 3400.f     /* how long a scar cools after its last hit (the engine's haze lasts 1,600 ms) */
#define LASER_SCAR_HEAT .8f      /* a scar's heat after one hit (in the haze's colours: red), */
#define LASER_SCAR_STEP .07f     /* and what each further hit on it adds, up to 1 (gold) */
#define LASER_SCAR_GAIN 2.5f     /* its light */
#define LASER_EMBERS 5.f         /* embers in a scar */
#define LASER_SCAR_REACH .32f    /* a hit this near a scar, against the aftermath's size, is on that scar */
#define LASER_DRIPS 2.f          /* drips for each hit on a hot scar, */
#define LASER_DRIP_HEAT .84f     /* which is one this hot */
#define LASER_SCAR_LIGHT .6f     /* the light a scar at full heat casts (medium), */
#define LASER_SCAR_LIGHT_REACH 2.f   /* its reach against the aftermath's size */
#define LASER_SCAR_CLOSE .5f     /* what a scar loses where it is large on the screen */
#define LASER_BIT_CLOSE .65f     /* what the star of a thrown bit loses there */
/* A bolt of the laser from one frame to the next: where it was first and last
 * seen, the way it flies and how fast (units per ms of game clock). gone: the
 * engine has given its model to another bolt; the record stays until its
 * afterimage is over. inside: it was first seen well inside the view. */
typedef struct {
    uint32_t model,born,last_tick,seed;
    int32_t origin[3],start[3];
    float axis[3],speed;
    uint8_t used,moved,gone,inside;
} laser;
/* The laser's glow texture (lasglow) from its edge to its centre, as the
 * baked glow palettes are their textures' (scripts/weapon_fx_model.py):
 * colours only. It is built here at start, so the laser needed no bake, and
 * is numbered after the baked palettes. */
enum { PALETTE_LASER=GP_FX_PALETTES };
enum { HIT_LASER_POP=GP_FX_KINDS }; /* the frame's list of hits (crowd): the pops of the laser's spikes, apart from every catalogue kind */
static const struct { float at;uint8_t rgb[3]; } laser_stops[]={
    {0,{0,0,0}},{.06f,{19,0,0}},{.19f,{42,0,0}},{.31f,{57,0,0}},{.44f,{95,0,0}},{.56f,{130,0,0}},
    {.69f,{166,43,33}},{.81f,{204,128,57}},{.94f,{234,200,127}},{1.f,{248,232,176}}};
static struct {
    int enabled,level,trace,world_open,suppressing;
    int detail; /* GP_WEAPON_FX_DETAIL: 0, 1 or 2 for every layer; -1 picks by size */
    unsigned depth,suppress_depth,effect_depth;
    uint32_t serial;
    instance instances[INSTANCES];
    gp_weapon_fx_stats stats;
    gp_render_vertex vertices[MAX_VERTICES+MAX_INDICES];
    uint32_t indices[MAX_INDICES*2];
    float cam[MAX_VERTICES][3];
    uint8_t rgb[MAX_VERTICES][3];
    /* The palettes under the game's Gamma Correction level (10 is Normal). */
    unsigned gamma_level;
    int wide_shell; /* the glow being drawn is one the camera passes through slowly (a bomb's): see emit() */
    uint8_t adjusted[GP_FX_PALETTES][256][3];
    uint64_t traced_ns;  /* time spent replacing, counted only while tracing */
    uint64_t detail_layers[GP_FX_DETAILS]; /* layers drawn at each detail */
    /* Aftermath and lights. */
    view_state view;     /* the camera of this frame, once an effect or the aftermath read it */
    particle particles[PARTICLES];unsigned particle_next,live;
    event events[EVENTS];unsigned event_next;
    bead beads[BEADS],flames[FLAMES];unsigned bead_count,flame_count;
    mote motes[MOTES];unsigned mote_count;
    light lights[LIGHTS];unsigned light_count;
    uint32_t aftermath_tick;
    gp_render_vertex batch_vertices[BATCH_VERTICES];uint32_t batch_indices[BATCH_INDICES];
    unsigned batch_nv,batch_ni;float batch_bloom;int batch_failed;
    /* The flight, the crowd of hits and the lens flare. */
    missile missiles[MISSILES];
    wake wakes[WAKES];unsigned wake_next,wake_live;
    puff puffs[PUFFS];unsigned puff_next;
    hit hits[HITS],old_hits[HITS];unsigned hit_count,old_hit_count;
    uint8_t curve[256];  /* the Gamma Correction curve the palettes follow */
    int game;            /* this frame is a game frame */
    /* A bomblet whose body the engine is drawing now: its fuse is drawn when
     * the body is complete, so the body does not cover it. */
    struct { int active;unsigned depth;uint32_t model,tick;int32_t origin[3]; } after;
    blast blasts[BLASTS];unsigned blast_next;
    strike strikes[STRIKES];unsigned strike_next;
    /* The laser: its bolts in flight, and its own palette, raw and under the Gamma Correction level. */
    laser lasers[LASERS];unsigned laser_live,laser_serial;
    uint8_t own[256][3],own_adjusted[256][3];int own_built;
    /* Cannon and laser world hits on the surface, and the frames counted for them. */
    anchor anchors[ANCHORS];uint32_t anchor_serial,frame;
} fx;

_Static_assert(GP_FX_KINDS<=sizeof ((gp_weapon_fx_stats *)0)->kinds/sizeof(uint64_t),"every kind has a counter");
static int read_bytes(uint32_t address,void *out,size_t n){
    return address && address<=UINT32_MAX-n && hle_vm_read_owned(address,out,n);
}
static int word(uint32_t address,uint32_t *out){
    uint8_t b[4];if(!read_bytes(address,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    return 1;
}
static uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
static float unit(uint32_t x){return (float)(hash(x)>>8)/16777216.f;}

/* Measurement aid (GP_WEAPON_FX_TRACE=3): what the engine drew for the shape being replaced. */
static struct { int open,mine_set;unsigned packets;float box[4],uv[4],visibility,unit_px,centre[2],mine[4],eye_distance,layer_radius;uint8_t rgba[4],fog[3];int blend,kind,scale; } seen;
static void observe(const gp_render_material *material,const gp_render_vertex *v,size_t n,float visibility,const uint8_t fog[3]);
static int flare_draw(unsigned tag,const gp_render_material *material,const gp_render_vertex *v,size_t n,float visibility,const uint8_t fog[3]);
static void flight_reset(void){
    memset(fx.missiles,0,sizeof fx.missiles);memset(fx.wakes,0,sizeof fx.wakes);memset(fx.puffs,0,sizeof fx.puffs);
    fx.wake_next=fx.wake_live=fx.puff_next=0;
    memset(fx.blasts,0,sizeof fx.blasts);fx.blast_next=0;
    memset(fx.strikes,0,sizeof fx.strikes);fx.strike_next=0;
    memset(fx.lasers,0,sizeof fx.lasers);fx.laser_live=0;
}
/* The module's own palette (PALETTE_LASER), from its stops. */
static void own_palette(void){
    if(fx.own_built)return;
    fx.own_built=1;
    const unsigned stops=sizeof laser_stops/sizeof *laser_stops;
    for(unsigned i=0,k=0;i<256;i++){
        const float at=(float)i/255.f;
        while(k+2<stops&&at>laser_stops[k+1].at)k++;
        const float span=laser_stops[k+1].at-laser_stops[k].at,t=span>0?(at-laser_stops[k].at)/span:0;
        for(unsigned c=0;c<3;c++){
            const float value=(float)laser_stops[k].rgb[c]+((float)laser_stops[k+1].rgb[c]-(float)laser_stops[k].rgb[c])*(t<0?0:t>1?1:t);
            fx.own[i][c]=fx.own_adjusted[i][c]=(uint8_t)(value+.5f);
        }
    }
}
/* A palette's colours under the game's Gamma Correction level. */
static const uint8_t (*palette_table(unsigned palette))[3]{
    const int raw=fx.gamma_level==10||!fx.gamma_level;
    if(palette>=GP_FX_PALETTES)return raw?fx.own:fx.own_adjusted;
    return raw?gp_fx_palettes[palette]:fx.adjusted[palette];
}
void gp_weapon_fx_configure(int level){
    fx.level=level<0?0:level>2?2:level;fx.enabled=fx.level>0;
    const char *t=getenv("GP_WEAPON_FX_TRACE");fx.trace=t?atoi(t):0;
    const char *d=getenv("GP_WEAPON_FX_DETAIL");
    fx.detail=d&&d[0]>='0'&&d[0]<'0'+GP_FX_DETAILS&&!d[1]?d[0]-'0':-1;
    gp_render_observe_suppressed(fx.trace>2?observe:NULL);
    gp_render_tagged_draws(flare_draw);
    own_palette();
    memset(fx.instances,0,sizeof fx.instances);
    memset(fx.particles,0,sizeof fx.particles);memset(fx.events,0,sizeof fx.events);
    memset(fx.anchors,0,sizeof fx.anchors);
    fx.live=fx.bead_count=fx.flame_count=fx.mote_count=fx.light_count=0;fx.aftermath_tick=0;
    flight_reset();fx.hit_count=fx.old_hit_count=0;fx.after.active=0;
    gp_render_fx_glare_enable(fx.level>1);gp_render_fx_lights_enable(fx.level>1);
    gp_surface_marks_configure(fx.level);
}
int gp_weapon_fx_enabled(void){return fx.enabled;}
int gp_weapon_fx_level(void){return fx.level;}
int gp_weapon_fx_lights(void){return fx.level>1&&gp_render_fx_lights_available();}
int gp_weapon_fx_marks(void){return fx.enabled&&gp_surface_marks_live();}
void gp_weapon_fx_stats_read(gp_weapon_fx_stats *out){if(out)*out=fx.stats;}
static void observe(const gp_render_material *material,const gp_render_vertex *v,size_t n,float visibility,const uint8_t fog[3]){
    if(!seen.open)return;
    for(size_t i=0;i<n;i++){
        if(!seen.packets&&!i){seen.box[0]=seen.box[2]=v->x;seen.box[1]=seen.box[3]=v->y;seen.uv[0]=seen.uv[2]=v->u;seen.uv[1]=seen.uv[3]=v->v;}
        if(v[i].x<seen.box[0])seen.box[0]=v[i].x;
        if(v[i].x>seen.box[2])seen.box[2]=v[i].x;
        if(v[i].y<seen.box[1])seen.box[1]=v[i].y;
        if(v[i].y>seen.box[3])seen.box[3]=v[i].y;
        if(v[i].u<seen.uv[0])seen.uv[0]=v[i].u;
        if(v[i].u>seen.uv[2])seen.uv[2]=v[i].u;
        if(v[i].v<seen.uv[1])seen.uv[1]=v[i].v;
        if(v[i].v>seen.uv[3])seen.uv[3]=v[i].v;
    }
    if(!seen.packets){memcpy(seen.rgba,v->rgba,4);memcpy(seen.fog,fog,3);seen.visibility=visibility;seen.blend=material->blend;}
    seen.packets++;
}
static void release(void){
    if(fx.suppressing){gp_render_suppress_draws(0);fx.suppressing=0;}
    if(seen.open){
        seen.open=0;
        fprintf(stderr,"[weapon-fx-seen] kind=%d scale=%d packets=%u box=%.1f,%.1f,%.1f,%.1f uv=%.3f,%.3f,%.3f,%.3f rgba=%u,%u,%u,%u blend=%d visibility=%.3f fog=%u,%u,%u centre=%.1f,%.1f unit_px=%.5f mine=%.1f,%.1f,%.1f,%.1f eye=%.0f radius=%.0f\n",
                seen.kind,seen.scale,seen.packets,seen.box[0],seen.box[1],seen.box[2],seen.box[3],seen.uv[0],seen.uv[1],seen.uv[2],seen.uv[3],
                seen.rgba[0],seen.rgba[1],seen.rgba[2],seen.rgba[3],seen.blend,seen.visibility,seen.fog[0],seen.fog[1],seen.fog[2],seen.centre[0],seen.centre[1],seen.unit_px,
                seen.mine[0],seen.mine[1],seen.mine[2],seen.mine[3],seen.eye_distance,seen.layer_radius);
    }
}
/* The original effect textures take the Gamma Correction setting through
 * their palettes, each colour raised to 1 / (level * 0.1 + 0.01) as the
 * original loader does. The replacement's colours follow the same curve. */
static void gamma_update(void){
    uint8_t level=10;
    if(!read_bytes(0x504fdf,&level,1)||level<6||level>20)level=10;
    own_palette();
    if(level==fx.gamma_level)return;
    fx.gamma_level=level;
    uint8_t *curve=fx.curve;
    for(unsigned i=0;i<256;i++)curve[i]=(uint8_t)i;
    if(level==10)return;
    const float power=1.f/((float)level*.1f+.01f);
    for(unsigned i=0;i<256;i++)curve[i]=(uint8_t)(255.f*powf((float)i/255.f,power)+.5f);
    for(unsigned id=0;id<GP_FX_PALETTES;id++)for(unsigned i=0;i<256;i++)for(unsigned c=0;c<3;c++)
        fx.adjusted[id][i][c]=curve[gp_fx_palettes[id][i][c]];
    for(unsigned i=0;i<256;i++)for(unsigned c=0;c<3;c++)fx.own_adjusted[i][c]=curve[fx.own[i][c]];
    if(fx.trace)fprintf(stderr,"[weapon-fx] palettes follow Gamma Correction level %u\n",(unsigned)level);
}
static void aftermath(void);
static void light_at(const placement *p,const float cam[3],float radius,unsigned palette,float heat,float intensity);
/* A new mission, a loaded game or a long gap: the game clock jumps and no
 * aftermath carries over. Checked before the frame's effects start new ones. */
static void aftermath_clock(void){
    uint32_t tick=0;
    if(!word(0x509e90,&tick))return;
    if(tick<fx.aftermath_tick||tick-fx.aftermath_tick>1500){
        if(fx.live){memset(fx.particles,0,sizeof fx.particles);fx.live=0;}
        memset(fx.events,0,sizeof fx.events);
        flight_reset();fx.hit_count=fx.old_hit_count=0;
        memset(fx.anchors,0,sizeof fx.anchors);
        fx.aftermath_tick=tick;
    }
}
static void strike_sweep(uint32_t tick);
void gp_weapon_fx_frame_begin(int game_phase){
    release();fx.world_open=fx.game=!!game_phase;fx.depth=fx.effect_depth=0;fx.after.active=0;fx.frame++;
    fx.view.ok=0;fx.bead_count=fx.flame_count=fx.mote_count=fx.light_count=0;
    memcpy(fx.old_hits,fx.hits,sizeof fx.hits);fx.old_hit_count=fx.hit_count;fx.hit_count=0;
    if(game_phase&&fx.enabled){gamma_update();aftermath_clock();}
    uint32_t tick=0;const int clock=game_phase&&fx.enabled&&word(0x509e90,&tick);
    gp_surface_marks_frame_begin(game_phase&&fx.enabled,tick,clock);
    if(clock)strike_sweep(tick);
}
void gp_weapon_fx_world_complete(void){
    release();
    if(fx.world_open&&fx.enabled){
        struct timespec t0={0},t1={0};
        /* The soot of the surface marks first: it multiplies the opaque
         * world, and the aftermath's light and the marks' embers are added
         * over it (docs/WEAPON-EFFECTS.md#marks). */
        gp_surface_marks_soot();
        if(fx.trace)clock_gettime(CLOCK_MONOTONIC,&t0);
        aftermath();
        gp_surface_marks_embers();
        if(fx.trace){
            clock_gettime(CLOCK_MONOTONIC,&t1);
            fx.traced_ns+=(uint64_t)((int64_t)(t1.tv_sec-t0.tv_sec)*1000000000+(t1.tv_nsec-t0.tv_nsec));
        }
    }
    fx.world_open=0;
    if(fx.trace){
        static uint64_t reported;
        if(fx.stats.effects>=reported+(fx.trace>1?250u:2000u)){
            reported=fx.stats.effects;
            fprintf(stderr,"[weapon-fx] replaced=%llu triangles=%llu cpu=%.1f us each by-kind",(unsigned long long)fx.stats.effects,
                    (unsigned long long)fx.stats.triangles,fx.stats.effects?(double)fx.traced_ns/1000./(double)fx.stats.effects:0.);
            for(unsigned i=0;i<GP_FX_KINDS;i++)fprintf(stderr," %llu",(unsigned long long)fx.stats.kinds[i]);
            fprintf(stderr," layers-by-detail");
            for(unsigned i=0;i<GP_FX_DETAILS;i++)fprintf(stderr," %llu",(unsigned long long)fx.detail_layers[i]);
            fprintf(stderr," particles=%llu ribbons=%llu lights=%llu missiles=%llu flares=%llu level=%d\n",(unsigned long long)fx.stats.particles,
                    (unsigned long long)fx.stats.ribbons,(unsigned long long)fx.stats.lights,(unsigned long long)fx.stats.missiles,
                    (unsigned long long)fx.stats.flares,fx.level);
        }
    }
}

/* Where a loaded shape came from: its archive location and byte size, from the
 * small header the loader keeps in front of its data. */
static int locate(uint32_t record,uint32_t *location,uint32_t *bytes){
    uint32_t payload=0,capacity=0,padding=0;
    if(!word(record+0x14,&payload)||payload<=40||!word(payload-24,&capacity)||!word(payload-20,&padding)||
       padding>capacity||!word(payload-12,location))return 0;
    *bytes=capacity-padding;return 1;
}
static const gp_weapon_fx_source *identify(uint32_t record){
    uint32_t location=0,bytes=0;
    return locate(record,&location,&bytes)?gp_weapon_fx_match(location,bytes):NULL;
}
/* Discovery aid (GP_WEAPON_FX_TRACE=4): name every shape the world pass draws
 * that the catalogue does not hold, by archive location, the first time it is
 * drawn and again whenever it returns after two seconds of game clock without
 * a draw. Scenery prints once; an effect prints with every burst, which is how
 * the shapes of a weapon not yet catalogued are found
 * (docs/WEAPON-EFFECTS.md#diagnostics). Draws nothing. */
enum { UNKNOWN_SLOTS=4096, UNKNOWN_GAP_MS=2000 };
static struct { uint32_t location,last_tick,draws; } unknown[UNKNOWN_SLOTS];
static void trace_unknown(uint32_t record){
    uint32_t location=0,bytes=0,tick=0,transform=0,model=0,parent=0,slot=0;uint16_t scale=0,flags=0;int32_t o[3]={0};
    if(!locate(record,&location,&bytes)||!location)return;
    word(0x509e90,&tick);
    unsigned i=hash(location)%UNKNOWN_SLOTS,probes=0;
    while(unknown[i].location&&unknown[i].location!=location&&++probes<UNKNOWN_SLOTS)i=(i+1)%UNKNOWN_SLOTS;
    if(probes==UNKNOWN_SLOTS)return;
    const int first=!unknown[i].location,back=!first&&(tick<unknown[i].last_tick||tick-unknown[i].last_tick>=UNKNOWN_GAP_MS);
    unknown[i].location=location;unknown[i].last_tick=tick;unknown[i].draws++;
    if(!first&&!back)return;
    word(record+0x18,&transform);word(record+0x1c,&model);read_bytes(record+2,&flags,2);
    if(transform){read_bytes(transform+0x16,o,12);read_bytes(transform+0x4a,&scale,2);}
    /* The model this one is a part of, as a resource number (see missile_glow). */
    if(model&&word(model+0x0c,&parent)&&parent&&word(parent+0x28,&slot)&&slot>=0x50def0)slot=(slot-0x50def0)/4;else slot=0;
    fprintf(stderr,"[weapon-fx-shape] %s tick=%u location=%08x bytes=%u depth=%u flags=%04x scale=%u parent=%u draws=%u origin=%d,%d,%d\n",
            first?"new":"again",tick,location,bytes,fx.depth,flags,scale,slot,unknown[i].draws,o[0],o[1],o[2]);
}
static void trace_source(uint32_t record,const gp_weapon_fx_source *source){
    uint32_t tick=0,transform=0,model=0;uint16_t scale=0,flags=0;int32_t o[3]={0};int16_t b[9]={0};
    word(0x509e90,&tick);word(record+0x18,&transform);word(record+0x1c,&model);read_bytes(record+2,&flags,2);
    if(transform){read_bytes(transform,b,18);read_bytes(transform+0x16,o,12);read_bytes(transform+0x4a,&scale,2);}
    fprintf(stderr,"[weapon-fx-draw] tick=%u kind=%u variant=%u frame=%u depth=%u model=%08x flags=%04x scale=%u origin=%d,%d,%d basis=%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
        tick,source->kind,source->variant,source->frame,fx.depth,model,flags,scale,o[0],o[1],o[2],b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8]);
}

/* One timing record per live effect, keyed by the engine's model. The engine
 * recycles models, so a record restarts when its animation runs backwards. */
static instance *track(uint32_t model,const gp_weapon_fx_source *source,uint32_t tick,uint16_t scale,float frame_ms){
    instance *found=NULL,*oldest=&fx.instances[0];
    for(unsigned i=0;i<INSTANCES;i++){
        instance *it=&fx.instances[i];
        if(it->used&&it->model==model&&it->kind==source->kind){found=it;break;}
        if(!it->used||(oldest->used&&it->last_tick<oldest->last_tick))oldest=it;
    }
    const int sequence=source->frames>1;
    if(found){
        const int restarted=tick-found->last_tick>400||tick<found->last_tick||
            (sequence?source->frame<found->frame:scale>found->last_scale+1);
        if(restarted)found->used=0;
    }
    if(!found||!found->used){
        instance *it=found?found:oldest;
        memset(it,0,sizeof *it);
        it->used=1;it->fresh=1;it->model=model;it->kind=source->kind;it->serial=++fx.serial;it->seed=hash(model^(fx.serial*0x9e3779b9u));
        it->first_scale=scale?scale:1;it->frame=source->frame;it->frame_tick=tick;it->frame_ms=frame_ms;
        found=it;
    }
    if(sequence&&source->frame!=found->frame){
        const uint32_t held=tick-found->frame_tick;
        if(held>=8&&held<=400&&source->frame==found->frame+1)found->frame_ms=(float)held;
        found->frame=source->frame;found->frame_tick=tick;
    }
    found->last_tick=tick;found->last_scale=scale;
    return found;
}
/* How fast the engine is moving an effect: from where it stood at the last
 * game step. Kept while the clock stands still, so a paused picture keeps
 * its tails. */
static void drift(instance *it,const int32_t origin[3],uint32_t tick){
    if(it->placed&&tick!=it->origin_tick){
        const uint32_t dt=tick-it->origin_tick;
        if(tick>it->origin_tick&&dt<=100)for(unsigned k=0;k<3;k++)it->vel[k]=(float)(origin[k]-it->origin[k])/(float)dt;
        else it->vel[0]=it->vel[1]=it->vel[2]=0;
    }
    if(!it->placed||tick!=it->origin_tick){memcpy(it->origin,origin,sizeof it->origin);it->origin_tick=tick;it->placed=1;}
}

static int view_read(view_state *v){
    gp_render_phase phase;gp_engine_view view;uint32_t eye=0,x=0,y=0;
    int16_t matrix[9],focal[2];
    v->ok=0;
    if(!gp_native_engine_active()||!gp_native_engine_phase(&phase)||phase!=GP_RENDER_GAME||
       !gp_native_engine_view(&view)||!word(0x541d60,&eye)||!eye||
       !read_bytes(eye+0x16,v->eye,sizeof v->eye)||!read_bytes(0x53dea4,matrix,sizeof matrix)||
       !read_bytes(0x53e05c,focal,sizeof focal)||!word(0x5429d0,&x)||!word(0x5429d4,&y)||
       focal[0]<=0||focal[1]<=0||!(view.near_depth>0)||!(view.far_depth>view.near_depth))return 0;
    for(unsigned i=0;i<9;i++)v->c[i]=matrix[i]/16384.f;
    v->near_z=view.near_depth*16.f;v->far_z=view.far_depth*16.f;
    v->focal_x=focal[0];v->focal_y=focal[1];v->origin_x=(float)(int32_t)x;v->origin_y=(float)(int32_t)y;
    v->depth_k=view.far_depth/(view.far_depth-view.near_depth);
    v->ok=1;return 1;
}
static int camera(placement *p,const int32_t origin[3],const float local[9],float scale){
    view_state v;
    if(!view_read(&v))return 0;
    const int32_t *position=v.eye;const float *c=v.c;
    /* camera[i] = sum_j (world[j] - position[j]) * c[j*3+i]; world = origin + v . local. */
    for(unsigned i=0;i<3;i++){
        p->t[i]=0;
        for(unsigned j=0;j<3;j++)p->t[i]+=((float)origin[j]-(float)position[j])*c[j*3+i];
        for(unsigned k=0;k<3;k++){
            float sum=0;
            for(unsigned j=0;j<3;j++)sum+=local[k*3+j]*c[j*3+i];
            p->a[k*3+i]=sum*scale;
        }
    }
    /* The camera's place in mesh units, taken in world space: the engine's
     * camera matrix carries the field of view, so it is not a rotation and
     * cannot be inverted by its transpose. */
    for(unsigned k=0;k<3;k++){
        float sum=0;
        for(unsigned j=0;j<3;j++)sum+=((float)position[j]-(float)origin[j])*local[k*3+j];
        p->eye[k]=scale>0?sum/scale:0;
    }
    p->near_z=v.near_z;p->far_z=v.far_z;
    p->focal_x=v.focal_x;p->focal_y=v.focal_y;p->origin_x=v.origin_x;p->origin_y=v.origin_y;
    p->depth_k=v.depth_k;
    for(unsigned i=0;i<9;i++)if(!isfinite(p->a[i]))return 0;
    if(!isfinite(p->t[0])||!isfinite(p->t[1])||!isfinite(p->t[2]))return 0;
    fx.view=v;
    return 1;
}
static void project(const placement *p,const float cam[3],gp_render_vertex *v){
    const float inverse=1.f/cam[2];
    v->x=p->origin_x+p->focal_x*cam[0]*inverse*.5f;
    v->y=p->origin_y-p->focal_y*cam[1]*inverse*.5f;
    const float depth=p->depth_k*(1.f-p->near_z*inverse);
    v->depth=depth<0?0:depth>1?1:depth;
    v->reciprocal_w=16.f*inverse;v->u=v->v=0;v->rgba[3]=255;
}
static float lerp(float a,float b,float t){return a+(b-a)*t;}

/* Shade, place and submit one layer. Returns 0 only on a renderer failure.
 *
 * The work is kept to what reaches the screen (docs/WEAPON-EFFECTS.md#cost):
 * a vertex with no heat or facing away is black and is not shaded further, a
 * triangle with three black corners is dropped, and only the vertices of the
 * triangles that are kept are moved into camera space, projected and sent. */
static int emit(const gp_fx_asset *asset,const gp_fx_layer *layer,const placement *p,float progress,int snap,int palette,float level_scale){
    const unsigned frames=asset->frames,count=layer->vertices;
    if(count>MAX_VERTICES||layer->triangles*3u>MAX_INDICES)return 1;
    float at=asset->loop?progress*frames:progress*(frames-1);
    unsigned f0=(unsigned)floorf(at),f1;float mix=at-floorf(at);
    if(asset->loop){f0%=frames;f1=(f0+1)%frames;}
    else{if(f0>=frames-1){f0=frames-1;mix=0;}f1=f0+1<frames?f0+1:f0;}
    if(snap){mix=0;f1=f0;}
    const int16_t *p0=layer->positions+(size_t)f0*count*3,*p1=layer->positions+(size_t)f1*count*3;
    const uint8_t *h0=layer->heat+(size_t)f0*count,*h1=layer->heat+(size_t)f1*count;
    const int8_t *n0=layer->normals?layer->normals+(size_t)f0*count*3:NULL,*n1=layer->normals?layer->normals+(size_t)f1*count*3:NULL;
    const uint8_t (*table)[3]=palette_table((unsigned)palette);
    /* Entry 0 is black in every palette but the tracers', whose ramps start at
     * the original's dark tail colour. Where it is black, so is a vertex
     * without heat, whatever it faces. */
    const int cold_is_black=!(table[0][0]|table[0][1]|table[0][2]);
    /* A camera inside a glow sees its far wall: light both sides there, so the
     * glow washes over the view as the original billboard did. */
    const float away[3]={p->eye[0]-layer->centre[0],p->eye[1]-layer->centre[1],p->eye[2]-layer->centre[2]};
    int within=!(layer->flags&GP_FX_LAYER_OUTSIDE)&&away[0]*away[0]+away[1]*away[1]+away[2]*away[2]<layer->radius*layer->radius;
    /* A bomb falls away from under the nose camera, which is inside its glow
     * at first and then passes out through the shell: for a few frames the
     * near plane would cut the shell and show one flat triangle with a hard
     * edge across the picture. So the camera stays inside until it is well
     * clear (SHELL_CLEAR radii away), in a shell grown to keep it SHELL_INSIDE
     * of the way out and shaded as the glow of its true size (below); from
     * there on it sees the glow from outside as usual. */
    float grow=1.f;
    if(fx.wide_shell&&layer->shade==GP_FX_SHADE_ORB&&!(layer->flags&GP_FX_LAYER_OUTSIDE)&&layer->radius>0){
        const float out=sqrtf(away[0]*away[0]+away[1]*away[1]+away[2]*away[2])/layer->radius;
        if(out<SHELL_CLEAR){within=1;if(out>SHELL_INSIDE)grow=out/SHELL_INSIDE;}
    }
    /* An orb turns its +Z pole to the viewer: the mesh has a vertex there, so
     * the brightest point of a glow is a vertex and not the average of a
     * triangle's corners. turn[] holds where the mesh axes go. */
    float turn[9];const float distance=sqrtf(away[0]*away[0]+away[1]*away[1]+away[2]*away[2]);
    const int facing_viewer=(layer->shade==GP_FX_SHADE_ORB||(layer->flags&GP_FX_LAYER_BILLBOARD))&&distance>1e-3f;
    if(facing_viewer){
        float *x=turn,*y=turn+3,*z=turn+6;
        for(unsigned k=0;k<3;k++)z[k]=away[k]/distance;
        x[0]=z[2];x[1]=0;x[2]=-z[0];                   /* (0,1,0) x z */
        float length=sqrtf(x[0]*x[0]+x[2]*x[2]);
        if(length<1e-3f){x[0]=0;x[1]=-z[2];x[2]=z[1];length=sqrtf(x[1]*x[1]+x[2]*x[2]);} /* (1,0,0) x z */
        for(unsigned k=0;k<3;k++)x[k]/=length;
        y[0]=z[1]*x[2]-z[2]*x[1];y[1]=z[2]*x[0]-z[0]*x[2];y[2]=z[0]*x[1]-z[1]*x[0];
    }
    const int shade=layer->shade,radial=layer->flags&GP_FX_LAYER_RADIAL,fade=layer->flags&GP_FX_LAYER_FADE;
    const float gain=layer->gain*level_scale,power=layer->power,floor_level=layer->floor,scale=layer->scale;
    /* Per vertex: 0 its place is in mesh units, 1 in camera space, 2 it is in
     * the packet, at slot[]. */
    static uint8_t state[MAX_VERTICES];static uint16_t slot[MAX_VERTICES];
    unsigned lit=0;
    for(unsigned i=0;i<count;i++){
        float v[3]={lerp(p0[i*3],p1[i*3],mix)*scale,lerp(p0[i*3+1],p1[i*3+1],mix)*scale,lerp(p0[i*3+2],p1[i*3+2],mix)*scale};
        if(facing_viewer){
            const float l[3]={v[0]-layer->centre[0],v[1]-layer->centre[1],v[2]-layer->centre[2]};
            for(unsigned k=0;k<3;k++)v[k]=layer->centre[k]+l[0]*turn[k]+l[1]*turn[3+k]+l[2]*turn[6+k];
        }
        if(grow!=1.f)for(unsigned k=0;k<3;k++)v[k]=layer->centre[k]+(v[k]-layer->centre[k])*grow;
        fx.cam[i][0]=v[0];fx.cam[i][1]=v[1];fx.cam[i][2]=v[2];state[i]=0;
        uint8_t *rgb=fx.rgb[i];rgb[0]=rgb[1]=rgb[2]=0;
        const float heat=lerp(h0[i],h1[i],mix);
        if(cold_is_black&&heat<.5f)continue;
        float fall=1;
        if(shade!=GP_FX_SHADE_FLAT){
            float n[3];
            if(shade==GP_FX_SHADE_NORMAL){for(unsigned k=0;k<3;k++)n[k]=lerp(n0[i*3+k],n1[i*3+k],mix);}
            else{
                for(unsigned k=0;k<3;k++)n[k]=v[k]-layer->centre[k];
                if(shade==GP_FX_SHADE_AXIS)n[2]=0;
            }
            const float e[3]={p->eye[0]-v[0],p->eye[1]-v[1],p->eye[2]-v[2]};
            float dot=n[0]*e[0]+n[1]*e[1]+n[2]*e[2];
            if(within&&dot<0)dot=-dot;
            if(!(dot>0))continue;
            const float lengths=(n[0]*n[0]+n[1]*n[1]+n[2]*n[2])*(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
            if(!(lengths>0))continue;
            if(grow!=1.f){
                /* A grown shell is shaded as the glow of its true size is: the
                 * sine of the angle between normal and view is how far the line
                 * of sight passes from the centre, against the shell's radius.
                 * Against the glow's own radius it is `grow` times that, and a
                 * line of sight that misses the glow shows nothing. So the
                 * camera sees the same picture on its way out through the
                 * shell as from just outside it, with no step where the shell
                 * is left. */
                float cosine2=dot*dot/lengths;if(cosine2>1)cosine2=1;
                const float sine=grow*sqrtf(1.f-cosine2);
                if(!(sine<1.f))continue;
                if(radial){fall=1.f-sine;if(power!=1.f)fall=powf(fall,power);}
                else{const float facing=sqrtf(1.f-sine*sine);fall=floor_level+(1.f-floor_level)*(power==1.f?facing:powf(facing,power));}
            }else if(radial){
                /* One minus the sine of the angle between normal and view. */
                float cosine2=dot*dot/lengths;if(cosine2>1)cosine2=1;
                fall=1.f-sqrtf(1.f-cosine2);
                if(power!=1.f)fall=powf(fall,power);
            }else{
                float facing=dot/sqrtf(lengths);if(facing>1)facing=1;
                fall=floor_level+(1.f-floor_level)*(power==1.f?facing:powf(facing,power));
            }
            if(!(fall>0))continue;
        }
        const uint8_t *c=table[(unsigned)((fade?heat:heat*fall)+.5f)];
        const float level=fade?gain*fall:gain;
        for(unsigned k=0;k<3;k++){const float value=c[k]*level;rgb[k]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
        lit|=rgb[0]|rgb[1]|rgb[2];
    }
    if(!lit)return 1;
    /* Vertices in front of the near plane are projected once; triangles that
     * cross it are cut, with their colours, into one or two new triangles. */
    unsigned vertices=0,indices=0;
    for(unsigned t=0;t<layer->triangles;t++){
        const uint16_t *tri=layer->indices+t*3;
        const unsigned a=tri[0],b=tri[1],c=tri[2];
        if(!(fx.rgb[a][0]|fx.rgb[a][1]|fx.rgb[a][2]|fx.rgb[b][0]|fx.rgb[b][1]|fx.rgb[b][2]|fx.rgb[c][0]|fx.rgb[c][1]|fx.rgb[c][2]))continue;
        const unsigned id[3]={a,b,c};unsigned inside=0;
        for(unsigned k=0;k<3;k++){
            float *cam=fx.cam[id[k]];
            if(!state[id[k]]){
                const float v0=cam[0],v1=cam[1],v2=cam[2];
                for(unsigned q=0;q<3;q++)cam[q]=p->t[q]+v0*p->a[q]+v1*p->a[3+q]+v2*p->a[6+q];
                state[id[k]]=1;
            }
            inside+=cam[2]>=p->near_z;
        }
        if(!inside)continue;
        if(fx.cam[a][2]>p->far_z&&fx.cam[b][2]>p->far_z&&fx.cam[c][2]>p->far_z)continue;
        if(inside==3){
            for(unsigned k=0;k<3;k++){
                const unsigned i=id[k];
                if(state[i]!=2){
                    gp_render_vertex *v=&fx.vertices[vertices];
                    project(p,fx.cam[i],v);v->rgba[0]=fx.rgb[i][0];v->rgba[1]=fx.rgb[i][1];v->rgba[2]=fx.rgb[i][2];
                    slot[i]=(uint16_t)vertices++;state[i]=2;
                }
                fx.indices[indices++]=slot[i];
            }
            continue;
        }
        float poly[4][6];unsigned used=0;
        for(unsigned k=0;k<3;k++){
            const unsigned i0=id[k],i1=id[(k+1)%3];
            const int in0=fx.cam[i0][2]>=p->near_z,in1=fx.cam[i1][2]>=p->near_z;
            if(in0){for(unsigned q=0;q<3;q++){poly[used][q]=fx.cam[i0][q];poly[used][3+q]=fx.rgb[i0][q];}used++;}
            if(in0!=in1){
                const float s=(p->near_z-fx.cam[i0][2])/(fx.cam[i1][2]-fx.cam[i0][2]);
                for(unsigned q=0;q<3;q++){poly[used][q]=lerp(fx.cam[i0][q],fx.cam[i1][q],s);poly[used][3+q]=lerp(fx.rgb[i0][q],fx.rgb[i1][q],s);}
                poly[used][2]=p->near_z;used++;
            }
        }
        if(used<3||vertices+used>MAX_VERTICES+MAX_INDICES||indices+6>MAX_INDICES*2)continue;
        for(unsigned k=0;k<used;k++){
            gp_render_vertex *v=&fx.vertices[vertices+k];
            project(p,poly[k],v);
            for(unsigned q=0;q<3;q++){const float value=poly[k][3+q];v->rgba[q]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
        }
        for(unsigned k=1;k+1<used;k++){
            fx.indices[indices++]=vertices;fx.indices[indices++]=vertices+k;fx.indices[indices++]=vertices+k+1;
        }
        vertices+=used;
    }
    if(!indices)return 1;
    for(unsigned i=0;i<vertices;i++){
        const gp_render_vertex *v=&fx.vertices[i];
        if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return 1;
    }
    if(seen.open&&!seen.mine_set){
        seen.mine_set=1;seen.mine[0]=seen.mine[2]=fx.vertices[fx.indices[0]].x;seen.mine[1]=seen.mine[3]=fx.vertices[fx.indices[0]].y;
        for(unsigned i=0;i<indices;i++){
            const gp_render_vertex *v=&fx.vertices[fx.indices[i]];
            if(v->x<seen.mine[0])seen.mine[0]=v->x;
            if(v->x>seen.mine[2])seen.mine[2]=v->x;
            if(v->y<seen.mine[1])seen.mine[1]=v->y;
            if(v->y>seen.mine[3])seen.mine[3]=v->y;
        }
        seen.eye_distance=sqrtf(away[0]*away[0]+away[1]*away[1]+away[2]*away[2]);seen.layer_radius=layer->radius;
    }
    /* Medium: the hot heart of an effect drives the bloom past its ordinary
     * range, which the renderer turns into a wide glare
     * (docs/WEAPON-EFFECTS.md#glare). The bake marks those layers. */
    const float emission=fx.level>1&&(layer->flags&GP_FX_LAYER_GLARE)?GP_RENDER_FX_GLARE_GAIN:layer->bloom;
    const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=emission};
    static const uint8_t fog[3]={0,0,0};
    if(!gp_render_draw_material(&material,0,fx.vertices,vertices,fx.indices,indices,1.f,fog))return 0;
    fx.stats.triangles+=indices/3;
    return 1;
}

static void rotation(uint32_t seed,float out[9]){
    const float a=unit(seed)*6.2831853f,b=unit(seed+1)*6.2831853f,c=unit(seed+2)*6.2831853f;
    const float ca=cosf(a),sa=sinf(a),cb=cosf(b),sb=sinf(b),cc=cosf(c),sc=sinf(c);
    const float r[9]={cb*cc,cb*sc,-sb, sa*sb*cc-ca*sc,sa*sb*sc+ca*cc,sa*cb, ca*sb*cc+sa*sc,ca*sb*sc-sa*cc,ca*cb};
    memcpy(out,r,sizeof r);
}
static void roll(float angle,float out[9]){
    const float c=cosf(angle),s=sinf(angle);
    const float r[9]={c,s,0,-s,c,0,0,0,1};
    memcpy(out,r,sizeof r);
}
/* The model this one is a part of, as a resource number; 0 when it stands alone. */
static uint32_t parent_of(uint32_t model){
    uint32_t parent=0,slot=0;
    if(!word(model+0x0c,&parent)||!parent||!word(parent+0x28,&slot)||slot<0x50def0)return 0;
    return (slot-0x50def0)/4;
}
/* The glow shapes are also the engine glows of craft; only a missile's is weapon fire. */
static int missile_glow(uint32_t model){
    const uint32_t id=parent_of(model);
    return id==7214||id==7211; /* GpMisIr, GpMisHypr */
}

/* ------------------------------------------------------------ aftermath --
 * Short-lived pieces the module owns (docs/WEAPON-EFFECTS.md#aftermath). An
 * engine effect starts them; after that they move on the game clock alone, so
 * they pause with the game and repeat exactly in a fixed-step run. They are
 * built in world space relative to the eye, as soft triangles in the palettes
 * of the effect that started them, and go to the renderer in a few additive
 * draws at the end of the world pass (a new one when the bloom gain changes). */
typedef struct { float cam[3];uint8_t rgb[3]; } corner;
static void colour_at(unsigned palette,float heat,float gain,uint8_t out[3]){
    const uint8_t *c=palette_table(palette)[(unsigned)((heat<0?0:heat>1?1:heat)*255.f+.5f)];
    for(unsigned k=0;k<3;k++){const float value=c[k]*gain;out[k]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
}
static void cross3(const float a[3],const float b[3],float out[3]){
    out[0]=a[1]*b[2]-a[2]*b[1];out[1]=a[2]*b[0]-a[0]*b[2];out[2]=a[0]*b[1]-a[1]*b[0];
}
static float normalise(float v[3]){
    const float length=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(length>1e-9f){v[0]/=length;v[1]/=length;v[2]/=length;}
    return length;
}
static void sphere_point(uint32_t seed,float out[3]){
    const float z=unit(seed)*2.f-1.f,a=unit(seed+1)*6.2831853f,r=sqrtf(1.f-z*z);
    out[0]=r*cosf(a);out[1]=r*sinf(a);out[2]=z;
}
/* A hit that may leave a surface mark (surface_marks.h): laid a frame later on
 * the city it lies on, or not at all. 1: a bullet or laser hit waits for its
 * surface (gp_weapon_fx_hit_surface). */
static int mark_hit(unsigned kind,unsigned spec,const int32_t origin[3],const float normal[3],uint32_t seed){
    gp_mark_hit h;memset(&h,0,sizeof h);
    h.kind=kind;h.spec=spec;memcpy(h.origin,origin,sizeof h.origin);memcpy(h.normal,normal,sizeof h.normal);
    if(normalise(h.normal)<1e-6f)return 0;
    h.seed=seed;
    return gp_surface_marks_hit(&h);
}

/* Cannon and laser world hits on the surface (docs/WEAPON-EFFECTS.md#marks-surface). */
#define ANCHOR_SAME 4.f   /* a hit's spike and haze stand at the very same place */
#define ANCHOR_FRAMES 4u  /* frames a hit waits for its surface; then it stands where the original put it */
#define ANCHOR_KEEP 240u  /* frames an anchor no layer has used is kept */
/* The anchor nearest this place within reach, of a cannon's or a laser's hit;
 * of those as near, the newest. born_now: only those made this frame. */
static anchor *anchor_find(const int32_t origin[3],float reach,int laser,int born_now){
    anchor *best=NULL;float nearest=reach*reach;
    for(unsigned i=0;i<ANCHORS;i++){
        anchor *a=&fx.anchors[i];
        if(a->state&&fx.frame-a->used>ANCHOR_KEEP)a->state=0; /* long unused: free */
        if(!a->state||a->laser!=laser||(born_now&&a->born!=fx.frame))continue;
        const float d[3]={(float)(origin[0]-a->origin[0]),(float)(origin[1]-a->origin[1]),(float)(origin[2]-a->origin[2])};
        const float dd=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
        if(dd>nearest||(best&&dd==nearest&&a->serial<best->serial))continue;
        nearest=dd;best=a;
    }
    return best;
}
static anchor *anchor_by_serial(uint32_t serial){
    if(serial)for(unsigned i=0;i<ANCHORS;i++)if(fx.anchors[i].state&&fx.anchors[i].serial==serial)return &fx.anchors[i];
    return NULL;
}
static anchor *anchor_new(const int32_t origin[3],int laser){
    anchor *a=NULL;
    for(unsigned i=0;i<ANCHORS&&!a;i++)if(!fx.anchors[i].state)a=&fx.anchors[i];
    /* All in use: the one no layer has used for longest. */
    if(!a){a=&fx.anchors[0];for(unsigned i=1;i<ANCHORS;i++)if(fx.frame-fx.anchors[i].used>fx.frame-a->used)a=&fx.anchors[i];}
    memset(a,0,sizeof *a);
    memcpy(a->origin,origin,sizeof a->origin);
    if(!++fx.anchor_serial)++fx.anchor_serial;
    a->serial=fx.anchor_serial;a->born=a->used=fx.frame;a->state=ANCHOR_WAIT;a->laser=(uint8_t)laser;
    return a;
}
/* A hit's answer: its surface point, or none (it stands where the original put it). */
static void anchor_set(anchor *a,const double *point,const char *how){
    if(point){
        for(unsigned k=0;k<3;k++)a->shift[k]=(float)(point[k]-(double)a->origin[k]);
        a->state=ANCHOR_ON;
        if(fx.trace)fprintf(stderr,"[weapon-fx] %s hit %u stands on the surface at %.0f %.0f %.0f, %.0f units from the original's place%s\n",
            a->laser?"laser":"cannon",a->serial,point[0],point[1],point[2],
            sqrt((double)a->shift[0]*a->shift[0]+(double)a->shift[1]*a->shift[1]+(double)a->shift[2]*a->shift[2]),how);
    }else{
        a->state=ANCHOR_OFF;
        if(fx.trace)fprintf(stderr,"[weapon-fx] %s hit %u finds no surface%s; it stands where the original put it, at %d %d %d\n",
            a->laser?"laser":"cannon",a->serial,how,a->origin[0],a->origin[1],a->origin[2]);
    }
}
/* Where a hit's layers stand this frame. A second spike takes its first's
 * answer; a haze whose spike did not come with it in its first frame, or a hit
 * that has waited ANCHOR_FRAMES, stands where the original put it. */
static unsigned anchor_now(anchor *a){
    a->used=fx.frame;
    if(a->state==ANCHOR_WAIT&&a->follow){
        const anchor *f=anchor_by_serial(a->follow);
        if(!f||f->state==ANCHOR_OFF)a->state=ANCHOR_OFF;
        else if(f->state==ANCHOR_ON){memcpy(a->shift,f->shift,sizeof a->shift);a->state=ANCHOR_ON;}
    }
    if(a->state==ANCHOR_WAIT&&!a->asked&&!a->follow&&a->born!=fx.frame)anchor_set(a,NULL,": no spike came with its haze");
    if(a->state==ANCHOR_WAIT&&fx.frame-a->born>ANCHOR_FRAMES)anchor_set(a,NULL," in time");
    return a->state;
}
/* A spike's hit: its mark is asked for (or deepened) and, the first time, its
 * surface: at once when it falls on a mark already laid, otherwise from the
 * marks a frame later. A new hit at the very place of an earlier one that
 * found its surface stands as that one does. */
static anchor *anchor_hit(const int32_t origin[3],const float normal[3],int laser,uint32_t seed){
    anchor *a=anchor_find(origin,ANCHOR_SAME,laser,0);
    if(!a||a->state==ANCHOR_OFF)a=anchor_new(origin,laser);
    const unsigned kind=laser?GP_MARK_LASER:GP_MARK_BULLET;
    if(a->state!=ANCHOR_WAIT||a->asked||a->follow){mark_hit(kind,0,origin,normal,seed);return a;}
    a->asked=1;a->seed=seed;
    double point[3];
    const int on_mark=gp_surface_marks_on_mark(kind,origin,normal,point);
    const int waits=mark_hit(kind,0,origin,normal,seed);
    if(on_mark)anchor_set(a,point," of the mark it falls on");
    else if(!waits)anchor_set(a,NULL," (the marks do not take it)");
    return a;
}
static void strike_glow(uint32_t seed,const double point[3]);
void gp_weapon_fx_hit_surface(uint32_t seed,unsigned kind,int found,const double point[3]){
    if(kind==GP_MARK_MISSILE){strike_glow(seed,found?point:NULL);return;}
    for(unsigned i=0;i<ANCHORS;i++){
        anchor *a=&fx.anchors[i];
        if(a->state!=ANCHOR_WAIT||!a->asked||a->follow||a->seed!=seed||a->laser!=(kind==GP_MARK_LASER))continue;
        anchor_set(a,found&&point?point:NULL,"");
    }
}
/* World axes as the camera sees them, for points given relative to the eye. */
static void world_placement(const view_state *v,placement *p){
    memset(p,0,sizeof *p);
    memcpy(p->a,v->c,sizeof p->a);
    p->near_z=v->near_z;p->far_z=v->far_z;p->focal_x=v->focal_x;p->focal_y=v->focal_y;
    p->origin_x=v->origin_x;p->origin_y=v->origin_y;p->depth_k=v->depth_k;
}
static void to_camera(const placement *p,const float rel[3],float cam[3]){
    for(unsigned q=0;q<3;q++)cam[q]=rel[0]*p->a[q]+rel[1]*p->a[3+q]+rel[2]*p->a[6+q];
}
static void batch_flush(void){
    if(fx.batch_ni){
        const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=fx.batch_bloom};
        static const uint8_t fog[3]={0,0,0};
        if(gp_render_draw_material(&material,0,fx.batch_vertices,fx.batch_nv,fx.batch_indices,fx.batch_ni,1.f,fog))
            fx.stats.triangles+=fx.batch_ni/3;
        else if(!fx.batch_failed){fx.batch_failed=1;fprintf(stderr,"[weapon-fx] aftermath: %s\n",gp_render_error());}
    }
    fx.batch_nv=fx.batch_ni=0;
}
/* A convex polygon of three or four corners in camera space: cut at the near
 * plane, with its colours, and added to the batch as a fan. */
static void batch_polygon(const placement *p,const corner *in,unsigned n,float bloom){
    corner out[6];unsigned used=0,lit=0,beyond=0;
    for(unsigned k=0;k<n;k++){lit|=in[k].rgb[0]|in[k].rgb[1]|in[k].rgb[2];beyond+=in[k].cam[2]>p->far_z;}
    if(!lit||beyond==n)return;
    for(unsigned k=0;k<n;k++){
        const corner *a=&in[k],*b=&in[(k+1)%n];
        const int in0=a->cam[2]>=p->near_z,in1=b->cam[2]>=p->near_z;
        if(in0)out[used++]=*a;
        if(in0!=in1){
            const float t=(p->near_z-a->cam[2])/(b->cam[2]-a->cam[2]);
            corner *c=&out[used++];
            for(unsigned q=0;q<3;q++){c->cam[q]=lerp(a->cam[q],b->cam[q],t);c->rgb[q]=(uint8_t)(lerp(a->rgb[q],b->rgb[q],t)+.5f);}
            c->cam[2]=p->near_z;
        }
    }
    if(used<3)return;
    if(bloom!=fx.batch_bloom||fx.batch_nv+used>BATCH_VERTICES||fx.batch_ni+(used-2)*3>BATCH_INDICES){batch_flush();fx.batch_bloom=bloom;}
    const unsigned base=fx.batch_nv;
    for(unsigned k=0;k<used;k++){
        gp_render_vertex *v=&fx.batch_vertices[base+k];
        project(p,out[k].cam,v);
        if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return;
        v->u=v->v=0;v->rgba[0]=out[k].rgb[0];v->rgba[1]=out[k].rgb[1];v->rgba[2]=out[k].rgb[2];v->rgba[3]=255;
    }
    fx.batch_nv+=used;
    for(unsigned k=1;k+1<used;k++){
        fx.batch_indices[fx.batch_ni++]=base;fx.batch_indices[fx.batch_ni++]=base+k;fx.batch_indices[fx.batch_ni++]=base+k+1;
    }
}
/* A streak that faces the viewer: bright along its middle from a cold tail to
 * a hot head, black at its two side points. */
/* How much of something this wide is drawn this close to the camera: all of it
 * while its half-width is under 5% of the screen's height, none of it from 18%
 * (the measure crowd_weight uses). A ribbon or a streak that passes the camera
 * would otherwise cross the picture as one flat triangle with hard edges. */
static float near_keep(const placement *p,const float rel[3],float half_width){
    const float d=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
    if(!(d>1.f)||!(p->origin_y>0))return 0;
    const float f=(p->focal_x*.5f*half_width/d/(2.f*p->origin_y)-.05f)/.13f;
    return f<=0?1.f:f>=1?0.f:1.f-f*f*(3.f-2.f*f);
}
/* However close it is, a spark that a falling bomb sheds stays a thin line:
 * its half-width is held to SPARK_THIN of the screen's height (3.8 pixels at
 * 1,080 lines). Right under the nose camera a streak is otherwise a flat kite
 * with hard edges, tens of pixels across. */
#define SPARK_THIN .0035f
static float thin(const placement *p,const float rel[3],float half_width){
    if(!(p->focal_x>0)||!(p->origin_y>0))return half_width;
    const float d=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
    const float widest=SPARK_THIN*2.f*p->origin_y*d/(p->focal_x*.5f);
    return half_width>widest?widest:half_width;
}
static float bomblet_weight(float half_pixels,float screen_half_height);
static float crowd_weight(float half_pixels,float screen_half_height);
static float ring_weight(float half_pixels,float screen_half_height);
#define BLAST_GLOW_FLAT .6f /* the light a blast's glow keeps where it lies on the surface (aftermath) */
static void dim(uint8_t rgb[3],float keep){
    for(unsigned k=0;k<3;k++)rgb[k]=(uint8_t)((float)rgb[k]*keep+.5f);
}
static void draw_streak(const placement *p,const float head[3],const float dir[3],float length,float width,
                        const uint8_t hot[3],const uint8_t cold[3],float bloom){
    float side[3];cross3(dir,head,side);
    if(normalise(side)<1e-6f)return;
    corner c[4];
    for(unsigned k=0;k<4;k++){
        const float back=k==0?length:k==2?0:length*.3f,across=k==1?width:k==3?-width:0;
        const float at[3]={head[0]-dir[0]*back+side[0]*across,head[1]-dir[1]*back+side[1]*across,head[2]-dir[2]*back+side[2]*across};
        to_camera(p,at,c[k].cam);
        c[k].rgb[0]=c[k].rgb[1]=c[k].rgb[2]=0;
    }
    memcpy(c[0].rgb,cold,3);memcpy(c[2].rgb,hot,3);
    batch_polygon(p,c,4,bloom);
}
/* A soft disc across the direction n: its colour in the middle, black at the rim. */
static void draw_disc(const placement *p,const float centre[3],const float n[3],float radius,const uint8_t rgb[3],unsigned sides,float bloom){
    const float helper[3]={fabsf(n[1])<.9f?0.f:1.f,fabsf(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    corner c[3];to_camera(p,centre,c[0].cam);memcpy(c[0].rgb,rgb,3);
    memset(c[1].rgb,0,3);memset(c[2].rgb,0,3);
    float previous[3]={0,0,0};
    for(unsigned k=0;k<=sides;k++){
        const float a=6.2831853f*(float)(k%sides)/(float)sides,ca=cosf(a)*radius,sa=sinf(a)*radius;
        const float at[3]={centre[0]+u[0]*ca+v[0]*sa,centre[1]+u[1]*ca+v[1]*sa,centre[2]+u[2]*ca+v[2]*sa};
        float cam[3];to_camera(p,at,cam);
        if(k){memcpy(c[1].cam,previous,sizeof previous);memcpy(c[2].cam,cam,sizeof cam);batch_polygon(p,c,3,bloom);}
        memcpy(previous,cam,sizeof cam);
    }
}
/* One length of the missile ribbon between two points: bright along the
 * middle, black at both edges, as wide as each end says. */
static void draw_ribbon(const placement *p,const float a[3],const float b[3],float wa,float wb,const uint8_t ca[3],const uint8_t cb[3]){
    const float along[3]={b[0]-a[0],b[1]-a[1],b[2]-a[2]};
    float side[3];cross3(along,a,side);
    if(normalise(side)<1e-6f)return;
    for(int half=-1;half<=1;half+=2){
        corner c[4];
        const float ea[3]={a[0]+side[0]*wa*half,a[1]+side[1]*wa*half,a[2]+side[2]*wa*half};
        const float eb[3]={b[0]+side[0]*wb*half,b[1]+side[1]*wb*half,b[2]+side[2]*wb*half};
        to_camera(p,ea,c[0].cam);to_camera(p,a,c[1].cam);to_camera(p,b,c[2].cam);to_camera(p,eb,c[3].cam);
        memset(c[0].rgb,0,3);memcpy(c[1].rgb,ca,3);memcpy(c[2].rgb,cb,3);memset(c[3].rgb,0,3);
        batch_polygon(p,c,4,.25f);
    }
    fx.stats.ribbons++;
}
/* Join the glows a missile has dropped, each to the nearest older one that
 * has no newer neighbour yet, and the engine flame to the newest of its line. */
static void ribbon(const placement *p){
    const unsigned n=fx.bead_count;
    if(!n)return;
    uint8_t order[BEADS],newer[BEADS];int16_t older[BEADS];
    for(unsigned i=0;i<n;i++){order[i]=(uint8_t)i;newer[i]=0;older[i]=-1;}
    for(unsigned i=1;i<n;i++){
        const uint8_t moving=order[i];unsigned j=i;
        while(j&&fx.beads[order[j-1]].serial>fx.beads[moving].serial){order[j]=order[j-1];j--;}
        order[j]=moving;
    }
    for(unsigned x=1;x<n;x++){
        const bead *a=&fx.beads[order[x]];float best=RIBBON_REACH*RIBBON_REACH;int found=-1;
        for(unsigned y=0;y<x;y++){
            const unsigned j=order[y];
            if(newer[j]||fx.beads[j].line!=a->line)continue;
            const float d[3]={(float)(a->origin[0]-fx.beads[j].origin[0]),(float)(a->origin[1]-fx.beads[j].origin[1]),(float)(a->origin[2]-fx.beads[j].origin[2])};
            const float d2=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
            if(d2<best){best=d2;found=(int)j;}
        }
        if(found>=0){older[order[x]]=(int16_t)found;newer[found]=1;}
    }
    const int32_t *eye=fx.view.eye;
    for(unsigned i=0;i<n;i++){
        if(older[i]<0)continue;
        const bead *a=&fx.beads[i],*b=&fx.beads[older[i]];
        const float ra[3]={(float)(a->origin[0]-eye[0]),(float)(a->origin[1]-eye[1]),(float)(a->origin[2]-eye[2])};
        const float rb[3]={(float)(b->origin[0]-eye[0]),(float)(b->origin[1]-eye[1]),(float)(b->origin[2]-eye[2])};
        uint8_t ca[3],cb[3];
        colour_at(a->palette,.36f+.28f*a->heat,.62f,ca);colour_at(b->palette,.36f+.28f*b->heat,.62f,cb);
        draw_ribbon(p,ra,rb,a->size*.2f,b->size*.2f,ca,cb);
    }
    for(unsigned f=0;f<fx.flame_count;f++){
        const bead *a=&fx.flames[f];float best=RIBBON_REACH*RIBBON_REACH;int found=-1;
        for(unsigned j=0;j<n;j++){
            if(newer[j]||fx.beads[j].line!=a->line)continue;
            const float d[3]={(float)(a->origin[0]-fx.beads[j].origin[0]),(float)(a->origin[1]-fx.beads[j].origin[1]),(float)(a->origin[2]-fx.beads[j].origin[2])};
            const float d2=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
            if(d2<best){best=d2;found=(int)j;}
        }
        if(found<0)continue;
        newer[found]=1;
        const bead *b=&fx.beads[found];
        const float ra[3]={(float)(a->origin[0]-eye[0]),(float)(a->origin[1]-eye[1]),(float)(a->origin[2]-eye[2])};
        const float rb[3]={(float)(b->origin[0]-eye[0]),(float)(b->origin[1]-eye[1]),(float)(b->origin[2]-eye[2])};
        uint8_t ca[3],cb[3];
        colour_at(a->palette,.8f,.8f,ca);colour_at(b->palette,.36f+.28f*b->heat,.62f,cb);
        draw_ribbon(p,ra,rb,a->size*.22f,b->size*.2f,ca,cb);
    }
}
static particle *particle_new(void){
    for(unsigned n=0;n<PARTICLES;n++){
        particle *q=&fx.particles[fx.particle_next];fx.particle_next=(fx.particle_next+1)%PARTICLES;
        if(!q->kind){memset(q,0,sizeof *q);fx.live++;fx.stats.particles++;return q;}
    }
    return NULL;
}
/* The engine draws several shapes for one hit. One aftermath per place and moment. */
static int event_new(unsigned kind,const int32_t origin[3],float reach,uint32_t tick,uint32_t window){
    for(unsigned i=0;i<EVENTS;i++){
        const event *e=&fx.events[i];
        if(e->kind!=kind+1||tick-e->tick>window)continue;
        const float d[3]={(float)(origin[0]-e->origin[0]),(float)(origin[1]-e->origin[1]),(float)(origin[2]-e->origin[2])};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<reach*reach)return 0;
    }
    event *e=&fx.events[fx.event_next++%EVENTS];
    e->kind=(uint8_t)(kind+1);e->tick=tick;memcpy(e->origin,origin,sizeof e->origin);
    return 1;
}
static void particle_at(particle *q,const int32_t origin[3],const float offset[3]){
    for(unsigned k=0;k<3;k++)q->pos[k]=(double)origin[k]+(offset?offset[k]:0);
}
/* A cannon hit: sparks thrown off the surface and a spot left glowing on it. */
static void spawn_impact(const int32_t origin[3],const float normal[3],float size,unsigned palette,uint32_t seed,uint32_t tick){
    const float helper[3]={fabsf(normal[1])<.9f?0.f:1.f,fabsf(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    const float lift[3]={normal[0]*size*.03f,normal[1]*size*.03f,normal[2]*size*.03f};
    for(unsigned k=0;k<9;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*31u;
        const float tilt=.35f+1.05f*unit(r),turn=6.2831853f*unit(r+1),speed=size*(.004f+.007f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,lift);
        q->kind=P_SPARK;q->palette=(uint8_t)palette;q->heat=1.f;q->size=size*.028f;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=(uint16_t)(260+220*unit(r+3));q->born=tick;q->seed=r;
    }
    particle *q=particle_new();if(!q)return;
    particle_at(q,origin,NULL);memcpy(q->normal,normal,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.55f;q->size=size*.15f;q->life=900;q->born=tick;q->seed=seed;
}
/* A rocket's impact flash: fast sparks in every direction. */
static void spawn_burst(const int32_t origin[3],float size,uint32_t seed,uint32_t tick,unsigned count){
    for(unsigned k=0;k<count;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*37u;
        float dir[3];sphere_point(r,dir);
        const float speed=size*(.0015f+.0028f*unit(r+2));
        for(unsigned i=0;i<3;i++)q->vel[i]=dir[i]*speed;
        particle_at(q,origin,NULL);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FLASH;q->heat=.92f;q->size=size*.008f;q->gravity=size*4e-6f;q->drag=500.f;
        q->life=(uint16_t)(300+300*unit(r+3));q->born=tick;q->seed=r;
    }
}
/* An explosion: embers that fly out, arc and fall, and a glow where it was. */
static void spawn_explosion(const int32_t origin[3],float size,uint32_t seed,uint32_t tick){
    for(unsigned k=0;k<12;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*41u;
        float dir[3];sphere_point(r,dir);
        dir[1]-=GRAVITY_Y*.35f;normalise(dir); /* thrown upward a little more than down */
        const float speed=size*(.0012f+.002f*unit(r+2));
        const float start[3]={dir[0]*size*.3f,dir[1]*size*.3f,dir[2]*size*.3f};
        for(unsigned i=0;i<3;i++)q->vel[i]=dir[i]*speed;
        particle_at(q,origin,start);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.78f+.22f*unit(r+4);q->size=size*.014f;q->gravity=size*2.2e-6f;q->drag=900.f;
        q->life=(uint16_t)(700+800*unit(r+3));q->born=tick;q->seed=r;
    }
    particle *q=particle_new();if(!q)return;
    particle_at(q,origin,NULL);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=.3f;q->size=size*1.15f;q->life=GP_MARK_EXPLOSION_GLOW_MS;q->born=tick;q->seed=seed;
}
/* A missile's blast on a wall or street (docs/WEAPON-EFFECTS.md#missile-scorch).
 * The engine reports no hit, so a missile's dome (an impact haze that
 * blast_seen finds is a missile's, or a Starburst's burst haze) and the
 * explosion a fireball of it starts (spawn_explosion) are paired, whichever is
 * seen first, when they are within STRIKE_MS of each other and within the
 * explosion's size (at least STRIKE_REACH) of each other. The pair leaves a
 * missile's scorch under the dome, reaching GP_MARK_MISSILE_SCORCH of the
 * explosion's size, and once its surface is found the explosion's glow stands
 * over it (strike_glow). Each explosion takes one dome, the nearest still
 * waiting, and a dome takes only an explosion still waiting: a dome comes
 * about 100 ms before its own explosion, so the rockets of a salvo each keep
 * their own. A dome that has waited STRIKE_MS without an explosion of its own
 * shares the nearest explosion (strike_sweep, once a frame): it leaves its
 * scorch, and the glow stays the first dome's. */
#define STRIKE_MS 300
#define STRIKE_DOME_MS 2000 /* a dome drawn again within this of its first sight is the same dome */
#define STRIKE_REACH 2000.f
static strike *strike_new(unsigned kind,const int32_t origin[3],uint32_t tick){
    strike *s=&fx.strikes[fx.strike_next++%STRIKES];
    memset(s,0,sizeof *s);
    s->kind=(uint8_t)kind;s->tick=tick;memcpy(s->origin,origin,sizeof s->origin);
    return s;
}
static float strike_away(const strike *s,const int32_t origin[3]){
    const float d[3]={(float)(origin[0]-s->origin[0]),(float)(origin[1]-s->origin[1]),(float)(origin[2]-s->origin[2])};
    return d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
}
static int strike_close(uint32_t a,uint32_t b){return (int32_t)(a-b)<=STRIKE_MS&&(int32_t)(b-a)<=STRIKE_MS;}
/* The nearest explosion within its reach of origin and STRIKE_MS of tick:
 * only one still waiting for its dome, unless shared. */
static strike *strike_explosion_near(const int32_t origin[3],uint32_t tick,int shared){
    strike *best=NULL;float nearest=0;
    for(unsigned i=0;i<STRIKES;i++){
        strike *e=&fx.strikes[i];
        if(e->kind!=STRIKE_EXPLOSION||(e->pairs&&!shared)||!strike_close(e->tick,tick))continue;
        const float reach=e->size>STRIKE_REACH?e->size:STRIKE_REACH,away=strike_away(e,origin);
        if(away<reach*reach&&(!best||away<nearest)){best=e;nearest=away;}
    }
    return best;
}
static void strike_pair(strike *dome,strike *blast){
    const uint32_t seed=blast->pairs?hash(blast->seed+0x9e3779b9u*blast->pairs):blast->seed;
    if(!blast->pairs)memcpy(blast->normal,dome->normal,sizeof blast->normal);
    if(blast->pairs<255)blast->pairs++;
    dome->pairs=1;
    gp_mark_hit h;memset(&h,0,sizeof h);
    h.kind=GP_MARK_MISSILE;memcpy(h.origin,dome->origin,sizeof h.origin);memcpy(h.normal,dome->normal,sizeof h.normal);
    h.seed=seed;h.reach=blast->size*GP_MARK_MISSILE_SCORCH;
    const int taken=gp_surface_marks_hit(&h);
    if(fx.trace)fprintf(stderr,"[weapon-fx] missile strike at %d %d %d (normal %.2f %.2f %.2f), %+d ms from its explosion of size %.0f%s: scorch reach %.0f%s\n",
        dome->origin[0],dome->origin[1],dome->origin[2],dome->normal[0],dome->normal[1],dome->normal[2],(int)(int32_t)(dome->tick-blast->tick),
        blast->size,seed==blast->seed?", whose glow it keeps":", shared",h.reach,taken?"":"; the marks do not take it");
}
static void strike_dome(uint32_t model,const int32_t origin[3],const float normal[3],uint32_t tick){
    float n[3]={normal[0],normal[1],normal[2]};
    if(normalise(n)<.5f)return;
    for(unsigned i=0;i<STRIKES;i++){
        const strike *s=&fx.strikes[i];
        if(s->kind==STRIKE_DOME&&s->model==model&&tick-s->tick<=STRIKE_DOME_MS&&!memcmp(s->origin,origin,sizeof s->origin))return;
    }
    strike *d=strike_new(STRIKE_DOME,origin,tick);
    d->model=model;memcpy(d->normal,n,sizeof d->normal);
    strike *e=strike_explosion_near(origin,tick,0);
    if(e)strike_pair(d,e);
}
static void strike_explosion(const int32_t origin[3],float size,uint32_t seed,uint32_t tick){
    strike *e=strike_new(STRIKE_EXPLOSION,origin,tick);
    e->size=size;e->seed=seed;
    const float reach=size>STRIKE_REACH?size:STRIKE_REACH;
    strike *best=NULL;float nearest=reach*reach;
    for(unsigned i=0;i<STRIKES;i++){
        strike *d=&fx.strikes[i];
        if(d->kind!=STRIKE_DOME||d->pairs||!strike_close(d->tick,tick))continue;
        const float away=strike_away(d,origin);
        if(away<nearest){best=d;nearest=away;}
    }
    if(best)strike_pair(best,e);
}
static void strike_sweep(uint32_t tick){
    for(unsigned i=0;i<STRIKES;i++){
        strike *d=&fx.strikes[i];
        if(d->kind!=STRIKE_DOME||d->pairs||(int32_t)(tick-d->tick)<STRIKE_MS)continue;
        strike *e=strike_explosion_near(d->origin,d->tick,1);
        if(e)strike_pair(d,e);
        else{
            d->pairs=1;
            if(fx.trace)fprintf(stderr,"[weapon-fx] missile dome at %d %d %d has no explosion: it leaves no scorch\n",d->origin[0],d->origin[1],d->origin[2]);
        }
    }
}
/* A missile's scorch has found its surface (point), or none (NULL): the glow
 * its explosion left stands over the scorch, lifted GP_MARK_EXPLOSION_LIFT of
 * the explosion's size off the surface, and like a bomb's blast's, large on
 * the screen it lies on the surface (aftermath). Without a surface it stays
 * where it started. */
static void strike_glow(uint32_t seed,const double point[3]){
    const strike *e=NULL;
    for(unsigned i=0;i<STRIKES&&!e;i++)if(fx.strikes[i].kind==STRIKE_EXPLOSION&&fx.strikes[i].pairs&&fx.strikes[i].seed==seed)e=&fx.strikes[i];
    if(!e)return;
    if(!point){
        if(fx.trace)fprintf(stderr,"[weapon-fx] missile strike at %d %d %d finds no surface; its glow stays where it started\n",e->origin[0],e->origin[1],e->origin[2]);
        return;
    }
    const float lift=GP_MARK_EXPLOSION_LIFT*e->size;
    for(unsigned i=0;i<PARTICLES;i++){
        particle *q=&fx.particles[i];
        if(q->kind!=P_AFTERGLOW||q->seed!=seed||q->soft)continue;
        double moved=0;
        for(unsigned k=0;k<3;k++){const double to=point[k]+(double)e->normal[k]*lift;moved+=(to-q->pos[k])*(to-q->pos[k]);q->pos[k]=to;}
        memcpy(q->normal,e->normal,sizeof q->normal);q->soft=2;
        if(fx.trace)fprintf(stderr,"[weapon-fx] missile strike's glow stands over its scorch at %.0f %.0f %.0f, %.0f units from where it started\n",
            point[0],point[1],point[2],sqrt(moved));
        return;
    }
}
/* The lingering trail (docs/WEAPON-EFFECTS.md#lingering-trail): each point of
 * a missile's path joined to the one before it. A length starts at the middle
 * of its glow's palette and cools down it to nothing over WAKE_LIFE_MS, and
 * widens as it goes. The newest point rides with the missile (flight()), and
 * stays where the engine last drew it. */
#define TRAIL_HEAT .5f
#define TRAIL_GAIN .5f
#define TRAIL_MIN_SIZE 450.f
static void trail_length(const placement *p,const int32_t a[3],const int32_t b[3],float age_a,float age_b,float size,unsigned palette,unsigned start){
    const int32_t *eye=fx.view.eye;
    const float ra[3]={(float)(a[0]-eye[0]),(float)(a[1]-eye[1]),(float)(a[2]-eye[2])};
    const float rb[3]={(float)(b[0]-eye[0]),(float)(b[1]-eye[1]),(float)(b[2]-eye[2])};
    if(age_a>1)age_a=1;
    if(age_b>1)age_b=1;
    if(!start&&size<TRAIL_MIN_SIZE)size=TRAIL_MIN_SIZE;
    uint8_t ca[3],cb[3];
    const float heat=start?(float)start/255.f:TRAIL_HEAT;
    colour_at(palette,heat*powf(1.f-age_a,1.3f),TRAIL_GAIN,ca);colour_at(palette,heat*powf(1.f-age_b,1.3f),TRAIL_GAIN,cb);
    if(start){
        /* The thread of something that fell from the craft starts right under the camera. */
        const float ka=near_keep(p,ra,size*(.24f+.36f*age_a)),kb=near_keep(p,rb,size*(.24f+.36f*age_b));
        if(!(ka>0)&&!(kb>0))return;
        dim(ca,ka);dim(cb,kb);
    }
    draw_ribbon(p,ra,rb,size*(.24f+.36f*age_a),size*(.24f+.36f*age_b),ca,cb);
}
static void trail(const placement *p,uint32_t tick,int visible){
    if(!fx.wake_live)return;
    unsigned live=0;
    for(unsigned i=0;i<WAKES;i++){
        wake *w=&fx.wakes[i];
        if(!w->used)continue;
        const uint32_t age=tick-w->born,life=w->life?w->life:WAKE_LIFE_MS;
        if(tick<w->born||age>=life){w->used=0;continue;}
        live++;
        if(!visible||!w->older)continue;
        const wake *o=&fx.wakes[w->older-1];
        if(!o->used||o->serial!=w->serial)continue;
        trail_length(p,w->origin,o->origin,(float)age/(float)life,(float)(tick-o->born)/(float)life,w->size,w->palette,w->heat);
    }
    fx.wake_live=live;
}
/* The afterimage of the laser's bolts (see the laser): behind each bolt, the
 * stretch of its path that its tail covered in the last LASER_THREAD_MS: a
 * hot line, gold at the bolt, inside a soft red band, both fading to nothing
 * at the far end. A bolt flies straight, so this needs no points of the
 * lingering trail: where the bolt was last seen, which way it flies and how
 * fast is enough. When the engine stops drawing the bolt (it has struck) the
 * afterimage runs on to where its head had reached and is gone
 * LASER_THREAD_MS later. It is about as long as the bolt itself, so a stream
 * stays single bolts and never joins into a beam; near the camera both are
 * thin lines that fade (thin, near_keep, at its nearest point). */
static void laser_threads(const placement *p,uint32_t tick,int visible){
    if(!fx.laser_live)return;
    unsigned live=0;
    for(unsigned i=0;i<LASERS;i++){
        laser *l=&fx.lasers[i];
        if(!l->used)continue;
        const uint32_t since=tick-l->last_tick;
        if(tick<l->last_tick||(float)since>=LASER_THREAD_MS){l->used=0;continue;}
        live++;
        if(!visible||!l->moved||l->speed<LASER_SPEED_MIN)continue;
        float flown=0;
        for(unsigned k=0;k<3;k++)flown+=(float)(l->origin[k]-l->start[k])*l->axis[k];
        /* Distances behind where its centre was last seen: from, at the bolt, to, at the far end. */
        const float gone=(float)since/LASER_THREAD_MS,from=since?-LASER_FRONT:LASER_BACK;
        const int32_t *eye=fx.view.eye;
        if(!since&&LASER_ORB_GAIN>0){
            /* The bolt is in flight: the soft round glow around its head, towards the camera. */
            float head[3],toward[3];
            for(unsigned k=0;k<3;k++){head[k]=(float)(l->origin[k]-eye[k])+l->axis[k]*LASER_ORB_AT;toward[k]=-head[k];}
            const float keep=normalise(toward)>1e-6f?near_keep(p,head,LASER_ORB):0.f;
            if(keep>0){
                uint8_t glow[3];colour_at(GP_FX_PALETTE_GLOW,LASER_ORB_HEAT,LASER_ORB_GAIN*keep,glow);
                draw_disc(p,head,toward,LASER_ORB,glow,14,.25f);
            }
        }
        float to=LASER_BACK+l->speed*(LASER_THREAD_MS-(float)since);
        if(to>flown)to=flown;
        if(!(to>from+1.f))continue;
        float age_to=gone+(to>LASER_BACK?(to-LASER_BACK)/(l->speed*LASER_THREAD_MS):0.f);
        if(age_to>1)age_to=1;
        float a[3],b[3];
        for(unsigned k=0;k<3;k++){
            const float at=(float)(l->origin[k]-eye[k]);
            a[k]=at-l->axis[k]*from;b[k]=at-l->axis[k]*to;
        }
        const float along[3]={b[0]-a[0],b[1]-a[1],b[2]-a[2]},length2=along[0]*along[0]+along[1]*along[1]+along[2]*along[2];
        float s=length2>0?-(a[0]*along[0]+a[1]*along[1]+a[2]*along[2])/length2:0;
        s=s<0?0:s>1?1:s;
        const float nearest[3]={a[0]+along[0]*s,a[1]+along[1]*s,a[2]+along[2]*s};
        const float keep=near_keep(p,nearest,LASER_GLOW_WIDTH);
        if(!(keep>0))continue;
        const float hot=powf(1.f-gone,1.2f),cold=powf(1.f-age_to,1.2f);
        uint8_t ca[3],cb[3];
        if(LASER_GLOW_GAIN>0){
            const float wide=thin(p,nearest,LASER_GLOW_WIDTH);
            colour_at(GP_FX_PALETTE_GLOW,LASER_GLOW_HEAT*hot,LASER_GLOW_GAIN*keep,ca);
            colour_at(GP_FX_PALETTE_GLOW,LASER_GLOW_HEAT*cold,LASER_GLOW_GAIN*keep,cb);
            draw_ribbon(p,a,b,wide,wide*.6f,ca,cb);
        }
        const float wide=thin(p,nearest,LASER_LINE_WIDTH);
        colour_at(GP_FX_PALETTE_GLOW,LASER_LINE_HEAT*hot,LASER_LINE_GAIN*keep,ca);
        colour_at(GP_FX_PALETTE_GLOW,LASER_LINE_HEAT*cold,LASER_LINE_GAIN*keep,cb);
        draw_ribbon(p,a,b,wide,wide*.45f,ca,cb);
    }
    fx.laser_live=live;
}
/* Move what is alive by the game clock and draw it. */
static void aftermath(void){
    uint32_t tick=0;
    if(!word(0x509e90,&tick))return;
    const uint32_t elapsed=tick<fx.aftermath_tick?0:tick-fx.aftermath_tick;
    fx.aftermath_tick=tick;
    if(!fx.live&&!fx.mote_count&&!fx.wake_live&&!fx.laser_live&&!(fx.bead_count>1||(fx.bead_count&&fx.flame_count)))return;
    const int visible=fx.view.ok||view_read(&fx.view);
    placement p;
    if(visible)world_placement(&fx.view,&p);
    const float dt=elapsed>100?100.f:(float)elapsed;
    fx.batch_nv=fx.batch_ni=0;fx.batch_bloom=1.f;
    unsigned live=0;
    for(unsigned i=0;i<PARTICLES;i++){
        particle *q=&fx.particles[i];
        if(!q->kind)continue;
        if((int32_t)(q->born-tick)>0){live++;continue;} /* not lit yet (a bomb's fires) */
        const uint32_t age_ms=tick-q->born;
        if(age_ms>=q->life){q->kind=P_FREE;continue;}
        live++;
        const int moving=q->kind==P_SPARK||q->kind==P_EMBER;
        if((moving||q->kind==P_WISP)&&dt>0){
            const float keep=dt<q->drag?1.f-dt/q->drag:0.f;
            q->vel[1]+=GRAVITY_Y*q->gravity*dt;
            for(unsigned k=0;k<3;k++){q->vel[k]*=keep;q->pos[k]+=(double)(q->vel[k]*dt);}
        }
        if(!visible)continue;
        const float age=(float)age_ms/(float)q->life;
        const float rel[3]={(float)(q->pos[0]-fx.view.eye[0]),(float)(q->pos[1]-fx.view.eye[1]),(float)(q->pos[2]-fx.view.eye[2])};
        uint8_t hot[3],cold[3];
        if(moving){
            float dir[3]={q->vel[0],q->vel[1],q->vel[2]};
            const float speed=normalise(dir);
            if(speed<1e-6f)continue;
            float heat=q->heat,stretch=28.f;
            if(q->kind==P_SPARK)heat*=powf(1.f-age,1.2f);
            else{
                heat*=powf(1.f-age,.9f)*(.78f+.22f*sinf((float)(tick%4096)*.021f+unit(q->seed)*6.2831853f));
                stretch=42.f;
            }
            const float floor_length=q->size*3.f,length=speed*stretch>floor_length?speed*stretch:floor_length;
            colour_at(q->palette,heat,1.f,hot);colour_at(q->palette,heat*.3f,1.f,cold);
            float width=q->size*(1.f-.4f*age);
            if(q->soft){
                const float keep=near_keep(&p,rel,length*.5f>q->size?length*.5f:q->size);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                if(q->soft==2)width=thin(&p,rel,width);
            }
            draw_streak(&p,rel,dir,length,width,hot,cold,1.f);
        }else if(q->kind==P_HOTSPOT){
            /* Seen only from in front of the surface, and lifted off it by more
             * than the depth buffer can confuse at that distance. */
            const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
            if(!(facing>0))continue;
            const float distance=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=16.f+distance*.0005f;
            const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
            if(q->soft==3){
                /* A laser's scar: three soft discs on the surface, each further
                 * up the haze's colours, so that it is dull red after one hit
                 * and red around orange around gold once a stream has stayed
                 * on it. It simmers, cools from its heart outward and, at
                 * medium, lights what is around it. Large on the screen it is
                 * taken back (LASER_SCAR_CLOSE). */
                const float t=(float)(tick%8192),simmer=.9f+.1f*sinf(t*.027f+unit(q->seed)*6.2831853f)*sinf(t*.011f+1.7f);
                const float cool=powf(1.f-age,1.4f)*simmer;
                const float keep=LASER_SCAR_GAIN*(1.f-LASER_SCAR_CLOSE*crowd_weight(p.focal_x*.5f*q->size/distance,p.origin_y));
                colour_at(q->palette,q->heat*.62f*cool,.8f*keep,hot);draw_disc(&p,centre,q->normal,q->size,hot,14,.25f);
                colour_at(q->palette,q->heat*.82f*cool,.8f*keep,hot);draw_disc(&p,centre,q->normal,q->size*.5f,hot,12,.25f);
                colour_at(q->palette,q->heat*cool,.7f*keep,hot);draw_disc(&p,centre,q->normal,q->size*.22f,hot,10,1.f);
                /* Embers in it: small points that glow and dim each in its own time, and go out before the scar does. */
                float u[3],v[3];const float helper[3]={fabsf(q->normal[1])<.9f?0.f:1.f,fabsf(q->normal[1])<.9f?1.f:0.f,0.f};
                cross3(helper,q->normal,u);
                if(normalise(u)>1e-6f){
                    cross3(q->normal,u,v);
                    for(unsigned e=0;e<(unsigned)LASER_EMBERS;e++){
                        const uint32_t r=q->seed+e*97u;
                        const float turn=6.2831853f*unit(r),out=q->size*(.2f+.5f*unit(r+1));
                        const float glow=.5f+.5f*sinf(t*(.019f+.016f*unit(r+2))+6.2831853f*unit(r+3));
                        const float ember=q->heat*powf(1.f-age,2.2f)*(.55f+.45f*glow);
                        const float at[3]={centre[0]+(u[0]*cosf(turn)+v[0]*sinf(turn))*out,centre[1]+(u[1]*cosf(turn)+v[1]*sinf(turn))*out,
                            centre[2]+(u[2]*cosf(turn)+v[2]*sinf(turn))*out};
                        colour_at(q->palette,ember,keep,hot);draw_disc(&p,at,q->normal,q->size*(.05f+.05f*unit(r+4)),hot,8,1.f);
                    }
                }
                if(q->light>0){
                    const float up=q->light*.12f,at[3]={rel[0]+q->normal[0]*up,rel[1]+q->normal[1]*up,rel[2]+q->normal[2]*up};
                    float cam[3];to_camera(&p,at,cam);
                    light_at(&p,cam,q->light,q->palette,.62f,LASER_SCAR_LIGHT*q->heat*cool);
                }
                continue;
            }
            colour_at(q->palette,q->heat*powf(1.f-age,1.5f),.9f,hot);
            draw_disc(&p,centre,q->normal,q->size*(1.f-.25f*age),hot,q->light>0?16:10,.25f);
            if(q->light>0){
                /* A bomb's scorch lights what is around it while it cools (medium),
                 * from a little above the surface, unsteadily as its fires burn. */
                const float up=q->light*.12f,at[3]={rel[0]+q->normal[0]*up,rel[1]+q->normal[1]*up,rel[2]+q->normal[2]*up};
                float cam[3];to_camera(&p,at,cam);
                const float t=(float)(tick%8192);
                light_at(&p,cam,q->light,q->palette,.55f,SCORCH_LIGHT*powf(1.f-age,1.5f)*(.85f+.15f*sinf(t*.023f)*sinf(t*.0091f+1.3f)));
            }
        }else if(q->kind==P_FLAME){
            /* A fire left burning on the ground where a bomb went off: three
             * tongues that lick up from the surface, hot at the foot, over a
             * glow on the surface that flickers with them. It comes up in a
             * moment, burns down and gutters out. */
            const float t=(float)(tick%8192),phase=unit(q->seed)*6.2831853f;
            const float burn=powf(1.f-age,.6f)*(age_ms<160?(float)age_ms/160.f:1.f);
            const float flicker=.5f+.5f*sinf(t*.031f+phase)*sinf(t*.0127f+2.3f*phase);
            const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
            if(facing>0){
                const float distance=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=20.f+distance*.0006f;
                const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
                colour_at(q->palette,q->heat*.55f*sqrtf(burn)*(.75f+.25f*flicker),.9f,hot);
                draw_disc(&p,centre,q->normal,q->size*2.4f,hot,10,.25f);
                colour_at(q->palette,q->heat*sqrtf(burn)*(.7f+.3f*flicker),1.f,hot);
                draw_disc(&p,centre,q->normal,q->size*.8f*(.8f+.2f*flicker),hot,8,.6f);
            }
            float across[3];cross3(q->normal,rel,across);
            if(normalise(across)<1e-6f)continue;
            for(unsigned k=0;k<3;k++){
                const float lick=.5f+.5f*sinf(t*(.019f+.008f*(float)k)+phase*(1.f+(float)k));
                const float height=q->size*burn*(k?1.7f:3.f)*(.55f+.45f*lick);
                const float off=(k==1?-.6f:k==2?.6f:0.f)*q->size,lean=.14f*sinf(t*.011f+phase+2.f*(float)k);
                const float foot[3]={rel[0]+across[0]*off,rel[1]+across[1]*off,rel[2]+across[2]*off};
                float dir[3]={-q->normal[0]-across[0]*lean,-q->normal[1]-across[1]*lean,-q->normal[2]-across[2]*lean};
                normalise(dir);
                colour_at(q->palette,q->heat*sqrtf(burn)*(.8f+.2f*lick),1.f,hot);colour_at(q->palette,q->heat*.3f*sqrtf(burn),1.f,cold);
                const float keep=near_keep(&p,foot,height*.5f);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                draw_streak(&p,foot,dir,height,q->size*.5f*(.6f+.4f*burn),hot,cold,.6f);
            }
        }else if(q->kind==P_GLINT){
            /* The flare at the gun as a laser's bolt leaves it: a soft glow
             * around a hot heart, brightest at once and gone in a moment.
             * Right at the camera it is not drawn (near_keep). */
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            if(normalise(toward)<1e-6f)continue;
            const float keep=near_keep(&p,rel,q->size)*(1.f-age)*LASER_MUZZLE_GAIN;
            if(!(keep>0))continue;
            colour_at(q->palette,q->heat*.7f,keep,hot);
            draw_disc(&p,rel,toward,q->size,hot,12,.25f);
            colour_at(q->palette,q->heat,keep,hot);
            draw_disc(&p,rel,toward,q->size*.32f,hot,10,1.f);
        }else if(q->kind==P_WISP){
            /* A small flame left burning where a bomb went off: it flickers,
             * rises a little, shrinks and gutters out. */
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            if(normalise(toward)<1e-6f)continue;
            const float t=(float)(tick%8192),phase=unit(q->seed)*6.2831853f;
            const float flicker=.5f+.5f*sinf(t*.031f+phase)*sinf(t*.0127f+2.3f*phase);
            colour_at(q->palette,q->heat*powf(1.f-age,.5f)*(.62f+.38f*flicker),1.f,hot);
            draw_disc(&p,rel,toward,q->size*(1.f-.4f*age)*(.82f+.18f*flicker),hot,12,.25f);
        }else{
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            const float distance=normalise(toward);
            if(distance<1e-6f)continue;
            const float radius=q->size*(.85f+.35f*age);
            colour_at(q->palette,q->heat*sinf(3.14159265f*age),1.f,hot);
            if(q->soft==1){
                /* A bomblet's glow lies on the surface, lifted off it as a hot
                 * spot is: a disc that faced the viewer would be cut by the
                 * ground in a straight line. It keeps to the original's light
                 * where it is large on the screen. */
                const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
                const float keep=1.f-bomblet_weight(p.focal_x*.5f*radius/distance,p.origin_y);
                if(!(facing>0)||!(keep>0))continue;
                const float lift=16.f+distance*.0005f;
                const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
                dim(hot,keep);
                draw_disc(&p,centre,q->normal,radius,hot,16,.25f);
                continue;
            }
            if(q->soft==2){
                /* The glow of a bomb's blast stands in the air and faces the
                 * viewer, so the ground cuts it through its middle. From a
                 * distance that is the ground's own line; large on the screen,
                 * seen from above, it is a hard straight edge across the
                 * street. There the glow lies on the surface instead, as a
                 * bomblet's does (ring_weight; BLAST_GLOW_FLAT of its light,
                 * since none of it is hidden then). */
                const float flat=ring_weight(p.focal_x*.5f*radius/distance,p.origin_y);
                const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
                if(flat>0&&facing>0){
                    uint8_t low[3]={hot[0],hot[1],hot[2]};
                    const float lift=16.f+distance*.0005f;
                    const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
                    dim(low,flat*BLAST_GLOW_FLAT);
                    draw_disc(&p,centre,q->normal,radius,low,16,.25f);
                }
                if(!(flat<1.f))continue;
                dim(hot,1.f-flat);
            }
            draw_disc(&p,rel,toward,radius,hot,14,.25f);
        }
    }
    fx.live=live;
    if(visible){
        /* A tail behind each bit the engine is throwing, as long as it is fast. */
        for(unsigned i=0;i<fx.mote_count;i++){
            const mote *m=&fx.motes[i];
            float dir[3]={m->vel[0],m->vel[1],m->vel[2]};
            const float speed=normalise(dir);
            if(speed<.5f)continue;
            const float rel[3]={(float)(m->origin[0]-fx.view.eye[0]),(float)(m->origin[1]-fx.view.eye[1]),(float)(m->origin[2]-fx.view.eye[2])};
            float length=speed*90.f;
            if(length>m->size*8.f)length=m->size*8.f;
            uint8_t hot[3],cold[3];
            colour_at(m->palette,.5f+.3f*m->heat,.8f,hot);colour_at(m->palette,.2f,.8f,cold);
            float width=m->size*.4f;
            if(m->soft){
                /* A laser hit's bit close to the camera: its tail fades and stays a thin line. */
                const float keep=near_keep(&p,rel,length*.5f>m->size?length*.5f:m->size);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);width=thin(&p,rel,width);
            }
            draw_streak(&p,rel,dir,length,width,hot,cold,1.f);
            fx.stats.ribbons++;
        }
        ribbon(&p);
    }
    trail(&p,tick,visible);
    laser_threads(&p,tick,visible);
    batch_flush();
}
/* ---------------------------------------------------------------- lights --
 * Medium: what each effect casts on the world around it. Collected while the
 * world is drawn, in the effect's camera space, and handed to the renderer
 * after the opaque world is complete (docs/WEAPON-EFFECTS.md#cast-light). */
static void light_at(const placement *p,const float cam[3],float radius,unsigned palette,float heat,float intensity){
    if(fx.level<2||!(intensity>.02f)||!(radius>1.f))return;
    light l;
    memcpy(l.cam,cam,sizeof l.cam);
    if(l.cam[2]+radius<p->near_z||l.cam[2]-radius>p->far_z)return;
    uint8_t rgb[3];colour_at(palette,heat,1.f,rgb);
    for(unsigned q=0;q<3;q++)l.rgb[q]=rgb[q]/255.f*intensity;
    l.radius=radius;
    /* Several shapes of one hit stand in the same place: one light for them. */
    for(unsigned i=0;i<fx.light_count;i++){
        light *o=&fx.lights[i];
        const float d[3]={l.cam[0]-o->cam[0],l.cam[1]-o->cam[1],l.cam[2]-o->cam[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>radius*radius*.09f||o->radius>radius*2.f||radius>o->radius*2.f)continue;
        for(unsigned q=0;q<3;q++){const float both=o->rgb[q]>l.rgb[q]?o->rgb[q]+l.rgb[q]*.3f:l.rgb[q]+o->rgb[q]*.3f;o->rgb[q]=both;}
        if(radius>o->radius)o->radius=radius;
        return;
    }
    if(fx.light_count<LIGHTS)fx.lights[fx.light_count++]=l;
}
static void light_add(const placement *p,float mesh_z,float radius,unsigned palette,float heat,float intensity){
    const float cam[3]={p->t[0]+mesh_z*p->a[6],p->t[1]+mesh_z*p->a[7],p->t[2]+mesh_z*p->a[8]};
    light_at(p,cam,radius,palette,heat,intensity);
}
void gp_weapon_fx_lights_apply(void){
    const unsigned count=fx.light_count;
    fx.light_count=0;
    if(fx.level<2||!count||!fx.view.ok||!gp_render_fx_lights_available())return;
    /* The strongest on screen first: brightness times the square of the
     * radius as the camera sees it. */
    for(unsigned i=0;i<count;i++){
        light *l=&fx.lights[i];
        const float depth=l->cam[2]>l->radius*.25f?l->cam[2]:l->radius*.25f,seen=l->radius/depth;
        l->score=(l->rgb[0]+l->rgb[1]+l->rgb[2])*seen*seen;
    }
    gp_render_fx_light chosen[GP_RENDER_FX_LIGHTS];unsigned used=0;
    while(used<GP_RENDER_FX_LIGHTS){
        int best=-1;
        for(unsigned i=0;i<count;i++)if(fx.lights[i].score>0&&(best<0||fx.lights[i].score>fx.lights[best].score))best=(int)i;
        if(best<0)break;
        const light *l=&fx.lights[best];
        gp_render_fx_light *out=&chosen[used++];
        memcpy(out->position,l->cam,sizeof out->position);out->radius=l->radius;memcpy(out->rgb,l->rgb,sizeof out->rgb);
        fx.lights[best].score=0;
    }
    if(!used)return;
    gp_render_fx_view view={.origin_x=fx.view.origin_x,.origin_y=fx.view.origin_y,.focal_x=fx.view.focal_x,.focal_y=fx.view.focal_y,
                            .near_z=fx.view.near_z,.far_z=fx.view.far_z};
    /* The camera matrix carries the field of view: its columns are not unit
     * length. The renderer measures a light's reach in world units. */
    for(unsigned i=0;i<3;i++){
        const float *c=fx.view.c;
        const float length=sqrtf(c[i]*c[i]+c[3+i]*c[3+i]+c[6+i]*c[6+i]);
        view.axis[i]=length>1e-6f?1.f/length:1.f;
    }
    static int failed;
    if(gp_render_fx_lights(&view,chosen,used))fx.stats.lights+=used;
    else if(!failed){failed=1;fprintf(stderr,"[weapon-fx] cast light: %s\n",gp_render_error());}
}

/* ---------------------------------------------------------------- flight --
 * A missile from one frame to the next (docs/WEAPON-EFFECTS.md#flight). */
static missile *missile_track(uint32_t model,const int32_t origin[3],uint32_t tick,float size,unsigned palette){
    missile *found=NULL,*oldest=&fx.missiles[0];
    for(unsigned i=0;i<MISSILES;i++){
        missile *m=&fx.missiles[i];
        if(m->used&&m->model==model){found=m;break;}
        if(!m->used||(oldest->used&&m->last_tick<oldest->last_tick))oldest=m;
    }
    if(found){
        /* The engine uses a model again for the next missile: a gap, a step
         * back in time, or a place this one could not have flown to. */
        const uint32_t dt=tick-found->last_tick;
        float off=0,speed2=0;
        for(unsigned k=0;k<3;k++){
            const float d=(float)origin[k]-((float)found->origin[k]+found->vel[k]*(float)dt);
            off+=d*d;speed2+=found->vel[k]*found->vel[k];
        }
        const float allowed=MISSILE_LEAP*.5f+(found->moved?.6f*sqrtf(speed2):MISSILE_SPEED)*(float)dt;
        if(tick<found->last_tick||dt>400||off>allowed*allowed)found->used=0;
    }
    if(!found||!found->used){
        missile *m=found?found:oldest;
        memset(m,0,sizeof *m);
        m->used=1;m->model=model;m->born=m->last_tick=tick;m->serial=++fx.serial;m->seed=hash(model^(fx.serial*0x9e3779b9u));
        memcpy(m->origin,origin,sizeof m->origin);
        m->drop_tick=tick-WAKE_STEP_MS;m->spark_tick=tick;
        fx.stats.missiles++;
        found=m;
    }else if(tick!=found->last_tick){
        const uint32_t dt=tick-found->last_tick;
        if(dt<=100){for(unsigned k=0;k<3;k++)found->vel[k]=(float)(origin[k]-found->origin[k])/(float)dt;found->moved=1;}
        else{found->vel[0]=found->vel[1]=found->vel[2]=0;found->moved=0;}
        memcpy(found->origin,origin,sizeof found->origin);found->last_tick=tick;
    }
    found->size=size;found->palette=(uint8_t)palette;
    return found;
}
/* A spark shed by a missile's flame: it lags behind, drifts off the path and falls a little. */
static void spawn_shed(const missile *m,const float dir[3],float speed,uint32_t tick,float large,float thrown_far,int soft){
    particle *q=particle_new();if(!q)return;
    const uint32_t r=m->seed+tick*2654435761u;
    float side[3];sphere_point(r,side);
    const float carry=speed*.25f<12.f?speed*.25f:12.f,thrown=m->size*(.0012f+.0016f*unit(r+2))*thrown_far;
    for(unsigned k=0;k<3;k++)q->vel[k]=dir[k]*carry+side[k]*thrown;
    const float back[3]={-dir[0]*m->size*.5f,-dir[1]*m->size*.5f,-dir[2]*m->size*.5f};
    particle_at(q,m->origin,back);
    q->kind=P_SPARK;q->palette=m->palette;q->heat=.88f;q->size=m->size*large>50.f?m->size*large:50.f;
    q->gravity=m->size*5e-6f;q->drag=420.f;q->life=(uint16_t)(380+420*unit(r+3));q->born=tick;q->seed=r;q->soft=(uint8_t)soft;
}
/* The back-blast of an engine lighting: sparks in the launch puff's fire, thrown
 * back along the path in a cone, gone in under half a second. */
static void spawn_backblast(const int32_t origin[3],const float dir[3],float size,uint32_t seed,uint32_t tick){
    const float helper[3]={fabsf(dir[1])<.9f?0.f:1.f,fabsf(dir[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,dir,u);
    if(normalise(u)<1e-6f)return;
    cross3(dir,u,v);
    for(unsigned k=0;k<8;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*43u;
        const float tilt=.5f*unit(r),turn=6.2831853f*unit(r+1),speed=size*(.0035f+.0055f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(-dir[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,NULL);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.86f;q->size=size*.03f;q->gravity=size*6e-6f;q->drag=380.f;
        q->life=(uint16_t)(200+200*unit(r+3));q->born=tick;q->seed=r;
    }
}
/* A new point of a missile's path, where the missile is now. Returns it, plus one. */
static uint16_t wake_new(const missile *m,uint32_t tick,unsigned palette,uint16_t older){
    wake *w=&fx.wakes[fx.wake_next];
    if(!w->used)fx.wake_live++;
    *w=(wake){{m->origin[0],m->origin[1],m->origin[2]},tick,m->serial,m->size,older,(uint8_t)palette,1,0,0};
    const uint16_t id=(uint16_t)(fx.wake_next+1);
    fx.wake_next=(fx.wake_next+1)%WAKES;
    return id;
}
/* What a missile does on this frame beyond its flame's mesh. variant and
 * scale are its engine glow's. An IR missile (variant 0) and a Firestreak
 * (variant 2) appear with the glow at scale 8 and light later, at scale 132
 * (the IR missile after about 0.65 s, the Firestreak after about a second);
 * a Starburst's submunition (also variant 2) burns from the start at scale 32. */
static void flight(missile *m,const placement *p,unsigned variant,unsigned scale,uint32_t tick){
    float dir[3]={m->vel[0],m->vel[1],m->vel[2]};
    const float speed=m->moved?normalise(dir):0;
    const uint32_t age=tick-m->born;
    const int rail=variant==0||variant==2,lit=rail&&scale>=64,burning=!rail||scale>=16;
    if(lit&&!m->lit_tick)m->lit_tick=tick?tick:1;
    if(burning&&speed>1.f){
        /* The lingering trail, in the colour of what the missile leaves: a
         * lit Firestreak drops white-violet glows, the others only their own
         * flame's colour. Its newest point rides with the missile and is left
         * behind as a point of the path; the first is where it began to burn. */
        const unsigned thread=variant==2&&lit?GP_FX_PALETTE_GLOW_VIOLET:m->palette;
        wake *tip=m->newest?&fx.wakes[m->newest-1]:NULL;
        if(tip&&(!tip->used||tip->serial!=m->serial))tip=NULL;
        if(!tip){
            m->newest=wake_new(m,tick,thread,0);
            m->newest=wake_new(m,tick,thread,m->newest);
            m->drop_tick=tick;
        }else{
            memcpy(tip->origin,m->origin,sizeof tip->origin);tip->born=tick;tip->size=m->size;tip->palette=(uint8_t)thread;
            float gone=0;
            const wake *o=tip->older?&fx.wakes[tip->older-1]:NULL;
            if(o&&o->used&&o->serial==m->serial)for(unsigned k=0;k<3;k++){const float d=(float)(tip->origin[k]-o->origin[k]);gone+=d*d;}
            if(tick-m->drop_tick>=WAKE_STEP_MS||gone>=WAKE_STEP_UNITS*WAKE_STEP_UNITS){
                m->newest=wake_new(m,tick,thread,m->newest);m->drop_tick=tick;
            }
        }
        /* A spark about every 9,000 units of path, between 45 and 130 ms apart. */
        const float gap=9000.f/speed;
        if((float)(tick-m->spark_tick)>=(gap<45.f?45.f:gap>130.f?130.f:gap)+40.f*unit(m->seed+m->spark_tick)){
            m->spark_tick=tick;spawn_shed(m,dir,speed,tick,.05f,1.f,0);
        }
        if(!m->blasted)for(unsigned i=0;i<PUFFS;i++){
            puff *f=&fx.puffs[i];
            if(!f->tick||tick-f->tick>PUFF_WINDOW_MS)continue;
            const float d[3]={(float)(m->origin[0]-f->origin[0]),(float)(m->origin[1]-f->origin[1]),(float)(m->origin[2]-f->origin[2])};
            const float reach=4500.f+speed*(float)(tick-f->tick);
            if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>reach*reach)continue;
            spawn_backblast(f->origin,dir,f->size,m->seed,tick);f->tick=0;m->blasted=1;
            break;
        }
    }
    if(age>3000)m->blasted=1;
    /* Medium: the light that travels with it. The engine lights the
     * surroundings of a launch itself for up to 0.8 s, at every level,
     * so this one comes up after that: 0.8 s after an IR missile lights,
     * half a second after a Firestreak lights, 0.6 s after a rocket appears,
     * 1.25 s after a hypervelocity missile and 2 s after a Starburst's
     * submunition (docs/WEAPON-EFFECTS.md#travelling-light). */
    if(fx.level>1&&burning){
        float since;
        if(variant==2)since=lit?(float)(tick-m->lit_tick)-500.f:(float)age-2000.f;
        else if(variant==0)since=lit?(float)(tick-m->lit_tick)-800.f:-1.f;
        else since=(float)age-(variant==1?1250.f:600.f);
        const float rise=since>=LIGHT_RISE_MS?1.f:since/LIGHT_RISE_MS;
        if(rise>0){
            const float flicker=.9f+.1f*sinf((float)(tick%4096)*.043f+unit(m->seed)*6.2831853f);
            light_add(p,0,LIGHT_REACH+LIGHT_REACH_SCALE*(float)scale,m->palette,.72f,LIGHT_LEVEL*(scale<64?.6f:1.f)*rise*flicker);
        }
    }
}
/* ----------------------------------------------------------------- bombs --
 * What falls (docs/WEAPON-EFFECTS.md#bombs). A bomblet is the engine's own
 * small body (GpBmbClstr) and nothing else: no glow and no trail, so between
 * the puff at its release and its burst the original shows a dark speck. It
 * is followed by that body's model, as a missile is by its flame's. The engine
 * still draws the body. This module gives it a fuse (a small glow in the
 * engine glow's red-gold and a star that spits, a little behind the body on
 * its path), keeps a thread of its path that cools in FUSE_THREAD_MS, sheds a
 * spark about every FUSE_SPARK_MS and throws a few sparks down out of the
 * puff it was released in. At medium the fuse lights what it nears.
 *
 * Its burst is the large blue-grey haze (GpHazebom) and one fireball
 * (GpKlm). The haze is a flat quad the engine lays on the surface: over a
 * street the original shows it as a bright blue-white disc with the fire
 * inside it; on the landing pad and on flat roofs it is sorted behind the
 * surface and the original shows only the fire. The dome that stands for it
 * keeps BOMBLET_DOME of its light where it is small on the screen and
 * BOMBLET_DOME_CLOSE where it is large, shared among the bursts that stand
 * together; the parts of the fireball beyond the original's frames keep
 * BOMBLET_EXTRA and BOMBLET_EXTRA_CLOSE the same way. Around them the burst
 * throws debris along the ground and up, the cluster sends one ripple out
 * along the surface in the haze's blue-grey, and each spot keeps a scorch
 * that cools for BOMBLET_SCORCH_MS with a few small flames that gutter out.
 * Around the cluster the surface is left in the fire's glow, one glow for
 * the cluster as the ripple is, which comes up as the haze fades (from
 * BOMBLET_GLOW_AFTER_MS after the first burst) and is gone BOMBLET_GLOW_MS
 * later.
 *
 * A 500 kg or 1000 kg bomb is a missile's body (GpMisIr) at scale 128 or 196
 * carrying a missile's engine glow that never changes: the IR missile's
 * red-gold at scale 128, or the Firestreak's blue at scale 212. No missile
 * carries its glow at those sizes (theirs are 8, 32, 44, 96 and 132), so the
 * glow's size says what it is. The original shows a steady round glow that
 * falls at 15.6 units per ms and nothing behind it. Here it is a round light,
 * not a jet: the glow and its halo beat, slowly at the release and faster the
 * longer it has fallen, and on each beat a second halo leaves it, grows and
 * fades (the throb). Its path stays behind it as a thread that cools in about
 * a second (longer for the larger bomb), it sheds sparks in its own colour,
 * the puff it was released in throws sparks down, and at medium it lights
 * what it nears in its own colour. Large on the screen (right under the nose
 * camera) it keeps to the original's light: no throb, almost no halo, and
 * the camera sees the glow from inside until it is well clear of its shell
 * (SHELL_CLEAR), in a larger shell that is shaded as the glow of its true
 * size is, so the view is not washed in the glow's hottest colour (emit()).
 * Its thread, its sparks and the flames its blast leaves fade as they come
 * close to the camera (near_keep), the sparks it sheds stay thin lines there
 * (thin), and the puff it is released in keeps to the original's thin cloud
 * (puff_weight).
 *
 * Its explosion is the large impact haze (GpHazemaa from scale 1,100), the
 * growing fire cloud (GpFbmbx), fireballs that run out along the ground (four,
 * or eight for the larger bomb) and rise in a column, and shock rings (one
 * that rises, or six stacked for the larger bomb, which the engine also marks
 * with a white flash over the whole view). A missile's explosion starts with
 * the same haze, so the haze is followed from its first frame: a missile's is
 * gone in 0.8 s, a 500 kg bomb's in 1.1 s and a 1000 kg bomb's in 1.5 s, and
 * BLAST_DECIDE_MS after it appears how much is gone says whose it is. For a
 * bomb the blast then throws a fan of debris low along the surface, lobs
 * debris up and embers high that come down for seconds, and leaves a scorch
 * and hot patches that cool for seconds (at medium the scorch lights what is
 * around it) under one glow in the air. Its fireballs are marked as the
 * blast's: they start no explosion of their own, share their light, and
 * each one that runs outward along the ground leaves small fires burning
 * behind it (blast_fire), which gutter out over two or three seconds. The
 * 500 kg bomb also sends one ripple out along the surface, which the larger
 * bomb's own rings already are. All of it is larger, more and longer for
 * the 1000 kg bomb (bombs[]). */
enum { FALL_BOMBLET=1, FALL_BOMB500=2, FALL_BOMB1000=3 };
#define FUSE_SIZE .09f         /* the fuse against a sprite at scale 256: a glow about 300 units in radius */
#define FUSE_BEHIND 380.f      /* how far behind the body's centre it burns */
#define FUSE_THREAD 280.f      /* the size its thread is drawn at: 67 to 168 units wide */
enum { FUSE_THREAD_MS=450, FUSE_SPARK_MS=105, FUSE_HEAT=88 /* of 255, in the fire palette: orange */ };
#define FUSE_LIGHT_REACH 8500.f
#define FUSE_LIGHT_LEVEL .07f
#define BOMBLET_REACH 5200.f   /* a burst this near a bomblet seen a moment ago is its own */
#define BOMBLET_DOME 1.25f      /* the haze dome's light, small on the screen */
#define BOMBLET_DOME_CLOSE .9f  /* and large on it (bomblet_weight) */
#define BOMBLET_EXTRA 1.f
#define BOMBLET_EXTRA_CLOSE .3f
#define BOMBLET_LIGHT .5f      /* its fireball's cast light against a rocket's */
#define BOMBLET_FRINGE .8f     /* its fireball's soft outer fringe */
enum { BOMBLET_SCORCH_MS=3000, RIPPLE_MS=600, BOMBLET_GLOW_AFTER_MS=350, BOMBLET_GLOW_MS=1150 };
#define BOMBLET_GLOW 1.1f      /* the glow left on the surface around a cluster, against a burst's radius */
#define BOMBLET_GLOW_HEAT .58f /* in the fire's colours: orange */
#define RIPPLE_FROM .3f        /* the ripple's radius against the burst's, as it starts and as it ends */
#define RIPPLE_TO 1.35f
#define RIPPLE_LEVEL 1.f
#define RIPPLE_BAND .7f         /* the ring's soft band against its edge */
#define RIPPLE_EDGE_CLOSE .75f /* how much of its edge goes when the ring is large on the screen */
enum { BOMB_RIPPLE=0x80 /* with FALL_*: this burst is the one of its cluster that sends the ripple */, EVENT_RIPPLE=GP_FX_KINDS+1, EVENT_BLAST=GP_FX_KINDS+2 };
/* What something falling leaves and casts: how long its thread takes to cool
 * and where on its palette it starts (in 255ths), how often it sheds a spark,
 * how many sparks the puff it was released in throws, its light at medium
 * (reach, strength and heat), and how large the sparks it sheds are against
 * its thread and how far they are thrown against a bomblet's. By FALL_*. */
typedef struct { uint16_t thread_ms,spark_ms;uint8_t heat,eject;float light_reach,light_level,light_heat,spark,thrown; } fall_spec;
static const fall_spec falls[]={
    {0,0,0,0,0,0,0},
    {FUSE_THREAD_MS,FUSE_SPARK_MS,FUSE_HEAT,5,FUSE_LIGHT_REACH,FUSE_LIGHT_LEVEL,.6f,.05f,1.f},
    {1100,100,185,7,15000.f,.2f,.7f,.05f,2.6f},
    {1700,70,165,10,24000.f,.25f,.75f,.05f,2.6f},
};
#define BOMB_THREAD .55f       /* a bomb's thread against its glow's size */
/* The haze of a large explosion starts at scale BLAST_SCALE and shrinks
 * evenly: 1.375 of scale per ms for a missile, 1.0 for a 500 kg bomb and 0.733
 * for a 1000 kg bomb (GP_WEAPON_FX_TRACE=2, 15 December 2026). */
enum { BLAST_SCALE=1100, BLAST_DECIDE_MS=40, BLAST_LATE_MS=400, BLAST_OPEN=0x40, BLAST_NOT=0x41, BLAST_STRIKE=0x42 };
#define BLAST_MISSILE 1.22f
#define BLAST_BOMB500 .93f
/* A bomb's blast, the 500 kg bomb's and then the 1000 kg bomb's. reach: how
 * far its fire runs along the ground (the original's fireballs run from 1,000
 * to 7,360 units from the centre in 0.96 s, and from 1,835 to 14,680 in
 * 1.06 s). spread: how fast, in units per ms: a fire on the ground lights
 * when that reaches it. rise: how high the embers are thrown (the column of
 * fireballs rises 14,700). GP_WEAPON_FX_TRACE=2, 15 December 2026. */
typedef struct {
    float reach,spread,rise;
    uint8_t fan,high,rain,fires,patches;
    uint16_t scorch_ms,fire_ms,ripple_ms;
    float glow; /* the glow left in the air over the scorch, against reach (it fades in BLAST_GLOW_MS) */
} bomb_spec;
enum { BLAST_GLOW_MS=1700 };
static const bomb_spec bombs[2]={
    {7400.f,6.6f,7000.f,32,10,12,3,3,3000,2400,650,1.f},
    {14700.f,12.2f,12000.f,44,14,18,5,5,3600,2700,0,.5f},
};
/* The fireballs of a bomb's explosion appear up to 0.55 s after its haze and
 * up to 15,000 units from it (the top of the column). */
enum { BLAST_PART_MS=1300 };
#define BLAST_PART_REACH 17000.f
enum { BLAST_ADOPT_MS=100 }; /* a glow started this long before the blast's haze appeared, or since, is the blast's (blast_adopt) */
/* Its shock rings leave it for longer: the last of a 1000 kg bomb's starts
 * well over a second after its haze. */
enum { BLAST_RING_MS=2600 };
/* A bomb's light: its glow and its halo just before a beat and on it. On each
 * beat a second halo leaves it, grows to BOMB_THROB_REACH of the glow's size
 * and fades from BOMB_THROB_LEVEL (the throb). Large on the screen the light
 * loses BOMB_CLOSE of its halo (the 500 kg bomb BOMB500_CLOSE) and
 * BOMB_GLOW_CLOSE of its glow, and has no throb. */
#define BOMB_GLOW_LOW .85f
#define BOMB_GLOW_HIGH 1.f
#define BOMB_HALO_LOW .7f
#define BOMB_HALO_HIGH 1.3f
#define BOMB_THROB_REACH 2.6f
#define BOMB_THROB_LEVEL .65f
#define BOMB_CLOSE .9f
#define BOMB_GLOW_CLOSE .1f
#define BOMB500_CLOSE .6f /* the 500 kg bomb keeps more of its halo: the original's glow is a wide red ball there */
#define BLAST_EXTRA_CLOSE .5f
enum { BLAST_FIRE_MS=240 };
#define BLAST_RIPPLE_FROM .25f /* the 500 kg bomb's ripple against its reach, as it starts and as it ends */
#define BLAST_RIPPLE_TO 1.5f
#define BLAST_RIPPLE_LEVEL .6f
#define RIPPLE_RADIUS 1990.5f  /* the shock ring's outer edge, in mesh units (scripts/weapon_fx_model.py) */
/* Something of this kind was falling within reach a moment ago. */
static int bomb_near(const int32_t origin[3],uint32_t tick,unsigned kind,float reach){
    for(unsigned i=0;i<MISSILES;i++){
        const missile *m=&fx.missiles[i];
        if(!m->used||m->fall!=kind||tick<m->last_tick||tick-m->last_tick>160)continue;
        const float d[3]={(float)(origin[0]-m->origin[0]),(float)(origin[1]-m->origin[1]),(float)(origin[2]-m->origin[2])};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<reach*reach)return 1;
    }
    return 0;
}
/* The record of an effect that is being followed, if it has one that is still current. */
static const instance *tracked(uint32_t model,unsigned kind,uint32_t tick){
    for(unsigned i=0;i<INSTANCES;i++){
        const instance *it=&fx.instances[i];
        if(it->used&&it->model==model&&it->kind==kind)return tick>=it->last_tick&&tick-it->last_tick<=400?it:NULL;
    }
    return NULL;
}
/* Sparks thrown down and outward from the puff a bomb leaves: the charge that pushed it out. */
static void spawn_eject(const int32_t origin[3],const float dir[3],float size,uint32_t seed,uint32_t tick,unsigned count,int soft){
    const float helper[3]={fabsf(dir[1])<.9f?0.f:1.f,fabsf(dir[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,dir,u);
    if(normalise(u)<1e-6f)return;
    cross3(dir,u,v);
    for(unsigned k=0;k<count;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*47u;
        const float tilt=.25f+.85f*unit(r),turn=6.2831853f*unit(r+1),speed=size*(.002f+.003f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(dir[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,NULL);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.86f;q->size=size*.025f;q->gravity=size*6e-6f;q->drag=380.f;
        q->life=(uint16_t)(220+200*unit(r+3));q->born=tick;q->seed=r;q->soft=(uint8_t)soft;
    }
}
/* A bomblet's burst: debris, most of it thrown low along the ground and the
 * rest up; then, once for bursts that land on one spot, a scorch on the
 * surface and four small flames on it. reach: the burst's radius. */
static void spawn_bomblet(const int32_t origin[3],const float normal[3],float reach,uint32_t seed,uint32_t tick){
    const float helper[3]={fabsf(normal[1])<.9f?0.f:1.f,fabsf(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    const float lift[3]={normal[0]*reach*.012f,normal[1]*reach*.012f,normal[2]*reach*.012f};
    for(unsigned k=0;k<16;k++){
        particle *q=particle_new();if(!q)break;
        const uint32_t r=seed+k*53u;
        const int low=k<9;
        const float tilt=low?1.2f+.3f*unit(r):.15f+.8f*unit(r),turn=6.2831853f*((float)k/16.f+.1f*unit(r+1));
        const float speed=reach*(low?.0021f+.0025f*unit(r+2):.0012f+.0017f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.0175f;q->gravity=reach*(low?1.2e-6f:2.6e-6f);q->drag=low?520.f:800.f;
        q->life=(uint16_t)(420+(low?320:600)*unit(r+3));q->born=tick;q->seed=r;
    }
    /* Embers, lobbed up to fall back and go out. */
    for(unsigned k=0;k<6;k++){
        particle *q=particle_new();if(!q)break;
        const uint32_t r=seed+700u+k*43u;
        const float tilt=.2f+.7f*unit(r),turn=6.2831853f*unit(r+1),speed=reach*(.0007f+.0009f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,lift);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.78f+.22f*unit(r+4);q->size=reach*.0105f;q->gravity=reach*1.2e-6f;q->drag=900.f;
        q->life=(uint16_t)(800+900*unit(r+3));q->born=tick;q->seed=r;
    }
    if(!event_new(GP_FX_BOMBLET,origin,reach*.11f,tick,BOMBLET_SCORCH_MS))return;
    {
        /* Its mark: a small scorch, the scorch disc's size over 0.55 (as a
         * bomb's scorch glow is 0.55 of its reach), charred under its four flames. */
        gp_mark_hit h;memset(&h,0,sizeof h);
        h.kind=GP_MARK_SCORCH;h.spec=GP_MARK_BOMBLET;memcpy(h.origin,origin,sizeof h.origin);memcpy(h.normal,normal,sizeof h.normal);
        h.seed=seed;h.reach=reach*(.24f+.06f*unit(seed+5))/.55f;h.fires=4;
        for(unsigned k=0;k<4;k++){
            const uint32_t r=seed+90u+k*59u;
            float side[3];sphere_point(r,side);
            const float out=reach*(.03f+.07f*unit(r+5));
            for(unsigned i=0;i<3;i++)h.fire[k][i]=(float)origin[i]+normal[i]*reach*.05f+side[i]*out;
            h.fire[k][3]=1.2f*reach*(.07f+.04f*unit(r+4));
        }
        if(normalise(h.normal)>1e-6f)gp_surface_marks_hit(&h);
    }
    particle *q=particle_new();if(!q)return;
    particle_at(q,origin,NULL);memcpy(q->normal,normal,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.75f;q->size=reach*(.24f+.06f*unit(seed+5));q->life=BOMBLET_SCORCH_MS;q->born=tick;q->seed=seed;
    /* What still burns on the scorch: four small flames that rise a little and gutter out. */
    for(unsigned k=0;k<4;k++){
        q=particle_new();if(!q)return;
        const uint32_t r=seed+90u+k*59u;
        float side[3];sphere_point(r,side);
        const float rise=reach*(.00009f+.00008f*unit(r+2)),out=reach*(.03f+.07f*unit(r+5));
        const float start[3]={normal[0]*reach*.05f+side[0]*out,normal[1]*reach*.05f+side[1]*out,normal[2]*reach*.05f+side[2]*out};
        for(unsigned i=0;i<3;i++)q->vel[i]=normal[i]*rise+side[i]*rise*.2f;
        particle_at(q,origin,start);
        q->kind=P_WISP;q->palette=GP_FX_PALETTE_FIRE;q->heat=.6f;q->size=reach*(.07f+.04f*unit(r+4));q->gravity=0;q->drag=6000.f;
        q->life=(uint16_t)(1900+400*k+400*unit(r+3));q->born=tick;q->seed=r;
    }
}
/* The fire's glow on the surface around a cluster of bomblet bursts, one for
 * the cluster as its ripple is: it starts BOMBLET_GLOW_AFTER_MS after the
 * first burst, comes up as the haze fades, and is gone BOMBLET_GLOW_MS later. */
static void spawn_bomblet_glow(const int32_t origin[3],const float normal[3],float reach,uint32_t seed,uint32_t tick){
    particle *q=particle_new();if(!q)return;
    particle_at(q,origin,NULL);memcpy(q->normal,normal,sizeof q->normal);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=BOMBLET_GLOW_HEAT;q->size=reach*BOMBLET_GLOW;q->life=BOMBLET_GLOW_MS;q->born=tick+BOMBLET_GLOW_AFTER_MS;q->seed=seed+7;q->soft=1;
}
/* A new point of something falling: a missile's point with a life and a heat of its own. */
static uint16_t fall_point(const missile *m,uint32_t tick,uint16_t older,unsigned life,unsigned heat){
    const uint16_t id=wake_new(m,tick,m->palette,older);
    fx.wakes[id-1].life=(uint16_t)life;fx.wakes[id-1].heat=(uint8_t)heat;
    return id;
}
/* Which bomb carries this glow (FALL_BOMB*), or 0 for a missile's. */
static unsigned bomb_kind(unsigned variant,unsigned scale){
    return variant==0&&scale==128?FALL_BOMB500:variant==2&&scale==212?FALL_BOMB1000:0;
}
/* A bomb's light beats, and twice as fast after 2.4 s of falling: how far it
 * is from one beat to the next, 0 on the beat and up to 1 just before the next. */
static float bomb_beat(const missile *m,uint32_t tick){
    const float t=(float)(tick-m->born),rate=m->fall==FALL_BOMB1000?.0017f:.0026f;
    const float beats=rate*t*(1.f+t/4800.f);
    return beats-floorf(beats);
}
/* What a bomblet or a bomb does on this frame around its body: its thread, its
 * sparks, the sparks out of its puff and, at medium, its light. p: where its
 * fuse or its light is drawn, or NULL when that is not in view. */
static void fall(missile *m,const placement *p,uint32_t tick){
    const fall_spec *s=&falls[m->fall];
    float dir[3]={m->vel[0],m->vel[1],m->vel[2]};
    const float speed=m->moved?normalise(dir):0;
    if(speed>1.f){
        wake *tip=m->newest?&fx.wakes[m->newest-1]:NULL;
        if(tip&&(!tip->used||tip->serial!=m->serial))tip=NULL;
        if(!tip){
            m->newest=fall_point(m,tick,0,s->thread_ms,s->heat);
            m->newest=fall_point(m,tick,m->newest,s->thread_ms,s->heat);
            m->drop_tick=tick;
        }else{
            memcpy(tip->origin,m->origin,sizeof tip->origin);tip->born=tick;tip->size=m->size;
            if(tick-m->drop_tick>=WAKE_STEP_MS){m->newest=fall_point(m,tick,m->newest,s->thread_ms,s->heat);m->drop_tick=tick;}
        }
        if((float)(tick-m->spark_tick)>=(float)s->spark_ms+40.f*unit(m->seed+m->spark_tick)){m->spark_tick=tick;spawn_shed(m,dir,speed,tick,s->spark,s->thrown,m->fall!=FALL_BOMBLET?2:0);}
        if(!m->blasted)for(unsigned i=0;i<PUFFS;i++){
            puff *f=&fx.puffs[i];
            if(!f->tick||tick-f->tick>PUFF_WINDOW_MS)continue;
            const float d[3]={(float)(m->origin[0]-f->origin[0]),(float)(m->origin[1]-f->origin[1]),(float)(m->origin[2]-f->origin[2])};
            const float reach=4500.f+speed*(float)(tick-f->tick);
            if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>reach*reach)continue;
            spawn_eject(f->origin,dir,f->size,m->seed,tick,s->eject,m->fall!=FALL_BOMBLET?2:0);f->tick=0;m->blasted=1;
            break;
        }
    }
    if(tick-m->born>PUFF_WINDOW_MS)m->blasted=1;
    if(fx.level>1&&p){
        const float rise=(float)(tick-m->born)/250.f;
        const float since=1.f-bomb_beat(m,tick);
        const float flicker=m->fall==FALL_BOMBLET?.88f+.12f*sinf((float)(tick%4096)*.057f+unit(m->seed)*6.2831853f):.6f+.4f*since*since;
        light_add(p,0,s->light_reach,m->palette,s->light_heat,s->light_level*(rise<1.f?rise:1.f)*flicker);
    }
}
/* A bomb's blast (bombs[]): what it throws and what it leaves. */
/* A blast is known BLAST_DECIDE_MS after its haze appears, and a fireball of
 * it that is drawn before then has started an explosion of its own, as a
 * missile's hit does: embers, and a glow that faces the viewer. The embers are
 * the blast's as well. The glow is handed to the blast, so that large on the
 * screen it lies on the surface as the blast's own does, and the ground does
 * not cut it in a straight line (aftermath). */
static void blast_adopt(const blast *b,uint32_t tick){
    for(unsigned i=0;i<PARTICLES;i++){
        particle *q=&fx.particles[i];
        if(q->kind!=P_AFTERGLOW||q->soft||(uint32_t)(q->born+BLAST_ADOPT_MS-b->born)>tick-b->born+BLAST_ADOPT_MS)continue;
        const float d[3]={(float)(q->pos[0]-b->origin[0]),(float)(q->pos[1]-b->origin[1]),(float)(q->pos[2]-b->origin[2])};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<BLAST_PART_REACH*BLAST_PART_REACH){memcpy(q->normal,b->normal,sizeof q->normal);q->soft=2;}
    }
}
static void spawn_bomb(const blast *b,uint32_t tick){
    const bomb_spec *s=&bombs[b->kind==FALL_BOMB1000];
    const float *n=b->normal,reach=s->reach;const uint32_t seed=b->seed;
    blast_adopt(b,tick);
    const float helper[3]={fabsf(n[1])<.9f?0.f:1.f,fabsf(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    const float lift[3]={n[0]*reach*.012f,n[1]*reach*.012f,n[2]*reach*.012f};
    /* The fan: debris thrown low along the surface, out to about where the fire runs. */
    for(unsigned k=0;k<s->fan;k++){
        particle *q=particle_new();if(!q)break;
        const uint32_t r=seed+k*53u;
        const float tilt=1.2f+.3f*unit(r),turn=6.2831853f*((float)k+.6f*unit(r+1))/(float)s->fan;
        const float speed=reach*(.00135f+.00165f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,b->origin,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.016f;q->gravity=reach*1.0e-6f;q->drag=520.f;
        q->life=(uint16_t)(560+540*unit(r+3));q->born=tick;q->seed=r;q->soft=1;
    }
    /* Thrown up and out: it arcs over and falls back. */
    for(unsigned k=0;k<s->high;k++){
        particle *q=particle_new();if(!q)break;
        const uint32_t r=seed+400u+k*47u;
        const float tilt=.15f+.75f*unit(r),turn=6.2831853f*unit(r+1),speed=reach*(.0012f+.0018f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,b->origin,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.008f;q->gravity=reach*2.4e-6f;q->drag=800.f;
        q->life=(uint16_t)(600+600*unit(r+3));q->born=tick;q->seed=r;q->soft=1;
    }
    /* The rain: embers thrown high, up to where the column of fire rises, that
     * come down and go out as they reach the ground again. */
    for(unsigned k=0;k<s->rain;k++){
        particle *q=particle_new();if(!q)break;
        const uint32_t r=seed+800u+k*43u;
        const float pull=.012f,tilt=.04f+.4f*unit(r),turn=6.2831853f*unit(r+1),speed=sqrtf(2.f*pull*s->rise*(.5f+.5f*unit(r+2)));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,b->origin,lift);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.8f+.2f*unit(r+4);q->size=reach*.005f>45.f?reach*.005f:45.f;q->gravity=pull;q->drag=6000.f;
        q->life=(uint16_t)(2.f*speed*ct/pull);q->born=tick;q->seed=r;q->soft=1;
    }
    /* Once for blasts on one spot: the scorch, hot patches around it and the fires. */
    if(!event_new(EVENT_BLAST,b->origin,reach*.2f,tick,s->scorch_ms))return;
    /* Its mark: the scorch, with these patches and fires (surface_marks.h). */
    mark_hit(GP_MARK_SCORCH,b->kind==FALL_BOMB1000?GP_MARK_BOMB1000:GP_MARK_BOMB500,b->origin,n,seed);
    /* The scorch: a wide dull glow on the surface, which at medium lights
     * what is around it, and a hot heart. Both cool over scorch_ms. */
    particle *q=particle_new();if(!q)return;
    particle_at(q,b->origin,NULL);memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.85f;q->size=reach*.55f;q->life=s->scorch_ms;q->born=tick;q->seed=seed;
    q->light=reach*1.1f;
    /* The glow an explosion leaves in the air: one for the whole blast, not one for each of its fireballs. */
    q=particle_new();if(!q)return;
    particle_at(q,b->origin,lift);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=.4f;q->size=reach*s->glow;q->life=BLAST_GLOW_MS;q->born=tick;q->seed=seed+2;
    memcpy(q->normal,n,sizeof q->normal);q->soft=2; /* large on the screen it lies on the surface (aftermath) */
    q=particle_new();if(!q)return;
    particle_at(q,b->origin,NULL);memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.2f;q->life=(uint16_t)(s->scorch_ms*4u/5u);q->born=tick;q->seed=seed+1;
    for(unsigned k=0;k<s->patches;k++){
        q=particle_new();if(!q)return;
        const uint32_t r=seed+1200u+k*61u;
        const float out=reach*(.3f+.45f*unit(r)),turn=6.2831853f*((float)k+.7f*unit(r+1))/(float)s->patches;
        const float at[3]={(u[0]*cosf(turn)+v[0]*sinf(turn))*out,(u[1]*cosf(turn)+v[1]*sinf(turn))*out,(u[2]*cosf(turn)+v[2]*sinf(turn))*out};
        particle_at(q,b->origin,at);memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.8f;q->size=reach*(.1f+.08f*unit(r+2));
        q->life=(uint16_t)((float)s->scorch_ms*(.7f+.3f*unit(r+3)));q->born=tick;q->seed=r;
    }
    /* Fires near the middle; the rest are left by the fire that runs outward
     * (blast_fire). Each lights as that fire would reach it. */
    for(unsigned k=0;k<s->fires;k++){
        q=particle_new();if(!q)return;
        const uint32_t r=seed+1600u+k*59u;
        const float out=reach*(.06f+.26f*unit(r)),turn=6.2831853f*unit(r+1);
        const float at[3]={(u[0]*cosf(turn)+v[0]*sinf(turn))*out,(u[1]*cosf(turn)+v[1]*sinf(turn))*out,(u[2]*cosf(turn)+v[2]*sinf(turn))*out};
        particle_at(q,b->origin,at);memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=reach*(.035f+.03f*unit(r+4));
        q->life=(uint16_t)((float)s->fire_ms*(.75f+.5f*unit(r+3)));q->born=tick+(uint32_t)(out/s->spread);q->seed=r;q->soft=1;
    }
}
/* A missile, not a bomb, last seen at most ARRIVE_MS before this blast's
 * first frame and not since, whose last place carried on at its speed to that
 * frame lies within ARRIVE_REACH of it: the blast is that missile's. The IR
 * missile's haze shrinks at 1.12 of scale a ms, between a 500 kg bomb's 1.0
 * and the other missiles' 1.43 to 1.69, so its speed alone took it for a
 * bomb's (docs/WEAPON-EFFECTS.md#missile-scorch-ir, 17 December 2026). */
#define ARRIVE_REACH 4000.f
enum { ARRIVE_MS=160 };
static int missile_arrived(const blast *b){
    for(unsigned i=0;i<MISSILES;i++){
        const missile *m=&fx.missiles[i];
        if(!m->used||m->fall||m->last_tick>b->born||b->born-m->last_tick>ARRIVE_MS)continue;
        const float dt=(float)(b->born-m->last_tick);
        float away=0;
        for(unsigned k=0;k<3;k++){const float d=(float)m->origin[k]+(m->moved?m->vel[k]*dt:0.f)-(float)b->origin[k];away+=d*d;}
        if(away<ARRIVE_REACH*ARRIVE_REACH)return 1;
    }
    return 0;
}
/* The large haze of an explosion on this frame: its record, once it has one.
 * A haze first seen at BLAST_SCALE or larger is followed; BLAST_DECIDE_MS
 * later how much of it is gone says whose it is. A bomb's blast starts; a
 * missile's, which shrinks faster or starts larger (the hypervelocity
 * missile's, at 1,300), or where a missile just arrived (missile_arrived, the
 * IR missile's), is a missile's blast on a surface (strike_dome). */
static const blast *blast_seen(uint32_t model,const int32_t origin[3],const int16_t basis[9],unsigned scale,uint32_t tick){
    blast *b=NULL;
    for(unsigned i=0;i<BLASTS;i++){
        blast *c=&fx.blasts[i];
        if(c->kind&&c->model==model&&tick>=c->seen&&tick-c->seen<=BLAST_LATE_MS&&!memcmp(c->origin,origin,sizeof c->origin)){b=c;break;}
    }
    if(!b){
        if(scale<BLAST_SCALE||scale>0xffffu)return NULL;
        b=&fx.blasts[fx.blast_next++%BLASTS];
        memset(b,0,sizeof *b);
        b->model=model;b->born=b->seen=tick;b->seed=hash(model^(tick*0x9e3779b9u));b->kind=BLAST_OPEN;b->first=(uint16_t)scale;
        memcpy(b->origin,origin,sizeof b->origin);
        for(unsigned k=0;k<3;k++)b->normal[k]=(float)basis[6+k]/16384.f;
        return b;
    }
    b->seen=tick;
    const uint32_t age=tick-b->born;
    if(b->kind==BLAST_OPEN&&age>=BLAST_DECIDE_MS){
        const float gone=(float)((int)b->first-(int)scale)/(float)age;
        if(age>BLAST_LATE_MS||normalise(b->normal)<.5f)b->kind=BLAST_NOT;
        else if(b->first>BLAST_SCALE||gone>BLAST_MISSILE||missile_arrived(b))b->kind=BLAST_STRIKE;
        else b->kind=gone>BLAST_BOMB500?FALL_BOMB500:FALL_BOMB1000;
        if(fx.trace)fprintf(stderr,"[weapon-fx] blast haze %u at %d %d %d from scale %u, %.2f a ms gone after %u ms: %s\n",(unsigned)b->model,
                            (int)b->origin[0],(int)b->origin[1],(int)b->origin[2],(unsigned)b->first,gone,(unsigned)age,
                            b->kind==BLAST_NOT?"neither":b->kind==BLAST_STRIKE?"a missile's":b->kind==FALL_BOMB500?"a 500 kg bomb's":"a 1000 kg bomb's");
        if(b->kind==BLAST_STRIKE)strike_dome(b->model,b->origin,b->normal,b->born);
        else if(b->kind!=BLAST_NOT)spawn_bomb(b,tick);
    }
    return b;
}
/* The bomb's blast that a fireball here and now is part of: the nearest, or NULL. */
static const blast *blast_near(const int32_t origin[3],uint32_t tick,uint32_t within_ms){
    const blast *found=NULL;float nearest=BLAST_PART_REACH*BLAST_PART_REACH;
    for(unsigned i=0;i<BLASTS;i++){
        const blast *b=&fx.blasts[i];
        if((b->kind!=FALL_BOMB500&&b->kind!=FALL_BOMB1000)||tick<b->born||tick-b->born>within_ms)continue;
        const float d[3]={(float)(origin[0]-b->origin[0]),(float)(origin[1]-b->origin[1]),(float)(origin[2]-b->origin[2])};
        const float away=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
        if(away<nearest){nearest=away;found=b;}
    }
    return found;
}
/* The fire of a bomb's blast that runs outward along the ground leaves small
 * fires behind it: one where it is first seen clear of the centre, and one
 * about every BLAST_FIRE_MS after that, for as long as it keeps to the surface. */
static void blast_fire(instance *it,const blast *b,const int32_t origin[3],uint32_t tick){
    const bomb_spec *s=&bombs[b->kind==FALL_BOMB1000];
    drift(it,origin,tick);
    const float d[3]={(float)(origin[0]-b->origin[0]),(float)(origin[1]-b->origin[1]),(float)(origin[2]-b->origin[2])};
    const float up=d[0]*b->normal[0]+d[1]*b->normal[1]+d[2]*b->normal[2];
    const float out=sqrtf(fabsf(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]-up*up));
    const float rise=it->vel[0]*b->normal[0]+it->vel[1]*b->normal[1]+it->vel[2]*b->normal[2];
    const float run=sqrtf(fabsf(it->vel[0]*it->vel[0]+it->vel[1]*it->vel[1]+it->vel[2]*it->vel[2]-rise*rise));
    if(run<3.f||out<s->reach*.14f||fabsf(up)>300.f+.06f*out)return;
    if(it->fire_tick&&(int32_t)(tick-it->fire_tick)<0)return;
    const uint32_t r=it->seed+tick*2654435761u;
    /* The next is due after about BLAST_FIRE_MS: unevenly, as fires catch. */
    it->fire_tick=tick+(uint32_t)((float)BLAST_FIRE_MS*(.55f+.9f*unit(r+7)));
    if(!it->fire_tick)it->fire_tick=1;
    particle *q=particle_new();if(!q)return;
    /* On the surface under the fire, a little to one side of its path. */
    float side[3];cross3(b->normal,it->vel,side);
    const float aside=normalise(side)>1e-6f?s->reach*.07f*(2.f*unit(r+5)-1.f):0.f;
    const float at[3]={side[0]*aside-b->normal[0]*up,side[1]*aside-b->normal[1]*up,side[2]*aside-b->normal[2]*up};
    particle_at(q,origin,at);memcpy(q->normal,b->normal,sizeof q->normal);
    q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=s->reach*(.026f+.054f*unit(r+4)*unit(r+6));
    q->life=(uint16_t)((float)s->fire_ms*(.55f+.75f*unit(r+3)));q->born=tick;q->seed=r;q->soft=1;
    /* Its char joins the blast's scorch (surface_marks.h). */
    const float world[3]={(float)origin[0]+at[0],(float)origin[1]+at[1],(float)origin[2]+at[2]};
    gp_surface_marks_fire(world,q->size,b->kind==FALL_BOMB1000?GP_MARK_BOMB1000:GP_MARK_BOMB500);
}
static int draw_asset(int asset_id,const placement *p,float reach,float unit_px,float progress,int snap,unsigned skip,int from,int to,
                      const float *level,const float *own,int other_layer,const placement *other);
/* The engine has drawn a bomblet's body: follow it and draw its fuse over it. */
static void bomblet_after(void){
    const uint32_t tick=fx.after.tick;
    missile *m=missile_track(fx.after.model,fx.after.origin,tick,FUSE_THREAD,GP_FX_PALETTE_FIRE);
    m->fall=FALL_BOMBLET;
    fx.stats.kinds[GP_FX_BOMBLET]++;
    float dir[3]={m->vel[0],m->vel[1],m->vel[2]};
    const float speed=m->moved?normalise(dir):0;
    int32_t at[3];
    for(unsigned k=0;k<3;k++)at[k]=fx.after.origin[k]-(speed>1.f?(int32_t)(dir[k]*FUSE_BEHIND):0);
    static const float upright[9]={1,0,0,0,1,0,0,0,1};
    placement p;
    const int seen_now=camera(&p,at,upright,FUSE_SIZE);
    fall(m,seen_now?&p:NULL,tick);
    if(!seen_now)return;
    const float reach=gp_fx_assets[0][GP_FX_ASSET_MOTE].radius*FUSE_SIZE;
    if(p.t[2]+reach<p.near_z||p.t[2]-reach>p.far_z)return;
    const float across=sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]);
    const float unit_px=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*across:0;
    /* It burns unevenly: the glow breathes and the star spits. */
    const float t=(float)(tick%8192),phase=unit(m->seed)*6.2831853f;
    const float burn=1.f+.16f*sinf(t*.047f+phase)+.1f*sinf(t*.113f+2.f*phase);
    const float spit=.55f+.45f*sinf(t*.19f+phase)*sinf(t*.071f+1.7f*phase);
    const float levels[LAYER_SLOTS]={burn,spit,.8f*burn};
    if(!draw_asset(GP_FX_ASSET_MOTE,&p,reach,unit_px,0,0,0,GP_FX_PALETTE_GLOW_VIOLET,GP_FX_PALETTE_GLOW,levels,NULL,-1,NULL))return;
}
/* ----------------------------------------------------------------- crowd --
 * Hits that stand together (docs/WEAPON-EFFECTS.md#crowd). A Starburst's
 * submunitions burst a short way apart within half a second, each with a
 * flash, a dome and fireballs. A short way in front of the camera the meshes
 * stand whole where the original's flat sprites are cut off by the ground,
 * and add up to a solid white ball where the original leaves a haze. Measured
 * there, the whole of it gave 1.45 to 1.7 times the original's light and twice
 * the full-white pixels, and about a third of the flashes and domes brings
 * both near the original's. So, only while it is large on the screen:
 *  - a flash or a burst dome that shares its place with others of its kind
 *    keeps a share of its light, such that the group gives what one alone
 *    would. Counted from those of the frame before, so every one of a group
 *    gets the same share; on the frame a group appears, from those drawn
 *    before it in the frame;
 *  - a Starburst's burst keeps BURST_CLOSE of its flash and dome on top of
 *    that. Its flash is known by the submunition's bolt, which the engine drew
 *    within BOLT_REACH of the place a frame before, or by the dome that stands
 *    with it; a rocket's or another missile's flash has neither and is whole. */
#define BURST_CLOSE .35f
#define BOLT_REACH 24000.f
static unsigned hits_near(const hit *list,unsigned count,const int32_t origin[3],float radius,unsigned kind){
    unsigned n=0;
    for(unsigned i=0;i<count;i++){
        if(list[i].kind!=kind)continue;
        const float d[3]={(float)(origin[0]-list[i].origin[0]),(float)(origin[1]-list[i].origin[1]),(float)(origin[2]-list[i].origin[2])};
        const float reach=(radius+list[i].radius)*.8f;
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<reach*reach)n++;
    }
    return n;
}
static void hit_note(const int32_t origin[3],float radius,unsigned kind){
    if(fx.hit_count<HITS)fx.hits[fx.hit_count++]=(hit){{origin[0],origin[1],origin[2]},radius,(uint8_t)kind};
}
static int hit_seen(const int32_t origin[3],unsigned kind){
    return hits_near(fx.old_hits,fx.old_hit_count,origin,0,kind)||hits_near(fx.hits,fx.hit_count,origin,0,kind);
}
/* The share an effect of this kind keeps (record: it joins the frame's list),
 * or the share an explosion standing among such effects keeps. */
static float crowd(const int32_t origin[3],float radius,unsigned kind,int record){
    const unsigned old=hits_near(fx.old_hits,fx.old_hit_count,origin,radius,kind),now=hits_near(fx.hits,fx.hit_count,origin,radius,kind);
    if(!record){const unsigned n=old>now?old:now;return n>1?1.f/(float)n:1.f;}
    hit_note(origin,radius,kind);
    /* Not among the last frame's: it is new, and so are those drawn before it in this frame. */
    return 1.f/(float)(old?old:1+now);
}
/* How much of that applies: none while the effect's half-width is under 5% of
 * the screen's height, all of it from 18%. */
static float crowd_weight(float half_pixels,float screen_half_height){
    if(!(screen_half_height>0))return 0;
    const float f=(half_pixels/(2.f*screen_half_height)-.05f)/.13f;
    return f<=0?0:f>=1?1.f:f*f*(3.f-2.f*f);
}
/* How large a bomblet's burst is on the screen: 0 while its half-width is
 * under 12% of the screen's height, 1 from 45%. */
static float bomblet_weight(float half_pixels,float screen_half_height){
    if(!(screen_half_height>0))return 0;
    const float f=(half_pixels/(2.f*screen_half_height)-.12f)/.33f;
    return f<=0?0:f>=1?1.f:f*f*(3.f-2.f*f);
}
/* A launch puff right at the camera: a bomb released under the nose view, or
 * a missile leaving beside it. Its ignition and its bright heart would fill
 * the view with yellow-white there, where the original's puff is a thin
 * orange cloud. How much of the rule below applies: none while the puff's
 * half-width is under 20% of the screen's height (every launch seen from
 * outside the craft), all of it from 50%. */
#define PUFF_CLOUD_CLOSE .25f  /* what the puff loses at the camera: this much of its cloud, */
#define PUFF_HEART_CLOSE .6f   /* this much of its heart, and all of its ignition */
static float puff_weight(float half_pixels,float screen_half_height){
    if(!(screen_half_height>0))return 0;
    const float f=(half_pixels/(2.f*screen_half_height)-.2f)/.3f;
    return f<=0?0:f>=1?1.f:f*f*(3.f-2.f*f);
}
/* A shock ring of a bomb's blast, large on the screen. From the nose camera
 * above a blast its rings are hundreds of pixels across, and the ring's narrow
 * bright edge and its second ring, thin lines wherever a missile's ring is
 * seen from, are hard white bands there, where the original's rings are soft.
 * How much of the rule below applies: none while the ring's half-width is
 * under 8% of the screen's height, all of it from 28%. */
#define RING_EDGE_CLOSE .85f   /* what the ring loses there: this much of its edge and of its second ring, */
#define RING_BAND_CLOSE 1.6f   /* while its soft band carries it, at this much of its light */
static float ring_weight(float half_pixels,float screen_half_height){
    if(!(screen_half_height>0))return 0;
    const float f=(half_pixels/(2.f*screen_half_height)-.08f)/.2f;
    return f<=0?0:f>=1?1.f:f*f*(3.f-2.f*f);
}
/* ------------------------------------------------------------ lens flare --
 * The engine draws its lens flare, the row of translucent discs that crosses
 * the screen when a bright glow is in view (a missile's engine as it leaves
 * the rail, most often), as four small images stretched over screen
 * rectangles: lf1 to lf3, a faint disc with a brighter rim, at 64, 32 and 16
 * texels, and lf4, a bright dot. Magnified, their texels show. Here each is
 * drawn as a fan of rings in the same rectangle, tint and blend, with the
 * image's own colours at each radius (measured: the mean of the image around
 * each ring) and a soft edge just past the rectangle instead of a cut. The
 * engine still decides where, how large, how bright and for how long
 * (docs/WEAPON-EFFECTS.md#flare). */
typedef struct { float at;uint8_t rgb[3]; } flare_stop;
enum { FLARE_STOPS=8 };
static const flare_stop flare_stops[4][FLARE_STOPS]={
    {{0,{64,56,36}},{.56f,{64,56,36}},{.69f,{77,69,47}},{.78f,{107,98,67}},{.875f,{159,147,100}},{.94f,{129,117,81}},{1.f,{52,47,32}},{1.07f,{0,0,0}}},
    {{0,{68,60,40}},{.62f,{68,60,40}},{.72f,{90,80,54}},{.81f,{144,132,90}},{.875f,{183,168,116}},{.94f,{150,137,94}},{1.f,{60,54,37}},{1.07f,{0,0,0}}},
    {{0,{68,60,40}},{.375f,{69,61,41}},{.5f,{94,84,57}},{.625f,{145,132,91}},{.75f,{188,173,119}},{.875f,{146,133,92}},{1.f,{58,51,35}},{1.09f,{0,0,0}}},
    {{0,{252,248,224}},{.44f,{252,248,224}},{.5f,{252,247,218}},{.625f,{238,226,171}},{.75f,{191,175,122}},{.875f,{132,120,83}},{1.f,{60,52,36}},{1.09f,{0,0,0}}},
};
typedef struct { float x,y,rgb[3]; } flare_point;
/* Keep the part of a convex polygon on one side of an upright or level line. */
static unsigned flare_clip(const flare_point *in,unsigned n,flare_point *out,int axis,float limit,int above){
    unsigned used=0;
    for(unsigned k=0;k<n;k++){
        const flare_point *a=&in[k],*b=&in[(k+1)%n];
        const float da=(axis?a->y:a->x)-limit,db=(axis?b->y:b->x)-limit;
        const int in0=above?da>=0:da<=0,in1=above?db>=0:db<=0;
        if(in0)out[used++]=*a;
        if(in0!=in1){
            const float t=da/(da-db);flare_point *c=&out[used++];
            c->x=lerp(a->x,b->x,t);c->y=lerp(a->y,b->y,t);
            for(unsigned q=0;q<3;q++)c->rgb[q]=lerp(a->rgb[q],b->rgb[q],t);
        }
    }
    return used;
}
static int flare_draw(unsigned tag,const gp_render_material *material,const gp_render_vertex *v,size_t n,float visibility,const uint8_t fog[3]){
    if(!fx.enabled||!fx.game||tag<1||tag>4||n!=4||!material||material->blend!=GP_BLEND_ONE_ONE)return 0;
    /* The rectangle, and where the whole image would lie: the engine cuts a
     * sprite at the edge of the view and moves its texture corners with it. */
    float x0=v[0].x,x1=v[0].x,y0=v[0].y,y1=v[0].y,ua=v[0].u,ub=v[0].u,va=v[0].v,vb=v[0].v;
    for(unsigned i=1;i<4;i++){
        if(v[i].x<x0){x0=v[i].x;ua=v[i].u;}
        if(v[i].x>x1){x1=v[i].x;ub=v[i].u;}
        if(v[i].y<y0){y0=v[i].y;va=v[i].v;}
        if(v[i].y>y1){y1=v[i].y;vb=v[i].v;}
    }
    for(unsigned i=0;i<4;i++)if((v[i].x!=x0&&v[i].x!=x1)||(v[i].y!=y0&&v[i].y!=y1))return 0;
    if(!(x1>x0)||!(y1>y0)||fabsf(ub-ua)<1e-4f||fabsf(vb-va)<1e-4f)return 0;
    const float wide=(x1-x0)/(ub-ua),high=(y1-y0)/(vb-va);
    const float cx=x0+(.5f-ua)*wide,cy=y0+(.5f-va)*high,rx=fabsf(wide)*.5f,ry=fabsf(high)*.5f;
    if(!isfinite(cx)||!isfinite(cy)||!(rx>.25f)||!(ry>.25f)||rx>16384.f||ry>16384.f)return 0;
    /* Sides of the rectangle where the engine cut the image. */
    const float e=2e-3f;
    const int cut[4]={ua>e&&ua<1.f-e,ub>e&&ub<1.f-e,va>e&&va<1.f-e,vb>e&&vb<1.f-e};
    const int cutting=cut[0]|cut[1]|cut[2]|cut[3];
    const flare_stop *stops=flare_stops[tag-1];
    float rgb[FLARE_STOPS][3];
    for(unsigned k=0;k<FLARE_STOPS;k++)for(unsigned q=0;q<3;q++)
        rgb[k][q]=(float)(fx.gamma_level&&fx.gamma_level!=10?fx.curve[stops[k].rgb[q]]:stops[k].rgb[q])*(float)v[0].rgba[q]/255.f;
    unsigned sides=(unsigned)((rx>ry?rx:ry)*.9f);
    sides=sides<16?16:sides>64?64:sides&~1u;
    /* The unit circle at the rings' two phases (each ring is half a side ahead
     * of the one inside it), kept for each number of sides: a disc is redrawn
     * every frame, and working out its 3,600 sines and cosines afresh was
     * about half of what the lens flare cost (docs/WEAPON-EFFECTS.md#flare-cost). */
    static float circles[25][2][65][2];static uint8_t circled[25];
    _Static_assert(FLARE_STOPS*65<=MAX_VERTICES+MAX_INDICES&&(2*FLARE_STOPS-3)*64*3<=MAX_INDICES*2,"a whole lens flare disc fits the buffers");
    float (*const at)[65][2]=circles[(sides-16)/2];
    if(!circled[(sides-16)/2]){
        for(unsigned phase=0;phase<2;phase++)for(unsigned j=0;j<=sides;j++){
            const float a=6.2831853f*((float)j+.5f*(float)phase)/(float)sides;
            at[phase][j][0]=cosf(a);at[phase][j][1]=sinf(a);
        }
        circled[(sides-16)/2]=1;
    }
    unsigned nv=0,ni=0;
    if(!cutting){
        /* The whole disc: one vertex for each point of each ring, shared by
         * the triangles around it. The last point of a ring is kept apart
         * from the first, as the angles 0 and 2 pi are not the same number. */
        const unsigned row=sides+1;
        for(unsigned k=0;k<FLARE_STOPS;k++)for(unsigned j=0;j<row;j++){
            const float r=stops[k].at;
            gp_render_vertex *out=&fx.vertices[nv++];
            *out=(gp_render_vertex){cx+rx*r*at[k%2][j][0],cy+ry*r*at[k%2][j][1],v[0].depth,v[0].reciprocal_w,0,0,{0,0,0,v[0].rgba[3]}};
            for(unsigned q=0;q<3;q++){const float value=rgb[k][q];out->rgba[q]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
        }
        /* Two triangles to a side (one at the centre, where the inner ring is a point). */
        for(unsigned k=0;k+1<FLARE_STOPS;k++)for(unsigned j=0;j<sides;j++){
            const unsigned a=k*row+j,b=a+row;
            fx.indices[ni++]=a;fx.indices[ni++]=b;fx.indices[ni++]=b+1;
            if(k){fx.indices[ni++]=a;fx.indices[ni++]=b+1;fx.indices[ni++]=a+1;}
        }
    }else for(unsigned k=0;k+1<FLARE_STOPS;k++)for(unsigned j=0;j<sides;j++){
        /* A disc the engine cut at the edge of the view: each triangle is clipped to the rectangle. */
        float (*const in)[2]=at[k%2],(*const on)[2]=at[(k+1)%2];
        const float ri=stops[k].at,ro=stops[k+1].at;
        flare_point quad[4]={{cx+rx*ri*in[j][0],cy+ry*ri*in[j][1],{rgb[k][0],rgb[k][1],rgb[k][2]}},
                             {cx+rx*ro*on[j][0],cy+ry*ro*on[j][1],{rgb[k+1][0],rgb[k+1][1],rgb[k+1][2]}},
                             {cx+rx*ro*on[j+1][0],cy+ry*ro*on[j+1][1],{rgb[k+1][0],rgb[k+1][1],rgb[k+1][2]}},
                             {cx+rx*ri*in[j+1][0],cy+ry*ri*in[j+1][1],{rgb[k][0],rgb[k][1],rgb[k][2]}}};
        /* Two triangles (one at the centre, where the inner ring is a point). */
        for(unsigned half=0;half<(k?2u:1u);half++){
            flare_point poly[8],next[8];unsigned count=3;
            if(!half){poly[0]=quad[0];poly[1]=quad[1];poly[2]=quad[2];}
            else{poly[0]=quad[0];poly[1]=quad[2];poly[2]=quad[3];}
            if(cut[0]){count=flare_clip(poly,count,next,0,x0,1);memcpy(poly,next,sizeof poly);}
            if(cut[1]&&count>2){count=flare_clip(poly,count,next,0,x1,0);memcpy(poly,next,sizeof poly);}
            if(cut[2]&&count>2){count=flare_clip(poly,count,next,1,y0,1);memcpy(poly,next,sizeof poly);}
            if(cut[3]&&count>2){count=flare_clip(poly,count,next,1,y1,0);memcpy(poly,next,sizeof poly);}
            if(count<3)continue;
            if(nv+count>MAX_VERTICES+MAX_INDICES||ni+(count-2)*3>MAX_INDICES*2)break;
            for(unsigned c=0;c<count;c++){
                gp_render_vertex *out=&fx.vertices[nv+c];
                *out=(gp_render_vertex){poly[c].x,poly[c].y,v[0].depth,v[0].reciprocal_w,0,0,{0,0,0,v[0].rgba[3]}};
                for(unsigned q=0;q<3;q++){const float value=poly[c].rgb[q];out->rgba[q]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
            }
            for(unsigned c=1;c+1<count;c++){fx.indices[ni++]=nv;fx.indices[ni++]=nv+c;fx.indices[ni++]=nv+c+1;}
            nv+=count;
        }
    }
    if(!ni)return 1; /* wholly cut away */
    gp_render_material smooth=*material;
    smooth.cutout=0;smooth.flat_shading=0;
    if(!gp_render_draw_material(&smooth,0,fx.vertices,nv,fx.indices,ni,visibility,fog))return 0;
    fx.stats.flares++;fx.stats.triangles+=ni/3;
    return 1;
}

/* Draw an asset's layers at a placement. level[] scales each layer's light
 * against the bake and own[] gives a layer a progress of its own (negative:
 * the asset's); one layer may have a placement of its own. Returns 0 when the
 * renderer failed before anything of the asset was in the frame. */
static int draw_asset(int asset_id,const placement *p,float reach,float unit_px,float progress,int snap,unsigned skip,int from,int to,
                      const float *level,const float *own,int other_layer,const placement *other){
    const gp_fx_asset *asset=&gp_fx_assets[0][asset_id];
    const uint64_t before=fx.stats.triangles;
    for(unsigned i=0;i<asset->layers;i++){
        /* The detail for this layer: by its own radius in pixels, so a small
         * round part of a long mesh is still judged by its own size. Near the
         * camera plane the size is not meaningful and the finest is used. */
        int detail=0;
        if(fx.detail>=0)detail=fx.detail;
        else if(unit_px>0&&p->t[2]>reach+p->near_z){
            const float pixels=asset->layer[i].radius*unit_px;
            detail=pixels>=NEAR_PIXELS?0:pixels>=MIDDLE_PIXELS?1:2;
        }
        if(skip>>i&1)continue;
        const float scale=level&&i<LAYER_SLOTS?level[i]:1.f;
        if(!(scale>0))continue;
        const gp_fx_layer *layer=&gp_fx_assets[detail][asset_id].layer[i];
        fx.detail_layers[detail]++;
        if(!emit(asset,layer,(int)i==other_layer&&other?other:p,own&&i<LAYER_SLOTS&&own[i]>=0?own[i]:progress,snap,
                 layer->palette==from?to:layer->palette,scale)){
            fprintf(stderr,"[weapon-fx] %s: %s\n",asset->name,gp_render_error());
            /* Nothing of it is in the frame: the original draws instead. If
             * part is, do not draw the original over it. */
            return fx.stats.triangles>before;
        }
    }
    return 1;
}
/* The bolt mesh along its own Z, and its filament's radius, in mesh units
 * (scripts/weapon_fx_model.py: BOLT_KNOTS, BOLT_HALF and the core's profile). */
#define SPLIT_SIZE .2f   /* the split flash against the bolt's scale */
#define SPLIT_LEVEL .8f /* and its light against the impact flash's */
#define BOLT_TAIL -7360.f
#define BOLT_HEAD 8996.f
#define BOLT_FILAMENT 30.f
#define BOLT_NEAR 4.f     /* how many times the filament's limit before the added layers fade too */
/* The filament is a hard line 30 mesh units thick. Where the camera is so
 * near the bolt that the line would be more than 1/360 of the screen's
 * height in half-width (1.5 pixels at 1080), it is widened by the root of
 * the excess, up to three times, and dimmed by the excess, so it becomes a
 * broad faint band in the haze instead of a white bar across it
 * (docs/WEAPON-EFFECTS.md#filament). Nearer still, from BOLT_NEAR times that
 * (the bolt's discs are then 0.3 of the screen's height across), the other
 * layers the original does not have (sheath, aura, head) fade with the
 * distance too, down to a tenth: a bolt passing right by the camera is the
 * original's haze, not a white flare. Returns what is left of those layers
 * (the split flash of a Starburst's submunition fades with them). */
static float bolt_close(const placement *p,float across,float levels[LAYER_SLOTS],placement *thin,int *thin_layer){
    float kept=1.f;
    const float ez=p->eye[2]<BOLT_TAIL?BOLT_TAIL:p->eye[2]>BOLT_HEAD?BOLT_HEAD:p->eye[2];
    float nearest=p->t[2]+ez*p->a[8];
    if(nearest<p->near_z)nearest=p->near_z;
    const float pixels=BOLT_FILAMENT*p->focal_x*.5f*across/nearest,limit=p->origin_y/360.f;
    if(limit>0&&pixels>limit){
        const float over=pixels/limit,widen=over<9.f?sqrtf(over):3.f;
        *thin=*p;*thin_layer=1;
        for(unsigned q=0;q<6;q++)thin->a[q]*=widen;
        levels[1]*=over<10.f?1.f/over:.1f;
        if(over>BOLT_NEAR){
            kept=BOLT_NEAR/over<.1f?.1f:BOLT_NEAR/over;
            levels[2]*=kept;levels[3]*=kept;levels[4]*=kept;
        }
    }
    return kept;
}
/* ----------------------------------------------------------------- laser --
 * A bolt of the laser from one frame to the next (see the laser, above). The
 * engine uses a model again for the next bolt, which starts back at a gun:
 * a bolt seen behind or beside where this one flies, or after a gap, is
 * another bolt. lit: this call gave it its direction (its second sighting).
 * NULL when every record is in use: that bolt is drawn without an afterimage. */
static laser *laser_track(uint32_t model,const int32_t origin[3],uint32_t tick,int inside,int *lit){
    laser *found=NULL,*spare=NULL;
    *lit=0;
    for(unsigned i=0;i<LASERS;i++){
        laser *l=&fx.lasers[i];
        if(!l->used){if(!spare)spare=l;}
        else if(!l->gone&&l->model==model)found=l;
    }
    if(found){
        const uint32_t dt=tick-found->last_tick;
        if(tick<found->last_tick||dt>LASER_GAP_MS){found->gone=1;found=NULL;}
        else if(dt){
            float step[3],length2=0,along=0;
            for(unsigned k=0;k<3;k++){step[k]=(float)(origin[k]-found->origin[k]);length2+=step[k]*step[k];}
            const float length=sqrtf(length2);
            int same=length<=MISSILE_SPEED*(float)dt+LASER_SLACK;
            if(same&&found->moved){
                for(unsigned k=0;k<3;k++)along+=step[k]*found->axis[k];
                const float off2=length2-along*along,allowed=LASER_SLACK+.3f*along;
                same=along>0&&off2<=allowed*allowed;
            }
            if(!same){found->gone=1;found=NULL;}
            else{
                if(length>1.f){
                    if(!found->moved)*lit=1;
                    for(unsigned k=0;k<3;k++)found->axis[k]=step[k]/length;
                    found->speed=length/(float)dt;found->moved=1;
                    memcpy(found->origin,origin,sizeof found->origin);
                }
                found->last_tick=tick;
            }
        }
    }
    if(!found){
        if(!spare)return NULL;
        memset(spare,0,sizeof *spare);
        spare->used=1;spare->model=model;spare->born=spare->last_tick=tick;spare->seed=hash(model^(++fx.laser_serial*0x9e3779b9u));
        spare->inside=(uint8_t)inside;
        memcpy(spare->origin,origin,sizeof spare->origin);memcpy(spare->start,origin,sizeof spare->start);
        fx.laser_live++;found=spare;
    }
    return found;
}
/* The gun as a bolt leaves it: a flare where the bolt was first seen, for
 * LASER_MUZZLE_MS. The original shows nothing there. */
static void spawn_muzzle(const laser *l,uint32_t tick){
    particle *q=particle_new();if(!q)return;
    particle_at(q,l->start,NULL);
    q->kind=P_GLINT;q->palette=PALETTE_LASER;q->heat=.95f;q->size=LASER_MUZZLE;q->life=(uint16_t)LASER_MUZZLE_MS;q->born=tick;q->seed=l->seed;
}
/* A laser's hit, once for each spike: the scar, sparks off the surface in
 * the haze's colours and, from a hot scar, drips. A hit within reach of a
 * scar heats that scar and starts its cooling again; otherwise it leaves a
 * new one. first_size: the spike's first scale against 256. */
static void spawn_laser_hit(const int32_t origin[3],const float normal[3],float first_size,uint32_t seed,uint32_t tick){
    const float size=LASER_HIT_SIZE*first_size,helper[3]={fabsf(normal[1])<.9f?0.f:1.f,fabsf(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    particle *scar=NULL;
    for(unsigned i=0;i<PARTICLES&&!scar;i++){
        particle *q=&fx.particles[i];
        if(q->kind!=P_HOTSPOT||q->soft!=3)continue;
        const float d[3]={(float)(q->pos[0]-origin[0]),(float)(q->pos[1]-origin[1]),(float)(q->pos[2]-origin[2])};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<LASER_SCAR_REACH*LASER_SCAR_REACH*size*size)scar=q;
    }
    float heat=LASER_SCAR_HEAT;
    if(scar){
        heat=scar->heat+LASER_SCAR_STEP;if(heat>1)heat=1;
        scar->born=tick;memcpy(scar->normal,normal,sizeof scar->normal);
    }else if((scar=particle_new())){
        particle_at(scar,origin,NULL);memcpy(scar->normal,normal,sizeof scar->normal);
        scar->kind=P_HOTSPOT;scar->palette=PALETTE_LASER;scar->life=(uint16_t)LASER_SCAR_MS;scar->born=tick;scar->seed=seed;scar->soft=3;
        scar->light=size*LASER_SCAR_LIGHT_REACH;
    }
    if(scar){scar->heat=heat;scar->size=size*LASER_SCAR*(1.f+LASER_SCAR_GROW*(heat-LASER_SCAR_HEAT)/(1.f-LASER_SCAR_HEAT));}
    const float lift[3]={normal[0]*size*.03f,normal[1]*size*.03f,normal[2]*size*.03f};
    for(unsigned k=0;k<(unsigned)LASER_SPARKS;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*31u;
        const float tilt=.3f+1.05f*unit(r),turn=6.2831853f*unit(r+1),speed=size*LASER_SPARK_SPEED*(.004f+.007f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,lift);
        q->kind=P_SPARK;q->palette=PALETTE_LASER;q->heat=1.f;q->size=size*LASER_SPARK_SIZE;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=(uint16_t)(LASER_SPARK_MS*(1.f+unit(r+3)));q->born=tick;q->seed=r;q->soft=2;
    }
    if(heat<LASER_DRIP_HEAT)return;
    /* Drips off a hot scar: they leave the surface slowly, fall and go out. */
    for(unsigned k=0;k<(unsigned)LASER_DRIPS;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+500u+k*37u;
        const float turn=6.2831853f*unit(r+1),out=size*(.0005f+.0009f*unit(r+2)),aside=size*.0006f*unit(r+4);
        for(unsigned i=0;i<3;i++)q->vel[i]=normal[i]*out+(u[i]*cosf(turn)+v[i]*sinf(turn))*aside;
        particle_at(q,origin,lift);
        q->kind=P_EMBER;q->palette=PALETTE_LASER;q->heat=.9f;q->size=size*LASER_SPARK_SIZE*.55f;q->gravity=.016f;q->drag=2500.f;
        q->life=(uint16_t)(500+400*unit(r+3));q->born=tick;q->seed=r;q->soft=2;
    }
}

/* Cannon and laser world hits stand on the surface, at the point their marks
 * lie (docs/WEAPON-EFFECTS.md#marks-surface): the spike with its hot spot,
 * sparks and light, a laser's scar, pop and thrown bits, and both hits'
 * hazes. A hit's surface is known a frame after it (surface_marks.h): until
 * then its layers wait, the original's packets are held back and nothing is
 * drawn, and its aftermath starts when it is first drawn, born at the hit's
 * own moment. Gives where this layer stands (at), or 1 while it waits.
 * Bombs, hits whose surface is not found and Original are not moved. */
static int stand(const gp_weapon_fx_source *source,instance *it,const blast *haze,const int32_t origin[3],const float normal[3],uint32_t tick,int32_t at[3]){
    memcpy(at,origin,3*sizeof *at);
    const int taking=gp_surface_marks_taking(); /* marks off: no surface is found, and nothing waits */
    anchor *a=NULL;
    switch(source->kind){
    case GP_FX_SPIKE:
        if(!it->laser&&hit_seen(origin,GP_FX_LASER)){
            /* The spike of a laser's hit stands in the laser's red haze, which
             * the engine draws at the same place before it (see the laser):
             * it starts the laser's aftermath, not the cannon's. Should the
             * haze be seen only on a later frame, the spike is the laser's
             * from then; taken for a cannon's at first, it keeps that hit's
             * answer, and its haze takes it too. */
            it->laser=1;it->waits=1;it->hit_tick=tick;
            const anchor *before=anchor_by_serial(it->anchor);
            if(!taking)mark_hit(GP_MARK_LASER,0,origin,normal,it->seed);
            else if(before&&!before->laser){
                mark_hit(GP_MARK_LASER,0,origin,normal,it->seed);
                anchor *h=anchor_find(origin,ANCHOR_SAME,1,0);
                if(h&&h->state==ANCHOR_WAIT&&!h->asked&&!h->follow){h->asked=1;h->follow=before->serial;}
            }else{it->stood=0;it->anchor=anchor_hit(origin,normal,1,it->seed)->serial;}
        }else if(!it->laser&&it->fresh){
            /* One aftermath and one mark per place and moment (event_new). */
            const float first_size=(float)it->first_scale/256.f;
            if(event_new(source->kind,origin,1200.f*first_size,tick,120)){
                it->waits=1;it->hit_tick=tick;
                if(taking)it->anchor=anchor_hit(origin,normal,0,it->seed)->serial;
                else mark_hit(GP_MARK_BULLET,0,origin,normal,it->seed);
            }else if(taking){
                /* A second spike of one hit stands as the first does. */
                a=anchor_find(origin,ANCHOR_SAME,0,0);
                if(!a){
                    const anchor *first=anchor_find(origin,1200.f*first_size,0,0);
                    if(first){a=anchor_new(origin,0);a->asked=1;a->follow=first->serial;}
                }
                it->anchor=a?a->serial:0;
            }
        }
        break;
    case GP_FX_PARTICLE:
        /* The star-shaped bits a laser's hit throws: known by the haze they
         * start in, they fly from the hit made in this frame, else the nearest. */
        if(it->fresh&&hit_seen(origin,GP_FX_LASER)){
            it->laser=1;
            if(taking&&!(a=anchor_find(origin,LASER_COMPANY,1,1)))a=anchor_find(origin,LASER_COMPANY,1,0);
            it->anchor=a?a->serial:0;
        }
        break;
    case GP_FX_IMPACT_HAZE:
        /* A cannon hit's haze dome stands with its spike; a bomb's is not moved. */
        if(!taking||haze||!(a=anchor_find(origin,ANCHOR_SAME,0,0)))return 0;
        break;
    case GP_FX_LASER:
        /* A laser hit's haze, drawn before its spike, which asks for the surface. */
        if(!source->variant||!taking)return 0;
        if(!(a=anchor_find(origin,ANCHOR_SAME,1,0))){
            /* On a burn already laid it stands there at once, as its spike will. */
            double point[3];
            a=anchor_new(origin,1);
            if(gp_surface_marks_on_mark(GP_MARK_LASER,origin,normal,point)){a->asked=1;anchor_set(a,point," of the burn it falls on");}
        }
        break;
    default:return 0;
    }
    if(it){
        /* A spike or a thrown bit keeps its place once it is known. */
        if(!it->anchor||it->stood==STOOD_OFF)return 0;
        if(it->stood!=STOOD_ON){
            a=anchor_by_serial(it->anchor);
            const unsigned state=a?anchor_now(a):ANCHOR_OFF;
            if(state==ANCHOR_WAIT)return 1;
            it->stood=state==ANCHOR_ON?STOOD_ON:STOOD_OFF;
            if(it->stood==STOOD_OFF)return 0;
            memcpy(it->shift,a->shift,sizeof it->shift);
        }else if((a=anchor_by_serial(it->anchor)))a->used=fx.frame;
        for(unsigned k=0;k<3;k++)at[k]=origin[k]+(int32_t)lrintf(it->shift[k]);
        return 0;
    }
    const unsigned state=anchor_now(a);
    if(state==ANCHOR_WAIT)return 1;
    if(state==ANCHOR_ON)for(unsigned k=0;k<3;k++)at[k]=origin[k]+(int32_t)lrintf(a->shift[k]);
    return 0;
}
static int replace(uint32_t record,const gp_weapon_fx_source *source){
    uint32_t tick=0,transform=0,model=0;uint16_t scale=0;int32_t origin[3];int16_t basis[9];
    if(!word(0x509e90,&tick)||!word(record+0x18,&transform)||!transform||!word(record+0x1c,&model)||
       !read_bytes(transform,basis,sizeof basis)||!read_bytes(transform+0x16,origin,sizeof origin)||
       !read_bytes(transform+0x4a,&scale,2)||!scale)return 0;
    int asset_id,snap=0,from=-1,to=-1;float progress=0,spin[9]={1,0,0,0,1,0,0,0,1};
    instance *it=NULL;int trail=0,thrown=0;
    unsigned bomb=0;          /* a bomb's glow: FALL_BOMB* */
    const blast *haze=NULL;   /* the haze of a large explosion: its record */
    unsigned skip=0;  /* layers of the asset left out, one bit each */
    float size=1.f;   /* the asset's size against the shape it stands for */
    switch(source->kind){
    case GP_FX_BOMBLET:
        /* The engine draws its bomb. What this module adds is drawn when it has (gp_weapon_fx_shape_end). */
        fx.after.active=1;fx.after.depth=fx.depth;fx.after.model=model;fx.after.tick=tick;memcpy(fx.after.origin,origin,sizeof fx.after.origin);
        return 0;
    case GP_FX_TRACER:{
        asset_id=GP_FX_ASSET_TRACER;from=GP_FX_PALETTE_TRACER_ORANGE;to=GP_FX_PALETTE_TRACER_ORANGE+source->variant;
        progress=fmodf((float)(tick%4096)/380.f+unit(model),1.f);
        roll(unit(model+7)*6.2831853f,spin);
    }break;
    case GP_FX_MUZZLE:{
        const uint32_t shot=hash(tick*2654435761u^model);
        asset_id=GP_FX_ASSET_MUZZLE;snap=1;
        progress=(float)(shot%gp_fx_assets[0][asset_id].frames)/(float)gp_fx_assets[0][asset_id].frames;
        roll(unit(shot)*6.2831853f,spin);
    }break;
    case GP_FX_SPIKE:{
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_SPIKE;from=GP_FX_PALETTE_SPARK_PINK;to=source->variant?GP_FX_PALETTE_SPARK_PINK:GP_FX_PALETTE_SPARK_GOLD;
        progress=1.f-(float)scale/(float)it->first_scale;
        roll(unit(it->seed)*6.2831853f,spin);
    }break;
    case GP_FX_IMPACT_HAZE:
        asset_id=GP_FX_ASSET_IMPACT_HAZE;
        haze=blast_seen(model,origin,basis,scale,tick); /* a large one may be a bomb's (see the bombs) */
        break;
    case GP_FX_EXHAUST_HAZE:{
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_LAUNCH_PUFF;progress=1.f-(float)scale/(float)it->first_scale;
        rotation(it->seed,spin);
        /* The same haze, several times the size, is part of a Firestreak's
         * explosion: there it has no ignition of its own. */
        if(it->first_scale>EXPLOSION_HAZE_SCALE)skip=1u<<2;
    }break;
    case GP_FX_MISSILE_GLOW:{
        /* One mesh for every missile, in the colours of its own glow texture:
         * 0 the IR missile's, 1 the hypervelocity missile's, 2 the Firestreak's
         * and Starburst's, 3 the Rockets'. */
        static const uint8_t colours[]={GP_FX_PALETTE_GLOW,GP_FX_PALETTE_GLOW_GREEN,GP_FX_PALETTE_GLOW_BLUE,GP_FX_PALETTE_GLOW_PINK};
        if(source->variant>=sizeof colours)return 0;
        from=GP_FX_PALETTE_GLOW;to=colours[source->variant];
        if(fx.depth==1){
            /* Standing alone: the trail a missile leaves, shrinking where it was dropped. */
            it=track(model,source,tick,scale,0);trail=1;
            asset_id=GP_FX_ASSET_TRAIL_GLOW;progress=1.f-(float)scale/(float)it->first_scale;
            rotation(it->seed,spin);
        }else if(missile_glow(model)){
            bomb=bomb_kind(source->variant,scale);
            if(bomb){
                /* A bomb's light is round, not a jet: the round glow and its halo. Its throb is drawn after them. */
                const float phase=fmodf((float)(tick%8192)/1400.f+unit(model),1.f);
                asset_id=GP_FX_ASSET_MOTE;from=GP_FX_PALETTE_GLOW_VIOLET;skip=1u<<1;
                progress=phase<.5f?phase*2.f:2.f-phase*2.f;
                rotation(hash(model),spin);
            }else{
                asset_id=GP_FX_ASSET_MISSILE_FLAME;progress=fmodf((float)(tick%4096)/260.f+unit(model),1.f);
            }
        }else return 0; /* a craft's engine glow: not weapon fire */
    }break;
    case GP_FX_BOLT:{
        asset_id=GP_FX_ASSET_BOLT;from=GP_FX_PALETTE_GLOW_GREEN;to=source->variant?GP_FX_PALETTE_GLOW_BLUE:GP_FX_PALETTE_GLOW_GREEN;
        if(fx.depth==1){
            /* A length of the hypervelocity missile's wake. The engine launches
             * each at full size and shrinks it away as it flies. */
            it=track(model,source,tick,scale,0);
            progress=1.f-(float)scale/(float)it->first_scale;
            roll(unit(it->seed)*6.2831853f,spin);
        }else{
            /* Carried by a Starburst's submunition at one size: the shimmer
             * runs back and forth on the game clock. Tracked for the moment
             * it lights (the split flash). */
            it=track(model,source,tick,scale,0);
            const float phase=fmodf((float)(tick%4096)/600.f+unit(model),1.f);
            progress=.25f+.6f*(phase<.5f?phase*2.f:2.f-phase*2.f);
            roll(unit(model)*6.2831853f,spin);
        }
    }break;
    case GP_FX_GLOW:{
        /* Standing alone: the glows a Firestreak drops along its path
         * (white-violet, large) and the bits its explosion throws (both
         * colours, small). As a part of something else it is not weapon fire. */
        if(fx.depth!=1)return 0;
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_MOTE;skip=1u<<1;
        from=GP_FX_PALETTE_GLOW_VIOLET;to=source->variant?GP_FX_PALETTE_GLOW_AMBER:GP_FX_PALETTE_GLOW_VIOLET;
        progress=1.f-(float)scale/(float)it->first_scale;
        rotation(it->seed,spin);
        if(!source->variant&&it->first_scale>=TRAIL_GLOW_SCALE)trail=1;else{thrown=1;skip|=1u<<2;} /* no halo on a thrown bit */
    }break;
    case GP_FX_PARTICLE:{
        /* The star-shaped bits of the same explosion. Upright, as the sprite is. */
        if(fx.depth!=1)return 0;
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_MOTE;skip=1u<<0|1u<<2;to=GP_FX_PALETTE_MOTE;
        progress=1.f-(float)scale/(float)it->first_scale;
        thrown=1;
    }break;
    case GP_FX_BURST_HAZE:{
        /* A Starburst submunition's hit: the impact dome in the haze's own blue-grey. */
        asset_id=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=GP_FX_PALETTE_HAZE_BLUE;size=BURST_HAZE_SIZE;
        /* A bomblet's burst is the same haze. It is followed, for what it starts (see the bombs). */
        const instance *old=tracked(model,GP_FX_BURST_HAZE,tick);
        if((old&&old->bomb&&scale<=old->last_scale+1)||bomb_near(origin,tick,FALL_BOMBLET,BOMBLET_REACH)){
            it=track(model,source,tick,scale,0);it->bomb|=FALL_BOMBLET;
        }else{
            /* A Starburst submunition's dome: on a wall or street, with its
             * explosion, it leaves a missile's scorch (strike_dome). */
            const float n[3]={(float)basis[6]/16384.f,(float)basis[7]/16384.f,(float)basis[8]/16384.f};
            strike_dome(model,origin,n,tick);
        }
    }break;
    case GP_FX_FLASH:{
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_FLASH;progress=1.f-(float)scale/(float)it->first_scale;
        rotation(it->seed,spin);
    }break;
    case GP_FX_FIREBALL:{
        it=track(model,source,tick,scale,32);
        asset_id=source->variant==4||source->variant==6?GP_FX_ASSET_FIRECLOUD:GP_FX_ASSET_FIREBALL;
        float part=(float)(tick-it->frame_tick)/it->frame_ms;if(part>1)part=1;
        progress=((float)source->frame+part)/(float)source->frames;
        rotation(it->seed+source->variant*977u,spin);
    }break;
    case GP_FX_SHOCK:{
        it=track(model,source,tick,scale,110);
        asset_id=GP_FX_ASSET_SHOCK;
        float part=(float)(tick-it->frame_tick)/it->frame_ms;if(part>1)part=1;
        progress=((float)source->frame+part)/(float)source->frames;
    }break;
    case GP_FX_LASER:{
        if(source->variant){
            /* The red haze where a laser strikes: the impact dome, the size of
             * the haze's quad, in the haze's own colours. */
            asset_id=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=PALETTE_LASER;size=BURST_HAZE_SIZE;
        }else{
            /* The laser's bolt: the bolt mesh in the engine glow's colours,
             * which its discs' texture is. It flies at one size; its shimmer
             * runs out and back on the game clock. */
            asset_id=GP_FX_ASSET_BOLT;from=GP_FX_PALETTE_GLOW_GREEN;to=GP_FX_PALETTE_GLOW;
            const float phase=fmodf((float)(tick%3600)/LASER_SHIMMER_MS+unit(model),1.f);
            progress=LASER_COOL*(phase<.5f?phase*2.f:2.f-phase*2.f);
            roll(unit(model)*6.2831853f,spin);
        }
    }break;
    default:return 0;
    }
    if(progress<0)progress=0;
    if(progress>1)progress=1;
    const gp_fx_asset *asset=&gp_fx_assets[0][asset_id];
    /* local = spin . basis: mesh axes in world coordinates. */
    float local[9];
    for(unsigned k=0;k<3;k++)for(unsigned j=0;j<3;j++){
        float sum=0;
        for(unsigned m=0;m<3;m++)sum+=spin[k*3+m]*(basis[m*3+j]/16384.f);
        local[k*3+j]=sum;
    }
    /* Cannon and laser world hits stand on the surface (stand()). */
    int32_t at[3];
    if(stand(source,it,haze,origin,&local[6],tick,at)){
        /* Waiting for its surface: the original's packets are held back and
         * nothing is drawn. What tells the hit's other layers apart is noted. */
        if(source->kind==GP_FX_LASER)hit_note(origin,LASER_COMPANY/.8f,GP_FX_LASER);
        if(it)it->fresh=0;
        return 1;
    }
    placement p;
    if(!camera(&p,at,local,scale/256.f*size))return 0;
    float level=1.f;
    if(source->kind==GP_FX_SHOCK){
        /* The original ring is flat: from its own plane it is a thin, faint
         * line. The mesh has depth and three layers, which would pile up there
         * into a bright bar, so below SHOCK_GRAZE of facing it is flattened and
         * dimmed towards that line. Seen from above or below it is unchanged. */
        const float away=sqrtf(p.eye[0]*p.eye[0]+p.eye[1]*p.eye[1]+p.eye[2]*p.eye[2]);
        float facing=away>1e-3f?fabsf(p.eye[2])/away/SHOCK_GRAZE:1.f;
        if(facing<1.f){
            const float flat=SHOCK_EDGE_DEPTH+(1.f-SHOCK_EDGE_DEPTH)*facing;
            for(unsigned q=6;q<9;q++)p.a[q]*=flat;
            level=SHOCK_EDGE_LEVEL+(1.f-SHOCK_EDGE_LEVEL)*facing;
        }
    }
    fx.stats.effects++;fx.stats.kinds[source->kind]++;
    /* Pixels per mesh unit across the screen at the effect's centre. The
     * engine's camera matrix carries the field of view, so its columns are
     * not unit length. Zero when the centre is not in front of the near plane. */
    const float across=sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]);
    const float unit_px=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*across:0;
    /* Each layer's light against the bake, and a progress of its own where it has one. */
    float levels[LAYER_SLOTS],own[LAYER_SLOTS];
    for(unsigned i=0;i<LAYER_SLOTS;i++){levels[i]=level;own[i]=-1.f;}
    placement thin;int thin_layer=-1; /* the bolt's filament seen from close by */
    /* A ripple along the surface (a bomblet's burst, a 500 kg bomb's blast): its age (0 to 1),
     * its radius as it starts and as it ends, its light and its colour. */
    float ripple=-1.f,ripple_from=0,ripple_to=0,ripple_level=0;int ripple_palette=GP_FX_PALETTE_HAZE_BLUE;
    float throb=0,throb_level=0;      /* a bomb's light: how far it is from one beat to the next, and the throb's light */
    float split=0;                    /* a Starburst's submunition lighting its bolt: 1 down to 0 */
    float split_level=1.f;            /* and what is left of that flash right at the camera */
    float laser_pop=0;                /* a laser hit's spike: its pop of light, drawn in the laser's colours */
    /* What this effect starts or feeds beyond its own mesh: the aftermath,
     * the missile ribbon, the flight and, at medium, a light on the world.
     * Sizes are in world units: mesh units times the engine's scale. */
    {
        const int fresh=it&&it->fresh;
        if(it)it->fresh=0;
        const float unit_size=(float)scale/256.f,first_size=it?(float)it->first_scale/256.f:unit_size;
        const float fade=1.f-progress;
        /* How large a camera-facing sprite of this effect's first size is on the screen. */
        const float sprite_px=unit_px>0?unit_px*SPRITE_HALF*first_size/unit_size:1e9f;
        switch(source->kind){
        /* Lights (medium). The engine lights the surroundings of a rocket or
         * missile launch itself, in every level including original, so the
         * launch puff adds none of its own and a missile's comes up only
         * after that (see flight()). */
        case GP_FX_TRACER:light_add(&p,9308.f,3600.f*unit_size,(unsigned)to,.62f,.3f);break;
        case GP_FX_MUZZLE:light_add(&p,150.f,4200.f*unit_size,GP_FX_PALETTE_MUZZLE,.62f,.9f);break;
        case GP_FX_SPIKE:
            /* A hit's aftermath starts where its spike stands, the first time
             * it is drawn there, born at the hit's own moment (stand()). */
            if(it->waits){
                it->waits=0;
                if(it->laser)spawn_laser_hit(at,&local[6],first_size,it->seed,it->hit_tick);
                else spawn_impact(at,&local[6],3600.f*first_size,(unsigned)to,it->seed,it->hit_tick);
            }
            /* The spike of a laser's hit (stand()): its pop is drawn in the
             * laser's colours and shared among the hits of a stream, and its
             * light is the haze's red. */
            if(it->laser){
                const float share=powf(crowd(origin,LASER_CROWD,HIT_LASER_POP,1),LASER_POP_SHARE);
                const float near_by=crowd_weight(unit_px>0?unit_px*LASER_POP_RADIUS*first_size/unit_size:1e9f,p.origin_y);
                laser_pop=level*LASER_POP*share*(1.f-LASER_POP_CLOSE*near_by);
                skip|=1u<<4;
                for(unsigned i=0;i<4;i++)levels[i]*=LASER_SPIKE;
                light_add(&p,1400.f,LASER_HIT_REACH*first_size,PALETTE_LASER,.8f,LASER_HIT_LIGHT*fade*share);
                break;
            }
            /* Off the surface, so the wall around the hit faces the light. */
            light_add(&p,1400.f,6500.f*first_size,(unsigned)to,.85f,.9f*fade);
            break;
        case GP_FX_IMPACT_HAZE:
            if(haze&&haze->kind==FALL_BOMB500){
                const bomb_spec *b=&bombs[0];const uint32_t age=tick-haze->born;
                if(age<b->ripple_ms){
                    ripple=(float)age/(float)b->ripple_ms;ripple_from=b->reach*BLAST_RIPPLE_FROM;ripple_to=b->reach*BLAST_RIPPLE_TO;
                    ripple_level=BLAST_RIPPLE_LEVEL;ripple_palette=GP_FX_PALETTE_HAZE;
                }
            }
            break;
        case GP_FX_EXHAUST_HAZE:
            /* An engine lighting (not the haze of an explosion): the missile
             * that flies from here throws a back-blast (see flight()). */
            if(fresh&&it->first_scale<=EXPLOSION_HAZE_SCALE){
                puff *f=&fx.puffs[fx.puff_next++%PUFFS];
                memcpy(f->origin,origin,sizeof f->origin);f->tick=tick?tick:1;f->size=SPRITE_HALF*first_size;
            }
            if(it->first_scale<=EXPLOSION_HAZE_SCALE){
                /* Right at the camera it is the original's thin cloud (puff_weight). */
                const float near_by=puff_weight(sprite_px,p.origin_y);
                if(near_by>0){levels[0]*=1.f-PUFF_CLOUD_CLOSE*near_by;levels[1]*=1.f-PUFF_HEART_CLOSE*near_by;levels[2]*=1.f-near_by;}
            }
            break;
        case GP_FX_MISSILE_GLOW:
            if(trail){
                if(fx.bead_count<BEADS)fx.beads[fx.bead_count++]=(bead){{origin[0],origin[1],origin[2]},SPRITE_HALF*unit_size,fade,it->serial,(uint8_t)to,source->variant};
            }else if(bomb){
                /* A bomb: followed as it falls, and its light beats (see the bombs). */
                missile *m=missile_track(model,origin,tick,SPRITE_HALF*unit_size*BOMB_THREAD,(unsigned)to);
                m->fall=(uint8_t)bomb;
                fall(m,&p,tick);
                /* Large on the screen (right under the craft, in the nose view)
                 * it is the original's glow: nearly all of the halo taken away,
                 * a little of the glow, and no throb. */
                const float near_by=crowd_weight(sprite_px,p.origin_y);
                throb=bomb_beat(m,tick);
                const float beat=powf(1.f-throb,2.5f);
                levels[0]*=(BOMB_GLOW_LOW+(BOMB_GLOW_HIGH-BOMB_GLOW_LOW)*beat)*(1.f-BOMB_GLOW_CLOSE*near_by);
                levels[2]*=(BOMB_HALO_LOW+(BOMB_HALO_HIGH-BOMB_HALO_LOW)*beat)*(1.f-(bomb==FALL_BOMB500?BOMB500_CLOSE:BOMB_CLOSE)*near_by);
                throb_level=BOMB_THROB_LEVEL*(1.f-throb)*(1.f-throb)*(1.f-near_by);
            }else{
                if(fx.flame_count<FLAMES)fx.flames[fx.flame_count++]=(bead){{origin[0],origin[1],origin[2]},SPRITE_HALF*unit_size,1.f,0,(uint8_t)to,source->variant};
                flight(missile_track(model,origin,tick,SPRITE_HALF*unit_size,(unsigned)to),&p,source->variant,scale,tick);
                /* The halo, the nozzle and the corona flicker, unevenly, on the game clock. */
                const float t=(float)(tick%8192),phase=unit(model)*6.2831853f;
                const float flicker=1.f+.11f*sinf(t*.031f+phase)+.08f*sinf(t*.071f+2.f*phase)+.05f*sinf(t*.113f);
                for(unsigned i=2;i<LAYER_SLOTS;i++)levels[i]*=flicker;
            }
            break;
        case GP_FX_GLOW:case GP_FX_PARTICLE:
            if(trail){
                /* A Firestreak's trail: joined to the blue flame of its missile (glow variant 2). */
                if(fx.bead_count<BEADS)fx.beads[fx.bead_count++]=(bead){{origin[0],origin[1],origin[2]},SPRITE_HALF*unit_size,fade,it->serial,(uint8_t)to,2};
            }else if(thrown){
                drift(it,origin,tick);
                /* The star-shaped bits a laser's hit throws: known by the haze
                 * they start in, and flying from where the hit stands
                 * (stand()). Large on the screen the star is a flat hard
                 * shape: it loses LASER_BIT_CLOSE there, and its tail fades
                 * and stays thin (aftermath). */
                if(it->laser)levels[1]*=1.f-LASER_BIT_CLOSE*crowd_weight(sprite_px,p.origin_y);
                if(fx.mote_count<MOTES)fx.motes[fx.mote_count++]=(mote){{at[0],at[1],at[2]},{it->vel[0],it->vel[1],it->vel[2]},SPRITE_HALF*unit_size,fade,(uint8_t)to,it->laser};
            }
            break;
        case GP_FX_BOLT:{
            /* No light of its own: the engine tints the surroundings of a
             * hypervelocity missile green itself, and the missile's travelling
             * light is its flame's. */
            if(fx.depth!=1){
                own[4]=.08f; /* carried: the head stays hot */
                if(source->variant==1)hit_note(origin,BOLT_REACH/.8f,GP_FX_BOLT); /* the blue bolt: its burst is known by it (see crowd()) */
                const uint32_t burning=tick-it->frame_tick;
                if(burning<SPLIT_MS){
                    split=1.f-(float)burning/(float)SPLIT_MS;
                    if(fresh)spawn_burst(origin,SPRITE_HALF*unit_size*.3f,it->seed,tick,6);
                }
            }
            /* Seen from close by, its filament widens and dims and its added layers fade (bolt_close). */
            split_level=bolt_close(&p,across,levels,&thin,&thin_layer);
        }break;
        case GP_FX_FLASH:{
            if(fresh&&event_new(source->kind,origin,SPRITE_HALF*.5f*first_size,tick,300))
                spawn_burst(origin,SPRITE_HALF*first_size,it->seed,tick,14);
            light_add(&p,0,SPRITE_HALF*2.f*first_size,GP_FX_PALETTE_FLASH,.78f,1.6f*powf(fade,1.5f));
            /* Standing among other flashes, or a Starburst's, and large on the
             * screen: a share of its light, and less again of the layers
             * beyond the original's. */
            if(!it->burst)it->burst=(uint8_t)(hit_seen(origin,GP_FX_BOLT)||hit_seen(origin,GP_FX_BURST_HAZE));
            const float share=crowd(origin,SPRITE_HALF*first_size,GP_FX_FLASH,1),weight=crowd_weight(sprite_px,p.origin_y);
            const float keep=it->burst?BURST_CLOSE*share:share;
            if(keep<1.f&&weight>0){
                const float fitted=1.f-weight*(1.f-keep),extra=1.f-weight*(1.f-keep*share);
                levels[0]*=fitted;levels[1]*=fitted;levels[2]*=extra;levels[3]*=extra;
            }
        }break;
        case GP_FX_BURST_HAZE:{
            if(it&&it->bomb){
                /* A bomblet's burst: BOMBLET_DOME of the dome, shared with the bursts it stands among, at any size. */
                const float whole=asset->radius*first_size*size,share=crowd(origin,whole,GP_FX_BURST_HAZE,1);
                const float weight=bomblet_weight(unit_px>0?unit_px*asset->radius*first_size/unit_size:1e9f,p.origin_y);
                const float keep=BOMBLET_DOME+(BOMBLET_DOME_CLOSE-BOMBLET_DOME)*weight;
                for(unsigned i=0;i<LAYER_SLOTS;i++)levels[i]*=keep*sqrtf(share);
                if(fresh){
                    spawn_bomblet(origin,&local[6],whole,it->seed,tick);
                    if(event_new(EVENT_RIPPLE,origin,whole*.6f,tick,RIPPLE_MS)){it->bomb|=BOMB_RIPPLE;spawn_bomblet_glow(origin,&local[6],whole,it->seed,tick);}
                }
                const uint32_t age=tick-it->frame_tick;
                if((it->bomb&BOMB_RIPPLE)&&age<RIPPLE_MS){
                    ripple=(float)age/(float)RIPPLE_MS;ripple_from=whole*RIPPLE_FROM;ripple_to=whole*RIPPLE_TO;ripple_level=RIPPLE_LEVEL;
                }
                break;
            }
            /* A Starburst's burst dome, large on the screen: BURST_CLOSE of
             * its light, shared with the others of its salvo. */
            const float share=crowd(origin,asset->radius*unit_size*size,GP_FX_BURST_HAZE,1),weight=crowd_weight(unit_px>0?unit_px*asset->radius:1e9f,p.origin_y);
            if(weight>0)for(unsigned i=0;i<LAYER_SLOTS;i++)levels[i]*=1.f-weight*(1.f-BURST_CLOSE*share);
        }break;
        case GP_FX_FIREBALL:{
            const float grown=unit_size<first_size*2.f?unit_size:first_size*2.f;
            /* A bomblet's, or one of a bomb's blast, which has an aftermath of
             * its own. The blast is known 40 ms after its haze appears, so its
             * first fireballs learn it a few frames into their lives. */
            if(fresh&&bomb_near(origin,tick,FALL_BOMBLET,BOMBLET_REACH))it->bomb=FALL_BOMBLET;
            if(it->bomb!=FALL_BOMBLET){
                const blast *b=blast_near(origin,tick,BLAST_PART_MS);
                if(b){it->bomb=b->kind;blast_fire(it,b,origin,tick);}
            }
            if(fresh&&!it->bomb&&event_new(source->kind,origin,SPRITE_HALF*first_size,tick,400)){
                spawn_explosion(origin,SPRITE_HALF*first_size*1.25f,it->seed,tick);
                strike_explosion(origin,SPRITE_HALF*first_size*1.25f,it->seed,tick); /* a missile's dome may be near */
            }
            /* A bomblet's fireball: the parts beyond the original's frames keep BOMBLET_EXTRA,
             * shared with the fireballs it stands among, at any size, and so does its light. */
            const float among=it->bomb?crowd(origin,SPRITE_HALF*first_size,GP_FX_FIREBALL,1):1.f;
            light_add(&p,0,SPRITE_HALF*3.f*grown,GP_FX_PALETTE_FIRE,.78f-.4f*progress,(it->bomb?BOMBLET_LIGHT*among:1.f)*1.5f*powf(fade,1.3f));
            if(it->bomb==FALL_BOMBLET){
                const float near_by=bomblet_weight(sprite_px*2.5f,p.origin_y);
                for(unsigned i=3;i<LAYER_SLOTS;i++)levels[i]*=(BOMBLET_EXTRA+(BOMBLET_EXTRA_CLOSE-BOMBLET_EXTRA)*near_by)*sqrtf(among);
                levels[2]*=BOMBLET_FRINGE;
            }else if(it->bomb){
                /* One of a bomb's blast, large on the screen: the parts beyond
                 * the original's frames keep BLAST_EXTRA_CLOSE, shared among
                 * the fireballs it stands with. */
                const float near_by=bomblet_weight(sprite_px*2.5f,p.origin_y);
                if(near_by>0)for(unsigned i=3;i<LAYER_SLOTS;i++)levels[i]*=1.f-near_by*(1.f-BLAST_EXTRA_CLOSE*sqrtf(among));
            }
            /* Among several flashes: its blast, star and pops or tongues keep a share. */
            const float share=crowd(origin,SPRITE_HALF*first_size,GP_FX_FLASH,0),weight=crowd_weight(sprite_px,p.origin_y);
            if(share<1.f&&weight>0)for(unsigned i=3;i<LAYER_SLOTS;i++)levels[i]*=1.f-weight*(1.f-share);
        }break;
        case GP_FX_LASER:{
            if(source->variant){
                /* The haze of a hit: the spike and the bits drawn at its place are a laser's. */
                hit_note(origin,LASER_COMPANY/.8f,GP_FX_LASER);
                levels[0]*=LASER_HAZE;
                break;
            }
            /* A bolt: followed for its afterimage (laser_threads) and for the
             * flare at its gun, which stands only where the bolt was first
             * seen well inside the view: a bolt that flies into view was
             * fired elsewhere. Its head stays hot; its filament, sheath, aura
             * and head flicker a little; close to the camera it follows the
             * bolt's rules (bolt_close). At medium a red light travels with it. */
            int lit=0;
            const int inside=p.t[2]>p.near_z&&fabsf(p.focal_x*.5f*p.t[0]/p.t[2])<p.origin_x*LASER_FLARE_FRAME&&
                fabsf(p.focal_y*.5f*p.t[1]/p.t[2])<p.origin_y*LASER_FLARE_FRAME;
            const laser *l=laser_track(model,origin,tick,inside,&lit);
            if(l&&lit&&l->inside)spawn_muzzle(l,tick);
            const float t=(float)(tick%8192),turn=unit(model)*6.2831853f;
            const float flicker=1.f+.1f*sinf(t*.053f+turn)+.06f*sinf(t*.127f+2.f*turn);
            own[4]=.08f;
            levels[0]*=LASER_DISCS;levels[1]*=LASER_CORE*flicker;levels[2]*=LASER_SHEATH;levels[3]*=LASER_AURA*flicker;levels[4]*=LASER_HEAD*flicker;
            (void)bolt_close(&p,across,levels,&thin,&thin_layer);
            light_add(&p,0,LASER_LIGHT_REACH,GP_FX_PALETTE_GLOW,.72f,LASER_LIGHT_LEVEL*flicker);
        }break;
        case GP_FX_SHOCK:{
            /* A ring of a bomb's blast, large on the screen: soft, as the original's is (ring_weight). */
            if(!it->bomb){const blast *b=blast_near(origin,tick,BLAST_RING_MS);if(b)it->bomb=b->kind;}
            const float wide=it->bomb?ring_weight(unit_px*RIPPLE_RADIUS,p.origin_y):0;
            if(wide>0){
                levels[0]*=1.f+(RING_BAND_CLOSE-1.f)*wide;
                levels[1]*=1.f-RING_EDGE_CLOSE*wide;levels[2]*=1.f-RING_EDGE_CLOSE*wide;
            }
        }break;
        default:break;
        }
    }
    if(fx.trace>2&&unit_px>0){
        memset(&seen,0,sizeof seen);seen.open=1;seen.kind=source->kind;seen.scale=scale;
        seen.centre[0]=p.origin_x+p.focal_x*p.t[0]/p.t[2]*.5f;seen.centre[1]=p.origin_y-p.focal_y*p.t[1]/p.t[2]*.5f;
        seen.unit_px=unit_px;
    }
    /* Whole effect behind the camera, beyond the far plane or off the screen. */
    const float reach=asset->radius*scale/256.f*size;
    if(p.t[2]+reach<p.near_z||p.t[2]-reach>p.far_z)return 1;
    if(p.t[2]>reach){
        const float z=p.t[2]-reach;
        if(fabsf(p.t[0])-reach>z*2.f*(p.origin_x+1)/p.focal_x*1.5f||fabsf(p.t[1])-reach>z*2.f*(p.origin_y+1)/p.focal_y*1.5f)return 1;
    }
    fx.wide_shell=bomb!=0;
    const int drawn=draw_asset(asset_id,&p,reach*(bomb?SHELL_CLEAR/SHELL_INSIDE:1.f),unit_px,progress,snap,skip,from,to,levels,own,thin_layer,&thin);
    fx.wide_shell=0;
    if(!drawn)return 0;
    if(laser_pop>.01f){
        /* A laser hit's pop of light: the spike's own layer, in the haze's colours. */
        const float lit[LAYER_SLOTS]={0,0,0,0,laser_pop};
        draw_asset(GP_FX_ASSET_SPIKE,&p,reach,unit_px,progress,snap,0xfu,GP_FX_PALETTE_SPARK_PINK,PALETTE_LASER,lit,NULL,-1,NULL);
    }
    if(ripple>=0){
        /* A bomblet's burst sends one ripple out along the surface: the shock
         * ring's own mesh in the haze's blue-grey, from RIPPLE_FROM to
         * RIPPLE_TO of the burst's radius in RIPPLE_MS, fading as it goes and
         * flattened from near its own plane as the shock ring is. A 500 kg
         * bomb's blast sends one the same way, in its own haze's colour. */
        const float eased=1.f-(1.f-ripple)*(1.f-ripple),radius=ripple_from+(ripple_to-ripple_from)*eased;
        placement q;const gp_fx_asset *ring=&gp_fx_assets[0][GP_FX_ASSET_SHOCK];
        if(camera(&q,origin,local,radius/RIPPLE_RADIUS)&&q.t[2]+radius*1.3f>=q.near_z){
            const float away=sqrtf(q.eye[0]*q.eye[0]+q.eye[1]*q.eye[1]+q.eye[2]*q.eye[2]);
            const float facing=away>1e-3f?fabsf(q.eye[2])/away/SHOCK_GRAZE:1.f;
            float lit=ripple_level;
            if(facing<1.f){
                const float flat=SHOCK_EDGE_DEPTH+(1.f-SHOCK_EDGE_DEPTH)*facing;
                for(unsigned k=6;k<9;k++)q.a[k]*=flat;
                lit*=SHOCK_EDGE_LEVEL+(1.f-SHOCK_EDGE_LEVEL)*facing;
            }
            const float px=q.t[2]>q.near_z?q.focal_x*.5f/q.t[2]*sqrtf(q.a[0]*q.a[0]+q.a[3]*q.a[3]+q.a[6]*q.a[6]):0;
            /* Large on the screen its edge would be a hard bright line: there the soft band carries it. */
            const float wide=crowd_weight(px*RIPPLE_RADIUS,q.origin_y);
            const float each[LAYER_SLOTS]={lit*RIPPLE_BAND,lit*(1.f-RIPPLE_EDGE_CLOSE*wide)};
            draw_asset(GP_FX_ASSET_SHOCK,&q,ring->radius*radius/RIPPLE_RADIUS,px,ripple,0,1u<<2,GP_FX_PALETTE_SHOCK,ripple_palette,each,NULL,-1,NULL);
        }
    }
    if(throb_level>.01f){
        /* A bomb's light throbs: on each beat a second halo leaves it, grows and fades, in the glow's own colour. */
        placement q;const float wide=(float)scale/256.f*(1.f+(BOMB_THROB_REACH-1.f)*throb);
        const gp_fx_asset *halo=&gp_fx_assets[0][GP_FX_ASSET_MOTE];
        if(camera(&q,origin,local,wide)&&q.t[2]+halo->radius*wide>=q.near_z){
            const float px=q.t[2]>q.near_z?q.focal_x*.5f/q.t[2]*sqrtf(q.a[0]*q.a[0]+q.a[3]*q.a[3]+q.a[6]*q.a[6]):0;
            const float lit[LAYER_SLOTS]={0,0,throb_level};
            draw_asset(GP_FX_ASSET_MOTE,&q,halo->radius*wide,px,0,0,1u<<0|1u<<1,GP_FX_PALETTE_GLOW_VIOLET,to,lit,NULL,-1,NULL);
        }
    }
    if(split>0){
        /* A Starburst's submunition lights its bolt: a small flash there, the
         * impact flash's round heart and rays in the bolt's own blue,
         * shrinking to nothing in SPLIT_MS (docs/WEAPON-EFFECTS.md#split). */
        float turn[9],turned[9];rotation(it->seed,turn);
        for(unsigned k=0;k<3;k++)for(unsigned j=0;j<3;j++){
            float sum=0;
            for(unsigned m=0;m<3;m++)sum+=turn[k*3+m]*(basis[m*3+j]/16384.f);
            turned[k*3+j]=sum;
        }
        placement q;const float flash_size=(float)scale/256.f*SPLIT_SIZE*split;
        const gp_fx_asset *flash=&gp_fx_assets[0][GP_FX_ASSET_FLASH];
        if(camera(&q,origin,turned,flash_size)&&q.t[2]+flash->radius*flash_size>=q.near_z){
            const float px=q.t[2]>q.near_z?q.focal_x*.5f/q.t[2]*sqrtf(q.a[0]*q.a[0]+q.a[3]*q.a[3]+q.a[6]*q.a[6]):0;
            const float lit[LAYER_SLOTS]={SPLIT_LEVEL*split_level,SPLIT_LEVEL*split_level};
            draw_asset(GP_FX_ASSET_FLASH,&q,flash->radius*flash_size,px,1.f-split,0,1u<<2|1u<<3,GP_FX_PALETTE_FLASH,to,lit,NULL,-1,NULL);
        }
    }
    return 1;
}

void gp_weapon_fx_shape_begin(uint32_t record){
    fx.depth++;
    if(!record||!fx.world_open||fx.suppressing||(!fx.enabled&&fx.trace<2))return;
    const gp_weapon_fx_source *source=identify(record);
    if(!source){if(fx.trace>3)trace_unknown(record);return;}
    if(!fx.effect_depth)fx.effect_depth=fx.depth; /* for gp_weapon_fx_in_effect */
    if(fx.trace>1)trace_source(record,source);
    if(!fx.enabled)return;
    struct timespec t0={0},t1={0};
    if(fx.trace)clock_gettime(CLOCK_MONOTONIC,&t0);
    const int replaced=replace(record,source);
    if(fx.trace){
        clock_gettime(CLOCK_MONOTONIC,&t1);
        fx.traced_ns+=(uint64_t)((int64_t)(t1.tv_sec-t0.tv_sec)*1000000000+(t1.tv_nsec-t0.tv_nsec));
    }
    if(!replaced)return;
    /* The replacement is in the frame: hold the original shape's packets back. */
    gp_render_suppress_draws(1);fx.suppressing=1;fx.suppress_depth=fx.depth;
}
void gp_weapon_fx_shape_end(void){
    if(fx.suppressing&&fx.depth==fx.suppress_depth)release();
    if(fx.effect_depth==fx.depth)fx.effect_depth=0;
    if(fx.after.active&&fx.depth==fx.after.depth){
        fx.after.active=0;
        if(fx.enabled&&fx.world_open)bomblet_after();
    }
    if(fx.depth)fx.depth--;
}
/* For the surface marks (surface_marks.h): whether the shape being drawn is
 * a weapon effect (its faces are no surface: a hit's own spike and haze lie
 * between the hit and the wall), this frame's camera, and the colour an
 * ember cools through (the laser's palette or the fire's). */
int gp_weapon_fx_in_effect(void){return fx.suppressing||fx.effect_depth!=0;}
int gp_weapon_fx_view(gp_marks_view *out){
    view_state v;
    if(!out||!view_read(&v))return 0;
    memcpy(out->eye,v.eye,sizeof out->eye);memcpy(out->c,v.c,sizeof out->c);
    out->near_z=v.near_z;out->far_z=v.far_z;out->focal_x=v.focal_x;out->focal_y=v.focal_y;
    out->origin_x=v.origin_x;out->origin_y=v.origin_y;out->depth_k=v.depth_k;
    return 1;
}
void gp_weapon_fx_ember_colour(int laser,float heat,uint8_t out[3]){
    colour_at(laser?PALETTE_LASER:GP_FX_PALETTE_FIRE,heat,1.f,out);
}
