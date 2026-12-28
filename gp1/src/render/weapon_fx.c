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
 * stays on it and cools for two seconds after.
 *
 * On 23 December 2026 the DROPBOMB was added (the DROPBOMB, below): its body,
 * which the engine still draws, falls with a small fuse that spits, sheds
 * sparks and leaves a long thread; what the engine's white screen uncovers is
 * a crater that is still hot, lines of fire that each end in a large one,
 * embers coming down, wisps rising and a glow on the ground.
 *
 * Also on 23 December 2026 the EPP was added (the EPP, below): a slow ball
 * of plasma that is born red-gold and, as the first blue spark leaves it,
 * turns: a white heart lights in it and a magenta skin spreads round it that
 * breathes and crackles. Its blue sparks are separate lights with no ribbon,
 * and where it strikes the wall keeps a magenta burn for a second and a half.
 *
 * And the BEACON and the SUPPLIES crate (the BEACON, below): a signal flare
 * that lights a moment after it leaves the nose, draws a fading line and
 * drops sparks, and beats on the wall it stops at; and the crate's green
 * locator light, which blinks as the engine blinks it and is no engine.
 *
 * Since 25 December 2026 every explosion's fire is an animated picture of our own on a flat card (fire_cards.inc,
 * fire_art.h) in place of a mesh of balls: one for each frame sequence the engine draws, where its sprite stands and as
 * large as that is, sunk into the surface it burns on (fire_lay). What an explosion starts besides is as it was. */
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
typedef struct { double at[3];float normal[3]; } fire_ground; /* a surface a fire burns on: a point of it and the way it faces (fire_lay) */
typedef struct {
    uint32_t model,last_tick,frame_tick,seed,serial;
    uint16_t first_scale,last_scale;
    uint8_t kind,frame,used,fresh; /* fresh: first drawn by this call of track() */
    float frame_ms;
    /* Where the engine last put it and how fast it is moving it, in world
     * units per millisecond of game clock (see drift()). */
    int32_t origin[3];uint32_t origin_tick;float vel[3];uint8_t placed;
    uint8_t burst; /* a flash: it is a Starburst submunition's (see crowd()) */
    uint8_t bomb;  /* a burst or a fireball: what fell there (FALL_*, see the bombs) */
    uint32_t fire_tick; /* a fireball of a bomb's blast: when it next leaves a fire on the ground (0: it has left none) */
    uint8_t laser; /* a spike or a thrown bit: it is a laser hit's (see the laser) */
    /* A cannon or laser world hit's spike or thrown bit stands on the surface
     * (stand()): the serial of its hit's anchor (0: none), where it stands
     * once that is known (stood: STOOD_ON or STOOD_OFF), and, for a spike
     * whose aftermath waits with it, the hit's own moment. */
    uint32_t anchor,hit_tick;float shift[3];uint8_t stood,waits;
    uint8_t epp;uint32_t shed_tick; /* a glow, a thrown glow or a haze of an EPP's (EPP_*), and when a thrown glow last shed a spark */
    uint32_t born;uint8_t ended; /* a fireball of a DROPBOMB's blast: when it was first drawn, and whether it is too old to leave an end fire (dropbomb_sweep) */
    uint32_t close; /* a flash or a fireball of a missile's hit: that hit (see the missile's hit close to the camera); 0 for none */
    uint8_t plasma,lance,laid,waked;uint32_t born_frame,seen_frame; /* a pink trail glow (PLASMA_*): its lance, its place in the order they were laid, whether its wake is left */
    fire_ground ground;uint8_t grounded; /* a fireball or a bomblet's burst: the surface it burns on, once that is known (fire_lay) */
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
/* The shock mesh, which a bomb's ripple is drawn with, seen from near its own
 * plane: below this sine of the angle between the view and the plane it is
 * flattened to SHOCK_EDGE_DEPTH of its depth and dimmed to SHOCK_EDGE_LEVEL of
 * its light at edge-on. The shockwave itself is flat and needs none of this
 * (fx_rings.h, 25 December 2026). */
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
                   * A hot spot: 3 a laser's scar (see the laser).
                   * A hot spot, an afterglow or a wisp: 4 a DROPBOMB's (see the DROPBOMB).
                   * A hot spot or an afterglow: 5 an EPP's (see the EPP), 6 a PLASMA's (see the PLASMA). An afterglow: 7 a BEACON's (see the BEACON) */
    /* soft of an EPP's further pieces: a spark 6 its crackle, a hot spot 7 the rim of its burn. */
    float level;   /* its light against what its kind gives (0: all of it): a DROPBOMB's glow, wisps and end fires */
    float cast;    /* a DROPBOMB's crater: the strength of the light it casts at medium */
    uint32_t close; /* a spark, an ember or an afterglow of a missile's hit: that hit (see the missile's hit close to the camera) */
    uint16_t hold; /* an EPP's crackle: the ball it came off (its place in missiles, from 1). A DROPBOMB's crater: how long it keeps its heat before it cools, in ms. An EPP's burn: how long the hit's own light lasts */
    uint8_t torn;  /* a hot spot: a bomb's patch, whose rim is torn (draw_torn) */
} particle;
typedef struct { int32_t origin[3];uint32_t tick;uint8_t kind; } event;
/* palette: its colour. line: which missile's trail it belongs to (the
 * variant of its engine glow), so two kinds of missile never share a ribbon. */
typedef struct { int32_t origin[3];float size,heat;uint32_t serial;uint8_t palette,line; } bead;
/* A glowing bit the engine is throwing: it gets a tail (see aftermath()). */
typedef struct { int32_t origin[3];float vel[3],size,heat;uint8_t palette,soft;float close; /* soft: its tail fades and stays thin near the camera (a laser hit's); close: that much of the same, a missile's hit's */ } mote;
typedef struct { float cam[3],radius,rgb[3],score;uint8_t yields; /* it gives way when there are more lights than can be cast: a crate's */ } light;
/* The flight (docs/WEAPON-EFFECTS.md#flight). A missile is known by the model
 * of its engine flame; a record gives it an age and a velocity, which one draw
 * of the flame does not have. Speeds are world units per millisecond of game
 * clock: a Firestreak flies at about 55, a hypervelocity missile at about 530
 * (docs/WEAPON-EFFECTS.md#sizes-missiles). */
enum { LAYER_SLOTS=8, MISSILES=32, WAKES=448, PUFFS=8, HITS=64 };
enum { STARBURST_GLOW=32 }; /* the scale of the blue glow of a Starburst's submunition, all its flight */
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
    uint8_t dropped;       /* a DROPBOMB's body: it has been seen falling */
    uint8_t star;          /* it is a Starburst's submunition */
    uint32_t spit_tick,spit_next; /* a DROPBOMB's fuse: its last spit, and when the next one comes */
    /* An EPP's ball: the picture (epp_step) it was last drawn in and where it was first
     * seen; when it turned (0: not yet), its last trail glow's birth and its
     * last breath (0: none), and how many births it has had. hit: its haze has
     * been seen; craft: a flash has, where it was; over: what follows its end is done. */
    uint32_t seen_step,turn_tick,birth_tick,breath_tick;int32_t start[3];uint16_t births;uint8_t hit,craft,over;
} missile;
/* A point of the path a missile has flown. older: the point before it, plus one.
 * life: how long it takes to cool, in ms (0: WAKE_LIFE_MS); heat: where on its
 * palette it starts, in 255ths (0: TRAIL_HEAT). A missile's are 0 and 0. */
typedef struct { int32_t origin[3];uint32_t born,serial;float size;uint16_t older;uint8_t palette,used;uint16_t life;uint8_t heat,slim; /* slim: it stays a thin line near the camera (thin) */ } wake;
/* A launch puff the engine has just started: where a back-blast belongs. */
typedef struct { int32_t origin[3];uint32_t tick;float size; } puff;
/* The haze of a large explosion, followed from its first frame until it is
 * known whose it is (see the bombs). kind: BLAST_OPEN, BLAST_NOT, BLAST_STRIKE,
 * FALL_BOMB* or FALL_DROPBOMB. first: its scale when first seen. */
enum { BLASTS=8 };
typedef struct { uint32_t model,born,seen,seed;int32_t origin[3];float normal[3];uint32_t close;uint16_t first;uint8_t kind,over; /* close: a missile's hit (see there). over: a DROPBOMB's, and the trace has said what is left of it */ } blast;
/* A missile's blast on a wall or street (docs/WEAPON-EFFECTS.md#missile-scorch):
 * its dome or the explosion a fireball of it starts, whichever is seen first,
 * waiting for the other. kind: STRIKE_DOME or STRIKE_EXPLOSION. pairs: the
 * domes an explosion has paired with (normal: the first one's), or 1 for a
 * dome that has paired. */
enum { STRIKES=48, STRIKE_DOME=1, STRIKE_EXPLOSION=2 };
typedef struct { int32_t origin[3];float normal[3],size;uint32_t model,tick,seed;uint8_t kind,pairs,found;double point[3]; } strike; /* found: its surface is known, at point */
/* Where a hit's flash stands and how far it reaches, this frame or the last. */
typedef struct { int32_t origin[3];float radius;uint8_t kind; } hit;
/* ------------------------------ a missile's hit close to the camera --
 * (docs/WEAPON-EFFECTS.md#close-hit). A short way in front of the camera a
 * missile's hit is the original's picture with structure in it, not a white
 * screen and not a red veil. One weight serves a whole hit, new each picture:
 * by q, the distance from the eye to the place of the hit against its dome's
 * first half-size, it is 1 up to CLOSE_FULL, 0 from CLOSE_NONE on and smooth
 * between. Every part of the hit takes it, wherever the part has drifted, and
 * where it is 0 nothing is touched. A bomb's blast, a bomblet's and a
 * Starburst's burst have rules of their own and take none.
 *
 * The glows the hit leaves lie on the surface, both at one place
 * (close_glow). The fire and the shockwave have no rule of their own: a card
 * as large as the original's sprite (fire_cards.inc) and a soft flat sheet
 * from anywhere (fx_rings.h). Only the fire's glare takes the weight. */
#define CLOSE_NONE 2.6f        /* from this q on nothing is changed (an IR missile's hit: 33,200 units), */
#define CLOSE_FULL 1.5f        /* and up to this one all of it is */
#define CLOSE_UNDOMED 12800.f  /* the size of a hit without a dome (in the air, on a craft): the IR missile's */
#define CLOSE_BALL .75f        /* what is left of the flash's ball, */
#define CLOSE_RAYS .35f        /* its rays, */
#define CLOSE_STAR .2f         /* and its burst and star; */
#define CLOSE_DOME .85f        /* of the dome; */
#define CLOSE_CORE .6f         /* of the heart of a Firestreak's larger explosion, */
#define CLOSE_EXTRA .35f       /* and of its ignition; */
#define CLOSE_CAST .37f        /* of the light the flash and the explosion cast, */
#define CLOSE_GLARE .5f        /* and of the glare (medium) */
#define CLOSE_END .8f          /* what that explosion's cloud loses by the end of its life, with the square of its age */
#define CLOSE_GLOW .55f        /* the afterglows' light, */
#define CLOSE_GLOW_WIDE .2f    /* their largest radius against the screen's height, */
#define CLOSE_GLOW_LIFE 1.35f  /* and their life */
#define CLOSE_NOSURF_FIRST 0.f /* the first of them where no surface was found: a wall along the view would cut it */
#define CLOSE_REACH 6000.f     /* what appears this near a hit, */
enum { CLOSE_HITS=48, CLOSE_PART_MS=700 /* and this soon after it, is a part of it */, CLOSE_KNOWN_MS=120 /* a part not known for a hit's by this age is none */ };
/* origin, tick: where and when. dome: the first half-size of its dome, 0 while it has none. glow: the seed of
 * its first afterglow. laid: its surface is known (close_ground): a point on it, which way it faces, and where
 * that glow stands over it. */
typedef struct { int32_t origin[3];uint32_t tick,serial,glow;float dome,normal[3];double point[3],place[3];uint8_t glows,laid; } close_hit;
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
/* -------------------------------------------------------------- DROPBOMB --
 * The DROPBOMB (docs/WEAPON-EFFECTS.md) is the dumb bomb: the engine's own
 * iron body (GpBomb01), which falls straight down at 15.6 units per ms with
 * no glow and no trail, and a blast made of the 1000 kg bomb's shapes under a
 * white screen that takes about a second to drain. The body, the white screen
 * and every shape of the blast stay the engine's. Around the body: a small
 * white-gold fuse in an orange halo a little above it, which comes up in 0.3 s
 * and flickers and spits (it does not beat as the guided bombs' lights do), sparks shed all the way down, more on each
 * spit, and a thread that lasts two seconds, so that the fall can be followed
 * from any side. The puff it is released in throws sparks down.
 *
 * Its blast is the 1000 kg bomb's in what the engine's shapes become, and is
 * told from it by the body that was falling there (dropbomb_fell). What it
 * leaves is timed for the moment the white has gone (dropbomb_left): a crater
 * still hot and turning orange then, with hot patches and fires in it; the fires
 * behind the eight fireballs that run out along the ground, and one large
 * fire where each of them ends (dropbomb_sweep); embers thrown high that come
 * down while the picture clears; wisps that rise where the column of fire
 * stood; and one glow that lies on the ground, comes up after the last ring
 * and dies. At medium the fuse and the crater cast light. Nothing but the
 * soot is left DROPBOMB_GONE_MS after the blast.
 *
 * Close to the camera the fuse, its thread, its sparks and the wisps fade
 * (near_keep) and the sparks and embers stay thin lines (thin); the crater
 * and the glow lose DROPBOMB_CLOSE (ring_weight). Right under the craft there
 * are half as many embers and wisps and half the crater's light. */
#define DROPBOMB_REACH 14700.f     /* how far its fire runs along the ground: the 1000 kg bomb's */
#define DROPBOMB_FUSE 1100.f       /* the fuse: the radius of its ball and of its star (its halo is 1.755 times as wide), */
#define DROPBOMB_BEHIND 700.f      /* how far back along its path from the body's middle it burns, */
#define DROPBOMB_FUSE_BALL 1.f     /* its ball's light, */
#define DROPBOMB_FUSE_STAR .8f     /* its star's */
#define DROPBOMB_FUSE_HALO 1.2f    /* and its halo's */
#define DROPBOMB_FUSE_MS 300.f     /* it comes up evenly over this long from the body's first frame, and so does its light */
#define DROPBOMB_REST .35f         /* the star between two spits, */
#define DROPBOMB_SPIT 1.6f         /* and on a spit, */
#define DROPBOMB_SPIT_MS 45.f      /* which lasts this long */
#define DROPBOMB_STAR_CLOSE .65f   /* what the star loses, on top of its fade, where it is large on the screen (as LASER_BIT_CLOSE) */
#define DROPBOMB_SHED_MS 55.f      /* it sheds a spark this often, */
#define DROPBOMB_SHED_SIZE .012f   /* of this half-width against DROPBOMB_REACH */
#define DROPBOMB_THREAD 900.f      /* the size its thread is drawn at: 216 to 540 units in half-width, */
#define DROPBOMB_THREAD_MS 2000.f  /* how long a point of it takes to cool */
#define DROPBOMB_THREAD_HEAT .7f   /* and where on the sparks' colours it starts */
#define DROPBOMB_FALL_REACH 20000.f /* the light that falls with it (medium): its reach */
#define DROPBOMB_FALL_LIGHT .22f   /* and its strength */
#define DROPBOMB_EJECT 12.f        /* sparks out of the puff at its release */
#define DROPBOMB_EMBERS 30.f       /* embers thrown high by the blast, */
#define DROPBOMB_EMBER_MS 3200.f   /* and the longest life of one (the shortest is 5/8 of it) */
#define DROPBOMB_SCORCH .42f       /* the crater's radius against DROPBOMB_REACH, */
#define DROPBOMB_SCORCH_HOLD 500.f /* when after the blast it starts to cool, */
#define DROPBOMB_SCORCH_END 4000.f /* and when it is cold */
#define DROPBOMB_PATCHES 7.f       /* hot patches around it */
#define DROPBOMB_FIRE 1300.f       /* a fire behind the fire that runs outward: half its card's width, */
#define DROPBOMB_FIRE_MS 2800.f    /* and its longest life */
#define DROPBOMB_END 2200.f        /* the fire where each of the eight ends: half its card's width, */
#define DROPBOMB_END_GAIN 1.1f     /* and its light against the others' */
#define DROPBOMB_SWELL .6f         /* the glow on the ground: its radius against DROPBOMB_REACH, */
#define DROPBOMB_SWELL_HEAT .35f   /* where on the fire's colours it is at its height, */
#define DROPBOMB_SWELL_GAIN .6f    /* its light, */
#define DROPBOMB_SWELL_AT 1100.f   /* when it starts after the blast */
#define DROPBOMB_SWELL_MS 1900.f   /* and how long it lasts */
#define DROPBOMB_WISPS 16.f        /* wisps over the crater, */
#define DROPBOMB_WISP_GAIN .5f     /* and their light */
#define DROPBOMB_WISP_FROM 700.f   /* a wisp's radius as it starts */
#define DROPBOMB_WISP_TO 1500.f    /* and as it ends */
#define DROPBOMB_CLOSE .5f         /* what the crater and the glow lose where they are large on the screen */
#define DROPBOMB_SCORCH_LIGHT .8f  /* the light its crater casts (medium), against a 1000 kg bomb's scorch, */
#define DROPBOMB_CAST_AT 900.f     /* when after the blast that light starts, */
#define DROPBOMB_CAST_MS 1500.f    /* and how long it takes to fall to nothing */
#define DROPBOMB_FALLING 10.f      /* units per ms: a body that moves down slower than this is not falling (it is carried, or stands) */
#define DROPBOMB_BODY_REACH 6000.f /* a blast this near a body that was falling a moment ago is a DROPBOMB's */
#define DROPBOMB_RUN_OUT .3f       /* a fireball that has got this far from the middle by then, against DROPBOMB_REACH, ran outward (the eight get .56 to .88) */
#define DROPBOMB_UNDER 1.2f        /* the camera this near the blast, against DROPBOMB_REACH: it went off under the craft */
enum { DROPBOMB_BODY_MS=150, DROPBOMB_RUN_MS=1000 /* how old a fireball that runs outward is when it leaves its end fire */,
       DROPBOMB_WISP_AT=700, DROPBOMB_WISP_SPAN=1440 /* the first wisp, and the time they are spread over */, DROPBOMB_GONE_MS=4100 };
/* ------------------------------------------------------------------- EPP --
 * The EPP (docs/WEAPON-EFFECTS.md) fires one slow ball at a time: the IR
 * missile's red-gold glow (GpGlowmaa) standing alone at scale 256, 78 units
 * per ms, which nothing else draws alone at that size. Every 49 ms it drops
 * two of the Firestreak's blue glows (GpGlowmst, from scale 128): one travels
 * after it for 300 ms, the other lingers for 650 ms. Where it strikes a
 * building or the ground the engine draws a flash, the blue-grey burst haze,
 * a dark violet haze that grows and shrinks within it (GpHazemhy, which the
 * PLASMA weapon draws as well) and, 200 ms later, five large blue glows flung
 * outward. On a craft it draws flashes only.
 *
 * Here the ball keeps the round red-gold glow the engine gives it, in a short
 * bloom as it leaves the gun. When its first blue spark appears it turns: a
 * white heart lights inside it and a wide magenta skin spreads round it (the
 * ball's texture and the blue glow's added up, as the original's picture adds
 * them: PALETTE_EPP). The skin breathes on every fourth pair of sparks and
 * thin blue streaks crackle off it. The blue sparks are round lights with a
 * halo each, joined by no ribbon. A ball the engine stops drawing leaves its
 * heart and skin for EPP_END_MS.
 *
 * Its hit keeps the engine's shapes: the haze is the dome in its own
 * blue-grey, the violet haze a dome in its own colours inside it, the flash
 * is any flash. Blue and magenta sparks run out along the surface and past
 * the dome, and a burn is left on it for EPP_BURN_MS: a small hot heart in a
 * dark violet mark with an uneven rim of five spots, under a weak glow that
 * swells and dies; a second hit on it heats heart and mark again. Burn, glow and soot lie on the surface the marks find there, and
 * where they find none within EPP_SURFACE there are none. The soot has no
 * embers: theirs are orange, and nothing else of this hit is. At medium a
 * light rises on the ball once it is clear of the gun, the hit's light turns
 * from the haze's blue to magenta and falls as a square, and the burn casts a
 * little. Nothing but the soot is left two seconds after the hit.
 *
 * Close to the camera the ball itself and the engine's own glows stay. Heart,
 * bloom and sparks fade (near_keep) and burn and glow are halved
 * (crowd_weight). The skin is a soft rim without white, so it stays longer
 * (epp_skin_keep): whole where the ball is small, EPP_SKIN_FLOOR of it where
 * the ball is large, none where the ball fills the view. */
#define EPP_BODY 1.f           /* the ball's own glow, against the bake */
#define EPP_BLOOM 1.2f         /* the bloom at the gun: its light as it starts, */
#define EPP_BLOOM_R 1.6f       /* and its radius against the ball's half-width h (it shrinks to half of it) */
#define EPP_HEART 1.3f         /* the heart: its light */
#define EPP_HEART_R .5f        /* and its radius against h */
#define EPP_SKIN 2.2f          /* the skin: its light */
#define EPP_SKIN_R 2.2f        /* and its radius against h */
#define EPP_SKIN_FLOOR .15f    /* what is left of skin and breath where the ball is large (epp_skin_keep) */
#define EPP_THROB .7f          /* a breath: the second skin's light as it starts, */
#define EPP_THROB_R 2.2f       /* how many times the skin's radius it grows to, */
#define EPP_THROB_EVERY 4.f    /* and on every how many births of trail glows it comes */
#define EPP_CRACKLE 3.f        /* streaks that crackle off the skin at each birth, every third magenta, */
#define EPP_CRACKLE_SIZE .02f  /* and their half-width against h */
#define EPP_LIGHT .5f          /* the light that travels with it (medium): its strength at its height */
#define EPP_LIGHT_REACH 26000.f /* and its reach */
#define EPP_GLOW 1.f           /* a blue glow: its ball's light, */
#define EPP_GLOW_HALO 1.2f     /* its halo's */
#define EPP_GLOW_HALO_R 1.75f  /* and the halo's radius against its own half-width */
#define EPP_HAZE 1.f           /* the hit: the dome's light, */
#define EPP_PULSE 1.2f         /* the violet dome's, */
#define EPP_HIT_SPARKS 18.f    /* its blue sparks, */
#define EPP_HIT_SPARKS_EPP 8.f /* its magenta ones, */
#define EPP_HIT_SPARK_SIZE .016f /* their half-width against EPP_HZ, */
#define EPP_BURN 1.f           /* the burn's heart: its light, */
#define EPP_BURN_R .08f        /* its radius against EPP_HZ, */
#define EPP_BURN_MS 1800.f     /* how long it cools */
#define EPP_BURN_POW 1.0f      /* and how: the power of what is left of that time (1: evenly) */
#define EPP_MARK .19f          /* the mark round it: its heat (never over EPP_MARK_MOST), which falls evenly in the same time, */
#define EPP_MARK_R .2f         /* and its radius against EPP_HZ */
#define EPP_RIM 1.f            /* its rim: the heats of epp_rim, times this */
#define EPP_AFTER .15f         /* the glow over it: where on the ball's colours it is at its height */
#define EPP_HIT_LIGHT .45f     /* the light a hit casts as it starts (medium), */
#define EPP_HIT_REACH 2.5f     /* and its reach against EPP_HZ */
#define EPP_HZ 10450.f         /* the size the hit's own pieces are measured by: the half-width of its dome at its largest */
#define EPP_BLOOM_MS 90.f
#define EPP_BODY_R 1.1f        /* the radius of the ball's own glow against h: heart and skin go by its size on the screen, */
#define EPP_SKIN_WHOLE .05f    /* a share of the screen's height: up to this the skin is whole, */
#define EPP_SKIN_HELD .18f     /* from this it is EPP_SKIN_FLOOR of itself, */
#define EPP_SKIN_GOES .3f      /* from this it goes, */
#define EPP_SKIN_GONE .45f     /* and at this it is gone */
#define EPP_LIGHT_FROM 160.f   /* the ball's age at which its light begins to rise, */
#define EPP_LIGHT_RISE 440.f   /* and how long it takes */
#define EPP_CRACKLE_LONG 12.f  /* a streak's length is never less than this many of its half-widths */
#define EPP_SURFACE .1f        /* burn, glow and soot need a surface this near the hit, against EPP_HZ */
#define EPP_TURN_MS 50.f       /* the turn takes this long, */
#define EPP_RISE_MS 80         /* and starts this long after the first draw where no trail glow has been seen by then */
#define EPP_THROB_MS 180.f
#define EPP_END_MS 60          /* heart and skin fade over this once the ball is gone */
#define EPP_QUIET_MS 120       /* no crackle this early */
#define EPP_HAZE_MS 700.f      /* the engine's life of the burst haze */
#define EPP_BURN_HEAT .85f     /* the burn's heat, */
#define EPP_BURN_STEP .1f      /* what a further hit on it adds, */
#define EPP_BURN_REACH .3f     /* when it falls this near, against EPP_HZ, */
#define EPP_BURN_LIGHT .3f     /* and the light it casts for its heat (medium), */
#define EPP_BURN_LIGHT_R .8f   /* its reach against EPP_HZ */
#define EPP_AFTER_R .3f        /* the glow's radius against EPP_HZ */
#define EPP_CLOSE .5f          /* what heart, mark and glow lose where they are large on the screen */
#define EPP_MARK_MOST .25f     /* the hottest of the palette's dark violet */
#define EPP_QUENCH_MS 60       /* a ball's crackle is out this long after its hit: it is inside the dome */
#define EPP_THROWN_HALO .8f    /* a thrown glow's halo: its light */
#define EPP_THROWN_HALO_R 1.6f /* and its radius against its own half-width */
#define EPP_GRAVITY .012f      /* units per ms per ms: how the hit's sparks and those of the thrown glows fall */
#define EPP_SCORCH 5130.f      /* the reach of the mark it leaves: a cluster bomblet's, the smallest scorch */
#define EPP_GLOW_REACH 2500.f  /* a glow first seen this near the ball, or its path, is the ball's */
#define EPP_HIT_NEAR 3000.f    /* a haze or a flash first seen this near the ball's last place is its hit */
#define EPP_PULSE_REACH 1500.f /* the violet haze this near an EPP's hit is that hit's */
#define EPP_THROWN_REACH 4500.f /* and so is a large blue glow this near it (measured: 1,081 to 3,242 units when first drawn) */
enum { EPP_SCALE=256, EPP_GLOW_SCALE=128, EPP_HIT_FRAMES=3 /* frames from the ball's last to its haze's first */, EPP_THROWN_MS=400,
       EPP_LOST_MS=1500 /* a ball out of view still owns the glows on its path for this long */, EPP_SHED_MS=110, EPP_AFTER_MS=1800, EPP_AFTER_GAP_MS=400,
       EPP_LINGER_MS=40 /* by this age a trail glow's rate of shrinking tells which of the two it is */ };
#define EPP_LINGERS .15f       /* of scale per ms: above it a trail glow lingers, below it it travels */
enum { EPP_TRAVELS=1, EPP_STAYS, EPP_THROWN, EPP_DOME };
typedef struct { int32_t origin[3];uint32_t tick;unsigned most;uint8_t used,told; } epp_hit; /* most, told: pieces alive at once over it (trace) */
enum { EPP_HITS=8 };
/* A hit whose burn waits for its surface (gp_weapon_fx_hit_surface). */
typedef struct { int32_t origin[3];float normal[3];uint32_t tick,seed;uint8_t used; } epp_wait;
enum { EPP_WAITS=8 };
/* The burn's rim: where a spot lies round the normal (degrees, turned for each hit) and how far from the middle, its radius (both against EPP_HZ), its heat and its life in ms. */
static const struct { float at,away,size,heat;uint16_t life; } epp_rim[5]={{0,.13f,.05f,.45f,1400},{80,.19f,.03f,.3f,700},{135,.15f,.06f,.35f,1100},{215,.2f,.04f,.4f,900},{290,.11f,.05f,.3f,1500}};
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
/* A craft's engine node (the engines, below), keyed by the engine's model: the largest scale it has been
 * drawn at, so neither its length nor its detail version follows the flicker, and its detail version. */
enum { ENGINE_NODES=128 };
typedef struct { uint32_t model,last_tick;uint16_t peak;uint8_t version,used; } engine_node;
/* Palettes built here at start, so they needed no bake, and numbered after
 * the baked ones. The laser's glow texture (lasglow) from its edge to its
 * centre, as the baked glow palettes are their textures'
 * (scripts/weapon_fx_model.py): colours only. The EPP's ball with the blue
 * glow of its sparks added, and its violet haze's texture, the same way.
 * After those, which have stops, the two of the DROPBOMB's fuse, made from
 * the sparks' palette (own_palette). */
enum { PALETTE_LASER=GP_FX_PALETTES, PALETTE_EPP, PALETTE_EPP_PULSE, STOP_PALETTES=PALETTE_EPP_PULSE+1-GP_FX_PALETTES,
       PALETTE_FUSE=PALETTE_EPP_PULSE+1, /* the halo of the DROPBOMB's fuse: one colour, its thread's first, as bright at each heat as the sparks' palette is there */
       PALETTE_FUSE_BALL, /* its ball and star: the sparks' palette down to the thread's first heat, and below that PALETTE_FUSE, so no edge of it goes red */
       OWN_PALETTES=PALETTE_FUSE_BALL+1-GP_FX_PALETTES };
enum { HIT_LASER_POP=GP_FX_KINDS }; /* the frame's list of hits (crowd): the pops of the laser's spikes, apart from every catalogue kind */
enum { OWN_STOPS=10 };
static const struct { float at;uint8_t rgb[3]; } own_stops[STOP_PALETTES][OWN_STOPS]={
    {{0,{0,0,0}},{.06f,{19,0,0}},{.19f,{42,0,0}},{.31f,{57,0,0}},{.44f,{95,0,0}},{.56f,{130,0,0}},
     {.69f,{166,43,33}},{.81f,{204,128,57}},{.94f,{234,200,127}},{1.f,{248,232,176}}},
    {{0,{0,0,0}},{.06f,{14,0,20}},{.19f,{25,0,33}},{.31f,{45,5,53}},{.44f,{85,18,85}},{.56f,{150,45,150}},
     {.69f,{220,100,215}},{.81f,{254,200,254}},{.94f,{255,250,255}},{1.f,{255,255,255}}},
    {{0,{0,0,0}},{.06f,{5,0,17}},{.19f,{17,1,33}},{.31f,{36,5,46}},{.44f,{61,13,54}},{.56f,{78,22,52}},
     {.69f,{93,36,54}},{.81f,{107,56,72}},{.94f,{119,77,93}},{1.f,{122,83,99}}}};
/* ---------------------------------------------------------------- PLASMA --
 * The PLASMA's lance (23 December 2026; docs/WEAPON-EFFECTS.md). When Fire is
 * released the engine lays seventeen pink glows, one every 10 ms and 5,234
 * units apart, from the gun to whatever the lance strikes. Each shrinks from
 * scale 240 to 4 in 700 ms while it drifts on, and each has a flat ring at the
 * same place, which grows from 64 to 124 in that time through five shapes
 * (GpPlashock1 to 5). The glow is the Rockets' trail glow, so the ring tells
 * them apart: a glow that has one within PLASMA_COMPANY in its first two
 * frames is a lance's, any other is drawn as before.
 *
 * Here the lance is one line. The glows keep their place, size and light and
 * have a wide flickering halo, which sinks as they shrink; a pink line inside
 * a soft sheath joins them, as thick and as bright as each glow has left, and
 * tapers off at both ends; and as each is laid a pulse leaves it, so that
 * light runs down the lance. The rings, drawn over all that, are thin pink
 * lines on violet shoulders that narrow and end dull red (fx_rings.h, 25
 * December 2026); they also tell which glows are a lance's. A glow that has shrunk
 * below PLASMA_WAKE_SCALE leaves a dim one of its own colour in the air, which
 * only fades. At medium every fourth glow lights what is around it.
 *
 * Its hit keeps the engine's shapes: the flash is any flash, the violet haze a
 * dome in its own colours, the six points it throws are stars with a small
 * ball in the middle and a halo. The widening ring is the lance's with a wash
 * under it, arcs that run round it both ways and a few crooked filaments. Pink
 * sparks fly off, and on a surface a scar as the laser's cools for
 * PLASMA_SCAR_MS. On a craft, whose points stay one size for 600 ms, there is
 * no surface for one: there each point crackles (PLASMA_CRAFT_SPARK_MS) and at medium the
 * hit lights what is around it. The engine gives a hit's pieces nothing of the
 * struck craft's speed, so the sparks have none.
 *
 * GpHazemhy and GpEpbal5 are the EPP's too. An EPP's haze grows from nothing
 * and a PLASMA's starts whole, and an EPP's points start small: neither takes
 * the other's, even where both strike one place.
 *
 * Close to the camera a glow is the original's and nothing more, seen from
 * inside as a bomb's is, and no larger (PLASMA_BALL_NEAR): halo, pulse, sheath
 * and wake are gone there (near_keep) and the line stays thin. Glows that
 * stand behind one another on the screen share their halos' light
 * (plasma_share), and those of a wake theirs. */
#define PLASMA_HALO 2.f            /* a glow's halo: its light while the glow is at scale 160 or above, */
#define PLASMA_HALO_FLOOR .3f      /* the share of it left from scale 76 down, */
#define PLASMA_CROWD_EXP .25f      /* and each of n that overlap on the screen keeps n to the power of minus this */
#define PLASMA_NEAR_ON 0.f         /* what near_keep measures for halo and pulse: 0 the glow's ball, 1 their own radius */
#define PLASMA_BALL_NEAR .09f      /* how much smaller the ball is where it is large on the screen: there it has the original's size */
#define PLASMA_LINE_W .09f         /* the line: its half-width against the glow's radius, */
#define PLASMA_LINE_HEAT .86f      /* where on the pink glow's colours it is, */
#define PLASMA_LINE_GAIN 1.f       /* and its light, whole from scale PLASMA_LINE_FULL up */
#define PLASMA_SHEATH_W .55f       /* the sheath round it: the same three (PLASMA_SHEATH_FULL) */
#define PLASMA_SHEATH_HEAT .62f
#define PLASMA_SHEATH_GAIN .8f
#define PLASMA_END_TAPER 2600.f    /* both run out to nothing over this much of the lance's ends */
#define PLASMA_THROB .8f           /* the pulse: its light as it starts, */
#define PLASMA_THROB_GROW 2.6f     /* how many times the halo it grows to, */
#define PLASMA_THROB_MS 180.f      /* and how long it takes */
#define PLASMA_LIGHT .9f           /* the light of every fourth glow (medium) at full size, */
#define PLASMA_LIGHT_REACH 16000.f /* and its reach */
#define PLASMA_SHAPE_MS 140.f      /* a lance's ring shows each of its five shapes this long */
#define PLASMA_SHAPE_WALL_MS 160.f /* and the ring at the wall this long (GP_WEAPON_FX_TRACE=2, 24 December 2026) */
#define PLASMA_HAZE 1.3f           /* the hit: the dome's light, */
#define PLASMA_SPARKS 12.f         /* its sparks, */
#define PLASMA_SPARK_SPEED 1.6f    /* and their speed against a cannon hit's */
#define PLASMA_CRAFT_SPARKS 16.f   /* on a craft: its sparks, */
#define PLASMA_CRAFT_SPARK_MS 100.f /* each point throws a spark this often, */
#define PLASMA_CRAFT_HALO 1.f      /* its halo's light, */
#define PLASMA_CRAFT_LIGHT .8f     /* and the light the hit casts as it starts (medium) */
#define PLASMA_SCAR .25f           /* the scar's radius against PLASMA_HZ, */
#define PLASMA_SCAR_GAIN 2.2f      /* its light, */
#define PLASMA_SCAR_MS 2600.f      /* and how long it cools */
#define PLASMA_POINT_HALO .5f      /* a thrown point: its halo's light, */
#define PLASMA_POINT_BALL .7f      /* its ball's size against the original's sprite, */
#define PLASMA_POINT_STAR 1.6f     /* and its star's light */
#define PLASMA_WAKE .38f           /* the wake: where on the pink glow's colours it is, */
#define PLASMA_WAKE_R 2400.f       /* its radius, */
#define PLASMA_WAKE_MS 1800.f      /* how long it lasts, */
#define PLASMA_WAKE_POW 1.5f       /* its light, what is left of its life to this power, */
#define PLASMA_WAKE_CROWD .5f      /* and as PLASMA_CROWD_EXP */
#define PLASMA_HZ 10450.f          /* the haze's half-width as it starts: the size the hit's own pieces are measured by */
#define PLASMA_COMPANY 600.f       /* a ring this near a glow is the glow's */
#define PLASMA_POINT_NEAR 2000.f   /* a point first seen this near a hit's haze is that hit's */
#define PLASMA_CANNON 1800.f       /* a cannon hit's size, for the sparks (spawn_impact) */
#define PLASMA_SPARK_SIZE .02f     /* a spark's half-width against PLASMA_HZ */
#define PLASMA_SCAR_HEAT .8f       /* a scar's heat after one hit, */
#define PLASMA_SCAR_STEP .1f       /* what a further one on it adds, */
#define PLASMA_SCAR_REACH 2600.f   /* when it falls this near, */
#define PLASMA_SCAR_CLOSE .5f      /* what it loses where it is large on the screen, */
#define PLASMA_SCAR_LIGHT .5f      /* and the light it casts for its heat (medium), */
#define PLASMA_SCAR_LIGHT_R 9000.f /* with this reach (a craft's hit too) */
#define PLASMA_HALO_FROM 40.f      /* the halo's light grows evenly from this scale of its glow */
#define PLASMA_HALO_OVER 120.f     /* over this much of it */
#define PLASMA_LINE_FULL 128.f
#define PLASMA_SHEATH_FULL 160.f
#define PLASMA_CRACKLE .8f         /* a crackle's speed against a cannon hit's, */
#define PLASMA_CRACKLE_SIZE 120.f  /* its half-width, */
#define PLASMA_CRACKLE_MS 600.f    /* and how long the points of a craft's hit throw them and its light lasts */
enum { PALETTE_PLASMA=PALETTE_EPP_PULSE }; /* one texture (hazpip), one palette */
enum { PLASMA_PINK=1 /* a pink glow standing alone, not known to be a lance's */, PLASMA_LANCE,
       PLASMA_WAKE_SCALE=96, PLASMA_FULL=240 /* a glow's scale as it is laid */,
       PLASMA_LAID_MS=150 /* a glow laid this soon after the last belongs to the same lance */,
       PLASMA_HAZE_FIRST=1000 /* a haze first seen at this scale or above is a PLASMA's: an EPP's starts at 4 */,
       PLASMA_POINT_FIRST=48 /* and so is a point: the PLASMA's start at 96, or 64 on a craft, an EPP's are 20 */,
       PLASMA_CRAFT=70, PLASMA_CRACKLE_ROOM=PARTICLES/8 /* pieces the crackle leaves free for others */,
       PLASMA_RING_FIRST=64, PLASMA_RING_LAST=124 /* a lance's ring grows from the one scale to the other, */,
       PLASMA_WALL_FIRST=4, PLASMA_WALL_LAST=1400 /* and the one at the wall between these */ };
enum { PLASMA_SPOTS=64, PLASMA_LANCES=6, PLASMA_PARTS=32, PLASMA_HITS=6, PLASMA_HOOPS=96 /* seventeen a lance, one a hit */ };
typedef struct { int32_t origin[3];float x,y,r; } plasma_spot; /* a glow, a ring or a piece of a wake: where it is, and its circle on the screen (r 0: none) */
typedef struct { plasma_spot now[PLASMA_SPOTS],old[PLASMA_SPOTS];unsigned count,old_count; } plasma_spots; /* this picture's and the last's */
typedef struct { int32_t origin[3];float radius,scale;uint8_t lance; } plasma_bead; /* a glow of a lance, for its line */
typedef struct { uint32_t laid_tick,seed;int32_t origin[3];float axis[3];uint8_t laid,used; } plasma_lance;
/* A violet haze or a point, by the engine's model. mine: it is a PLASMA's. craft: of a hit on a craft. shed: the sparks a point has thrown. */
typedef struct { uint32_t model,born,last_tick,seed;int32_t start[3];uint16_t first_scale,last_scale;uint8_t variant,used,mine,craft,shed; } plasma_part;
typedef struct { uint32_t tick,seed;int32_t origin[3];float local[9];uint8_t used,craft; } plasma_hit;
/* A ring, by the engine's model: its age and how long it has had its present shape, in ms, and whether it is the one at the wall. */
typedef struct { uint32_t model,last_tick,seed;float age,held;uint16_t last_scale;uint8_t variant,used,wall; } plasma_hoop;
/* ---------------------------------------------------------------- BEACON --
 * The BEACON (23 December 2026; docs/WEAPON-EFFECTS.md) is a marker flare.
 * It leaves the nose as a glow that stands alone at scale 16, and 210 ms
 * later the engine makes it ten times the size, at a new value between 149
 * and 164 every 70 ms. It flies straight at 31 units per ms, stops on what it
 * meets and stays there until the next one is fired: the first is green, the
 * second blue, the third red-gold (GpGlowmfs, GpGlowmst, GpGlowmaa, which are
 * the missiles' glows as well). As it lights it gives off a puff of its own
 * colour every 70 ms that grows in six steps (GpFsmoke, GpBsmoke and
 * GpRsmoke 1 to 6) from scale 32 to 198 in 0.6 s and travels on at half its
 * speed, so that in flight nine puffs trail 9,000 units behind it. Where it
 * stands a puff comes every 40 ms and drifts off it at 4 units per ms, partly
 * into the wall: about fifteen at a time. No other glow that stands alone
 * starts at scale 16 (712 traced flights).
 *
 * Here it is a signal flare of cards from the atlas (fire_cards.inc; the
 * pictures are scripts/beacon_pictures.py's). The lamp is a ragged knot of
 * white heat with embers and thrown sparks round it: two cards that turn
 * against each other. Each puff is a torn clump of hard texels that cools from
 * cream through its colour to flying specks, one of four, at its own turn,
 * tumbling, and it sputters in short dips. Where they overlap it is white, as
 * the original is. A puff's picture comes from the size the engine gives it;
 * what is its own comes from a seed that is followed from frame to frame
 * (beacon_seed). It has a line behind it that fades, and sparks that drizzle
 * from it. It is light and no smoke: it is added, and darkens nothing. Where the BEACON
 * stops, a puff stays bright and goes out quickly, where the original's
 * drifts into the wall, and the lamp beats, once in BEACON_BEAT_MS, with a
 * copy of itself that grows and fades, and at
 * medium lights the wall from in front. There all of it is drawn nearer to the
 * eye and smaller by as much, so that neither relief nor a slanted wall cuts it
 * (beacon_pull). When the engine stops drawing it its puffs go with it and a
 * glow is left that fades in BEACON_AFTER_MS. Near the camera the lamp and the
 * puffs lose a part of their light and the rest goes. Nothing of it glares.
 *
 * The SUPPLIES crate carries the same green glow as a part of its model, and
 * the engine blinks it once the crate is down: 7 to 210 and back in 0.4 s,
 * twice a second. As a part of a craft that glow is an engine; the crate's is
 * a lamp: the round glow and a halo for as much of the blink as there is, all
 * at the depth of the lamp as the original's sprite is, so that the crate
 * stands dark before them, a pool of the same light on the ground it stands
 * on, and at medium a light a little above it. The crate, its parachute and
 * what it is released in (a haze and four bits) stay the engine's. */
#define BEACON_HEART_GREEN .60f /* the lamp: the light of each of its two cards, by its colour */
#define BEACON_HEART_BLUE .66f
#define BEACON_HEART_RED .58f
#define BEACON_FLY_GREEN .80f  /* a puff of its flight: its light, */
#define BEACON_FLY_BLUE 1.f
#define BEACON_FLY_RED .76f
#define BEACON_WALL .93f       /* and one that the standing BEACON gives off: its light until */
#define BEACON_CUT_MS 135.f    /* this age, */
#define BEACON_CUT_MORE 75.f   /* or up to this much later, */
#define BEACON_CUT_OVER 30.f   /* over the last of which it goes out */
#define BEACON_IGNITE .45f     /* it lights (and it arrives): the pulse's light as it starts, */
#define BEACON_IGNITE_MS 260.f /* and how long it lasts */
#define BEACON_IGNITE_SPARKS 10.f /* the sparks it lights with */
#define BEACON_LINE_MS 2600.f  /* the line behind it: how long it takes to cool, */
#define BEACON_LINE_HEAT .75f  /* and where on its colours it starts */
#define BEACON_DRIZZLE_MS 70.f /* a spark falls from it this often in flight (0: none) */
#define BEACON_BEAT_MS 1008.f  /* standing: from one beat to the next (0: it does not beat), */
#define BEACON_BEAT .5f        /* the light of a beat's pulse as it starts, */
#define BEACON_BEAT_GROW_MS 420.f /* and how long it grows */
#define BEACON_PULL 1.f        /* standing, what is round it is drawn this many of its own radii nearer to the eye, */
#define BEACON_PULL_MOST .3f   /* and at most this share of the way */
#define BEACON_NEAR_FROM .05f  /* what is round it begins to go where its half-width is this share of the screen's height, */
#define BEACON_NEAR_GONE .18f  /* and is gone at this one */
#define BEACON_LIGHT_REACH 16000.f /* the light it casts (medium): its reach, */
#define BEACON_LIGHT_FLY 1.3f  /* its strength in flight, */
#define BEACON_LIGHT_LOW 1.f   /* standing between beats, */
#define BEACON_LIGHT_BEAT 1.4f /* and what a beat adds */
#define BEACON_AFTER_MS 2400.f /* the glow it leaves: how long it takes to fade, */
#define BEACON_AFTER_HEAT .7f /* and where on its colours it is at its height (at 1.6 the glow of a green lamp was yellow) */
#define BEACON_SIZE 2284.f     /* its glow's radius at BEACON_SCALE, which its pieces are measured by */
#define BEACON_GROW 2.6f       /* a pulse grows to this many times the lamp's half-width */
#define BEACON_PULL_MS 100.f   /* it is drawn nearer over this long once it stands */
#define BEACON_SPIN 3.5f       /* radians per second: the lamp's cards, and a puff half to one and a half times that */
#define BEACON_PUFF_DEPTH .62f /* how deep a puff's dips are, */
#define BEACON_HEART_DEPTH .56f /* and the lamp's */
#define BEACON_PUFF_FROM .18f  /* a puff loses light from where its half-width is this share of the screen's height, */
#define BEACON_PUFF_NEAR .40f  /* and here it has lost */
#define BEACON_PUFF_LOSS .60f  /* this much of it; */
#define BEACON_HEART_FROM .10f /* the lamp likewise */
#define BEACON_HEART_NEAR .30f
#define BEACON_HEART_LOSS .45f
#define BEACON_PUFF_FIRST 32.f /* the engine makes a puff at this scale */
#define BEACON_PUFF_GROWS .279f /* and lets it grow by this much a ms: */
#define BEACON_PUFF_STEP 27.7f /* one of the original's six pictures lasts for so much of it */
#define BEACON_LAMP_BLOOM .25f /* the bloom gain of the original's lamp, */
#define BEACON_PUFF_BLOOM 0.f  /* and of its puffs (bloom_catalog.h): neither glares */
#define BEACON_PUFF_END_MS 150.f /* the lamp is gone: so are its puffs after this long */
#define BEACON_CANNON 1800.f   /* a cannon hit's size (spawn_impact), which gives its sparks their speed and fall */
#define BEACON_LIGHT_HEAT .81f /* the middle of its glow's colours, which is its light's */
#define BEACON_LIGHT_OFF 600.f /* standing, the light is this far back along the way it came */
#define BEACON_AFTER_R 4500.f  /* the radius of the glow it leaves, */
#define BEACON_AFTER_FROM .35f /* and the age it starts at, so that it begins near its brightest */
#define BEACON_CLOSE .35f      /* what is left of a lamp's light where its halo is large on the screen */
#define BEACON_RING_REACH 1500.f /* a puff this near a glow that starts at scale 16 tells it for a BEACON */
#define BEACON_RING_NEAR 12000.f /* and a later step of it, which falls behind, is this near its BEACON */
#define BEACON_PLACE 3000.f    /* a glow this near where a BEACON should be is that BEACON */
#define BEACON_SPEED 32.f      /* units per ms: as fast as it flies */
#define BEACON_STILL 1.f       /* units per ms: slower than this it stands */
enum { BEACON_UNLIT=16, BEACON_LIT=100, BEACON_SCALE=160, BEACON_KNOWN_MS=400 /* a glow not known for a BEACON by this age is none */,
       BEACON_PUFFS=32, BEACON_PUFF_LOST_MS=250 /* a puff not drawn for this long is a new one */, BEACON_PUFF_MS=700 /* its puffs live for less: a BEACON that has gone is known for this long */,
       BEACON_STILL_FRAMES=3, BEACON_RISE_MS=120, BEACON_DARK_MS=300 /* its light comes up and goes in */ };
enum { BEACONS=4, BEACON_CANDIDATE=1, BEACON_CONFIRMED, BEACON_REJECTED };
typedef struct {
    missile m;          /* its place, its speed and its line, kept as a missile's are */
    uint32_t lit_tick,halt_tick,stood_tick,gone_tick,drizzle_tick; /* 0: not yet. halt: the first tick it was at rest; stood: it is known to stand */
    float dir[3],light; /* the way it flew last; the light it cast last */
    float pull;         /* how much nearer to the eye it is drawn: 0 in flight, 1 standing */
    uint16_t scale;
    uint8_t used,variant,state,still,drawn,lost; /* lost: out of the view, not removed */
} beacon;
typedef struct { int32_t origin[3];uint32_t tick,seed;uint16_t scale;uint8_t glow,of,used; } beacon_puff; /* glow: its lamp's variant; of: its BEACON, or BEACONS where that is not known; used: the next frame's has been found */
#define SUPPLIES_BALL 1.f      /* the crate's lamp: its round glow, */
#define SUPPLIES_HALO 1.6f     /* its halo at the height of a blink */
#define SUPPLIES_POOL 1.f      /* the light on the ground under it there, */
#define SUPPLIES_POOL_HEAT .45f /* where on its colours that is, */
#define SUPPLIES_POOL_R 6500.f /* and its radius */
#define SUPPLIES_LIFT 64.f      /* its disc over the ground, and a thousandth of its distance more */
#define SUPPLIES_FOOT 223.f    /* the crate's lowest corner under its middle, where the ground is once it stands */
#define SUPPLIES_INSIDE 1.3f   /* nearer than this many radii of the round glow the original's is drawn */
#define SUPPLIES_LIGHT .8f     /* the light it casts there (medium), */
#define SUPPLIES_LIGHT_REACH 20000.f /* its reach, */
#define SUPPLIES_LIGHT_UP 400.f /* and how far above the lamp it stands */
#define SUPPLIES_LIGHT_OFF .15f /* a blink with less than this of its height casts none */
#define SUPPLIES_STILL 1.f     /* units per ms: slower than this for SUPPLIES_FRAMES frames it stands */
#define SUPPLIES_NEAR 2000.f   /* what appears this near a crate as it is released is its release */
enum { CRATE_KNOTS=3, CRATE_KNOT_MS=40 /* the pictures of its haze, and how long each stands */, CRATE_STARS=2, CRATE_STAR_MS=50 /* and of its bits */ };
#define CRATE_KNOT_BLOOM .25f  /* the bloom gains of the original's textures (bloom_catalog.h), hazeorng */
#define CRATE_STAR_BLOOM 1.f   /* and part2 */
#define CRATE_STAR_HALF 1.54f   /* a star's card: half its height across its way, */
#define CRATE_STAR_BACK 4.4275f /* how far it reaches back along it */
#define CRATE_STAR_AHEAD 1.7325f /* and ahead, all in half-widths of the original's quad */
#define CRATE_STAR_GROW_MS 150.f /* its tail grows in over this long: all four start at one point, where their tails would lie on one another */
enum { SUPPLIES_LOW=7, SUPPLIES_HIGH=210 /* the blink's smallest and largest scale */, SUPPLIES_FRAMES=3, CRATES=4, CRATE_PARTS=16 };
typedef struct { uint32_t model,last_tick,first_frame,seed;int32_t origin[3],place[3];uint8_t used,still,sparks; } crate; /* origin: where it was released; place: where it is; still: frames it has stood there; sparks: those its release has thrown so far */
typedef struct { int32_t origin[3];float level;uint8_t palette; } crate_pool;
typedef struct { uint32_t model,last_tick,first_tick,seed;int32_t place[3];float path[2];uint16_t last_scale;uint8_t kind,used; } crate_part; /* place: where it was in the last picture; path: its way on the screen, right and up (0, 0: not known yet) */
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
    hit fires[HITS],old_fires[HITS];unsigned fire_count,old_fire_count;uint32_t fires_tick,old_fires_tick; /* the cards that stand together (fire_among) */
    uint8_t curve[256];  /* the Gamma Correction curve the palettes follow */
    int game;            /* this frame is a game frame */
    /* A bomblet or a DROPBOMB (kind: its GP_FX_*) whose body the engine is
     * drawing now: its fuse is drawn when the body is complete, so the body
     * does not cover it. */
    struct { int active;unsigned depth;uint32_t model,tick;int32_t origin[3];uint8_t kind; } after;
    uint64_t no_room;unsigned live_peak; /* pieces of the aftermath that found no room, and the most alive at once (trace) */
    blast blasts[BLASTS];unsigned blast_next;
    strike strikes[STRIKES];unsigned strike_next;
    close_hit close_hits[CLOSE_HITS];uint32_t close_serial; /* a missile's hits, each at its serial's place */
    /* The laser: its bolts in flight. The module's own palettes, raw and under the Gamma Correction level. */
    laser lasers[LASERS];unsigned laser_live,laser_serial;
    uint8_t own[OWN_PALETTES][256][3],own_adjusted[OWN_PALETTES][256][3];int own_built;
    epp_hit epp_hits[EPP_HITS];unsigned epp_hit_next; /* where EPP balls have struck lately */
    epp_wait epp_waits[EPP_WAITS];unsigned epp_wait_next; /* and those whose burn waits for its surface */
    uint32_t epp_step,epp_tick; /* counts the pictures of the game: a frame begins more than once in one, but its clock moves once */
    /* Cannon and laser world hits on the surface, and the frames counted for them. */
    anchor anchors[ANCHORS];uint32_t anchor_serial,frame;
    /* Craft engine jets (the engines, below): each node's size and detail version, the share of the glare
     * weight a glare layer writes (1 for every weapon), and the time spent on jets while tracing. */
    engine_node engine_nodes[ENGINE_NODES];
    float glare_scale;
    /* The stretch along Z of the layer being drawn (the engine jet's plume and core; 1 for everything else):
     * its own normals are those of the unstretched mesh, so their Z is divided by it and the view's Z multiplied. */
    float layer_stretch;
    uint64_t engine_ns;int engine_drawn;
    /* Set while an engine jet draws: its hot layers' glare gets its own rectangle (bloom_pass.inc), so the
     * weapons' glare is thresholded as before the engine work (21 December 2026, build 3). */
    int glare_engine;
    /* The rim fade of an engine jet's hot layers (core and nozzle; 0 for everything else): heat times
     * smoothstep(0, hot_rim, s), s the vertex's facing to the eye (21 December 2026, verdict 3). */
    float hot_rim;
    /* The PLASMA: its glows and rings on the screen, the glows of this frame, its lances, and what its hits left. */
    struct {
        plasma_spots glows,rings;uint8_t shown; /* shown: the picture they belong to is complete */
        plasma_spot wakes[PLASMA_SPOTS];unsigned wake_count;
        plasma_bead beads[PLASMA_SPOTS];unsigned bead_count;
        plasma_lance lances[PLASMA_LANCES];
        plasma_part parts[PLASMA_PARTS];
        plasma_hit hits[PLASMA_HITS];unsigned hit_next;
        plasma_hoop hoops[PLASMA_HOOPS];
    } plasma;
    /* The BEACONs, the crates that were dropped, and the haze and bits of their release. crate_depth: a crate's
     * model is being drawn, at this depth (0: none), crate_now which. light_yields: the lights put now give way
     * to others. The puffs and the pools of this frame wait for the whole world. */
    beacon beacons[BEACONS];
    beacon_puff beacon_puffs[BEACON_PUFFS],beacon_old[BEACON_PUFFS];unsigned beacon_puff_count,beacon_old_count;uint16_t beacon_births; /* old: the frame before's */
    crate crates[CRATES];crate_part crate_parts[CRATE_PARTS];
    crate_pool crate_pools[CRATES];unsigned crate_pool_count;
    unsigned crate_depth,crate_now;uint32_t crate_births;uint8_t light_yields;
    /* emit(): one_depth puts a whole layer at the depth of its middle. */
    int one_depth;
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
    memset(fx.close_hits,0,sizeof fx.close_hits);
    memset(fx.lasers,0,sizeof fx.lasers);fx.laser_live=0;
    memset(fx.epp_hits,0,sizeof fx.epp_hits);fx.epp_hit_next=0;
    memset(&fx.plasma,0,sizeof fx.plasma);
    memset(fx.beacons,0,sizeof fx.beacons);fx.beacon_puff_count=fx.beacon_old_count=0;memset(fx.crates,0,sizeof fx.crates);memset(fx.crate_parts,0,sizeof fx.crate_parts);
    memset(fx.epp_waits,0,sizeof fx.epp_waits);fx.epp_wait_next=0;
}
/* The module's own palettes: PALETTE_LASER, PALETTE_EPP and PALETTE_EPP_PULSE from their stops, PALETTE_FUSE and PALETTE_FUSE_BALL from the sparks' palette (mote). */
static void own_palette(void){
    if(fx.own_built)return;
    fx.own_built=1;
    for(unsigned id=0;id<STOP_PALETTES;id++)for(unsigned i=0,k=0;i<256;i++){
        const float at=(float)i/255.f;
        while(k+2<OWN_STOPS&&at>own_stops[id][k+1].at)k++;
        const float span=own_stops[id][k+1].at-own_stops[id][k].at,t=span>0?(at-own_stops[id][k].at)/span:0;
        for(unsigned c=0;c<3;c++){
            const float value=(float)own_stops[id][k].rgb[c]+((float)own_stops[id][k+1].rgb[c]-(float)own_stops[id][k].rgb[c])*(t<0?0:t>1?1:t);
            fx.own[id][i][c]=(uint8_t)(value+.5f);
        }
    }
    const unsigned knee=(unsigned)(DROPBOMB_THREAD_HEAT*255.f+.5f); /* the two fuse palettes are equal there */
    const uint8_t (*mote)[3]=gp_fx_palettes[GP_FX_PALETTE_MOTE],*first=mote[knee]; /* red is the largest of the three throughout */
    for(unsigned i=0;i<256;i++)for(unsigned c=0;c<3;c++){
        const float value=(float)first[c]*(float)mote[i][0]/(float)first[0];
        fx.own[PALETTE_FUSE-GP_FX_PALETTES][i][c]=(uint8_t)(value>255.f?255.f:value+.5f);
        fx.own[PALETTE_FUSE_BALL-GP_FX_PALETTES][i][c]=i>=knee?mote[i][c]:fx.own[PALETTE_FUSE-GP_FX_PALETTES][i][c];
    }
    memcpy(fx.own_adjusted,fx.own,sizeof fx.own);
}
/* A palette's colours under the game's Gamma Correction level. */
static const uint8_t (*palette_table(unsigned palette))[3]{
    const int raw=fx.gamma_level==10||!fx.gamma_level;
    if(palette>=GP_FX_PALETTES)return (raw?fx.own:fx.own_adjusted)[palette-GP_FX_PALETTES];
    return raw?gp_fx_palettes[palette]:fx.adjusted[palette];
}
static void engine_configure(void);
void gp_weapon_fx_configure(int level){
    fx.level=level<0?0:level>2?2:level;fx.enabled=fx.level>0;
    const char *t=getenv("GP_WEAPON_FX_TRACE");fx.trace=t?atoi(t):0;
    const char *d=getenv("GP_WEAPON_FX_DETAIL");
    fx.detail=d&&d[0]>='0'&&d[0]<'0'+GP_FX_DETAILS&&!d[1]?d[0]-'0':-1;
    gp_render_observe_suppressed(fx.trace>2?observe:NULL);
    gp_render_tagged_draws(flare_draw);
    own_palette();
    engine_configure();
    memset(fx.instances,0,sizeof fx.instances);
    memset(fx.particles,0,sizeof fx.particles);memset(fx.events,0,sizeof fx.events);
    memset(fx.anchors,0,sizeof fx.anchors);
    memset(fx.engine_nodes,0,sizeof fx.engine_nodes);fx.glare_scale=fx.layer_stretch=1.f;
    fx.live=fx.bead_count=fx.flame_count=fx.mote_count=fx.light_count=0;fx.aftermath_tick=0;
    flight_reset();fx.hit_count=fx.old_hit_count=fx.fire_count=fx.old_fire_count=0;fx.after.active=0;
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
    for(unsigned id=0;id<OWN_PALETTES;id++)for(unsigned i=0;i<256;i++)for(unsigned c=0;c<3;c++)fx.own_adjusted[id][i][c]=curve[fx.own[id][i][c]];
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
        flight_reset();fx.hit_count=fx.old_hit_count=fx.fire_count=fx.old_fire_count=0;
        memset(fx.anchors,0,sizeof fx.anchors);
        fx.aftermath_tick=tick;
    }
}
static void strike_sweep(uint32_t tick);
static void dropbomb_sweep(uint32_t tick);
static void epp_sweep(uint32_t tick);
static void epp_ends(void);
static void plasma_begin(void);
static void plasma_wakes(const placement *p,uint32_t tick);
static float plasma_wake_share(const placement *p,const float rel[3],float radius);
static void plasma_craft_lights(void);
static float close_weight(uint32_t serial);
static void beacon_ends(void);
static int ring_atlas_ready(void); /* ring_bands.inc */
static int card_atlas_ready(void); /* fire_cards.inc */
void gp_weapon_fx_frame_begin(int game_phase){
    release();fx.world_open=fx.game=!!game_phase;fx.depth=fx.effect_depth=fx.crate_depth=0;fx.after.active=0;fx.frame++;
    fx.view.ok=0;fx.bead_count=fx.flame_count=fx.mote_count=fx.light_count=fx.crate_pool_count=0;
    /* A picture's frame begins twice: the second time there are no puffs to keep (beacon_seed). */
    if(fx.beacon_puff_count){memcpy(fx.beacon_old,fx.beacon_puffs,sizeof fx.beacon_puffs);fx.beacon_old_count=fx.beacon_puff_count;fx.beacon_puff_count=0;}
    memcpy(fx.old_hits,fx.hits,sizeof fx.hits);fx.old_hit_count=fx.hit_count;fx.hit_count=0;
    if(fx.fire_count){memcpy(fx.old_fires,fx.fires,sizeof fx.fires);fx.old_fire_count=fx.fire_count;fx.old_fires_tick=fx.fires_tick;fx.fire_count=0;} /* as the puffs: a frame begins twice */
    plasma_begin();
    /* In the menus too, so that the atlases of the rings and the cards are up before play begins. */
    if(fx.enabled){gamma_update();(void)ring_atlas_ready();(void)card_atlas_ready();}
    if(game_phase&&fx.enabled)aftermath_clock();
    uint32_t tick=0;const int ticking=game_phase&&word(0x509e90,&tick),clock=ticking&&fx.enabled;
    if(ticking)gp_render_surface_clock(tick); /* the dome pulse (docs/SURFACE-SHADING.md#dome) */
    gp_surface_marks_frame_begin(game_phase&&fx.enabled,tick,clock);
    if(clock){strike_sweep(tick);dropbomb_sweep(tick);epp_sweep(tick);}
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
        fx.plasma.shown=1;
        epp_ends();
        plasma_craft_lights();
        beacon_ends();
        aftermath();
        gp_surface_marks_embers();
        if(fx.trace){
            clock_gettime(CLOCK_MONOTONIC,&t1);
            fx.traced_ns+=(uint64_t)((int64_t)(t1.tv_sec-t0.tv_sec)*1000000000+(t1.tv_nsec-t0.tv_nsec));
        }
    }
    if(fx.trace>1&&fx.world_open&&fx.enabled&&fx.view.ok){
        uint32_t tick=0;(void)word(0x509e90,&tick);
        for(unsigned i=0;i<CLOSE_HITS;i++){
            const close_hit *h=&fx.close_hits[i];
            if(!h->serial||tick<h->tick||tick-h->tick>3000)continue;
            float away=0;
            for(unsigned k=0;k<3;k++){const float d=(float)(h->origin[k]-fx.view.eye[k]);away+=d*d;}
            fprintf(stderr,"[weapon-fx-close] hit %u +%u ms eye %.0f dome %.0f weight %.4f\n",(unsigned)h->serial,(unsigned)(tick-h->tick),sqrtf(away),h->dome,close_weight(h->serial));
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
            fprintf(stderr," particles=%llu ribbons=%llu lights=%llu missiles=%llu flares=%llu level=%d",(unsigned long long)fx.stats.particles,
                    (unsigned long long)fx.stats.ribbons,(unsigned long long)fx.stats.lights,(unsigned long long)fx.stats.missiles,
                    (unsigned long long)fx.stats.flares,fx.level);
            /* The craft engine jets apart, so the figures above stay the weapons' own. */
            fprintf(stderr," engines=%llu engine-triangles=%llu engine-cpu=%.1f us each no-room=%llu\n",(unsigned long long)fx.stats.engines,
                    (unsigned long long)fx.stats.engine_triangles,fx.stats.engines?(double)fx.engine_ns/1000./(double)fx.stats.engines:0.,(unsigned long long)fx.no_room);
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
        it->born=tick;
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
static void batch_flush(void);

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
        float heat=lerp(h0[i],h1[i],mix);
        if(cold_is_black&&heat<.5f)continue;
        float fall=1;
        if(shade!=GP_FX_SHADE_FLAT){
            float n[3];
            float e[3]={p->eye[0]-v[0],p->eye[1]-v[1],p->eye[2]-v[2]};
            if(shade==GP_FX_SHADE_NORMAL){
                for(unsigned k=0;k<3;k++)n[k]=lerp(n0[i*3+k],n1[i*3+k],mix);
                /* A layer stretched along Z (the engine jet's plume): the exact normal of the stretched
                 * surface and the view in the same stretched space (the dot product is unchanged). */
                if(fx.layer_stretch>0&&fx.layer_stretch!=1.f){n[2]/=fx.layer_stretch;e[2]*=fx.layer_stretch;}
            }else{
                for(unsigned k=0;k<3;k++)n[k]=v[k]-layer->centre[k];
                if(shade==GP_FX_SHADE_AXIS)n[2]=0;
            }
            float dot=n[0]*e[0]+n[1]*e[1]+n[2]*e[2];
            if(within&&dot<0)dot=-dot;
            if(!(dot>0))continue;
            const float lengths=(n[0]*n[0]+n[1]*n[1]+n[2]*n[2])*(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
            if(!(lengths>0))continue;
            if(fx.hot_rim>0){
                /* An engine jet's hot layer falls to nothing at its silhouette (its facing to the eye, s). */
                float s=fabsf(dot)/sqrtf(lengths);s=s>=fx.hot_rim?1.f:s/fx.hot_rim;
                heat*=s*s*(3.f-2.f*s);
            }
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
    /* A glare share of 0 (the engines' at ENGINE_GLARE 0, verdict 6's fallback) leaves the layer as Low draws it. */
    const float emission=fx.level>1&&(layer->flags&GP_FX_LAYER_GLARE)&&fx.glare_scale>0.f?GP_RENDER_FX_GLARE_GAIN*fx.glare_scale:layer->bloom;
    if(fx.one_depth){
        gp_render_vertex middle;project(p,p->t,&middle);
        for(unsigned i=0;i<vertices;i++)fx.vertices[i].depth=middle.depth;
    }
    const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=emission,.glare_engine=fx.glare_engine&&emission>1};
    static const uint8_t fog[3]={0,0,0};
    if(!gp_render_draw_material(&material,0,fx.vertices,vertices,fx.indices,indices,1.f,fog))return 0;
    fx.stats.triangles+=indices/3;
    return 1;
}

#include "fire_cards.inc"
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
static void epp_surface(uint32_t seed,const double point[3]);
void gp_weapon_fx_hit_surface(uint32_t seed,unsigned kind,int found,const double point[3]){
    if(kind==GP_MARK_MISSILE){strike_glow(seed,found?point:NULL);return;}
    if(kind==GP_MARK_SCORCH){epp_surface(seed,found?point:NULL);return;}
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
/* Nothing of a ball this large round a point (relative to the eye) can be on the screen: it is behind the near plane,
 * beyond the far one or past one side. */
static int off_screen(const placement *p,const float rel[3],float reach){
    const float ex=p->focal_x*.5f,ey=p->focal_y*.5f,wx=p->origin_x+2.f,wy=p->origin_y+2.f;
    float cam[3],z2=0,side[4]={0,0,0,0};
    to_camera(p,rel,cam);
    for(unsigned k=0;k<3;k++){
        const float x=p->a[3*k]*ex,y=p->a[3*k+1]*ey,z=p->a[3*k+2],zx=z*wx,zy=z*wy;
        z2+=z*z;side[0]+=(x-zx)*(x-zx);side[1]+=(x+zx)*(x+zx);side[2]+=(y-zy)*(y-zy);side[3]+=(y+zy)*(y+zy);
    }
    const float x=cam[0]*ex,y=cam[1]*ey,zx=cam[2]*wx,zy=cam[2]*wy,deep=reach*sqrtf(z2);
    return cam[2]+deep<p->near_z||cam[2]-deep>p->far_z||x-zx>reach*sqrtf(side[0])||-x-zx>reach*sqrtf(side[1])||
        y-zy>reach*sqrtf(side[2])||-y-zy>reach*sqrtf(side[3]);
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
 * plane, with its colours, and added to the batch as a fan. One that lies
 * wholly past one side of the screen is left out. */
static void batch_polygon(const placement *p,const corner *in,unsigned n,float bloom){
    corner out[6];unsigned used=0,lit=0,beyond=0,past[4]={0,0,0,0};
    for(unsigned k=0;k<n;k++){
        const float *c=in[k].cam,x=c[0]*p->focal_x*.5f,y=c[1]*p->focal_y*.5f,wide=c[2]*(p->origin_x+2.f),high=c[2]*(p->origin_y+2.f);
        lit|=in[k].rgb[0]|in[k].rgb[1]|in[k].rgb[2];beyond+=c[2]>p->far_z;
        past[0]+=x>wide;past[1]+=-x>wide;past[2]+=y>high;past[3]+=-y>high;
    }
    if(!lit||beyond==n||past[0]==n||past[1]==n||past[2]==n||past[3]==n)return;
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
static float near_part(const placement *p,const float rel[3],float half_width,float from,float span){
    const float d=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
    if(!(d>1.f)||!(p->origin_y>0))return 0;
    const float f=(p->focal_x*.5f*half_width/d/(2.f*p->origin_y)-from)/span;
    return f<=0?1.f:f>=1?0.f:1.f-f*f*(3.f-2.f*f);
}
static float near_keep(const placement *p,const float rel[3],float half_width){return near_part(p,rel,half_width,.05f,.13f);}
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
static float epp_flicker(uint32_t seed,uint32_t tick,float depth);
static float ring_weight(float half_pixels,float screen_half_height);
#include "ring_bands.inc"
#define FLAME_GLOW 2.4f     /* a fire on the ground: half the width of its card, against its size */
#define FLAME_CARD_LEVEL .6f /* the light of its card and of a wisp's (ground_card), */
#define FLAME_CARD_BLOOM 1.f /* their bloom gain at every level: the fires' cards have it at Low, so they share a draw */
#define FLAME_CARD_LIFT .7f  /* and how far a fire's stands off the surface, in halves of its width */
#define FLAME_REACH 5.9f     /* nothing of a ground fire, card (at its largest and narrowest) or tongue, is further from its foot, against its size */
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
/* A soft disc across the direction n: its colour in the middle, black at the rim. torn: the rim's points stand unevenly,
 * .8 to 1.2 of the radius out, by the seed. */
#define TORN_FROM .8f
#define TORN_MORE .4f
#define TORN_TURN .6f
#define PATCH_HEAT .45f      /* a hot patch round a bomb's crater: heat on the ground, dull orange-red. Where on the fire's colours it starts, */
#define PATCH_LEVEL .5f      /* and its light */
static void draw_fan(const placement *p,const float centre[3],const float n[3],float radius,const uint8_t rgb[3],unsigned sides,float bloom,int torn,uint32_t seed){
    if(off_screen(p,centre,torn?radius*(TORN_FROM+TORN_MORE):radius))return;
    const float helper[3]={fabsf(n[1])<.9f?0.f:1.f,fabsf(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    corner c[3];to_camera(p,centre,c[0].cam);memcpy(c[0].rgb,rgb,3);
    memset(c[1].rgb,0,3);memset(c[2].rgb,0,3);
    float previous[3]={0,0,0};
    for(unsigned k=0;k<=sides;k++){
        const unsigned i=k%sides;
        const float a=6.2831853f*(torn?(float)i+TORN_TURN*(unit(seed+2u*i)-.5f):(float)i)/(float)sides,out=torn?radius*(TORN_FROM+TORN_MORE*unit(seed+2u*i+1u)):radius;
        const float ca=cosf(a)*out,sa=sinf(a)*out;
        const float at[3]={centre[0]+u[0]*ca+v[0]*sa,centre[1]+u[1]*ca+v[1]*sa,centre[2]+u[2]*ca+v[2]*sa};
        float cam[3];to_camera(p,at,cam);
        if(k){memcpy(c[1].cam,previous,sizeof previous);memcpy(c[2].cam,cam,sizeof cam);batch_polygon(p,c,3,bloom);}
        memcpy(previous,cam,sizeof cam);
    }
}
static void draw_disc(const placement *p,const float centre[3],const float n[3],float radius,const uint8_t rgb[3],unsigned sides,float bloom){
    draw_fan(p,centre,n,radius,rgb,sides,bloom,0,0);
}
static void draw_torn(const placement *p,const float centre[3],const float n[3],float radius,const uint8_t rgb[3],unsigned sides,float bloom,uint32_t seed){
    draw_fan(p,centre,n,radius,rgb,sides,bloom,1,seed);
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
        if(!q->kind){memset(q,0,sizeof *q);if(++fx.live>fx.live_peak)fx.live_peak=fx.live;fx.stats.particles++;return q;}
    }
    fx.no_room++;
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
    strike *e=NULL;
    for(unsigned i=0;i<STRIKES&&!e;i++)if(fx.strikes[i].kind==STRIKE_EXPLOSION&&fx.strikes[i].pairs&&fx.strikes[i].seed==seed)e=&fx.strikes[i];
    if(!e)return;
    if(!point){
        if(fx.trace)fprintf(stderr,"[weapon-fx] missile strike at %d %d %d finds no surface; its glow stays where it started\n",e->origin[0],e->origin[1],e->origin[2]);
        return;
    }
    const float lift=GP_MARK_EXPLOSION_LIFT*e->size;
    e->found=1;memcpy(e->point,point,sizeof e->point); /* (close_ground) */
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
static void trail_length(const placement *p,const int32_t a[3],const int32_t b[3],float age_a,float age_b,float size,unsigned palette,unsigned start,int slim){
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
    if(slim){draw_ribbon(p,ra,rb,thin(p,ra,size*(.24f+.36f*age_a)),thin(p,rb,size*(.24f+.36f*age_b)),ca,cb);return;}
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
        trail_length(p,w->origin,o->origin,(float)age/(float)life,(float)(tick-o->born)/(float)life,w->size,w->palette,w->heat,w->slim);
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
/* A PLASMA's lance as one line (see the PLASMA): its glows of this frame, in
 * their order along it, joined by a soft sheath and a hot line inside it.
 * Both follow each glow's size in width and light, so the lance thins and goes
 * out as the engine shrinks its glows, and both taper off over its two ends.
 * Where a length passes close to the camera it is drawn in
 * short pieces, for the sheath fades and the line is held thin by the
 * distance of each. */
static void plasma_lines(const placement *p,uint32_t tick){
    const unsigned n=fx.plasma.bead_count;
    if(n<2)return;
    uint8_t order[PLASMA_SPOTS];float along[PLASMA_SPOTS];
    for(unsigned i=0;i<n;i++){
        const plasma_bead *b=&fx.plasma.beads[i];const plasma_lance *l=&fx.plasma.lances[b->lance];
        along[i]=0;
        for(unsigned k=0;k<3;k++)along[i]+=(float)(b->origin[k]-l->origin[k])*l->axis[k];
        unsigned j=i;
        for(;j;j--){
            const unsigned o=order[j-1];const uint8_t lance=fx.plasma.beads[o].lance;
            if(lance<b->lance||(lance==b->lance&&along[o]<=along[i]))break;
            order[j]=order[j-1];
        }
        order[j]=(uint8_t)i;
    }
    for(unsigned x=1,first=0;x<n;x++){
        const plasma_bead *a=&fx.plasma.beads[order[x-1]],*b=&fx.plasma.beads[order[x]];
        if(a->lance!=b->lance){first=x;continue;}
        unsigned last=x;
        while(last+1<n&&fx.plasma.beads[order[last+1]].lance==a->lance)last++;
        float ra[3],d[3],length2=0,s=0;
        for(unsigned k=0;k<3;k++){ra[k]=(float)(a->origin[k]-fx.view.eye[k]);d[k]=(float)(b->origin[k]-a->origin[k]);length2+=d[k]*d[k];s-=ra[k]*d[k];}
        if(!(length2>1.f)||length2>RIBBON_REACH*RIBBON_REACH)continue;
        s/=length2;s=s<0?0:s>1?1:s;
        float near2=0;
        for(unsigned k=0;k<3;k++){const float at=ra[k]+d[k]*s;near2+=at*at;}
        /* Cut where a taper is whole, too, or where the two of a short lance meet. */
        const unsigned pieces=near2<9.f*length2?8:1;
        const float here=along[order[x-1]],there=along[order[x]],from_end=along[order[first]],to_end=along[order[last]];
        const int meet=to_end-from_end<2.f*PLASMA_END_TAPER;
        const float whole[2]={meet?(from_end+to_end)*.5f:from_end+PLASMA_END_TAPER,to_end-PLASMA_END_TAPER};
        float cut[11];unsigned cuts=0;
        for(unsigned i=0;i<=pieces;i++)cut[cuts++]=(float)i/(float)pieces;
        for(unsigned e=0;e<(meet?1u:2u);e++){
            const float t=there>here?(whole[e]-here)/(there-here):0;
            if(!(t>.001f&&t<.999f))continue;
            unsigned j=cuts++;
            for(;cut[j-1]>t;j--)cut[j]=cut[j-1];
            cut[j]=t;
        }
        const float flicker=epp_flicker(fx.plasma.lances[a->lance].seed,tick,1.f);
        float from[3],line=0,sheath=0;uint8_t cl[3],cs[3];
        for(unsigned i=0;i<cuts;i++){
            const float t=cut[i],radius=lerp(a->radius,b->radius,t),scale=lerp(a->scale,b->scale,t),at[3]={ra[0]+d[0]*t,ra[1]+d[1]*t,ra[2]+d[2]*t};
            const float place=lerp(here,there,t),out=(place-from_end<to_end-place?place-from_end:to_end-place)/PLASMA_END_TAPER,left=out<0?0:out>1?1.f:out;
            uint8_t nl[3],ns[3];
            const float wide=PLASMA_SHEATH_W*radius,narrow=left*thin(p,at,PLASMA_LINE_W*radius);
            colour_at(GP_FX_PALETTE_GLOW_PINK,PLASMA_SHEATH_HEAT,PLASMA_SHEATH_GAIN*left*(scale<PLASMA_SHEATH_FULL?scale/PLASMA_SHEATH_FULL:1.f)*flicker*near_keep(p,at,wide),ns);
            colour_at(GP_FX_PALETTE_GLOW_PINK,PLASMA_LINE_HEAT,PLASMA_LINE_GAIN*left*(scale<PLASMA_LINE_FULL?scale/PLASMA_LINE_FULL:1.f),nl);
            if(i){
                if(cs[0]|cs[1]|cs[2]|ns[0]|ns[1]|ns[2])draw_ribbon(p,from,at,sheath,wide*left,cs,ns);
                draw_ribbon(p,from,at,line,narrow,cl,nl);
            }
            memcpy(from,at,sizeof from);line=narrow;sheath=wide*left;memcpy(cl,nl,3);memcpy(cs,ns,3);
        }
    }
}
/* Standing: how much nearer to the eye something of this radius round a BEACON is drawn, as a share of its distance. */
static float beacon_nearer(float radius,float distance){
    const float nearer=distance>1.f?BEACON_PULL*radius/distance:0.f;
    return nearer<BEACON_PULL_MOST?nearer:BEACON_PULL_MOST;
}
/* Move what is alive by the game clock and draw it. */
/* How much of the close rules a missile's hit takes in this picture (see the missile's hit close to the camera). */
static float close_weight(uint32_t serial){
    const close_hit *h=&fx.close_hits[serial%CLOSE_HITS];
    if(!serial||h->serial!=serial||!fx.view.ok)return 0;
    const float size=h->dome>0?h->dome:CLOSE_UNDOMED;
    float away=0;
    for(unsigned k=0;k<3;k++){const float d=(float)(h->origin[k]-fx.view.eye[k]);away+=d*d;}
    const float q=sqrtf(away)/size;
    if(!(q<CLOSE_NONE))return 0;
    if(q<=CLOSE_FULL)return 1.f;
    const float f=(CLOSE_NONE-q)/(CLOSE_NONE-CLOSE_FULL);
    return f*f*(3.f-2.f*f);
}
/* What is left at that weight of something that keeps this much close to the camera. */
static float close_keep(float keep,float weight){return 1.f-(1.f-keep)*weight;}
/* A missile's hit whose surface is known, or NULL: the surface its first afterglow was found to lie on (strike_glow). */
static const close_hit *close_ground(uint32_t serial){
    close_hit *h=&fx.close_hits[serial%CLOSE_HITS];
    if(!serial||h->serial!=serial)return NULL;
    if(!h->laid&&h->glows)for(unsigned i=0;i<STRIKES;i++){
        const strike *e=&fx.strikes[i];
        if(e->kind!=STRIKE_EXPLOSION||!e->found||e->seed!=h->glow)continue;
        memcpy(h->normal,e->normal,sizeof h->normal);memcpy(h->point,e->point,sizeof h->point);
        for(unsigned k=0;k<3;k++)h->place[k]=e->point[k]+(double)e->normal[k]*GP_MARK_EXPLOSION_LIFT*e->size;
        h->laid=1;break;
    }
    return h->laid?h:NULL;
}
/* An afterglow of a missile's hit close to the camera: it lies on the surface
 * round the scorch, dimmer, and no wider on the screen than CLOSE_GLOW_WIDE.
 * The last puff of the hit's column leaves a second one, thousands of units
 * out from the wall, which right at the camera was a veil over the picture:
 * it is drawn where the first is. Where no surface was found the first is not
 * drawn, since a wall along the view would cut it, and the second faces the
 * eye and stands its own radius nearer to it, so that a wall within 45
 * degrees of square on cannot; that much smaller, it looks as large as where
 * it was. */
static void close_glow(const placement *p,const particle *q,const float rel[3],float radius,float age,float weight){
    const close_hit *ground=close_ground(q->close);
    const int first=q->seed==fx.close_hits[q->close%CLOSE_HITS].glow,lies=q->soft==2||(ground&&!first);
    const float *normal=q->soft==2?q->normal:ground?ground->normal:NULL;
    float level=close_keep(CLOSE_GLOW,weight),from[3]={rel[0],rel[1],rel[2]};
    if(lies&&q->soft!=2)for(unsigned k=0;k<3;k++)from[k]+=weight*(float)(ground->place[k]-q->pos[k]);
    if(!lies&&first)level*=close_keep(CLOSE_NOSURF_FIRST,weight);
    float toward[3]={-from[0],-from[1],-from[2]};
    const float distance=normalise(toward);
    if(distance<1e-6f||!(level>0))return;
    const float across=sqrtf(p->a[0]*p->a[0]+p->a[3]*p->a[3]+p->a[6]*p->a[6]); /* the camera's matrix carries the field of view */
    const float share=p->focal_x*.5f*across*radius/distance/(2.f*p->origin_y);
    const float wide=radius*(1.f-weight)+weight*(share>CLOSE_GLOW_WIDE?radius*CLOSE_GLOW_WIDE/share:radius);
    uint8_t hot[3];
    if(lies){
        /* The second has faced the eye until now, whatever its size: it lies down with the weight alone. */
        const float flat=q->soft==2?ring_weight(p->focal_x*.5f*radius/distance,p->origin_y):0.f,low=flat>weight?flat:weight,up=(1.f-flat)*(1.f-weight);
        const float facing=-(normal[0]*from[0]+normal[1]*from[1]+normal[2]*from[2]);
        if(facing>0){
            const float lift=16.f+distance*.0005f,centre[3]={from[0]+normal[0]*lift,from[1]+normal[1]*lift,from[2]+normal[2]*lift};
            colour_at(q->palette,q->heat*sinf(3.14159265f*age),level*low*BLAST_GLOW_FLAT,hot);
            draw_disc(p,centre,normal,wide,hot,16,.25f);
        }
        if(!(up>0))return;
        colour_at(q->palette,q->heat*sinf(3.14159265f*age),level*up,hot);
        draw_disc(p,from,toward,wide,hot,14,.25f);
        return;
    }
    const float drawn=wide/(1.f+weight*wide/distance),left=1.f-weight*drawn/distance,at[3]={from[0]*left,from[1]*left,from[2]*left};
    colour_at(q->palette,q->heat*sinf(3.14159265f*age),level,hot);
    draw_disc(p,at,toward,drawn,hot,14,.25f);
}
/* A torn card for a fire a bomb leaves on the ground, or for a wisp: the late pictures of two of the explosions' fires, a
 * torn tongue (2klam) and a ragged clump (4klam), one alone or two as one becomes the next. They cool by themselves, so no
 * palette is read. Each has its own by its seed: which of the two, where in its pictures it starts, and with that its
 * pace, how large, wide, tall and bright it is, its turn and its side. age: 0 to 1. */
static void ground_card(const double at[3],float half,float age,float level,uint32_t seed,int wisp){
    const int32_t place[3]={(int32_t)lrint(at[0]),(int32_t)lrint(at[1]),(int32_t)lrint(at[2])};
    const int tongue=unit(seed+11u)<.5f;
    const float from=(tongue?8.f:6.f)+3.f*unit(seed+12u)+(wisp?2.f:0.f),moment=from+(15.f-from)*age,picture=moment<14.999f?moment:14.999f;const int a=(int)picture;
    const float size=wisp?1.f:.8f+.4f*unit(seed+13u),wide=.78f+.44f*unit(seed+14u),light=level*(.8f+.4f*unit(seed+15u));
    const part_card card={.first=tongue?GP_FX_CARD_2KLAM:GP_FX_CARD_4KLAM,.parts=1,.a=a,.b=a+1,.t=picture-(float)a,.half=half*size,.wide=wide,.tall=2.f-wide,
        .turn=unit(seed)*6.2831853f,.mirror=unit(seed+16u)<.5f,.level=light<1.f?light:1.f,.bloom=FLAME_CARD_BLOOM};
    (void)part_card_draw(place,&card);
}
static void aftermath(void){
    uint32_t tick=0;
    if(!word(0x509e90,&tick))return;
    const uint32_t elapsed=tick<fx.aftermath_tick?0:tick-fx.aftermath_tick;
    fx.aftermath_tick=tick;
    if(!fx.live&&!fx.mote_count&&!fx.wake_live&&!fx.laser_live&&fx.plasma.bead_count<2&&!(fx.bead_count>1||(fx.bead_count&&fx.flame_count)))return;
    const int visible=fx.view.ok||view_read(&fx.view);
    placement p;
    if(visible){world_placement(&fx.view,&p);plasma_wakes(&p,tick);}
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
            const float floor_length=q->size*(q->soft==6?EPP_CRACKLE_LONG:3.f),length=speed*stretch>floor_length?speed*stretch:floor_length;
            colour_at(q->palette,heat,1.f,hot);colour_at(q->palette,heat*.3f,1.f,cold);
            float width=q->size*(1.f-.4f*age);
            if(q->soft){
                const float keep=near_keep(&p,rel,length*.5f>q->size?length*.5f:q->size);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                if(q->soft==2||q->soft==6)width=thin(&p,rel,width);
            }
            const float close=q->close?close_weight(q->close):0.f;
            if(close>0){
                /* A missile's hit close to the camera: its loose pieces fade right at it and stay thin. */
                const float keep=close_keep(near_keep(&p,rel,length*.5f>q->size?length*.5f:q->size),close);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                width+=(thin(&p,rel,width)-width)*close;
            }
            draw_streak(&p,rel,dir,length,width,hot,cold,1.f);
        }else if(q->kind==P_HOTSPOT){
            /* Seen only from in front of the surface, and lifted off it by more
             * than the depth buffer can confuse at that distance. */
            const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
            if(!(facing>0))continue;
            const float distance=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=16.f+distance*.0005f;
            const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
            if(q->soft==3||q->soft==6){
                /* A laser's scar (and a PLASMA's, in pink): three soft discs on the surface, each further
                 * up the haze's colours, so that it is dull red after one hit
                 * and red around orange around gold once a stream has stayed
                 * on it. It simmers, cools from its heart outward and, at
                 * medium, lights what is around it. Large on the screen it is
                 * taken back (LASER_SCAR_CLOSE). */
                const float t=(float)(tick%8192),simmer=.9f+.1f*sinf(t*.027f+unit(q->seed)*6.2831853f)*sinf(t*.011f+1.7f);
                const float cool=powf(1.f-age,1.4f)*simmer;
                const int pink=q->soft==6;
                const float keep=(pink?PLASMA_SCAR_GAIN:LASER_SCAR_GAIN)*(1.f-(pink?PLASMA_SCAR_CLOSE:LASER_SCAR_CLOSE)*crowd_weight(p.focal_x*.5f*q->size/distance,p.origin_y));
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
                    light_at(&p,cam,q->light,q->palette,pink?.81f:.62f,(pink?PLASMA_SCAR_LIGHT:LASER_SCAR_LIGHT)*q->heat*cool);
                }
                continue;
            }
            if(q->soft==4){
                /* A DROPBOMB's crater keeps its heat while the engine's white
                 * screen is thick and only then cools, by the same law, to
                 * the end of its life. Large on the screen it is taken back
                 * (ring_weight). At medium it lights what is around it from
                 * DROPBOMB_CAST_AT, less as it cools, until nothing. */
                const float since=(float)age_ms-(float)q->hold,cool=since>0?since/((float)q->life-(float)q->hold):0.f;
                const float radius=q->size*(1.f-.25f*cool);
                const float keep=1.f-DROPBOMB_CLOSE*ring_weight(p.focal_x*.5f*radius/distance,p.origin_y);
                const float warm=powf(1.f-cool,1.5f); /* what is left of its heat: its light follows that too */
                colour_at(q->palette,q->heat*warm,(q->torn?PATCH_LEVEL:.9f)*keep,hot);
                if(q->torn)draw_torn(&p,centre,q->normal,radius,hot,10,.25f,q->seed);
                else draw_disc(&p,centre,q->normal,radius,hot,q->light>0?16:10,.25f);
                const float lit=since-(DROPBOMB_CAST_AT-DROPBOMB_SCORCH_HOLD);
                if(q->light>0&&lit>=0&&lit<DROPBOMB_CAST_MS){
                    const float up=q->light*.12f,at[3]={rel[0]+q->normal[0]*up,rel[1]+q->normal[1]*up,rel[2]+q->normal[2]*up};
                    float cam[3];to_camera(&p,at,cam);
                    const float t=(float)(tick%8192);
                    light_at(&p,cam,q->light,q->palette,.55f,q->cast*warm*(1.f-lit/DROPBOMB_CAST_MS)*(.85f+.15f*sinf(t*.023f)*sinf(t*.0091f+1.3f)));
                }
                continue;
            }
            if(q->soft==5){
                /* An EPP's burn: a dark violet mark and the hot heart in it.
                 * Both lose EPP_CLOSE where they are large on the screen. At
                 * medium it lights what is around it, for the heart's heat, as
                 * the light of the hit itself goes. */
                const float shrink=1.f-.25f*age,radius=q->size*shrink,wide=EPP_MARK_R*EPP_HZ*shrink,heat=q->heat*powf(1.f-age,EPP_BURN_POW);
                const float mark=(EPP_MARK<EPP_MARK_MOST?EPP_MARK:EPP_MARK_MOST)*(1.f-age);
                colour_at(q->palette,mark,1.f-EPP_CLOSE*crowd_weight(p.focal_x*.5f*wide/distance,p.origin_y),hot);
                draw_disc(&p,centre,q->normal,wide,hot,16,.25f);
                colour_at(q->palette,heat,EPP_BURN*(1.f-EPP_CLOSE*crowd_weight(p.focal_x*.5f*radius/distance,p.origin_y)),hot);
                draw_disc(&p,centre,q->normal,radius,hot,16,.25f);
                const float up=q->light*.12f,at[3]={rel[0]+q->normal[0]*up,rel[1]+q->normal[1]*up,rel[2]+q->normal[2]*up};
                float cam[3];to_camera(&p,at,cam);
                light_at(&p,cam,q->light,q->palette,.69f,EPP_BURN_LIGHT*heat*(age_ms<q->hold?(float)age_ms/(float)q->hold:1.f));
                continue;
            }
            if(q->soft==7){
                /* A spot of its rim. */
                colour_at(q->palette,q->heat*(1.f-age),1.f,hot);
                draw_disc(&p,centre,q->normal,q->size*(1.f-.25f*age),hot,10,.25f);
                continue;
            }
            colour_at(q->palette,q->heat*powf(1.f-age,1.5f),q->torn?PATCH_LEVEL:.9f,hot);
            if(q->torn)draw_torn(&p,centre,q->normal,q->size*(1.f-.25f*age),hot,10,.25f,q->seed);
            else draw_disc(&p,centre,q->normal,q->size*(1.f-.25f*age),hot,q->light>0?16:10,.25f);
            if(q->light>0){
                /* A bomb's scorch lights what is around it while it cools (medium),
                 * from a little above the surface, unsteadily as its fires burn. */
                const float up=q->light*.12f,at[3]={rel[0]+q->normal[0]*up,rel[1]+q->normal[1]*up,rel[2]+q->normal[2]*up};
                float cam[3];to_camera(&p,at,cam);
                const float t=(float)(tick%8192);
                light_at(&p,cam,q->light,q->palette,.55f,SCORCH_LIGHT*powf(1.f-age,1.5f)*(.85f+.15f*sinf(t*.023f)*sinf(t*.0091f+1.3f)));
            }
        }else if(q->kind==P_FLAME){
            /* A fire left burning on the ground where a bomb went off: a torn
             * card that stands over it and cools through its pictures
             * (ground_card), and three tongues that lick up from the surface,
             * hot at the foot. It comes up in a moment, burns down and
             * gutters out. */
            const float distance=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=20.f+distance*.0006f;
            if(off_screen(&p,rel,q->size*FLAME_REACH+lift))continue;
            const float t=(float)(tick%8192),phase=unit(q->seed)*6.2831853f;
            const float burn=powf(1.f-age,.6f)*(age_ms<160?(float)age_ms/160.f:1.f);
            const float flicker=.5f+.5f*sinf(t*.031f+phase)*sinf(t*.0127f+2.3f*phase);
            const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
            const float level=q->level>0?q->level:1.f; /* a DROPBOMB's end fires have more */
            if(facing>0){
                if(cards.art.texture){
                    const float half=q->size*FLAME_GLOW,up=lift+FLAME_CARD_LIFT*half,light=FLAME_CARD_LEVEL*level;
                    const double at[3]={q->pos[0]+q->normal[0]*up,q->pos[1]+q->normal[1]*up,q->pos[2]+q->normal[2]*up};
                    ground_card(at,half,age,
                        (light<1.f?light:1.f)*(.75f+.25f*flicker)*(age_ms<160?(float)age_ms/160.f:1.f)*near_keep(&p,rel,half),q->seed,0);
                }else{
                    const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
                    colour_at(q->palette,q->heat*.55f*sqrtf(burn)*(.75f+.25f*flicker),.9f*level,hot);
                    draw_disc(&p,centre,q->normal,q->size*FLAME_GLOW,hot,10,.25f);
                    colour_at(q->palette,q->heat*sqrtf(burn)*(.7f+.3f*flicker),level,hot);
                    draw_disc(&p,centre,q->normal,q->size*.8f*(.8f+.2f*flicker),hot,8,.6f);
                }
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
            /* A small flame left burning where a bomb went off, a torn card
             * as the ground fires' (ground_card): it flickers, rises a little,
             * shrinks and gutters out. */
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            if(normalise(toward)<1e-6f)continue;
            const float t=(float)(tick%8192),phase=unit(q->seed)*6.2831853f;
            const float flicker=.5f+.5f*sinf(t*.031f+phase)*sinf(t*.0127f+2.3f*phase);
            const float light=FLAME_CARD_LEVEL*(.62f+.38f*flicker);
            if(q->soft==4){
                /* A DROPBOMB's wisp: it comes up off the crater in a moment,
                 * rises at one speed, widens as it goes and dies away. */
                const float radius=q->size*(1.f+(DROPBOMB_WISP_TO/DROPBOMB_WISP_FROM-1.f)*age);
                const float keep=q->level*near_keep(&p,rel,radius)*(age_ms<160?(float)age_ms/160.f:1.f);
                if(!(keep>0))continue;
                if(cards.art.texture){ground_card(q->pos,radius,age,light*keep,q->seed,1);continue;}
                colour_at(q->palette,q->heat*powf(1.f-age,.5f)*(.62f+.38f*flicker),keep,hot);
                draw_disc(&p,rel,toward,radius,hot,12,.25f);
                continue;
            }
            const float radius=q->size*(1.f-.4f*age)*(.82f+.18f*flicker);
            if(cards.art.texture){ground_card(q->pos,radius,age,light,q->seed,1);continue;}
            colour_at(q->palette,q->heat*powf(1.f-age,.5f)*(.62f+.38f*flicker),1.f,hot);
            draw_disc(&p,rel,toward,radius,hot,12,.25f);
        }else{
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            const float distance=normalise(toward);
            if(distance<1e-6f)continue;
            const float radius=q->size*(.85f+.35f*age);
            const float close=q->close?close_weight(q->close):0.f;
            if(close>0&&(!q->soft||q->soft==2)){close_glow(&p,q,rel,radius,age,close);continue;}
            if(q->soft==7){
                /* What a BEACON leaves: near its brightest at once, then only fading, and of one size. */
                const float keep=near_keep(&p,rel,q->size);
                if(!(keep>0))continue;
                const float left=1.f-q->level*beacon_nearer(q->size,distance),at[3]={rel[0]*left,rel[1]*left,rel[2]*left}; /* level: 1 where it stood */
                colour_at(q->palette,q->heat*sinf(3.14159265f*(BEACON_AFTER_FROM+(1.f-BEACON_AFTER_FROM)*age)),keep,hot);
                draw_disc(&p,at,toward,q->size*left,hot,14,.25f);
                continue;
            }
            colour_at(q->palette,q->heat*sinf(3.14159265f*age),1.f,hot);
            if(q->soft==5){
                /* An EPP's glow lies on the surface round its burn, and is taken back as that is. */
                const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
                if(!(facing>0))continue;
                const float lift=16.f+distance*.0005f;
                const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
                colour_at(q->palette,q->heat*sinf(3.14159265f*age),1.f-EPP_CLOSE*crowd_weight(p.focal_x*.5f*q->size/distance,p.origin_y),hot);
                draw_disc(&p,centre,q->normal,q->size,hot,16,.25f);
                continue;
            }
            if(q->soft==4){
                /* A DROPBOMB's glow lies on the surface at every distance, and
                 * is taken back where it is large on the screen. */
                const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
                const float keep=q->level*(1.f-DROPBOMB_CLOSE*ring_weight(p.focal_x*.5f*radius/distance,p.origin_y));
                if(!(facing>0)||!(keep>0))continue;
                const float lift=16.f+distance*.0005f;
                const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
                colour_at(q->palette,q->heat*sinf(3.14159265f*age),keep,hot);
                draw_disc(&p,centre,q->normal,radius,hot,16,.25f);
                continue;
            }
            if(q->soft==6){
                /* A glow of a PLASMA's wake: it only fades, shares its light with
                 * those behind it, and is gone where it would be large on the screen. */
                const float keep=powf(1.f-age,PLASMA_WAKE_POW)*near_keep(&p,rel,q->size)*plasma_wake_share(&p,rel,q->size);
                if(!(keep>0))continue;
                colour_at(q->palette,q->heat,keep,hot);
                draw_disc(&p,rel,toward,q->size,hot,14,.25f);
                continue;
            }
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
            if(m->close>0){
                /* The same for a bit of a missile's larger explosion, as much as its hit's weight says. */
                const float keep=close_keep(near_keep(&p,rel,length*.5f>m->size?length*.5f:m->size),m->close);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);width+=(thin(&p,rel,width)-width)*m->close;
            }
            draw_streak(&p,rel,dir,length,width,hot,cold,1.f);
            fx.stats.ribbons++;
        }
        ribbon(&p);
    }
    trail(&p,tick,visible);
    laser_threads(&p,tick,visible);
    if(visible)plasma_lines(&p,tick);
    batch_flush();
}
/* ---------------------------------------------------------------- lights --
 * Medium: what each effect casts on the world around it. Collected while the
 * world is drawn, in the effect's camera space, and handed to the renderer
 * after the opaque world is complete (docs/WEAPON-EFFECTS.md#cast-light). */
static void light_put(const placement *p,const float cam[3],float radius,const float rgb[3]){
    light l;
    memcpy(l.cam,cam,sizeof l.cam);
    if(l.cam[2]+radius<p->near_z||l.cam[2]-radius>p->far_z)return;
    memcpy(l.rgb,rgb,sizeof l.rgb);
    l.radius=radius;l.score=0;l.yields=fx.light_yields;
    /* Several shapes of one hit stand in the same place: one light for them. */
    for(unsigned i=0;i<fx.light_count;i++){
        light *o=&fx.lights[i];
        const float d[3]={l.cam[0]-o->cam[0],l.cam[1]-o->cam[1],l.cam[2]-o->cam[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>radius*radius*.09f||o->radius>radius*2.f||radius>o->radius*2.f)continue;
        for(unsigned q=0;q<3;q++){const float both=o->rgb[q]>l.rgb[q]?o->rgb[q]+l.rgb[q]*.3f:l.rgb[q]+o->rgb[q]*.3f;o->rgb[q]=both;}
        if(radius>o->radius)o->radius=radius;
        o->yields&=l.yields;
        return;
    }
    if(fx.light_count<LIGHTS)fx.lights[fx.light_count++]=l;
    else if(!l.yields)for(unsigned i=0;i<LIGHTS;i++)if(fx.lights[i].yields){fx.lights[i]=l;break;}
}
static void light_at(const placement *p,const float cam[3],float radius,unsigned palette,float heat,float intensity){
    if(fx.level<2||!(intensity>.02f)||!(radius>1.f))return;
    uint8_t c[3];colour_at(palette,heat,1.f,c);
    const float rgb[3]={c[0]/255.f*intensity,c[1]/255.f*intensity,c[2]/255.f*intensity};
    light_put(p,cam,radius,rgb);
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
     * radius as the camera sees it. A crate's come after every other. */
    for(unsigned i=0;i<count;i++){
        light *l=&fx.lights[i];
        const float depth=l->cam[2]>l->radius*.25f?l->cam[2]:l->radius*.25f,seen=l->radius/depth;
        l->score=(l->rgb[0]+l->rgb[1]+l->rgb[2])*seen*seen;
    }
    gp_render_fx_light chosen[GP_RENDER_FX_LIGHTS];unsigned used=0;
    while(used<GP_RENDER_FX_LIGHTS){
        int best=-1;
        for(unsigned i=0;i<count;i++)if(fx.lights[i].score>0&&(best<0||fx.lights[i].yields<fx.lights[best].yields||
            (fx.lights[i].yields==fx.lights[best].yields&&fx.lights[i].score>fx.lights[best].score)))best=(int)i;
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
    *w=(wake){{m->origin[0],m->origin[1],m->origin[2]},tick,m->serial,m->size,older,(uint8_t)palette,1,0,0,0};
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
 * together. Around them the burst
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
enum { FALL_BOMBLET=1, FALL_BOMB500=2, FALL_BOMB1000=3, FALL_DROPBOMB=4, FALL_EPP=5 /* an EPP's ball: it does not fall, but is no missile either (see the EPP) */ };
#define FUSE_SIZE .09f         /* the fuse against a sprite at scale 256: a glow about 300 units in radius */
#define FUSE_BEHIND 380.f      /* how far behind the body's centre it burns */
#define FUSE_THREAD 280.f      /* the size its thread is drawn at: 67 to 168 units wide */
enum { FUSE_THREAD_MS=450, FUSE_SPARK_MS=105, FUSE_HEAT=88 /* of 255, in the fire palette: orange */ };
#define FUSE_LIGHT_REACH 8500.f
#define FUSE_LIGHT_LEVEL .07f
#define BOMBLET_REACH 5200.f   /* a burst this near a bomblet seen a moment ago is its own */
#define BOMBLET_DOME 1.25f      /* the haze dome's light, small on the screen */
#define BOMBLET_DOME_CLOSE .9f  /* and large on it (bomblet_weight) */
#define BOMBLET_LIGHT .5f      /* its fireball's cast light against a rocket's */
enum { BOMBLET_SCORCH_MS=3000, RIPPLE_MS=600, BOMBLET_GLOW_AFTER_MS=350, BOMBLET_GLOW_MS=1150 };
#define BOMBLET_GLOW 1.1f      /* the glow left on the surface around a cluster, against a burst's radius */
#define BOMBLET_GLOW_HEAT .58f /* in the fire's colours: orange */
#define RIPPLE_FROM .3f        /* the ripple's radius against the burst's, as it starts and as it ends */
#define RIPPLE_TO 1.35f
#define RIPPLE_LEVEL 1.f
#define RIPPLE_BAND .7f         /* the ring's soft band against its edge */
#define RIPPLE_EDGE_CLOSE .75f /* how much of its edge goes when the ring is large on the screen */
enum { BOMB_RIPPLE=0x80 /* with FALL_*: this burst is the one of its cluster that sends the ripple */, EVENT_RIPPLE=GP_FX_KINDS+1, EVENT_BLAST=GP_FX_KINDS+2, EVENT_EPP=GP_FX_KINDS+3 };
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
/* falls[], or the DROPBOMB's (see the DROPBOMB), which sheds its sparks by rules of its own (dropbomb_fuse). */
static fall_spec fall_of(unsigned kind){
    if(kind!=FALL_DROPBOMB)return falls[kind];
    return (fall_spec){(uint16_t)DROPBOMB_THREAD_MS,0,(uint8_t)(DROPBOMB_THREAD_HEAT*255.f+.5f),(uint8_t)DROPBOMB_EJECT,DROPBOMB_FALL_REACH,DROPBOMB_FALL_LIGHT,.7f,0,0};
}
/* The haze of a large explosion starts at scale BLAST_SCALE and shrinks
 * evenly: 1.375 of scale per ms for a missile, 1.0 for a 500 kg bomb and 0.733
 * for a 1000 kg bomb (GP_WEAPON_FX_TRACE=2, 15 December 2026). */
enum { BLAST_SCALE=1100, BLAST_DECIDE_MS=40, BLAST_LATE_MS=400, BLAST_OPEN=0x40, BLAST_NOT=0x41, BLAST_STRIKE=0x42 };
#define BLAST_MISSILE 1.22f
#define BLAST_BOMB500 .93f
/* A bomb's blast, the 500 kg bomb's, the 1000 kg bomb's and the DROPBOMB's
 * (a zero there is a piece it has none of, or its own: dropbomb_left). reach: how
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
static const bomb_spec bombs[3]={
    {7400.f,6.6f,7000.f,32,10,12,3,3,3000,2400,650,1.f},
    {14700.f,12.2f,12000.f,44,14,18,5,5,3600,2700,0,.5f},
    {DROPBOMB_REACH,12.2f,0,44,14,0,5,0,0,2700,0,0},
};
static const bomb_spec *bomb_of(unsigned kind){return &bombs[kind==FALL_DROPBOMB?2:kind==FALL_BOMB1000];}
/* The mark a bomb's blast leaves on the surface (surface_marks.h): the DROPBOMB's is the largest. */
static unsigned bomb_mark(unsigned kind){return kind==FALL_BOMB500?GP_MARK_BOMB500:GP_MARK_BOMB1000;}
/* The fireballs of a bomb's explosion appear up to 0.55 s after its haze and
 * up to 15,000 units from it (the top of the column). */
enum { BLAST_PART_MS=1300 };
#define BLAST_PART_REACH 17000.f
enum { BLAST_ADOPT_MS=100 }; /* a glow started this long before the blast's haze appeared, or since, is the blast's (blast_adopt) */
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
static void spawn_eject(const int32_t origin[3],const float dir[3],float size,uint32_t seed,uint32_t tick,unsigned count,int soft,unsigned palette){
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
        q->kind=P_SPARK;q->palette=(uint8_t)palette;q->heat=.86f;q->size=size*.025f;q->gravity=size*6e-6f;q->drag=380.f;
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
/* How far a DROPBOMB's fuse has come up: none of it lies on the craft as the body leaves it. */
static float dropbomb_rise(const missile *m,uint32_t tick){
    const float rise=(float)(tick-m->born)/DROPBOMB_FUSE_MS;
    return rise<1.f?rise:1.f;
}
/* A DROPBOMB's fuse flickers, unevenly; it does not beat. */
static float dropbomb_flicker(const missile *m,uint32_t tick){
    const float t=(float)(tick%8192),phase=unit(m->seed)*6.2831853f;
    return 1.f+.11f*sinf(t*.031f+phase)+.08f*sinf(t*.071f+2.f*phase)+.05f*sinf(t*.113f);
}
/* A spark its fuse sheds: thrown aside, it lags behind and falls. The bombs'
 * figures (spawn_shed) with a size and a life of its own; it falls and slows
 * as a 1000 kg bomb's does, whose thread is 1,510 units in size. n: which of
 * those shed on this frame. */
static void dropbomb_shed(const missile *m,const float dir[3],float speed,uint32_t tick,unsigned n){
    particle *q=particle_new();if(!q)return;
    const uint32_t r=m->seed+tick*2654435761u+n*7919u;
    float side[3];sphere_point(r,side);
    const float carry=speed*.25f<12.f?speed*.25f:12.f,thrown=m->size*(.0012f+.0016f*unit(r+2))*falls[FALL_BOMB1000].thrown;
    for(unsigned k=0;k<3;k++)q->vel[k]=dir[k]*carry+side[k]*thrown;
    const float back[3]={-dir[0]*DROPBOMB_BEHIND,-dir[1]*DROPBOMB_BEHIND,-dir[2]*DROPBOMB_BEHIND};
    particle_at(q,m->origin,back);
    q->kind=P_SPARK;q->palette=m->palette;q->heat=.88f;q->size=DROPBOMB_REACH*DROPBOMB_SHED_SIZE;
    q->gravity=1510.f*5e-6f;q->drag=420.f;q->life=(uint16_t)(420+360*unit(r+3));q->born=tick;q->seed=r;q->soft=2;
}
/* The fuse on this frame: the sparks it sheds, one every DROPBOMB_SHED_MS and
 * two more on each spit, and when it spits, 110 to 260 ms after the last. */
static void dropbomb_fuse(missile *m,const float dir[3],float speed,uint32_t tick){
    unsigned n=0;
    const uint32_t step=DROPBOMB_SHED_MS>1.f?(uint32_t)DROPBOMB_SHED_MS:1u;
    if(tick-m->spark_tick>step*4u)m->spark_tick=tick-step; /* a long frame is not made up for */
    while(tick-m->spark_tick>=step){m->spark_tick+=step;dropbomb_shed(m,dir,speed,tick,n++);}
    const uint32_t gap=110u+(uint32_t)(150.f*unit(m->seed+tick*2654435761u));
    if(!m->spit_next)m->spit_next=tick+gap;
    else if((int32_t)(tick-m->spit_next)>=0){
        m->spit_tick=tick;m->spit_next=tick+gap;
        for(unsigned k=0;k<2;k++)dropbomb_shed(m,dir,speed,tick,n++);
    }
}
/* What a bomblet or a bomb does on this frame around its body: its thread, its
 * sparks, the sparks out of its puff and, at medium, its light. p: where its
 * fuse or its light is drawn, or NULL when that is not in view. */
static void fall(missile *m,const placement *p,uint32_t tick){
    const fall_spec spec=fall_of(m->fall),*s=&spec;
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
        if(m->fall==FALL_DROPBOMB)dropbomb_fuse(m,dir,speed,tick);
        else if((float)(tick-m->spark_tick)>=(float)s->spark_ms+40.f*unit(m->seed+m->spark_tick)){m->spark_tick=tick;spawn_shed(m,dir,speed,tick,s->spark,s->thrown,m->fall!=FALL_BOMBLET?2:0);}
        if(!m->blasted)for(unsigned i=0;i<PUFFS;i++){
            puff *f=&fx.puffs[i];
            if(!f->tick||tick-f->tick>PUFF_WINDOW_MS)continue;
            const float d[3]={(float)(m->origin[0]-f->origin[0]),(float)(m->origin[1]-f->origin[1]),(float)(m->origin[2]-f->origin[2])};
            const float reach=4500.f+speed*(float)(tick-f->tick);
            if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>reach*reach)continue;
            spawn_eject(f->origin,dir,f->size,m->seed,tick,s->eject,m->fall!=FALL_BOMBLET?2:0,m->fall==FALL_DROPBOMB?m->palette:GP_FX_PALETTE_FIRE);f->tick=0;m->blasted=1;
            break;
        }
    }
    if(tick-m->born>PUFF_WINDOW_MS)m->blasted=1;
    if(fx.level>1&&p){
        const float rise=m->fall==FALL_DROPBOMB?dropbomb_rise(m,tick):(float)(tick-m->born)/250.f;
        const float since=1.f-bomb_beat(m,tick);
        const float flicker=m->fall==FALL_BOMBLET?.88f+.12f*sinf((float)(tick%4096)*.057f+unit(m->seed)*6.2831853f):
            m->fall==FALL_DROPBOMB?dropbomb_flicker(m,tick):.6f+.4f*since*since;
        light_add(p,0,s->light_reach,m->palette,s->light_heat,s->light_level*(rise<1.f?rise:1.f)*flicker);
    }
}
/* A life that starts at born, cut so that no piece of a DROPBOMB's blast is alive after DROPBOMB_GONE_MS. */
static uint16_t dropbomb_life(const blast *b,uint32_t born,float life){
    const float left=(float)DROPBOMB_GONE_MS-(float)(born-b->born);
    return (uint16_t)(life<left?life:left>1.f?left:1.f);
}
/* The camera is right over the blast: the bomb went off under the craft. */
static int dropbomb_under(const blast *b){
    view_state v;float away=0;
    if(!view_read(&v))return 0;
    for(unsigned k=0;k<3;k++){const float d=(float)v.eye[k]-(float)b->origin[k];away+=d*d;}
    return away<DROPBOMB_UNDER*DROPBOMB_REACH*DROPBOMB_UNDER*DROPBOMB_REACH;
}
/* Fires near the middle of a bomb's blast; the rest are left by the fire that
 * runs outward (blast_fire). Each lights as that fire would reach it. */
static void blast_fires(const blast *b,const bomb_spec *s,const float u[3],const float v[3],uint32_t tick){
    const float *n=b->normal,reach=s->reach;const uint32_t seed=b->seed;
    for(unsigned k=0;k<s->fires;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+1600u+k*59u;
        const float out=reach*(.06f+.26f*unit(r)),turn=6.2831853f*unit(r+1);
        const float at[3]={(u[0]*cosf(turn)+v[0]*sinf(turn))*out,(u[1]*cosf(turn)+v[1]*sinf(turn))*out,(u[2]*cosf(turn)+v[2]*sinf(turn))*out};
        particle_at(q,b->origin,at);memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=reach*(.035f+.03f*unit(r+4));
        q->life=(uint16_t)((float)s->fire_ms*(.75f+.5f*unit(r+3)));q->born=tick+(uint32_t)(out/s->spread);q->seed=r;q->soft=1;
    }
}
/* What a DROPBOMB's blast leaves for the white screen to uncover (see the
 * DROPBOMB). The fires that end its lines of fire come later (dropbomb_sweep).
 * u and v lie along the surface; times are from the blast's first frame. */
static void dropbomb_left(const blast *b,const bomb_spec *s,const float u[3],const float v[3],const float lift[3],uint32_t tick){
    const float *n=b->normal,reach=s->reach;const uint32_t seed=b->seed;
    const unsigned halved=dropbomb_under(b)?2u:1u;
    if(!event_new(EVENT_BLAST,b->origin,reach,tick,1000))return;
    mark_hit(GP_MARK_SCORCH,bomb_mark(b->kind),b->origin,n,seed);
    /* The crater: a wide glow, which at medium lights what is around it, a hot
     * heart, and patches around them, the first five of them where the soot
     * has its own (surface_marks.h) and the rest between those. */
    const float late=(float)(tick-b->born),hold=DROPBOMB_SCORCH_HOLD>late?DROPBOMB_SCORCH_HOLD-late:0.f;
    for(unsigned k=0;k<2u+(unsigned)DROPBOMB_PATCHES;k++){
        particle *q=particle_new();if(!q)return;
        uint32_t r=seed;float size=reach*DROPBOMB_SCORCH,heat=.9f,share=1.f,delay=0,at[3]={0,0,0};
        if(k==1){r=seed+1u;size=reach*.2f;heat=.95f;share=.8f;}
        else if(k>1){
            const unsigned j=k-2u;
            r=seed+1200u+j*61u;
            const float out=reach*(.3f+.45f*unit(r)),turn=6.2831853f*(j<5?(float)j+.7f*unit(r+1):(float)(j-5u)*2.f+.85f)/5.f;
            for(unsigned i=0;i<3;i++)at[i]=(u[i]*cosf(turn)+v[i]*sinf(turn))*out;
            size=reach*(.1f+.08f*unit(r+2));heat=PATCH_HEAT;share=.7f+.3f*unit(r+3);delay=out/s->spread;
        }
        particle_at(q,b->origin,at);memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=heat;q->size=size;q->born=tick;q->seed=r;q->soft=4;
        if(k>1){ /* a patch lights as the fire that runs outward reaches it */
            q->torn=1;q->born=tick+(uint32_t)delay;q->hold=(uint16_t)(hold>delay?hold-delay:0);
            q->life=dropbomb_life(b,q->born,(float)q->hold+(DROPBOMB_SCORCH_END-DROPBOMB_SCORCH_HOLD)*share);
        }else{q->hold=(uint16_t)hold;q->life=dropbomb_life(b,tick,hold+(DROPBOMB_SCORCH_END-DROPBOMB_SCORCH_HOLD)*share);}
        if(!k){q->light=reach*1.1f;q->cast=SCORCH_LIGHT*DROPBOMB_SCORCH_LIGHT/(float)halved;}
    }
    blast_fires(b,s,u,v,tick);
    /* Embers, thrown high at once: they top out behind the white screen and come down as it clears. */
    for(unsigned k=0;k<(unsigned)DROPBOMB_EMBERS/halved;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+800u+k*43u;
        const float turn=6.2831853f*unit(r+1),up=9.f+7.f*unit(r+2),out=2.f+4.f*unit(r);
        for(unsigned i=0;i<3;i++)q->vel[i]=n[i]*up+(u[i]*cosf(turn)+v[i]*sinf(turn))*out;
        particle_at(q,b->origin,lift);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.8f+.2f*unit(r+4);q->size=reach*.02f;q->gravity=.012f;q->drag=1e9f; /* nothing slows it */
        q->life=dropbomb_life(b,tick,DROPBOMB_EMBER_MS*(.625f+.375f*unit(r+3)));q->born=tick;q->seed=r;q->soft=2;
    }
    if(DROPBOMB_SWELL_GAIN>0){
        /* The glow on the ground, which comes up once the last ring has gone. */
        particle *q=particle_new();if(!q)return;
        particle_at(q,b->origin,NULL);memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=DROPBOMB_SWELL_HEAT;q->size=reach*DROPBOMB_SWELL;q->level=DROPBOMB_SWELL_GAIN;
        q->born=b->born+(uint32_t)DROPBOMB_SWELL_AT;q->life=dropbomb_life(b,q->born,DROPBOMB_SWELL_MS);q->seed=seed+2;q->soft=4;
    }
    /* Wisps where the column of fire stood, one after another. */
    const unsigned wisps=DROPBOMB_WISP_GAIN>0?(unsigned)DROPBOMB_WISPS/halved:0;
    for(unsigned k=0;k<wisps;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+2400u+k*67u;
        const float turn=6.2831853f*unit(r),out=1500.f*sqrtf(unit(r+1)),rise=4.f+5.f*unit(r+2);
        const float at[3]={(u[0]*cosf(turn)+v[0]*sinf(turn))*out,(u[1]*cosf(turn)+v[1]*sinf(turn))*out,(u[2]*cosf(turn)+v[2]*sinf(turn))*out};
        for(unsigned i=0;i<3;i++)q->vel[i]=n[i]*rise;
        particle_at(q,b->origin,at);
        q->kind=P_WISP;q->palette=GP_FX_PALETTE_HAZE;q->heat=1.f;q->size=DROPBOMB_WISP_FROM;q->level=DROPBOMB_WISP_GAIN;q->gravity=0;q->drag=1e9f;
        q->born=b->born+DROPBOMB_WISP_AT+k*DROPBOMB_WISP_SPAN/wisps;q->life=dropbomb_life(b,q->born,1500.f+400.f*unit(r+3));q->seed=r;q->soft=4;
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
    const bomb_spec *s=bomb_of(b->kind);
    const float *n=b->normal,reach=s->reach;const uint32_t seed=b->seed;
    const float lasts=b->kind==FALL_DROPBOMB?1.5f:1.f; /* a DROPBOMB's debris still flies when the white screen thins */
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
        q->life=(uint16_t)((560+540*unit(r+3))*lasts);q->born=tick;q->seed=r;q->soft=1;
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
        q->life=(uint16_t)((600+600*unit(r+3))*lasts);q->born=tick;q->seed=r;q->soft=1;
    }
    if(b->kind==FALL_DROPBOMB){dropbomb_left(b,s,u,v,lift,tick);return;}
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
    mark_hit(GP_MARK_SCORCH,bomb_mark(b->kind),b->origin,n,seed);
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
        q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=PATCH_HEAT;q->size=reach*(.1f+.08f*unit(r+2));
        q->life=(uint16_t)((float)s->scorch_ms*(.7f+.3f*unit(r+3)));q->born=tick+(uint32_t)(out/s->spread);q->seed=r;q->torn=1; /* it lights as the fire reaches it */
    }
    blast_fires(b,s,u,v,tick);
}
/* A missile, not a bomb, last seen at most ARRIVE_MS before this blast's
 * first frame and not since, whose last place carried on at its speed to that
 * frame lies within ARRIVE_REACH of it: the blast is that missile's. The IR
 * missile's haze shrinks at 1.12 of scale a ms, between a 500 kg bomb's 1.0
 * and the other missiles' 1.43 to 1.69, so its speed alone took it for a
 * bomb's (docs/WEAPON-EFFECTS.md#missile-scorch-ir, 17 December 2026). */
#define ARRIVE_REACH 4000.f
enum { ARRIVE_MS=160 };
static const missile *missile_ended(const int32_t origin[3],uint32_t born,int star){
    for(unsigned i=0;i<MISSILES;i++){
        const missile *m=&fx.missiles[i];
        if(!m->used||m->fall||(m->star&&!star)||m->last_tick>born||born-m->last_tick>ARRIVE_MS)continue;
        const float dt=(float)(born-m->last_tick);
        float away=0;
        for(unsigned k=0;k<3;k++){const float d=(float)m->origin[k]+(m->moved?m->vel[k]*dt:0.f)-(float)origin[k];away+=d*d;}
        if(away<ARRIVE_REACH*ARRIVE_REACH)return m;
    }
    return NULL;
}
static int missile_arrived(const blast *b){return missile_ended(b->origin,b->born,1)!=NULL;}
/* The hits of missiles (see the missile's hit close to the camera). A hit
 * starts with the first part of it that is drawn where a missile has just
 * ended, or with the dome that turns out to be a missile's. */
static close_hit *close_find(const int32_t origin[3],float reach,uint32_t tick,uint32_t within_ms,int undomed){
    close_hit *found=NULL;
    for(unsigned i=0;i<CLOSE_HITS;i++){
        close_hit *h=&fx.close_hits[i];
        const int32_t since=(int32_t)(tick-h->tick);
        if(!h->serial||(undomed&&h->dome>0)||(uint32_t)(since<0?-since:since)>within_ms||(found&&h->serial<found->serial))continue;
        float away=0;
        for(unsigned k=0;k<3;k++){const float d=(float)(origin[k]-h->origin[k]);away+=d*d;}
        if(away<reach*reach)found=h;
    }
    return found;
}
static close_hit *close_new(const int32_t origin[3],uint32_t tick){
    if(!++fx.close_serial)fx.close_serial=1;
    close_hit *h=&fx.close_hits[fx.close_serial%CLOSE_HITS];
    memset(h,0,sizeof *h);
    memcpy(h->origin,origin,sizeof h->origin);h->tick=tick;h->serial=fx.close_serial;
    return h;
}
/* The dome of a missile's hit: its weight in this picture. */
static float close_dome(const blast *haze){
    blast *b=&fx.blasts[haze-fx.blasts];
    if(b->kind!=BLAST_STRIKE&&!(b->kind==BLAST_OPEN&&(b->close||b->first>BLAST_SCALE||missile_arrived(b))))return 0;
    if(!b->close){
        close_hit *h=close_find(b->origin,CLOSE_REACH*.5f,b->born,CLOSE_KNOWN_MS/2,1);
        if(!h)h=close_new(b->origin,b->born);
        memcpy(h->origin,b->origin,sizeof h->origin);
        h->dome=gp_fx_assets[0][GP_FX_ASSET_IMPACT_HAZE].radius*(float)b->first/256.f;b->close=h->serial;
        if(fx.trace)fprintf(stderr,"[weapon-fx] missile hit %u at %d %d %d: dome of %.0f\n",(unsigned)h->serial,(int)b->origin[0],(int)b->origin[1],(int)b->origin[2],h->dome);
    }
    return close_weight(b->close);
}
/* A flash, a fireball, or the cloud or a thrown bit of a Firestreak's larger explosion, that is no bomb's and no Starburst's: the hit
 * it is a part of, once that is known, and its weight in this picture. What it
 * threw as it appeared goes with it (spawn_burst and spawn_explosion seed
 * theirs from its own seed); an afterglow's life is set then. */
static float close_part(instance *it,const int32_t origin[3],uint32_t tick){
    if(!it->close&&tick-it->born<=CLOSE_KNOWN_MS){
        close_hit *h=close_find(origin,CLOSE_REACH,it->born,CLOSE_PART_MS,0);
        if(!h&&(it->kind==GP_FX_FLASH||it->kind==GP_FX_FIREBALL)&&missile_ended(origin,it->born,0))h=close_new(origin,it->born);
        if(h){
            it->close=h->serial;const float weight=close_weight(h->serial);
            for(unsigned i=0;i<PARTICLES;i++){
                particle *q=&fx.particles[i];
                if((q->kind!=P_SPARK&&q->kind!=P_EMBER&&q->kind!=P_AFTERGLOW)||q->close||q->born!=it->born||q->seed-it->seed>=600u)continue;
                q->close=h->serial;
                if(q->kind!=P_AFTERGLOW)continue;
                if(!h->glows)h->glow=q->seed;
                if(h->glows<255)h->glows++;
                if(weight>0)q->life=(uint16_t)((float)q->life*(1.f+(CLOSE_GLOW_LIFE-1.f)*weight)+.5f);
            }
        }
    }
    return close_weight(it->close);
}
/* A DROPBOMB's body was falling within DROPBOMB_BODY_REACH of this blast at
 * most DROPBOMB_BODY_MS before its first frame: the blast, which shrinks as a
 * 1000 kg bomb's does, is that DROPBOMB's. */
static int dropbomb_fell(const blast *b){
    for(unsigned i=0;i<MISSILES;i++){
        const missile *m=&fx.missiles[i];
        if(!m->used||m->fall!=FALL_DROPBOMB||!m->dropped||(int32_t)(b->born-m->last_tick)>DROPBOMB_BODY_MS)continue;
        float away=0;
        for(unsigned k=0;k<3;k++){const float d=(float)m->origin[k]-(float)b->origin[k];away+=d*d;}
        if(away<DROPBOMB_BODY_REACH*DROPBOMB_BODY_REACH)return 1;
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
        else b->kind=gone>BLAST_BOMB500?FALL_BOMB500:dropbomb_fell(b)?FALL_DROPBOMB:FALL_BOMB1000;
        if(fx.trace)fprintf(stderr,"[weapon-fx] blast haze %u at %d %d %d from scale %u, %.2f a ms gone after %u ms: %s\n",(unsigned)b->model,
                            (int)b->origin[0],(int)b->origin[1],(int)b->origin[2],(unsigned)b->first,gone,(unsigned)age,
                            b->kind==BLAST_NOT?"neither":b->kind==BLAST_STRIKE?"a missile's":b->kind==FALL_BOMB500?"a 500 kg bomb's":b->kind==FALL_DROPBOMB?"a DROPBOMB's":"a 1000 kg bomb's");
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
        if((b->kind!=FALL_BOMB500&&b->kind!=FALL_BOMB1000&&b->kind!=FALL_DROPBOMB)||tick<b->born||tick-b->born>within_ms)continue;
        const float d[3]={(float)(origin[0]-b->origin[0]),(float)(origin[1]-b->origin[1]),(float)(origin[2]-b->origin[2])};
        const float away=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
        if(away<nearest){nearest=away;found=b;}
    }
    return found;
}
/* The surface an explosion's fire burns on, which its card sinks into (fx_card_sink): once it is known the fire keeps it
 * for its life. b: the bomb's blast it is part of, or NULL. A bomblet's is its burst's, the haze the engine lays on the
 * surface; a bomb's its blast's; a missile's that of its hit, or of the explosion it stands in, once the marks have found
 * the scorch's place. None (a fire in the air, on a craft, a vehicle's): the card is flat. */
static void fire_lay(instance *it,const blast *b,const int32_t origin[3]){
    if(it->grounded)return;
    fire_ground g={{0},{0}};int known=0;
    if(it->bomb==FALL_BOMBLET){
        const instance *burst=NULL;float nearest=BOMBLET_REACH*BOMBLET_REACH;
        for(unsigned i=0;i<INSTANCES;i++){
            const instance *c=&fx.instances[i];
            if(!c->used||c->kind!=GP_FX_BURST_HAZE||!c->grounded||!strike_close(c->born,it->born))continue;
            float away=0;
            for(unsigned k=0;k<3;k++){const float d=(float)(origin[k]-c->ground.at[k]);away+=d*d;}
            if(away<nearest){nearest=away;burst=c;}
        }
        if(burst){g=burst->ground;known=1;}
    }else if(it->bomb){
        if(b){for(unsigned k=0;k<3;k++)g.at[k]=b->origin[k];memcpy(g.normal,b->normal,sizeof g.normal);known=1;}
    }else{
        const close_hit *h=close_ground(it->close);const strike *e=NULL;
        if(!h){
            float nearest=0;
            for(unsigned i=0;i<STRIKES;i++){
                const strike *c=&fx.strikes[i];const int32_t since=(int32_t)(it->born-c->tick);
                if(c->kind!=STRIKE_EXPLOSION||!c->found||since<-STRIKE_MS||since>CLOSE_PART_MS)continue;
                const float reach=c->size>STRIKE_REACH?c->size:STRIKE_REACH,away=strike_away(c,origin);
                if(away<reach*reach&&(!e||away<nearest)){e=c;nearest=away;}
            }
        }
        if(h||e){memcpy(g.at,h?h->point:e->point,sizeof g.at);memcpy(g.normal,h?h->normal:e->normal,sizeof g.normal);known=1;}
    }
    if(!known||normalise(g.normal)<.5f)return;
    it->ground=g;it->grounded=1;
}
/* The fire of a bomb's blast that runs outward along the ground leaves small
 * fires behind it: one where it is first seen clear of the centre, and one
 * about every BLAST_FIRE_MS after that, for as long as it keeps to the surface. */
static void blast_fire(instance *it,const blast *b,const int32_t origin[3],uint32_t tick){
    const bomb_spec *s=bomb_of(b->kind);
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
    if(b->kind==FALL_DROPBOMB){q->size=DROPBOMB_FIRE/FLAME_GLOW;q->life=dropbomb_life(b,tick,DROPBOMB_FIRE_MS*(.679f+.321f*unit(r+3)));} /* 1,900 to 2,800 ms */
    /* Its char joins the blast's scorch (surface_marks.h). */
    const float world[3]={(float)origin[0]+at[0],(float)origin[1]+at[1],(float)origin[2]+at[2]};
    gp_surface_marks_fire(world,q->size,bomb_mark(b->kind));
}
/* Once a frame. Each of the eight fireballs of a DROPBOMB's blast that run
 * outward along the ground leaves a large fire where it has got to
 * DROPBOMB_RUN_MS after it was first drawn, a moment before it goes out. They
 * are told by their way, not by their shape: the engine gives each group of a
 * blast's fireballs one of GpKlm1 to GpKlm4 as it likes, and the others (the
 * centre's and the column's) stay over the middle. It flies straight, so its
 * place then is known even when it is not drawn on that frame. The fire
 * stands on the blast's own surface. With a trace, says what is left once all
 * of it should be gone. */
static void dropbomb_sweep(uint32_t tick){
    for(unsigned i=0;i<INSTANCES;i++){
        instance *it=&fx.instances[i];
        if(!it->used||it->bomb!=FALL_DROPBOMB||it->kind!=GP_FX_FIREBALL||it->ended||!it->placed)continue;
        if(tick<it->born||tick-it->born<DROPBOMB_RUN_MS)continue;
        it->ended=1;
        const float run=(float)DROPBOMB_RUN_MS-(float)(it->origin_tick-it->born);
        int32_t end[3];
        for(unsigned k=0;k<3;k++)end[k]=it->origin[k]+(int32_t)lrintf(it->vel[k]*run);
        const blast *b=blast_near(end,tick,BLAST_PART_MS);
        if(!b||b->kind!=FALL_DROPBOMB)continue;
        float up=0,away=0,at[3];
        for(unsigned k=0;k<3;k++){const float d=(float)(end[k]-b->origin[k]);up+=d*b->normal[k];away+=d*d;}
        const float out=sqrtf(away>up*up?away-up*up:0.f);
        if(out<DROPBOMB_RUN_OUT*DROPBOMB_REACH||fabsf(up)>.5f*out)continue; /* it did not run outward */
        for(unsigned k=0;k<3;k++)at[k]=-b->normal[k]*up;
        particle *q=particle_new();if(!q)return;
        const uint32_t r=it->seed+4099u;
        particle_at(q,end,at);memcpy(q->normal,b->normal,sizeof q->normal);
        q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=DROPBOMB_END/FLAME_GLOW;q->level=DROPBOMB_END_GAIN;
        q->born=it->born+DROPBOMB_RUN_MS;q->life=dropbomb_life(b,q->born,DROPBOMB_FIRE_MS*(.8215f+.1785f*unit(r+3)));q->seed=r;q->soft=1; /* 2,300 to 2,800 ms */
        const float world[3]={(float)end[0]+at[0],(float)end[1]+at[1],(float)end[2]+at[2]};
        gp_surface_marks_fire(world,q->size,bomb_mark(b->kind));
        if(fx.trace)fprintf(stderr,"[weapon-fx] DROPBOMB end fire at %.0f %.0f %.0f, %u ms after the blast\n",world[0],world[1],world[2],(unsigned)(q->born-b->born));
    }
    if(fx.trace)for(unsigned i=0;i<BLASTS;i++){
        blast *b=&fx.blasts[i];
        if(b->kind!=FALL_DROPBOMB||b->over||tick-b->born<DROPBOMB_GONE_MS)continue;
        b->over=1;
        unsigned alive=0,points=0;
        for(unsigned k=0;k<PARTICLES;k++)alive+=fx.particles[k].kind&&tick-fx.particles[k].born<fx.particles[k].life;
        for(unsigned k=0;k<WAKES;k++)points+=fx.wakes[k].used;
        fprintf(stderr,"[weapon-fx] DROPBOMB over, %u ms after the blast: %u pieces and %u points of threads alive, at most %u pieces at once, %llu found no room\n",
                (unsigned)(tick-b->born),alive,points,fx.live_peak,(unsigned long long)fx.no_room);
    }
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
/* The engine has drawn a DROPBOMB's body: follow it and, while it falls, draw
 * its fuse over it (see the DROPBOMB). To a body that is carried or stands
 * nothing is added. */
static void dropbomb_after(void){
    const uint32_t tick=fx.after.tick;
    missile *m=missile_track(fx.after.model,fx.after.origin,tick,DROPBOMB_THREAD,GP_FX_PALETTE_MOTE);
    m->fall=FALL_DROPBOMB;
    fx.stats.kinds[GP_FX_DROPBOMB]++;
    if(!m->moved||GRAVITY_Y*m->vel[1]<DROPBOMB_FALLING)return;
    m->dropped=1;
    float dir[3]={m->vel[0],m->vel[1],m->vel[2]};normalise(dir);
    int32_t at[3];
    for(unsigned k=0;k<3;k++)at[k]=fx.after.origin[k]-(int32_t)lrintf(dir[k]*DROPBOMB_BEHIND);
    static const float upright[9]={1,0,0,0,1,0,0,0,1};
    const gp_fx_asset *mote=&gp_fx_assets[0][GP_FX_ASSET_MOTE];
    const float scale=DROPBOMB_FUSE/mote->layer[0].radius;
    placement p,star; /* the star's mesh is smaller than the ball's: a placement of its own gives it the same radius */
    const int seen_now=camera(&star,at,upright,DROPBOMB_FUSE/mote->layer[1].radius)&&camera(&p,at,upright,scale);
    fall(m,seen_now?&p:NULL,tick);
    if(!seen_now)return;
    const float reach=mote->radius*scale;
    if(p.t[2]+reach<p.near_z||p.t[2]-reach>p.far_z)return;
    const float across=sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]);
    const float unit_px=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*across:0;
    /* Its ball and halo flicker; its star is low and jumps on each spit. All
     * of it fades as it comes close to the camera, which is therefore never
     * inside it, and the star, a flat hard shape there, sooner. */
    const float rel[3]={(float)(at[0]-fx.view.eye[0]),(float)(at[1]-fx.view.eye[1]),(float)(at[2]-fx.view.eye[2])};
    const float away=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),flicker=dropbomb_flicker(m,tick),rise=dropbomb_rise(m,tick);
    const float ball=rise*near_keep(&p,rel,DROPBOMB_FUSE),halo=rise*near_keep(&p,rel,mote->layer[2].radius*scale);
    const float large=away>1.f?crowd_weight(p.focal_x*.5f*DROPBOMB_FUSE/away,p.origin_y):1.f;
    const int spits=m->spit_tick&&(float)(tick-m->spit_tick)<DROPBOMB_SPIT_MS;
    const float levels[LAYER_SLOTS]={DROPBOMB_FUSE_BALL*flicker*ball,DROPBOMB_FUSE_STAR*(spits?DROPBOMB_SPIT:DROPBOMB_REST)*ball*(1.f-DROPBOMB_STAR_CLOSE*large),
                                     DROPBOMB_FUSE_HALO*flicker*halo};
    /* The ball and the star take the sparks' colours where they are hot and the thread's where they are not, the halo the thread's. */
    if(!draw_asset(GP_FX_ASSET_MOTE,&p,reach,unit_px,0,0,1u<<1|1u<<2,GP_FX_PALETTE_GLOW_VIOLET,PALETTE_FUSE_BALL,levels,NULL,-1,NULL)||
       !draw_asset(GP_FX_ASSET_MOTE,&p,reach,unit_px,0,0,1u<<0|1u<<2,GP_FX_PALETTE_MOTE,PALETTE_FUSE_BALL,levels,NULL,1,&star))return;
    (void)draw_asset(GP_FX_ASSET_MOTE,&p,reach,unit_px,0,0,1u<<0|1u<<1,GP_FX_PALETTE_GLOW_VIOLET,PALETTE_FUSE,levels,NULL,-1,NULL);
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
/* The share of its glare a fire card keeps among the cards it stands with, so that a group adds the glare of one: those of
 * the picture before, or, for one that is new, those drawn before it in this one. */
static float fire_among(const int32_t origin[3],float radius,uint32_t tick){
    const unsigned old=tick-fx.old_fires_tick<=100u?hits_near(fx.old_fires,fx.old_fire_count,origin,radius,GP_FX_FIREBALL):0;
    const unsigned now=hits_near(fx.fires,fx.fire_count,origin,radius,GP_FX_FIREBALL);
    if(fx.fire_count<HITS)fx.fires[fx.fire_count++]=(hit){{origin[0],origin[1],origin[2]},radius,GP_FX_FIREBALL};
    fx.fires_tick=tick;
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
/* How large something is on the screen, for the glows a bomb leaves (see
 * there): 0 while its half-width is under 8% of the screen's height, 1 from
 * 28%. */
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
/* -------------------------------------------------------------- engines --
 * Craft engine glows (21 December 2026; docs/WEAPON-EFFECTS.md#engines). A
 * craft carries a camera-facing glow sprite on each engine node, as a part of
 * its model, and the engine redraws it each frame at a random size between
 * 11/16 and all of the node's largest (the flicker). At low and medium that
 * sprite becomes a short jet fixed to the craft, along the node's own -Z: a
 * round glow where the sprite's centre was (its remainder, dimmer), a tapering
 * plume with knots that travel back, and a thin hot core at its root, in the
 * craft's own glow colours (the mesh engine_jet). Every dimension follows the
 * frame's scale, so the jet flickers exactly as the sprite does; only the
 * knots move on their own. It is ambience, not fire: no light, no trail, and
 * at medium only its core and nozzle drive the glare, at a weapon's weight (half
 * until 21 December 2026, verdict 2), in a glare rectangle of their own.
 *
 * The family is the glows of section A of the design: the shapes only craft
 * carry (GpGlowwbp, GpGlowwyo2, GpGpGlowib, GpGlowwp and GpGlowmfs as parts of
 * a craft) and GpGlowmaa and GpGlowmst on the listed engine parents. The same
 * two shapes are the police beacons, the Venom body's fixed glow and the
 * player's own Havoc and Venom engines (out since 21 December 2026: their
 * halo is part of the hover plume's look), which stay the original. A glow that stands alone (a trail or a particle) is not
 * an engine, and neither is one under ENGINE_FAR of the screen's height: the
 * original sprite is the farthest detail version. */
#define ENGINE_ORB .8f            /* the layers' light: the round glow (at ENGINE_NEAR and larger), */
#define ENGINE_ORB_FAR 1.f        /* the round glow at ENGINE_MIDDLE and smaller (a straight line between), */
#define ENGINE_PLUME .85f         /* the plume, */
#define ENGINE_CORE .55f          /* the core */
#define ENGINE_NOZZLE .35f        /* and the nozzle (.45 until 21 December 2026, verdict 2) */
#define ENGINE_LEN_SMALL 2.f      /* the jet's length in sprite half-widths (U), for a node whose largest U is at most */
#define ENGINE_LEN_U0 1700.f      /* this many world units, */
#define ENGINE_LEN_BIG 1.4f       /* falling in a straight line to this from */
#define ENGINE_LEN_U1 7800.f      /* this many */
#define ENGINE_LOOP_MS 340.f      /* the knots travel the plume once in this long (game clock) */
#define ENGINE_ENDON_FROM .45f    /* seen along its axis (|axis . view| from here to there; from .6 until 21 December 2026, verdict 2): */
#define ENGINE_ENDON_TO .95f
#define ENGINE_ENDON_PLUME .5f    /* the plume loses this much (until 21 December 2026, verdict 3, also core and nozzle), */
#define ENGINE_ENDON_HOT .7f      /* the core and nozzle this much (new, 21 December 2026, verdict 3; they used ENGINE_ENDON_PLUME), */
#define ENGINE_ENDON_ORB 0.f      /* the round glow gains this much (.25 until 21 December 2026, verdict 2) */
#define ENGINE_BIG_ORB .4f        /* large on the screen (crowd_weight): what the round glow loses, */
#define ENGINE_BIG_PLUME .35f     /* the plume, */
#define ENGINE_BIG_HOT .5f        /* the core and the nozzle */
#define ENGINE_CLEAR 2.f          /* the eye this many U from the jet's axis sees it whole, */
#define ENGINE_GONE 1.f           /* this near, nothing */
#define ENGINE_GLARE 0.f          /* the glare weight of its glare layers (medium): 0, so the jets have no glare and Medium draws them as Low
                                     (verdict 6's fallback, 21 December 2026: Medium cost over 2 % against GLARE 0 on the densest route;
                                     1.0 from verdict 2, .5 before) */
#define ENGINE_GLARE_CUT .6f      /* the threshold of the engines' own glare pass (new, 21 December 2026, verdict 3; the weapons' 1.25 before) */
#define ENGINE_HOT_RIM .5f        /* core and nozzle heat x smoothstep(0, this, facing to the eye) (new, 21 December 2026, verdict 3) */
#define ENGINE_NEAR .045f         /* detail versions by the node's largest U on the screen, of its height: near from here, */
#define ENGINE_MIDDLE .0093f      /* middle from here, */
#define ENGINE_FAR .0028f         /* far from here; under it the original sprite */
#define ENGINE_HYSTERESIS 1.15f   /* a node goes to a finer version only at this many times the threshold */
#define ENGINE_NOZZLE_FADE .054f  /* the nozzle fades out from here down to ENGINE_NEAR, */
#define ENGINE_CORE_FADE .012f    /* the core from here down to ENGINE_MIDDLE, */
#define ENGINE_ROUND .0046f       /* and from here down to ENGINE_FAR the jet turns round: */
#define ENGINE_ROUND_STRETCH .6f  /* its length falls to this many U, */
#define ENGINE_ROUND_ORB 1.f      /* and its round glow's light rises to this */
#define ENGINE_HIDE 0             /* kit tuning only, 0 in every delivered player: 1 draws neither jet nor sprite */
static float smooth01(float x){return x<=0?0:x>=1?1.f:x*x*(3.f-2.f*x);}
/* The renderer's share of the engines: their own glare pass's threshold. */
static void engine_configure(void){gp_render_fx_engine_glare_cut(ENGINE_GLARE_CUT);}
/* Whether this glow is one of the family, and its colours: 0 when it is not. */
static int engine_palette(const gp_weapon_fx_source *source,uint32_t parent){
    if(!parent||parent==7214||parent==7211)return -1; /* standing alone, or a missile's */
    switch(source->kind){
    case GP_FX_ENGINE:
        return source->variant==0?GP_FX_PALETTE_ENGINE_WBP:source->variant==1?GP_FX_PALETTE_ENGINE_WYO:source->variant==2?GP_FX_PALETTE_ENGINE_IB:-1;
    case GP_FX_GLOW:return source->variant==0?GP_FX_PALETTE_ENGINE_WP:-1; /* GpGlowwp */
    case GP_FX_MISSILE_GLOW:
        switch(source->variant){
        case 0: /* GpGlowmaa: rclmj0 and GpRub04 (the player's Havoc and Venom, 6368, 6381, 6513 and 6514, stay the
                 * original: their halo is part of the hover plume's look) */
            return parent==13896||parent==12975?GP_FX_PALETTE_GLOW:-1;
        case 1:return GP_FX_PALETTE_GLOW_GREEN; /* GpGlowmfs */
        case 2: /* GpGlowmst: GpAirC57, pcsinok0, GpRogan, GpAirC58 (rcarc0) */
            return parent==7592||parent==8228||parent==6952||parent==9793?GP_FX_PALETTE_GLOW_BLUE:-1;
        default:return -1;
        }
    default:return -1;
    }
}
/* The node's record: its largest scale and detail version. NULL when every record is in use this frame. */
static engine_node *engine_node_of(uint32_t model,uint32_t tick,uint16_t scale){
    engine_node *found=NULL,*spare=NULL;
    for(unsigned i=0;i<ENGINE_NODES;i++){
        engine_node *n=&fx.engine_nodes[i];
        if(n->used&&n->model==model){found=n;break;}
        if(!spare&&(!n->used||tick<n->last_tick||tick-n->last_tick>200))spare=n;
    }
    if(found&&(tick<found->last_tick||tick-found->last_tick>1000))found->used=0; /* the engine gave the model to another craft */
    if(!found||!found->used){
        engine_node *n=found?found:spare;
        if(!n)return NULL;
        memset(n,0,sizeof *n);n->used=1;n->model=model;n->version=0xff;
        found=n;
    }
    if(scale>found->peak)found->peak=scale;
    found->last_tick=tick;
    return found;
}
/* The detail version for a size P (of the screen's height): 0 near, 1 middle, 2 far, 3 the original sprite. */
static unsigned engine_version(float size,unsigned now){
    const float at[3]={ENGINE_NEAR,ENGINE_MIDDLE,ENGINE_FAR};
    if(now>3)return size>=at[0]?0u:size>=at[1]?1u:size>=at[2]?2u:3u;
    while(now>0&&size>=at[now-1]*ENGINE_HYSTERESIS)now--;
    while(now<3&&size<at[now])now++;
    return now;
}
/* The jet of a craft's engine node, drawn in place of its sprite. Returns 1 when the sprite is replaced. */
static int engine_jet(uint32_t model,uint32_t parent,const int32_t origin[3],const int16_t basis[9],uint16_t scale,uint32_t tick,int palette){
    if(ENGINE_HIDE>0)return 1;
    float local[9];
    for(unsigned i=0;i<9;i++)local[i]=basis[i]/16384.f;
    placement p;
    if(!camera(&p,origin,local,scale/256.f))return 0;
    engine_node *n=engine_node_of(model,tick,scale);
    const uint16_t peak=n?n->peak:scale;
    const float u_world=SPRITE_HALF*scale/256.f,unit_peak=SPRITE_HALF*peak/256.f; /* U and the node's largest U, world units */
    /* Pixels per mesh unit at the jet's centre (a mesh unit is unit/SPRITE_HALF world units). */
    const float across=sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]);
    const float unit_px=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*across:0;
    const float u_px=unit_px*SPRITE_HALF,height=2.f*p.origin_y;
    const float size=unit_px>0&&height>0?u_px*(float)peak/(float)scale/height:1.f;
    unsigned version=engine_version(size,n?n->version:0xffu);
    if(n)n->version=(uint8_t)version;
    if(fx.detail>=0&&version<3)version=(unsigned)fx.detail;
    if(version>=3)return 0; /* small on the screen: the original sprite is the far version */
    (void)parent;
    float k=unit_peak<=ENGINE_LEN_U0?ENGINE_LEN_SMALL:unit_peak>=ENGINE_LEN_U1?ENGINE_LEN_BIG:
        ENGINE_LEN_SMALL+(ENGINE_LEN_BIG-ENGINE_LEN_SMALL)*(unit_peak-ENGINE_LEN_U0)/(ENGINE_LEN_U1-ENGINE_LEN_U0);
    /* Near the far threshold it turns round, at the sprite's size and light, so the switch shows no step. */
    const float round=smooth01((size-ENGINE_FAR)/(ENGINE_ROUND-ENGINE_FAR));
    const float stretch=ENGINE_ROUND_STRETCH+(k-ENGINE_ROUND_STRETCH)*round;
    /* The round glow's light by size: ENGINE_ORB_FAR up to ENGINE_MIDDLE, ENGINE_ORB from ENGINE_NEAR. */
    const float orb=ENGINE_ORB_FAR+(ENGINE_ORB-ENGINE_ORB_FAR)*fminf(1.f,fmaxf(0.f,(size-ENGINE_MIDDLE)/(ENGINE_NEAR-ENGINE_MIDDLE)));
    float levels[4]={ENGINE_ROUND_ORB+(orb-ENGINE_ROUND_ORB)*round,ENGINE_PLUME,
                     ENGINE_CORE*smooth01((size-ENGINE_MIDDLE)/(ENGINE_CORE_FADE-ENGINE_MIDDLE)),
                     ENGINE_NOZZLE*smooth01((size-ENGINE_NEAR)/(ENGINE_NOZZLE_FADE-ENGINE_NEAR))};
    /* Its axis in the world, and how nearly the eye looks along it. */
    float axis[3]={-local[6],-local[7],-local[8]};normalise(axis);
    const view_state *v=&fx.view;
    float to[3]={(float)origin[0]-(float)v->eye[0],(float)origin[1]-(float)v->eye[1],(float)origin[2]-(float)v->eye[2]};
    const float away=normalise(to);
    const float endon=smooth01((fabsf(axis[0]*to[0]+axis[1]*to[1]+axis[2]*to[2])-ENGINE_ENDON_FROM)/(ENGINE_ENDON_TO-ENGINE_ENDON_FROM));
    levels[0]*=1.f+ENGINE_ENDON_ORB*endon;levels[1]*=1.f-ENGINE_ENDON_PLUME*endon;levels[2]*=1.f-ENGINE_ENDON_HOT*endon;levels[3]*=1.f-ENGINE_ENDON_HOT*endon;
    /* Large on the screen. */
    const float big=crowd_weight(u_px,p.origin_y);
    levels[0]*=1.f-ENGINE_BIG_ORB*big;levels[1]*=1.f-ENGINE_BIG_PLUME*big;levels[2]*=1.f-ENGINE_BIG_HOT*big;levels[3]*=1.f-ENGINE_BIG_HOT*big;
    /* The eye near or inside the jet: the distance from the eye to its axis, node to tip. */
    {
        const float length=stretch*u_world;
        float along=-(to[0]*axis[0]+to[1]*axis[1]+to[2]*axis[2])*away; /* the eye's place along the axis from the node */
        if(along<0)along=0;
        if(along>length)along=length;
        float d2=0;
        for(unsigned i=0;i<3;i++){const float e=-to[i]*away-axis[i]*along;d2+=e*e;}
        const float clear=smooth01((sqrtf(d2)-ENGINE_GONE*u_world)/((ENGINE_CLEAR-ENGINE_GONE)*u_world));
        for(unsigned i=0;i<4;i++)levels[i]*=clear;
    }
    fx.engine_drawn=1;
    /* Behind the camera, beyond the far plane or off the screen: replaced, nothing to draw. */
    const float reach=SPRITE_HALF*(1.1f+1.12f*stretch);
    const float reach_world=reach*scale/256.f;
    if(p.t[2]+reach_world<p.near_z||p.t[2]-reach_world>p.far_z)return 1;
    if(p.t[2]>reach_world){
        const float z=p.t[2]-reach_world;
        if(fabsf(p.t[0])-reach_world>z*2.f*(p.origin_x+1)/p.focal_x*1.5f||fabsf(p.t[1])-reach_world>z*2.f*(p.origin_y+1)/p.focal_y*1.5f)return 1;
    }
    /* The long layers (plume and core) stretched along the axis about the node. */
    placement q=p;
    for(unsigned i=6;i<9;i++)q.a[i]*=stretch;
    q.eye[2]/=stretch;
    const float progress=fmodf((float)(tick%8160u)/ENGINE_LOOP_MS+unit(model),1.f);
    const unsigned skip=version==0?0u:version==1?1u<<3:1u<<2|1u<<3;
    const gp_fx_asset *asset=&gp_fx_assets[version][GP_FX_ASSET_ENGINE_JET];
    const uint64_t before=fx.stats.triangles;
    fx.glare_scale=ENGINE_GLARE*(1.f-big);fx.glare_engine=1;
    int ok=1;
    for(unsigned i=0;i<asset->layers&&i<4;i++){
        if(skip>>i&1||!(levels[i]>.002f))continue;
        const gp_fx_layer *layer=&asset->layer[i];
        fx.layer_stretch=i==1||i==2?stretch:1.f;
        fx.hot_rim=i==2||i==3?ENGINE_HOT_RIM:0.f;
        if(!emit(asset,layer,i==1||i==2?&q:&p,progress,0,layer->palette==GP_FX_PALETTE_GLOW?palette:layer->palette,levels[i])){
            fprintf(stderr,"[weapon-fx] %s: %s\n",asset->name,gp_render_error());ok=0;break;
        }
    }
    fx.glare_scale=fx.layer_stretch=1.f;fx.glare_engine=0;fx.hot_rim=0;
    const uint64_t drawn=fx.stats.triangles-before;
    fx.stats.triangles=before;fx.stats.engine_triangles+=drawn;fx.stats.engines++;
    return ok||drawn>0;
}
/* ------------------------------------------------------------------- EPP --
 * The EPP's ball, its glows and its hit (see the EPP, above). */
static float epp_flicker(uint32_t seed,uint32_t tick,float depth){
    const float t=(float)(tick%8192),phase=unit(seed)*6.2831853f;
    return 1.f+depth*(.11f*sinf(t*.031f+phase)+.08f*sinf(t*.071f+2.f*phase)+.05f*sinf(t*.113f));
}
static float epp_away(const int32_t a[3],const int32_t b[3]){
    const float d[3]={(float)(a[0]-b[0]),(float)(a[1]-b[1]),(float)(a[2]-b[2])};
    return sqrtf(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
}
/* Draw some layers of an asset (keep: one bit each) round a place, turned to
 * no side: every layer the EPP uses is round and faces the viewer. scale: world
 * units for each of the mesh's. inside: the camera passes through it slowly
 * (emit()). The head of the bolt lies far along the mesh, so the mesh is moved
 * to bring its centre to the place. Returns 0 when nothing could be drawn. */
static int epp_draw(int asset_id,unsigned keep,const int32_t at[3],float scale,float progress,int from,int to,const float levels[LAYER_SLOTS],int inside){
    static const float upright[9]={1,0,0,0,1,0,0,0,1};
    const gp_fx_asset *asset=&gp_fx_assets[0][asset_id];
    placement p;
    if(!camera(&p,at,upright,scale))return 0;
    float reach=0;const float *centre=NULL;
    for(unsigned i=0;i<asset->layers;i++)if(keep>>i&1&&levels[i]>0&&asset->layer[i].radius>reach){reach=asset->layer[i].radius;centre=asset->layer[i].centre;}
    if(!centre)return 1;
    reach*=scale*(inside?SHELL_CLEAR/SHELL_INSIDE:1.f);
    /* Behind the camera, beyond the far plane or off the screen (as replace()). */
    if(p.t[2]+reach<p.near_z||p.t[2]-reach>p.far_z)return 1;
    if(p.t[2]>reach){
        const float z=p.t[2]-reach;
        if(fabsf(p.t[0])-reach>z*2.f*(p.origin_x+1)/p.focal_x*1.5f||fabsf(p.t[1])-reach>z*2.f*(p.origin_y+1)/p.focal_y*1.5f)return 1;
    }
    const float across=sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]);
    const float unit_px=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*across:0;
    if(centre[0]!=0||centre[1]!=0||centre[2]!=0)for(unsigned q=0;q<3;q++){
        p.t[q]-=centre[0]*p.a[q]+centre[1]*p.a[3+q]+centre[2]*p.a[6+q];p.eye[q]+=centre[q];
    }
    fx.wide_shell=inside;
    const int drawn=draw_asset(asset_id,&p,reach,unit_px,progress,0,~keep,from,to,levels,NULL,-1,NULL);
    fx.wide_shell=0;
    return drawn;
}
/* One round layer alone, this many units in radius. */
static int epp_layer(int asset_id,unsigned layer,const int32_t at[3],float radius,int to,float level){
    if(!(level>0))return 1;
    const gp_fx_layer *l=&gp_fx_assets[0][asset_id].layer[layer];
    float levels[LAYER_SLOTS]={0};levels[layer]=level;
    return epp_draw(asset_id,1u<<layer,at,radius/l->radius,0,l->palette,to,levels,0);
}
/* What is left of an added layer this wide at this place (near_keep). */
static float epp_near(const int32_t at[3],float half_width){
    placement w;world_placement(&fx.view,&w);
    const float rel[3]={(float)(at[0]-fx.view.eye[0]),(float)(at[1]-fx.view.eye[1]),(float)(at[2]-fx.view.eye[2])};
    return near_keep(&w,rel,half_width);
}
/* What is left of the skin and its breath where the ball's own glow is this
 * large on the screen. It takes the eye from the ball no more than the glow
 * does, so near the camera it is dimmed, not taken away. */
static float epp_skin_keep(const int32_t at[3]){
    placement w;world_placement(&fx.view,&w);
    const float d=epp_away(at,fx.view.eye);
    if(!(d>1.f)||!(w.origin_y>0))return 0;
    const float s=w.focal_x*.5f*EPP_BODY_R*SPRITE_HALF/d/(2.f*w.origin_y);
    if(s<=EPP_SKIN_WHOLE)return 1.f;
    if(s<EPP_SKIN_HELD)return 1.f-(1.f-EPP_SKIN_FLOOR)*(s-EPP_SKIN_WHOLE)/(EPP_SKIN_HELD-EPP_SKIN_WHOLE);
    if(s<=EPP_SKIN_GOES)return EPP_SKIN_FLOOR;
    return s<EPP_SKIN_GONE?EPP_SKIN_FLOOR*(EPP_SKIN_GONE-s)/(EPP_SKIN_GONE-EPP_SKIN_GOES):0;
}
/* Medium: a light between two colours (t: 0 the first, 1 the second), this far off the place along a direction. */
static void epp_light(const int32_t at[3],const float up[3],float off,float reach,unsigned pa,float ha,unsigned pb,float hb,float t,float intensity){
    if(fx.level<2||!(intensity>.02f))return;
    placement w;world_placement(&fx.view,&w);
    float rel[3],cam[3],rgb[3];uint8_t a[3],b[3];
    for(unsigned k=0;k<3;k++)rel[k]=(float)(at[k]-fx.view.eye[k])+(up?up[k]*off:0.f);
    to_camera(&w,rel,cam);
    colour_at(pa,ha,1.f,a);colour_at(pb,hb,1.f,b);
    for(unsigned k=0;k<3;k++)rgb[k]=lerp((float)a[k],(float)b[k],t)/255.f*intensity;
    light_put(&w,cam,reach,rgb);
}
/* The heart, the skin and its breath of a ball that has turned. fade: what is left of them once the ball is gone. */
static void epp_turned(const missile *m,uint32_t tick,float fade){
    if(!m->turn_tick||(int32_t)(tick-m->turn_tick)<=0)return;
    const float h=SPRITE_HALF,since=(float)(tick-m->turn_tick),skin=epp_skin_keep(m->origin);
    const float level=fade*(since<EPP_TURN_MS?since/EPP_TURN_MS:1.f)*epp_flicker(m->seed,tick,1.f);
    epp_layer(GP_FX_ASSET_TRAIL_GLOW,1,m->origin,EPP_SKIN_R*h,PALETTE_EPP,EPP_SKIN*level*skin);
    /* The heart goes with the ball's own glow round it, which is the larger. */
    epp_layer(GP_FX_ASSET_BOLT,4,m->origin,EPP_HEART_R*h,PALETTE_EPP,EPP_HEART*level*epp_near(m->origin,EPP_BODY_R*h));
    if(!m->breath_tick)return;
    const float breath=(float)(tick-m->breath_tick)/EPP_THROB_MS;
    if(!(breath<1.f))return;
    const float radius=EPP_SKIN_R*h*(1.f+(EPP_THROB_R-1.f)*breath);
    epp_layer(GP_FX_ASSET_TRAIL_GLOW,1,m->origin,radius,PALETTE_EPP,EPP_THROB*(1.f-breath)*fade*skin);
}
/* A thin streak that leaves a place on a glow across the way it flies. */
static void epp_streak(const int32_t at[3],const float offset[3],const float vel[3],int pink,unsigned ball,uint32_t seed,uint32_t tick,float gravity,uint16_t life){
    float along[3]={vel[0],vel[1],vel[2]},u[3],v[3];
    if(normalise(along)<1e-3f)sphere_point(seed+11,along);
    const float helper[3]={fabsf(along[1])<.9f?0.f:1.f,fabsf(along[1])<.9f?1.f:0.f,0.f};
    cross3(helper,along,u);
    if(normalise(u)<1e-6f)return;
    cross3(along,u,v);
    particle *q=particle_new();if(!q)return;
    const float turn=6.2831853f*unit(seed+5),speed=14.f+16.f*unit(seed+6);
    for(unsigned k=0;k<3;k++)q->vel[k]=vel[k]*.25f+(u[k]*cosf(turn)+v[k]*sinf(turn))*speed;
    particle_at(q,at,offset);
    q->kind=P_SPARK;q->palette=pink?PALETTE_EPP:GP_FX_PALETTE_GLOW_BLUE;q->heat=pink?.8f:.88f;q->size=EPP_CRACKLE_SIZE*SPRITE_HALF;q->gravity=gravity;q->drag=420.f;
    q->life=life;q->born=tick;q->seed=seed;q->soft=6;q->hold=(uint16_t)ball;
}
/* A ball has struck: the crackle still off it goes out within EPP_QUENCH_MS, from the light it has. */
static void epp_quench(const missile *m,uint32_t tick){
    for(unsigned i=0;i<PARTICLES;i++){
        particle *q=&fx.particles[i];
        if(q->kind!=P_SPARK||q->soft!=6||q->hold!=(unsigned)(m-fx.missiles)+1u||tick<q->born)continue;
        const uint32_t age=tick-q->born,life=age+EPP_QUENCH_MS;
        if(life>=q->life)continue;
        q->heat*=powf((1.f-(float)age/(float)q->life)/(1.f-(float)age/(float)life),1.2f);q->life=(uint16_t)life;
    }
}
/* A trail glow of this ball has appeared: the ball turns on the first, breathes on every fourth and crackles on each. The two of a pair are one birth. */
static void epp_birth(missile *m,uint32_t tick){
    if(!m->turn_tick)m->turn_tick=tick?tick:1;
    if(m->births&&tick==m->birth_tick)return;
    m->birth_tick=tick;m->births++;
    if(EPP_THROB_EVERY>=1.f&&m->births%(unsigned)EPP_THROB_EVERY==0)m->breath_tick=tick?tick:1;
    if(tick-m->born<EPP_QUIET_MS||fx.live>PARTICLES-64)return; /* where pieces are short the crackle is the first to go */
    for(unsigned k=0;k<(unsigned)EPP_CRACKLE;k++){
        const uint32_t r=m->seed+tick*2654435761u+k*71u;
        float out[3];sphere_point(r,out);
        for(unsigned i=0;i<3;i++)out[i]*=SPRITE_HALF;
        epp_streak(m->origin,out,m->vel,k%3==2,(unsigned)(m-fx.missiles)+1u,r,tick,0,(uint16_t)(300+200*unit(r+3)));
    }
}
/* The sparks of a hit: blue ones and magenta ones over the half of space the
 * surface faces, three in five of them within 30 degrees of the surface. */
static void epp_sparks(const int32_t origin[3],const float n[3],unsigned blue,unsigned pink,uint32_t seed,uint32_t tick){
    const float helper[3]={fabsf(n[1])<.9f?0.f:1.f,fabsf(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    const float lift[3]={n[0]*EPP_HZ*.01f,n[1]*EPP_HZ*.01f,n[2]*EPP_HZ*.01f};
    for(unsigned k=0;k<blue+pink;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*67u;
        const float tilt=k%5<3?1.0471976f+.5235988f*unit(r):1.0471976f*sqrtf(unit(r)),turn=6.2831853f*unit(r+1),speed=23.f+32.f*unit(r+2);
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,lift);
        q->kind=P_SPARK;q->palette=k<blue?GP_FX_PALETTE_GLOW_BLUE:PALETTE_EPP;q->heat=k<blue?.88f:.8f;q->size=EPP_HIT_SPARK_SIZE*EPP_HZ;
        q->gravity=EPP_GRAVITY;q->drag=600.f;q->life=(uint16_t)(400+500*unit(r+3));q->born=tick;q->seed=r;q->soft=2;
    }
}
/* The glow over a burn, once for hits on one place within EPP_AFTER_GAP_MS. */
static void epp_glow(const int32_t at[3],const float n[3],uint32_t seed,uint32_t tick){
    if(!event_new(EVENT_EPP,at,EPP_BURN_REACH*EPP_HZ,tick,EPP_AFTER_GAP_MS))return;
    particle *q=particle_new();if(!q)return;
    particle_at(q,at,NULL);memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_AFTERGLOW;q->palette=PALETTE_EPP;q->heat=EPP_AFTER;q->size=EPP_AFTER_R*EPP_HZ;q->life=EPP_AFTER_MS;q->born=tick;q->seed=seed+7;q->soft=5;
}
/* A ball has struck a building or the ground: sparks every time, and more heat
 * for the burn that is there. A new burn asks for the smallest scorch, without
 * embers, and waits for the surface that scorch finds (epp_surface). */
static void epp_strike(const int32_t origin[3],const float n[3],uint32_t seed,uint32_t tick){
    epp_sparks(origin,n,(unsigned)EPP_HIT_SPARKS,(unsigned)EPP_HIT_SPARKS_EPP,seed,tick);
    for(unsigned i=0;i<PARTICLES;i++){
        particle *q=&fx.particles[i];
        if(q->kind!=P_HOTSPOT||q->soft!=5)continue;
        const int32_t at[3]={(int32_t)q->pos[0],(int32_t)q->pos[1],(int32_t)q->pos[2]};
        if(epp_away(at,origin)>=EPP_BURN_REACH*EPP_HZ)continue;
        q->heat=q->heat+EPP_BURN_STEP>1.f?1.f:q->heat+EPP_BURN_STEP;q->born=tick;
        epp_glow(at,q->normal,seed,tick);
        return;
    }
    gp_mark_hit h;memset(&h,0,sizeof h);
    h.kind=GP_MARK_SCORCH;h.spec=GP_MARK_BOMBLET;memcpy(h.origin,origin,sizeof h.origin);memcpy(h.normal,n,sizeof h.normal);
    h.seed=seed;h.reach=EPP_SCORCH;h.cold=1;h.within=EPP_SURFACE*EPP_HZ;
    epp_wait *w=&fx.epp_waits[fx.epp_wait_next%EPP_WAITS];
    if(!gp_surface_marks_hit(&h))return; /* no surface is looked for, so none is found */
    fx.epp_wait_next++;
    memcpy(w->origin,origin,sizeof w->origin);memcpy(w->normal,n,sizeof w->normal);w->tick=tick;w->seed=seed;w->used=1;
}
/* The surface of a hit is known, a frame after it, or known not to be there
 * (NULL): the burn lies on it, and has cooled since the hit's own moment. */
static void epp_surface(uint32_t seed,const double point[3]){
    for(unsigned i=0;i<EPP_WAITS;i++){
        epp_wait *w=&fx.epp_waits[i];
        if(!w->used||w->seed!=seed)continue;
        w->used=0;
        if(!point)return;
        const int32_t at[3]={(int32_t)floor(point[0]+.5),(int32_t)floor(point[1]+.5),(int32_t)floor(point[2]+.5)};
        particle *q=particle_new();
        if(q){
            particle_at(q,at,NULL);memcpy(q->normal,w->normal,sizeof q->normal);
            q->kind=P_HOTSPOT;q->palette=PALETTE_EPP;q->heat=EPP_BURN_HEAT;q->size=EPP_BURN_R*EPP_HZ;q->life=(uint16_t)EPP_BURN_MS;
            q->born=w->tick;q->seed=seed;q->soft=5;q->light=EPP_BURN_LIGHT_R*EPP_HZ;q->hold=(uint16_t)EPP_HAZE_MS;
        }
        epp_glow(at,w->normal,seed,w->tick);
        const float *n=w->normal,helper[3]={fabsf(n[1])<.9f?0.f:1.f,fabsf(n[1])<.9f?1.f:0.f,0.f};
        float u[3],v[3];cross3(helper,n,u);
        if(normalise(u)<1e-6f)return;
        cross3(n,u,v);
        for(unsigned k=0;k<sizeof epp_rim/sizeof *epp_rim;k++){
            if(!(q=particle_new()))return;
            const float turn=6.2831853f*(unit(seed+901u)+epp_rim[k].at/360.f),cu=cosf(turn)*epp_rim[k].away*EPP_HZ,sv=sinf(turn)*epp_rim[k].away*EPP_HZ;
            const float off[3]={u[0]*cu+v[0]*sv,u[1]*cu+v[1]*sv,u[2]*cu+v[2]*sv};
            particle_at(q,at,off);memcpy(q->normal,n,sizeof q->normal);
            q->kind=P_HOTSPOT;q->palette=PALETTE_EPP;q->heat=epp_rim[k].heat*EPP_RIM;q->size=epp_rim[k].size*EPP_HZ;q->life=epp_rim[k].life;q->born=w->tick;q->seed=seed+910u+k;q->soft=7;
        }
        return;
    }
}
/* The ball that was drawn within reach of this place at most so many frames ago: the nearest, or NULL. */
static missile *epp_ball(const int32_t origin[3],float reach,unsigned frames){
    missile *found=NULL;
    for(unsigned i=0;i<MISSILES;i++){
        missile *m=&fx.missiles[i];
        if(!m->used||m->fall!=FALL_EPP||fx.epp_step-m->seen_step>frames)continue;
        const float away=epp_away(origin,m->origin);
        if(away<reach){reach=away;found=m;}
    }
    return found;
}
/* This place is on the path of a ball that has not struck and was seen lately:
 * where the ball leaves the view, or the glows it left there come into it, the
 * engine first draws a glow long after the ball was near it. */
static int epp_path(const int32_t origin[3],uint32_t tick){
    for(unsigned i=0;i<MISSILES;i++){
        const missile *m=&fx.missiles[i];
        if(!m->used||m->fall!=FALL_EPP||tick<m->last_tick||tick-m->last_tick>EPP_LOST_MS)continue;
        const float on=m->hit?0.f:(float)(tick-m->last_tick);
        float a[3],b[3],bb=0,ab=0,away=0;
        for(unsigned k=0;k<3;k++){a[k]=(float)(origin[k]-m->start[k]);b[k]=(float)(m->origin[k]-m->start[k])+m->vel[k]*on;bb+=b[k]*b[k];ab+=a[k]*b[k];}
        const float s=bb>0?(ab<0?0:ab>bb?1.f:ab/bb):0;
        for(unsigned k=0;k<3;k++){const float d=a[k]-b[k]*s;away+=d*d;}
        if(away<EPP_GLOW_REACH*EPP_GLOW_REACH)return 1;
    }
    return 0;
}
/* An EPP struck this near at most so long ago. */
static int epp_struck(const int32_t origin[3],float reach,uint32_t within_ms,uint32_t tick){
    for(unsigned i=0;i<EPP_HITS;i++){
        const epp_hit *e=&fx.epp_hits[i];
        if(e->used&&tick>=e->tick&&tick-e->tick<=within_ms&&epp_away(origin,e->origin)<reach)return 1;
    }
    return 0;
}
/* A glow of the ball's: how much of its halo is left beside the ball, whose
 * skin serves the glows next to it. It comes back as the skin of a ball that is gone fades. */
static float epp_beside(const int32_t origin[3],uint32_t tick){
    float share=1.f;
    for(unsigned i=0;i<MISSILES;i++){
        const missile *m=&fx.missiles[i];
        if(!m->used||m->fall!=FALL_EPP||tick<m->last_tick||tick-m->last_tick>=EPP_END_MS)continue;
        float near_by=(epp_away(origin,m->origin)/SPRITE_HALF-1.2f)/1.3f;
        if(near_by>=1.f)continue;
        if(near_by<0)near_by=0;
        if(fx.epp_step-m->seen_step>1)near_by+=(1.f-near_by)*(float)(tick-m->last_tick)/(float)EPP_END_MS;
        if(near_by<share)share=near_by;
    }
    return share;
}
/* A shape that may be an EPP's: 1 its replacement is drawn, 0 the original draws, -1 it is not an EPP's. */
static int epp_replace(const gp_weapon_fx_source *source,uint32_t model,const int32_t origin[3],const int16_t basis[9],unsigned scale,uint32_t tick){
    const float unit_size=(float)scale/256.f,h=SPRITE_HALF*unit_size;
    if(fx.depth!=1)return -1; /* every shape of its stands alone */
    switch(source->kind){
    case GP_FX_MISSILE_GLOW:{
        if(source->variant==0&&scale==EPP_SCALE&&!parent_of(model)){
            /* The ball. A record that was something else's, or a ball's that has struck, is over: the engine uses a model again. */
            for(unsigned i=0;i<MISSILES;i++){missile *m=&fx.missiles[i];if(m->used&&m->model==model&&(m->fall!=FALL_EPP||m->hit||m->craft))m->used=0;}
            const float levels[LAYER_SLOTS]={EPP_BODY};
            if(!epp_draw(GP_FX_ASSET_TRAIL_GLOW,1u,origin,unit_size,0,GP_FX_PALETTE_GLOW,GP_FX_PALETTE_GLOW,levels,1))return 0;
            missile *m=missile_track(model,origin,tick,h,PALETTE_EPP);
            if(m->fall!=FALL_EPP){m->fall=FALL_EPP;memcpy(m->start,origin,sizeof m->start);}
            m->seen_step=fx.epp_step;m->over=0;
            fx.stats.effects++;fx.stats.kinds[source->kind]++;
            const uint32_t age=tick-m->born;
            if(!m->turn_tick&&age>=EPP_RISE_MS)m->turn_tick=m->born+EPP_RISE_MS;
            if((float)age<EPP_BLOOM_MS){
                const float t=(float)age/EPP_BLOOM_MS,radius=EPP_BLOOM_R*h*(1.f-.5f*t),level=EPP_BLOOM*(1.f-t)*epp_near(origin,radius>h?radius:h);
                const float bloom[LAYER_SLOTS]={level,0,level};
                if(level>0)epp_draw(GP_FX_ASSET_FLASH,1u<<0|1u<<2,origin,radius/SPRITE_HALF,t,GP_FX_PALETTE_FLASH,GP_FX_PALETTE_GLOW,bloom,0);
            }
            epp_turned(m,tick,1.f);
            float turned=m->turn_tick&&(int32_t)(tick-m->turn_tick)>0?(float)(tick-m->turn_tick)/EPP_TURN_MS:0.f;
            if(turned>1)turned=1;
            float rise=((float)age-EPP_LIGHT_FROM)/EPP_LIGHT_RISE;
            rise=rise<0?0:rise>1?1.f:rise;
            epp_light(origin,NULL,0,EPP_LIGHT_REACH,GP_FX_PALETTE_GLOW,.8f,PALETTE_EPP,.69f,turned,EPP_LIGHT*rise);
            return 1;
        }
        if(source->variant!=2)return -1;
        const instance *old=tracked(model,GP_FX_MISSILE_GLOW,tick);
        const int first=!old||scale>(unsigned)old->last_scale+1u;
        uint8_t kind=first?0:old->epp;
        missile *ball=NULL;
        if(first){
            if(scale>=360&&scale<=390&&epp_struck(origin,EPP_THROWN_REACH,EPP_THROWN_MS,tick))kind=EPP_THROWN;
            else if(scale<=EPP_GLOW_SCALE&&((ball=epp_ball(origin,EPP_GLOW_REACH,1))||epp_path(origin,tick)))kind=EPP_TRAVELS;
        }
        if(!kind)return -1;
        instance *it=track(model,source,tick,(uint16_t)scale,0);
        it->fresh=0;it->epp=kind;
        fx.stats.effects++;fx.stats.kinds[source->kind]++;
        if(ball)epp_birth(ball,tick);
        const float progress=1.f-(float)scale/(float)it->first_scale;
        if(kind==EPP_THROWN){
            drift(it,origin,tick);
            if(first)it->shed_tick=tick;
            const float levels[LAYER_SLOTS]={EPP_GLOW};
            if(!epp_draw(GP_FX_ASSET_MOTE,1u,origin,unit_size,progress,GP_FX_PALETTE_GLOW_VIOLET,GP_FX_PALETTE_GLOW_BLUE,levels,1))return 0;
            epp_layer(GP_FX_ASSET_MOTE,2,origin,EPP_THROWN_HALO_R*h,GP_FX_PALETTE_GLOW_BLUE,EPP_THROWN_HALO*epp_near(origin,EPP_THROWN_HALO_R*h));
            if(tick-it->shed_tick>=EPP_SHED_MS){
                it->shed_tick+=EPP_SHED_MS;
                float out[3];const uint32_t r=it->seed+tick*2654435761u;sphere_point(r,out);
                for(unsigned k=0;k<3;k++)out[k]*=h;
                epp_streak(origin,out,it->vel,0,0,r,tick,EPP_GRAVITY,300);
            }
            return 1;
        }
        if(kind==EPP_TRAVELS&&tick-it->born>=EPP_LINGER_MS&&(float)(it->first_scale-scale)>EPP_LINGERS*(float)(tick-it->born))it->epp=EPP_STAYS;
        const float flicker=epp_flicker(it->seed,tick,it->epp==EPP_STAYS?2.f:1.f),levels[LAYER_SLOTS]={EPP_GLOW*flicker};
        if(!epp_draw(GP_FX_ASSET_MOTE,1u,origin,unit_size,progress,GP_FX_PALETTE_GLOW_VIOLET,GP_FX_PALETTE_GLOW_BLUE,levels,1))return 0;
        epp_layer(GP_FX_ASSET_MOTE,2,origin,EPP_GLOW_HALO_R*h,GP_FX_PALETTE_GLOW_BLUE,
                  EPP_GLOW_HALO*flicker*epp_beside(origin,tick)*epp_near(origin,EPP_GLOW_HALO_R*h));
        return 1;
    }
    case GP_FX_FLASH:{
        /* A flash where a ball has just gone: its hit, on a building or on a
         * craft (epp_sweep tells them apart). It is drawn as every flash is. */
        const instance *old=tracked(model,GP_FX_FLASH,tick);
        missile *m=!old||scale>(unsigned)old->last_scale+1u?epp_ball(origin,EPP_HIT_NEAR,EPP_HIT_FRAMES):NULL;
        if(m)m->craft=1;
        return -1;
    }
    case GP_FX_BURST_HAZE:{
        const instance *old=tracked(model,GP_FX_BURST_HAZE,tick);
        const int first=!old||scale>(unsigned)old->last_scale+1u;
        missile *ball=NULL;
        if(first){
            /* A Starburst's dome has no record of that kind, but the marks' list knows it. */
            for(unsigned i=0;i<STRIKES;i++){
                const strike *s=&fx.strikes[i];
                if(s->kind==STRIKE_DOME&&s->model==model&&!memcmp(s->origin,origin,sizeof s->origin)&&tick-s->tick<=STRIKE_DOME_MS)return -1;
            }
            if(!(ball=epp_ball(origin,EPP_HIT_NEAR,EPP_HIT_FRAMES)))return -1;
        }else if(old->epp!=EPP_DOME)return -1;
        instance *it=track(model,source,tick,(uint16_t)scale,0);
        it->fresh=0;it->epp=EPP_DOME;
        float n[3]={(float)basis[6]/16384.f,(float)basis[7]/16384.f,(float)basis[8]/16384.f};
        const int flat=normalise(n)>.5f;
        if(ball){
            ball->hit=1;epp_quench(ball,tick);
            epp_hit *e=&fx.epp_hits[fx.epp_hit_next++%EPP_HITS];
            memcpy(e->origin,origin,sizeof e->origin);e->tick=tick;e->used=1;e->most=e->told=0;
            if(flat)epp_strike(origin,n,it->seed,tick);
            if(fx.trace)fprintf(stderr,"[weapon-fx] EPP hit at %d %d %d, %u ms after its ball was first drawn, %.0f units from its last place, %u births, normal %.2f %.2f %.2f\n",
                                (int)origin[0],(int)origin[1],(int)origin[2],(unsigned)(tick-ball->born),epp_away(origin,ball->origin),(unsigned)ball->births,n[0],n[1],n[2]);
        }
        const gp_fx_asset *dome=&gp_fx_assets[0][GP_FX_ASSET_IMPACT_HAZE];
        const float levels[LAYER_SLOTS]={EPP_HAZE};
        if(!epp_draw(GP_FX_ASSET_IMPACT_HAZE,1u,origin,unit_size*BURST_HAZE_SIZE,0,GP_FX_PALETTE_HAZE,GP_FX_PALETTE_HAZE_BLUE,levels,0))return 0;
        fx.stats.effects++;fx.stats.kinds[source->kind]++;
        /* The flash that stands with it keeps the share it has beside any burst haze. */
        hit_note(origin,dome->radius*unit_size*BURST_HAZE_SIZE,GP_FX_BURST_HAZE);
        float turned=(float)(tick-it->born)/(.45f*EPP_HAZE_MS);
        if(turned>1)turned=1;
        const float left=tick-it->born<(uint32_t)EPP_HAZE_MS?1.f-(float)(tick-it->born)/EPP_HAZE_MS:0.f;
        epp_light(origin,n,EPP_HIT_REACH*EPP_HZ*.12f,EPP_HIT_REACH*EPP_HZ,GP_FX_PALETTE_HAZE_BLUE,1.f,PALETTE_EPP,.69f,turned,
                  EPP_HIT_LIGHT*left*left);
        return 1;
    }
    case GP_FX_PLASMA:{
        /* The violet haze, which grows and shrinks within EPP_HAZE_MS: an EPP's only where one has just struck. */
        if(source->variant!=5||!epp_struck(origin,EPP_PULSE_REACH,(uint32_t)EPP_HAZE_MS+300u,tick))return -1;
        const float levels[LAYER_SLOTS]={EPP_PULSE};
        if(!epp_draw(GP_FX_ASSET_IMPACT_HAZE,1u,origin,unit_size*BURST_HAZE_SIZE,0,GP_FX_PALETTE_HAZE,PALETTE_EPP_PULSE,levels,0))return 0;
        fx.stats.effects++;fx.stats.kinds[source->kind]++;
        return 1;
    }
    default:return -1;
    }
}
/* Once a frame, before its shapes. A ball the engine has not drawn for longer
 * than its haze could have taken to appear, with a flash where it was and no
 * haze, has struck a craft: a few of a hit's sparks, back the way it came, and
 * nothing on any surface. */
static void epp_sweep(uint32_t tick){
    if(tick!=fx.epp_tick){fx.epp_tick=tick;fx.epp_step++;}
    if(fx.trace)for(unsigned i=0;i<EPP_HITS;i++){
        epp_hit *e=&fx.epp_hits[i];
        if(!e->used||e->told||tick<e->tick)continue;
        if(fx.live>e->most)e->most=fx.live;
        if(tick-e->tick>900u){e->told=1;fprintf(stderr,"[weapon-fx] EPP hit at %d %d %d: at most %u pieces alive at once\n",(int)e->origin[0],(int)e->origin[1],(int)e->origin[2],e->most);}
    }
    for(unsigned i=0;i<MISSILES;i++){
        missile *m=&fx.missiles[i];
        if(!m->used||m->fall!=FALL_EPP||m->over||fx.epp_step-m->seen_step<=EPP_HIT_FRAMES)continue;
        m->over=1;
        if(!m->craft||m->hit)continue;
        float back[3]={-m->vel[0],-m->vel[1],-m->vel[2]};
        if(normalise(back)>1e-3f)epp_sparks(m->origin,back,6,2,m->seed,tick);
        if(fx.trace)fprintf(stderr,"[weapon-fx] EPP strikes a craft at %d %d %d\n",(int)m->origin[0],(int)m->origin[1],(int)m->origin[2]);
    }
}
/* With the aftermath: the heart and the skin of a ball that is gone, for EPP_END_MS at its last place. */
static void epp_ends(void){
    uint32_t tick=0;
    if(!word(0x509e90,&tick))return;
    for(unsigned i=0;i<MISSILES;i++){
        const missile *m=&fx.missiles[i];
        if(!m->used||m->fall!=FALL_EPP||m->seen_step==fx.epp_step||tick<m->last_tick||tick-m->last_tick>=EPP_END_MS)continue;
        if(!fx.view.ok&&!view_read(&fx.view))return;
        epp_turned(m,tick,1.f-(float)(tick-m->last_tick)/(float)EPP_END_MS);
    }
}
/* ---------------------------------------------------------------- PLASMA --
 * The lance's glows and rings and its hit (see the PLASMA, above). */
/* A new frame: what stood on the screen in the last picture is kept beside it.
 * The game begins a frame twice in one picture and draws nothing between, so
 * only a frame whose world was completed is a picture. */
static void plasma_begin(void){
    plasma_spots *const lists[2]={&fx.plasma.glows,&fx.plasma.rings};
    for(unsigned i=0;i<2;i++){
        if(fx.plasma.shown){memcpy(lists[i]->old,lists[i]->now,sizeof lists[i]->now);lists[i]->old_count=lists[i]->count;}
        lists[i]->count=0;
    }
    fx.plasma.shown=0;fx.plasma.bead_count=0;
}
static unsigned plasma_over(const plasma_spot *list,unsigned count,const plasma_spot *s){
    unsigned n=0;
    if(s->r>0)for(unsigned i=0;i<count;i++)n+=list[i].r>0&&hypotf(list[i].x-s->x,list[i].y-s->y)<(list[i].r+s->r)*.8f;
    return n;
}
/* Its circle on the screen, from its place before the camera. */
static void plasma_circle(plasma_spot *s,const placement *p,const float cam[3],float radius){
    s->x=s->y=s->r=0;
    if(!(cam[2]>p->near_z))return;
    s->x=p->focal_x*.5f*cam[0]/cam[2];s->y=p->focal_y*.5f*cam[1]/cam[2];s->r=p->focal_x*.5f*radius/cam[2];
}
/* Note a glow and give the share of its halo's light it keeps among those that
 * overlap it on the screen (PLASMA_CROWD_EXP), itself among them. Counted from
 * the last picture, so that the order they are drawn in makes no difference. */
static float plasma_share(plasma_spots *list,const int32_t origin[3],const placement *p,float radius){
    plasma_spot s={{origin[0],origin[1],origin[2]},0,0,0};
    plasma_circle(&s,p,p->t,radius);
    const unsigned old=plasma_over(list->old,list->old_count,&s),now=plasma_over(list->now,list->count,&s);
    if(list->count<PLASMA_SPOTS)list->now[list->count++]=s;
    return powf((float)(old?old:1+now),-PLASMA_CROWD_EXP);
}
/* The wakes' glows that this frame shows, and the share one keeps among them. */
static void plasma_wakes(const placement *p,uint32_t tick){
    fx.plasma.wake_count=0;
    for(unsigned i=0;i<PARTICLES&&fx.plasma.wake_count<PLASMA_SPOTS;i++){
        const particle *q=&fx.particles[i];
        if(q->kind!=P_AFTERGLOW||q->soft!=6||tick-q->born>=q->life)continue;
        const float rel[3]={(float)(q->pos[0]-fx.view.eye[0]),(float)(q->pos[1]-fx.view.eye[1]),(float)(q->pos[2]-fx.view.eye[2])};
        float cam[3];to_camera(p,rel,cam);
        plasma_circle(&fx.plasma.wakes[fx.plasma.wake_count++],p,cam,q->size);
    }
}
static float plasma_wake_share(const placement *p,const float rel[3],float radius){
    float cam[3];to_camera(p,rel,cam);
    plasma_spot s={{0,0,0},0,0,0};plasma_circle(&s,p,cam,radius);
    const unsigned n=plasma_over(fx.plasma.wakes,fx.plasma.wake_count,&s);
    return powf((float)(n?n:1),-PLASMA_WAKE_CROWD);
}
static int plasma_beside(const plasma_spot *list,unsigned count,const int32_t origin[3]){
    for(unsigned i=0;i<count;i++)if(epp_away(list[i].origin,origin)<PLASMA_COMPANY)return 1;
    return 0;
}
/* Draw some layers of an asset (keep: one bit each) at a placement of its own. scale: world units for each of the mesh's. */
static int plasma_draw(int asset_id,unsigned keep,const placement *p,float scale,float progress,int from,int to,const float levels[LAYER_SLOTS],int inside){
    const gp_fx_asset *asset=&gp_fx_assets[0][asset_id];
    float reach=0;
    for(unsigned i=0;i<asset->layers;i++)if(keep>>i&1&&levels[i]>0&&asset->layer[i].radius>reach)reach=asset->layer[i].radius;
    if(!(reach>0))return 1;
    reach*=scale*(inside?SHELL_CLEAR/SHELL_INSIDE:1.f);
    /* Behind the camera, beyond the far plane or off the screen (as replace()). */
    if(p->t[2]+reach<p->near_z||p->t[2]-reach>p->far_z)return 1;
    if(p->t[2]>reach){
        const float z=p->t[2]-reach;
        if(fabsf(p->t[0])-reach>z*2.f*(p->origin_x+1)/p->focal_x*1.5f||fabsf(p->t[1])-reach>z*2.f*(p->origin_y+1)/p->focal_y*1.5f)return 1;
    }
    fx.wide_shell=inside;
    const int drawn=draw_asset(asset_id,p,reach,p->t[2]>p->near_z?p->focal_x*.5f/p->t[2]*scale:0,progress,0,~keep,from,to,levels,NULL,-1,NULL);
    fx.wide_shell=0;
    return drawn;
}
/* This glow is a lance's: which one's, and which of its glows. The engine lays
 * them one after another in a line, and draws the newest first. */
static void plasma_adopt(instance *it,const float axis[3],uint32_t tick){
    plasma_lance *l=NULL,*spare=&fx.plasma.lances[0];
    for(unsigned i=0;i<PLASMA_LANCES&&!l;i++){
        plasma_lance *c=&fx.plasma.lances[i];
        if(c->used&&tick>=c->laid_tick&&tick-c->laid_tick<=PLASMA_LAID_MS&&epp_away(c->origin,it->origin)<RIBBON_REACH&&
           axis[0]*c->axis[0]+axis[1]*c->axis[1]+axis[2]*c->axis[2]>.99f)l=c;
        else if(spare->used&&(!c->used||c->laid_tick<spare->laid_tick))spare=c;
    }
    if(!l){
        l=spare;memset(l,0,sizeof *l);l->used=1;l->seed=it->seed;memcpy(l->axis,axis,sizeof l->axis);
        if(fx.trace)fprintf(stderr,"[weapon-fx] PLASMA lance from %d %d %d at %u\n",(int)it->origin[0],(int)it->origin[1],(int)it->origin[2],(unsigned)tick);
    }
    memcpy(l->origin,it->origin,sizeof l->origin);l->laid_tick=tick;
    it->plasma=PLASMA_LANCE;it->lance=(uint8_t)(l-fx.plasma.lances);it->laid=l->laid++;
    it->waked=it->first_scale<PLASMA_WAKE_SCALE; /* first seen when it was nearly gone: it leaves no wake */
}
static void plasma_bead_add(const instance *it,unsigned scale){
    if(fx.plasma.bead_count<PLASMA_SPOTS)fx.plasma.beads[fx.plasma.bead_count++]=(plasma_bead){{it->origin[0],it->origin[1],it->origin[2]},
        gp_fx_assets[0][GP_FX_ASSET_TRAIL_GLOW].layer[0].radius*(float)scale/256.f,(float)scale,it->lance};
}
static int plasma_glow(instance *it,const int32_t origin[3],unsigned scale,uint32_t tick){
    const float unit_size=(float)scale/256.f;
    float spin[9];rotation(it->seed,spin);
    placement p;
    if(!camera(&p,origin,spin,unit_size))return 0;
    const float halo=gp_fx_assets[0][GP_FX_ASSET_TRAIL_GLOW].layer[1].radius*unit_size,ball=gp_fx_assets[0][GP_FX_ASSET_TRAIL_GLOW].layer[0].radius*unit_size;
    const float share=plasma_share(&fx.plasma.glows,origin,&p,halo),glow[LAYER_SLOTS]={1.f};
    plasma_bead_add(it,scale);
    fx.stats.effects++;fx.stats.kinds[GP_FX_MISSILE_GLOW]++;
    if(!it->waked&&scale<PLASMA_WAKE_SCALE){
        particle *q=particle_new();
        it->waked=1;
        if(q){
            particle_at(q,origin,NULL);
            q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_GLOW_PINK;q->heat=PLASMA_WAKE;q->size=PLASMA_WAKE_R;q->life=(uint16_t)PLASMA_WAKE_MS;q->born=tick;q->seed=it->seed;q->soft=6;
        }
    }
    /* Large on the screen the ball is no larger than the original's sprite. */
    const float size=unit_size*(1.f-PLASMA_BALL_NEAR*(p.t[2]>p.near_z?crowd_weight(p.focal_x*.5f*ball/p.t[2],p.origin_y):1.f));
    placement near_by;
    if(!camera(&near_by,origin,spin,size)||
       !plasma_draw(GP_FX_ASSET_TRAIL_GLOW,1u,&near_by,size,1.f-(float)scale/(float)it->first_scale,GP_FX_PALETTE_GLOW,GP_FX_PALETTE_GLOW_PINK,glow,1))return 0;
    const float grown=((float)scale-PLASMA_HALO_FROM)/PLASMA_HALO_OVER,left=grown<PLASMA_HALO_FLOOR?PLASMA_HALO_FLOOR:grown>1?1.f:grown;
    epp_layer(GP_FX_ASSET_TRAIL_GLOW,1,origin,halo,GP_FX_PALETTE_GLOW_PINK,PLASMA_HALO*left*epp_flicker(it->seed,tick,1.f)*share*epp_near(origin,PLASMA_NEAR_ON>0?halo:ball));
    const float pulse=(float)(tick-it->born)/PLASMA_THROB_MS;
    if(pulse<1.f&&PLASMA_THROB>0){
        const float radius=halo*(1.f+(PLASMA_THROB_GROW-1.f)*pulse);
        epp_layer(GP_FX_ASSET_TRAIL_GLOW,1,origin,radius,GP_FX_PALETTE_GLOW_PINK,PLASMA_THROB*(1.f-pulse)*share*epp_near(origin,PLASMA_NEAR_ON>0?radius:ball));
    }
    if(fx.level>1&&!(it->laid&3)){
        const float lit=PLASMA_LIGHT*(float)scale/(float)PLASMA_FULL,rgb[3]={230.f/255.f*lit,95.f/255.f*lit,250.f/255.f*lit};
        if(lit>.02f)light_put(&p,p.t,PLASMA_LIGHT_REACH,rgb);
    }
    return 1;
}
/* A ring is noted, for the glow it stands with. */
static void plasma_ring(const int32_t origin[3],const float axis[3],uint32_t tick){
    /* The glow it stands with is a lance's. One drawn before its ring in this frame was drawn as a Rocket's: it leaves their line for its own. */
    for(unsigned i=0;i<INSTANCES;i++){
        instance *it=&fx.instances[i];
        if(!it->used||it->kind!=GP_FX_MISSILE_GLOW||it->plasma!=PLASMA_PINK||fx.frame-it->born_frame>1||epp_away(it->origin,origin)>=PLASMA_COMPANY)continue;
        plasma_adopt(it,axis,tick);
        if(it->seen_frame!=fx.frame)continue;
        for(unsigned b=0;b<fx.bead_count;b++)if(fx.beads[b].serial==it->serial){fx.beads[b]=fx.beads[--fx.bead_count];break;}
        plasma_bead_add(it,it->last_scale);
    }
    if(fx.plasma.rings.count<PLASMA_SPOTS)fx.plasma.rings.now[fx.plasma.rings.count++]=(plasma_spot){{origin[0],origin[1],origin[2]},0,0,0};
}
/* The record of a ring. A lance's grows from PLASMA_RING_FIRST to PLASMA_RING_LAST, the one at the wall from
 * PLASMA_WALL_FIRST far past that, both evenly, so their scale tells how old they are where they come into view. One
 * at the wall that is first drawn when it is as large as a lance's is known once it passes PLASMA_RING_LAST. */
static plasma_hoop *plasma_hoop_of(uint32_t model,unsigned variant,unsigned scale,uint32_t tick){
    plasma_hoop *h=NULL,*oldest=&fx.plasma.hoops[0];
    for(unsigned i=0;i<PLASMA_HOOPS&&!h;i++){
        plasma_hoop *c=&fx.plasma.hoops[i];
        if(c->used&&c->model==model)h=c;
        else if(oldest->used&&(!c->used||c->last_tick<oldest->last_tick))oldest=c;
    }
    const int first=!h||tick<h->last_tick||tick-h->last_tick>400||variant<h->variant||scale<h->last_scale;
    if(first){
        if(!h)h=oldest;
        memset(h,0,sizeof *h);
        h->used=1;h->model=model;h->seed=hash(model^(tick*0x9e3779b9u));h->wall=scale<PLASMA_RING_FIRST;
    }
    if(first||(!h->wall&&scale>PLASMA_RING_LAST)){
        h->wall|=scale>PLASMA_RING_LAST;
        const float shape=h->wall?PLASMA_SHAPE_WALL_MS:PLASMA_SHAPE_MS,start=h->wall?PLASMA_WALL_FIRST:PLASMA_RING_FIRST,end=h->wall?PLASMA_WALL_LAST:PLASMA_RING_LAST;
        float age=((float)scale-start)/(end-start)*5.f*shape;
        if(age<(float)variant*shape)age=(float)variant*shape;
        if(age>((float)variant+1.f)*shape)age=((float)variant+1.f)*shape;
        h->age=age;h->held=age-(float)variant*shape;
        h->variant=(uint8_t)variant;
    }else{
        const float passed=(float)(tick-h->last_tick);
        h->age+=passed;h->held+=passed;
        if(variant!=h->variant){
            /* The new shape began since the last picture: when, its age tells. */
            const float since=h->age-(float)variant*(h->wall?PLASMA_SHAPE_WALL_MS:PLASMA_SHAPE_MS);
            h->variant=(uint8_t)variant;h->held=since<0?0:since>passed?passed:since;
        }
    }
    h->last_tick=tick;h->last_scale=(uint16_t)scale;
    return h;
}
/* The record of a violet haze or a point. A PLASMA's only shrink, an EPP's
 * haze grows first; the engine gives a model that is done with to another. */
static plasma_part *plasma_part_of(uint32_t model,unsigned variant,const int32_t origin[3],unsigned scale,uint32_t tick,int *first){
    plasma_part *found=NULL,*oldest=&fx.plasma.parts[0];
    for(unsigned i=0;i<PLASMA_PARTS&&!found;i++){
        plasma_part *q=&fx.plasma.parts[i];
        if(q->used&&q->model==model)found=q;
        else if(oldest->used&&(!q->used||q->last_tick<oldest->last_tick))oldest=q;
    }
    *first=!found||found->variant!=variant||tick<found->last_tick||tick-found->last_tick>400||
        scale>found->last_scale+(found->mine||variant==6?1u:700u);
    if(*first){
        if(!found)found=oldest;
        memset(found,0,sizeof *found);
        found->used=1;found->model=model;found->variant=(uint8_t)variant;found->born=tick;found->first_scale=(uint16_t)scale;
        found->seed=hash(model^(tick*0x9e3779b9u));memcpy(found->start,origin,sizeof found->start);
    }
    found->last_tick=tick;found->last_scale=(uint16_t)scale;
    return found;
}
/* The sparks of a hit from this one up to that. */
static void plasma_sparks(const plasma_hit *h,unsigned first,unsigned count,uint32_t tick){
    float n[3]={h->local[6],h->local[7],h->local[8]};
    normalise(n);
    const float helper[3]={fabsf(n[1])<.9f?0.f:1.f,fabsf(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    const float lift[3]={n[0]*PLASMA_CANNON*.03f,n[1]*PLASMA_CANNON*.03f,n[2]*PLASMA_CANNON*.03f};
    for(unsigned k=first;k<count;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=h->seed+k*31u;
        const float tilt=.35f+1.05f*unit(r),turn=6.2831853f*unit(r+1),speed=PLASMA_CANNON*PLASMA_SPARK_SPEED*(.004f+.007f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,h->origin,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_SPARK_PINK;q->heat=1.f;q->size=PLASMA_SPARK_SIZE*PLASMA_HZ;q->gravity=PLASMA_CANNON*1.6e-5f;q->drag=600.f;
        q->life=(uint16_t)(320+320*unit(r+3));q->born=tick;q->seed=r;q->soft=2;
    }
}
/* The hit at this place was on a craft: what it left on a surface goes. Returns 0 if none was just now: a
 * surface's point that comes into view late is small by then too. */
static int plasma_craft(const int32_t origin[3],uint32_t tick){
    int found=0;
    for(unsigned i=0;i<PLASMA_HITS;i++){
        plasma_hit *h=&fx.plasma.hits[i];
        if(!h->used||tick<h->tick||tick-h->tick>200||epp_away(h->origin,origin)>=PLASMA_POINT_NEAR)continue;
        if(!h->craft)plasma_sparks(h,(unsigned)PLASMA_SPARKS,(unsigned)PLASMA_CRAFT_SPARKS,tick);
        h->craft=1;found=1;
        for(unsigned k=0;k<PARTICLES;k++){particle *q=&fx.particles[k];if(q->kind==P_HOTSPOT&&q->soft==6&&q->seed==h->seed)q->kind=P_FREE;}
    }
    return found;
}
/* A lance has struck: sparks off the surface, and a scar, or more heat for the one that is there. */
static void plasma_strike(const int32_t origin[3],const float local[9],uint32_t seed,uint32_t tick){
    float n[3]={local[6],local[7],local[8]};
    if(!(normalise(n)>.5f))return;
    int craft=0;
    for(unsigned i=0;i<PLASMA_PARTS;i++){
        const plasma_part *q=&fx.plasma.parts[i];
        if(q->used&&q->variant==6&&q->first_scale>=PLASMA_POINT_FIRST&&q->first_scale<=PLASMA_CRAFT&&tick-q->born<=100&&epp_away(q->start,origin)<PLASMA_POINT_NEAR)craft=1;
    }
    if(fx.trace)fprintf(stderr,"[weapon-fx] PLASMA hit at %d %d %d, normal %.2f %.2f %.2f%s\n",(int)origin[0],(int)origin[1],(int)origin[2],n[0],n[1],n[2],craft?", a craft":"");
    plasma_hit *h=&fx.plasma.hits[fx.plasma.hit_next++%PLASMA_HITS];
    memset(h,0,sizeof *h);h->used=1;h->tick=tick;h->seed=seed;memcpy(h->origin,origin,sizeof h->origin);memcpy(h->local,local,sizeof h->local);
    h->craft=(uint8_t)craft;
    if(!craft){
        particle *scar=NULL;
        for(unsigned i=0;i<PARTICLES&&!scar;i++){
            particle *q=&fx.particles[i];
            if(q->kind!=P_HOTSPOT||q->soft!=6)continue;
            const float d[3]={(float)(q->pos[0]-origin[0]),(float)(q->pos[1]-origin[1]),(float)(q->pos[2]-origin[2])};
            if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<PLASMA_SCAR_REACH*PLASMA_SCAR_REACH)scar=q;
        }
        if(scar){scar->heat=scar->heat+PLASMA_SCAR_STEP>1.f?1.f:scar->heat+PLASMA_SCAR_STEP;scar->born=tick;memcpy(scar->normal,n,sizeof scar->normal);}
        else if((scar=particle_new())){
            particle_at(scar,origin,NULL);memcpy(scar->normal,n,sizeof scar->normal);
            scar->kind=P_HOTSPOT;scar->palette=GP_FX_PALETTE_GLOW_PINK;scar->heat=PLASMA_SCAR_HEAT;scar->size=PLASMA_SCAR*PLASMA_HZ;
            scar->life=(uint16_t)PLASMA_SCAR_MS;scar->born=tick;scar->seed=seed;scar->soft=6;scar->light=PLASMA_SCAR_LIGHT_R;
        }
    }
    plasma_sparks(h,0,(unsigned)(craft?PLASMA_CRAFT_SPARKS:PLASMA_SPARKS),tick);
}
/* A point of a craft's hit crackles: a spark from where it is now, every PLASMA_CRAFT_SPARK_MS. */
static void plasma_crackle(plasma_part *q,const int32_t origin[3],uint32_t tick){
    const float due=(float)q->shed*PLASMA_CRAFT_SPARK_MS;
    if((float)(tick-q->born)<due||due>=PLASMA_CRACKLE_MS)return;
    const uint32_t r=hash(q->seed+q->shed*53u);
    q->shed++;
    if(fx.live+PLASMA_CRACKLE_ROOM>PARTICLES)return;
    particle *s=particle_new();if(!s)return;
    float dir[3];sphere_point(r,dir);
    const float speed=PLASMA_CANNON*PLASMA_CRACKLE*(.004f+.007f*unit(r+2));
    for(unsigned i=0;i<3;i++)s->vel[i]=dir[i]*speed;
    particle_at(s,origin,NULL);
    s->kind=P_SPARK;s->palette=GP_FX_PALETTE_SPARK_PINK;s->heat=1.f;s->size=PLASMA_CRACKLE_SIZE;s->gravity=PLASMA_CANNON*1.6e-5f;s->drag=600.f;
    s->life=(uint16_t)(260+160*unit(r+3));s->born=tick;s->seed=r;s->soft=2;
}
/* With the aftermath: at medium the light of a hit on a craft. */
static void plasma_craft_lights(void){
    uint32_t tick=0;
    if(fx.level<2||!word(0x509e90,&tick))return;
    for(unsigned i=0;i<PLASMA_HITS;i++){
        const plasma_hit *h=&fx.plasma.hits[i];
        if(!h->used||tick<h->tick)continue;
        if(h->craft&&(float)(tick-h->tick)<PLASMA_CRACKLE_MS&&(fx.view.ok||view_read(&fx.view))){
            const float lit=PLASMA_CRAFT_LIGHT*(1.f-(float)(tick-h->tick)/PLASMA_CRACKLE_MS),rgb[3]={193.f/255.f*lit,127.f/255.f*lit,161.f/255.f*lit};
            const float rel[3]={(float)(h->origin[0]-fx.view.eye[0]),(float)(h->origin[1]-fx.view.eye[1]),(float)(h->origin[2]-fx.view.eye[2])};
            placement w;world_placement(&fx.view,&w);
            float cam[3];to_camera(&w,rel,cam);
            if(lit>.02f)light_put(&w,cam,PLASMA_SCAR_LIGHT_R,rgb);
        }
    }
}
/* Its ring: the line and its ember, and at the wall the wash, the arcs and the filaments. */
static int plasma_ring_draw(uint32_t model,unsigned variant,const int32_t origin[3],const float local[9],unsigned scale,uint32_t tick){
    const plasma_hoop *h=plasma_hoop_of(model,variant,scale,tick);
    placement p;
    if(!ring_atlas.texture||!camera(&p,origin,local,(float)scale/256.f))return 0;
    fx.stats.effects++;fx.stats.kinds[GP_FX_PLASMA]++;
    /* Behind the camera, beyond the far plane or off the screen (as replace()). */
    const float line=gp_fx_ring_line*(float)scale/256.f,reach=line*(h->wall?FX_RING_REACH:gp_fx_ring_line_band[1]);
    if(p.t[2]+reach<p.near_z||p.t[2]-reach>p.far_z)return 1;
    if(p.t[2]>reach){
        const float z=p.t[2]-reach;
        if(fabsf(p.t[0])-reach>z*2.f*(p.origin_x+1)/p.focal_x*1.5f||fabsf(p.t[1])-reach>z*2.f*(p.origin_y+1)/p.focal_y*1.5f)return 1;
    }
    const float across=sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]),pixels=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*across*gp_fx_ring_line:1e9f;
    const float part=h->held/(h->wall?PLASMA_SHAPE_WALL_MS:PLASMA_SHAPE_MS);
    return ring_plasma(&p,((float)variant+(part>1.f?1.f:part))/5.f,h->wall,pixels,h->age,h->seed,h->wall?epp_flicker(h->seed,tick,1.f):1.f);
}
/* One of the six points it throws: a small ball, a star upright on the screen, and a halo. */
static int plasma_point(const plasma_part *q,const int32_t origin[3],unsigned scale,uint32_t tick){
    const gp_fx_asset *mote=&gp_fx_assets[0][GP_FX_ASSET_MOTE];
    const float unit_size=(float)scale/256.f,progress=1.f-(float)scale/(float)q->first_scale,flicker=epp_flicker(q->seed,tick,1.f);
    const float ball[LAYER_SLOTS]={1.f},halo=mote->layer[2].radius*unit_size;
    if(!epp_draw(GP_FX_ASSET_MOTE,1u,origin,unit_size*PLASMA_POINT_BALL,progress,GP_FX_PALETTE_GLOW_VIOLET,GP_FX_PALETTE_GLOW_BLUE,ball,1))return 0;
    epp_layer(GP_FX_ASSET_MOTE,2,origin,halo,GP_FX_PALETTE_GLOW_BLUE,(q->craft?PLASMA_CRAFT_HALO:PLASMA_POINT_HALO)*flicker*epp_near(origin,halo));
    /* The screen's right, up and towards the eye, in the world: the camera's matrix has the field of view in its columns. */
    float screen[9];
    for(unsigned k=0;k<3;k++){for(unsigned j=0;j<3;j++)screen[k*3+j]=fx.view.c[j*3+k]*(k==2?-1.f:1.f);normalise(screen+k*3);}
    placement p;const float star[LAYER_SLOTS]={0,PLASMA_POINT_STAR*flicker*epp_near(origin,mote->layer[1].radius*unit_size)};
    if(camera(&p,origin,screen,unit_size))(void)plasma_draw(GP_FX_ASSET_MOTE,2u,&p,unit_size,progress,GP_FX_PALETTE_MOTE,GP_FX_PALETTE_GLOW_BLUE,star,0);
    return 1;
}
/* A shape that may be a PLASMA's: 1 its replacement is drawn, 0 the original draws, -1 it is not a PLASMA's. */
static int plasma_replace(const gp_weapon_fx_source *source,uint32_t model,const int32_t origin[3],const int16_t basis[9],unsigned scale,uint32_t tick){
    if(fx.depth!=1||(source->kind!=GP_FX_PLASMA&&(source->kind!=GP_FX_MISSILE_GLOW||source->variant!=3)))return -1; /* every shape of its stands alone */
    float local[9];
    for(unsigned i=0;i<9;i++)local[i]=(float)basis[i]/16384.f;
    const float unit_size=(float)scale/256.f;
    if(source->kind==GP_FX_MISSILE_GLOW){
        instance *it=track(model,source,tick,(uint16_t)scale,0);
        if(it->fresh){it->plasma=PLASMA_PINK;it->born_frame=fx.frame;it->fresh=0;}
        memcpy(it->origin,origin,sizeof it->origin);it->seen_frame=fx.frame;
        if(it->plasma==PLASMA_PINK&&fx.frame-it->born_frame<=1&&(plasma_beside(fx.plasma.rings.now,fx.plasma.rings.count,origin)||
           plasma_beside(fx.plasma.rings.old,fx.plasma.rings.old_count,origin)))plasma_adopt(it,&local[6],tick);
        return it->plasma==PLASMA_LANCE?plasma_glow(it,origin,scale,tick):-1;
    }
    if(source->variant<5){plasma_ring(origin,&local[6],tick);return plasma_ring_draw(model,source->variant,origin,local,scale,tick);}
    int first=0;
    plasma_part *q=plasma_part_of(model,source->variant,origin,scale,tick,&first);
    if(source->variant==5){
        if(first&&scale>=PLASMA_HAZE_FIRST){q->mine=1;plasma_strike(origin,local,q->seed,tick);}
        if(!q->mine)return -1;
        const float size=unit_size*BURST_HAZE_SIZE;
        placement p;
        if(!camera(&p,origin,local,size))return 0;
        const float levels[LAYER_SLOTS]={PLASMA_HAZE*(.5f+.5f*epp_near(origin,gp_fx_assets[0][GP_FX_ASSET_IMPACT_HAZE].radius*size))};
        if(!plasma_draw(GP_FX_ASSET_IMPACT_HAZE,1u,&p,size,0,GP_FX_PALETTE_HAZE,PALETTE_PLASMA,levels,0))return 0;
    }else{
        /* The engine may draw the points before the haze they fly from: a point has a few frames to be known. */
        if(!q->mine&&q->first_scale>=PLASMA_POINT_FIRST&&tick-q->born<=150)for(unsigned i=0;i<PLASMA_PARTS&&!q->mine;i++){
            const plasma_part *haze=&fx.plasma.parts[i];
            if(!haze->used||haze->variant!=5||!haze->mine||tick<haze->last_tick||tick-haze->last_tick>100||epp_away(q->start,haze->start)>=PLASMA_POINT_NEAR)continue;
            q->mine=1;
            q->craft=(uint8_t)(q->first_scale<=PLASMA_CRAFT&&plasma_craft(haze->start,tick));
        }
        if(!q->mine)return -1;
        if(!plasma_point(q,origin,scale,tick))return 0;
        if(q->craft)plasma_crackle(q,origin,tick);
    }
    fx.stats.effects++;fx.stats.kinds[GP_FX_PLASMA]++;
    return 1;
}
/* ---------------------------------------------------------------- BEACON --
 * The BEACON's flare and the SUPPLIES crate's lamp (see the BEACON, above). */
/* By the glow's variant: red-gold, green, blue. */
static const uint8_t beacon_palettes[3]={GP_FX_PALETTE_GLOW,GP_FX_PALETTE_GLOW_GREEN,GP_FX_PALETTE_GLOW_BLUE};
static const uint8_t beacon_hearts[3]={GP_FX_CARD_BEACON_HEART_RED,GP_FX_CARD_BEACON_HEART_GREEN,GP_FX_CARD_BEACON_HEART_BLUE};
static const uint8_t beacon_puff_sets[3]={GP_FX_CARD_BEACON_PUFF_RED,GP_FX_CARD_BEACON_PUFF_GREEN,GP_FX_CARD_BEACON_PUFF_BLUE};
static float beacon_heart_level(unsigned glow){return glow==1?BEACON_HEART_GREEN:glow==2?BEACON_HEART_BLUE:BEACON_HEART_RED;}
static float beacon_fly_level(unsigned glow){return glow==1?BEACON_FLY_GREEN:glow==2?BEACON_FLY_BLUE:BEACON_FLY_RED;}
static float beacon_halo_radius(float scale){return gp_fx_assets[0][GP_FX_ASSET_MOTE].layer[2].radius*scale/256.f;}
/* The crate's round glow. Returns 0 when nothing could be drawn. */
static int lamp_ball(const int32_t at[3],float scale,unsigned palette,float level){
    const float levels[LAYER_SLOTS]={level};
    return epp_draw(GP_FX_ASSET_MOTE,1u,at,scale/256.f,0,GP_FX_PALETTE_GLOW_VIOLET,(int)palette,levels,0);
}
/* Medium: what a lamp casts, from a place this far off it; less where its halo is large on the screen. */
static void lamp_light(const int32_t at[3],const float off[3],float halo_radius,unsigned palette,float reach,float level){
    if(fx.level<2||!(level>.02f))return;
    placement w;world_placement(&fx.view,&w);
    float rel[3],cam[3];
    for(unsigned k=0;k<3;k++)rel[k]=(float)(at[k]-fx.view.eye[k])+off[k];
    to_camera(&w,rel,cam);
    light_at(&w,cam,reach,palette,BEACON_LIGHT_HEAT,level*(BEACON_CLOSE+(1.f-BEACON_CLOSE)*epp_near(at,halo_radius)));
}
/* Where a BEACON should be now: it flies on along its way while it is not seen, unless it stands. */
static float beacon_away(const beacon *b,const int32_t origin[3],uint32_t tick){
    const float on=b->stood_tick?0.f:(float)(tick-b->m.last_tick);
    float a[3],v[3],vv=0,av=0,away=0;
    for(unsigned k=0;k<3;k++){a[k]=(float)(origin[k]-b->m.origin[k]);v[k]=b->m.vel[k]*on;vv+=v[k]*v[k];av+=a[k]*v[k];}
    const float t=vv>0?(av<0?0:av>vv?1.f:av/vv):0; /* it may have stopped on the way */
    for(unsigned k=0;k<3;k++){const float d=a[k]-v[k]*t;away+=d*d;}
    return sqrtf(away)-(b->m.moved?0.f:BEACON_SPEED*on); /* its way is not known in its second frame */
}
/* The record this glow belongs to, or NULL. */
static beacon *beacon_find(uint32_t model,unsigned variant,const int32_t origin[3],unsigned scale,uint32_t tick){
    beacon *found=NULL;
    for(unsigned i=0;i<BEACONS;i++){
        beacon *b=&fx.beacons[i];
        if(!b->used||b->variant!=variant||tick<b->m.last_tick||(b->lit_tick&&scale<BEACON_LIT))continue;
        if(b->state==BEACON_REJECTED){if(b->m.model==model&&scale<=b->scale+1u)found=b;continue;}
        /* One the engine draws again after a while is known by its size and place: nothing else has that size there. */
        if((b->lost||b->gone_tick||b->m.model!=model)&&(!b->lit_tick||scale<145||scale>168))continue;
        if(beacon_away(b,origin,tick)<BEACON_PLACE)found=b;
    }
    return found;
}
static void beacon_move(beacon *b,const int32_t origin[3],uint32_t tick){
    missile *m=&b->m;
    const uint32_t dt=tick-m->last_tick;
    if(!dt)return;
    float d[3];
    for(unsigned k=0;k<3;k++){d[k]=(float)(origin[k]-m->origin[k])/(float)dt;m->vel[k]=d[k];}
    const float speed=normalise(d);
    if(speed<BEACON_STILL){
        if(!b->still)b->halt_tick=m->last_tick; /* it was there then already */
        if(b->still<255)b->still++;
    }else{b->still=0;m->moved=1;memcpy(b->dir,d,sizeof b->dir);}
    memcpy(m->origin,origin,sizeof m->origin);m->last_tick=tick;
}
static void beacon_spark(const beacon *b,const float vel[3],float half_width,float heat,uint16_t life,uint32_t seed,uint32_t tick){
    particle *q=particle_new();if(!q)return;
    memcpy(q->vel,vel,sizeof q->vel);particle_at(q,b->m.origin,NULL);
    q->kind=P_SPARK;q->palette=b->m.palette;q->heat=heat;q->size=half_width*BEACON_SIZE;
    q->gravity=BEACON_CANNON*1.6e-5f;q->drag=600.f;q->life=life;q->born=tick;q->seed=seed;q->soft=2;
}
/* What is left of something this wide at a BEACON this close to the camera: all of it where its half-width is `from` of
 * the screen's height, nothing at `gone`. */
static float beacon_part(const int32_t at[3],float half_width,float from,float gone){
    placement w;world_placement(&fx.view,&w);
    const float rel[3]={(float)(at[0]-fx.view.eye[0]),(float)(at[1]-fx.view.eye[1]),(float)(at[2]-fx.view.eye[2])};
    return near_part(&w,rel,half_width,from,gone-from);
}
static float beacon_near(const int32_t at[3],float half_width){return beacon_part(at,half_width,BEACON_NEAR_FROM,BEACON_NEAR_GONE);}
/* Where something of this radius round a BEACON is drawn: nearer to the eye by
 * pull (0 to 1) of what beacon_nearer says. On the screen it stands where it
 * would, and is as large once its size is multiplied by what is returned, but
 * the wall behind it no longer cuts it. */
static float beacon_pull(float pull,const int32_t at[3],float radius,int32_t out[3]){
    const float share=pull>0?pull*beacon_nearer(radius,epp_away(at,fx.view.eye)):0.f;
    for(unsigned k=0;k<3;k++)out[k]=at[k]+(int32_t)((float)(fx.view.eye[k]-at[k])*share);
    return 1.f-share;
}
/* The sputter: nearly full light six steps of 20 ms in ten, and dips to 1 - depth at most in the others, over a slow and
 * a fast wave. */
static float beacon_flicker(uint32_t seed,uint32_t tick,float depth){
    const float a=.5f+.5f*(float)sin(fmod((double)tick*.045,6.283185307179586)+(double)unit(seed+1u)*6.283185307179586);
    const float b=.5f+.5f*(float)sin(fmod((double)tick*.113,6.283185307179586)+(double)unit(seed+2u)*6.283185307179586);
    const float c=(unit(seed+hash(tick/20u))-.6f)/.4f;
    return 1.f-depth*(.25f*(.6f*a*b+.4f*a)+.75f*(c>0?c:0));
}
/* One of the lamp's two cards as it is now: its picture and its turn. Its size and its light are the caller's. */
static part_card beacon_card(const beacon *b,unsigned second,uint32_t tick){
    const double age=(double)(tick-b->m.born),at=fmod(age/(second?205.:150.)+(second?.37:0.),1.)*GP_FX_BEACON_LOOP;
    const int k=(int)at%GP_FX_BEACON_LOOP;
    return (part_card){.first=beacon_hearts[b->variant],.parts=2,.a=k,.b=(k+1)%GP_FX_BEACON_LOOP,.t=(float)(at-floor(at)),
        .turn=(float)fmod((second?2.4:0.)+(second?-1.:1.)*BEACON_SPIN*age*.001,6.283185307179586),.mirror=second!=0,.bloom=BEACON_LAMP_BLOOM};
}
/* Draw a card of this half-width at a BEACON, nearer to the eye by its pull. */
static int beacon_card_draw(float pull,const int32_t at[3],float half,part_card *card){
    int32_t place[3];
    card->half=half*beacon_pull(pull,at,half,place);
    return part_card_draw(place,card);
}
/* The lamp. scale: the engine's, a new one every 70 ms. */
static int beacon_heart(const beacon *b,float scale,uint32_t tick){
    const float half=SPRITE_HALF*scale/256.f,keep=1.f-BEACON_HEART_LOSS*(1.f-beacon_part(b->m.origin,half,BEACON_HEART_FROM,BEACON_HEART_NEAR));
    for(unsigned i=0;i<2;i++){
        part_card card=beacon_card(b,i,tick);
        card.level=beacon_heart_level(b->variant)*keep*beacon_flicker(b->m.seed+i*97u,tick,BEACON_HEART_DEPTH);
        if(!beacon_card_draw(b->pull,b->m.origin,half,&card))return 0;
    }
    return 1;
}
/* A pulse: a copy of the lamp's first card that grows as it fades. t: 0 to 1. */
static void beacon_pulse(const beacon *b,float t,float level,uint32_t tick){
    if(!(t<1.f))return;
    const float left=(1.f-t)*(1.f-t),half=SPRITE_HALF*BEACON_SCALE/256.f*(1.f+(BEACON_GROW-1.f)*(1.f-left));
    part_card card=beacon_card(b,0,tick);
    card.turn+=1.1f;card.level=level*left*beacon_near(b->m.origin,half);
    (void)beacon_card_draw(b->pull,b->m.origin,half,&card);
}
/* The line and the drizzle of one that flies. */
static void beacon_flight(beacon *b,uint32_t tick){
    missile *m=&b->m;
    if(!m->moved||b->still)return;
    wake *tip=m->newest?&fx.wakes[m->newest-1]:NULL;
    if(tip&&(!tip->used||tip->serial!=m->serial))tip=NULL;
    const unsigned life=(unsigned)BEACON_LINE_MS,heat=(unsigned)(BEACON_LINE_HEAT*255.f+.5f);
    int points=0;
    if(!tip){m->newest=fall_point(m,tick,0,life,heat);fx.wakes[m->newest-1].slim=1;points=1;}
    else{memcpy(tip->origin,m->origin,sizeof tip->origin);tip->born=tick;points=tick-m->drop_tick>=WAKE_STEP_MS;}
    if(points){m->newest=fall_point(m,tick,m->newest,life,heat);fx.wakes[m->newest-1].slim=1;m->drop_tick=tick;}
    if(!(BEACON_DRIZZLE_MS>0)||(float)(tick-b->drizzle_tick)<BEACON_DRIZZLE_MS)return;
    b->drizzle_tick=tick;
    if(fx.live>PARTICLES-64)return; /* where pieces are short the drizzle is the first to go */
    const uint32_t r=m->seed+tick*2654435761u;
    float side[3],vel[3];sphere_point(r,side);
    const float along=side[0]*b->dir[0]+side[1]*b->dir[1]+side[2]*b->dir[2];
    for(unsigned k=0;k<3;k++)side[k]-=along*b->dir[k];
    if(normalise(side)<1e-3f)return;
    for(unsigned k=0;k<3;k++)vel[k]=m->vel[k]*.15f+side[k]*1.5f;
    beacon_spark(b,vel,.02f,.88f,(uint16_t)(600+500*unit(r+3)),r,tick);
}
static void beacon_light(beacon *b,float level){
    const float back=b->stood_tick?-BEACON_LIGHT_OFF:0.f,off[3]={b->dir[0]*back,b->dir[1]*back,b->dir[2]*back};
    lamp_light(b->m.origin,off,beacon_halo_radius(BEACON_SCALE),b->m.palette,BEACON_LIGHT_REACH,level);
}
static void beacon_ignite(beacon *b,uint32_t tick){
    b->lit_tick=tick?tick:1;b->drizzle_tick=tick;
    for(unsigned k=0;k<(unsigned)BEACON_IGNITE_SPARKS;k++){
        const uint32_t r=b->m.seed+k*37u;
        float vel[3];sphere_point(r,vel);
        const float speed=.8f*BEACON_CANNON*(.004f+.007f*unit(r+2));
        for(unsigned i=0;i<3;i++)vel[i]=vel[i]*speed+b->m.vel[i];
        beacon_spark(b,vel,.02f,1.f,(uint16_t)(300+300*unit(r+3)),r,tick);
    }
    if(fx.trace)fprintf(stderr,"[weapon-fx] BEACON %u lights at %d %d %d, %u ms after it was first drawn\n",
                        b->variant,(int)b->m.origin[0],(int)b->m.origin[1],(int)b->m.origin[2],(unsigned)(tick-b->m.born));
}
/* Everything a lit one adds to its lamp. */
static void beacon_lit(beacon *b,uint32_t tick){
    const float lit=(float)(tick-b->lit_tick);
    beacon_pulse(b,lit/BEACON_IGNITE_MS,BEACON_IGNITE,tick);
    if(!b->stood_tick){
        beacon_flight(b,tick);
        b->light=BEACON_LIGHT_FLY*(lit<BEACON_RISE_MS?lit/BEACON_RISE_MS:1.f);
    }else{
        /* It beats from its arrival, which has a pulse of its own. */
        const float since=(float)(tick-b->stood_tick),beats=BEACON_BEAT_MS>0?floorf(since/BEACON_BEAT_MS):0.f,t=since-beats*BEACON_BEAT_MS;
        beacon_pulse(b,since/BEACON_IGNITE_MS,BEACON_IGNITE,tick);
        if(beats>0)beacon_pulse(b,t/BEACON_BEAT_GROW_MS,BEACON_BEAT,tick);
        const float beat=1.f-t/BEACON_BEAT_GROW_MS;
        b->light=BEACON_LIGHT_LOW+BEACON_LIGHT_BEAT*(BEACON_BEAT_MS>0&&beat>0?beat:0.f);
    }
    beacon_light(b,b->light);
}
/* Returns 0 when the engine is to draw its own sprite: the atlas was refused. The line, the sparks and the light stay. */
static int beacon_glow(uint32_t model,unsigned variant,const int32_t origin[3],unsigned scale,uint32_t tick){
    beacon *b=beacon_find(model,variant,origin,scale,tick);
    if(!b){
        /* A new one: first drawn at scale 16. A glow that shrinks through 16 has a record of its own already. */
        const instance *old=tracked(model,GP_FX_MISSILE_GLOW,tick);
        if(scale!=BEACON_UNLIT||(old&&scale<=(unsigned)old->last_scale+1u)||
           (variant==2&&(epp_ball(origin,EPP_GLOW_REACH,1)||epp_path(origin,tick))))return -1;
        b=&fx.beacons[0];
        for(unsigned i=1;i<BEACONS&&b->used;i++)if(!fx.beacons[i].used||fx.beacons[i].m.last_tick<b->m.last_tick)b=&fx.beacons[i];
        memset(b,0,sizeof *b);
        b->used=1;b->variant=(uint8_t)variant;b->state=BEACON_CANDIDATE;
        b->m.used=1;b->m.model=model;b->m.born=b->m.last_tick=tick;b->m.serial=++fx.serial;b->m.seed=hash(model^(fx.serial*0x9e3779b9u));
        b->m.size=BEACON_SIZE;b->m.palette=beacon_palettes[variant];memcpy(b->m.origin,origin,sizeof b->m.origin);
        fx.stats.missiles++;
    }
    b->m.model=model;b->scale=(uint16_t)scale;b->drawn=1;b->lost=0;b->gone_tick=0;
    beacon_move(b,origin,tick);
    if(b->state==BEACON_CANDIDATE){
        if(scale>BEACON_LIT)b->state=BEACON_CONFIRMED;
        else if(tick-b->m.born>BEACON_KNOWN_MS)b->state=BEACON_REJECTED;
    }
    if(b->state==BEACON_REJECTED)return -1; /* as any glow, for the rest of its life */
    if(!b->lit_tick&&scale>BEACON_LIT)beacon_ignite(b,tick);
    if(b->lit_tick&&!b->stood_tick&&b->still>=BEACON_STILL_FRAMES){
        b->stood_tick=tick?tick:1;
        if(fx.trace)fprintf(stderr,"[weapon-fx] BEACON %u stands at %d %d %d, %u ms after it was first drawn\n",
                            b->variant,(int)origin[0],(int)origin[1],(int)origin[2],(unsigned)(tick-b->m.born));
    }
    const float stood=b->stood_tick?(float)(tick-b->stood_tick)/BEACON_PULL_MS:0.f;
    b->pull=stood<1.f?stood:1.f;
    const int drawn=cards.art.texture&&beacon_heart(b,(float)scale,tick);
    fx.stats.effects++;fx.stats.kinds[GP_FX_MISSILE_GLOW]++;
    if(b->lit_tick)beacon_lit(b,tick);
    return drawn;
}
/* The seed of a puff. The engine gives a puff no name: only its colour, its place and its size, frame by frame. So it is
 * the one of the last frame that would be nearest its size by now and can have come here, or else a new one. Two are born
 * at least 40 ms apart, 11 of scale. */
static uint32_t beacon_seed(unsigned glow,const int32_t origin[3],unsigned scale,uint32_t tick){
    beacon_puff *found=NULL;float best=6.f;
    for(unsigned i=0;i<fx.beacon_old_count;i++){
        beacon_puff *o=&fx.beacon_old[i];
        if(o->used||o->glow!=glow||tick<o->tick||tick-o->tick>BEACON_PUFF_LOST_MS)continue;
        const float dt=(float)(tick-o->tick),off=fabsf((float)o->scale+BEACON_PUFF_GROWS*dt-(float)scale);
        if(off<=best&&(!found||off<best)&&epp_away(origin,o->origin)<=40.f*dt+200.f){best=off;found=o;}
    }
    if(!found)return hash(++fx.beacon_births);
    found->used=1;return found->seed;
}
/* One of a BEACON's puffs: it is drawn with all the others once the world is
 * whole (beacon_puffs). The first of a colour beside a glow that has not lit
 * tells it for a BEACON. No shape but the 18 comes here. */
static int beacon_ring(unsigned variant,const int32_t origin[3],unsigned scale,uint32_t tick){
    static const uint8_t glows[3]={1,2,0}; /* green, blue, red-gold */
    const unsigned colour=variant/6;
    if(colour>2||fx.beacon_puff_count>=BEACON_PUFFS||(!fx.view.ok&&!view_read(&fx.view)))return 0;
    beacon *b=NULL;float best=BEACON_RING_NEAR;
    for(unsigned i=0;i<BEACONS;i++){
        beacon *c=&fx.beacons[i];
        if(!c->used||c->variant!=glows[colour]||c->state==BEACON_REJECTED)continue;
        const float away=epp_away(origin,c->m.origin);
        if(away<best&&(c->state==BEACON_CONFIRMED||away<BEACON_RING_REACH)){best=away;b=c;}
    }
    if(b)b->state=BEACON_CONFIRMED;
    if(!cards.art.texture)return 0; /* the engine draws its own */
    beacon_puff *q=&fx.beacon_puffs[fx.beacon_puff_count++];
    *q=(beacon_puff){.tick=tick,.seed=beacon_seed(glows[colour],origin,scale,tick),.scale=(uint16_t)scale,.glow=glows[colour],.of=(uint8_t)(b?(unsigned)(b-fx.beacons):BEACONS)};
    memcpy(q->origin,origin,sizeof q->origin);
    fx.stats.effects++;fx.stats.kinds[GP_FX_BEACON_RING]++;
    return 1;
}
/* The puffs of this frame. Their cards follow each other, so they are one draw (fx_art.inc). */
static void beacon_puffs(uint32_t tick){
    if(!fx.beacon_puff_count||(!fx.view.ok&&!view_read(&fx.view)))return;
    placement w;world_placement(&fx.view,&w);
    for(unsigned i=0;i<fx.beacon_puff_count;i++){
        const beacon_puff *q=&fx.beacon_puffs[i];
        const beacon *b=q->of<BEACONS?&fx.beacons[q->of]:NULL;
        const float grown=(float)q->scale-BEACON_PUFF_FIRST,at=grown/BEACON_PUFF_STEP,age=grown>0?grown/BEACON_PUFF_GROWS:0.f;
        if(!(at<gp_fx_beacon_end))continue; /* it is black */
        /* The two pictures it is between: the first alone until its moment, the last fading after its own. */
        enum { LAST=GP_FX_BEACON_MOMENTS-1 };
        int k=0;float t=0,level=1.f;
        while(k<LAST&&at>=gp_fx_beacon_at[k+1])k++;
        if(k==LAST)level=(gp_fx_beacon_end-at)/(gp_fx_beacon_end-gp_fx_beacon_at[LAST]);
        else if(at>gp_fx_beacon_at[k])t=(at-gp_fx_beacon_at[k])/(gp_fx_beacon_at[k+1]-gp_fx_beacon_at[k]);
        /* One that the BEACON gives off where it stands goes out where the original's is behind the wall. One of its
         * flight stays that to its end, or the whole trail would vanish as it arrives. */
        float pull=0;
        if(b&&b->stood_tick&&age<=(float)(tick-b->halt_tick)+10.f){
            const float left=(BEACON_CUT_MS+BEACON_CUT_MORE*unit(q->seed+12u)-age)/BEACON_CUT_OVER;
            level*=BEACON_WALL*(left<0?0:left>1.f?1.f:left);pull=b->pull;
        }else level*=beacon_fly_level(q->glow);
        if(b&&b->gone_tick)level*=1.f-(float)(tick-b->gone_tick)/BEACON_PUFF_END_MS; /* its lamp is gone */
        if(!(level>0))continue;
        const float half=SPRITE_HALF*(float)q->scale/256.f/gp_fx_beacon_fill;
        const float rel[3]={(float)(q->origin[0]-fx.view.eye[0]),(float)(q->origin[1]-fx.view.eye[1]),(float)(q->origin[2]-fx.view.eye[2])};
        if(off_screen(&w,rel,half*1.42f))continue; /* its corners are the furthest; where the eye pulls it to, it is as large on the screen */
        level*=beacon_flicker(q->seed,tick,BEACON_PUFF_DEPTH)*(1.f-BEACON_PUFF_LOSS*(1.f-beacon_part(q->origin,half,BEACON_PUFF_FROM,BEACON_PUFF_NEAR)));
        const float spin=2.f*unit(q->seed+11u)-1.f;
        const int first=(int)(unit(q->seed+8u)*GP_FX_BEACON_VARIANTS)*GP_FX_BEACON_MOMENTS;
        part_card card={.first=beacon_puff_sets[q->glow],.parts=4,.a=first+k,.b=first+(k<LAST?k+1:k),.t=t,
            .turn=unit(q->seed+9u)*6.2831853f+BEACON_SPIN*(spin+(spin>0?.5f:-.5f))*age*.001f,.mirror=unit(q->seed+10u)>.5f,.level=level,.bloom=BEACON_PUFF_BLOOM};
        if(!beacon_card_draw(pull,q->origin,half,&card))return;
    }
}
/* The light of the crates' lamps on the ground they stand on: soft discs that
 * lie on it. They are lifted more than a hot spot is: the crate's lowest corner
 * stands for the ground, and a street differs from it by some 30 units within
 * the disc, which cut holes in it. */
static void crate_ground(void){
    if(!fx.crate_pool_count||(!fx.view.ok&&!view_read(&fx.view)))return;
    static const float up[3]={0,1.f,0};
    placement w;world_placement(&fx.view,&w);
    fx.batch_nv=fx.batch_ni=0;fx.batch_bloom=.25f;
    for(unsigned i=0;i<fx.crate_pool_count;i++){
        const crate_pool *q=&fx.crate_pools[i];
        float rel[3]={(float)(q->origin[0]-fx.view.eye[0]),(float)(q->origin[1]-fx.view.eye[1]),(float)(q->origin[2]-fx.view.eye[2])};
        if(!(rel[1]<0))continue; /* the eye is under it */
        rel[1]+=SUPPLIES_LIFT+sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2])*.001f;
        uint8_t rgb[3];colour_at(q->palette,SUPPLIES_POOL_HEAT,q->level,rgb);
        draw_disc(&w,rel,up,SUPPLIES_POOL_R,rgb,16,.25f);
    }
    batch_flush();
}
/* With the aftermath: a lit BEACON that the engine did not draw in this frame.
 * Inside the view it has been removed: it leaves its glow, and its light goes.
 * Out of the view it is only not drawn, and is known again when it comes back. */
static void beacon_ends(void){
    uint32_t tick=0;
    if(!word(0x509e90,&tick))return;
    for(unsigned i=0;i<BEACONS;i++){
        beacon *b=&fx.beacons[i];
        if(!b->used)continue;
        if(b->drawn){b->drawn=0;continue;}
        if(b->state!=BEACON_CONFIRMED||!b->lit_tick||tick<b->m.last_tick){b->used=0;continue;}
        if(!b->gone_tick&&!b->lost){
            if(!fx.view.ok&&!view_read(&fx.view))continue;
            placement w;world_placement(&fx.view,&w);
            const float on=b->stood_tick?0.f:(float)(tick-b->m.last_tick);
            float rel[3],cam[3];
            for(unsigned k=0;k<3;k++)rel[k]=(float)(b->m.origin[k]-fx.view.eye[k])+b->m.vel[k]*on;
            to_camera(&w,rel,cam);
            if(cam[2]>w.near_z&&cam[2]<w.far_z&&fabsf(w.focal_x*.5f*cam[0]/cam[2])<w.origin_x&&fabsf(w.focal_y*.5f*cam[1]/cam[2])<w.origin_y){
                b->gone_tick=tick?tick:1;
                particle *q=particle_new();
                if(q){
                    particle_at(q,b->m.origin,NULL);
                    q->kind=P_AFTERGLOW;q->palette=b->m.palette;q->heat=BEACON_AFTER_HEAT;q->size=BEACON_AFTER_R;q->life=(uint16_t)BEACON_AFTER_MS;
                    q->born=tick;q->seed=b->m.seed+7;q->soft=7;q->level=b->stood_tick?1.f:0.f;
                }
                if(fx.trace)fprintf(stderr,"[weapon-fx] BEACON %u removed at %d %d %d, %u ms after it was first drawn\n",
                                    b->variant,(int)b->m.origin[0],(int)b->m.origin[1],(int)b->m.origin[2],(unsigned)(tick-b->m.born));
            }else b->lost=1;
        }
        const float dark=b->gone_tick?(float)(tick-b->gone_tick)/(float)BEACON_DARK_MS:1.f;
        if(dark<1.f){
            if(fx.view.ok||view_read(&fx.view))beacon_light(b,b->light*(1.f-dark));
            continue;
        }
        /* There is only one at a time: one that has gone, and its puffs with it, is forgotten when another is alight. */
        if(b->lost||tick-b->gone_tick>=BEACON_PUFF_MS)for(unsigned j=0;j<BEACONS;j++)if(j!=i&&fx.beacons[j].used&&fx.beacons[j].lit_tick&&fx.beacons[j].m.serial>b->m.serial){b->used=0;break;}
    }
    beacon_puffs(tick);
    crate_ground();
}
/* A crate: whether it has just been released is known by the frame it was first drawn in. */
static void crate_seen(uint32_t model,const int32_t origin[3],uint32_t tick){
    crate *c=NULL,*spare=&fx.crates[0];
    for(unsigned i=0;i<CRATES&&!c;i++){
        crate *k=&fx.crates[i];
        if(k->used&&k->model==model&&tick>=k->last_tick&&tick-k->last_tick<=400)c=k;
        else if(spare->used&&(!k->used||k->last_tick<spare->last_tick))spare=k;
    }
    if(!c){c=spare;memset(c,0,sizeof *c);c->used=1;c->model=model;c->first_frame=fx.frame;c->seed=hash(++fx.crate_births);memcpy(c->origin,origin,sizeof c->origin);memcpy(c->place,origin,sizeof c->place);c->last_tick=tick;}
    if(tick!=c->last_tick){
        if(epp_away(origin,c->place)<SUPPLIES_STILL*(float)(tick-c->last_tick)){if(c->still<255)c->still++;}
        else c->still=0;
        memcpy(c->place,origin,sizeof c->place);
    }
    c->last_tick=tick;fx.crate_now=(unsigned)(c-fx.crates);
}
/* The haze and the four bits a crate is released in: which of them this is, or NULL when it is another's. */
static crate_part *crate_release(unsigned kind,uint32_t model,const int32_t origin[3],unsigned scale,uint32_t tick){
    crate_part *spare=&fx.crate_parts[0];
    for(unsigned i=0;i<CRATE_PARTS;i++){
        crate_part *q=&fx.crate_parts[i];
        const int live=q->used&&tick>=q->last_tick&&tick-q->last_tick<=400;
        if(live&&q->model==model&&q->kind==kind&&scale<=q->last_scale+1u){q->last_scale=(uint16_t)scale;return q;}
        if(!live){q->used=0;spare=q;}
    }
    const instance *old=tracked(model,kind,tick);
    if(old&&scale<=(unsigned)old->last_scale+1u)return NULL; /* it was there before */
    for(unsigned i=0;i<CRATES;i++){
        crate *c=&fx.crates[i];
        if(!c->used||fx.frame-c->first_frame>1||epp_away(origin,c->origin)>=SUPPLIES_NEAR)continue;
        *spare=(crate_part){.model=model,.last_tick=tick,.first_tick=tick,.last_scale=(uint16_t)scale,.kind=(uint8_t)kind,.used=1,
            .seed=kind==GP_FX_PARTICLE?hash(c->seed+(uint32_t)(++c->sparks)):c->seed};
        memcpy(spare->place,c->place,sizeof spare->place); /* a bit comes from the crate: its first way */
        return spare;
    }
    return NULL;
}
/* Its card, where the original's quad stands: the haze is a ragged knot of fire as wide as that quad, each bit a star with
 * its tail lying back along its way on the screen. 1: drawn (or too small to be seen); 0: the engine draws its own. */
static int crate_part_draw(crate_part *q,const int32_t origin[3],unsigned scale,uint32_t tick){
    const float half=SPRITE_HALF*(float)scale/256.f;const uint32_t age=tick-q->first_tick;
    if(!cards.art.texture||(!fx.view.ok&&!view_read(&fx.view)))return 0;
    int drawn;
    if(q->kind==GP_FX_EXHAUST_HAZE){
        const part_card card={.first=GP_FX_CARD_SMALL_EMBER,.parts=2,.a=(int)(unit(q->seed+1u+age/CRATE_KNOT_MS)*CRATE_KNOTS),.half=half,.turn=unit(q->seed)*6.2831853f,.level=1.f,.bloom=CRATE_KNOT_BLOOM};
        drawn=part_card_draw(origin,&card);
    }else drawn=star_card_draw(q,origin,half,(int)(unit(q->seed+1u+age/CRATE_STAR_MS)*CRATE_STARS),(float)age/CRATE_STAR_GROW_MS);
    memcpy(q->place,origin,sizeof q->place);q->last_tick=tick;
    if(drawn){fx.stats.effects++;fx.stats.kinds[q->kind]++;}
    return drawn;
}
/* The crate's lamp. The blink is the engine's: nothing is added to its motion. */
static int crate_lamp(unsigned variant,const int32_t origin[3],unsigned scale){
    if(variant>2)return 0;
    float f=((float)scale-(float)SUPPLIES_LOW)/(float)(SUPPLIES_HIGH-SUPPLIES_LOW);
    f=f<0?0:f>1?1.f:f;
    if(!fx.view.ok&&!view_read(&fx.view))return 0;
    const unsigned palette=beacon_palettes[variant];
    const float radius=beacon_halo_radius((float)scale),share=sqrtf(crowd(origin,radius,GP_FX_CRATE,1)),keep=epp_near(origin,radius);
    const crate *c=&fx.crates[fx.crate_now];
    const int stands=c->still>=SUPPLIES_FRAMES;
    const int32_t foot[3]={origin[0],c->place[1]-(int32_t)SUPPLIES_FOOT,origin[2]};
    /* Right at the camera the engine draws its own: a glow at one depth cannot be seen from inside. */
    const int own=epp_away(origin,fx.view.eye)>SUPPLIES_INSIDE*gp_fx_assets[0][GP_FX_ASSET_MOTE].layer[0].radius*(float)scale/256.f;
    if(own){
        fx.one_depth=1;
        const int drawn=lamp_ball(origin,(float)scale,palette,SUPPLIES_BALL);
        if(drawn)epp_layer(GP_FX_ASSET_MOTE,2,origin,radius,(int)palette,SUPPLIES_HALO*f*share*keep);
        fx.one_depth=0;
        if(!drawn)return 0;
    }
    if(stands&&f>0&&fx.crate_pool_count<CRATES){
        crate_pool *q=&fx.crate_pools[fx.crate_pool_count++];
        memcpy(q->origin,foot,sizeof q->origin);q->palette=(uint8_t)palette;q->level=SUPPLIES_POOL*f*(.5f+.5f*keep);
    }
    fx.stats.effects++;fx.stats.kinds[GP_FX_MISSILE_GLOW]++;
    if(f<SUPPLIES_LIGHT_OFF)return own;
    const float up[3]={0,SUPPLIES_LIGHT_UP,0};
    fx.light_yields=1;
    lamp_light(origin,up,radius,palette,SUPPLIES_LIGHT_REACH,SUPPLIES_LIGHT*f);
    fx.light_yields=0;
    return own;
}
/* A shape that may be a BEACON's or a crate's: 1 its replacement is drawn, 0 the original draws, -1 it is neither's. */
static int beacon_replace(const gp_weapon_fx_source *source,uint32_t model,const int32_t origin[3],unsigned scale,uint32_t tick){
    switch(source->kind){
    case GP_FX_CRATE:
        if(source->variant==0){if(!fx.crate_depth)fx.crate_depth=fx.depth;crate_seen(model,origin,tick);}
        return 0;
    case GP_FX_BEACON_RING:return beacon_ring(source->variant,origin,scale,tick);
    case GP_FX_EXHAUST_HAZE:case GP_FX_PARTICLE:
        if(fx.depth==1){crate_part *q=crate_release(source->kind,model,origin,scale,tick);if(q)return crate_part_draw(q,origin,scale,tick);}
        return -1;
    case GP_FX_MISSILE_GLOW:
        if(fx.crate_depth&&fx.depth>fx.crate_depth)return crate_lamp(source->variant,origin,scale);
        return fx.depth==1&&source->variant<3?beacon_glow(model,source->variant,origin,scale,tick):-1;
    default:return -1;
    }
}
static int replace(uint32_t record,const gp_weapon_fx_source *source){
    uint32_t tick=0,transform=0,model=0;uint16_t scale=0;int32_t origin[3];int16_t basis[9];
    if(!word(0x509e90,&tick)||!word(record+0x18,&transform)||!transform||!word(record+0x1c,&model)||
       !read_bytes(transform,basis,sizeof basis)||!read_bytes(transform+0x16,origin,sizeof origin)||
       !read_bytes(transform+0x4a,&scale,2)||!scale)return 0;
    const int lamp=beacon_replace(source,model,origin,scale,tick);
    if(lamp>=0)return lamp; /* it is a BEACON's or a crate's (see the BEACON) */
    const int plasma=plasma_replace(source,model,origin,basis,scale,tick);
    if(plasma>=0)return plasma; /* it is a PLASMA's (see the PLASMA) */
    const int epp=epp_replace(source,model,origin,basis,scale,tick);
    if(epp>=0)return epp; /* it is an EPP's (see the EPP) */
    int asset_id,snap=0,from=-1,to=-1;float progress=0,spin[9]={1,0,0,0,1,0,0,0,1};
    instance *it=NULL;int trail=0,thrown=0;
    unsigned bomb=0;          /* a bomb's glow: FALL_BOMB* */
    const blast *haze=NULL;   /* the haze of a large explosion: its record */
    unsigned skip=0;  /* layers of the asset left out, one bit each */
    float size=1.f;   /* the asset's size against the shape it stands for */
    const fire_type *fire=NULL; /* an explosion's fire: a card, no asset */
    float among=1.f;            /* and the share of its glare it keeps (medium) */
    switch(source->kind){
    case GP_FX_BOMBLET:case GP_FX_DROPBOMB:
        /* The engine draws its bomb. What this module adds is drawn when it has (gp_weapon_fx_shape_end). */
        fx.after.active=1;fx.after.depth=fx.depth;fx.after.model=model;fx.after.tick=tick;memcpy(fx.after.origin,origin,sizeof fx.after.origin);fx.after.kind=source->kind;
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
        }else{
            /* A craft's engine glow: not weapon fire. The engines' family is drawn as a jet; the rest (the
             * police beacons, the Venom body's fixed glow) stay the original. */
            const uint32_t parent=parent_of(model);const int palette=engine_palette(source,parent);
            return palette>=0?engine_jet(model,parent,origin,basis,scale,tick,palette):0;
        }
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
         * colours, small). As a part of something else it is not weapon fire: a craft's engine glow (the
         * engines), or the original. */
        if(fx.depth!=1){
            const uint32_t parent=parent_of(model);const int palette=engine_palette(source,parent);
            return palette>=0?engine_jet(model,parent,origin,basis,scale,tick,palette):0;
        }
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
        /* A fire: one card for the frame sequence the engine draws (fire_cards.inc). */
        static const uint8_t types[]={FIRE_KLAM1,FIRE_KLAM2,FIRE_KLAM3,FIRE_KLAM4,FIRE_FBMB,FIRE_EXPLA,FIRE_XO};
        if(source->variant>=sizeof types)return 0;
        it=track(model,source,tick,scale,32);
        fire=&fire_types[types[source->variant]];asset_id=-1;
        float part=(float)(tick-it->frame_tick)/it->frame_ms;if(part>1)part=1;
        progress=((float)source->frame+part)/(float)source->frames;
    }break;
    case GP_FX_SHOCK:{
        /* A wave of a blast or of a missile's hit: two flat bands of the ring atlas, from anywhere (fx_rings.h). */
        if(!ring_atlas.texture)return 0;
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
    case GP_FX_ENGINE:{
        /* A glow shape only craft carry: a jet as a part of a craft (the engines); standing alone, the original. */
        if(fx.depth==1)return 0;
        const uint32_t parent=parent_of(model);const int palette=engine_palette(source,parent);
        return palette>=0?engine_jet(model,parent,origin,basis,scale,tick,palette):0;
    }
    default:return 0;
    }
    if(progress<0)progress=0;
    if(progress>1)progress=1;
    const gp_fx_asset *asset=asset_id<0?NULL:&gp_fx_assets[0][asset_id];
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
    fx.stats.effects++;fx.stats.kinds[source->kind]++;
    /* Pixels per mesh unit across the screen at the effect's centre. The
     * engine's camera matrix carries the field of view, so its columns are
     * not unit length. Zero when the centre is not in front of the near plane. */
    const float across=sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]);
    const float unit_px=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*across:0;
    /* Each layer's light against the bake, and a progress of its own where it has one. */
    float levels[LAYER_SLOTS],own[LAYER_SLOTS];
    for(unsigned i=0;i<LAYER_SLOTS;i++){levels[i]=1.f;own[i]=-1.f;}
    placement thin;int thin_layer=-1; /* the bolt's filament seen from close by */
    /* A ripple along the surface (a bomblet's burst, a 500 kg bomb's blast): its age (0 to 1),
     * its radius as it starts and as it ends, its light and its colour. */
    float ripple=-1.f,ripple_from=0,ripple_to=0,ripple_level=0;int ripple_palette=GP_FX_PALETTE_HAZE_BLUE;
    float throb=0,throb_level=0;      /* a bomb's light: how far it is from one beat to the next, and the throb's light */
    float split=0;                    /* a Starburst's submunition lighting its bolt: 1 down to 0 */
    float split_level=1.f;            /* and what is left of that flash right at the camera */
    float close=0;                    /* a missile's hit close to the camera: how much of its rules applies */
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
                laser_pop=LASER_POP*share*(1.f-LASER_POP_CLOSE*near_by);
                skip|=1u<<4;
                for(unsigned i=0;i<4;i++)levels[i]*=LASER_SPIKE;
                light_add(&p,1400.f,LASER_HIT_REACH*first_size,PALETTE_LASER,.8f,LASER_HIT_LIGHT*fade*share);
                break;
            }
            /* Off the surface, so the wall around the hit faces the light. */
            light_add(&p,1400.f,6500.f*first_size,(unsigned)to,.85f,.9f*fade);
            break;
        case GP_FX_IMPACT_HAZE:
            if(haze&&(close=close_dome(haze))>0)levels[0]*=close_keep(CLOSE_DOME,close);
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
            }else if((close=close_part(it,origin,tick))>0){
                /* The cloud of a Firestreak's larger explosion, close to the camera: as a fireball, its heart less white, and all of it fades towards its end. */
                const float left=1.f-CLOSE_END*close*progress*progress;
                levels[0]*=left;levels[1]*=close_keep(CLOSE_CORE,close)*left;levels[2]*=close_keep(CLOSE_EXTRA,close)*left;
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
                missile *m=missile_track(model,origin,tick,SPRITE_HALF*unit_size,(unsigned)to);
                m->star=source->variant==2&&scale==STARBURST_GLOW; /* a Firestreak has the same glow under the same body, at scale 8 and then 132 */
                flight(m,&p,source->variant,scale,tick);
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
                else if((close=close_part(it,origin,tick))>0){
                    /* A bit of a missile's larger explosion fades right at the camera, as its hit's sparks do. */
                    const float rel[3]={(float)(origin[0]-fx.view.eye[0]),(float)(origin[1]-fx.view.eye[1]),(float)(origin[2]-fx.view.eye[2])};
                    const float keep=close_keep(near_keep(&p,rel,SPRITE_HALF*unit_size),close);
                    for(unsigned i=0;i<LAYER_SLOTS;i++)levels[i]*=keep;
                }
                if(fx.mote_count<MOTES)fx.motes[fx.mote_count++]=(mote){{at[0],at[1],at[2]},{it->vel[0],it->vel[1],it->vel[2]},SPRITE_HALF*unit_size,fade,(uint8_t)to,it->laser,close};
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
            if(!it->burst)it->burst=(uint8_t)(hit_seen(origin,GP_FX_BOLT)||hit_seen(origin,GP_FX_BURST_HAZE));
            float cast=1.6f*powf(fade,1.5f);
            if(!it->burst&&(close=close_part(it,origin,tick))>0){
                cast*=close_keep(CLOSE_CAST,close);
                levels[0]*=close_keep(CLOSE_BALL,close);levels[1]*=close_keep(CLOSE_RAYS,close);
                levels[2]*=close_keep(CLOSE_STAR,close);levels[3]*=close_keep(CLOSE_STAR,close);
            }
            light_add(&p,0,SPRITE_HALF*2.f*first_size,GP_FX_PALETTE_FLASH,.78f,cast);
            /* Standing among other flashes, or a Starburst's, and large on the
             * screen: a share of its light, and less again of the layers
             * beyond the original's. */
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
                if(!it->grounded){for(unsigned k=0;k<3;k++)it->ground.at[k]=origin[k];memcpy(it->ground.normal,&local[6],sizeof it->ground.normal);it->grounded=1;} /* (fire_lay) */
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
            const blast *b=NULL;
            if(it->bomb!=FALL_BOMBLET){
                b=blast_near(origin,tick,BLAST_PART_MS);
                if(b){it->bomb=b->kind;blast_fire(it,b,origin,tick);}
            }
            if(fresh&&!it->bomb&&event_new(source->kind,origin,SPRITE_HALF*first_size,tick,400)){
                spawn_explosion(origin,SPRITE_HALF*first_size*1.25f,it->seed,tick);
                strike_explosion(origin,SPRITE_HALF*first_size*1.25f,it->seed,tick); /* a missile's dome may be near */
            }
            /* A bomb's or a bomblet's shares its light with the fireballs it stands among. */
            float cast=(it->bomb?BOMBLET_LIGHT*crowd(origin,SPRITE_HALF*first_size,GP_FX_FIREBALL,1):1.f)*1.5f*powf(fade,1.3f);
            /* A missile's hit close to the camera: less light, and less glare (below). */
            if(!it->bomb&&(close=close_part(it,origin,tick))>0)cast*=close_keep(CLOSE_CAST,close);
            light_add(&p,0,SPRITE_HALF*3.f*grown,GP_FX_PALETTE_FIRE,.78f-.4f*progress,cast);
            fire_lay(it,b,origin);
            if(fx.level>1&&progress*fire->frames<fire->end)among=fire_among(origin,SPRITE_HALF*first_size,tick);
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
        default:break;
        }
    }
    if(fx.trace>2&&unit_px>0){
        memset(&seen,0,sizeof seen);seen.open=1;seen.kind=source->kind;seen.scale=scale;
        seen.centre[0]=p.origin_x+p.focal_x*p.t[0]/p.t[2]*.5f;seen.centre[1]=p.origin_y-p.focal_y*p.t[1]/p.t[2]*.5f;
        seen.unit_px=unit_px;
    }
    /* Whole effect behind the camera, beyond the far plane or off the screen. */
    const float reach=(asset?asset->radius:2.f*SPRITE_HALF)*scale/256.f*size; /* a card: its corner, with room to spare */
    if(p.t[2]+reach<p.near_z||p.t[2]-reach>p.far_z)return 1;
    if(p.t[2]>reach){
        const float z=p.t[2]-reach;
        if(fabsf(p.t[0])-reach>z*2.f*(p.origin_x+1)/p.focal_x*1.5f||fabsf(p.t[1])-reach>z*2.f*(p.origin_y+1)/p.focal_y*1.5f)return 1;
    }
    fx.wide_shell=bomb!=0;
    if(close>0)fx.glare_scale=close_keep(CLOSE_GLARE,close);
    /* Without its atlas a fire is the original's sprite; what it started and its light stay (card_atlas_ready). */
    const int drawn=fire?cards.art.texture&&fire_draw(&p,fire,progress,it->seed+source->variant*977u,it->grounded?&it->ground:NULL,among*fx.glare_scale):
        source->kind==GP_FX_SHOCK?ring_wave(&p,progress,it->seed):draw_asset(asset_id,&p,reach*(bomb?SHELL_CLEAR/SHELL_INSIDE:1.f),unit_px,progress,snap,skip,from,to,levels,own,thin_layer,&thin);
    fx.wide_shell=0;fx.glare_scale=1.f;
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
         * flattened from near its own plane (SHOCK_GRAZE). A 500 kg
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
    if(!fx.effect_depth&&source->kind!=GP_FX_CRATE)fx.effect_depth=fx.depth; /* for gp_weapon_fx_in_effect: a crate is a surface */
    if(fx.trace>1)trace_source(record,source);
    if(!fx.enabled)return;
    struct timespec t0={0},t1={0};
    if(fx.trace)clock_gettime(CLOCK_MONOTONIC,&t0);
    fx.engine_drawn=0;
    const int replaced=replace(record,source);
    if(fx.trace){
        clock_gettime(CLOCK_MONOTONIC,&t1);
        const uint64_t spent=(uint64_t)((int64_t)(t1.tv_sec-t0.tv_sec)*1000000000+(t1.tv_nsec-t0.tv_nsec));
        if(fx.engine_drawn)fx.engine_ns+=spent;else fx.traced_ns+=spent;
    }
    if(!replaced)return;
    /* The replacement is in the frame: hold the original shape's packets back. */
    gp_render_suppress_draws(1);fx.suppressing=1;fx.suppress_depth=fx.depth;
}
void gp_weapon_fx_shape_end(void){
    if(fx.suppressing&&fx.depth==fx.suppress_depth)release();
    if(fx.effect_depth==fx.depth)fx.effect_depth=0;
    if(fx.crate_depth==fx.depth)fx.crate_depth=0;
    if(fx.after.active&&fx.depth==fx.after.depth){
        fx.after.active=0;
        if(fx.enabled&&fx.world_open){if(fx.after.kind==GP_FX_DROPBOMB)dropbomb_after();else bomblet_after();}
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
