// [Graphics] Effects = low (docs/WEAPON-EFFECTS.md). A port of the parts of
// the first game's gp1/src/render/weapon_fx.c that suit the sequel's weapons:
// emit() (the mesh shading), replace() (which mesh stands for which shape)
// and the aftermath. Constants keep the first game's names and values; the
// sequel's sizes come from its own shapes (SIZE_* below).
#include "remaster_effects.hpp"
#include "fire_cards.hpp"
#include "graphics.hpp"
#include "weapon_fx_assets.h"
#include "../../../shared/weapon_cooling.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace woj::mission {
namespace {
constexpr float TAU=6.2831853f;
constexpr float SPRITE_HALF=3323.f;      // the first game's camera-facing sprite half-width
// The sequel's shapes against the ones the first game's meshes were sized
// for (measured from the PAL disc: docs/WEAPON-EFFECTS.md#sizes).
constexpr float SIZE_GLOW=1973.f/SPRITE_HALF;    // GpGlowmaa, -mfs, -mst, -mhy, -wyo, GpGlowwp
constexpr float SIZE_HAZEEXP=2973.f/SPRITE_HALF; // GpHazeexp 4978 as a launch or blast puff
constexpr float SIZE_EXP01=2973.f/SPRITE_HALF;   // GpExp01_2 4957-4969
constexpr float SIZE_EXP2=2272.f/SPRITE_HALF;    // GpExp2 4942-4956
constexpr float SIZE_PART2=961.f/SPRITE_HALF;    // GpPart2 5023
constexpr float SIZE_DOME=2973.f/2972.5f;        // GpHazemaa 4972 (and 4978 on a craft) against the dome mesh
constexpr float BURST_HAZE_SIZE=.664f;           // the 1,973-unit hazes (4973, 4977) against the dome
constexpr int EXPLOSION_HAZE_SCALE=300;
constexpr int NEAR_PIXELS=96,MIDDLE_PIXELS=20;
constexpr int LAYER_SLOTS=8;
constexpr float GRAVITY_Y=-1.f;
constexpr unsigned PARTICLES=512,EVENTS=24;
constexpr unsigned PALETTE_LASER=GP_FX_PALETTES,PALETTE_HAZE_GREEN=GP_FX_PALETTES+1,PALETTE_CORSAIR=GP_FX_PALETTES+2;
constexpr unsigned PALETTE_EPP=GP_FX_PALETTES+3,PALETTE_EPP_PULSE=GP_FX_PALETTES+4;
constexpr unsigned PALETTE_EXHAUST_ROSE=GP_FX_PALETTES+5,PALETTE_EXHAUST_WHITE=GP_FX_PALETTES+6,PALETTE_SONIC=GP_FX_PALETTES+7,PALETTE_CROWN=GP_FX_PALETTES+8,PALETTE_COLD=GP_FX_PALETTES+9;
constexpr unsigned PALETTE_TINT=GP_FX_PALETTES+10;   // the first of the Corsair Starburst's eight, lock 1's
constexpr unsigned OWN_PALETTES=18;
enum { P_FREE,P_SPARK,P_EMBER,P_HOTSPOT,P_AFTERGLOW,P_FLAME };
enum { EVENT_SPIKE,EVENT_FIRE,EVENT_BLAST,EVENT_ENERGY };
// A bomb's blast (cooling::BOMBS), the hot spot, and the laser's scar are
// shared with the surface marks laid under them (weapon_cooling.hpp).
using cooling::BOMBS;using cooling::IMPACT_SIZE;using cooling::HOT_SPOT;using cooling::HOT_SPOT_MS;using cooling::HOT_SPOT_HEAT;
using cooling::LASER_HIT_SIZE;using cooling::LASER_SCAR_MS;using cooling::LASER_SCAR_HEAT;using cooling::LASER_SCAR_STEP;
using cooling::LASER_SCAR_REACH;
constexpr float BLAST_GLOW_MS=1700.f,BLAST_FIRE_MS=240.f,BLAST_PART_MS=1300.f,BLAST_PART_REACH=17000.f;
// A hot patch round a bomb's crater: heat on the ground, dull orange-red. Where on the fire's colours it starts, its light,
// and its torn rim: the points stand TORN_FROM to TORN_FROM+TORN_MORE of the radius out, up to half of TORN_TURN of a step aside.
constexpr float PATCH_HEAT=.45f,PATCH_LEVEL=.5f,TORN_FROM=.8f,TORN_MORE=.4f,TORN_TURN=.6f;
constexpr float BLAST_RIPPLE_FROM=.25f,BLAST_RIPPLE_TO=1.5f,BLAST_RIPPLE_LEVEL=.6f,RIPPLE_RADIUS=1990.5f;
constexpr float RIPPLE_BAND=.7f,RIPPLE_EDGE_CLOSE=.75f,SHOCK_GRAZE=.5f,SHOCK_EDGE_DEPTH=.12f,SHOCK_EDGE_LEVEL=.12f;
constexpr float LASER_HAZE=1.15f,LASER_SPIKE=1.7f;
constexpr float LASER_SPARKS=14.f,LASER_SPARK_SPEED=2.f,LASER_SPARK_SIZE=.06f,LASER_SPARK_MS=380.f;
constexpr float LASER_SCAR_GAIN=2.5f,LASER_EMBERS=5.f,LASER_DRIPS=2.f,LASER_DRIP_HEAT=.84f;
constexpr float LASER_SCAR_CLOSE=.5f,LASER_BIT_CLOSE=.65f;
constexpr float SPARK_THIN=.0035f;
// Light shared among effects that stand together (weapon_fx.c crowd()).
constexpr float LASER_CROWD=2600.f,LASER_POP=1.f,LASER_POP_SHARE=.5f,LASER_POP_CLOSE=.7f,LASER_POP_RADIUS=2625.f;
constexpr float BURST_CLOSE=.35f;
enum { HIT_LASER_POP,HIT_LASER_DOME,HIT_BURST_HAZE,HIT_FIREBALL,HIT_FIRE_CARD };   // HIT_FIREBALL: a bomb's, for its light
// A Gouraud bolt (bolt(), docs/WEAPON-EFFECTS.md#bolts): the first game's
// tracer (a white-hot head, a soft halo, a shimmer running along it) in the
// bolt's own colours, around the sequel's mesh. The sequel's meshes fade from
// black at the tail to hot at the head, their own trail, so the first game's
// laser afterimage is left out.
constexpr float BOLT_HALO=3.f,LASER_BOLT_HALO=1.3f;   // halo half-width in the mesh's half-widths
constexpr float BOLT_HALO_GAIN=.5f,BOLT_LINE=.7f,BOLT_LINE_GAIN=.75f;
constexpr float BOLT_HEAD=2.2f,LASER_BOLT_HEAD=1.4f,BOLT_HEAD_GAIN=.7f,BOLT_HEAD_HEAT=.9f;
constexpr float BOLT_SHIMMER_MS=300.f,BOLT_SHIMMER=.35f,BOLT_SHIMMER_WIDTH=.12f;
constexpr float BOLT_FADE=.4f;   // the layers come up from the tail over this much of the lit stretch, as the mesh does
constexpr unsigned BOLT_STEPS=10;
// What falls (bomb_fall(), docs/WEAPON-EFFECTS.md#falls): the first game's
// BMB-500 and BMB-1000 falls (weapon_fx.c falls[], bomb_beat(), fall(),
// spawn_shed(), trail_length()), figures unchanged. By spec: 0 the 500 kg
// bomb's, 1 the 1000 kg bomb's.
// 2: a missile in flight (flight(), trail_length(), docs/WEAPON-EFFECTS.md#flight).
constexpr struct {float thread_ms,spark_ms,heat,beat,close;} FALLS[4]={
    {1100.f,100.f,185.f/255.f,.0026f,.6f},    // thread cools in, a spark about every, thread heat, beats per ms, halo lost close
    {1700.f,70.f,165.f/255.f,.0017f,.9f},
    {2600.f,0.f,.5f,0.f,0.f},                 // a missile's spark: about every 9,000 units of path, 45 to 130 ms apart
    {2600.f,0.f,.5f,0.f,0.f}};                // 3: a Corsair Starburst's, in its lock's colour (tinted_flame())
enum { SPEC_MISSILE=2,SPEC_TINT=3 };
// Medium (docs/WEAPON-EFFECTS.md#medium): the first game's glare gain and the
// light its effects cast (weapon_fx.c light_add(), native_render.h), figures
// unchanged. GLARE_GAIN: a hot layer's emission gain (GP_RENDER_FX_GLARE_GAIN).
constexpr float GLARE_GAIN=3.f;
constexpr unsigned LIGHTS=48;                // gathered a frame, of which the 16 strongest are cast
constexpr float LASER_HIT_REACH=9000.f,LASER_HIT_LIGHT=1.5f;          // a laser hit's light, per unit of first size
constexpr float LASER_LIGHT_REACH=10000.f,LASER_LIGHT_LEVEL=.6f;     // the light that travels with a laser bolt
constexpr float TRACER_LIGHT_REACH=3600.f/9308.f,TRACER_LIGHT=.3f;   // a tracer's, at its head: reach against its length
constexpr float LASER_SCAR_LIGHT_REACH=2.f,LASER_SCAR_LIGHT=.6f,SCORCH_LIGHT=.45f,BOMBLET_LIGHT=.5f;
constexpr float LIGHT_REACH=20000.f,LIGHT_REACH_SCALE=60.f,LIGHT_LEVEL=1.3f,LIGHT_RISE_MS=400.f;   // a missile's travelling light
constexpr struct {float reach,level,heat;} FALL_LIGHTS[2]={{15000.f,.2f,.7f},{24000.f,.25f,.75f}};   // falls[] BMB-500, BMB-1000
constexpr double LIGHT_STALE_MS=250.;        // older lights (a pause in drawing) are dropped, not moved on
constexpr float FALL_STEP_MS=70.f,FALL_STEP_UNITS=6000.f;   // a point of the thread every WAKE_STEP_MS or WAKE_STEP_UNITS
constexpr float TRAIL_MIN_SIZE=450.f;
constexpr float BOMB_THREAD=.55f;            // the thread against the glow's half-width
constexpr float FALL_SPARK=.05f,FALL_THROWN=2.6f;
constexpr float BOMB_GLOW_LOW=.85f,BOMB_HALO_LOW=.7f,BOMB_HALO_HIGH=1.3f,BOMB_GLOW_CLOSE=.1f;
constexpr float BOMB_THROB_REACH=2.6f,BOMB_THROB_LEVEL=.65f;
constexpr float TRAIL_GAIN=.5f;
constexpr float SHELL_CLEAR=1.3f;            // the eye nearer than this, in the glow's radii: the original glow
constexpr float DOME_FAR=3.f,DOME_CLOSE=1.6f;     // a dome this near the eye (in its radii) fades if it is also
constexpr float PLANE_CLEAR=2.f,PLANE_GONE=1.f;   // this near the plane of the surface it hit (see effect())
// The first game's laser haze, red to gold (weapon_fx.c laser_stops).
constexpr struct {float at;std::uint8_t rgb[3];} laser_stops[]={{0,{0,0,0}},{.06f,{19,0,0}},{.19f,{42,0,0}},{.31f,{57,0,0}},
    {.44f,{95,0,0}},{.56f,{130,0,0}},{.69f,{166,43,33}},{.81f,{204,128,57}},{.94f,{234,200,127}},{1,{248,232,176}}};
// The green laser haze (GpHazemfs, SHP 4975, texture hazgrn), sampled as the
// first game sampled its palettes: the texture's radial profile, position =
// 1 - radius, black at the rim (16 December 2026). Dark green through yellow-
// green to a pale gold centre, close to the first game's glow_green.
constexpr struct {float at;std::uint8_t rgb[3];} haze_green_stops[]={{0,{0,0,0}},{.06f,{0,17,0}},{.19f,{0,32,0}},{.31f,{8,48,0}},
    {.44f,{24,73,0}},{.56f,{45,96,7}},{.69f,{82,125,22}},{.81f,{132,159,41}},{.94f,{203,211,73}},{1,{243,219,105}}};
// The Corsair Plasma's violet (SHP 4903's texture, 23 December 2026), sampled
// the same way: black at the rim, violet, a white heart.
constexpr struct {float at;std::uint8_t rgb[3];} corsair_stops[]={{0,{0,0,0}},{.06f,{0,0,0}},{.19f,{0,0,1}},{.31f,{4,2,7}},
    {.44f,{15,10,24}},{.56f,{37,26,52}},{.69f,{84,57,106}},{.81f,{160,116,184}},{.94f,{236,209,247}},{1,{255,253,255}}};

// The Corsair Plasma (cannon 11; docs/WEAPON-EFFECTS.md#plasma, designed 23 December 2026): each shot a small
// violet comet. Sizes in world units, times in game clocks (ms), levels against the baked layers.
constexpr float PLASMA_HALO=4.2f;          // the halo's level
constexpr float PLASMA_HALO_R=3200.f;      // its radius
constexpr float PLASMA_BREATH=.18f;        // it breathes by this much, every PLASMA_BREATH_MS
constexpr float PLASMA_TAIL_MS=30.f;       // the tail is this long at the ball's own speed,
constexpr float PLASMA_TAIL_W=800.f;       // this half-width at the ball, none at the tip
constexpr float PLASMA_TAIL_GAIN=.8f;      // and this bright from the ball's edge
constexpr float PLASMA_LIGHT=.35f;         // medium: the light each ball casts
constexpr float PLASMA_POP=.62f;           // a hull hit's pop: its level
constexpr float PLASMA_POP_R=3900.f;       // and first radius
constexpr float PLASMA_SPARKS=8.f;         // sparks of a hit
constexpr float PLASMA_SPOT=1300.f;        // the hot spot on a hull: its radius,
constexpr float PLASMA_SPOT_MS=2200.f;     // how long it cools after its last hit
constexpr float PLASMA_SPOT_HEAT=.8f;      // and its heat after one
constexpr float PLASMA_STAR_WIDE=2.8f;     // a craft hit's star: its violet burst is this much wider than the ball
constexpr float PLASMA_STAR_BURST=.9f;     // and first this bright
constexpr int PLASMA_SHAPE=4903,PLASMA_SCALE=100;
constexpr float PLASMA_BALL_R=1435.f;      // the visible edge of the sprite's picture (half-width 1,618) at PLASMA_SCALE
constexpr float PLASMA_BREATH_MS=300.f,PLASMA_BREATH_STEP=2.4f,PLASMA_LAUNCH_MS=60.f;
constexpr float PLASMA_TAIL_MIN=2600.f,PLASMA_TAIL_MAX=11000.f,PLASMA_TAIL_HEAT=.62f,PLASMA_TAIL_END=.2f;
constexpr float PLASMA_LIGHT_REACH=7000.f,PLASMA_LIGHT_RGB[3]={112.f,75.f,137.f};
constexpr float PLASMA_POP_MS=160.f,PLASMA_POP_NEAR=.3f;      // it keeps this much of its light close to the eye
constexpr float PLASMA_SPARK_HEAT=.9f,PLASMA_SPARK_W=130.f,PLASMA_SPARK_MS=350.f;    // a spark lives once to twice this
constexpr float PLASMA_SPOT_STEP=.04f,PLASMA_SPOT_MOST=.92f,PLASMA_SPOT_REACH=1200.f,PLASMA_SPOT_GROW=.4f,PLASMA_SPOT_CLOSE=.5f;
constexpr float PLASMA_HIT_REACH=6000.f,PLASMA_HIT_LIGHT=.7f,PLASMA_HIT_RGB[3]={160.f,116.f,184.f},PLASMA_HIT_LIFT=700.f;
constexpr float PLASMA_STAR_BALL=1.25f,PLASMA_STAR_RAYS=1.6f;
constexpr float PLASMA_STAR_R=1973.f;      // SHP 4970's half-width at scale 256

// The EPP and the BBQ-BOMB (EPP type 1; docs/WEAPON-EFFECTS.md#epp, designed 23 December 2026). Sizes are
// multiples of the original's own half-width for that shape at that moment (h), so the design serves both
// games: the ball's EPP_BALL, the hit's haze EPP_HAZE_HALF, a flame's BBQ_FLAME_HALF. Levels are against the
// baked layers, times in game clocks (ms), speeds in units per millisecond.
// The EPP's ball texture with the blue glow's added, as the original adds them.
constexpr struct {float at;std::uint8_t rgb[3];} epp_stops[]={{0,{0,0,0}},{.06f,{14,0,20}},{.19f,{25,0,33}},{.31f,{45,5,53}},
    {.44f,{85,18,85}},{.56f,{150,45,150}},{.69f,{220,100,215}},{.81f,{254,200,254}},{.94f,{255,250,255}},{1,{255,255,255}}};
// The hit's purple pulse (SHP 4974's texture).
constexpr struct {float at;std::uint8_t rgb[3];} epp_pulse_stops[]={{0,{0,0,0}},{.06f,{5,0,17}},{.19f,{17,1,33}},{.31f,{36,5,46}},
    {.44f,{61,13,54}},{.56f,{78,22,52}},{.69f,{93,36,54}},{.81f,{107,56,72}},{.94f,{119,77,93}},{1,{122,83,99}}};
constexpr float EPP_BODY=1.f;              // the ball: its level, for its whole life
constexpr float EPP_BLOOM=1.f;             // the bloom at the gun: level,
constexpr float EPP_BLOOM_R=1.4f;          // and first radius (h); it halves as it fades
constexpr float EPP_HEART=1.3f;            // the white heart of a turned ball: level,
constexpr float EPP_HEART_R=.5f;           // radius (h)
constexpr float EPP_SKIN=2.f;              // its magenta skin: level,
constexpr float EPP_SKIN_R=2.2f;           // radius (h)
constexpr float EPP_THROB=.7f;             // its breath: the level a throb starts at,
constexpr float EPP_THROB_R=2.2f;          // how far it grows (skin radii),
constexpr float EPP_THROB_EVERY=4.f;       // on every so many births of trail glows
constexpr float EPP_CRACKLE=4.f;           // sparks off the skin at each birth, half blue, half violet,
constexpr float EPP_CRACKLE_SIZE=.05f;     // their half-width (h)
constexpr float EPP_LIGHT=1.6f;            // medium: the light that travels with it: level,
constexpr float EPP_LIGHT_REACH=15000.f;   // reach
constexpr float EPP_GLOW=.9f;              // a blue glow: level;
constexpr float EPP_GLOW_HALO=1.f;         // its halo: level,
constexpr float EPP_GLOW_HALO_R=1.75f;     // radius (h of the glow)
constexpr float EPP_THROWN_HALO=.7f;       // a thrown glow's halo: level
constexpr float EPP_HAZE=.85f;             // the hit: the haze's level,
constexpr float EPP_PULSE=1.f;             // the pulse's,
constexpr float EPP_DOME=1.f;              // both,
constexpr float EPP_DOME_NEAR=.25f;        // and what they lose where they are large on the screen
constexpr float EPP_HIT_SPARKS=18.f;       // blue sparks
constexpr float EPP_HIT_SPARKS_HOT=8.f;    // and violet ones,
constexpr float EPP_HIT_SPARK_SIZE=.016f;  // their half-width (hz)
constexpr float EPP_BURN=1.f;              // the burn on the surface: its hot heart's gain,
constexpr float EPP_BURN_R=.07f;           // radius (hz),
constexpr float EPP_BURN_HEAT=.8f;         // heat,
constexpr float EPP_BURN_POW=1.5f;         // the power it cools with
constexpr float EPP_BURN_MS=1800.f;        // and the time it takes;
constexpr float EPP_MARK=.1463f;           // the dark violet mark under it: heat (.25 at most),
constexpr float EPP_MARK_R=.2f;            // radius (hz);
constexpr float EPP_RIM=1.f;               // the uneven spots round it: against epp_rim's heats
constexpr float EPP_AFTER=.1063f;          // the afterglow: heat,
constexpr float EPP_AFTER_R=.3f;           // radius (hz),
constexpr float EPP_AFTER_MS=1800.f;       // time
constexpr float EPP_POP=.6f;               // the pop at the hit: level,
constexpr float EPP_POP_R=.22f;            // radius (hz)
constexpr float EPP_HIT_LIGHT=.55f;        // medium: the hit's light: level,
constexpr float EPP_HIT_LIGHT_NEAR=.27f;   // what it loses where the haze is large on the screen,
constexpr float EPP_HIT_REACH=2.5f;        // reach (hz)
constexpr float EPP_BURN_LIGHT=.3f;        // and the burn's, against its heart's heat
constexpr float BBQ_HEART=1.5f;            // the BBQ-BOMB: its fire heart's level,
constexpr float BBQ_HEART_R=.45f;          // radius (h); it is not taken back near the eye
constexpr float BBQ_HALO=2.4f;             // its halo's in flight: level,
constexpr float BBQ_HALO_R=2.6f;           // radius (h)
constexpr float BBQ_KERNEL=1.5f;           // the fire inside each of the original's puffs: level,
constexpr float BBQ_KERNEL_R=.85f;         // radius (hp)
constexpr float BBQ_EMBER_MS=48.f;         // an ember in flight every so often
constexpr float BBQ_SPLASH=.7f;            // the splash as it sticks: level,
constexpr float BBQ_SPLASH_R=1.6f;         // radius (h)
constexpr float BBQ_AURA=.5f;              // the glow round each of the original's flames: level,
constexpr float BBQ_AURA_R=1.7f;           // radius (hf)
constexpr float BBQ_FIRE_EMBER_MS=450.f;   // an ember from each flame every so often
constexpr float BBQ_BED=.245f;             // the bed of embers where a flame has burnt out: a spot's heat,
constexpr float BBQ_BED_R=.45f;            // radius (hf)
constexpr float BBQ_BED_MS=1600.f;         // and time to cool (both of the middle one; the others' go with it),
constexpr float BBQ_BED_NEAR=.6f;          // and how near (hf) those stand that share one's heat
constexpr float BBQ_FLARE=1.5f;            // a damage pulse: the heart x this
constexpr float BBQ_LIGHT=.4126f;          // medium: the ball's light: level,
constexpr float BBQ_LIGHT_REACH=9000.f;    // reach
constexpr float BBQ_COLUMN=.0601f;         // the burning column's: level,
constexpr float BBQ_COLUMN_REACH=12000.f;  // reach
constexpr float BBQ_SPLASH_LIGHT=.6f;      // the splash's,
constexpr float BBQ_BED_LIGHT=.2f;         // and the bed's, once no flame burns
constexpr float EPP_BALL=1973.f;           // h: SHP 4981's half-width at scale 256, and 4983's, 4977's and 4974's
constexpr float EPP_BODY_R=1.1f;           // its body (h)
constexpr float EPP_BIRTH_MS=50.f,EPP_TURN_MS=50.f,EPP_BLOOM_MS=90.f,EPP_BLOOM_END=.8f,EPP_THROB_MS=180.f,EPP_END_MS=60.f;
constexpr float EPP_CRACKLE_FROM=120.f,EPP_CRACKLE_CARRY=.15f,EPP_CRACKLE_HEAT=.9f,EPP_CRACKLE_HOT=.8f,EPP_CRACKLE_DRAG=420.f;
constexpr float EPP_CRACKLE_SLOW=8.f,EPP_CRACKLE_FAST=16.f,EPP_CRACKLE_LOW=300.f,EPP_CRACKLE_HIGH=500.f;
constexpr unsigned EPP_CRACKLE_ROOM=64;    // with fewer free particles than this no crackle is thrown: it goes first
constexpr float EPP_GOLD=.8f,EPP_VIOLET=.69f;   // the light's colours: `glow` at the birth, `epp` after the turn
constexpr float EPP_LIGHT_FROM=80.f,EPP_LIGHT_RISE=220.f;   // the ball's light comes up this long after it left, over this long
constexpr float EPP_HALO_CLEAR=1.2f,EPP_HALO_WHOLE=2.5f;   // a glow's halo by the distance to its ball (h of the ball)
constexpr float EPP_THROWN_HALO_R=1.6f,EPP_SHED_MS=110.f,EPP_SHED_LIFE=300.f,EPP_SHED_SIZE=.03f,EPP_SHED_SLOW=3.f,EPP_SHED_FAST=7.f;
constexpr float EPP_STAR=1.3f,EPP_STAR_R=1.3f,EPP_STAR_HALF=976.f,EPP_STAR_CLOSE=.65f,EPP_STAR_LARGEST=.05f;   // SHP 5053
constexpr float EPP_SPARK_SLOW=14.f,EPP_SPARK_FAST=34.f,EPP_SPARK_LOW=.6f,EPP_SPARK_TILT=30.f/360.f*TAU;
constexpr float EPP_SPARK_LIFE_LOW=400.f,EPP_SPARK_LIFE_HIGH=900.f,EPP_SPARK_DRAG=600.f;
constexpr float EPP_BURN_STEP=.1f,EPP_BURN_CLOSE=.7f,EPP_BURN_LIGHT_REACH=.8f;
// The burn's rim: spots round the normal (degrees, turned by the hit's own hash), at this far from the middle and of
// this radius (hz), of this heat, which falls evenly to nothing over ms. A further hit does not heat them again.
constexpr struct {float turn,out,size,heat,ms;} epp_rim[]={{0,.13f,.05f,.45f,1400},{80,.19f,.03f,.3f,700},{135,.15f,.06f,.35f,1100},
    {215,.2f,.04f,.4f,900},{290,.11f,.05f,.3f,1500}};
constexpr float EPP_AFTER_CLOSE=.6f,EPP_AFTER_WINDOW=400.f;
constexpr float EPP_POP_MS=110.f,EPP_POP_SHARE=.4f,EPP_CRAFT_POP_R=1.5f;
constexpr float EPP_HAZE_MS=673.f,EPP_HIT_TURN=.45f;
constexpr float EPP_CRAFT_SPARKS=10.f,EPP_CRAFT_SPARK_SIZE=.03f,EPP_CRAFT_SLOW=6.f,EPP_CRAFT_FAST=16.f;
constexpr float EPP_CRAFT_LIGHT=.4f,EPP_CRAFT_REACH=12000.f,EPP_CRAFT_LIGHT_MS=200.f;
constexpr float EPP_NEAR_SURFACE=.1f;      // hz: a burn and an afterglow lie only on a surface found this near the contact,
constexpr float BBQ_NEAR_SURFACE=.5f;      // hf: a bed spot and the glow under the ball on one this near their place
constexpr float ENERGY_GRAVITY=14.f/4.f/256.f;   // the original's own for what these hits throw (MeshEffect::advance)
constexpr float ENERGY_LIGHT_LIFT=.12f;    // a light on a surface stands this much of its reach off it, as a scorch's does
constexpr double ENERGY_CONTACT_MS=720.;   // how long a contact is kept: the haze's life and a frame
constexpr float BBQ_FLAME_HALF=4141.f;     // SHP 3067-3106's half-width at scale 256: hf 3,106 at 192, a puff's hp 1,035 at 64
constexpr float BBQ_FLAME=BBQ_FLAME_HALF*192.f/256.f;   // hf
constexpr float BBQ_CLING_R=1.6f,BBQ_CLING_HEAT=.8f,BBQ_CLING_GAIN=1.4f,BBQ_CLING_CLOSE=.5f,BBQ_CLING_STEP=.1f;   // step: hf it slides before its wall is looked for again
constexpr float BBQ_KERNEL_LIFE=.4f;
constexpr float BBQ_EMBER=.04f,BBQ_EMBER_CARRY=.1f,BBQ_EMBER_UP=12.f,BBQ_EMBER_ASIDE=4.f;
constexpr float BBQ_SPLASH_MS=300.f,BBQ_SPLASH_CLOSE=.5f,BBQ_SPLASH_EMBERS=14.f,BBQ_SPLASH_EMBER=.03f,BBQ_SPLASH_LIGHT_MS=300.f,BBQ_SPLASH_REACH=9000.f;
constexpr float BBQ_FLAME_WHOLE=.4f,BBQ_FLAME_LOW=.35f,BBQ_AURA_CLOSE=.5f;
constexpr float BBQ_FIRE_EMBERS=3.f,BBQ_FIRE_EMBER=.03f,BBQ_FIRE_UP_LOW=10.f,BBQ_FIRE_UP_HIGH=22.f,BBQ_FIRE_ASIDE=6.f,BBQ_FIRE_OUT_LOW=2.f,BBQ_FIRE_OUT_HIGH=5.f;
constexpr unsigned BBQ_PIECES=110;         // with this many live pieces of a bomb its flames throw no more embers
// The bed: of every six flames of a bomb these lay a spot as they end, of this radius (hf) and life beside BBQ_BED_R and
// BBQ_BED_MS (.45, 1,600), moved this far (hf) along the surface; each throws one slow ember.
constexpr struct {float size,ms;} bbq_bed[6]={{.3f,1200},{0,0},{.6f,2000},{.45f,1600},{0,0},{0,0}};
constexpr float BBQ_BED_ASIDE=.4f,BBQ_BED_CLOSE=.5f,BBQ_BED_SPOTS=4.f,BBQ_BED_REACH=6000.f,BBQ_BED_EMBER=.5f;
constexpr float BBQ_FLARE_MS=150.f,BBQ_FLARE_AURA=1.6f,BBQ_FLARE_EMBERS=10.f;
constexpr float BBQ_COLUMN_FLAMES=8.f,BBQ_LIGHT_RGB[3]={248.f,150.f,46.f};
constexpr float BBQ_WALL=.5f;              // a surface whose normal rises less than this is a wall: its flames drip
enum { SOFT_BURN=5,SOFT_BED=6,SOFT_LYING=7,SOFT_RIM=8 };   // Particle::soft of the pieces on a surface
// The player's launches and the Raptor's cannon (docs/WEAPON-EFFECTS.md#restored).
constexpr int SOFT_LAUNCH=9;               // Particle::soft of a launch's sparks: thin, and none at the eye
constexpr float LAUNCH_HEART=1.f;          // the puff's heart
constexpr float LAUNCH_CLOSE_FROM=.12f,LAUNCH_CLOSE_SPAN=.12f;   // its half-width, of the screen's height, at which the close rule starts, and its span:
constexpr float LAUNCH_HEART_LOSES=.6f;    // what the heart loses there; the cloud keeps all, the ignition goes
constexpr float PUFF_CLOUD_SIZE=1.12f;     // the cloud against the mesh, whose size it has again where it is large on the screen
constexpr double LAUNCH_NEAR=3000.;        // puffs this close share their light
constexpr double LAUNCH_PUFF_MS=125.;      // a puff's life and a field: how long the puffs beside a missile's own are counted
constexpr double LAUNCH_LATE_MS=100.;      // a missile first seen burning after this long throws nothing
constexpr double BLAST_LATE_MS=300.*1.024; // clocks: one whose engine lights later than 300 ms throws the larger spray (the IR kind)
constexpr float BLAST_COUNT=12.f,BLAST_SIZE=60.f,BLAST_SPEED=8.f,BLAST_SPEED_MORE=10.f,BLAST_MS=300.f,BLAST_MORE_MS=250.f;
constexpr unsigned LAUNCH_SPARKS=8,LAUNCH_SPARKS_LEAST=2,LAUNCH_SPARKS_MOST=24;   // one missile's, the least in a crowd, a salvo's
constexpr double LAUNCH_SALVO_MS=700.;     // launches this close in time are a salvo
constexpr float LAUNCH_CONE=.5f,LAUNCH_SPEED=6.f,LAUNCH_SPEED_MORE=8.f,LAUNCH_CARRY=.5f;   // radians, units a millisecond, of the craft's velocity
constexpr float LAUNCH_SPARK_SIZE=43.f,LAUNCH_SPARK_HEAT=.95f,LAUNCH_SPARK_DRAG=420.f,LAUNCH_SPARK_MS=200.f,LAUNCH_SPARK_MORE_MS=200.f;
constexpr float LAUNCH_SPARK_GRAVITY=.0086f,LAUNCH_SPARK_EYE=1500.f;

// Beacons, exhausts, the ring, the Sonic's pings and the destruction crown (docs/WEAPON-EFFECTS.md, designed
// 23 December 2026). Sizes in world units, times in game clocks (ms), speeds in units per millisecond.
constexpr float LAMP_REACH=8.f;              // a police craft's light: reach, in the craft's largest lamp's half-width,
constexpr float LAMP_LEVEL=2.2f;             // level and
constexpr float LAMP_LIFT=.5f;               // its height over the middle of the craft's lamps, in that half-width
constexpr float EXH_HEAT=.8f;                // a missile's exhaust: the thread's heat
constexpr float EXH_THREAD=1.f;              // and its width (x EXH_NARROW and EXH_WIDE),
constexpr float EXH_FAR=.0835f;              // a star whose half-width is less than this part of the screen's height:
constexpr float EXH_FAR_THREAD=.5877f;         // its thread's heat falls to this part with it
constexpr float MORTAR_HEAT=.625f;           // the Mortar's thread's heat (x every other missile's)
constexpr float EXH_LIGHT=1.3f;              // medium: its light (x the table's)
constexpr float RING_PULL=.35f;              // the ring comes this part of the way to the eye at most
constexpr float RING_LIGHT=.8f,RING_LIGHT_MS=250.f;   // medium: its light, and how long
constexpr float COLD_GLOW=1.f;               // a Sonic's small hit: its cold glow (x SHP 4902's cyan (22,72,128) at the centre)
constexpr float PING_WAVE=.7f;               // and its ping's wave
constexpr float SONIC_PUFF=.8f;              // the hit of the Sonic's ring: its puff's level, warm fire under the blue dome,
constexpr float DOME_KEEP=.6f;               // and what its dome keeps at least of its light however near the eye is
constexpr float CROWN_RAYS=1.f;              // the destruction crown: its rays (x the original's strength),
constexpr float CROWN_GLOW=1.f;              // its glow (x the original's strength),
constexpr float CROWN_CAP=150.f;             // and the most the whole crown adds to a channel of a pixel
constexpr bool DESTRUCTION_CROWN=false;      // false: no crown is drawn, and the original's rays and glow show. Off since 23 December 2026: even at
                                      // 1.433 and 2.5 the crown gave less than the original in every capture, and lacked its broad rays
// SHP 4905's texture (rose), 4906's (white), 4902's cyan band and 5092's rays.
constexpr struct {float at;std::uint8_t rgb[3];} exhaust_rose_stops[]={{0,{0,0,0}},{.06f,{18,6,10}},{.19f,{40,15,24}},{.31f,{66,27,40}},
    {.44f,{92,39,57}},{.56f,{150,82,100}},{.69f,{207,125,144}},{.81f,{231,180,197}},{.94f,{255,236,250}},{1,{255,236,250}}};
constexpr struct {float at;std::uint8_t rgb[3];} exhaust_white_stops[]={{0,{0,0,0}},{.06f,{10,10,10}},{.19f,{26,26,26}},{.31f,{44,44,44}},
    {.44f,{62,62,62}},{.56f,{105,105,105}},{.69f,{150,150,150}},{.81f,{178,178,178}},{.94f,{200,200,200}},{1,{200,200,200}}};
constexpr struct {float at;std::uint8_t rgb[3];} sonic_stops[]={{0,{0,0,0}},{.06f,{2,8,20}},{.19f,{6,22,50}},{.31f,{12,44,88}},
    {.44f,{22,72,128}},{.56f,{34,108,170}},{.69f,{56,150,205}},{.81f,{96,190,226}},{.94f,{145,216,236}},{1,{225,240,250}}};
constexpr struct {float at;std::uint8_t rgb[3];} crown_stops[]={{0,{0,0,0}},{.06f,{40,28,8}},{.31f,{86,62,24}},{.56f,{150,120,60}},
    {.81f,{196,170,104}},{1,{232,216,156}}};
constexpr float LAMP_HALF=1973.f;          // SHP 4981's and 4983's half-width at scale 256
constexpr float LAMP_RED[3]={167.f,53.f,23.f},LAMP_BLUE[3]={94.f,94.f,174.f},LAMP_DARK=.15f;   // under this part of its largest a lamp casts nothing
constexpr float LAMP_FAR=90000.f,LAMP_GONE=120000.f;
constexpr unsigned LAMPS=4;                // craft whose beacons cast light in one frame, the nearest first
constexpr RemasterEffects::Exhaust EXHAUSTS[]={   // missile, wake size, thread life, light's reach and level, rose or white, a spark every
    {6,800.f,1400.f,12000.f,.5f,true,140.f},{16,800.f,1400.f,12000.f,.6f,true,70.f},{17,900.f,1800.f,14000.f,.9f,false,70.f},
    {18,1100.f,1800.f,16000.f,1.f,false,70.f},{13,1600.f,2200.f,24000.f,1.3f,true,70.f}};
constexpr int EXH_HELIX=13,EXH_MORTAR=18;
constexpr float EXH_START=250.f,EXH_STEP=70.f,EXH_NARROW=.35f,EXH_WIDE=.9f,EXH_SCREEN=.012f;
constexpr float EXH_END_ON=.08f,EXH_SIDE_ON=.3f;   // the sine of the angle between a thread and the line of sight: gone under the first, whole over the second
constexpr float EXH_SPARK=.04f,EXH_SPARK_CARRY=.15f,EXH_SPARK_ASIDE=1.5f,EXH_SPARK_HEAT=.88f,EXH_SPARK_DRAG=420.f,EXH_LIGHT_RISE=400.f,EXH_LIGHT_MOST=1.7f;
constexpr float EXH_ROSE[3]={207.f,125.f,144.f},EXH_WHITE[3]={150.f,150.f,150.f};
constexpr float RING_HALF=1670.f;          // SHP 4902's half-width at scale 256
constexpr float RING_RGB[3]={60.f,150.f,235.f},RING_REACH[2]={1500.f,6000.f},RING_LIFT=.25f,RING_CLOSE=.2f;   // its light reaches as far as the ring, within these
constexpr float PING_HALF=2973.f;          // that shape's half-width at scale 256
constexpr float PING_R=PING_HALF*RemasterEffects::PING_SCALE/256.f;
constexpr float PING_POP_R=.35f,PING_POP=1.2f,PING_POP_MS=140.f,PING_WAVE_MS=420.f,PING_WAVE_FROM=.25f,PING_WAVE_TO=1.5f;
constexpr float PING_POP_SCREEN=.09f;      // the pop's radius is at most this part of the screen's height
constexpr float COLD_HEAT=.44f;            // PALETTE_COLD is `sonic` up to this heat: a round glow whose centre is (22,72,128)
constexpr float PING_THROB_FROM=.4f,PING_THROB_TO=1.3f,PING_THROB=.786f,PING_LIGHT_MS=300.f,PING_LIGHT_REACH=2.f,PING_RGB[3]={96.f,190.f,226.f};
constexpr float PING_WINDOW=400.f,PING_SHARE=.7f;
constexpr float CROWN_HALF=9016.f;         // SHP 5092's half-width at scale 256
constexpr float CROWN_RAY=.25f;            // `crown` at its hottest (232,216,156) x this: a wheel's brightest texel (58,54,39)
constexpr float CROWN_ROOT=.12f,CROWN_FADE=.8f;   // a ray starts at this part of its length and falls to nothing from this one
constexpr float CROWN_WIDTH=7.f/360.f*TAU,CROWN_SOFT=.15f;   // its mean width, and the soft part of that at each side
constexpr float CROWN_GLOW_LEVEL=.357f;    // SHP 4978's (45,27,2) at the glow's centre: `haze` at its hottest (126,75,0) x this
// The Corsair Starburst (missile 19; docs/WEAPON-EFFECTS.md#tints): each missile's engine in its lock's colour.
constexpr std::uint8_t TINTS[8][3]={{0xbf,0x00,0x00},{0x96,0x7a,0x0f},{0xb0,0x33,0xb0},{0x9c,0x00,0xe8},   // as missile_exhaust()'s
                                    {0x2b,0x45,0x9c},{0xb0,0x61,0x1c},{0x30,0x9c,0x21},{0x2b,0xa8,0xa8}};
constexpr unsigned TINT_MIDDLE=207;        // the palette's middle stop (.81), whose colour its light has
constexpr float TINT_WHITE=.4f;            // the hottest stop's part of white
constexpr float TINT_WAIT_HALO=1.f;        // the halo before the engine burns (no other missile takes from a waiting one),
constexpr float TINT_HALO=1.f;              // and after,
constexpr float TINT_CORONA=.8f;           // with the corona (x the baked gains)
constexpr float TINT_JET=1.f;              // the plume and the nozzle: as the Starburst's (missile 9)
constexpr int TINT_JET_SCALE=260;          // drawn at this scale: the engine's 600 is a glow, not a jet
constexpr float TINT_THREAD=1541.f;        // the thread's size (the glow's half-width before the engine burns)
constexpr float TINT_THREAD_GAIN=.7f,TINT_THREAD_END=.15f;   // its light, and the oldest part of its length, over which width and light go to nothing
constexpr float TINT_THREAD_MS=2600.f,TINT_THREAD_CROWD_MS=1600.f,TINT_THREAD_EASE=2.f;   // its life for up to four missiles, for more; change a ms
constexpr float TINT_SPARK_SIZE=1973.f*32.f/256.f,TINT_SPARK_HEAT=.9f;   // its sparks: a missile 9's
constexpr double TINT_CROWD=12000.,TINT_LIGHT_NEAR=9600.;   // burning missiles this close share their light; and cast one
constexpr float TINT_BALL_POWER=.25f,TINT_BALL_LEAST=.7f;    // the ball x n^-this, never under
constexpr unsigned TINT_DARK_CORONA=4,TINT_LIGHTS=3;        // from this many no glare from the corona; the most lights of a salvo
constexpr float TINT_LIGHT_REACH=32000.f,TINT_LIGHT_MOST=1.25f;
constexpr float TINT_LOOP_MS=37.f;         // the locks' loops start this far apart
constexpr float TINT_CLOSE_HALO=.9f,TINT_CLOSE_BALL=.1f;    // large on the screen: what these lose; the corona goes
constexpr float TINT_PLUME_HALF=960.f;     // the plume's half-width in the mesh
constexpr float TINT_CLEAR=1.3f;           // the eye nearer than this, in the glow's half-widths: the original
// The Starburst's (missile 9's) hit on a wall (docs/WEAPON-EFFECTS.md#starburst-hit): its blue dome by the eye's
// distance in the dome's first half-width.
constexpr int STAR_MISSILE=9;
constexpr float STAR_DOME=1973.f*1200.f/256.f,STAR_DOME_CLOSE=.75f,STAR_DOME_WHOLE=1.5f,STAR_DOME_MS=800.f;
constexpr float STAR_LIGHT[3]={120.f,130.f,230.f};
// The Warhead's two glows (mine_glow()).
constexpr float MINE_FIRST=.8f;            // the ball while both glows stand at their first scale
constexpr int MINE_FIRST_SCALE=128;
constexpr float MINE_DEPTH=0.f;            // near: the ball's depth about its middle (x its own),
constexpr float MINE_FLAT=10000.f,MINE_ROUND=13500.f;       // up to here; its own from here
constexpr float MINE_NEAR=1.3f,MINE_CLEAR=1.5f;             // the eye this near either glow (in its half-width): both the original's, until beyond this of both
// The orbital bolt seen from the side (orbital_bolt()): a = |cos| of the angle between its axis and the line of sight.
constexpr float ORBITAL_SIDE=.25f,ORBITAL_ALONG=.6f;        // from the side up to here, as along its path from here
constexpr float ORBITAL_LINE=.224f;        // what the side leaves of the filament; the sheath and the aura go
constexpr float ORBITAL_CLOSE=.1f;         // and what a disc large on the screen leaves of it there
constexpr float BOLT_MIDDLE=818.f,BOLT_DISC=817.4f,BOLT_FILAMENT=30.f;   // the mesh's own figures
constexpr float SCREEN_LEFT=.35f;          // what is left of a light where its source is large on the screen
constexpr float close_part(float keep) {return SCREEN_LEFT+(1.f-SCREEN_LEFT)*keep;}   // keep: near_keep() of the source

// Craft engine jets (engine_jet(), docs/WEAPON-EFFECTS.md#engines): the first game's engine family
// (gp1/src/render/weapon_fx.c, the ENGINE_* values of its design note, 21 December 2026, verdict 3), with
// the sequel's own size unit and length. U = R x scale/256 (the halo's half-width as the first game's
// sprite's), the mesh is baked with U = SPRITE_HALF.
constexpr float ENGINE_UNIT_WOJ_LARGE=4150.f;  // R for SHP 5007-5011
constexpr float ENGINE_UNIT_WOJ_SMALL=2000.f;  // R for SHP 4981, 4991, 4993
constexpr float ENGINE_ORB=.8f;            // the layers' light: the round glow (at ENGINE_NEAR and larger),
constexpr float ENGINE_ORB_FAR=1.f;        // the round glow at ENGINE_MIDDLE and smaller (a straight line between),
constexpr float ENGINE_PLUME=.85f;         // the plume,
constexpr float ENGINE_CORE=.55f;          // the core
constexpr float ENGINE_NOZZLE=.35f;        // and the nozzle
constexpr float ENGINE_LEN_SMALL=1.4f;     // the jet's length in U for a node whose largest U is at most
constexpr float ENGINE_LEN_U0=4900.f;      // this many world units,
constexpr float ENGINE_LEN_BIG=.9f;        // falling in a straight line to this from
constexpr float ENGINE_LEN_U1=11400.f;     // this many
constexpr float ENGINE_LOOP_MS=340.f;      // the knots travel the plume once in this long (game clock)
constexpr float ENGINE_ENDON_FROM=.45f;    // seen along its axis (|axis . view| from here to there):
constexpr float ENGINE_ENDON_TO=.95f;
constexpr float ENGINE_ENDON_PLUME=.5f;    // the plume loses this much,
constexpr float ENGINE_ENDON_HOT=.7f;      // the core and the nozzle this much,
constexpr float ENGINE_ENDON_ORB=0.f;      // and the round glow gains this much
constexpr float ENGINE_HOT_RIM=.5f;        // core and nozzle heat x smoothstep(0, this, facing to the eye)
constexpr float ENGINE_BIG_ORB=.4f;        // large on the screen (crowd_weight): what the round glow loses,
constexpr float ENGINE_BIG_PLUME=.35f;     // the plume,
constexpr float ENGINE_BIG_HOT=.5f;        // the core and the nozzle
constexpr float ENGINE_CLEAR=2.f;          // the eye this many U from the jet's axis sees it whole,
constexpr float ENGINE_GONE=1.f;           // this near, nothing
constexpr float ENGINE_GLARE=0.f;          // the glare weight of its hot layers (medium): 0, so the jets have no glare, mark no extent
                                           // and Medium draws them as Low (verdict 6's fallback, 21 December 2026; was 1)
constexpr float ENGINE_GLARE_CUT=.6f;      // the threshold of the engines' own glare pass (the weapons' keeps 1.25)
constexpr float ENGINE_NEAR=.09f;          // detail versions by the node's largest U on the screen, of its height: near from here
                                           // (.045 until 21 December 2026; verdict 7's ladder: .065 at rung 2, .09 at rung 3: the sequel's films mass near jets),
constexpr float ENGINE_ORB_NEAR=.045f;     // the round glow's level by size keeps its ends at ENGINE_MIDDLE and here (verdict 7: not moved by rung 2),
constexpr float ENGINE_MIDDLE=.0093f;      // middle from here,
constexpr float ENGINE_FAR=.0028f;         // far from here; under it the original halo
constexpr float ENGINE_HYSTERESIS=1.15f;   // a node goes to a finer version only at this many times the threshold
constexpr float ENGINE_NOZZLE_FADE=.108f;  // the nozzle fades out from here down to ENGINE_NEAR (.054 until 21 December 2026; verdict 7: .078 rung 2, .108 rung 3),
constexpr float ENGINE_MID_CORE=1.13f;     // the middle version's core level (verdict 7, ruling 6, 21 December 2026: its 8 and 6 sides
constexpr float ENGINE_MID_PLUME=1.08f;    // against the near version's 16 and 12 lose light at the switch) and plume level
constexpr float ENGINE_CORE_FADE=.012f;    // the core from here down to ENGINE_MIDDLE,
constexpr float ENGINE_ROUND=.0046f;       // and from here down to ENGINE_FAR the jet turns round:
constexpr float ENGINE_ROUND_STRETCH=.6f;  // its length falls to this many U,
constexpr float ENGINE_ROUND_ORB=1.f;      // and its round glow's light rises to this
// Verdict 4 (21 December 2026, the sequel only): in the four dark-rimmed palettes the plume's heat is raised to
// a power before the palette is read, so its tail reaches the palette's lit half, at a lower level.
constexpr float ENGINE_PLUME_GAMMA=.5f;    // plume heat' = heat^this for ENGINE_5010, _5009, _5008, _5011 (1 for the others)
constexpr float ENGINE_PLUME_DARK=.7f;     // the plume's level in those four palettes (ENGINE_PLUME for the others)
// Verdict 6 (21 December 2026): the round glow's level by craft model. Model 7234's nodes lie inside its pods and
// the original shows a fringe or nothing there, so its ball is drawn at half its level; every other model at 1.
constexpr int ENGINE_POD_MODEL=7234;       // the grey craft of movie 8 (fields 289 and 630) and the Proto Venoms of field 2,204
constexpr float ENGINE_POD_ORB=.5f;        // that model's round glow level x this (x 1 for every other model)
constexpr float ENGINE_HIDE=0.f;           // kit tuning only, 0 in every delivered player: 1 draws neither jet nor halo

std::uint32_t hash(std::uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
float unit(std::uint32_t x){return float(hash(x)>>8)/16777216.f;}
float lerp(float a,float b,float t){return a+(b-a)*t;}
void rotation(std::uint32_t seed,float out[9]) {
    const float a=unit(seed)*TAU,b=unit(seed+1)*TAU,c=unit(seed+2)*TAU;
    const float ca=std::cos(a),sa=std::sin(a),cb=std::cos(b),sb=std::sin(b),cc=std::cos(c),sc=std::sin(c);
    const float r[9]={cb*cc,cb*sc,-sb, sa*sb*cc-ca*sc,sa*sb*sc+ca*cc,sa*cb, ca*sb*cc+sa*sc,ca*sb*sc-sa*cc,ca*cb};
    std::memcpy(out,r,sizeof r);
}
void roll(float angle,float out[9]) {
    const float c=std::cos(angle),s=std::sin(angle);
    const float r[9]={c,s,0,-s,c,0,0,0,1};
    std::memcpy(out,r,sizeof r);
}
void cross3(const float a[3],const float b[3],float out[3]) {
    out[0]=a[1]*b[2]-a[2]*b[1];out[1]=a[2]*b[0]-a[0]*b[2];out[2]=a[0]*b[1]-a[1]*b[0];
}
float normalise(float v[3]) {
    const float length=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(length>1e-9f){v[0]/=length;v[1]/=length;v[2]/=length;}
    return length;
}
void sphere_point(std::uint32_t seed,float out[3]) {
    const float z=unit(seed)*2.f-1.f,a=unit(seed+1)*TAU,r=std::sqrt(1.f-z*z);
    out[0]=r*std::cos(a);out[1]=r*std::sin(a);out[2]=z;
}
void dim(std::uint8_t rgb[3],float keep) {for(int k=0;k<3;++k)rgb[k]=std::uint8_t(float(rgb[k])*keep+.5f);}
float smooth01(float f) {return f<=0?0.f:f>=1?1.f:f*f*(3.f-2.f*f);}
// How large something is on the screen, as weapon_fx.c measures it: 0 while
// its half-width is under 5% of the screen's height, 1 from 18%.
float crowd_weight(float half_pixels,float screen_height) {
    if(!(screen_height>0))return 0;
    return smooth01((half_pixels/screen_height-.05f)/.13f);
}
// Two axes along a surface.
void surface_axes(const float normal[3],float u[3],float v[3]) {
    const float helper[3]={std::fabs(normal[1])<.9f?0.f:1.f,std::fabs(normal[1])<.9f?1.f:0.f,0.f};
    cross3(helper,normal,u);normalise(u);cross3(normal,u,v);
}
}

void RemasterEffects::configure(int level,int gamma) {
    enabled_=level>=1;medium_=level>=2;gamma_=gamma;built_=false;reset();
    // WOJ_EFFECTS_TRACE=1: one line on stderr when each effect is first drawn.
    const char* trace=std::getenv("WOJ_EFFECTS_TRACE");
    trace_=trace && *trace && *trace!='0';
}
void RemasterEffects::reset() {
    particles_.assign(PARTICLES,Particle{});events_.assign(EVENTS,Event{});
    thrown_.clear();seen_.clear();falls_.clear();blasts_.clear();fires_.clear();hits_.clear();old_hits_.clear();char_notes_.clear();last_now_=-1;
    lights_.clear();glare_=false;engine_glare_=false;engine_nodes_.clear();
    plasma_balls_.clear();plasma_tails_.clear();plasma_pops_.clear();
    energy_balls_.clear();energy_hits_.clear();bbq_flames_.clear();bbq_puffs_.clear();shed_.clear();
    lamps_.clear();lamp_scales_.clear();lamp_craft_.clear();wakes_.clear();pings_.clear();pings_seen_.clear();rings_.clear();crowns_.clear();
    tinted_.clear();tint_shots_.clear();mines_.clear();launch_puffs_.clear();launch_seen_.clear();launch_thrown_.clear();
    fire_batches_.clear();wave_seen_.clear();
}
void RemasterEffects::layer_colours() {
    if(built_)return;
    built_=true;
    auto build=[](const auto& stops,std::uint8_t out[256][3]) {
        const unsigned count=sizeof stops/sizeof *stops;
        for(unsigned i=0,k=0;i<256;++i) {
            const float at=float(i)/255.f;
            while(k+2<count && at>stops[k+1].at)++k;
            const float span=stops[k+1].at-stops[k].at,t=span>0?(at-stops[k].at)/span:0;
            for(unsigned c=0;c<3;++c) {
                const float a=stops[k].rgb[c],b=stops[k+1].rgb[c];
                out[i][c]=std::uint8_t(a+(b-a)*std::clamp(t,0.f,1.f)+.5f);
            }
        }
    };
    build(laser_stops,own_[0]);build(haze_green_stops,own_[1]);build(corsair_stops,own_[2]);
    build(epp_stops,own_[3]);build(epp_pulse_stops,own_[4]);
    build(exhaust_rose_stops,own_[5]);build(exhaust_white_stops,own_[6]);build(sonic_stops,own_[7]);build(crown_stops,own_[8]);
    for(unsigned i=0;i<256;++i)std::memcpy(own_[9][i],own_[7][unsigned(float(i)*COLD_HEAT+.5f)],3);
    // The Corsair Starburst's: the blue glow times each lock's tint, as the original draws it (128: whole).
    for(unsigned k=0;k<8;++k)for(unsigned i=0;i<256;++i)tint_colour(k+1,i,own_[10+k][i]);
    // The first game's Gamma Correction levels 6..20 are this game's -4..+10.
    adjusted_.assign((GP_FX_PALETTES+OWN_PALETTES)*256,{});
    std::uint8_t curve[256];gamma_curve(curve);
    for(unsigned id=0;id<GP_FX_PALETTES+OWN_PALETTES;++id)for(unsigned i=0;i<256;++i)for(unsigned c=0;c<3;++c)
        adjusted_[id*256+i][c]=curve[id<GP_FX_PALETTES?gp_fx_palettes[id][i][c]:own_[id-GP_FX_PALETTES][i][c]];
}
void RemasterEffects::gamma_curve(std::uint8_t curve[256]) const {
    const int level=gamma_+10;
    for(unsigned i=0;i<256;++i)curve[i]=std::uint8_t(i);
    if(level==10)return;
    const float power=1.f/(float(level)*.1f+.01f);
    for(unsigned i=0;i<256;++i)curve[i]=std::uint8_t(255.f*std::pow(float(i)/255.f,power)+.5f);
}
void RemasterEffects::tint_colour(int lock,unsigned heat,std::uint8_t out[3]) {
    // Between the last two of the glow's ten stops the mix rises with it, so that no other stop has any.
    const float white=TINT_WHITE*std::clamp((float(heat)/255.f-.94f)/.06f,0.f,1.f);
    for(int k=0;k<3;++k) {
        const float c=std::min(255.f,gp_fx_palettes[GP_FX_PALETTE_GLOW_BLUE][heat][k]*float(TINTS[std::clamp(lock,1,8)-1][k])/128.f);
        out[k]=std::uint8_t(c+(255.f-c)*white+.5f);
    }
}
const std::uint8_t (*RemasterEffects::palette(unsigned id) const)[3] {
    return reinterpret_cast<const std::uint8_t (*)[3]>(adjusted_[std::min(id,GP_FX_PALETTES+OWN_PALETTES-1)*256].data());
}
void RemasterEffects::colour_at(unsigned id,float heat,float gain,std::uint8_t out[3]) const {
    const std::uint8_t* c=palette(id)[unsigned(std::clamp(heat,0.f,1.f)*255.f+.5f)];
    for(int k=0;k<3;++k){const float v=c[k]*gain;out[k]=std::uint8_t(v<0?0:v>255?255:v+.5f);}
}

void RemasterEffects::begin(double now_ms,const GLdouble view[16]) {
    if(!enabled_)return;
    clock(now_ms);
    std::memcpy(view_,view,sizeof view_);
    // The eye in world space: the view is a rotation and a translation.
    for(int k=0;k<3;++k)eye_[k]=-(view[k*4]*view[12]+view[k*4+1]*view[13]+view[k*4+2]*view[14]);
    GLdouble projection[16];GLint viewport[4];
    glGetDoublev(GL_PROJECTION_MATRIX,projection);glGetIntegerv(GL_VIEWPORT,viewport);
    screen_height_=float(viewport[3]);
    pixels_per_unit_=float(viewport[3])*.5f*float(projection[5]);
    // Medium: this frame's lights (the last frame's were cast before the
    // effects) and its glare start empty.
    std::memcpy(projection_,projection,sizeof projection_);std::memcpy(viewport_,viewport,sizeof viewport_);
    beacon_lights();
}
// begin()'s part without OpenGL: the clock, and what is over is forgotten.
void RemasterEffects::clock(double now_ms) {
    if(!enabled_)return;
    layer_colours();
    if(last_now_>=0 && now_ms+1<last_now_)reset();  // the clock went back: a new mission or a rewind
    const double previous=now_;now_=last_now_=now_ms;
    lights_.clear();lights_time_=now_;glare_=false;
    for(auto it=engine_nodes_.begin();it!=engine_nodes_.end();)
        if(now_-it->second.seen>2000)it=engine_nodes_.erase(it);else ++it;
    thrown_.clear();bolts_.clear();plasma_balls_.clear();plasma_tails_.clear();plasma_pops_.clear();
    bbq_flames_.clear();bbq_puffs_.clear();drawn_.clear();pings_.clear();rings_.clear();crowns_.clear();
    tinted_.clear();tint_shots_.clear();launch_puffs_.clear();
    launch_seen_.erase(std::remove_if(launch_seen_.begin(),launch_seen_.end(),[&](const LaunchSeen& l){return now_-l.seen>2000;}),launch_seen_.end());
    launch_thrown_.erase(std::remove_if(launch_thrown_.begin(),launch_thrown_.end(),[&](const LaunchThrown& l){return now_-l.time>LAUNCH_SALVO_MS;}),launch_thrown_.end());
    for(auto it=mines_.begin();it!=mines_.end();)
        if(now_-it->second.seen>2000)it=mines_.erase(it);else ++it;
    wave_seen_.erase(std::remove_if(wave_seen_.begin(),wave_seen_.end(),[&](const WaveSeen& w){return now_-w.seen>2000;}),wave_seen_.end());
    for(auto& w:wakes_)w.here=false;
    wakes_.erase(std::remove_if(wakes_.begin(),wakes_.end(),[&](const Wake& w){
        const auto* s=exhaust_spec(w.type);return !s || now_-w.seen>double(s->life);}),wakes_.end());
    pings_seen_.erase(std::remove_if(pings_seen_.begin(),pings_seen_.end(),[&](const PingSeen& p){return now_-p.born>2000;}),pings_seen_.end());
    for(auto it=lamp_scales_.begin();it!=lamp_scales_.end();)
        if(now_-it->second.clock>2000)it=lamp_scales_.erase(it);else ++it;
    for(auto it=lamp_craft_.begin();it!=lamp_craft_.end();)
        if(now_-it->second.clock>2000)it=lamp_craft_.erase(it);else ++it;
    energy_balls_.erase(std::remove_if(energy_balls_.begin(),energy_balls_.end(),[&](const EnergyBall& b){return b.seen<previous && now_-b.seen>=EPP_END_MS;}),energy_balls_.end());
    energy_hits_.erase(std::remove_if(energy_hits_.begin(),energy_hits_.end(),[&](const EnergyHit& h){return now_-h.born>=ENERGY_CONTACT_MS;}),energy_hits_.end());
    for(auto it=shed_.begin();it!=shed_.end();)
        if(now_-it->second.seen>2000)it=shed_.erase(it);else ++it;
    old_hits_.swap(hits_);hits_.clear();
    for(auto it=seen_.begin();it!=seen_.end();)
        if(now_-it->second>2000)it=seen_.erase(it);else ++it;
    for(auto it=fires_.begin();it!=fires_.end();)
        if(now_-it->second.time>2000)it=fires_.erase(it);else ++it;
    blasts_.erase(std::remove_if(blasts_.begin(),blasts_.end(),[&](const Blast& b){return now_-b.born>BLAST_PART_MS;}),blasts_.end());
    // A fall's thread stays until its last point has cooled.
    falls_.erase(std::remove_if(falls_.begin(),falls_.end(),[&](const Fall& f){
        return now_-f.seen>FALLS[f.spec].thread_ms+200.;}),falls_.end());
}

void RemasterEffects::world_axis(const GLdouble m[16],int axis,float out[3]) const {
    // The modelview's column in eye space, back through the view's rotation.
    for(int k=0;k<3;++k)out[k]=float(view_[k*4]*m[axis*4]+view_[k*4+1]*m[axis*4+1]+view_[k*4+2]*m[axis*4+2]);
    normalise(out);
}

void RemasterEffects::world_at(const GLdouble m[16],double mesh_z,double out[3]) const {
    const double p[3]={m[12]+m[8]*mesh_z,m[13]+m[9]*mesh_z,m[14]+m[10]*mesh_z};
    for(int k=0;k<3;++k)out[k]=eye_[k]+view_[k*4]*p[0]+view_[k*4+1]*p[1]+view_[k*4+2]*p[2];
}

// ---------------------------------------------------------------- medium --
// What each effect casts on the world around it (weapon_fx.c light_at()): a
// light in a palette's colour at a heat, of a strength and reach. Several
// shapes of one hit stand in the same place and make one light: a light
// within 0.3 of the reach of another of nearly the same reach adds 0.3 of
// the weaker to the stronger.
void RemasterEffects::light_at(const double world[3],float radius,unsigned palette,float heat,float intensity,const float* vel) {
    if(!medium_ || !(intensity>.02f) || !(radius>1.f))return;
    std::uint8_t rgb[3];colour_at(palette,heat,1.f,rgb);
    const float colour[3]={rgb[0]/255.f*intensity,rgb[1]/255.f*intensity,rgb[2]/255.f*intensity};
    light_rgb(world,radius,colour,vel);
}
void RemasterEffects::light_rgb(const double world[3],float radius,const float rgb[3],const float* vel) {
    if(!medium_ || !(radius>1.f) || !std::isfinite(world[0]+world[1]+world[2]))return;
    for(auto& o:lights_) {
        if(o.lamp)continue;
        const double d[3]={world[0]-o.world[0],world[1]-o.world[1],world[2]-o.world[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>double(radius)*radius*.09 || o.radius>radius*2.f || radius>o.radius*2.f)continue;
        for(int q=0;q<3;++q)o.rgb[q]=o.rgb[q]>rgb[q]?o.rgb[q]+rgb[q]*.3f:rgb[q]+o.rgb[q]*.3f;
        o.radius=std::max(o.radius,radius);
        return;
    }
    if(lights_.size()>=LIGHTS) {
        // A beacon's light is the first to go.
        const auto lamp=std::find_if(lights_.rbegin(),lights_.rend(),[](const Light& o){return o.lamp;});
        if(lamp==lights_.rend())return;
        lights_.erase(std::next(lamp).base());
    }
    Light l{};std::memcpy(l.world,world,sizeof l.world);std::memcpy(l.rgb,rgb,sizeof l.rgb);l.radius=radius;
    if(vel)std::memcpy(l.vel,vel,sizeof l.vel);
    lights_.push_back(l);
}
// The screen rectangle of a box of half-width r around an eye-space point,
// clipped to the viewport; false when it is behind the near plane or off it.
static bool screen_box(const GLdouble pr[16],const GLint vp[4],const double e[3],double r,float out[4]) {
    if(pr[11]!=-1 || pr[3]!=0 || pr[7]!=0 || pr[15]!=0)return false;    // a perspective projection only
    const double near=pr[14]/(pr[10]-1.);
    const double ahead=-e[2];
    if(!(near>0) || ahead+r<=near)return false;
    float box[4]={1e30f,1e30f,-1e30f,-1e30f};
    const double z[2]={-std::max(ahead-r,near),-(ahead+r)};
    for(int c=0;c<8;++c) {
        const double x=e[0]+(c&1?r:-r),y=e[1]+(c&2?r:-r),w=-z[c>>2];
        const double cx=(pr[0]*x+pr[4]*y+pr[8]*z[c>>2]+pr[12])/w,cy=(pr[1]*x+pr[5]*y+pr[9]*z[c>>2]+pr[13])/w;
        const float sx=float(vp[0]+(cx*.5+.5)*vp[2]),sy=float(vp[1]+(cy*.5+.5)*vp[3]);
        box[0]=std::min(box[0],sx);box[1]=std::min(box[1],sy);box[2]=std::max(box[2],sx);box[3]=std::max(box[3],sy);
    }
    out[0]=std::max(box[0],float(vp[0]));out[1]=std::max(box[1],float(vp[1]));
    out[2]=std::min(box[2],float(vp[0]+vp[2]));out[3]=std::min(box[3],float(vp[1]+vp[3]));
    return out[2]>out[0] && out[3]>out[1];
}
// A hot layer (GP_FX_LAYER_GLARE) drawn at GLARE_GAIN: the glare covers its rectangle.
void RemasterEffects::note_glare(const double eye[3],double radius) {
    float box[4];
    if(!screen_box(projection_,viewport_,eye,radius,box))return;
    if(!glare_){std::memcpy(glare_box_,box,sizeof box);glare_=true;return;}
    glare_box_[0]=std::min(glare_box_[0],box[0]);glare_box_[1]=std::min(glare_box_[1],box[1]);
    glare_box_[2]=std::max(glare_box_[2],box[2]);glare_box_[3]=std::max(glare_box_[3],box[3]);
}
bool RemasterEffects::glare_rect(int out[4]) const {
    if(!medium_ || !glare_)return false;
    out[0]=int(std::floor(glare_box_[0]));out[1]=int(std::floor(glare_box_[1]));
    out[2]=int(std::ceil(glare_box_[2]));out[3]=int(std::ceil(glare_box_[3]));
    return out[2]>out[0] && out[3]>out[1];
}
// weapon_fx.c gp_weapon_fx_lights_apply(): the strongest on the screen first,
// brightness times the square of the radius as the camera sees it.
unsigned RemasterEffects::cast_lights(double now_ms,const GLdouble view[16],const GLdouble projection[16],const GLint viewport[4],
                                      CastLight out[CAST_LIGHTS],int rect[4]) const {
    if(!medium_ || lights_.empty())return 0;
    const double moved=now_ms-lights_time_;
    if(!(moved>=0) || moved>LIGHT_STALE_MS)return 0;
    struct Seen {double eye[3];float score;const Light* light;};
    Seen seen[LIGHTS];unsigned n=0;
    for(const auto& l:lights_) {
        double w[3];for(int k=0;k<3;++k)w[k]=l.world[k]+double(l.vel[k])*moved;
        Seen s{};s.light=&l;
        for(int k=0;k<3;++k)s.eye[k]=view[k]*w[0]+view[4+k]*w[1]+view[8+k]*w[2]+view[12+k];
        float box[4];
        if(!screen_box(projection,viewport,s.eye,l.radius,box))continue;
        const double depth=std::max(-s.eye[2],double(l.radius)*.25);
        const float across=float(l.radius/depth);
        s.score=(l.rgb[0]+l.rgb[1]+l.rgb[2])*across*across;
        if(s.score>0 && n<LIGHTS)seen[n++]=s;
    }
    std::sort(seen,seen+n,[](const Seen& a,const Seen& b){return a.light->lamp!=b.light->lamp?b.light->lamp:a.score>b.score;});
    const unsigned used=std::min(n,CAST_LIGHTS);
    float area[4]={1e30f,1e30f,-1e30f,-1e30f};
    for(unsigned i=0;i<used;++i) {
        const auto& s=seen[i];
        float box[4];screen_box(projection,viewport,s.eye,s.light->radius,box);
        area[0]=std::min(area[0],box[0]);area[1]=std::min(area[1],box[1]);area[2]=std::max(area[2],box[2]);area[3]=std::max(area[3],box[3]);
        for(int k=0;k<3;++k){out[i].position[k]=float(s.eye[k]);out[i].colour[k]=s.light->rgb[k];}
        out[i].position[3]=s.light->radius;
    }
    if(!used)return 0;
    rect[0]=int(std::floor(area[0]));rect[1]=int(std::floor(area[1]));rect[2]=int(std::ceil(area[2]));rect[3]=int(std::ceil(area[3]));
    return rect[2]>rect[0] && rect[3]>rect[1]?used:0;
}

// --------------------------------------------------------------- meshes --
// `at`, brought along its own line of sight to `keep` of its depth about `middle` (0: to its plane); depth is measured along `towards`.
void RemasterEffects::flatten(const float eye[3],const float middle[3],const float towards[3],float keep,float at[3]) {
    auto depth=[&](const float p[3]){return towards[0]*p[0]+towards[1]*p[1]+towards[2]*p[2];};
    const float own=depth(at),centre=depth(middle),from=depth(eye);
    if(!(own<from-1.f))return;
    const float part=(centre+(own-centre)*keep-from)/(own-from);
    for(int q=0;q<3;++q)at[q]=eye[q]+(at[q]-eye[q])*part;
}
// An eye this far straight above `middle`, and the way there.
void RemasterEffects::above(const float middle[3],float distance,float eye[3],float away[3]) {
    for(int q=0;q<3;++q){away[q]=q==2?distance:0.f;eye[q]=middle[q]+away[q];}
}
// weapon_fx.c emit(): shade one layer of a baked mesh for where the eye is
// and draw it additively. A vertex without heat, or facing away, is black and
// a triangle with three black corners is dropped.
bool RemasterEffects::emit(int asset_id,int detail,unsigned index,float progress,int palette_id,float level) {
    const gp_fx_asset& asset=gp_fx_assets[detail][asset_id];
    const gp_fx_layer& layer=asset.layer[index];
    const unsigned frames=asset.frames,count=layer.vertices;
    float at=asset.loop?progress*float(frames):progress*float(frames-1);
    unsigned f0=unsigned(std::floor(at)),f1;float mix=at-std::floor(at);
    if(asset.loop){f0%=frames;f1=(f0+1)%frames;}
    else{if(f0>=frames-1){f0=frames-1;mix=0;}f1=f0+1<frames?f0+1:f0;}
    const std::int16_t *p0=layer.positions+std::size_t(f0)*count*3,*p1=layer.positions+std::size_t(f1)*count*3;
    const std::uint8_t *h0=layer.heat+std::size_t(f0)*count,*h1=layer.heat+std::size_t(f1)*count;
    const std::int8_t *n0=layer.normals?layer.normals+std::size_t(f0)*count*3:nullptr,*n1=layer.normals?layer.normals+std::size_t(f1)*count*3:nullptr;
    const auto* table=palette(unsigned(palette_id));
    const bool cold_is_black=!(table[0][0]|table[0][1]|table[0][2]);
    // The eye in mesh units: the inverse of the modelview's 3x3 applied to
    // minus its translation.
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const double a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],k=m[10];
    const double det=a*(e*k-f*h)-b*(d*k-f*g)+c*(d*h-e*g);
    if(!(std::fabs(det)>1e-30))return false;
    const double inv[9]={(e*k-f*h)/det,(c*h-b*k)/det,(b*f-c*e)/det,(f*g-d*k)/det,(a*k-c*g)/det,(c*d-a*f)/det,
                         (d*h-e*g)/det,(b*g-a*h)/det,(a*e-b*d)/det};
    float eye[3];
    for(int r=0;r<3;++r)eye[r]=float(-(inv[r*3]*m[12]+inv[r*3+1]*m[13]+inv[r*3+2]*m[14]));
    float away[3]={eye[0]-layer.centre[0],eye[1]-layer.centre[1],eye[2]-layer.centre[2]};
    const float distance=std::sqrt(away[0]*away[0]+away[1]*away[1]+away[2]*away[2]);
    // A disc on the surface that was hit (its normal is the frame's z): shaded and laid flat as seen from straight above it.
    if(on_surface_)above(layer.centre,distance,eye,away);
    // A camera inside a glow sees its far wall: both sides are lit there.
    const bool within=!(layer.flags&GP_FX_LAYER_OUTSIDE) && distance<layer.radius;
    float turn[9]{};
    const bool facing_viewer=(layer.shade==GP_FX_SHADE_ORB || (layer.flags&GP_FX_LAYER_BILLBOARD)) && distance>1e-3f;
    if(facing_viewer) {
        float *x=turn,*y=turn+3,*z=turn+6;
        for(int q=0;q<3;++q)z[q]=away[q]/distance;
        x[0]=z[2];x[1]=0;x[2]=-z[0];
        float length=std::sqrt(x[0]*x[0]+x[2]*x[2]);
        if(length<1e-3f){x[0]=0;x[1]=-z[2];x[2]=z[1];length=std::sqrt(x[1]*x[1]+x[2]*x[2]);}
        for(int q=0;q<3;++q)x[q]/=length;
        y[0]=z[1]*x[2]-z[2]*x[1];y[1]=z[2]*x[0]-z[0]*x[2];y[2]=z[0]*x[1]-z[1]*x[0];
    }
    // The way a flat layer's depth is measured: the mesh's own z, its frame faces the camera.
    const float towards[3]={0.f,0.f,1.f};
    const int shade=layer.shade;
    const bool radial=layer.flags&GP_FX_LAYER_RADIAL,fade=layer.flags&GP_FX_LAYER_FADE;
    const float gain=layer.gain*level,power=layer.power,floor_level=layer.floor,scale=layer.scale;
    positions_.resize(std::size_t(count)*3);colours_.resize(std::size_t(count)*4);
    unsigned lit=0;
    for(unsigned i=0;i<count;++i) {
        float v[3]={lerp(p0[i*3],p1[i*3],mix)*scale,lerp(p0[i*3+1],p1[i*3+1],mix)*scale,lerp(p0[i*3+2],p1[i*3+2],mix)*scale};
        if(facing_viewer) {
            const float l[3]={v[0]-layer.centre[0],v[1]-layer.centre[1],v[2]-layer.centre[2]};
            for(int q=0;q<3;++q)v[q]=layer.centre[q]+l[0]*turn[q]+l[1]*turn[3+q]+l[2]*turn[6+q];
        }
        std::memcpy(&positions_[i*3],v,sizeof v);
        // Shaded and seen as it is, but at the depth of its middle: moved along its own line of sight.
        if(depth_scale_!=1.f)flatten(eye,layer.centre,towards,depth_scale_,&positions_[i*3]);
        std::uint8_t* rgb=&colours_[i*4];rgb[0]=rgb[1]=rgb[2]=0;rgb[3]=255;
        float heat=lerp(h0[i],h1[i],mix);
        // An engine jet's plume (engine_plume()); its power is 0.5 for the dark palettes: a square root, not pow.
        if(heat_gamma_==.5f)heat=255.f*std::sqrt(heat/255.f);
        else if(heat_gamma_!=1.f)heat=255.f*std::pow(heat/255.f,heat_gamma_);
        if(cold_is_black && heat<.5f)continue;
        float fall=1;
        if(shade!=GP_FX_SHADE_FLAT) {
            float n[3];
            float to[3]={eye[0]-v[0],eye[1]-v[1],eye[2]-v[2]};
            if(shade==GP_FX_SHADE_NORMAL) {
                for(int q=0;q<3;++q)n[q]=lerp(n0[i*3+q],n1[i*3+q],mix);
                // A layer stretched along z (an engine jet's plume and core): the exact normal of the
                // stretched surface and the view in the same stretched space (the dot product is unchanged).
                if(layer_stretch_!=1.f){n[2]/=layer_stretch_;to[2]*=layer_stretch_;}
            } else {
                for(int q=0;q<3;++q)n[q]=v[q]-layer.centre[q];
                // A jet stretched along its axis: its normal has no part along it, only the view is stretched.
                if(shade==GP_FX_SHADE_AXIS){n[2]=0;if(layer_stretch_!=1.f)to[2]*=layer_stretch_;}
            }
            float dot=n[0]*to[0]+n[1]*to[1]+n[2]*to[2];
            if(within && dot<0)dot=-dot;
            if(!(dot>0))continue;
            const float lengths=(n[0]*n[0]+n[1]*n[1]+n[2]*n[2])*(to[0]*to[0]+to[1]*to[1]+to[2]*to[2]);
            if(!(lengths>0))continue;
            if(hot_rim_>0) {
                // An engine jet's hot layer falls to nothing at its silhouette (its facing to the eye).
                const float facing=std::min(1.f,std::fabs(dot)/std::sqrt(lengths));
                heat*=smooth01(facing/hot_rim_);
            }
            if(radial) {
                const float cosine2=std::min(1.f,dot*dot/lengths);
                fall=1.f-std::sqrt(1.f-cosine2);
                if(power!=1.f)fall=std::pow(fall,power);
            } else {
                const float facing=std::min(1.f,dot/std::sqrt(lengths));
                fall=floor_level+(1.f-floor_level)*(power==1.f?facing:std::pow(facing,power));
            }
            if(!(fall>0))continue;
        }
        const std::uint8_t* colour=table[unsigned(std::min(255.f,(fade?heat:heat*fall)+.5f))];
        const float light=fade?gain*fall:gain;
        for(int q=0;q<3;++q){const float value=colour[q]*light;rgb[q]=std::uint8_t(value<0?0:value>255?255:value+.5f);}
        lit|=rgb[0]|rgb[1]|rgb[2];
    }
    if(!lit)return true;
    indices_.clear();
    for(unsigned t=0;t<layer.triangles;++t) {
        const std::uint16_t* tri=layer.indices+t*3;
        const auto* ca=&colours_[tri[0]*4];const auto* cb=&colours_[tri[1]*4];const auto* cc=&colours_[tri[2]*4];
        if(!(ca[0]|ca[1]|ca[2]|cb[0]|cb[1]|cb[2]|cc[0]|cc[1]|cc[2]))continue;
        indices_.insert(indices_.end(),tri,tri+3);
    }
    if(indices_.empty())return true;
    // Medium: a hot layer drives the bloom past its ordinary range (glare). An engine jet's writes its share
    // (glare_scale_, 1 for every weapon) and, past the threshold's reach, marks its own extent.
    // A glare share of 0 (the engines' at ENGINE_GLARE 0, verdict 6's fallback) leaves the layer as Low draws it.
    const bool hot=medium_ && (layer.flags&GP_FX_LAYER_GLARE) && glare_scale_>0.f;
    scene_gl::emission_override(hot?GLARE_GAIN*glare_scale_:layer.bloom*bloom_scale_);
    if(hot && engine_hot_ && GLARE_GAIN*glare_scale_>1.f)engine_extent(m);
    glVertexPointer(3,GL_FLOAT,0,positions_.data());
    glColorPointer(4,GL_UNSIGNED_BYTE,0,colours_.data());
    glDrawElements(GL_TRIANGLES,GLsizei(indices_.size()),GL_UNSIGNED_SHORT,indices_.data());
    stats_.triangles+=indices_.size()/3;
    return true;
}

// weapon_fx.c draw_asset(): each layer at the detail its own size on the
// screen calls for, in its palette and light.
bool RemasterEffects::draw_asset(int asset_id,float progress,unsigned skip,int from,int to,const float* levels) {
    const gp_fx_asset& asset=gp_fx_assets[0][asset_id];
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const float across=float(std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]));
    const float depth=float(-m[14]);
    const float unit_px=depth>asset.radius*across?pixels_per_unit_*across/depth:0;
    // Additive, depth-tested and not written to depth, whatever the caller had.
    const GLboolean cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND);
    GLboolean depth_mask=GL_TRUE;glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_mask);
    glDisable(GL_CULL_FACE);
    scene_gl::disable(GL_TEXTURE_2D);
    scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    bool ok=true,glare=false;
    for(unsigned i=0;i<asset.layers && ok;++i) {
        if(skip>>i&1)continue;
        const float level=levels && i<unsigned(LAYER_SLOTS)?levels[i]:1.f;
        if(!(level>0))continue;
        glare=glare || (asset.layer[i].flags&GP_FX_LAYER_GLARE);
        int detail=0;
        if(unit_px>0) {
            const float pixels=asset.layer[i].radius*unit_px;
            detail=pixels>=NEAR_PIXELS?0:pixels>=MIDDLE_PIXELS?1:2;
        }
        const int own=gp_fx_assets[detail][asset_id].layer[i].palette;
        ok=emit(asset_id,detail,i,progress,own==from?to:own,level);
    }
    glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
    if(medium_ && glare && ok) {
        const double centre[3]={m[12],m[13],m[14]};
        note_glare(centre,double(asset.radius)*across);
    }
    if(cull)glEnable(GL_CULL_FACE);
    if(!blend)scene_gl::disable(GL_BLEND);
    glDepthMask(depth_mask);
    scene_gl::emission_override(-1);
    ++stats_.effects;
    return ok;
}

bool RemasterEffects::effect(const MeshEffect& e,int model,bool camera_facing) {
    if(!enabled_ || e.weapon_fx==WeaponFx::none)return false;
    const auto kind=e.weapon_fx;
    const int duration=std::max(1,e.duration);
    const double age=std::clamp(now_-double(e.start)-double(e.delay),0.,double(duration));
    const int scale=e.scale(unsigned(age));
    const float progress=kind==WeaponFx::launch?1.f-float(scale)/float(std::max(1,e.start_scale)):float(age/duration);
    int asset=-1,burns=-1,from=-1,to=-1;unsigned skip=0;float size=1;   // burns: a fire card of this type (fire_art.h), no mesh
    float levels[LAYER_SLOTS];std::fill(std::begin(levels),std::end(levels),1.f);
    float spin[9]={1,0,0,0,1,0,0,0,1};
    const std::uint32_t seed=hash(e.fx_serial*2654435761u+0x9e37u);
    if(kind==WeaponFx::plasma)return plasma_effect(e,model,age,progress,scale,seed);
    if(kind==WeaponFx::epp)return epp_effect(e,model,age,progress,scale,seed);
    if(kind==WeaponFx::bbq)return bbq_effect(e,model,age,progress,scale,seed);
    if(e.wave_shell)return wave_shell(e,model,age);
    const bool pings=kind==WeaponFx::explosive && e.hit_type==PING_MISSILE;
    // A Sonic's small hit: its glow is ours and its fires are cards; all else of it is the original's, and it throws and lights nothing here.
    if(pings && !(model>=4942 && model<=4969))return ping(e,model,age,scale);
    const bool cold=kind==WeaponFx::explosive && e.hit_type==RING_MISSILE;   // the hit of a Sonic's ring
    enum {NONE,SPIKE,FIRE,THROWN} after=NONE;
    const bool hit=kind==WeaponFx::cannon || kind==WeaponFx::laser;
    float fire_turn=0;
    if((model==5020 || model==5021) && hit) {
        // A cannon or laser hit's spike: gold (GpSpike1) or pink-white (GpSpike2).
        asset=GP_FX_ASSET_SPIKE;from=GP_FX_PALETTE_SPARK_PINK;to=model==5020?GP_FX_PALETTE_SPARK_GOLD:GP_FX_PALETTE_SPARK_PINK;
        roll(unit(seed)*TAU,spin);after=SPIKE;
        if(kind==WeaponFx::laser){for(int i=0;i<4;++i)levels[i]*=LASER_SPIKE;skip|=1u<<4;}
    } else if(model==4972 && (kind==WeaponFx::cannon || kind==WeaponFx::explosive)) {
        asset=GP_FX_ASSET_IMPACT_HAZE;size=SIZE_DOME;
    } else if(model==4978 && kind==WeaponFx::cannon) {
        // The haze of a cannon hit on a craft: the impact dome.
        asset=GP_FX_ASSET_IMPACT_HAZE;size=SIZE_DOME;
    } else if(model==4978 && (kind==WeaponFx::explosive || kind==WeaponFx::muzzle || kind==WeaponFx::launch)) {
        // A launch's haze, or a blast's glows: no ignition of its own in a blast.
        asset=GP_FX_ASSET_LAUNCH_PUFF;size=SIZE_HAZEEXP;rotation(seed,spin);
        if(e.start_scale>EXPLOSION_HAZE_SCALE)skip|=1u<<2;
        if(cold)for(auto& l:levels)l*=SONIC_PUFF;   // under the Sonic's blue dome
    } else if(model==4973 && kind==WeaponFx::laser) {
        asset=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=PALETTE_LASER;size=BURST_HAZE_SIZE;levels[0]*=LASER_HAZE;
    } else if(model==4975 && kind==WeaponFx::laser && e.end_scale<e.start_scale) {
        // Laser 12's green haze: the dome in hazgrn's own colours.
        asset=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=PALETTE_HAZE_GREEN;size=BURST_HAZE_SIZE;
    } else if(model==4977 && (kind==WeaponFx::laser || kind==WeaponFx::explosive) && e.end_scale<e.start_scale) {
        asset=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=GP_FX_PALETTE_HAZE_BLUE;size=BURST_HAZE_SIZE;
    } else if(model>=4957 && model<=4969 && kind==WeaponFx::explosive) {
        burns=FIRE_XO;size=SIZE_EXP01;fire_turn=unit(seed+4*977u)*TAU;after=pings?NONE:FIRE;
    } else if(model>=4942 && model<=4956 && kind==WeaponFx::explosive) {
        burns=FIRE_EXPLA;size=SIZE_EXP2;fire_turn=unit(seed+977u)*TAU;after=pings?NONE:FIRE;
    } else if(model==5023 && hit) {
        // The star-shaped bits a hit throws, upright as the sprite is.
        asset=GP_FX_ASSET_MOTE;skip=1u<<0|1u<<2;to=GP_FX_PALETTE_MOTE;size=SIZE_PART2;after=THROWN;
        if(kind==WeaponFx::laser) {
            GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
            const float distance=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
            if(distance>1)levels[1]*=1.f-LASER_BIT_CLOSE*crowd_weight(pixels_per_unit_*SPRITE_HALF*size*e.start_scale/256.f/distance,screen_height_);
        }
    } else if(kind==WeaponFx::explosive && e.budgeted && (model==4981 || model==4982 || model==4987 || model==4993)) {
        // Glows a blast throws: the round glow without its halo, in the glow's colours.
        asset=GP_FX_ASSET_MOTE;skip=1u<<1|1u<<2;from=GP_FX_PALETTE_GLOW_VIOLET;size=SIZE_GLOW;rotation(seed,spin);after=THROWN;
        to=model==4981?GP_FX_PALETTE_GLOW:model==4982?GP_FX_PALETTE_GLOW_GREEN:model==4987?GP_FX_PALETTE_GLOW_AMBER:GP_FX_PALETTE_GLOW_VIOLET;
    } else if(kind==WeaponFx::trail && model==4993) {
        // The glows a missile drops along its path (GpGlowwp, white-violet), with their halo.
        asset=GP_FX_ASSET_MOTE;skip=1u<<1;size=SIZE_GLOW;rotation(seed,spin);
    } else return false;
    (void)camera_facing;
    if(scale<=0)return true;
    const double origin[3]={e.origin.x,e.origin.y,e.origin.z};
    GLdouble placed[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    if(dry_)for(int k=0;k<3;++k)placed[12+k]=view_[k]*origin[0]+view_[4+k]*origin[1]+view_[8+k]*origin[2]+view_[12+k];
    else glGetDoublev(GL_MODELVIEW_MATRIX,placed);
    const float first_size=float(e.start_scale)/256.f;
    auto [seen,fresh]=seen_.try_emplace(e.fx_serial,now_);
    seen->second=now_;
    if(fresh && trace_)
        std::cerr<<"[effects] "<<(burns>=0?"fire card":gp_fx_assets[0][asset].name)<<" for SHP "<<model<<" at clock "<<long(now_)
                 <<", "<<long(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14]))<<" units from the eye\n";
    // A laser's haze is noted where it stands (even where it fades at close
    // range), so the spike there knows whose it is and pops in its colours.
    if(asset==GP_FX_ASSET_IMPACT_HAZE && kind==WeaponFx::laser)
        hit_note(origin,gp_fx_assets[0][asset].radius*size*first_size,HIT_LASER_DOME,to);
    if(fresh && after==SPIKE) {
        float normal[3];world_axis(placed,2,normal);
        if(kind==WeaponFx::laser)spawn_laser_hit(origin,normal,first_size,seed);
        else if(event_new(EVENT_SPIKE,origin,1200.f*first_size,120))spawn_impact(origin,normal,IMPACT_SIZE*first_size,unsigned(to),seed);
    }
    // A bomb's blast: its aftermath starts with its dome (the first game's
    // haze), on the surface the dome stands on. Its fire cloud and fireballs
    // leave no explosion of their own; the fireballs that run out along the
    // ground leave small fires behind them (blast_fire).
    if(fresh && e.bomb_blast && asset==GP_FX_ASSET_IMPACT_HAZE) {
        const unsigned spec=e.bomb_blast-1u;
        float normal[3];world_axis(placed,2,normal);
        if(normalise(normal)>.5f && event_new(EVENT_BLAST,origin,BOMBS[spec].reach*.2f,BOMBS[spec].scorch_ms)) {
            Blast b;std::memcpy(b.origin,origin,sizeof b.origin);std::memcpy(b.normal,normal,sizeof b.normal);
            b.spec=std::uint8_t(spec);b.born=now_;b.surface=e.normal.x || e.normal.y || e.normal.z;blasts_.push_back(b);
            spawn_bomb(b,seed);
            CharNote note{};std::memcpy(note.origin,origin,sizeof note.origin);std::memcpy(note.normal,normal,sizeof note.normal);
            note.seed=seed;note.spec=std::uint8_t(spec);note.blast=true;char_notes_.push_back(note);
            if(trace_)std::cerr<<"[effects] BLAST "<<(spec?"BMB-1000":"BMB-500")<<" at clock "<<long(now_)<<"\n";
        }
    }
    if(e.bomb_blast && burns==FIRE_EXPLA)blast_fire(e.fx_serial,placed);
    const bool blast_known=e.bomb_blast && std::any_of(blasts_.begin(),blasts_.end(),[&](const Blast& b){
        const double d[3]={origin[0]-b.origin[0],origin[1]-b.origin[1],origin[2]-b.origin[2]};
        return d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(BLAST_PART_REACH)*BLAST_PART_REACH;});
    if(fresh && after==FIRE && !blast_known) {
        const float blast=explosion_size(model,e.start_scale);
        // A missile's blast on a wall or street: its explosion stands over
        // its scorch, lifted off the surface as a bomb's blast lifts its own
        // (docs/MARKS-DESIGN.md#missile-scorch).
        double at[3]={origin[0],origin[1],origin[2]};
        if(e.surface_blast) {
            const double n[3]={e.surface_normal.x,e.surface_normal.y,e.surface_normal.z},lift=double(cooling::EXPLOSION_LIFT*blast);
            at[0]=e.blast_at.x+n[0]*lift;at[1]=e.blast_at.y+n[1]*lift;at[2]=e.blast_at.z+n[2]*lift;
        }
        if(event_new(EVENT_FIRE,at,SPRITE_HALF*size*first_size,400))spawn_explosion(at,blast,seed);
    }
    if(after==THROWN && (e.velocity[0] || e.velocity[1] || e.velocity[2])) {
        Thrown t;std::memcpy(t.origin,origin,sizeof origin);
        for(int k=0;k<3;++k)t.vel[k]=float(e.velocity[k])/256.f;   // units per millisecond
        t.size=SPRITE_HALF*size*float(scale)/256.f;t.heat=1.f-progress;t.palette=std::uint8_t(to>=0?to:GP_FX_PALETTE_GLOW_VIOLET);
        t.laser=kind==WeaponFx::laser;
        thrown_.push_back(t);
    }
    float dome=1;   // what the two close rules leave of a Sonic's dome (below)
    // A dome stands on the surface it hit, centred on it, and the depth
    // buffer cuts it in a circle where it goes into that surface. Seen from
    // close by and from near that surface (flying beside the wall or low over
    // the street it hit) the circle runs right across the dome's bright inside
    // and across the view as one long hard curve. There the dome fades: by how
    // near the eye is to its centre (from DOME_FAR radii in to DOME_CLOSE) and
    // to the surface's plane (from PLANE_CLEAR radii in to PLANE_GONE). A dome
    // seen from far off, or from well above the surface, is whole. (The
    // original's flat sprite is cut there too, but it is small and uneven.)
    if(asset==GP_FX_ASSET_IMPACT_HAZE && (e.normal.x || e.normal.y || e.normal.z)) {
        const float reach=gp_fx_assets[0][asset].radius*size*float(scale)/256.f;
        const double n[3]={view_[0]*e.normal.x+view_[4]*e.normal.y+view_[8]*e.normal.z,
                           view_[1]*e.normal.x+view_[5]*e.normal.y+view_[9]*e.normal.z,
                           view_[2]*e.normal.x+view_[6]*e.normal.y+view_[10]*e.normal.z};
        const double length=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
        const float d=float(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14]));
        const float plane=length>1e-9?float(std::fabs(n[0]*placed[12]+n[1]*placed[13]+n[2]*placed[14])/length):d;
        if(reach>0) {
            const float close=1.f-smooth01((d/reach-DOME_CLOSE)/(DOME_FAR-DOME_CLOSE));
            const float beside=1.f-smooth01((plane/reach-PLANE_GONE)/(PLANE_CLEAR-PLANE_GONE));
            const float keep=1.f-close*beside;
            if(trace_)std::cerr<<"[effects-dome] SHP "<<model<<" clock "<<long(now_)<<" reach "<<reach<<" centre "<<d<<" plane "<<plane<<" keep "<<keep<<"\n";
            if(cold)dome=keep;
            else {
                if(!(keep>0))return true;
                for(auto& l:levels)l*=keep;
            }
        }
    }
    float pop=0,share=1,cloud=1;int pop_palette=int(PALETTE_LASER);
    const float eye_distance=std::max(1.f,float(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14])));
    if(kind==WeaponFx::launch) {
        const auto l=launch_levels(launches_near(origin),pixels_per_unit_*SPRITE_HALF*size*float(scale)/256.f/eye_distance,screen_height_);
        levels[0]*=l.cloud;levels[1]*=l.heart;levels[2]*=l.ignition;cloud=l.size;
    }
    if(after==SPIKE && kind==WeaponFx::laser) {
        // A laser hit's spike pops with light in the laser's own haze colours,
        // shared among the overlapping hits of a stream, and less of it where
        // it is large on the screen (weapon_fx.c LASER_POP).
        hits_near(old_hits_,origin,0,HIT_LASER_DOME,&pop_palette);hits_near(hits_,origin,0,HIT_LASER_DOME,&pop_palette);
        share=std::pow(crowd(origin,LASER_CROWD,HIT_LASER_POP),LASER_POP_SHARE);
        const float near_by=crowd_weight(pixels_per_unit_*LASER_POP_RADIUS*first_size/eye_distance,screen_height_);
        pop=LASER_POP*share*(1.f-LASER_POP_CLOSE*near_by);
    }
    // Medium: a hit lights the wall around it from a little off the surface
    // (1,400 of the spike's units out along it), a laser's in its haze's
    // colours (the first game's are red) and shared as its pop is.
    if(medium_ && after==SPIKE) {
        float normal[3];world_axis(placed,2,normal);
        const double out=1400.*double(scale)/256.*size;
        const double at[3]={origin[0]+normal[0]*out,origin[1]+normal[1]*out,origin[2]+normal[2]*out};
        if(kind==WeaponFx::laser)light_at(at,LASER_HIT_REACH*first_size,unsigned(pop_palette),.8f,LASER_HIT_LIGHT*(1.f-progress)*share);
        else light_at(at,6500.f*first_size,unsigned(to),.85f,.9f*(1.f-progress));
    }
    if(model==4977 && kind==WeaponFx::explosive) {
        // A Starburst's burst dome, large on the screen: BURST_CLOSE of its
        // light, shared with the others of its salvo.
        const float reach=gp_fx_assets[0][asset].radius*size*float(scale)/256.f;
        const float share=crowd(origin,reach,HIT_BURST_HAZE),weight=crowd_weight(pixels_per_unit_*reach/eye_distance,screen_height_);
        // A Starburst's on a wall goes by the eye's distance, not by its size on the screen.
        const float by=e.hit_type==STAR_MISSILE?1.f-star_far(eye_distance):weight;
        if(by>0 && !cold)for(auto& l:levels)l*=1.f-by*(1.f-BURST_CLOSE*share);
        // A Sonic's keeps DOME_KEEP at least: the original's blue is what its hit is seen by.
        if(cold)for(auto& l:levels)l*=std::max(DOME_KEEP,dome*(1.f-weight*(1.f-BURST_CLOSE*share)));
    }
    // A fireball of a bomb's blast stands among the others of it.
    const float among=e.bomb_blast && burns==FIRE_EXPLA?crowd(origin,SPRITE_HALF*first_size,HIT_FIREBALL):1.f;
    if(medium_ && burns==FIRE_EXPLA && !pings) {
        // Its light: as wide as three sprites of its size (up to twice its
        // first), cooling as it goes; one of a blast's shares a bomblet's.
        const float grown=std::min(float(scale)/256.f,first_size*2.f)*size;
        const float heat=.78f-.4f*progress,level=(e.bomb_blast?BOMBLET_LIGHT*among:1.f)*1.5f*std::pow(1.f-progress,1.3f);
        if(e.hit_type==STAR_MISSILE && level>.02f) {
            // A Starburst's on a wall starts in the blue of its dome.
            std::uint8_t usual[3];colour_at(GP_FX_PALETTE_FIRE,heat,1.f,usual);
            float rgb[3];star_light(age,usual,rgb);for(float& c:rgb)c*=level/255.f;
            light_rgb(origin,SPRITE_HALF*3.f*grown,rgb,nullptr);
        } else light_at(origin,SPRITE_HALF*3.f*grown,GP_FX_PALETTE_FIRE,heat,level);
    }
    // A 500 kg bomb's blast sends one ripple out along the surface: the shock
    // ring's mesh in the haze's colour, from 0.25 to 1.5 of the blast's reach
    // in 650 ms, eased out and fading. Seen from near its own plane it is
    // flattened and dimmed as the shock ring is; large on the screen its soft
    // band carries it and its edge fades.
    if(e.bomb_blast==1 && asset==GP_FX_ASSET_IMPACT_HAZE && age<BOMBS[0].ripple_ms) {
        const float ripple=float(age)/BOMBS[0].ripple_ms,eased=1.f-(1.f-ripple)*(1.f-ripple);
        const float radius=BOMBS[0].reach*(BLAST_RIPPLE_FROM+(BLAST_RIPPLE_TO-BLAST_RIPPLE_FROM)*eased);
        const float away=float(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14]));
        float axis[3]={float(placed[8]),float(placed[9]),float(placed[10])};
        if(normalise(axis)>1e-6f && away>1.f) {
            const float facing=std::fabs(float(axis[0]*placed[12]+axis[1]*placed[13]+axis[2]*placed[14]))/away/SHOCK_GRAZE;
            float lit=BLAST_RIPPLE_LEVEL,flat=1.f;
            if(facing<1.f){flat=SHOCK_EDGE_DEPTH+(1.f-SHOCK_EDGE_DEPTH)*facing;lit*=SHOCK_EDGE_LEVEL+(1.f-SHOCK_EDGE_LEVEL)*facing;}
            const float wide=crowd_weight(pixels_per_unit_*radius/away,screen_height_);
            float each[LAYER_SLOTS];std::fill(std::begin(each),std::end(each),0.f);
            each[0]=lit*RIPPLE_BAND;each[1]=lit*(1.f-RIPPLE_EDGE_CLOSE*wide);
            // The dome's frame carries the effect's own scale: take it out.
            const float own=std::sqrt(float(placed[0]*placed[0]+placed[1]*placed[1]+placed[2]*placed[2]));
            const double ring=radius/RIPPLE_RADIUS/std::max(1e-6f,own);
            glPushMatrix();glScaled(ring,ring,ring*flat);
            draw_asset(GP_FX_ASSET_SHOCK,ripple,1u<<2,GP_FX_PALETTE_SHOCK,GP_FX_PALETTE_HAZE,each);
            glPopMatrix();
        }
    }
    // Fire burns in drawn pictures: a card that faces the eye where the original's sprite stands, as large as that is,
    // and sinks into the surface it burns on: a missile's that was found, or that of the bomb's blast it belongs to.
    if(burns>=0) {
        const double centre[3]={placed[12],placed[13],placed[14]};
        FirePlane plane;const FirePlane* on=nullptr;
        auto lies=[&](const double at[3],const double normal[3]) {
            for(int k=0;k<3;++k) {
                plane.at[k]=view_[k]*at[0]+view_[4+k]*at[1]+view_[8+k]*at[2]+view_[12+k];
                plane.normal[k]=view_[k]*normal[0]+view_[4+k]*normal[1]+view_[8+k]*normal[2];
            }
            const double l=std::sqrt(plane.normal[0]*plane.normal[0]+plane.normal[1]*plane.normal[1]+plane.normal[2]*plane.normal[2]);
            if(!(l>1e-6))return;
            for(double& c:plane.normal)c/=l;
            on=&plane;
        };
        if(e.surface_blast) {
            const double at[3]={e.blast_at.x,e.blast_at.y,e.blast_at.z},normal[3]={e.surface_normal.x,e.surface_normal.y,e.surface_normal.z};
            if(e.surface_found)lies(at,normal);
        } else if(e.bomb_blast) {
            const Blast* b=nullptr;double nearest=double(BLAST_PART_REACH)*BLAST_PART_REACH;
            for(const auto& c:blasts_) {
                const double d[3]={origin[0]-c.origin[0],origin[1]-c.origin[1],origin[2]-c.origin[2]},away=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
                if(away<nearest){nearest=away;b=&c;}
            }
            if(b && b->surface){const double normal[3]={b->normal[0],b->normal[1],b->normal[2]};lies(b->origin,normal);}
        }
        const bool drawn=progress*fire_types[burns].frames<fire_types[burns].end;
        return fire(burns,centre,SPRITE_HALF*size*float(scale)/256.f,progress,fire_turn,on,
                    medium_ && drawn?crowd(origin,SPRITE_HALF*first_size,HIT_FIRE_CARD):1.f);
    }
    const GLfloat turn[16]={spin[0],spin[1],spin[2],0,spin[3],spin[4],spin[5],0,spin[6],spin[7],spin[8],0,0,0,0,1};
    glPushMatrix();
    glMultMatrixf(turn);
    const double s=double(scale)/256.*size;
    glScaled(s,s,s);
    // Its dome is flat too, a disc on the surface: what stands in front of the hit hides it.
    if(star_dome(e,model)){depth_scale_=0.f;on_surface_=true;}
    bool ok=draw_asset(asset,progress,cloud!=1.f?skip|1u:skip,from,to,levels);
    if(ok && cloud!=1.f && !(skip&1u)) {   // a launch's cloud, larger than its heart's own mesh
        glPushMatrix();glScaled(cloud,cloud,cloud);
        ok=draw_asset(asset,progress,~1u,from,to,levels);--stats_.effects;
        glPopMatrix();
    }
    depth_scale_=1.f;on_surface_=false;
    if(ok && pop>.01f) {
        // The pop: the spike's own fifth layer, in the haze's colours.
        float lit[LAYER_SLOTS];std::fill(std::begin(lit),std::end(lit),0.f);lit[4]=pop;
        draw_asset(GP_FX_ASSET_SPIKE,progress,0xfu,GP_FX_PALETTE_SPARK_PINK,pop_palette,lit);
    }
    glPopMatrix();
    if(!ok)std::cerr<<"[effects] "<<gp_fx_assets[0][asset].name<<" could not be drawn; the original is used\n";
    return ok;
}

bool RemasterEffects::star_dome(const MeshEffect& e,int model) {return model==4977 && e.weapon_fx==WeaponFx::explosive && e.hit_type==STAR_MISSILE;}
// A Starburst's hit on a wall: none of its dome's close rule from STAR_DOME_WHOLE of the dome's first half-widths, all of
// it from STAR_DOME_CLOSE, a straight line between.
float RemasterEffects::star_far(float distance) {return std::clamp((distance/STAR_DOME-STAR_DOME_CLOSE)/(STAR_DOME_WHOLE-STAR_DOME_CLOSE),0.f,1.f);}
void RemasterEffects::star_light(double age,const std::uint8_t usual[3],float out[3]) {
    const float t=std::clamp(float(age)/STAR_DOME_MS,0.f,1.f);
    for(int k=0;k<3;++k)out[k]=lerp(STAR_LIGHT[k],float(usual[k]),t);
}

// ----------------------------------------------------------- engine jets --
// A craft's engine glow (docs/WEAPON-EFFECTS.md#engines; the first game's engine_jet(), 21 December 2026):
// the camera-facing halo on an engine node becomes a short jet fixed to the craft, along the node's own -z:
// a round glow where the halo's centre was (its remainder), a tapering plume with knots that travel back,
// and a thin hot core with a nozzle at its root, in the halo's own colours (the mesh engine_jet). Every
// dimension follows this field's scale, so the jet flickers exactly as the halo does; only the knots move
// on their own. No light, no trail; at medium only the core and the nozzle drive the glare, in a pass of
// their own (graphics.cpp glare()).
bool RemasterEffects::engine_family(int shp,int* palette,float* unit) {
    int to;float r;
    switch(shp) {
    case 5010:to=GP_FX_PALETTE_ENGINE_5010;r=ENGINE_UNIT_WOJ_LARGE;break;
    case 5009:to=GP_FX_PALETTE_ENGINE_5009;r=ENGINE_UNIT_WOJ_LARGE;break;
    case 5008:to=GP_FX_PALETTE_ENGINE_5008;r=ENGINE_UNIT_WOJ_LARGE;break;
    case 5011:case 5007:to=GP_FX_PALETTE_ENGINE_5011;r=ENGINE_UNIT_WOJ_LARGE;break;   // one texture picture
    case 4981:to=GP_FX_PALETTE_GLOW;r=ENGINE_UNIT_WOJ_SMALL;break;                    // the first game's glo01
    case 4991:to=GP_FX_PALETTE_ENGINE_WBP;r=ENGINE_UNIT_WOJ_SMALL;break;              // GpGlowwbp's rings
    case 4993:to=GP_FX_PALETTE_ENGINE_WP;r=ENGINE_UNIT_WOJ_SMALL;break;               // GpGlowwp's rings
    default:return false;
    }
    if(palette)*palette=to;
    if(unit)*unit=r;
    return true;
}
float RemasterEffects::engine_length(float unit_peak) {
    if(unit_peak<=ENGINE_LEN_U0)return ENGINE_LEN_SMALL;
    if(unit_peak>=ENGINE_LEN_U1)return ENGINE_LEN_BIG;
    return ENGINE_LEN_SMALL+(ENGINE_LEN_BIG-ENGINE_LEN_SMALL)*(unit_peak-ENGINE_LEN_U0)/(ENGINE_LEN_U1-ENGINE_LEN_U0);
}
unsigned RemasterEffects::engine_version(float size,unsigned now) {
    const float at[3]={ENGINE_NEAR,ENGINE_MIDDLE,ENGINE_FAR};
    if(now>3)return size>=at[0]?0u:size>=at[1]?1u:size>=at[2]?2u:3u;
    while(now>0 && size>=at[now-1]*ENGINE_HYSTERESIS)--now;
    while(now<3 && size<at[now])++now;
    return now;
}
void RemasterEffects::engine_plume(int palette,float* level,float* gamma) {
    const bool dark=palette==GP_FX_PALETTE_ENGINE_5010 || palette==GP_FX_PALETTE_ENGINE_5009 ||
                    palette==GP_FX_PALETTE_ENGINE_5008 || palette==GP_FX_PALETTE_ENGINE_5011;
    if(level)*level=dark?ENGINE_PLUME_DARK:ENGINE_PLUME;
    if(gamma)*gamma=dark?ENGINE_PLUME_GAMMA:1.f;
}
float RemasterEffects::engine_pod_orb(int craft_model) {return craft_model==ENGINE_POD_MODEL?ENGINE_POD_ORB:1.f;}
float RemasterEffects::engine_glare_cut() const {return ENGINE_GLARE_CUT;}
bool RemasterEffects::take_engine_glare_rect(int out[4]) {
    const bool had=engine_glare_;engine_glare_=false;
    if(!medium_ || !had)return false;
    out[0]=int(std::floor(engine_box_[0]));out[1]=int(std::floor(engine_box_[1]));
    out[2]=int(std::ceil(engine_box_[2]));out[3]=int(std::ceil(engine_box_[3]));
    return out[2]>out[0] && out[3]>out[1];
}
// The drawn triangles of the layer emit() just drew, on the screen (drawable pixels), added to the engines'
// glare extent. A corner behind the eye takes the whole view.
void RemasterEffects::engine_extent(const GLdouble m[16]) {
    const GLdouble* pr=engine_projection_;const GLint* vp=engine_viewport_;
    float box[4]={1e30f,1e30f,-1e30f,-1e30f};
    for(const auto index:indices_) {
        const float* v=&positions_[std::size_t(index)*3];
        const double e[3]={m[0]*v[0]+m[4]*v[1]+m[8]*v[2]+m[12],m[1]*v[0]+m[5]*v[1]+m[9]*v[2]+m[13],m[2]*v[0]+m[6]*v[1]+m[10]*v[2]+m[14]};
        const double w=pr[3]*e[0]+pr[7]*e[1]+pr[11]*e[2]+pr[15];
        if(!(w>1e-6)) {box[0]=float(vp[0]);box[1]=float(vp[1]);box[2]=float(vp[0]+vp[2]);box[3]=float(vp[1]+vp[3]);break;}
        const double cx=(pr[0]*e[0]+pr[4]*e[1]+pr[8]*e[2]+pr[12])/w,cy=(pr[1]*e[0]+pr[5]*e[1]+pr[9]*e[2]+pr[13])/w;
        const float sx=float(vp[0]+(cx*.5+.5)*vp[2]),sy=float(vp[1]+(cy*.5+.5)*vp[3]);
        box[0]=std::min(box[0],sx);box[1]=std::min(box[1],sy);box[2]=std::max(box[2],sx);box[3]=std::max(box[3],sy);
    }
    box[0]=std::max(box[0],float(vp[0]));box[1]=std::max(box[1],float(vp[1]));
    box[2]=std::min(box[2],float(vp[0]+vp[2]));box[3]=std::min(box[3],float(vp[1]+vp[3]));
    if(!(box[2]>box[0] && box[3]>box[1]))return;
    if(!engine_glare_){std::memcpy(engine_box_,box,sizeof box);engine_glare_=true;return;}
    engine_box_[0]=std::min(engine_box_[0],box[0]);engine_box_[1]=std::min(engine_box_[1],box[1]);
    engine_box_[2]=std::max(engine_box_[2],box[2]);engine_box_[3]=std::max(engine_box_[3],box[3]);
}
void RemasterEffects::engine_state_set() {
    engine_run_cull_=glIsEnabled(GL_CULL_FACE);engine_run_blend_=glIsEnabled(GL_BLEND);
    engine_run_depth_mask_=GL_TRUE;glGetBooleanv(GL_DEPTH_WRITEMASK,&engine_run_depth_mask_);
    glDisable(GL_CULL_FACE);
    scene_gl::disable(GL_TEXTURE_2D);
    scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    engine_run_state_=true;
}
void RemasterEffects::engine_run_begin() {engine_run_=true;}
bool RemasterEffects::engine_run_end() {
    const bool was=engine_run_;
    if(engine_run_state_) {
        glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
        if(engine_run_cull_)glEnable(GL_CULL_FACE);
        if(!engine_run_blend_)scene_gl::disable(GL_BLEND);
        glDepthMask(engine_run_depth_mask_);
        scene_gl::emission_override(-1);
        engine_run_state_=false;
    }
    engine_run_=false;
    return was;
}
bool RemasterEffects::engine_jet(int shp,int scale,int maximum,std::uint32_t seed,int craft_model,unsigned only) {
    int palette_id;float r;
    if(!enabled_ || scale<=0 || !engine_family(shp,&palette_id,&r))return false;
    if(ENGINE_HIDE>0)return true;
    if(maximum<scale)maximum=scale;
    // The craft are drawn before begin() (or after it, deferred with the blended draws), so the jet reads the
    // projection and viewport it is drawn with, and builds the palettes if they are not built yet.
    layer_colours();
    if(!engine_run_state_){glGetDoublev(GL_PROJECTION_MATRIX,engine_projection_);glGetIntegerv(GL_VIEWPORT,engine_viewport_);}
    const float screen_height=float(engine_viewport_[3]),pixels_per_unit=screen_height*.5f*float(engine_projection_[5]);
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    // The node's axes in eye space (hierarchy_pose's basis under the craft's placement): unit length.
    const double across=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]);
    if(!(across>1e-9))return false;
    const float u_world=r*float(scale)/256.f,unit_peak=r*float(maximum)/256.f;   // U and the node's largest U
    const float draw_scale=u_world/SPRITE_HALF;                                      // world units per mesh unit
    const float depth=float(-m[14]);
    // Pixels per mesh unit at the node, U in pixels and the size P that picks the detail version.
    const float unit_px=depth>0?pixels_per_unit*draw_scale*float(across)/depth:0.f;
    const float u_px=unit_px*SPRITE_HALF;
    const float size=unit_px>0 && screen_height>0?u_px*float(maximum)/float(scale)/screen_height:1.f;
    auto& node=engine_nodes_[seed];
    unsigned version=engine_version(size,node.version);
    node.version=std::uint8_t(version);node.seen=now_;
    if(version>=3)return false;   // small on the screen: the original halo is the farthest version
    const float k=engine_length(unit_peak);
    // Near the far threshold the jet turns round, at the halo's size and light, so the switch shows no step.
    const float round=smooth01((size-ENGINE_FAR)/(ENGINE_ROUND-ENGINE_FAR));
    const float stretch=ENGINE_ROUND_STRETCH+(k-ENGINE_ROUND_STRETCH)*round;
    const float orb=ENGINE_ORB_FAR+(ENGINE_ORB-ENGINE_ORB_FAR)*std::clamp((size-ENGINE_MIDDLE)/(ENGINE_ORB_NEAR-ENGINE_MIDDLE),0.f,1.f);
    float plume_level,plume_gamma;engine_plume(palette_id,&plume_level,&plume_gamma);
    float levels[4]={ENGINE_ROUND_ORB+(orb-ENGINE_ROUND_ORB)*round,plume_level,
                     ENGINE_CORE*smooth01((size-ENGINE_MIDDLE)/(ENGINE_CORE_FADE-ENGINE_MIDDLE)),
                     ENGINE_NOZZLE*smooth01((size-ENGINE_NEAR)/(ENGINE_NOZZLE_FADE-ENGINE_NEAR))};
    // Its axis (the node's -z) and the direction from the eye to the node, in eye space.
    float axis[3]={float(-m[8]),float(-m[9]),float(-m[10])};normalise(axis);
    float to[3]={float(m[12]),float(m[13]),float(m[14])};
    const float away=normalise(to);
    const float endon=smooth01((std::fabs(axis[0]*to[0]+axis[1]*to[1]+axis[2]*to[2])-ENGINE_ENDON_FROM)/(ENGINE_ENDON_TO-ENGINE_ENDON_FROM));
    levels[0]*=1.f+ENGINE_ENDON_ORB*endon;levels[1]*=1.f-ENGINE_ENDON_PLUME*endon;
    levels[2]*=1.f-ENGINE_ENDON_HOT*endon;levels[3]*=1.f-ENGINE_ENDON_HOT*endon;
    // Large on the screen.
    const float big=crowd_weight(u_px,screen_height);
    levels[0]*=1.f-ENGINE_BIG_ORB*big;levels[1]*=1.f-ENGINE_BIG_PLUME*big;levels[2]*=1.f-ENGINE_BIG_HOT*big;levels[3]*=1.f-ENGINE_BIG_HOT*big;
    // The eye near or inside the jet: its distance to the axis, node to tip.
    {
        const float length=stretch*u_world;
        const float along=std::clamp(-(to[0]*axis[0]+to[1]*axis[1]+to[2]*axis[2])*away,0.f,length);
        float d2=0;
        for(int q=0;q<3;++q){const float e=to[q]*away+axis[q]*along;d2+=e*e;}
        const float clear=smooth01((std::sqrt(d2)-ENGINE_GONE*u_world)/((ENGINE_CLEAR-ENGINE_GONE)*u_world));
        for(float& level:levels)level*=clear;
    }
    // Behind the eye: replaced, nothing to draw.
    const float reach_world=SPRITE_HALF*(1.1f+1.12f*stretch)*draw_scale;
    if(depth+reach_world<0)return true;
    const float progress=float(std::fmod(std::fmod(now_,8160.)/double(ENGINE_LOOP_MS)+unit(seed),1.));
    const unsigned skip=(version==0?0u:version==1?1u<<3:(1u<<2|1u<<3))|(~only&15u);
    const gp_fx_asset& asset=gp_fx_assets[version][GP_FX_ASSET_ENGINE_JET];
    const std::uint64_t before=stats_.triangles;
    // Additive, depth-tested and not written to depth, whatever the caller had: once for a run of jets.
    const bool own_state=!engine_run_;
    if(!engine_run_state_)engine_state_set();
    glare_scale_=ENGINE_GLARE*(1.f-big);engine_hot_=true;
    bool ok=true;
    glPushMatrix();
    glScaled(draw_scale,draw_scale,draw_scale);
    levels[0]*=engine_pod_orb(craft_model);   // one craft model's round glow at its own level
    if(version==1){levels[1]*=ENGINE_MID_PLUME;levels[2]*=ENGINE_MID_CORE;}   // the middle version (ruling 6)
    for(unsigned i=0;i<asset.layers && i<4 && ok;++i) {
        if(skip>>i&1 || !(levels[i]>.002f))continue;
        const bool long_layer=i==1 || i==2;   // the plume and the core are stretched along the axis about the node
        layer_stretch_=long_layer?stretch:1.f;hot_rim_=i==2 || i==3?ENGINE_HOT_RIM:0.f;heat_gamma_=i==1?plume_gamma:1.f;
        if(long_layer){glPushMatrix();glScaled(1.,1.,double(stretch));}
        const int own=asset.layer[i].palette;
        ok=emit(GP_FX_ASSET_ENGINE_JET,int(version),i,progress,own==GP_FX_PALETTE_GLOW?palette_id:own,levels[i]);
        if(long_layer)glPopMatrix();
    }
    glPopMatrix();
    layer_stretch_=1.f;hot_rim_=0.f;glare_scale_=1.f;heat_gamma_=1.f;engine_hot_=false;
    if(own_state){engine_run_=true;engine_run_end();engine_run_=false;}
    const std::uint64_t drawn=stats_.triangles-before;
    stats_.triangles=before;stats_.engine_triangles+=drawn;++stats_.engines;
    if(!ok)std::cerr<<"[effects] engine_jet could not be drawn; the original is used\n";
    return ok;
}

bool RemasterEffects::missile_flame(int model,int scale,std::uint32_t seed) {
    if(!enabled_ || scale<=0)return false;
    int to;
    switch(model) {
    case 4981:to=GP_FX_PALETTE_GLOW;break;
    case 4982:to=GP_FX_PALETTE_GLOW_GREEN;break;
    case 4983:to=GP_FX_PALETTE_GLOW_BLUE;break;
    case 4984:to=GP_FX_PALETTE_GLOW_PINK;break;
    case 4987:to=GP_FX_PALETTE_GLOW_AMBER;break;
    default:return false;
    }
    const float t=float(std::fmod(now_,8192.)),phase=unit(seed)*TAU;
    const float progress=float(std::fmod(std::fmod(now_,4096.)/260.+unit(seed),1.));
    // The halo, the nozzle and the corona flicker unevenly on the game clock.
    const float flicker=1.f+.11f*std::sin(t*.031f+phase)+.08f*std::sin(t*.071f+2.f*phase)+.05f*std::sin(t*.113f);
    float levels[LAYER_SLOTS];
    for(int i=0;i<LAYER_SLOTS;++i)levels[i]=i>=2?flicker:1.f;
    glPushMatrix();
    const double s=double(scale)/256.*SIZE_GLOW;
    glScaled(s,s,s);
    const bool ok=draw_asset(GP_FX_ASSET_MISSILE_FLAME,progress,0,GP_FX_PALETTE_GLOW,to,levels);
    glPopMatrix();
    return ok;
}

// The orbital enemy cannon's rounds (GpNewLaser, GpNewLaserGreen,
// GpNewLaserBlue, SHP 5055-5057, at scale 70) as the first game's bolt mesh,
// drawn in the shape's own frame. The red one is the first game's LASER bolt
// in the engine glow's colours, its shimmer running out and back every 0.3 s
// over the hottest 0.35 of the mesh's cooling; the green and blue ones are its
// Starburst bolts, their shimmer running over 0.25-0.85 every 1.2 s
// (weapon_fx.c GP_FX_LASER and GP_FX_BOLT). From the side the ten discs are slivers with black between them: there the
// sheath and the aura go, and the filament dims (orbital_look(), docs/WEAPON-EFFECTS.md#orbital-side).
RemasterEffects::OrbitalLook RemasterEffects::orbital_look(float along,float disc_pixels,float line_pixels,float height) {
    OrbitalLook l;
    l.w=smooth01((along-ORBITAL_SIDE)/(ORBITAL_ALONG-ORBITAL_SIDE));
    l.sheath=l.aura=l.w;
    l.line=(ORBITAL_LINE+(1.f-ORBITAL_LINE)*l.w)*(1.f-(1.f-ORBITAL_CLOSE)*crowd_weight(disc_pixels,height)*(1.f-l.w));
    // Its line is at most SPARK_THIN of the screen's height in half-width from the side, and its own width along the path.
    const float most=SPARK_THIN*height;
    l.width=line_pixels>most?lerp(most/line_pixels,1.f,l.w):1.f;
    return l;
}
bool RemasterEffects::orbital_bolt(int model,std::uint32_t seed,const float velocity[3]) {
    if(!enabled_ || model<5055 || model>5057)return false;
    const float spin_phase=unit(seed);
    float progress;int to;
    if(model==5055) {
        const float phase=float(std::fmod(std::fmod(now_,3600.)/300.+spin_phase,1.));
        progress=.35f*(phase<.5f?phase*2.f:2.f-phase*2.f);to=GP_FX_PALETTE_GLOW;
    } else {
        const float phase=float(std::fmod(std::fmod(now_,4096.)/600.+spin_phase,1.));
        progress=.25f+.6f*(phase<.5f?phase*2.f:2.f-phase*2.f);to=model==5056?GP_FX_PALETTE_GLOW_GREEN:GP_FX_PALETTE_GLOW_BLUE;
    }
    float spin[9];roll(spin_phase*TAU,spin);
    const GLfloat turn[16]={spin[0],spin[1],spin[2],0,spin[3],spin[4],spin[5],0,spin[6],spin[7],spin[8],0,0,0,0,1};
    glPushMatrix();glMultMatrixf(turn);
    // The angle to its middle, and its sizes on the screen there.
    GLdouble at_eye[16];glGetDoublev(GL_MODELVIEW_MATRIX,at_eye);
    float axis[3]={float(at_eye[8]),float(at_eye[9]),float(at_eye[10])};
    const float across=normalise(axis);
    float sight[3];for(int k=0;k<3;++k)sight[k]=float(at_eye[12+k])+axis[k]*across*BOLT_MIDDLE;
    const float ppu=pixels_per_unit_*across/std::max(1.f,normalise(sight));
    const auto look=orbital_look(std::fabs(axis[0]*sight[0]+axis[1]*sight[1]+axis[2]*sight[2]),BOLT_DISC*ppu,BOLT_FILAMENT*ppu,screen_height_);
    float levels[LAYER_SLOTS];std::fill(std::begin(levels),std::end(levels),1.f);
    levels[1]=look.line;levels[2]=look.sheath;levels[3]=look.aura;
    bool ok=draw_asset(GP_FX_ASSET_BOLT,progress,look.w<1.f?1u<<1:0u,GP_FX_PALETTE_GLOW_GREEN,to,levels);
    if(ok && look.w<1.f) {
        const float usual=gp_fx_assets[0][GP_FX_ASSET_BOLT].layer[1].bloom/GLARE_GAIN;
        glare_scale_=lerp(usual,1.f,look.w);   // medium: its glare goes with it, down to Low's
        glScalef(look.width,look.width,1.f);
        ok=draw_asset(GP_FX_ASSET_BOLT,progress,~(1u<<1),GP_FX_PALETTE_GLOW_GREEN,to,levels);
        glare_scale_=1.f;
    }
    glPopMatrix();
    if(ok && medium_ && model==5055) {
        // Medium: the red round carries the first game's laser bolt light
        // (red-gold, flickering); the green and blue rounds, as its bolts, none.
        GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
        double at[3];world_at(m,0,at);
        const float t=float(std::fmod(now_,8192.)),turn=spin_phase*TAU;
        const float flicker=1.f+.1f*std::sin(t*.053f+turn)+.06f*std::sin(t*.127f+2.f*turn);
        light_at(at,LASER_LIGHT_REACH,GP_FX_PALETTE_GLOW,.72f,LASER_LIGHT_LEVEL*flicker,velocity);
    }
    if(!ok)std::cerr<<"[effects] "<<gp_fx_assets[0][GP_FX_ASSET_BOLT].name<<" could not be drawn; the original is used\n";
    return ok;
}

// The Corsair Warhead's two glows (bomb 10: GpGlowmaa and GpGlowmst, pulsing
// in turn between scales 16 and 72) as the mote's round glow, without its
// star or halo, in each glow's own palette and at the original's scale, as a
// blast's thrown glows are. Near the eye each vertex takes the depth of the glow's middle, so that the mine's body hides
// of it what it hides of the original's flat sprite; from MINE_ROUND on the ball is round. With the eye close to either
// glow both are the original's (mine_close(), asked once a mine before its glows are drawn).
float RemasterEffects::mine_depth(float distance) {return lerp(MINE_DEPTH,1.f,std::clamp((distance-MINE_FLAT)/(MINE_ROUND-MINE_FLAT),0.f,1.f));}
bool RemasterEffects::mine_close(std::uint32_t seed,const double red[3],int red_scale,const double blue[3],int blue_scale) {
    if(!enabled_)return true;
    auto& mine=mines_[seed];mine.seen=now_;
    const float a=distance_to(red)/(SPRITE_HALF*SIZE_GLOW*float(red_scale)/256.f),b=distance_to(blue)/(SPRITE_HALF*SIZE_GLOW*float(blue_scale)/256.f);
    if(a<MINE_NEAR || b<MINE_NEAR)mine.sprites=true;
    else if(a>MINE_CLEAR && b>MINE_CLEAR)mine.sprites=false;
    return mine.sprites;
}
bool RemasterEffects::mine_glow(int model,int scale) {
    if(!enabled_ || scale<=0 || (model!=4981 && model!=4983))return false;
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const float distance=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
    float levels[LAYER_SLOTS];std::fill(std::begin(levels),std::end(levels),scale==MINE_FIRST_SCALE?MINE_FIRST:1.f);
    depth_scale_=mine_depth(distance);
    glPushMatrix();
    const double s=double(scale)/256.*SIZE_GLOW;
    glScaled(s,s,s);
    const bool ok=draw_asset(GP_FX_ASSET_MOTE,0,1u<<1|1u<<2,GP_FX_PALETTE_GLOW_VIOLET,model==4981?GP_FX_PALETTE_GLOW:GP_FX_PALETTE_GLOW_BLUE,levels);
    glPopMatrix();depth_scale_=1.f;
    return ok;
}

// ------------------------------------------------------- Corsair Plasma --
// The sequel's cannon 11 (docs/WEAPON-EFFECTS.md#plasma): a round ball where
// the original's violet sprite is, of its size and colours, with a breathing
// halo and a tail as long as the ball is fast. The ball is the original's
// picture and no rule changes it; the halo, the tail and a hit's pop are taken
// back where they would be large on the screen.
float RemasterEffects::near_keep(float half_pixels,float screen_height) {
    if(!(screen_height>0))return 0;
    return 1.f-smooth01((half_pixels/screen_height-.05f)/.13f);
}
static float plasma_launch(double age) {return std::clamp(float(age)/PLASMA_LAUNCH_MS,0.f,1.f);}
float RemasterEffects::plasma_halo(double age,int serial,unsigned n,float halo_half_pixels,float screen_height) {
    const float breath=1.f+PLASMA_BREATH*std::sin(float(std::fmod(age,double(PLASMA_BREATH_MS)))/PLASMA_BREATH_MS*TAU+
                                                  float(std::fmod(double(PLASMA_BREATH_STEP)*serial,double(TAU))));
    return PLASMA_HALO*breath*plasma_launch(age)/std::sqrt(float(std::max(1u,n)))*near_keep(halo_half_pixels,screen_height);
}
float RemasterEffects::plasma_tail_length(float speed) {return std::clamp(speed*PLASMA_TAIL_MS,PLASMA_TAIL_MIN,PLASMA_TAIL_MAX);}
float RemasterEffects::plasma_tail_keep(float halo_half_pixels,float screen_height) {
    const float keep=near_keep(halo_half_pixels,screen_height);
    return keep*keep;
}
float RemasterEffects::plasma_spot_heat(float first,float age) {return first*std::sqrt(std::clamp(1.f-age,0.f,1.f));}
float RemasterEffects::plasma_spot_rise(double since) {return std::clamp(float(since)/PLASMA_POP_MS,0.f,1.f);}
float RemasterEffects::plasma_pop_keep(float half_pixels,float screen_height) {
    return PLASMA_POP_NEAR+(1.f-PLASMA_POP_NEAR)*near_keep(half_pixels,screen_height);
}
bool RemasterEffects::plasma_pop(double age,float* radius,float* level) {
    if(!(age>=0) || age>=PLASMA_POP_MS)return false;
    const float left=1.f-float(age)/PLASMA_POP_MS;
    *radius=PLASMA_POP_R*left;*level=PLASMA_POP*left;
    return true;
}
float RemasterEffects::plasma_star_radius(int scale) {return PLASMA_STAR_R*float(scale)/256.f;}
float RemasterEffects::plasma_star_burst(int scale,float progress,float* level) {
    *level=PLASMA_STAR_BURST*std::clamp(1.f-progress,0.f,1.f);
    return PLASMA_STAR_WIDE*plasma_star_radius(scale);
}
void RemasterEffects::plasma_note(const double world[3]) {
    if(enabled_)plasma_balls_.push_back({world[0],world[1],world[2]});
}
bool RemasterEffects::plasma_ball(int model,int scale,int serial,double age,const double world[3],const float velocity[3]) {
    if(!enabled_ || model!=PLASMA_SHAPE || scale<=0)return false;
    const float size=float(scale)/PLASMA_SCALE,radius=PLASMA_BALL_R*size,launch=plasma_launch(age);
    if(medium_ && launch>0) {
        float colour[3];for(int k=0;k<3;++k)colour[k]=PLASMA_LIGHT_RGB[k]/255.f*PLASMA_LIGHT*launch;
        light_rgb(world,PLASMA_LIGHT_REACH,colour,velocity);
    }
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const float distance=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
    if(distance<SHELL_CLEAR*radius)return false;    // the eye inside the ball: the original sprite
    // The balls within two of its radii on the screen, itself among them.
    auto seen=[&](const double at[3],float out[2]) {
        double e[3];for(int k=0;k<3;++k)e[k]=view_[k]*at[0]+view_[4+k]*at[1]+view_[8+k]*at[2]+view_[12+k];
        if(!(e[2]<-1.))return false;
        out[0]=float(e[0]/-e[2])*pixels_per_unit_;out[1]=float(e[1]/-e[2])*pixels_per_unit_;
        return true;
    };
    unsigned n=0;float own[2],other[2];
    if(seen(world,own))for(const auto& b:plasma_balls_) {
        if(!seen(b.data(),other))continue;
        const float dx=other[0]-own[0],dy=other[1]-own[1],reach=2.f*pixels_per_unit_*radius/distance;
        if(dx*dx+dy*dy<reach*reach)++n;
    }
    if(trace_)std::cerr<<"[effects-plasma] ball "<<serial<<" age "<<age<<" at "<<distance<<" speed "
        <<std::sqrt(velocity[0]*velocity[0]+velocity[1]*velocity[1]+velocity[2]*velocity[2])<<" among "<<n<<"\n";
    const double ball=radius/SPRITE_HALF;
    glPushMatrix();glScaled(ball,ball,ball);
    const bool ok=draw_asset(GP_FX_ASSET_MOTE,0,1u<<1|1u<<2,GP_FX_PALETTE_GLOW_VIOLET,int(PALETTE_CORSAIR),nullptr);
    glPopMatrix();
    if(!ok)return false;
    const float halo=PLASMA_HALO_R*size;
    float levels[LAYER_SLOTS]{};levels[2]=plasma_halo(age,serial,n,pixels_per_unit_*halo/distance,screen_height_);
    if(levels[2]>.002f) {
        const double wide=halo/gp_fx_assets[0][GP_FX_ASSET_MOTE].layer[2].radius;
        glPushMatrix();glScaled(wide,wide,wide);
        draw_asset(GP_FX_ASSET_MOTE,0,1u<<0|1u<<1,GP_FX_PALETTE_GLOW_VIOLET,int(PALETTE_CORSAIR),levels);
        glPopMatrix();
    }
    PlasmaTail t;std::memcpy(t.head,world,sizeof t.head);std::memcpy(t.dir,velocity,sizeof t.dir);
    const float speed=normalise(t.dir);
    if(speed>1e-3f && launch>0) {
        t.length=plasma_tail_length(speed);t.start=radius;
        t.level=PLASMA_TAIL_GAIN*launch*plasma_tail_keep(pixels_per_unit_*halo/distance,screen_height_);
        if(t.level>.002f)plasma_tails_.push_back(t);
    }
    return true;
}
// A plasma hit's shape. On a hull the original's grey crumbs (SHP 5012-5019)
// stay as the engine draws them (false is returned) and a violet pop, sparks
// and a warm spot are added where the ball struck. On a craft the white star
// (SHP 4970) becomes the flash mesh, of its size, spin and place.
bool RemasterEffects::plasma_effect(const MeshEffect& e,int model,double age,float progress,int scale,std::uint32_t seed) {
    const bool hull=model>=5012 && model<=5019;
    if(!hull && model!=4970)return false;
    const double at[3]={e.contact.x,e.contact.y,e.contact.z};
    float normal[3]={float(e.contact_normal.x),float(e.contact_normal.y),float(e.contact_normal.z)};
    const bool facing=normalise(normal)>.5f;
    auto [seen,fresh]=seen_.try_emplace(e.fx_serial,now_);
    seen->second=now_;
    if(fresh) {
        if(facing)plasma_hit(at,normal,hull?nullptr:e.contact_drift.data(),hull,seed);
        if(trace_)std::cerr<<"[effects] PLASMA hit on a "<<(hull?"hull":"craft")<<" for SHP "<<model<<" at clock "<<long(now_)<<"\n";
    }
    // Medium: its light, from a little off the surface, over the life of the pop.
    float radius=0,level=0;
    const bool pop=plasma_pop(age,&radius,&level);
    if(medium_ && pop) {
        const float left=1.f-float(age)/PLASMA_POP_MS;
        double from[3];float colour[3];
        const double star[3]={e.origin.x,e.origin.y,e.origin.z};
        for(int k=0;k<3;++k) {
            from[k]=hull?at[k]+(facing?normal[k]:0.f)*PLASMA_HIT_LIFT:star[k];
            colour[k]=PLASMA_HIT_RGB[k]/255.f*PLASMA_HIT_LIGHT*left;
        }
        light_rgb(from,PLASMA_HIT_REACH,colour,nullptr);
    }
    if(hull) {
        if(pop){PlasmaPop p;std::memcpy(p.origin,at,sizeof p.origin);p.radius=radius;p.level=level;plasma_pops_.push_back(p);}
        return false;
    }
    if(scale<=0)return true;
    // The engine's own roll about the view axis, over a turn of the hit's own.
    float turned[9],rolled[9];rotation(seed,turned);
    roll(float(e.rotation+e.spin*int(age/20))/65536.f*TAU,rolled);
    const GLfloat a[16]={rolled[0],rolled[1],rolled[2],0,rolled[3],rolled[4],rolled[5],0,rolled[6],rolled[7],rolled[8],0,0,0,0,1};
    const GLfloat b[16]={turned[0],turned[1],turned[2],0,turned[3],turned[4],turned[5],0,turned[6],turned[7],turned[8],0,0,0,0,1};
    // The ball stays white and the rays are violet. The burst is a hull hit's pop round it: the ball's mesh,
    // shrinking with the star, its level falling over the star's whole life.
    float levels[LAYER_SLOTS]{};levels[0]=PLASMA_STAR_BALL;levels[1]=PLASMA_STAR_RAYS;
    glPushMatrix();
    glMultMatrixf(a);glMultMatrixf(b);
    const double s=double(plasma_star_radius(scale))/SPRITE_HALF;
    glPushMatrix();glScaled(s,s,s);
    const bool ok=draw_asset(GP_FX_ASSET_FLASH,progress,1u<<1|1u<<2|1u<<3,-1,-1,levels);
    if(ok)draw_asset(GP_FX_ASSET_FLASH,progress,1u<<0|1u<<2|1u<<3,GP_FX_PALETTE_FLASH,int(PALETTE_CORSAIR),levels);
    glPopMatrix();
    if(ok) {
        GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
        const float d=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
        float burst[LAYER_SLOTS]{};
        const float wide=plasma_star_burst(scale,progress,&burst[0]);
        burst[0]*=plasma_pop_keep(pixels_per_unit_*wide/std::max(1.f,d),screen_height_);
        const double w=double(wide)/SPRITE_HALF;
        glScaled(w,w,w);
        draw_asset(GP_FX_ASSET_MOTE,0,1u<<1|1u<<2,GP_FX_PALETTE_GLOW_VIOLET,int(PALETTE_CORSAIR),burst);
    }
    glPopMatrix();
    if(!ok)std::cerr<<"[effects] "<<gp_fx_assets[0][GP_FX_ASSET_FLASH].name<<" could not be drawn; the original is used\n";
    return ok;
}
void RemasterEffects::plasma_hit(const double origin[3],const float normal[3],const float* drift,bool hull,std::uint32_t seed) {
    if(!enabled_)return;
    // A cannon hit's sparks (spawn_impact), at its speeds.
    const float size=IMPACT_SIZE*cooling::CANNON_FIRST_SIZE;
    float u[3],v[3];
    if(!cooling::plane_axes(normal,u,v))return;
    if(hull) {
        Particle* spot=nullptr;
        for(auto& q:particles_) {
            if(q.kind!=P_HOTSPOT || q.soft!=4 || now_-q.born>=q.life)continue;
            const double d[3]={q.origin[0]-origin[0],q.origin[1]-origin[1],q.origin[2]-origin[2]};
            if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(PLASMA_SPOT_REACH)*PLASMA_SPOT_REACH){spot=&q;break;}
        }
        if(spot)spot->heat=std::min(PLASMA_SPOT_MOST,spot->heat+PLASMA_SPOT_STEP);
        else if((spot=particle_new())) {
            std::memcpy(spot->origin,origin,sizeof spot->origin);std::memcpy(spot->normal,normal,sizeof spot->normal);
            spot->kind=P_HOTSPOT;spot->soft=4;spot->palette=std::uint8_t(PALETTE_CORSAIR);spot->heat=PLASMA_SPOT_HEAT;spot->life=PLASMA_SPOT_MS;spot->seed=seed;spot->first=now_;
        }
        if(spot){spot->born=now_;spot->size=PLASMA_SPOT*(1.f+PLASMA_SPOT_GROW*(spot->heat-PLASMA_SPOT_HEAT)/(PLASMA_SPOT_MOST-PLASMA_SPOT_HEAT));}
    }
    for(unsigned k=0;k<unsigned(PLASMA_SPARKS);++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*31u;
        const float tilt=.35f+1.05f*unit(r),turn=TAU*unit(r+1),speed=size*(.004f+.007f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i) {
            q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed+(drift?drift[i]:0.f);
            q->origin[i]=origin[i]+normal[i]*size*.03f;
        }
        q->kind=P_SPARK;q->palette=std::uint8_t(PALETTE_CORSAIR);q->heat=PLASMA_SPARK_HEAT;q->size=PLASMA_SPARK_W;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=PLASMA_SPARK_MS*(1.f+unit(r+3));q->born=now_;q->seed=r;q->soft=2;
    }
}
std::vector<RemasterEffects::PlasmaSpot> RemasterEffects::plasma_spots() const {
    std::vector<PlasmaSpot> out;
    for(const auto& q:particles_)if(q.kind==P_HOTSPOT && q.soft==4)
        out.push_back({{q.origin[0],q.origin[1],q.origin[2]},q.heat,q.size,q.born+q.life,plasma_spot_rise(now_-q.first)});
    return out;
}
// The balls' tails, in aftermath()'s batches: one piece each, narrowing from
// the ball to nothing. None of it is seen at the ball's centre; it rises to
// its full light at the ball's edge and cools from there to the tip.
void RemasterEffects::draw_plasma(float ppu,float height) {
    for(const auto& t:plasma_tails_) {
        const float rel[3]={float(t.head[0]-eye_[0]),float(t.head[1]-eye_[1]),float(t.head[2]-eye_[2])};
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        if(!(d>1.f) || !(t.length>t.start))continue;
        const float width=ppu>0?std::min(PLASMA_TAIL_W,SPARK_THIN*height*d/ppu):PLASMA_TAIL_W;
        const float narrow=width*(1.f-t.start/t.length);
        float side[3];cross3(t.dir,rel,side);
        if(normalise(side)<1e-6f)continue;
        std::uint8_t hot[3],cold[3];
        colour_at(PALETTE_CORSAIR,PLASMA_TAIL_HEAT,t.level,hot);colour_at(PALETTE_CORSAIR,PLASMA_TAIL_END,t.level,cold);
        float whole[3],tip[3];
        for(int q=0;q<3;++q){whole[q]=rel[q]-t.dir[q]*t.start;tip[q]=rel[q]-t.dir[q]*t.length;}
        for(int half=-1;half<=1;half+=2) {
            float wide[3],edge[3];
            for(int q=0;q<3;++q){wide[q]=rel[q]+side[q]*width*half;edge[q]=whole[q]+side[q]*narrow*half;}
            const float rise[4][3]={{rel[0],rel[1],rel[2]},{wide[0],wide[1],wide[2]},{edge[0],edge[1],edge[2]},{whole[0],whole[1],whole[2]}};
            const std::uint8_t dark[4][3]={{0,0,0},{0,0,0},{0,0,0},{hot[0],hot[1],hot[2]}};
            polygon(rise,dark,4,1.f);
            const float back[3][3]={{whole[0],whole[1],whole[2]},{edge[0],edge[1],edge[2]},{tip[0],tip[1],tip[2]}};
            const std::uint8_t lit[3][3]={{hot[0],hot[1],hot[2]},{0,0,0},{cold[0],cold[1],cold[2]}};
            polygon(back,lit,3,1.f);
        }
    }
}
// The hull hits' pops: the ball's mesh, with aftermath()'s modelview (world space from the eye).
void RemasterEffects::draw_plasma_pops() {
    for(const auto& p:plasma_pops_) {
        const double rel[3]={p.origin[0]-eye_[0],p.origin[1]-eye_[1],p.origin[2]-eye_[2]};
        const float d=float(std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]));
        if(!(d>1.f))continue;
        float levels[LAYER_SLOTS]{};
        levels[0]=p.level*plasma_pop_keep(pixels_per_unit_*p.radius/d,screen_height_);
        const double s=p.radius/SPRITE_HALF;
        glPushMatrix();glTranslated(rel[0],rel[1],rel[2]);glScaled(s,s,s);
        draw_asset(GP_FX_ASSET_MOTE,0,1u<<1|1u<<2,GP_FX_PALETTE_GLOW_VIOLET,int(PALETTE_CORSAIR),levels);
        glPopMatrix();
    }
}

// ------------------------------------------------- EPP and BBQ-BOMB --
// EPP types 0 and 1 (docs/WEAPON-EFFECTS.md#epp). The EPP's ball is born
// red-gold and turns when it sheds its first blue glow: a white heart lights
// in it and a magenta skin spreads round it, breathing on every fourth birth.
// The BBQ-BOMB is the same ball that never turns: it stays fire, sticks and
// burns down the wall. Its puffs and flames are the original's own, drawn by
// the renderer in their order; what this adds round them waits for
// aftermath(). The bodies, the engine's own glows and the BBQ-BOMB's heart are
// never taken back by a rule; everything else is, where it would be large on
// the screen. Everything here is placed in world space, so the caller's
// modelview does not matter, and every birth is worked out from the game's
// clock, so a replay repeats exactly at any frame rate.
namespace {
float flicker(double now,float phase) {
    const float t=float(std::fmod(now,8192.));
    return 1.f+.11f*std::sin(t*.031f+phase)+.08f*std::sin(t*.071f+2.f*phase)+.05f*std::sin(t*.113f);
}
// The additive state the baked meshes are drawn with (draw_asset()), put back afterwards.
struct MeshState {
    bool on;GLboolean cull=GL_FALSE,blend=GL_FALSE,depth_mask=GL_TRUE;
    explicit MeshState(bool draw):on(draw) {
        if(!on)return;
        cull=glIsEnabled(GL_CULL_FACE);blend=glIsEnabled(GL_BLEND);glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_mask);
        glDisable(GL_CULL_FACE);
        scene_gl::disable(GL_TEXTURE_2D);
        scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
        glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    }
    ~MeshState() {
        if(!on)return;
        glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
        if(cull)glEnable(GL_CULL_FACE);
        if(!blend)scene_gl::disable(GL_BLEND);
        glDepthMask(depth_mask);
        scene_gl::emission_override(-1);
    }
    MeshState(const MeshState&)=delete;
    MeshState& operator=(const MeshState&)=delete;
};
}
void RemasterEffects::dry(const double view[16],float pixels_per_unit,float height) {
    dry_=true;for(int k=0;k<16;++k)view_[k]=view[k];
    for(int k=0;k<3;++k)eye_[k]=-(view[k*4]*view[12]+view[k*4+1]*view[13]+view[k*4+2]*view[14]);
    pixels_per_unit_=pixels_per_unit;screen_height_=height;
}
void RemasterEffects::dry_end() {
    if(!enabled_ || !dry_)return;
    tinted_lights();
    draw_energy();draw_exhausts(pixels_per_unit_,screen_height_);draw_pings();draw_crowns();
}
std::vector<RemasterEffects::Piece> RemasterEffects::pieces() const {
    std::vector<Piece> out;
    for(const auto& q:particles_)if(q.kind && now_>=q.born && now_-q.born<q.life)
        out.push_back({q.kind,q.palette,q.heat,q.size,q.soft==SOFT_BED?bed_share(q):1.f,q.born,q.life,{q.origin[0],q.origin[1],q.origin[2]},{q.vel[0],q.vel[1],q.vel[2]}});
    return out;
}
unsigned RemasterEffects::particles_free() const {
    return unsigned(std::count_if(particles_.begin(),particles_.end(),[](const Particle& q){return !q.kind;}));
}
float RemasterEffects::distance_to(const double world[3]) const {
    const double d[3]={world[0]-eye_[0],world[1]-eye_[1],world[2]-eye_[2]};
    return std::max(1.f,float(std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2])));
}
float RemasterEffects::keep_near(const double world[3],float radius) const {
    return near_keep(pixels_per_unit_*radius/distance_to(world),screen_height_);
}
float RemasterEffects::weight_large(const double world[3],float radius) const {
    return crowd_weight(pixels_per_unit_*radius/distance_to(world),screen_height_);
}
// The rule of every dome that stands on the surface it hit (effect()): it
// fades where the eye is both near it and near that surface's plane.
float RemasterEffects::dome_keep(const double world[3],const Vec3& normal,float reach) const {
    const double length=std::sqrt(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
    if(!(length>1e-9) || !(reach>0))return 1.f;
    const float d=distance_to(world);
    const float plane=float(std::fabs((world[0]-eye_[0])*normal.x+(world[1]-eye_[1])*normal.y+(world[2]-eye_[2])*normal.z)/length);
    const float close=1.f-smooth01((d/reach-DOME_CLOSE)/(DOME_FAR-DOME_CLOSE));
    const float beside=1.f-smooth01((plane/reach-PLANE_GONE)/(PLANE_CLEAR-PLANE_GONE));
    return 1.f-close*beside;
}
// One round or flat layer of a baked mesh by itself, of this radius about this
// place, facing the camera; its detail and its glare are those of its own size
// (a layer whose centre lies away from its mesh's origin included).
void RemasterEffects::piece(const double world[3],int asset_id,unsigned index,float progress,float radius,int palette_id,float level,const float* turn) {
    if(!(level>.002f) || !(radius>0))return;
    if(dry_){drawn_.push_back({asset_id,index,palette_id,radius,level,{world[0],world[1],world[2]}});return;}
    double e[3];
    for(int k=0;k<3;++k)e[k]=view_[k]*world[0]+view_[4+k]*world[1]+view_[8+k]*world[2]+view_[12+k];
    const float distance=float(std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]));
    const float pixels=distance>radius?pixels_per_unit_*radius/distance:float(NEAR_PIXELS);
    const int detail=pixels>=NEAR_PIXELS?0:pixels>=MIDDLE_PIXELS?1:2;
    const gp_fx_layer& layer=gp_fx_assets[0][asset_id].layer[index];
    const double s=double(radius)/layer.radius;
    GLdouble m[16]{};
    for(int j=0;j<3;++j)for(int k=0;k<3;++k)m[j*4+k]=s*(turn?double(turn[j*3+k]):j==k?1.:0.);
    for(int k=0;k<3;++k)m[12+k]=e[k]-(m[k]*layer.centre[0]+m[4+k]*layer.centre[1]+m[8+k]*layer.centre[2]);
    m[15]=1;
    glPushMatrix();glLoadMatrixd(m);
    emit(asset_id,detail,index,progress,palette_id,level);
    glPopMatrix();
    if(medium_ && (layer.flags&GP_FX_LAYER_GLARE))note_glare(e,radius);
}

RemasterEffects::EppBall RemasterEffects::epp_ball(double age,double since) {
    EppBall b;
    if(since>=0 && since<EPP_BLOOM_MS) {
        const float left=1.f-float(since)/EPP_BLOOM_MS;
        b.bloom=EPP_BLOOM*left;b.bloom_radius=EPP_BLOOM_END+(EPP_BLOOM_R-EPP_BLOOM_END)*left;
    }
    b.turn=std::clamp(float((age-EPP_BIRTH_MS)/EPP_TURN_MS),0.f,1.f);
    const double beat=double(EPP_BIRTH_MS)*EPP_THROB_EVERY;
    if(age>=beat) {
        const float t=float(std::fmod(age,beat))/EPP_THROB_MS;
        if(t<1.f){b.throb=EPP_THROB*(1.f-t)*(1.f-t);b.throb_grow=1.f+(EPP_THROB_R-1.f)*t;}
    }
    return b;
}
float RemasterEffects::epp_ball_light(double age) {return EPP_LIGHT*std::clamp(float((age-EPP_LIGHT_FROM)/EPP_LIGHT_RISE),0.f,1.f);}
float RemasterEffects::epp_hit_light(double age,float close) {
    const float left=std::max(0.f,1.f-float(age)/EPP_HAZE_MS);
    return (EPP_HIT_LIGHT-EPP_HIT_LIGHT_NEAR*close)*left*left;
}
float RemasterEffects::epp_burn_heat(float heat,double age,double life) {
    return heat*std::pow(std::max(0.f,1.f-float(age/life)),EPP_BURN_POW);
}
// The heart, the skin and its throb. All are taken back by the size the ball's
// own body has on the screen.
void RemasterEffects::epp_heart(const double world[3],const EppBall& b,float fade,std::uint32_t seed) {
    const float h=EPP_BALL,glow=flicker(now_,unit(seed)*TAU)*b.turn*fade;
    if(!(glow>0))return;
    const float skin=EPP_SKIN_R*h,keep=keep_near(world,EPP_BODY_R*h);
    piece(world,GP_FX_ASSET_BOLT,4,0,EPP_HEART_R*h,int(PALETTE_EPP),EPP_HEART*glow*keep);
    piece(world,GP_FX_ASSET_TRAIL_GLOW,1,0,skin,int(PALETTE_EPP),EPP_SKIN*glow*keep);
    if(b.throb>0)piece(world,GP_FX_ASSET_TRAIL_GLOW,1,0,skin*b.throb_grow,int(PALETTE_EPP),b.throb*b.turn*fade*keep);
}
// A streak off a ball's skin or a thrown glow, across the way it flies.
void RemasterEffects::crackle(const double from[3],const float carried[3],double age,const Crackle& c,unsigned palette_id,float heat,std::uint32_t seed) {
    if(age>=c.life_high)return;
    Particle* q=particle_new();if(!q)return;
    float ahead[3]={carried[0],carried[1],carried[2]},side[3],away[3];
    sphere_point(seed,away);sphere_point(seed+2u,side);
    if(normalise(ahead)>1e-3f) {
        const float along=side[0]*ahead[0]+side[1]*ahead[1]+side[2]*ahead[2];
        for(int k=0;k<3;++k)side[k]-=ahead[k]*along;
        if(normalise(side)<1e-4f)for(int k=0;k<3;++k)side[k]=away[k];
    }
    const float speed=lerp(c.slow,c.fast,unit(seed+4u));
    for(int k=0;k<3;++k){q->origin[k]=from[k]+away[k]*EPP_BALL;q->vel[k]=carried[k]*EPP_CRACKLE_CARRY+side[k]*speed;}
    q->kind=P_SPARK;q->palette=std::uint8_t(palette_id);q->heat=heat;q->size=c.size*EPP_BALL;q->gravity=c.gravity;
    q->drag=EPP_CRACKLE_DRAG;q->life=lerp(c.life_low,c.life_high,unit(seed+5u));q->born=now_-age;q->seed=seed;q->soft=2;
}
// What a hit throws over the half space of its surface's normal: `low` of it
// within 30 degrees of the surface.
void RemasterEffects::hemisphere(const double at[3],const float normal[3],unsigned count,float low,float speed_low,float speed_high,float life_low,
                                 float life_high,float drag,float size,int kind,unsigned palette_id,float heat,std::uint32_t seed) {
    float u[3],v[3];if(!cooling::plane_axes(normal,u,v))return;
    for(unsigned k=0;k<count;++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*31u;
        const bool flat=(float(k)+unit(r+6u))/float(count)<low;
        const float up=flat?std::sin(EPP_SPARK_TILT*unit(r)):low>0?lerp(std::sin(EPP_SPARK_TILT),1.f,unit(r)):unit(r);
        const float turn=TAU*unit(r+1u),out=std::sqrt(std::max(0.f,1.f-up*up)),speed=lerp(speed_low,speed_high,unit(r+2u));
        for(int i=0;i<3;++i) {
            q->vel[i]=(normal[i]*up+(u[i]*std::cos(turn)+v[i]*std::sin(turn))*out)*speed;
            q->origin[i]=at[i]+normal[i]*size;
        }
        q->kind=std::uint8_t(kind);q->palette=std::uint8_t(palette_id);q->heat=heat;q->size=size;q->gravity=ENERGY_GRAVITY;q->drag=drag;
        q->life=lerp(life_low,life_high,unit(r+3u));q->born=now_;q->seed=r;q->soft=2;
    }
}
// The embers a flame throws and the ball on a damage pulse: up, a little aside and out from the surface.
void RemasterEffects::flame_embers(const double at[3],const float normal[3],unsigned count,double age,std::uint32_t bomb,std::uint32_t seed,bool bed) {
    for(unsigned k=0;k<count;++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+300u+k*43u;
        const float side[3]={BBQ_FIRE_ASIDE*(2.f*unit(r)-1.f),0,BBQ_FIRE_ASIDE*(2.f*unit(r+1u)-1.f)};
        const float into=side[0]*normal[0]+side[2]*normal[2];
        const float up=lerp(BBQ_FIRE_UP_LOW,BBQ_FIRE_UP_HIGH,unit(r+2u)),out=lerp(BBQ_FIRE_OUT_LOW,BBQ_FIRE_OUT_HIGH,unit(r+5u));
        for(int i=0;i<3;++i){q->vel[i]=side[i]+normal[i]*(out-into)+(i==1?up:0.f);q->origin[i]=at[i];}
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.78f+.22f*unit(r+4u);q->size=BBQ_FIRE_EMBER*BBQ_FLAME;q->gravity=ENERGY_GRAVITY;q->drag=600.f;
        q->life=900.f+700.f*unit(r+3u);q->born=now_-age;q->seed=r;q->soft=2;q->bomb=bomb;
        if(bed){for(auto& s:q->vel)s*=BBQ_BED_EMBER;q->life=500.f+400.f*unit(r+3u);}
    }
}
// Where a flame burns out, a small dim spot of the bed and its ember, which wait for that moment (born).
void RemasterEffects::bed_spot(const MeshEffect& e,const float normal[3],double age,std::uint32_t bomb,std::uint32_t seed) {
    const auto& spot=bbq_bed[e.fx_flame%6];
    if(!(spot.size>0) || !(BBQ_BED>0))return;
    Particle* q=particle_new();if(!q)return;
    float u[3],v[3];surface_axes(normal,u,v);
    const float a=unit(hash(e.fx_flame*2654435761u+0x51u))*TAU,out=BBQ_BED_ASIDE*BBQ_FLAME;
    const double foot[3]={e.blast_at.x,e.blast_at.y,e.blast_at.z};
    for(int k=0;k<3;++k){q->origin[k]=foot[k]+(u[k]*std::cos(a)+v[k]*std::sin(a))*out;q->normal[k]=normal[k];}
    q->kind=P_HOTSPOT;q->soft=SOFT_BED;q->palette=GP_FX_PALETTE_FIRE;q->heat=BBQ_BED;q->size=spot.size*(BBQ_BED_R/.45f)*BBQ_FLAME;
    q->life=spot.ms*(BBQ_BED_MS/1600.f);q->born=now_-age+e.duration;q->seed=seed;q->bomb=bomb;
    const double from[3]={q->origin[0],q->origin[1],q->origin[2]};
    flame_embers(from,normal,1,age-e.duration,bomb,hash(seed+0xbedu),true);
}
bool RemasterEffects::bed_glows(const Particle& q) const {return q.kind==P_HOTSPOT && q.soft==SOFT_BED && now_>=q.born && now_-q.born<q.life;}
// The spots that stand together share one's heat, at any distance.
float RemasterEffects::bed_share(const Particle& q) const {
    unsigned among=0;
    const double reach=double(BBQ_BED_NEAR)*BBQ_FLAME;
    for(const auto& o:particles_)if(bed_glows(o)) {
        const double d[3]={o.origin[0]-q.origin[0],o.origin[1]-q.origin[1],o.origin[2]-q.origin[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<reach*reach)++among;
    }
    return 1.f/float(std::max(1u,among));
}
unsigned RemasterEffects::bomb_pieces(std::uint32_t bomb) const {
    return unsigned(std::count_if(particles_.begin(),particles_.end(),[&](const Particle& q){return q.kind && q.bomb==bomb && now_>=q.born && now_-q.born<q.life;}));
}

bool RemasterEffects::energy_contact_new(const EnergyContact& c) const {
    const double age=now_-double(c.clock);
    if(!enabled_ || age<0 || age>=400)return false;
    return std::none_of(energy_hits_.begin(),energy_hits_.end(),[&](const EnergyHit& h){return h.serial==c.serial;});
}
void RemasterEffects::energy_contact(const EnergyContact& c,const double surface[3],const float normal[3],bool found) {
    if(!energy_contact_new(c))return;
    EnergyHit h;h.kind=c.kind;h.serial=c.serial;h.born=double(c.clock);
    h.at[0]=c.at.x;h.at[1]=c.at.y;h.at[2]=c.at.z;std::memcpy(h.surface,surface,sizeof h.surface);
    std::memcpy(h.normal,normal,sizeof h.normal);
    const bool facing=normalise(h.normal)>.5f;
    // Where the visible wall stands in front of the contact, the pop, the splash and the sparks start on it.
    float before=0;double away=0;
    for(int k=0;k<3;++k){before+=float(surface[k]-h.at[k])*h.normal[k];away+=(surface[k]-h.at[k])*(surface[k]-h.at[k]);}
    if(before>0)std::memcpy(h.at,surface,sizeof h.at);
    energy_hits_.push_back(h);
    const std::uint32_t seed=hash(c.serial*2654435761u+0x3b1u);
    if(trace_)std::cerr<<"[effects] "<<(c.kind==EnergyContact::splash?"BBQ-BOMB splash":c.kind==EnergyContact::craft?"EPP hit on a craft":"EPP hit")
                       <<" at clock "<<long(now_)<<", "<<long(distance_to(h.at))<<" units from the eye, its surface "<<long(before)<<" units in front of the contact"<<(found?"\n":" (none found)\n");
    if(!facing)return;
    const float hz=EPP_HAZE_HALF;
    if(c.kind==EnergyContact::splash) {
        hemisphere(h.at,h.normal,unsigned(BBQ_SPLASH_EMBERS),0,8.f,20.f,700.f,1300.f,900.f,BBQ_SPLASH_EMBER*EPP_BALL,P_EMBER,GP_FX_PALETTE_FIRE,.95f,seed);
        return;
    }
    if(c.kind==EnergyContact::craft) {
        hemisphere(h.at,h.normal,unsigned(EPP_CRAFT_SPARKS),EPP_SPARK_LOW,EPP_CRAFT_SLOW,EPP_CRAFT_FAST,300.f,700.f,500.f,EPP_CRAFT_SPARK_SIZE*EPP_BALL,
                   P_SPARK,GP_FX_PALETTE_GLOW_BLUE,1.f,seed);
        return;
    }
    const auto sparks=[&](float count,unsigned palette_id,float heat,std::uint32_t r) {
        hemisphere(h.at,h.normal,unsigned(count),EPP_SPARK_LOW,EPP_SPARK_SLOW,EPP_SPARK_FAST,EPP_SPARK_LIFE_LOW,EPP_SPARK_LIFE_HIGH,EPP_SPARK_DRAG,
                   EPP_HIT_SPARK_SIZE*hz,P_SPARK,palette_id,heat,r);
    };
    sparks(EPP_HIT_SPARKS,GP_FX_PALETTE_GLOW_BLUE,1.f,seed);
    sparks(EPP_HIT_SPARKS_HOT,PALETTE_EPP,.8f,seed+900u);
    // What glows on a surface needs one: nothing in a gap, or in the air.
    if(!found || away>double(EPP_NEAR_SURFACE*hz)*double(EPP_NEAR_SURFACE*hz))return;
    // One burn a place, which a further hit heats and keeps alive.
    Particle* burn=nullptr;
    for(auto& q:particles_) {
        if(q.kind!=P_HOTSPOT || q.soft!=SOFT_BURN || now_-q.born>=q.life)continue;
        const double d[3]={q.origin[0]-surface[0],q.origin[1]-surface[1],q.origin[2]-surface[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(EPP_BURN_REACH)*EPP_BURN_REACH){burn=&q;break;}
    }
    if(burn)burn->heat=std::min(1.f,burn->heat+EPP_BURN_STEP);
    else if((burn=particle_new())) {
        std::memcpy(burn->origin,surface,sizeof burn->origin);std::memcpy(burn->normal,h.normal,sizeof burn->normal);
        burn->kind=P_HOTSPOT;burn->soft=SOFT_BURN;burn->palette=std::uint8_t(PALETTE_EPP);burn->heat=EPP_BURN_HEAT;burn->size=EPP_BURN_R*hz;
        burn->life=EPP_BURN_MS;burn->light=EPP_BURN_LIGHT_REACH*hz;burn->seed=seed;
        // Its uneven rim, once.
        float u[3],v[3];surface_axes(h.normal,u,v);
        const float turned=unit(seed+77u)*TAU;
        for(const auto& spot:epp_rim)if(Particle* q=particle_new()) {
            const float a=turned+spot.turn/360.f*TAU,out=spot.out*hz;
            for(int k=0;k<3;++k){q->origin[k]=surface[k]+(u[k]*std::cos(a)+v[k]*std::sin(a))*out;q->normal[k]=h.normal[k];}
            q->kind=P_HOTSPOT;q->soft=SOFT_RIM;q->palette=std::uint8_t(PALETTE_EPP);q->heat=spot.heat*EPP_RIM;q->size=spot.size*hz;
            q->life=spot.ms;q->born=now_;q->seed=seed;
        }
    }
    if(burn)burn->born=now_;
    if(event_new(EVENT_ENERGY,surface,EPP_BURN_REACH,EPP_AFTER_WINDOW))if(Particle* q=particle_new()) {
        std::memcpy(q->origin,surface,sizeof q->origin);std::memcpy(q->normal,h.normal,sizeof q->normal);
        q->kind=P_AFTERGLOW;q->soft=SOFT_LYING;q->palette=std::uint8_t(PALETTE_EPP);q->heat=EPP_AFTER;q->size=EPP_AFTER_R*hz;
        q->life=EPP_AFTER_MS;q->born=now_;q->seed=seed+1u;
    }
}

// A surface is looked for at each contact and again as a BBQ-BOMB slides on, so that nothing glows where its wall ends.
bool RemasterEffects::energy_surface_wanted(std::uint32_t seed,int surface_clock) const {
    if(surface_clock<0)return false;
    for(const auto& b:energy_balls_)if(b.seed==seed) {
        if(b.placed_clock!=surface_clock)return true;
        double moved=0;for(int k=0;k<3;++k)moved+=(b.world[k]-b.searched[k])*(b.world[k]-b.searched[k]);
        return b.bbq && moved>double(BBQ_CLING_STEP*BBQ_FLAME)*double(BBQ_CLING_STEP*BBQ_FLAME);
    }
    return false;
}
void RemasterEffects::energy_surface(std::uint32_t seed,int surface_clock,const double at[3],const float normal[3],bool found) {
    for(auto& b:energy_balls_)if(b.seed==seed) {
        b.placed_clock=surface_clock;std::memcpy(b.searched,b.world,sizeof b.searched);
        std::memcpy(b.surface,at,sizeof b.surface);std::memcpy(b.normal,normal,sizeof b.normal);normalise(b.normal);
        double away=0;for(int k=0;k<3;++k)away+=(at[k]-b.world[k])*(at[k]-b.world[k]);
        b.on_surface=found && away<=double(BBQ_NEAR_SURFACE*BBQ_FLAME)*double(BBQ_NEAR_SURFACE*BBQ_FLAME);
    }
}
// A ball's state: when it was first and last seen, and what it has shed since.
RemasterEffects::EnergyBall& RemasterEffects::energy_follow(const EnergyShot& s) {
    auto found=std::find_if(energy_balls_.begin(),energy_balls_.end(),[&](const EnergyBall& b){return b.seed==s.seed;});
    const bool fresh=found==energy_balls_.end();
    if(fresh) {
        EnergyBall b;b.seed=s.seed;b.bbq=s.bbq;b.born=now_;b.births=int(s.age/EPP_BIRTH_MS);b.embers=int(s.age/BBQ_EMBER_MS);b.pulse_clock=s.pulse_clock;
        energy_balls_.push_back(b);found=energy_balls_.end()-1;
        if(trace_)std::cerr<<"[effects] "<<(s.bbq?"BBQ-BOMB":"EPP")<<" ball at clock "<<long(now_)<<", age "<<long(s.age)<<", "<<long(distance_to(s.world))<<" units from the eye\n";
    }
    EnergyBall& b=*found;
    b.seen=now_;b.age=s.age;std::memcpy(b.world,s.world,sizeof b.world);std::memcpy(b.vel,s.velocity,sizeof b.vel);
    b.surface_clock=s.surface_clock;
    auto where=[&](double ago,double out[3]){for(int k=0;k<3;++k)out[k]=s.world[k]-double(s.velocity[k])*ago;};
    if(!s.bbq) {
        for(const int last=int(s.age/EPP_BIRTH_MS);b.births<last;) {
            const double born=double(++b.births)*EPP_BIRTH_MS;
            if(born<EPP_CRACKLE_FROM || particles_free()<EPP_CRACKLE_ROOM)continue;
            double from[3];where(s.age-born,from);
            const Crackle off{EPP_CRACKLE_SIZE,EPP_CRACKLE_SLOW,EPP_CRACKLE_FAST,EPP_CRACKLE_LOW,EPP_CRACKLE_HIGH,0};
            for(unsigned k=0;k<unsigned(EPP_CRACKLE);++k)
                crackle(from,s.velocity,s.age-born,off,k%2?PALETTE_EPP:unsigned(GP_FX_PALETTE_GLOW_BLUE),k%2?EPP_CRACKLE_HOT:EPP_CRACKLE_HEAT,
                        hash(s.seed+unsigned(b.births)*977u)+k*61u);
        }
        return b;
    }
    // The BBQ-BOMB: embers off it in flight, which rise as its puffs do.
    for(const int last=int(s.age/BBQ_EMBER_MS);b.embers<last;) {
        const double ago=s.age-double(++b.embers)*BBQ_EMBER_MS;
        if(s.surface_clock>=0)continue;
        Particle* q=particle_new();if(!q)break;
        const std::uint32_t r=hash(s.seed+unsigned(b.embers)*1523u);
        where(ago,q->origin);
        for(int k=0;k<3;++k)q->vel[k]=s.velocity[k]*BBQ_EMBER_CARRY+(k==1?BBQ_EMBER_UP:0.f)+BBQ_EMBER_ASIDE*(2.f*unit(r+unsigned(k))-1.f);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.78f+.22f*unit(r+4u);q->size=BBQ_EMBER*EPP_BALL;q->gravity=0;q->drag=1e6f;
        q->life=800.f+500.f*unit(r+5u);q->born=now_-ago;q->seed=r;q->soft=2;q->bomb=s.seed;
    }
    if(s.pulse_clock>=0 && s.pulse_clock!=b.pulse_clock) {
        b.pulse_clock=s.pulse_clock;
        // From the visible wall, where that stands in front of the ball.
        float before=0;if(b.on_surface)for(int k=0;k<3;++k)before+=float(b.surface[k]-s.world[k])*b.normal[k];
        double from[3];for(int k=0;k<3;++k)from[k]=s.world[k]+double(b.normal[k])*std::max(0.f,before);
        if(trace_)std::cerr<<"[effects] BBQ-BOMB damage pulse at clock "<<long(now_)<<"\n";
        flame_embers(from,b.normal,unsigned(BBQ_FLARE_EMBERS),std::max(0.,s.age-s.pulse_clock),s.seed,hash(s.seed+unsigned(s.pulse_clock)*31u));
    }
    return b;
}
bool RemasterEffects::energy_ball(const EnergyShot& s) {
    if(!enabled_)return false;
    const EnergyBall& b=energy_follow(s);
    const float h=EPP_BALL;
    const EppBall look=epp_ball(s.age,now_-b.born);
    const bool clings=s.surface_clock>=0;
    if(medium_) {
        // Medium: the light that travels with it; on a surface it stands a little off it.
        std::uint8_t gold[3],violet[3];colour_at(GP_FX_PALETTE_GLOW,EPP_GOLD,1.f,gold);colour_at(PALETTE_EPP,EPP_VIOLET,1.f,violet);
        float colour[3];double at[3];
        const bool stands=s.bbq && clings && b.placed_clock>=0;
        for(int k=0;k<3;++k) {
            colour[k]=s.bbq?BBQ_LIGHT_RGB[k]/255.f*BBQ_LIGHT:lerp(gold[k],violet[k],look.turn)/255.f*epp_ball_light(s.age);
            at[k]=s.world[k]+(stands?b.normal[k]*BBQ_LIGHT_REACH*ENERGY_LIGHT_LIFT:0.f);
        }
        if(colour[0]>0)light_rgb(at,s.bbq?BBQ_LIGHT_REACH:EPP_LIGHT_REACH,colour,s.velocity);
    }
    if(distance_to(s.world)<SHELL_CLEAR*EPP_BODY_R*h)return false;   // the eye inside the ball: the original sprite
    float turn[9];rotation(hash(s.seed),turn);
    const MeshState state(!dry_);
    ++stats_.effects;
    piece(s.world,GP_FX_ASSET_TRAIL_GLOW,0,0,EPP_BODY_R*h,GP_FX_PALETTE_GLOW,EPP_BODY,turn);
    if(look.bloom>0) {
        // The bloom at the gun: the flash's ball and burst, no rays and no star.
        const float r=look.bloom_radius*h,level=look.bloom*keep_near(s.world,r),progress=float(now_-b.born)/EPP_BLOOM_MS;
        for(unsigned i:{0u,2u})
            piece(s.world,GP_FX_ASSET_FLASH,i,progress,r*gp_fx_assets[0][GP_FX_ASSET_FLASH].layer[i].radius/SPRITE_HALF,GP_FX_PALETTE_GLOW,level,turn);
    }
    if(!s.bbq){epp_heart(s.world,look,1.f,s.seed);return true;}
    const float shimmer=flicker(now_,unit(s.seed)*TAU);
    const bool flare=s.pulse_clock>=0 && s.age-s.pulse_clock<BBQ_FLARE_MS;
    piece(s.world,GP_FX_ASSET_LAUNCH_PUFF,1,0,BBQ_HEART_R*h,GP_FX_PALETTE_FIRE,BBQ_HEART*(flare?BBQ_FLARE:1.f)*shimmer);   // the original's white core, at any distance
    if(!clings)piece(s.world,GP_FX_ASSET_TRAIL_GLOW,1,0,BBQ_HALO_R*h,GP_FX_PALETTE_GLOW,BBQ_HALO*shimmer*keep_near(s.world,EPP_BODY_R*h));
    return true;
}

// The EPP's shapes: its blue glows, its hit's haze and pulse, and what that throws.
bool RemasterEffects::epp_effect(const MeshEffect& e,int model,double age,float progress,int scale,std::uint32_t seed) {
    if(model!=4983 && model!=4977 && model!=4974 && model!=5053)return false;
    const double at[3]={e.origin.x,e.origin.y,e.origin.z};
    const float h=EPP_BALL*float(scale)/256.f,phase=unit(seed)*TAU;
    if(model==4983 && e.budgeted) {
        // A thrown glow sheds a spark every EPP_SHED_MS.
        auto [it,fresh]=shed_.try_emplace(e.fx_serial);
        if(fresh)it->second.births=int(age/EPP_SHED_MS);
        it->second.seen=now_;
        const float vel[3]={float(e.velocity[0])/256.f,float(e.velocity[1])/256.f,float(e.velocity[2])/256.f};
        for(const int last=int(age/EPP_SHED_MS);it->second.births<last;) {
            const double ago=age-double(++it->second.births)*EPP_SHED_MS;
            if(particles_free()<EPP_CRACKLE_ROOM)continue;
            double from[3];for(int k=0;k<3;++k)from[k]=at[k]-double(vel[k])*ago;
            crackle(from,vel,ago,{EPP_SHED_SIZE,EPP_SHED_SLOW,EPP_SHED_FAST,EPP_SHED_LIFE,EPP_SHED_LIFE,ENERGY_GRAVITY},GP_FX_PALETTE_GLOW_BLUE,
                    EPP_CRACKLE_HEAT,hash(seed+unsigned(it->second.births)*431u));
        }
    }
    if(scale<=0)return true;
    if(model==4977 || model==4974) {
        // The pale haze and the purple pulse: the round dome at the original's own size.
        const bool haze=model==4977;
        const MeshState state(!dry_);
        ++stats_.effects;
        piece(at,GP_FX_ASSET_IMPACT_HAZE,0,0,h,haze?int(GP_FX_PALETTE_HAZE_BLUE):int(PALETTE_EPP_PULSE),
              (haze?EPP_HAZE:EPP_PULSE)*EPP_DOME*(1.f-EPP_DOME_NEAR*weight_large(at,h))*dome_keep(at,e.normal,h));
        return true;
    }
    if(model==5053) {
        const float own=EPP_STAR_R*EPP_STAR_HALF*float(scale)/256.f;
        const float most=pixels_per_unit_>0?EPP_STAR_LARGEST*screen_height_*distance_to(at)/pixels_per_unit_:own;
        const MeshState state(!dry_);
        ++stats_.effects;
        piece(at,GP_FX_ASSET_MOTE,1,0,std::min(own,most),GP_FX_PALETTE_GLOW_BLUE,EPP_STAR*(1.f-EPP_STAR_CLOSE*weight_large(at,own)));
        return true;
    }
    if(distance_to(at)<SHELL_CLEAR*h)return false;   // the eye inside the glow: the original sprite
    float halo=EPP_THROWN_HALO,wide=EPP_THROWN_HALO_R*h;
    if(!e.budgeted) {
        // Near its ball the ball's skin serves for every glow's halo.
        double nearest=1e30;
        for(const auto& b:energy_balls_)if(!b.bbq && b.seen==now_) {
            const double d[3]={at[0]-b.world[0],at[1]-b.world[1],at[2]-b.world[2]};
            nearest=std::min(nearest,d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
        }
        halo=EPP_GLOW_HALO*std::clamp((float(std::sqrt(nearest))/EPP_BALL-EPP_HALO_CLEAR)/(EPP_HALO_WHOLE-EPP_HALO_CLEAR),0.f,1.f);
        wide=EPP_GLOW_HALO_R*h;
    }
    float turn[9];rotation(seed,turn);
    const MeshState state(!dry_);
    ++stats_.effects;
    piece(at,GP_FX_ASSET_MOTE,0,progress,h,GP_FX_PALETTE_GLOW_BLUE,EPP_GLOW,turn);
    piece(at,GP_FX_ASSET_MOTE,2,progress,wide,GP_FX_PALETTE_GLOW_BLUE,halo*flicker(now_,phase)*keep_near(at,wide));
    return true;
}

// The BBQ-BOMB's puffs and the flames it leaves on a surface are always the
// original's: this returns false for each and draws nothing, so the renderer
// draws it in its order with its own blending. What is added round them is
// noted here for aftermath(), where all of the frame's are known.
bool RemasterEffects::bbq_effect(const MeshEffect& e,int model,double age,float progress,int scale,std::uint32_t seed) {
    const bool puff=model>=3087 && model<=3106,flame=model>=3067 && model<=3086;
    if(!puff && !flame)return false;
    const double at[3]={e.origin.x,e.origin.y,e.origin.z};
    const float h=BBQ_FLAME_HALF*float(scale)/256.f;
    if(puff) {
        // The fire inside it. The sheet's own age: its first five pictures stand twice as long.
        const float step=progress*25.f,burning=1.f-progress/BBQ_KERNEL_LIFE;
        BbqPuff p;std::memcpy(p.at,at,sizeof p.at);p.radius=BBQ_KERNEL_R*h;
        p.picture=std::clamp((step<10.f?step*.5f:step-5.f)/20.f,0.f,1.f);p.level=BBQ_KERNEL*burning;
        if(burning>0)bbq_puffs_.push_back(p);
        return false;
    }
    BbqFlame f;std::memcpy(f.at,at,sizeof f.at);
    const Vec3& wall=e.surface_blast?e.blast_at:e.contact;
    const double foot[3]={wall.x,wall.y,wall.z};
    f.normal[0]=float(e.contact_normal.x);f.normal[1]=float(e.contact_normal.y);f.normal[2]=float(e.contact_normal.z);
    f.bomb=energy_seed(e.fx_shot);
    const bool facing=normalise(f.normal)>.5f;
    // Its embers start in front of the visible wall, which can stand before the flame's own place.
    float before=0;double away=0,stand[3];
    for(int k=0;k<3;++k){before+=float(foot[k]-at[k])*f.normal[k];away+=(foot[k]-at[k])*(foot[k]-at[k]);}
    for(int k=0;k<3;++k)stand[k]=at[k]+double(f.normal[k])*std::max(0.f,before);
    auto [seen,fresh]=seen_.try_emplace(e.fx_serial,now_);
    seen->second=now_;
    auto [thrown,first]=shed_.try_emplace(e.fx_serial);
    if(first)thrown->second.births=int(age/BBQ_FIRE_EMBER_MS);
    thrown->second.seen=now_;
    if(fresh && facing) {
        // As it lights: three embers and, on a wall, a drip. Under a living flame nothing glows; where it ends the bed may.
        flame_embers(stand,f.normal,unsigned(BBQ_FIRE_EMBERS),age,f.bomb,seed);
        if(!space_ && std::fabs(f.normal[1])<BBQ_WALL)if(Particle* q=particle_new()) {
            const std::uint32_t r=seed+500u;
            float side[3];sphere_point(r,side);
            for(int k=0;k<3;++k){q->vel[k]=f.normal[k]*(1.f+unit(r+2u))+side[k]*.8f;q->origin[k]=stand[k];}
            q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.9f;q->size=BBQ_FIRE_EMBER*BBQ_FLAME;q->gravity=ENERGY_GRAVITY;q->drag=2500.f;
            q->life=500.f+400.f*unit(r+3u);q->born=now_-age;q->seed=r;q->soft=2;q->bomb=f.bomb;
        }
        const bool lies=e.surface_found && away<=double(BBQ_NEAR_SURFACE*BBQ_FLAME)*double(BBQ_NEAR_SURFACE*BBQ_FLAME);
        if(lies && e.surface_blast)bed_spot(e,f.normal,age,f.bomb,seed);
    }
    // One more ember every so often while it burns; these are left out first when a bomb has thrown enough.
    for(const int last=int(age/BBQ_FIRE_EMBER_MS);thrown->second.births<last;) {
        const double ago=age-double(++thrown->second.births)*BBQ_FIRE_EMBER_MS;
        if(facing && bomb_pieces(f.bomb)<BBQ_PIECES)flame_embers(stand,f.normal,1,ago,f.bomb,hash(seed+unsigned(thrown->second.births)*257u));
    }
    const float play=float(std::fmod(double(progress)*std::max(1u,e.cycles),1.));
    f.level=play<BBQ_FLAME_WHOLE?1.f:lerp(1.f,BBQ_FLAME_LOW,(play-BBQ_FLAME_WHOLE)/(1.f-BBQ_FLAME_WHOLE));
    f.play=play;f.age=progress;f.seed=seed;
    bbq_flames_.push_back(f);
    return false;
}

// The hits, the last moments of a ball that is gone, what glows on a surface
// under a ball that clings, and the frame's flames, with aftermath()'s other pieces.
void RemasterEffects::draw_energy() {
    // Medium: once no flame burns, the bed's spots cast one dim light from their middle.
    if(medium_ && bbq_flames_.empty()) {
        unsigned spots=0;double at[3]{};float facing[3]{},colour[3];
        for(const auto& q:particles_)if(bed_glows(q)){++spots;for(int k=0;k<3;++k){at[k]+=q.origin[k];facing[k]+=q.normal[k];}}
        if(spots) {
            normalise(facing);
            for(int k=0;k<3;++k) {
                at[k]=at[k]/double(spots)+double(facing[k])*BBQ_BED_REACH*ENERGY_LIGHT_LIFT;
                colour[k]=BBQ_LIGHT_RGB[k]/255.f*BBQ_BED_LIGHT*std::min(1.f,float(spots)/BBQ_BED_SPOTS);
            }
            light_rgb(at,BBQ_BED_REACH,colour,nullptr);
        }
    }
    if(energy_balls_.empty() && energy_hits_.empty() && bbq_flames_.empty() && bbq_puffs_.empty())return;
    const MeshState state(!dry_);
    const float h=EPP_BALL,hz=EPP_HAZE_HALF,hf=BBQ_FLAME;
    for(const auto& p:bbq_puffs_)
        piece(p.at,GP_FX_ASSET_LAUNCH_PUFF,1,p.picture,p.radius,GP_FX_PALETTE_FIRE,p.level*keep_near(p.at,p.radius));
    for(const auto& b:energy_balls_) {
        if(b.seen<now_) {
            // The engine has stopped drawing it: its heart and skin go out where it was last.
            if(!b.bbq){auto look=epp_ball(b.age,1e9);look.throb=0;epp_heart(b.world,look,1.f-float(now_-b.seen)/EPP_END_MS,b.seed);}
            continue;
        }
        if(!b.bbq || b.placed_clock<0 || !b.on_surface)continue;
        double at[3];float off=0;
        for(int k=0;k<3;++k)off+=float(b.world[k]-b.surface[k])*b.normal[k];
        for(int k=0;k<3;++k)at[k]=b.world[k]-double(b.normal[k])*off;
        const float rel[3]={float(at[0]-eye_[0]),float(at[1]-eye_[1]),float(at[2]-eye_[2])};
        if(-(b.normal[0]*rel[0]+b.normal[1]*rel[1]+b.normal[2]*rel[2])<=0)continue;
        const float radius=BBQ_CLING_R*h,lift=16.f+distance_to(at)*.0005f;
        const float centre[3]={rel[0]+b.normal[0]*lift,rel[1]+b.normal[1]*lift,rel[2]+b.normal[2]*lift};
        std::uint8_t hot[3];
        colour_at(GP_FX_PALETTE_FIRE,BBQ_CLING_HEAT,BBQ_CLING_GAIN*(1.f-BBQ_CLING_CLOSE*weight_large(at,radius))*
                  dome_keep(at,{b.normal[0],b.normal[1],b.normal[2]},radius),hot);
        if(!dry_)disc(centre,b.normal,radius,hot,24,.25f);
    }
    for(const auto& q:energy_hits_) {
        const float age=float(now_-q.born);
        if(age<0)continue;
        const float n[3]={q.normal[0],q.normal[1],q.normal[2]};
        auto lift=[&](float reach,double out[3]){for(int k=0;k<3;++k)out[k]=q.surface[k]+double(n[k])*reach*ENERGY_LIGHT_LIFT;};
        const float turning=unit(q.serial*31u);
        float turn[9];roll(turning*TAU,turn);
        double at[3];
        if(q.kind==EnergyContact::splash) {
            if(age<BBQ_SPLASH_MS) {
                const auto& asset=gp_fx_assets[0][GP_FX_ASSET_FIRECLOUD];
                const float r=BBQ_SPLASH_R*h,level=BBQ_SPLASH*(1.f-age/BBQ_SPLASH_MS)*(1.f-BBQ_SPLASH_CLOSE*weight_large(q.at,r));
                float spin[9];rotation(hash(q.serial),spin);
                for(unsigned i:{2u,5u})piece(q.at,GP_FX_ASSET_FIRECLOUD,i,age/BBQ_SPLASH_MS,r*asset.layer[i].radius/asset.layer[0].radius,GP_FX_PALETTE_FIRE,level,spin);
            }
            if(medium_ && age<BBQ_SPLASH_LIGHT_MS) {
                float colour[3];for(int k=0;k<3;++k)colour[k]=BBQ_LIGHT_RGB[k]/255.f*BBQ_SPLASH_LIGHT*(1.f-age/BBQ_SPLASH_LIGHT_MS);
                lift(BBQ_SPLASH_REACH,at);light_rgb(at,BBQ_SPLASH_REACH,colour,nullptr);
            }
            continue;
        }
        const bool craft=q.kind==EnergyContact::craft;
        if(age<EPP_POP_MS) {
            // The pop: shared among those that stand together.
            unsigned among=0;
            for(const auto& o:energy_hits_) {
                if(o.kind==EnergyContact::splash || now_-o.born<0 || now_-o.born>=EPP_POP_MS)continue;
                const double d[3]={o.at[0]-q.at[0],o.at[1]-q.at[1],o.at[2]-q.at[2]};
                if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(EPP_POP_SHARE*hz)*double(EPP_POP_SHARE*hz))++among;
            }
            const float r=craft?EPP_CRAFT_POP_R*h:EPP_POP_R*hz,progress=age/EPP_POP_MS;
            const float level=EPP_POP*(1.f-progress)*keep_near(q.at,r)/std::sqrt(float(std::max(1u,among)));
            for(unsigned i:{0u,2u})
                piece(q.at,GP_FX_ASSET_FLASH,i,progress,r*gp_fx_assets[0][GP_FX_ASSET_FLASH].layer[i].radius/SPRITE_HALF,int(PALETTE_EPP),level,turn);
        }
        if(!medium_)continue;
        std::uint8_t violet[3];colour_at(PALETTE_EPP,EPP_VIOLET,1.f,violet);
        float colour[3];
        if(craft) {
            if(age>=EPP_CRAFT_LIGHT_MS)continue;
            for(int k=0;k<3;++k)colour[k]=violet[k]/255.f*EPP_CRAFT_LIGHT*(1.f-age/EPP_CRAFT_LIGHT_MS);
            light_rgb(q.at,EPP_CRAFT_REACH,colour,nullptr);
        } else if(age<EPP_HAZE_MS) {
            std::uint8_t pale[3];colour_at(GP_FX_PALETTE_HAZE_BLUE,1.f,1.f,pale);
            const float to=std::min(1.f,age/EPP_HAZE_MS/EPP_HIT_TURN),level=epp_hit_light(age,weight_large(q.at,hz));
            for(int k=0;k<3;++k)colour[k]=lerp(pale[k],violet[k],to)/255.f*level;
            lift(EPP_HIT_REACH*hz,at);light_rgb(at,EPP_HIT_REACH*hz,colour,nullptr);
        }
    }
    double mean[3]{};float facing[3]{};
    for(const auto& f:bbq_flames_) {
        unsigned among=0;
        for(const auto& o:bbq_flames_) {
            const double d[3]={o.at[0]-f.at[0],o.at[1]-f.at[1],o.at[2]-f.at[2]};
            if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(hf)*hf)++among;
        }
        // Those that stand together share one's light, at any distance; a damage pulse of its own bomb flares it.
        const bool flare=std::any_of(energy_balls_.begin(),energy_balls_.end(),[&](const EnergyBall& b){
            return b.seed==f.bomb && b.seen==now_ && b.pulse_clock>=0 && b.age-b.pulse_clock<BBQ_FLARE_MS;});
        const float wide=BBQ_AURA_R*hf,level=BBQ_AURA*f.level*(flare?BBQ_FLARE_AURA:1.f)*(1.f-BBQ_AURA_CLOSE*weight_large(f.at,wide))/float(std::max(1u,among));
        ++stats_.effects;
        piece(f.at,GP_FX_ASSET_TRAIL_GLOW,1,0,wide,GP_FX_PALETTE_HAZE,level*flicker(now_,unit(f.seed)*TAU));
        for(int k=0;k<3;++k){mean[k]+=f.at[k]/double(bbq_flames_.size());facing[k]+=f.normal[k];}
    }
    if(medium_ && !bbq_flames_.empty()) {
        // One light for the whole burning column.
        normalise(facing);
        float colour[3];double at[3];
        for(int k=0;k<3;++k) {
            colour[k]=BBQ_LIGHT_RGB[k]/255.f*BBQ_COLUMN*std::min(1.f,float(bbq_flames_.size())/BBQ_COLUMN_FLAMES);
            at[k]=mean[k]+double(facing[k])*BBQ_COLUMN_REACH*ENERGY_LIGHT_LIFT;
        }
        light_rgb(at,BBQ_COLUMN_REACH,colour,nullptr);
    }
}

// ---------------------------------------------------------------- falls --
bool RemasterEffects::bomb_fall(int model,int scale,std::uint32_t seed,double age_ms,const double world[3],const float velocity[3]) {
    if(!enabled_ || scale<=0)return false;
    unsigned spec;int to;
    if(model==4981 && scale==128){spec=0;to=GP_FX_PALETTE_GLOW;}
    else if(model==4983 && scale==128){spec=0;to=GP_FX_PALETTE_GLOW_BLUE;}
    else if(model==4983 && scale==212){spec=1;to=GP_FX_PALETTE_GLOW_BLUE;}
    else return false;
    const auto& s=FALLS[spec];
    const float half=SPRITE_HALF*SIZE_GLOW*float(scale)/256.f;
    follow(seed,spec,to,half*BOMB_THREAD,world,velocity,model,scale);
    // It beats, faster the longer it falls (bomb_beat): on the beat the glow
    // is at the original's level and the halo at 1.3; large on the screen it
    // is the original's glow, with nearly all of the halo and no throb.
    const float t=float(age_ms),beats=s.beat*t*(1.f+t/4800.f),throb=beats-std::floor(beats);
    const float beat=std::pow(1.f-throb,2.5f);
    if(medium_) {
        // Medium: its light comes up over 250 ms from the release and beats with it.
        const auto& l=FALL_LIGHTS[spec];
        const float since=1.f-throb,flicker=.6f+.4f*since*since;
        light_at(world,l.reach,unsigned(to),l.heat,l.level*std::min(1.f,t/250.f)*flicker,velocity);
    }
    // Seen from inside its glow (released right under the eye) the mesh's
    // shell would cross the view as a flat hard edge: the original is drawn.
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const float distance=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
    const float radius=gp_fx_assets[0][GP_FX_ASSET_MOTE].radius*SIZE_GLOW*float(scale)/256.f;
    if(distance<SHELL_CLEAR*radius)return false;
    const float near_by=crowd_weight(pixels_per_unit_*half/std::max(1.f,distance),screen_height_);
    float levels[LAYER_SLOTS];for(auto& l:levels)l=1.f;
    levels[0]=(BOMB_GLOW_LOW+(1.f-BOMB_GLOW_LOW)*beat)*(1.f-BOMB_GLOW_CLOSE*near_by);
    levels[2]=(BOMB_HALO_LOW+(BOMB_HALO_HIGH-BOMB_HALO_LOW)*beat)*(1.f-s.close*near_by);
    glPushMatrix();
    const double size=double(scale)/256.*SIZE_GLOW;
    glScaled(size,size,size);
    const bool ok=draw_asset(GP_FX_ASSET_MOTE,0.f,1u<<1,GP_FX_PALETTE_GLOW_VIOLET,to,levels);
    glPopMatrix();
    // The throb: on each beat a second halo leaves it, grows and fades.
    const float throb_level=BOMB_THROB_LEVEL*(1.f-throb)*(1.f-throb)*(1.f-near_by);
    if(ok && throb_level>.01f) {
        float lit[LAYER_SLOTS]{};lit[2]=throb_level;
        const double wide=size*(1.+(BOMB_THROB_REACH-1.)*throb);
        glPushMatrix();glScaled(wide,wide,wide);
        draw_asset(GP_FX_ASSET_MOTE,0.f,1u<<0|1u<<1,GP_FX_PALETTE_GLOW_VIOLET,to,lit);
        glPopMatrix();
    }
    return ok;
}
// Follow something falling or flying: a point of its thread every
// FALL_STEP_MS (a missile's also every FALL_STEP_UNITS of path), and a spark
// shed now and then, thrown out of its path (spawn_shed).
void RemasterEffects::follow(std::uint32_t seed,unsigned spec,int palette,float size,const double world[3],const float velocity[3],int model,int scale) {
    const auto& s=FALLS[spec];
    auto found=std::find_if(falls_.begin(),falls_.end(),[&](const Fall& f){return f.seed==seed;});
    if(found==falls_.end()) {
        Fall f;f.seed=seed;f.spec=std::uint8_t(spec);f.palette=std::uint8_t(palette);f.size=size;f.spark=f.born=now_;
        falls_.push_back(f);found=falls_.end()-1;
        if(trace_)std::cerr<<"[effects] "<<(spec==SPEC_MISSILE?"FLIGHT":spec?"FALL BMB-1000":"FALL BMB-500")<<" for SHP "<<model
                           <<" at scale "<<scale<<" at clock "<<long(now_)<<"\n";
    }
    Fall& f=*found;
    if(now_<f.seen)return;
    f.seen=now_;std::memcpy(f.tip,world,sizeof f.tip);f.palette=std::uint8_t(palette);f.size=size;
    double gone=0;
    if(!f.points.empty())for(int k=0;k<3;++k){const double d=world[k]-f.points.back()[k];gone+=d*d;}
    if(f.points.empty() || now_-f.points.back()[3]>=FALL_STEP_MS || (spec==SPEC_MISSILE && gone>=double(FALL_STEP_UNITS)*FALL_STEP_UNITS))
        f.points.push_back({world[0],world[1],world[2],now_});
    while(!f.points.empty() && now_-f.points.front()[3]>=s.thread_ms)f.points.erase(f.points.begin());
    float dir[3]={velocity[0],velocity[1],velocity[2]};
    const float speed=normalise(dir);
    if(!(speed>1e-3f))return;
    const bool missile=spec==SPEC_MISSILE;
    const float gap=missile?std::clamp(9000.f/speed,45.f,130.f):s.spark_ms;
    if(now_-f.spark<gap+40.f*unit(seed+std::uint32_t(f.spark)))return;
    f.spark=now_;
    Particle* q=particle_new();
    if(!q)return;
    const std::uint32_t r=seed+std::uint32_t(now_)*2654435761u;
    float side[3];sphere_point(r,side);
    const float carry=std::min(speed*.25f,12.f),thrown=size*(.0012f+.0016f*unit(r+2))*(missile?1.f:FALL_THROWN);
    for(int k=0;k<3;++k){q->vel[k]=dir[k]*carry+side[k]*thrown;q->origin[k]=world[k]-dir[k]*size*.5f;}
    q->kind=P_SPARK;q->palette=std::uint8_t(palette);q->heat=.88f;q->size=std::max(size*FALL_SPARK,50.f);
    q->gravity=size*5e-6f;q->drag=420.f;q->life=380.+420.*unit(r+3);q->born=now_;q->seed=r;q->soft=missile?0:2;
}
// A missile in flight: its thread and shed sparks (the first game's flight()
// without the back-blast and, at Low, without the travelling light).
void RemasterEffects::missile_path(int model,int scale,std::uint32_t seed,const double world[3],const float velocity[3],bool engine_light) {
    if(!enabled_ || scale<=0)return;
    int to;
    switch(model) {
    case 4981:to=GP_FX_PALETTE_GLOW;break;
    case 4982:to=GP_FX_PALETTE_GLOW_GREEN;break;
    case 4983:to=GP_FX_PALETTE_GLOW_BLUE;break;
    case 4984:to=GP_FX_PALETTE_GLOW_PINK;break;
    case 4987:to=GP_FX_PALETTE_GLOW_AMBER;break;
    default:return;
    }
    // A missile from the rail (the red-gold and blue glows) burns from scale 16.
    if((model==4981 || model==4983) && scale<16)return;
    follow(seed,SPEC_MISSILE,to,SPRITE_HALF*SIZE_GLOW*float(scale)/256.f,world,velocity,model,scale);
    // Medium: the light that travels with it (the first game's flight()),
    // coming up over LIGHT_RISE_MS from when its flame is first seen. Where
    // the sequel's own engine light already lights the city around it for
    // the whole flight it adds none.
    if(medium_ && !engine_light) {
        const auto f=std::find_if(falls_.begin(),falls_.end(),[&](const Fall& x){return x.seed==seed;});
        const float rise=f==falls_.end()?1.f:std::min(1.f,float(now_-f->born)/LIGHT_RISE_MS);
        const float flicker=.9f+.1f*std::sin(float(std::fmod(now_,4096.))*.043f+unit(seed)*TAU);
        light_at(world,LIGHT_REACH+LIGHT_REACH_SCALE*float(scale),unsigned(to),.72f,LIGHT_LEVEL*(scale<64?.6f:1.f)*rise*flicker,velocity);
    }
}
// A fall's or a missile's thread (trail_length()): each point joined to the one before it,
// from its glow's palette at the fall's heat cooling to nothing, widening as
// it goes, and fading as it comes close to the eye.
void RemasterEffects::draw_threads(float ppu,float height) {
    auto near_keep=[&](const float rel[3],float half_width) {
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        if(!(d>1.f) || !(height>0))return 0.f;
        return 1.f-smooth01((ppu*half_width/d/height-.05f)/.13f);
    };
    for(const auto& f:falls_) {
        const auto& s=FALLS[f.spec];
        const bool tinted=f.spec==SPEC_TINT;
        const float life=tinted?f.life:s.thread_ms;
        auto at=[&](std::size_t i,float rel[3],float& age) {
            const bool tip=i==f.points.size();
            const double* p=tip?f.tip:f.points[i].data();
            for(int k=0;k<3;++k)rel[k]=float(p[k]-eye_[k]);
            age=std::clamp(float((now_-(tip?f.seen:f.points[i][3]))/life),0.f,1.f);
        };
        const float gain=tinted?TINT_THREAD_GAIN:TRAIL_GAIN;
        // A missile's thread is never narrower than TRAIL_MIN_SIZE; only what
        // falls from the craft starts right under the eye and fades there.
        const bool missile=f.spec==SPEC_MISSILE;
        const float size=missile || tinted?std::max(f.size,TRAIL_MIN_SIZE):f.size;
        // From `a`, the newer end, to `b`. narrow: what the thread's end leaves of the width and the light there.
        auto join=[&](const float a[3],float age_a,float narrow_a,const float b[3],float age_b,float narrow_b) {
            float wa=size*(.24f+.36f*age_a),wb=size*(.24f+.36f*age_b);
            const float ka=missile?1.f:near_keep(a,wa),kb=missile?1.f:near_keep(b,wb);
            if(!(ka>0) && !(kb>0))return;
            wa*=narrow_a;wb*=narrow_b;
            std::uint8_t ca[3],cb[3];
            colour_at(f.palette,s.heat*std::pow(1.f-age_a,1.3f),gain,ca);dim(ca,ka*narrow_a);
            colour_at(f.palette,s.heat*std::pow(1.f-age_b,1.3f),gain,cb);dim(cb,kb*narrow_b);
            const float along[3]={b[0]-a[0],b[1]-a[1],b[2]-a[2]};
            float side[3];cross3(along,a,side);
            if(normalise(side)<1e-6f)return;
            const std::uint8_t black[3]{};
            for(int half=-1;half<=1;half+=2) {
                const float quad[4][3]={{a[0]+side[0]*wa*half,a[1]+side[1]*wa*half,a[2]+side[2]*wa*half},{a[0],a[1],a[2]},
                                        {b[0],b[1],b[2]},{b[0]+side[0]*wb*half,b[1]+side[1]*wb*half,b[2]+side[2]*wb*half}};
                const std::uint8_t rgb[4][3]={{black[0],black[1],black[2]},{ca[0],ca[1],ca[2]},{cb[0],cb[1],cb[2]},{black[0],black[1],black[2]}};
                polygon(quad,rgb,4,.25f);
            }
        };
        float a[3],b[3],age_a,age_b,length=0,gone=0;
        if(!tinted) {
            for(std::size_t i=0;i<f.points.size();++i){at(i+1,a,age_a);at(i,b,age_b);join(a,age_a,1.f,b,age_b,1.f);}
            continue;
        }
        // A tinted missile's comes to a point and fades over the oldest TINT_THREAD_END of its length: its end is not cut across.
        auto apart=[&]{return std::sqrt((a[0]-b[0])*(a[0]-b[0])+(a[1]-b[1])*(a[1]-b[1])+(a[2]-b[2])*(a[2]-b[2]));};
        for(std::size_t i=0;i<f.points.size();++i){at(i+1,a,age_a);at(i,b,age_b);length+=apart();}
        const float point=TINT_THREAD_END*length;
        for(std::size_t i=0;i<f.points.size();++i) {
            at(i+1,a,age_a);at(i,b,age_b);
            const float next=gone+apart(),na=thread_narrow(next,length),nb=thread_narrow(gone,length);
            if(gone<point && next>point) {   // whole from here
                const float t=(point-gone)/(next-gone),m[3]={lerp(b[0],a[0],t),lerp(b[1],a[1],t),lerp(b[2],a[2],t)},age=lerp(age_b,age_a,t);
                join(a,age_a,1.f,m,age,1.f);join(m,age,1.f,b,age_b,nb);
            } else join(a,age_a,na,b,age_b,nb);
            gone=next;
        }
    }
}
float RemasterEffects::thread_narrow(float from_end,float length) {return length>0?std::clamp(from_end/(TINT_THREAD_END*length),0.f,1.f):1.f;}

// ---------------------------------------------------- Corsair Starburst --
// The Corsair's Starburst (missile 19) fires up to eight missiles whose blue glow the original tints by their lock.
// Each is a flame as missile_flame()'s in that colour, with a thread and sparks (docs/WEAPON-EFFECTS.md#tints). Before
// its engine burns it is a ball and a halo, whole however many there are. Those that burn and fly together share the soft light, not the colour.
void RemasterEffects::tinted_note(const double world[3],bool burning) {if(enabled_ && burning)tinted_.push_back({world[0],world[1],world[2]});}
unsigned RemasterEffects::tint_palette(int lock) {return PALETTE_TINT+unsigned(std::clamp(lock,1,8)-1);}
RemasterEffects::TintLevels RemasterEffects::tint_levels(bool burning,unsigned n,float half_pixels,float plume_pixels,float height) {
    n=burning?std::max(1u,n):1u;
    const float close=crowd_weight(half_pixels,height),each=1.f/float(n);
    TintLevels l;
    l.ball=std::max(TINT_BALL_LEAST,std::pow(float(n),-TINT_BALL_POWER))*(1.f-TINT_CLOSE_BALL*close);
    l.halo=(burning?TINT_HALO:TINT_WAIT_HALO)*each*(1.f-TINT_CLOSE_HALO*close);
    if(!burning)return l;
    l.corona=TINT_CORONA*each*(1.f-close);l.corona_glare=n<TINT_DARK_CORONA;
    l.plume=TINT_JET*near_keep(plume_pixels,height);l.nozzle=TINT_JET;
    l.thread_ms=n>TINT_DARK_CORONA?TINT_THREAD_CROWD_MS:TINT_THREAD_MS;
    l.spark_gap=std::max(1.f,float(n)/3.f);
    return l;
}
bool RemasterEffects::tinted_flame(const TintShot& s,const float turn[9],bool engine_light) {
    if(!enabled_ || s.scale<=0)return false;
    unsigned n=0;
    for(const auto& o:tinted_) {
        const double d[3]={o[0]-s.world[0],o[1]-s.world[1],o[2]-s.world[2]};
        n+=d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<=TINT_CROWD*TINT_CROWD;
    }
    n=std::clamp(n,1u,8u);
    const float mesh=SIZE_GLOW*float(s.scale)/256.f,jet=SIZE_GLOW*float(TINT_JET_SCALE)/256.f,half=SPRITE_HALF*mesh;
    const float distance=distance_to(s.world),ppu=pixels_per_unit_/distance;
    const auto l=tint_levels(s.burning,n,half*ppu,TINT_PLUME_HALF*jet*ppu,screen_height_);
    const unsigned colour=tint_palette(s.lock);
    if(trace_ && seen_.try_emplace(s.seed^0x71c70000u,now_).second)
        std::cerr<<"[effects] TINT "<<s.lock<<" at scale "<<s.scale<<" at clock "<<long(now_)<<", "<<long(distance)<<" units from the eye, among "<<n<<"\n";
    if(trace_)seen_[s.seed^0x71c70000u]=now_;
    if(s.burning)tinted_path(s,l,colour,engine_light);
    if(distance<TINT_CLEAR*half)return false;   // from inside its glow: the original, the thread stays
    const float t=float(std::fmod(now_,8192.)),phase=unit(s.seed)*TAU;
    const float progress=float(std::fmod((std::fmod(now_,4096.)+double(TINT_LOOP_MS)*s.lock)/260.,1.));
    const float flicker=1.f+.11f*std::sin(t*.031f+phase)+.08f*std::sin(t*.071f+2.f*phase)+.05f*std::sin(t*.113f);
    const gp_fx_layer* layers=gp_fx_assets[0][GP_FX_ASSET_MISSILE_FLAME].layer;
    auto draw=[&](unsigned i,float size,unsigned palette,float level){piece(s.world,GP_FX_ASSET_MISSILE_FLAME,i,progress,layers[i].radius*size,int(palette),level,turn);};
    const MeshState state(!dry_);
    draw(0,mesh,colour,l.ball);draw(3,mesh,colour,l.halo*flicker);
    if(!s.burning)return true;
    draw(1,jet,colour,l.plume*flicker);draw(2,jet,GP_FX_PALETTE_FIRE,l.nozzle*flicker);
    if(!l.corona_glare)glare_scale_=0.f;
    draw(4,mesh,colour,l.corona*flicker);
    glare_scale_=1.f;
    return true;
}
// Its thread, as follow()'s, its sparks, and its place for the salvo's light.
void RemasterEffects::tinted_path(const TintShot& s,const TintLevels& l,unsigned colour,bool engine_light) {
    auto found=std::find_if(falls_.begin(),falls_.end(),[&](const Fall& f){return f.seed==s.seed;});
    if(found==falls_.end()) {
        Fall f;f.seed=s.seed;f.spec=SPEC_TINT;f.palette=std::uint8_t(colour);f.size=TINT_THREAD;f.life=l.thread_ms;f.spark=f.born=f.seen=now_;
        falls_.push_back(f);found=falls_.end()-1;
    }
    Fall& f=*found;
    if(now_<f.seen)return;
    const float change=TINT_THREAD_EASE*float(now_-f.seen);
    f.life+=std::clamp(l.thread_ms-f.life,-change,change);
    f.seen=now_;std::memcpy(f.tip,s.world,sizeof f.tip);
    double gone=0;
    if(!f.points.empty())for(int k=0;k<3;++k){const double d=s.world[k]-f.points.back()[k];gone+=d*d;}
    if(f.points.empty() || now_-f.points.back()[3]>=FALL_STEP_MS || gone>=double(FALL_STEP_UNITS)*FALL_STEP_UNITS)
        f.points.push_back({s.world[0],s.world[1],s.world[2],now_});
    while(!f.points.empty() && now_-f.points.front()[3]>=f.life)f.points.erase(f.points.begin());
    if(medium_ && !engine_light)tint_shots_.push_back({{s.world[0],s.world[1],s.world[2]},{s.velocity[0],s.velocity[1],s.velocity[2]},colour,
        std::min(1.f,float(now_-f.born)/LIGHT_RISE_MS)*(.9f+.1f*std::sin(float(std::fmod(now_,4096.))*.043f+unit(s.seed)*TAU))});
    float dir[3]={s.velocity[0],s.velocity[1],s.velocity[2]};
    const float speed=normalise(dir);
    if(!(speed>1e-3f))return;
    const float gap=std::clamp(9000.f/speed,45.f,130.f)*l.spark_gap;
    if(now_-f.spark<gap+40.f*unit(s.seed+std::uint32_t(f.spark)))return;
    f.spark=now_;
    Particle* q=particle_new();
    if(!q)return;
    const std::uint32_t r=s.seed+std::uint32_t(now_)*2654435761u;
    float side[3];sphere_point(r,side);
    const float size=TINT_SPARK_SIZE,carry=std::min(speed*.25f,12.f),thrown=size*(.0012f+.0016f*unit(r+2));
    for(int k=0;k<3;++k){q->vel[k]=dir[k]*carry+side[k]*thrown;q->origin[k]=s.world[k]-dir[k]*size*.5f;}
    q->kind=P_SPARK;q->palette=std::uint8_t(colour);q->heat=TINT_SPARK_HEAT;q->size=std::max(size*FALL_SPARK,50.f);
    q->gravity=size*5e-6f;q->drag=420.f;q->life=380.+420.*unit(r+3);q->born=now_;q->seed=r;
}
// Medium: missiles within TINT_LIGHT_NEAR of each other cast one light, at their middle and in their mean colour;
// a salvo casts TINT_LIGHTS at most (the nearest groups are put together).
void RemasterEffects::tinted_lights() {
    if(tint_shots_.empty())return;
    struct Group {double at[3]{};float vel[3]{},rgb[3]{},rise=0;std::vector<unsigned> who;};
    std::vector<Group> groups;
    auto apart=[](const double a[3],const double b[3]){const double d[3]={a[0]-b[0],a[1]-b[1],a[2]-b[2]};return d[0]*d[0]+d[1]*d[1]+d[2]*d[2];};
    auto middle=[&](Group& g) {
        const float n=float(g.who.size());g.rise=0;for(int k=0;k<3;++k){g.at[k]=0;g.vel[k]=g.rgb[k]=0;}
        for(unsigned i:g.who) {
            const auto& s=tint_shots_[i];std::uint8_t c[3];tint_colour(int(s.palette-PALETTE_TINT)+1,TINT_MIDDLE,c);
            const float most=std::max(1.f,float(std::max({c[0],c[1],c[2]})));
            for(int k=0;k<3;++k){g.at[k]+=s.world[k]/n;g.vel[k]+=s.vel[k]/n;g.rgb[k]+=float(c[k])/most/n;}
            g.rise+=s.rise/n;
        }
    };
    for(unsigned i=0;i<tint_shots_.size();++i) {
        auto g=std::find_if(groups.begin(),groups.end(),[&](const Group& o){return std::all_of(o.who.begin(),o.who.end(),[&](unsigned j){
            return apart(tint_shots_[i].world,tint_shots_[j].world)<=TINT_LIGHT_NEAR*TINT_LIGHT_NEAR;});});
        if(g==groups.end()){groups.push_back({});g=groups.end()-1;}
        g->who.push_back(i);
    }
    for(auto& g:groups)middle(g);
    while(groups.size()>TINT_LIGHTS) {
        std::size_t a=0,b=1;double best=1e300;
        for(std::size_t i=0;i<groups.size();++i)for(std::size_t j=i+1;j<groups.size();++j)
            if(const double d=apart(groups[i].at,groups[j].at);d<best){best=d;a=i;b=j;}
        groups[a].who.insert(groups[a].who.end(),groups[b].who.begin(),groups[b].who.end());middle(groups[a]);
        groups.erase(groups.begin()+std::ptrdiff_t(b));
    }
    for(const auto& g:groups) {
        const float level=LIGHT_LEVEL*std::min(std::sqrt(float(g.who.size())),TINT_LIGHT_MOST)*g.rise;
        const float rgb[3]={g.rgb[0]*level,g.rgb[1]*level,g.rgb[2]*level};
        if(level>.02f)light_rgb(g.at,TINT_LIGHT_REACH,rgb,g.vel);
    }
    tint_shots_.clear();
}

// ------------------------------------------------------------- beacons --
// Police craft and vehicles carry a red and a blue lamp that swell and die in turn, twice a second (craft_glow()'s
// kind 8). The lamps stay the original sprites. At medium they cast one pool of light a craft
// (docs/WEAPON-EFFECTS.md#beacons) from a little above their middle, in the colour of both, so that it swings between red and blue.
void RemasterEffects::beacon_note(std::uint32_t craft,int slot,int model,int scale,int peak,double clock,float lag,const double eye[3],const float up[3]) {
    if(!enabled_ || !medium_ || peak<=0 || (model!=4981 && model!=4983))return;
    for(const auto& l:lamps_)if(l.craft==craft && l.slot==slot)return;
    auto& s=lamp_scales_[craft*4u+std::uint32_t(slot)];
    if(clock!=s.clock) {
        // Smooth between fields: the last field's scale, when it is the one before this.
        s.before=s.clock>=0 && clock>s.clock && clock-s.clock<45.?s.now:scale;
        s.now=scale;s.clock=clock;
    }
    Lamp l{};l.craft=craft;l.slot=slot;l.red=model==4981;l.peak=float(peak);
    l.part=lerp(float(s.now),float(s.before),std::clamp(lag,0.f,1.f))/float(peak);
    std::memcpy(l.eye,eye,sizeof l.eye);std::memcpy(l.up,up,sizeof l.up);normalise(l.up);
    lamps_.push_back(l);
}
void RemasterEffects::beacon_colour(bool red,float part,float out[3]) {
    part=part<LAMP_DARK?0.f:std::min(part,1.f);
    for(int k=0;k<3;++k)out[k]=LAMP_LEVEL*part*(red?LAMP_RED[k]:LAMP_BLUE[k])/255.f;
}
float RemasterEffects::beacon_far(float distance) {return std::clamp((LAMP_GONE-distance)/(LAMP_GONE-LAMP_FAR),0.f,1.f);}
void RemasterEffects::beacon_lights() {
    struct Craft {std::uint32_t craft;double eye[3]{};float up[3]{},peak=0;unsigned lamps=0;};
    std::vector<Craft> list;
    for(const auto& l:lamps_) {
        auto c=std::find_if(list.begin(),list.end(),[&](const Craft& o){return o.craft==l.craft;});
        if(c==list.end()){Craft n;n.craft=l.craft;std::memcpy(n.up,l.up,sizeof n.up);list.push_back(n);c=list.end()-1;}
        for(int k=0;k<3;++k)c->eye[k]+=l.eye[k];
        c->peak=std::max(c->peak,l.peak);++c->lamps;
    }
    struct Cast {float distance;Light light;};
    std::vector<Cast> cast;
    for(auto& c:list) {
        const float s=LAMP_HALF*c.peak/256.f;
        double world[3],e[3];
        for(int k=0;k<3;++k)e[k]=c.eye[k]/c.lamps+double(c.up[k]*s*LAMP_LIFT);
        for(int k=0;k<3;++k)world[k]=eye_[k]+view_[k*4]*e[0]+view_[k*4+1]*e[1]+view_[k*4+2]*e[2];
        // It is cast in the next frame: moved on with the craft.
        auto& was=lamp_craft_[c.craft];
        if(const double passed=now_-was.clock;was.clock>=0 && passed>0) {
            for(int k=0;k<3;++k)was.vel[k]=passed<=LIGHT_STALE_MS?float((world[k]-was.world[k])/passed):0.f;
            if(was.vel[0]*was.vel[0]+was.vel[1]*was.vel[1]+was.vel[2]*was.vel[2]>200.f*200.f)was.vel[0]=was.vel[1]=was.vel[2]=0;
        }
        std::memcpy(was.world,world,sizeof was.world);was.clock=now_;
        const float distance=distance_to(world),keep=close_part(keep_near(world,2.f*s))*beacon_far(distance);
        if(trace_ && seen_.try_emplace(0xb0000000u+c.craft,now_).second) {
            const float up[3]={float(view_[0]*c.up[0]+view_[1]*c.up[1]+view_[2]*c.up[2]),float(view_[4]*c.up[0]+view_[5]*c.up[1]+view_[6]*c.up[2]),
                               float(view_[8]*c.up[0]+view_[9]*c.up[1]+view_[10]*c.up[2])};
            std::cerr<<"[effects] BEACON of craft "<<c.craft<<" at clock "<<long(now_)<<": "<<c.lamps<<" lamps, half-width "<<s<<", reach "<<s*LAMP_REACH
                     <<", up "<<up[0]<<' '<<up[1]<<' '<<up[2]<<", "<<long(distance)<<" units from the eye\n";
        }
        seen_[0xb0000000u+c.craft]=now_;
        Light l{};l.lamp=true;l.radius=s*LAMP_REACH;
        for(const auto& o:lamps_)if(o.craft==c.craft) {
            float rgb[3];beacon_colour(o.red,o.part,rgb);
            for(int k=0;k<3;++k)l.rgb[k]+=rgb[k]*keep;
        }
        std::memcpy(l.world,world,sizeof l.world);std::memcpy(l.vel,was.vel,sizeof l.vel);
        if(l.rgb[0]+l.rgb[1]+l.rgb[2]>.02f)cast.push_back({distance,l});
    }
    lamps_.clear();
    std::stable_sort(cast.begin(),cast.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});
    for(unsigned k=0;k<cast.size() && k<LAMPS && lights_.size()<LIGHTS;++k)lights_.push_back(cast[k].light);
}
std::vector<RemasterEffects::LightNow> RemasterEffects::light_list() const {
    std::vector<LightNow> out;
    for(const auto& l:lights_)out.push_back({{l.world[0],l.world[1],l.world[2]},l.radius,{l.rgb[0],l.rgb[1],l.rgb[2]},l.lamp});
    return out;
}

// ------------------------------------------------------------ exhausts --
// The spinning star behind a HKR, Helix, Harbinger or Mortar missile (SHP 4905 and 4906) is a picture of our own of the
// same size and turn (exhaust_star()). It gets a wake (docs/WEAPON-EFFECTS.md#exhausts): a thread that draws the missile's path
// and lingers, sparks thrown aside and, at medium, a light. Its sizes are the table's, not the sprite's.
const RemasterEffects::Exhaust* RemasterEffects::exhaust_spec(int type) {
    for(const auto& s:EXHAUSTS)if(s.type==type)return &s;
    return nullptr;
}
void RemasterEffects::exhaust(int type,std::uint32_t launch,std::uint32_t key,int scale,const double world[3],const float velocity[3]) {
    const auto* spec=exhaust_spec(type);
    if(!enabled_ || !spec || scale<=0)return;
    // Its own wake: the nearest of its number to where it should be by now.
    Wake* w=nullptr;double best=0;
    for(auto& o:wakes_) {
        if(o.here || o.type!=type || o.launch!=launch || o.key!=key)continue;
        const double passed=now_-o.seen;double d2=0,room=6000.;
        for(int k=0;k<3;++k){const double d=world[k]-o.tip[k]-double(velocity[k])*passed;d2+=d*d;room+=std::fabs(double(velocity[k]))*passed;}
        if(d2<room*room && (!w || d2<best)){w=&o;best=d2;}
    }
    if(!w) {
        wakes_.emplace_back();w=&wakes_.back();
        w->type=type;w->launch=launch;w->key=key;w->born=w->spark=now_;w->seed=hash(launch*2654435761u+key*97u+std::uint32_t(wakes_.size()));
        if(trace_)std::cerr<<"[effects] EXHAUST of missile "<<type<<", number "<<int(key)<<", launched at "<<launch<<", at clock "<<long(now_)<<", "<<long(distance_to(world))<<" units from the eye\n";
    }
    w->here=true;w->seen=now_;w->half=jets::EXHAUST_HALF*float(scale)/256.f;
    std::memcpy(w->tip,world,sizeof w->tip);std::memcpy(w->vel,velocity,sizeof w->vel);
    const double life=double(spec->life);
    w->points.erase(std::remove_if(w->points.begin(),w->points.end(),[&](const auto& p){return now_-p[3]>=life;}),w->points.end());
    if(now_-w->born>=EXH_START && (w->points.empty() || now_-w->points.back()[3]>=EXH_STEP))w->points.push_back({world[0],world[1],world[2],now_});
    if(now_-w->spark<spec->spark_ms)return;
    w->spark=now_;
    if(particles_free()<=EPP_CRACKLE_ROOM)return;   // the drizzle goes first
    Particle* q=particle_new();if(!q)return;
    const std::uint32_t r=w->seed+std::uint32_t(now_)*2654435761u;
    float ahead[3]={velocity[0],velocity[1],velocity[2]},side[3];sphere_point(r,side);
    if(normalise(ahead)>1e-3f) {
        const float along=side[0]*ahead[0]+side[1]*ahead[1]+side[2]*ahead[2];
        for(int k=0;k<3;++k)side[k]-=ahead[k]*along;
        normalise(side);
    }
    for(int k=0;k<3;++k){q->origin[k]=world[k];q->vel[k]=velocity[k]*EXH_SPARK_CARRY+side[k]*EXH_SPARK_ASIDE;}
    q->kind=P_SPARK;q->palette=std::uint8_t(spec->rose?PALETTE_EXHAUST_ROSE:PALETTE_EXHAUST_WHITE);q->heat=EXH_SPARK_HEAT;q->size=EXH_SPARK*spec->wake;
    q->gravity=ENERGY_GRAVITY;q->drag=EXH_SPARK_DRAG;q->life=lerp(400.f,800.f,unit(r+3u));q->born=now_;q->seed=r;q->soft=2;
}
void RemasterEffects::draw_exhausts(float ppu,float height) {
    if(wakes_.empty())return;
    struct Glow {const Exhaust* spec;double at[3];float vel[3],level;};
    std::vector<Glow> glows;
    struct Salvo {std::uint32_t launch;double at[3]{};float vel[3]{},level=0;unsigned n=0;};
    std::vector<Salvo> helix;
    if(medium_) {
        for(const auto& w:wakes_) {
            if(!w.here)continue;
            const auto& s=*exhaust_spec(w.type);
            const float clear=keep_near(w.tip,w.half);
            const float level=s.level*EXH_LIGHT*std::min(1.f,float(now_-w.born)/EXH_LIGHT_RISE)*close_part(clear);
            if(w.type==EXH_HELIX) {
                auto g=std::find_if(helix.begin(),helix.end(),[&](const Salvo& o){return o.launch==w.launch;});
                if(g==helix.end()){Salvo n;n.launch=w.launch;helix.push_back(n);g=helix.end()-1;}
                for(int k=0;k<3;++k){g->at[k]+=w.tip[k];g->vel[k]+=w.vel[k];}
                g->level=std::max(g->level,level);++g->n;continue;
            }
            // Missiles that fly together make one light (light_rgb()'s rule), never above EXH_LIGHT_MOST.
            bool merged=false;
            for(auto& o:glows) {
                const double d[3]={o.at[0]-w.tip[0],o.at[1]-w.tip[1],o.at[2]-w.tip[2]};
                if(o.spec!=&s || d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>double(s.reach)*s.reach*.09)continue;
                o.level=std::min(EXH_LIGHT_MOST,std::max(o.level,level)+.3f*std::min(o.level,level));merged=true;break;
            }
            if(!merged)glows.push_back({&s,{w.tip[0],w.tip[1],w.tip[2]},{w.vel[0],w.vel[1],w.vel[2]},std::min(level,EXH_LIGHT_MOST)});
        }
    }
    for(const auto& g:helix) {
        Glow o{exhaust_spec(EXH_HELIX),{},{},g.level};
        for(int k=0;k<3;++k){o.at[k]=g.at[k]/g.n;o.vel[k]=g.vel[k]/float(g.n);}
        glows.push_back(o);
    }
    for(const auto& g:glows) {
        const float* rgb=g.spec->rose?EXH_ROSE:EXH_WHITE;
        const float colour[3]={rgb[0]/255.f*g.level,rgb[1]/255.f*g.level,rgb[2]/255.f*g.level};
        if(g.level>.02f)light_rgb(g.at,g.spec->reach,colour,g.vel);
    }
    // The threads: each point joined to the one before it, widening and cooling, thin however close they are. Seen along
    // its path a thread would fold over itself and end square: there it fades (exhaust_fade()), and over the last half-width
    // before each of its ends it falls to nothing.
    struct Knot {double at[3];float along[3];double time;float part;};
    std::vector<Knot> path,knots;
    for(const auto& w:wakes_) {
        if(w.points.empty())continue;
        const auto& s=*exhaust_spec(w.type);
        const unsigned colours=s.rose?PALETTE_EXHAUST_ROSE:PALETTE_EXHAUST_WHITE;
        const float life=s.life,size=s.wake;
        const float far_=exhaust_far(ppu>0?ppu*w.half/std::max(1.f,distance_to(w.tip))/height:1.f);
        const float heat=EXH_HEAT*(w.type==EXH_MORTAR?MORTAR_HEAT:1.f)*(EXH_FAR_THREAD+(1.f-EXH_FAR_THREAD)*far_);
        path.clear();
        for(const auto& p:w.points)path.push_back({{p[0],p[1],p[2]},{},p[3],1.f});
        path.push_back({{w.tip[0],w.tip[1],w.tip[2]},{},w.seen,1.f});
        {double same=0;for(int k=0;k<3;++k)same+=std::fabs(path[path.size()-2].at[k]-w.tip[k]);if(same<1.)path.pop_back();}   // a point set in this very field
        if(path.size()<2)continue;
        // The thread's direction at each point: from the point before it to the one after it.
        std::vector<double> run(path.size(),0.);
        for(std::size_t i=0;i<path.size();++i) {
            const auto& p=path[i?i-1:0];const auto& q=path[std::min(i+1,path.size()-1)];
            for(int k=0;k<3;++k)path[i].along[k]=float(q.at[k]-p.at[k]);
            normalise(path[i].along);
            if(i){double d2=0;for(int k=0;k<3;++k)d2+=(path[i].at[k]-path[i-1].at[k])*(path[i].at[k]-path[i-1].at[k]);run[i]=run[i-1]+std::sqrt(d2);}
        }
        const double length=run.back();
        const auto half_at=[&](const Knot& p,float& distance) {
            const float age=std::clamp(float(now_-p.time)/life,0.f,1.f),half=size*EXH_THREAD*(EXH_NARROW+(EXH_WIDE-EXH_NARROW)*age);
            distance=std::max(1.f,distance_to(p.at));
            return half;
        };
        const auto drawn_half=[&](const Knot& p) {
            float d;const float half=half_at(p,d);
            return ppu>0?std::min(half,.5f*EXH_SCREEN*height*d/ppu):half;
        };
        const double old_end=drawn_half(path.front()),new_end=drawn_half(path.back());
        // The two places where the ends' fall begins, between the points.
        const auto part_at=[&](double at){return float(std::clamp(std::min(at/std::max(1.,old_end),(length-at)/std::max(1.,new_end)),0.,1.));};
        double cuts[2]={std::min(old_end,length*.5),std::max(length-new_end,length*.5)};
        knots.clear();
        for(std::size_t i=0;i<path.size();++i) {
            if(i)for(const double cut:cuts)if(cut>run[i-1]+1. && cut<run[i]-1.) {
                const double t=(cut-run[i-1])/(run[i]-run[i-1]);const auto& p=path[i-1];const auto& q=path[i];Knot n{};
                for(int k=0;k<3;++k){n.at[k]=p.at[k]+(q.at[k]-p.at[k])*t;n.along[k]=lerp(p.along[k],q.along[k],float(t));}
                normalise(n.along);n.time=p.time+(q.time-p.time)*t;n.part=part_at(cut);knots.push_back(n);
            }
            auto n=path[i];n.part=part_at(run[i]);knots.push_back(n);
        }
        struct End {float at[3],width;std::uint8_t rgb[3];};
        float most=0;
        const auto end=[&](const Knot& p) {
            End e{};float d;const float half=half_at(p,d);
            for(int k=0;k<3;++k)e.at[k]=float(p.at[k]-eye_[k]);
            e.width=ppu>0?std::min(half,.5f*EXH_SCREEN*height*d/ppu):half;
            float across[3];cross3(p.along,e.at,across);
            const float sine=std::sqrt(across[0]*across[0]+across[1]*across[1]+across[2]*across[2])/d,level=p.part*exhaust_fade(sine);
            const float age=std::clamp(float(now_-p.time)/life,0.f,1.f);most=std::max(most,heat*level);
            colour_at(colours,heat*std::pow(1.f-age,1.3f),TRAIL_GAIN,e.rgb);
            dim(e.rgb,level*(ppu>0?near_keep(ppu*half/d,height):1.f));
            return e;
        };
        std::vector<End> ends;for(const auto& k:knots)ends.push_back(end(k));
        if(dry_) {
            drawn_.push_back({-1,unsigned(w.points.size()),int(colours),size*EXH_NARROW*EXH_THREAD,most,{w.tip[0],w.tip[1],w.tip[2]}});
            continue;
        }
        for(std::size_t i=0;i+1<ends.size();++i) {
            const End &a=ends[i+1],&b=ends[i];
            const float along[3]={b.at[0]-a.at[0],b.at[1]-a.at[1],b.at[2]-a.at[2]};
            float side[3];cross3(along,a.at,side);
            if(normalise(side)<1e-6f)continue;
            for(int half=-1;half<=1;half+=2) {
                float quad[4][3];std::uint8_t rgb[4][3]{};
                for(int k=0;k<3;++k) {
                    quad[0][k]=a.at[k]+side[k]*a.width*half;quad[1][k]=a.at[k];quad[2][k]=b.at[k];quad[3][k]=b.at[k]+side[k]*b.width*half;
                    rgb[1][k]=a.rgb[k];rgb[2][k]=b.rgb[k];
                }
                polygon(quad,rgb,4,.25f);
            }
        }
    }
}
float RemasterEffects::exhaust_fade(float sine) {return std::clamp((sine-EXH_END_ON)/(EXH_SIDE_ON-EXH_END_ON),0.f,1.f);}
float RemasterEffects::exhaust_far(float part) {return std::clamp(part/EXH_FAR,0.f,1.f);}

// ----------------------------------------------------- ring and pings --
// The ring of missile 12, a Sonic's or a BBQ-ROCKET's third (docs/WEAPON-EFFECTS.md#ring), is drawn by hit_part(). Each of its
// points is moved along its line to the eye: the picture on the screen is the same, and less of it is behind the wall.
double RemasterEffects::ring_pull(double radius,double distance) {
    if(!(distance>1.) || !(radius>0))return 1.;
    return 1.-std::min(radius,double(RING_PULL)*distance)/distance;
}
double RemasterEffects::ring(const MeshEffect& e,int model) {
    if(!enabled_ || model!=RING_SHAPE || e.missile!=RING_MISSILE || e.weapon_fx!=WeaponFx::explosive)return 1.;
    const int duration=std::max(1,e.duration);
    const double age=std::clamp(now_-double(e.start)-double(e.delay),0.,double(duration));
    const float radius=RING_HALF*float(e.scale(unsigned(age)))/256.f;
    const double at[3]={e.origin.x,e.origin.y,e.origin.z};
    const float distance=distance_to(at);
    const bool first=std::none_of(rings_.begin(),rings_.end(),[&](const auto& r){return r[0]==at[0] && r[1]==at[1] && r[2]==at[2];});
    if(first) {
        rings_.push_back({at[0],at[1],at[2]});
        if(trace_ && seen_.try_emplace(e.fx_serial,now_).second)std::cerr<<"[effects] RING at clock "<<long(now_)<<", "<<long(distance)<<" units from the eye, normal "
            <<e.contact_normal.x<<' '<<e.contact_normal.y<<' '<<e.contact_normal.z<<"\n";
        seen_[e.fx_serial]=now_;
        if(medium_) {
            // Its light stands off the hit towards the eye, but never past the half way.
            const float left=std::max(0.f,1.f-float(age/1.04)/RING_LIGHT_MS),level=RING_LIGHT*left*left*close_part(keep_near(at,RING_CLOSE*radius));
            const double part=std::min(.5,double(RING_LIFT*radius/distance));
            double lit[3];for(int k=0;k<3;++k)lit[k]=at[k]+(eye_[k]-at[k])*part;
            const float colour[3]={RING_RGB[0]/255.f*level,RING_RGB[1]/255.f*level,RING_RGB[2]/255.f*level};
            if(level>.02f)light_rgb(lit,std::clamp(radius,RING_REACH[0],RING_REACH[1]),colour,nullptr);
        }
    }
    return ring_pull(radius,distance);
}
// The Sonic's two small hits: cold rays in place of the original's (SHP 5092; cold_rays(), hit_part()), and in place of
// its glow (4978), which the remastered effects make an orange puff, a glow of its size and life and a ping in the ring's
// cyan (docs/WEAPON-EFFECTS.md#pings). The BBQ-ROCKET fires the same missiles: its hits carry no hit_type, and their glow is
// a knot of fire (hit_part()).
bool RemasterEffects::cold_rays(const MeshEffect& e,int model) const {
    return enabled_ && model==RAYS_SHAPE && e.hit_type==PING_MISSILE && e.weapon_fx==WeaponFx::explosive;
}
bool RemasterEffects::ping(const MeshEffect& e,int model,double age,int scale) {
    if(model!=4978)return false;
    if(scale<=0)return true;
    const double at[3]={e.origin.x,e.origin.y,e.origin.z},born=double(e.start)+double(e.delay);
    float normal[3]={float(e.contact_normal.x),float(e.contact_normal.y),float(e.contact_normal.z)};
    if(!(normalise(normal)>.5f))normal[0]=normal[1]=normal[2]=0;
    const float glow=PING_HALF*float(scale)/256.f;
    if(e.start_scale!=PING_SCALE || age>=PING_WAVE_MS) {
        Ping p;std::memcpy(p.at,at,sizeof p.at);std::memcpy(p.normal,normal,sizeof p.normal);p.age=age;p.glow=glow;pings_.push_back(p);
        return true;
    }
    auto known=std::find_if(pings_seen_.begin(),pings_seen_.end(),[&](const PingSeen& p){return p.serial==e.fx_serial;});
    if(known==pings_seen_.end()) {
        PingSeen p;p.serial=e.fx_serial;p.born=born;std::memcpy(p.at,at,sizeof p.at);pings_seen_.push_back(p);
        if(trace_)std::cerr<<"[effects] PING at clock "<<long(now_)<<", "<<long(distance_to(at))<<" units from the eye, normal "<<normal[0]<<' '<<normal[1]<<' '<<normal[2]<<"\n";
    }
    Ping p;std::memcpy(p.at,at,sizeof p.at);std::memcpy(p.normal,normal,sizeof p.normal);p.age=age;p.glow=glow;p.wave=true;
    for(const auto& o:pings_seen_) {
        if(o.serial==e.fx_serial || o.born>born || (o.born==born && o.serial>e.fx_serial) || born-o.born>PING_WINDOW)continue;
        const double d[3]={o.at[0]-at[0],o.at[1]-at[1],o.at[2]-at[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<=double(PING_R)*PING_R)p.share=PING_SHARE;
    }
    pings_.push_back(p);
    return true;
}
void RemasterEffects::draw_pings() {
    if(pings_.empty())return;
    const MeshState state(!dry_);
    for(const auto& p:pings_) {
        const bool surface=p.normal[0]!=0 || p.normal[1]!=0 || p.normal[2]!=0;
        // The glow is the original's in size and strength, so no close rule takes anything of it.
        bloom_scale_=0;piece(p.at,GP_FX_ASSET_MOTE,0,0,p.glow,int(PALETTE_COLD),COLD_GLOW);bloom_scale_=1;
        if(!p.wave)continue;
        const float level=p.share,t=float(p.age);
        auto ripple=[&](float radius,float progress,float light) {
            // The shock ring's soft band flat on the surface; seen from near its plane it is flattened and dimmed as a ring is.
            const float distance=distance_to(p.at);double eye[3];float u[3],v[3];
            if(!cooling::plane_axes(p.normal,u,v))return;
            for(int k=0;k<3;++k)eye[k]=eye_[k]-p.at[k];
            const float facing=std::fabs(float(p.normal[0]*eye[0]+p.normal[1]*eye[1]+p.normal[2]*eye[2]))/distance/SHOCK_GRAZE;
            float flat=1;
            if(facing<1.f){flat=SHOCK_EDGE_DEPTH+(1.f-SHOCK_EDGE_DEPTH)*facing;light*=SHOCK_EDGE_LEVEL+(1.f-SHOCK_EDGE_LEVEL)*facing;}
            const float* axes[3]={u,v,p.normal};float turn[9];double at[3];const float lift=16.f+distance*.0005f;
            for(int j=0;j<3;++j)for(int k=0;k<3;++k)turn[j*3+k]=float(view_[k]*axes[j][0]+view_[4+k]*axes[j][1]+view_[8+k]*axes[j][2])*(j==2?flat:1.f);
            for(int k=0;k<3;++k)at[k]=p.at[k]+p.normal[k]*lift;
            piece(at,GP_FX_ASSET_SHOCK,0,progress,radius,int(PALETTE_SONIC),light,turn);
        };
        const float most=pixels_per_unit_>0?PING_POP_SCREEN*screen_height_*distance_to(p.at)/pixels_per_unit_:PING_R;
        if(t<PING_POP_MS)piece(p.at,GP_FX_ASSET_FLASH,0,t/PING_POP_MS,std::min(PING_POP_R*PING_R,most),int(PALETTE_SONIC),PING_POP*(1.f-t/PING_POP_MS)*level);
        if(t<PING_WAVE_MS) {
            const float part=t/PING_WAVE_MS;
            if(surface)ripple(PING_R*lerp(PING_WAVE_FROM,PING_WAVE_TO,1.f-(1.f-part)*(1.f-part)),part,PING_WAVE*level);
            else {
                const float radius=PING_R*lerp(PING_THROB_FROM,PING_THROB_TO,part);
                piece(p.at,GP_FX_ASSET_MOTE,2,0,radius,int(PALETTE_SONIC),PING_THROB*PING_WAVE*(1.f-part)*level);
            }
        }
        if(medium_ && t<PING_LIGHT_MS) {
            const float reach=PING_LIGHT_REACH*PING_R,light=(1.f-t/PING_LIGHT_MS)*level;
            double at[3];for(int k=0;k<3;++k)at[k]=p.at[k]+double(p.normal[k]*ENERGY_LIGHT_LIFT*reach);
            const float colour[3]={PING_RGB[0]/255.f*light,PING_RGB[1]/255.f*light,PING_RGB[2]/255.f*light};
            if(light>.02f)light_rgb(at,reach,colour,nullptr);
        }
    }
}

// --------------------------------------------------- destruction crown --
// The original gives a destroyed craft two counter-turning sheets of rays (SHP 5092) and a shrinking glow (SHP 4978).
// With DESTRUCTION_CROWN a crown round the fireball (docs/WEAPON-EFFECTS.md#crown) takes the place of all three, and
// they are not drawn; without it they are. The rays of the first game's flash as smooth wedges, turned by the engine's
// angles and as strong as the engine shades its sheets, and a round glow of the original's size,
// together never adding more than CROWN_CAP to a channel of a pixel. The two wheels and the glow are therefore
// summed on one grid about the centre, whose points are capped before they are drawn.
bool RemasterEffects::crown(const MeshEffect& e) {
    if(!DESTRUCTION_CROWN || !enabled_ || !e.crown)return false;
    auto c=std::find_if(crowns_.begin(),crowns_.end(),[&](const Crown& o){return o.group==e.crown_group;});
    if(c==crowns_.end()) {
        Crown n;n.group=e.crown_group;n.at[0]=e.origin.x;n.at[1]=e.origin.y;n.at[2]=e.origin.z;
        crowns_.push_back(n);c=crowns_.end()-1;
        if(trace_ && seen_.try_emplace(0xc0000000u^e.crown_group,now_).second)
            std::cerr<<"[effects] CROWN at clock "<<long(now_)<<", "<<long(distance_to(n.at))<<" units from the eye\n";
        seen_[0xc0000000u^e.crown_group]=now_;
    }
    const int duration=std::max(1,e.duration);
    const double age=std::clamp(now_-double(e.start)-double(e.delay),0.,double(duration));
    const float size=float(std::max(0,e.scale(unsigned(age))))/256.f;
    if(e.crown==2)c->glow=PING_HALF*size;
    else {
        const int wheel=e.angular_velocity<0?0:1;
        c->turn[wheel]=float(e.rotation)*TAU/65536.f;c->tip[wheel]=CROWN_HALF*size;c->left[wheel]=float(e.shade(unsigned(age)))/float(std::max(1,e.shade(0)));
    }
    return true;
}
void RemasterEffects::draw_crowns() {
    crown_most_=0;
    if(crowns_.empty())return;
    // The flash's rays, as they lie in its first frame seen along its axis (its fifth part, layer 1: 18 rays of ten
    // vertices): angle, length as a part of the longest reach, and width. Near its middle each is as wide as the next in
    // units, so a short one is a broad wedge and a long one a narrow one; together they are CROWN_WIDTH wide on average.
    constexpr unsigned RAYS=18,EDGES=RAYS*8,RINGS=14;
    struct Ray {float angle,length,half;};
    static const auto rays=[] {
        std::array<Ray,RAYS> out{};const auto& layer=gp_fx_assets[0][GP_FX_ASSET_FLASH].layer[1];float all=0;
        for(unsigned r=0;r<RAYS;++r) {
            float middle[3]{};const auto* tip=layer.positions+(r*10u+9u)*3u;
            for(unsigned i=0;i<4;++i)for(int k=0;k<3;++k)middle[k]+=float(layer.positions[(r*10u+5u+i)*3u+unsigned(k)])*.25f;
            float half=0;
            for(unsigned i=0;i<4;++i) {
                float d2=0;for(int k=0;k<3;++k){const float d=float(layer.positions[(r*10u+5u+i)*3u+unsigned(k)])-middle[k];d2+=d*d;}
                half=std::max(half,std::sqrt(d2));
            }
            out[r].angle=std::atan2(middle[1],middle[0]);out[r].length=std::hypot(float(tip[0]),float(tip[1]))*layer.scale/layer.radius;
            out[r].half=std::atan2(half,std::hypot(middle[0],middle[1]));all+=2.f*out[r].half;
        }
        for(auto& r:out)r.half*=CROWN_WIDTH*float(RAYS)/all;
        return out;
    }();
    static constexpr float ring[RINGS]={.02f,.05f,.1f,.16f,.22f,.29f,.36f,.44f,.52f,.6f,.7f,.8f,.91f,1.f};
    // Between two neighbouring edges of its rays' sides the light of both wheels is a straight line in the angle.
    std::array<float,EDGES> edge{};
    std::vector<std::array<float,3>> sum(EDGES*RINGS);
    std::vector<std::uint8_t> lit(EDGES*RINGS);
    for(std::size_t i=0;i<crowns_.size();++i) {
        const auto& c=crowns_[i];
        const float outer=std::max(c.tip[0],c.tip[1]),reach=std::max(outer,c.glow);
        if(!(reach>0))continue;
        // The glow: a round one, at its own shape's size and strength.
        const float glow=CROWN_GLOW*CROWN_GLOW_LEVEL;
        const auto& halo=gp_fx_assets[0][GP_FX_ASSET_MOTE].layer[0];
        auto glow_at=[&](float radius,float out[3]) {
            // The round glow (the mote's ball: the halo's own shape at full heat, which the halo's half heat cannot reach
            // in this palette) falls in a straight line from its centre to its rim (emit(), radial).
            const float fall=c.glow>0?std::max(0.f,1.f-radius/c.glow):0.f;
            const auto* colour=palette(GP_FX_PALETTE_HAZE)[unsigned(float(halo.heat[0])*fall+.5f)];
            for(int k=0;k<3;++k)out[k]=c.glow>0?std::ceil(float(colour[k])*halo.gain*glow):0.f;
        };
        if(c.glow>0) {
            const MeshState state(!dry_);
            bloom_scale_=0;piece(c.at,GP_FX_ASSET_MOTE,0,0,c.glow,GP_FX_PALETTE_HAZE,glow);bloom_scale_=1;
            float most[3];glow_at(0,most);crown_most_=std::max({crown_most_,most[0],most[1],most[2]});
        }
        if(!(outer>0))continue;
        std::fill(sum.begin(),sum.end(),std::array<float,3>{});std::fill(lit.begin(),lit.end(),std::uint8_t(0));
        const auto turned=[](float a){a=std::fmod(a,TAU);return a<0?a+TAU:a;};
        for(unsigned wheel=0,n=0;wheel<2;++wheel)for(const auto& r:rays)
            for(const float side:{-1.f,-(1.f-2.f*CROWN_SOFT),1.f-2.f*CROWN_SOFT,1.f})edge[n++]=turned(r.angle+c.turn[wheel]+side*r.half);
        std::sort(edge.begin(),edge.end());
        std::uint8_t hot[3];colour_at(PALETTE_CROWN,1.f,1.f,hot);
        for(int wheel=0;wheel<2;++wheel) {
            const float level=CROWN_RAYS*CROWN_RAY*c.left[wheel];
            if(!(c.tip[wheel]>0) || !(level>0))continue;
            if(dry_)drawn_.push_back({GP_FX_ASSET_FLASH,1,int(PALETTE_CROWN),c.tip[wheel],level,{c.at[0],c.at[1],c.at[2]}});
            for(const auto& r:rays)for(unsigned s=0;s<EDGES;++s) {
                float aside=std::fabs(edge[s]-turned(r.angle+c.turn[wheel]));aside=std::min(aside,TAU-aside)/r.half;
                if(aside>=1.f)continue;
                const float side=std::min(1.f,(1.f-aside)/(2.f*CROWN_SOFT));
                for(unsigned j=0;j<RINGS;++j) {
                    const float along=ring[j]*outer/(c.tip[wheel]*r.length);
                    if(along<CROWN_ROOT || along>=1.f)continue;
                    const float light=level*side*std::min(1.f,(1.f-along)/(1.f-CROWN_FADE));
                    for(int k=0;k<3;++k)sum[s*RINGS+j][k]+=float(hot[k])*light;
                    lit[s*RINGS+j]=1;
                }
            }
        }
        // The cap, under the glow as bright as it is at the ring inside.
        for(unsigned j=0;j<RINGS;++j) {
            float under[3];glow_at(j?ring[j-1]*outer:0.f,under);
            for(unsigned s=0;s<EDGES;++s)if(lit[s*RINGS+j])for(int k=0;k<3;++k) {
                auto& v=sum[s*RINGS+j][k];v=std::floor(std::min(v,std::max(0.f,CROWN_CAP-under[k]))+.5f);
                crown_most_=std::max(crown_most_,v+under[k]);
            }
        }
        if(dry_)continue;
        // Facing the viewer, upright on the screen, so that the engine's angle turns it as it turns the sheet.
        const float right[3]={float(view_[0]),float(view_[4]),float(view_[8])},up[3]={float(view_[1]),float(view_[5]),float(view_[9])};
        const float centre[3]={float(c.at[0]-eye_[0]),float(c.at[1]-eye_[1]),float(c.at[2]-eye_[2])};
        for(unsigned s=0;s<EDGES;++s) {
            const unsigned next=(s+1u)%EDGES;
            const float a=edge[s],b=edge[next],ca=std::cos(a),sa=std::sin(a),cb=std::cos(b),sb=std::sin(b);
            for(unsigned j=0;j+1<RINGS;++j) {
                const unsigned cell[4]={s*RINGS+j,s*RINGS+j+1u,next*RINGS+j+1u,next*RINGS+j};
                if(!(lit[cell[0]]|lit[cell[1]]|lit[cell[2]]|lit[cell[3]]))continue;
                float quad[4][3];std::uint8_t rgb[4][3];
                for(int v=0;v<4;++v) {
                    const float r=(v==0 || v==3?ring[j]:ring[j+1])*outer,x=(v<2?ca:cb)*r,y=(v<2?sa:sb)*r;
                    for(int k=0;k<3;++k){quad[v][k]=centre[k]+right[k]*x+up[k]*y;rgb[v][k]=std::uint8_t(std::min(255.f,sum[cell[v]][k]));}
                }
                polygon(quad,rgb,4,0.f);   // no bloom: it would add to the cap
            }
        }
    }
}

// ---------------------------------------------------------------- bolts --
void RemasterEffects::bolt(float x,float y,float tail_z,float head_z,float half_width,const BoltLook& look,std::uint32_t seed,
                           const float* velocity) {
    if(!enabled_ || !(head_z>tail_z))return;
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const double axis=std::sqrt(m[8]*m[8]+m[9]*m[9]+m[10]*m[10]);
    if(!(axis>0))return;
    Bolt b{};
    // Eye space back to world space relative to the eye (the frame's view).
    auto place=[&](double z,float out[3]) {
        const double p[3]={m[12]+m[0]*x+m[4]*y+m[8]*z,m[13]+m[1]*x+m[5]*y+m[9]*z,m[14]+m[2]*x+m[6]*y+m[10]*z};
        for(int k=0;k<3;++k)out[k]=float(view_[k*4]*p[0]+view_[k*4+1]*p[1]+view_[k*4+2]*p[2]);
    };
    place(tail_z,b.tail);place(head_z,b.head);
    b.width=float(half_width*axis);b.look=look;b.seed=seed;
    bolts_.push_back(b);
    if(medium_) {
        // Medium: a laser bolt carries the first game's laser light from the
        // shape's origin, flickering; a cannon round a tracer's, from its
        // head, as wide as 0.39 of its length. Each in the bolt's own colours.
        std::uint8_t rgb[3];float colour[3];double at[3];
        if(look.laser) {
            const float t=float(std::fmod(now_,8192.)),turn=unit(seed)*TAU;
            const float flicker=1.f+.1f*std::sin(t*.053f+turn)+.06f*std::sin(t*.127f+2.f*turn);
            bolt_colour(look,.72f,1.f,rgb);
            for(int k=0;k<3;++k)colour[k]=rgb[k]/255.f*LASER_LIGHT_LEVEL*flicker;
            float rel[3];place(0.,rel);
            for(int k=0;k<3;++k)at[k]=eye_[k]+rel[k];
            light_rgb(at,LASER_LIGHT_REACH,colour,velocity);
        } else {
            const float d[3]={b.head[0]-b.tail[0],b.head[1]-b.tail[1],b.head[2]-b.tail[2]};
            const float length=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
            bolt_colour(look,.62f,1.f,rgb);
            for(int k=0;k<3;++k){colour[k]=rgb[k]/255.f*TRACER_LIGHT;at[k]=eye_[k]+b.head[k];}
            light_rgb(at,TRACER_LIGHT_REACH*length,colour,velocity);
        }
    }
}
// The bolt's own colours as a ramp: black, its edge, its middle, its core and
// white-hot at the top, as the first game's tracer palettes run.
void RemasterEffects::bolt_colour(const BoltLook& look,float heat,float gain,std::uint8_t out[3]) const {
    constexpr float at[5]={0.f,.35f,.65f,.88f,1.f};
    const std::uint8_t white[3]={250,250,240},black[3]={0,0,0};
    const std::uint8_t* stop[5]={black,look.edge,look.mid,look.core,white};
    heat=std::clamp(heat,0.f,1.f);
    unsigned k=0;while(k<3 && heat>at[k+1])++k;
    const float f=(heat-at[k])/(at[k+1]-at[k]);
    for(int q=0;q<3;++q) {
        const float v=(stop[k][q]+(stop[k+1][q]-stop[k][q])*f)*gain;
        out[q]=std::uint8_t(v<0?0:v>255?255:v+.5f);
    }
}
void RemasterEffects::draw_bolts(float ppu,float height) {
    auto near_keep=[&](const float rel[3],float half_width) {
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        if(!(d>1.f) || !(height>0))return 0.f;
        return 1.f-smooth01((ppu*half_width/d/height-.05f)/.13f);
    };
    auto thin=[&](const float rel[3],float half_width) {
        if(!(ppu>0))return half_width;
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        return std::min(half_width,SPARK_THIN*height*d/ppu);
    };
    // A strip that faces the viewer along a line, from a to b: at each of its
    // points a heat, a gain and a half-width; its sides are black.
    struct Point {float at[3],heat,gain,width;};
    auto strip=[&](const Point* p,unsigned n,const BoltLook& look,float bloom) {
        for(unsigned i=0;i+1<n;++i) {
            float dir[3]={p[i+1].at[0]-p[i].at[0],p[i+1].at[1]-p[i].at[1],p[i+1].at[2]-p[i].at[2]};
            if(normalise(dir)<1e-6f)continue;
            float corner[2][3][3];std::uint8_t centre[2][3];
            for(unsigned e=0;e<2;++e) {
                const Point& q=p[i+e];
                float side[3];cross3(dir,q.at,side);
                if(normalise(side)<1e-6f)return;
                for(int k=0;k<3;++k){corner[e][0][k]=q.at[k]-side[k]*q.width;corner[e][1][k]=q.at[k];corner[e][2][k]=q.at[k]+side[k]*q.width;}
                bolt_colour(look,q.heat,q.gain,centre[e]);
            }
            const std::uint8_t black[3]{};
            for(unsigned s=0;s<2;++s) {
                const float at[4][3]={{corner[0][s][0],corner[0][s][1],corner[0][s][2]},{corner[0][s+1][0],corner[0][s+1][1],corner[0][s+1][2]},
                                      {corner[1][s+1][0],corner[1][s+1][1],corner[1][s+1][2]},{corner[1][s][0],corner[1][s][1],corner[1][s][2]}};
                std::uint8_t rgb[4][3];
                for(int k=0;k<3;++k){rgb[0][k]=s?centre[0][k]:black[k];rgb[1][k]=s?black[k]:centre[0][k];
                                     rgb[2][k]=s?black[k]:centre[1][k];rgb[3][k]=s?centre[1][k]:black[k];}
                polygon(at,rgb,4,bloom);
            }
        }
    };
    for(const auto& b:bolts_) {
        float dir[3]={b.head[0]-b.tail[0],b.head[1]-b.tail[1],b.head[2]-b.tail[2]};
        const float length=normalise(dir);
        if(!(length>0))continue;
        // The shimmer: a brighter band that runs from the head down the bolt.
        const float phase=1.f-float(std::fmod((now_+double(unit(b.seed))*BOLT_SHIMMER_MS)/BOLT_SHIMMER_MS,1.));
        const float halo=b.width*(b.look.laser?LASER_BOLT_HALO:BOLT_HALO);
        Point soft[BOLT_STEPS+2],line[BOLT_STEPS+1];
        for(unsigned i=0;i<=BOLT_STEPS;++i) {
            const float s=float(i)/float(BOLT_STEPS);
            float at[3];for(int k=0;k<3;++k)at[k]=b.tail[k]+dir[k]*length*s;
            const float band=(s-phase)/BOLT_SHIMMER_WIDTH,shimmer=1.f+BOLT_SHIMMER*std::exp(-band*band);
            const float rise=smooth01(s/BOLT_FADE),keep=near_keep(at,halo)*rise;
            std::memcpy(soft[i].at,at,sizeof at);std::memcpy(line[i].at,at,sizeof at);
            soft[i].heat=.28f+.17f*s;soft[i].gain=BOLT_HALO_GAIN*keep*shimmer;soft[i].width=halo;
            line[i].heat=.6f+.3f*s;line[i].gain=BOLT_LINE_GAIN*shimmer*near_keep(at,b.width)*rise;line[i].width=thin(at,b.width*BOLT_LINE);
        }
        // The halo ends in a soft cap past the head, not a cut across it.
        soft[BOLT_STEPS+1]=soft[BOLT_STEPS];soft[BOLT_STEPS+1].gain=0;
        for(int k=0;k<3;++k)soft[BOLT_STEPS+1].at[k]+=dir[k]*halo;
        strip(soft,BOLT_STEPS+2,b.look,.25f);
        // Medium: the hot line and head are the first game's tracer core, a
        // hot layer that feeds the glare.
        const float hot_bloom=medium_?GLARE_GAIN:1.f;
        strip(line,BOLT_STEPS+1,b.look,hot_bloom);
        if(medium_) {
            const float mid[3]={(b.head[0]+b.tail[0])*.5f,(b.head[1]+b.tail[1])*.5f,(b.head[2]+b.tail[2])*.5f};
            double eye[3];for(int k=0;k<3;++k)eye[k]=view_[k]*mid[0]+view_[4+k]*mid[1]+view_[8+k]*mid[2];
            note_glare(eye,length*.5+halo);
        }
        // The head: a white-hot glow facing the viewer.
        const float head=b.width*(b.look.laser?LASER_BOLT_HEAD:BOLT_HEAD);
        if(const float keep=near_keep(b.head,head);keep>0) {
            float toward[3]={-b.head[0],-b.head[1],-b.head[2]};
            if(normalise(toward)>1e-6f) {
                std::uint8_t hot[3];bolt_colour(b.look,BOLT_HEAD_HEAT,BOLT_HEAD_GAIN*keep,hot);
                disc(b.head,toward,head,hot,12,hot_bloom);
            }
        }
    }
}

// ------------------------------------------------- the player's muzzles --
// The puff of a launch: an enemy's, whose light is shared by those that stand together, and which keeps to the
// original's thin cloud where it is large on the screen (weapon_fx.c puff_weight()).
RemasterEffects::LaunchLevels RemasterEffects::launch_levels(unsigned n,float half_pixels,float height) {
    const float close=height>0?smooth01((half_pixels/height-LAUNCH_CLOSE_FROM)/LAUNCH_CLOSE_SPAN):0.f,share=1.f/float(std::max(1u,n));
    return {std::sqrt(share),LAUNCH_HEART*share*(1.f-LAUNCH_HEART_LOSES*close),share*(1.f-close),lerp(PUFF_CLOUD_SIZE,1.f,close)};
}
void RemasterEffects::launch_note(const double world[3]) {if(enabled_)launch_puffs_.push_back({world[0],world[1],world[2]});}
unsigned RemasterEffects::launches_near(const double world[3]) const {
    return std::max(1u,unsigned(std::count_if(launch_puffs_.begin(),launch_puffs_.end(),[&](const auto& p) {
        const double d[3]={p[0]-world[0],p[1]-world[1],p[2]-world[2]};
        return d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<=LAUNCH_NEAR*LAUNCH_NEAR;})));
}
// The first game's back-blast (weapon_fx.c spawn_backblast()): sparks thrown back in a cone as the engine lights.
void RemasterEffects::launch_shot(const LaunchShot& s) {
    if(!enabled_ || !s.number)return;
    auto found=std::find_if(launch_seen_.begin(),launch_seen_.end(),[&](const LaunchSeen& l){return l.number==s.number;});
    if(found==launch_seen_.end()) {
        LaunchSeen l;l.number=s.number;std::memcpy(l.first,s.world,sizeof l.first);l.done=s.burning && s.age>LAUNCH_LATE_MS;
        launch_seen_.push_back(l);found=launch_seen_.end()-1;
    }
    found->seen=now_;
    if(s.age<=LAUNCH_PUFF_MS)found->n=std::max(found->n,launches_near(found->first));
    if(found->done || !s.burning)return;
    found->done=true;
    float dir[3]={s.axis[0],s.axis[1],s.axis[2]},u[3],v[3];
    if(inside_ || normalise(dir)<1e-6f)return;
    surface_axes(dir,u,v);
    unsigned thrown=0;for(const auto& l:launch_thrown_)thrown+=l.count;
    const bool late=s.age>BLAST_LATE_MS;   // its engine lights well clear of the craft: a larger spray, seen from farther
    const unsigned count=std::min(std::max(LAUNCH_SPARKS_LEAST,(late?unsigned(BLAST_COUNT):LAUNCH_SPARKS)/found->n),LAUNCH_SPARKS_MOST-std::min(LAUNCH_SPARKS_MOST,thrown));
    const unsigned colour=s.type==9?unsigned(GP_FX_PALETTE_GLOW_BLUE):s.type==19?tint_palette(s.lock):unsigned(GP_FX_PALETTE_FIRE);
    const std::uint32_t seed=hash(s.number*2654435761u+0x51edu);
    launch_thrown_.push_back({now_,count});
    if(trace_)std::cerr<<"[effects] BACK-BLAST of launch "<<s.number<<" (missile "<<s.type<<") at clock "<<long(now_)<<": "<<count<<" sparks\n";
    for(unsigned k=0;k<count;++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*43u;
        const float tilt=LAUNCH_CONE*unit(r),turn=TAU*unit(r+1),speed=late?BLAST_SPEED+BLAST_SPEED_MORE*unit(r+2):LAUNCH_SPEED+LAUNCH_SPEED_MORE*unit(r+2);
        const float along=std::cos(tilt),a=std::cos(turn)*std::sin(tilt),b=std::sin(turn)*std::sin(tilt);
        for(int i=0;i<3;++i){q->vel[i]=(u[i]*a+v[i]*b-dir[i]*along)*speed+s.launcher[i]*LAUNCH_CARRY;q->origin[i]=s.world[i];}
        q->kind=P_SPARK;q->palette=std::uint8_t(colour);q->heat=LAUNCH_SPARK_HEAT;q->size=late?BLAST_SIZE:LAUNCH_SPARK_SIZE;q->soft=SOFT_LAUNCH;
        q->gravity=LAUNCH_SPARK_GRAVITY;q->drag=LAUNCH_SPARK_DRAG;q->life=late?BLAST_MS+BLAST_MORE_MS*unit(r+3):LAUNCH_SPARK_MS+LAUNCH_SPARK_MORE_MS*unit(r+3);q->born=now_;q->seed=r;
    }
}

// ------------------------------------------------------------ aftermath --
RemasterEffects::Particle* RemasterEffects::particle_new() {
    for(auto& q:particles_)if(!q.kind){q=Particle{};++stats_.particles;return &q;}
    return nullptr;
}
// The sequel draws several shapes for one blast: one aftermath per place and moment.
bool RemasterEffects::event_new(unsigned kind,const double origin[3],float reach,double window) {
    for(const auto& e:events_) {
        if(e.kind!=kind+1 || now_-e.time>window)continue;
        const double d[3]={origin[0]-e.origin[0],origin[1]-e.origin[1],origin[2]-e.origin[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(reach)*reach)return false;
    }
    auto& e=*std::min_element(events_.begin(),events_.end(),[](const Event& a,const Event& b){return a.time<b.time;});
    e.kind=std::uint8_t(kind+1);e.time=now_;std::memcpy(e.origin,origin,sizeof e.origin);
    return true;
}
// The hits of this frame and the last (weapon_fx.c hits_near, hit_note, crowd).
unsigned RemasterEffects::hits_near(const std::vector<Hit>& list,const double origin[3],float radius,unsigned kind,int* palette) const {
    unsigned n=0;
    for(const auto& h:list) {
        if(h.kind!=kind)continue;
        const double d[3]={origin[0]-h.origin[0],origin[1]-h.origin[1],origin[2]-h.origin[2]};
        const double reach=(radius+h.radius)*.8;
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<reach*reach){++n;if(palette)*palette=h.palette;}
    }
    return n;
}
void RemasterEffects::hit_note(const double origin[3],float radius,unsigned kind,int palette) {
    if(hits_.size()>=256)return;
    Hit h;std::memcpy(h.origin,origin,sizeof h.origin);h.radius=radius;h.kind=std::uint8_t(kind);h.palette=palette;hits_.push_back(h);
}
// The share an effect of this kind keeps among those it stands with; it joins the frame's list.
float RemasterEffects::crowd(const double origin[3],float radius,unsigned kind) {
    const unsigned old=hits_near(old_hits_,origin,radius,kind,nullptr),now=hits_near(hits_,origin,radius,kind,nullptr);
    hit_note(origin,radius,kind,0);
    // Not among the last frame's: it is new, and so are those drawn before it in this frame.
    return 1.f/float(old?old:1+now);
}
// weapon_fx.c spawn_impact(): sparks thrown off the surface and a spot left glowing on it.
void RemasterEffects::spawn_impact(const double origin[3],const float normal[3],float size,unsigned palette_id,std::uint32_t seed) {
    const float helper[3]={std::fabs(normal[1])<.9f?0.f:1.f,std::fabs(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    for(unsigned k=0;k<9;++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*31u;
        const float tilt=.35f+1.05f*unit(r),turn=TAU*unit(r+1),speed=size*(.004f+.007f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i){q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;q->origin[i]=origin[i]+normal[i]*size*.03f;}
        q->kind=P_SPARK;q->palette=std::uint8_t(palette_id);q->heat=1.f;q->size=size*.028f;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=260+220*unit(r+3);q->born=now_;q->seed=r;
    }
    Particle* q=particle_new();if(!q)return;
    std::memcpy(q->origin,origin,sizeof q->origin);std::memcpy(q->normal,normal,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=HOT_SPOT_HEAT;q->size=size*HOT_SPOT;q->life=HOT_SPOT_MS;q->born=now_;q->seed=seed;
}
// weapon_fx.c spawn_explosion(): embers that fly out, arc and fall, and a glow where it was.
void RemasterEffects::spawn_explosion(const double origin[3],float size,std::uint32_t seed) {
    for(unsigned k=0;k<12;++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*41u;
        float dir[3];sphere_point(r,dir);
        if(!space_)dir[1]-=GRAVITY_Y*.35f;   // tossed up to arc and fall; in space, out evenly
        normalise(dir);
        const float speed=size*(.0012f+.002f*unit(r+2));
        for(int i=0;i<3;++i){q->vel[i]=dir[i]*speed;q->origin[i]=origin[i]+dir[i]*size*.3f;}
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.78f+.22f*unit(r+4);q->size=size*.014f;q->gravity=size*2.2e-6f;q->drag=900.f;
        q->life=700+800*unit(r+3);q->born=now_;q->seed=r;
    }
    Particle* q=particle_new();if(!q)return;
    std::memcpy(q->origin,origin,sizeof q->origin);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=cooling::EXPLOSION_GLOW_HEAT;q->size=size*cooling::EXPLOSION_GLOW;
    q->life=cooling::EXPLOSION_GLOW_MS;q->born=now_;q->seed=seed;
}
// weapon_fx.c spawn_bomb(): what a bomb's blast throws and leaves.
void RemasterEffects::spawn_bomb(const Blast& b,std::uint32_t seed) {
    const auto& s=BOMBS[b.spec];
    const float* n=b.normal;const float reach=s.reach;
    const float helper[3]={std::fabs(n[1])<.9f?0.f:1.f,std::fabs(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    auto at=[&](Particle* q,const float off[3]){for(int i=0;i<3;++i)q->origin[i]=b.origin[i]+(off?off[i]:0.f);};
    const float lift[3]={n[0]*reach*.012f,n[1]*reach*.012f,n[2]*reach*.012f};
    // The fan: debris thrown low along the surface, out to about where the fire runs.
    for(unsigned k=0;k<s.fan;++k) {
        Particle* q=particle_new();if(!q)break;
        const std::uint32_t r=seed+k*53u;
        const float tilt=1.2f+.3f*unit(r),turn=TAU*(float(k)+.6f*unit(r+1))/float(s.fan);
        const float speed=reach*(.00135f+.00165f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        at(q,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.016f;q->gravity=reach*1.0e-6f;q->drag=520.f;
        q->life=560+540*unit(r+3);q->born=now_;q->seed=r;q->soft=1;
    }
    // Thrown up and out: it arcs over and falls back.
    for(unsigned k=0;k<s.high;++k) {
        Particle* q=particle_new();if(!q)break;
        const std::uint32_t r=seed+400u+k*47u;
        const float tilt=.15f+.75f*unit(r),turn=TAU*unit(r+1),speed=reach*(.0012f+.0018f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        at(q,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.008f;q->gravity=reach*2.4e-6f;q->drag=800.f;
        q->life=600+600*unit(r+3);q->born=now_;q->seed=r;q->soft=1;
    }
    // The rain: embers thrown high, up to where the column of fire rises,
    // that come down and go out as they reach the ground again.
    for(unsigned k=0;k<s.rain;++k) {
        Particle* q=particle_new();if(!q)break;
        const std::uint32_t r=seed+800u+k*43u;
        const float pull=.012f,tilt=.04f+.4f*unit(r),turn=TAU*unit(r+1),speed=std::sqrt(2.f*pull*s.rise*(.5f+.5f*unit(r+2)));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        at(q,lift);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.8f+.2f*unit(r+4);q->size=std::max(reach*.005f,45.f);q->gravity=pull;q->drag=6000.f;
        q->life=2.f*speed*ct/pull;q->born=now_;q->seed=r;q->soft=1;
    }
    // The scorch: a wide dull glow on the surface and a hot heart, which cool
    // over scorch_ms, and hot patches around them.
    Particle* q=particle_new();if(!q)return;
    at(q,nullptr);std::memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.85f;q->size=reach*.55f;q->life=s.scorch_ms;q->born=now_;q->seed=seed;
    q->light=reach*1.1f;   // at medium it lights what is around it
    // The glow an explosion leaves in the air: one for the whole blast.
    if(!(q=particle_new()))return;
    at(q,lift);std::memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=.4f;q->size=reach*s.glow;q->life=BLAST_GLOW_MS;q->born=now_;q->seed=seed+2;
    if(!(q=particle_new()))return;
    at(q,nullptr);std::memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.2f;q->life=s.scorch_ms*.8f;q->born=now_;q->seed=seed+1;
    for(unsigned k=0;k<s.patches;++k) {
        if(!(q=particle_new()))return;
        const std::uint32_t r=seed+1200u+k*61u;
        const auto p=cooling::scorch_patch(s,k,seed);
        const float out=p.out,turn=p.turn;
        const float off[3]={(u[0]*std::cos(turn)+v[0]*std::sin(turn))*out,(u[1]*std::cos(turn)+v[1]*std::sin(turn))*out,(u[2]*std::cos(turn)+v[2]*std::sin(turn))*out};
        at(q,off);std::memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=PATCH_HEAT;q->size=p.size;
        q->life=p.life;q->born=now_+out/s.spread;q->seed=r;q->torn=true;   // it lights as the fire reaches it
    }
    // Fires near the middle; the rest are left by the fire that runs outward
    // (blast_fire). Each lights as that fire would reach it.
    for(unsigned k=0;k<s.fires;++k) {
        if(!(q=particle_new()))return;
        const std::uint32_t r=seed+1600u+k*59u;
        const auto f=cooling::scorch_fire(s,k,seed);
        const float out=f.out,turn=f.turn;
        const float off[3]={(u[0]*std::cos(turn)+v[0]*std::sin(turn))*out,(u[1]*std::cos(turn)+v[1]*std::sin(turn))*out,(u[2]*std::cos(turn)+v[2]*std::sin(turn))*out};
        at(q,off);std::memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=f.size;
        q->life=f.life;q->born=now_+f.delay;q->seed=r;q->soft=1;
    }
}
// weapon_fx.c blast_fire(): a fireball of a bomb's blast that runs outward
// along the ground leaves small fires behind it, one where it is first seen
// clear of the centre and one about every BLAST_FIRE_MS after that, for as
// long as it keeps to the surface. Its speed is measured from frame to frame.
void RemasterEffects::blast_fire(std::uint32_t serial,const GLdouble placed[16]) {
    double pos[3];
    for(int k=0;k<3;++k)pos[k]=eye_[k]+view_[k*4]*placed[12]+view_[k*4+1]*placed[13]+view_[k*4+2]*placed[14];
    const Blast* b=nullptr;double nearest=double(BLAST_PART_REACH)*BLAST_PART_REACH;
    for(const auto& c:blasts_) {
        const double d[3]={pos[0]-c.origin[0],pos[1]-c.origin[1],pos[2]-c.origin[2]};
        const double away=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
        if(away<nearest){nearest=away;b=&c;}
    }
    auto [it,fresh]=fires_.try_emplace(serial);
    Fire& f=it->second;
    float vel[3]{};
    if(!fresh && now_>f.time)for(int k=0;k<3;++k)vel[k]=float((pos[k]-f.pos[k])/(now_-f.time));
    const bool moved=!fresh && now_>f.time;
    std::memcpy(f.pos,pos,sizeof f.pos);f.time=now_;
    if(!b || !moved)return;
    const auto& s=BOMBS[b->spec];
    const float d[3]={float(pos[0]-b->origin[0]),float(pos[1]-b->origin[1]),float(pos[2]-b->origin[2])};
    const float up=d[0]*b->normal[0]+d[1]*b->normal[1]+d[2]*b->normal[2];
    const float out=std::sqrt(std::fabs(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]-up*up));
    const float rise=vel[0]*b->normal[0]+vel[1]*b->normal[1]+vel[2]*b->normal[2];
    const float run=std::sqrt(std::fabs(vel[0]*vel[0]+vel[1]*vel[1]+vel[2]*vel[2]-rise*rise));
    if(run<3.f || out<s.reach*.14f || std::fabs(up)>300.f+.06f*out)return;
    if(f.next>0 && now_<f.next)return;
    const std::uint32_t r=hash(serial)+std::uint32_t(now_)*2654435761u;
    // The next is due after about BLAST_FIRE_MS: unevenly, as fires catch.
    f.next=now_+BLAST_FIRE_MS*(.55f+.9f*unit(r+7));
    Particle* q=particle_new();if(!q)return;
    // On the surface under the fire, a little to one side of its path.
    float side[3];cross3(b->normal,vel,side);
    const float aside=normalise(side)>1e-6f?s.reach*.07f*(2.f*unit(r+5)-1.f):0.f;
    for(int k=0;k<3;++k)q->origin[k]=pos[k]+side[k]*aside-b->normal[k]*up;
    std::memcpy(q->normal,b->normal,sizeof q->normal);
    q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=s.reach*(.026f+.054f*unit(r+4)*unit(r+6));
    q->life=s.fire_ms*(.55f+.75f*unit(r+3));q->born=now_;q->seed=r;q->soft=1;
    CharNote note{};std::memcpy(note.origin,q->origin,sizeof note.origin);std::memcpy(note.normal,b->normal,sizeof note.normal);
    note.size=q->size;note.spec=b->spec;char_notes_.push_back(note);
}
void RemasterEffects::ember_colour(bool laser,float heat,std::uint8_t out[3]) const {
    colour_at(laser?PALETTE_LASER:unsigned(GP_FX_PALETTE_FIRE),heat,1.f,out);
}
// weapon_fx.c spawn_laser_hit(): a scar that grows hotter with each hit of a
// stream, sparks in the laser's colours and, off a hot scar, drips.
void RemasterEffects::spawn_laser_hit(const double origin[3],const float normal[3],float first_size,std::uint32_t seed) {
    const float size=LASER_HIT_SIZE*first_size,helper[3]={std::fabs(normal[1])<.9f?0.f:1.f,std::fabs(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    Particle* scar=nullptr;
    for(auto& q:particles_) {
        if(q.kind!=P_HOTSPOT || q.soft!=3)continue;
        const double d[3]={q.origin[0]-origin[0],q.origin[1]-origin[1],q.origin[2]-origin[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(LASER_SCAR_REACH*LASER_SCAR_REACH)*size*size){scar=&q;break;}
    }
    float heat=LASER_SCAR_HEAT;
    if(scar) {
        heat=std::min(1.f,scar->heat+LASER_SCAR_STEP);
        scar->born=now_;std::memcpy(scar->normal,normal,sizeof scar->normal);
    } else if((scar=particle_new())) {
        std::memcpy(scar->origin,origin,sizeof scar->origin);std::memcpy(scar->normal,normal,sizeof scar->normal);
        scar->kind=P_HOTSPOT;scar->palette=std::uint8_t(PALETTE_LASER);scar->life=LASER_SCAR_MS;scar->born=now_;scar->seed=seed;scar->soft=3;
        scar->light=size*LASER_SCAR_LIGHT_REACH;
    }
    if(scar){scar->heat=heat;scar->size=cooling::laser_scar_size(size,heat);}
    for(unsigned k=0;k<unsigned(LASER_SPARKS);++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*31u;
        const float tilt=.3f+1.05f*unit(r),turn=TAU*unit(r+1),speed=size*LASER_SPARK_SPEED*(.004f+.007f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i){q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;q->origin[i]=origin[i]+normal[i]*size*.03f;}
        q->kind=P_SPARK;q->palette=std::uint8_t(PALETTE_LASER);q->heat=1.f;q->size=size*LASER_SPARK_SIZE;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=LASER_SPARK_MS*(1.f+unit(r+3));q->born=now_;q->seed=r;q->soft=2;
    }
    if(heat<LASER_DRIP_HEAT)return;
    for(unsigned k=0;k<unsigned(LASER_DRIPS);++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+500u+k*37u;
        const float turn=TAU*unit(r+1),out=size*(.0005f+.0009f*unit(r+2)),aside=size*.0006f*unit(r+4);
        for(int i=0;i<3;++i){q->vel[i]=normal[i]*out+(u[i]*std::cos(turn)+v[i]*std::sin(turn))*aside;q->origin[i]=origin[i]+normal[i]*size*.03f;}
        q->kind=P_EMBER;q->palette=std::uint8_t(PALETTE_LASER);q->heat=.9f;q->size=size*LASER_SPARK_SIZE*.55f;q->gravity=.016f;q->drag=2500.f;
        q->life=500+400*unit(r+3);q->born=now_;q->seed=r;q->soft=2;
    }
}
// Where a moving particle is at an age, and how fast it goes: the first
// game's per-frame drag and gravity (weapon_fx.c aftermath) solved exactly,
// so the path is the same at any frame rate and in any replay.
void RemasterEffects::particle_path(const double origin[3],const float start[3],float gravity,float drag_ms,bool space,
                                    double age,double pos[3],float vel[3]) {
    const double drag=drag_ms,decay=std::exp(-age/drag);
    for(int k=0;k<3;++k) {
        const double terminal=k==1 && !space?double(GRAVITY_Y)*gravity*drag:0.;
        vel[k]=float(terminal+(start[k]-terminal)*decay);
        pos[k]=origin[k]+terminal*age+(start[k]-terminal)*drag*(1-decay);
    }
}
void RemasterEffects::particle_state(const Particle& q,double age,double pos[3],float vel[3]) const {
    particle_path(q.origin,q.vel,q.gravity,q.drag,space_,age,pos,vel);
}

void RemasterEffects::polygon(const float (*at)[3],const std::uint8_t (*rgb)[3],unsigned n,float bloom) {
    unsigned lit=0;
    for(unsigned k=0;k<n;++k)lit|=rgb[k][0]|rgb[k][1]|rgb[k][2];
    if(!lit)return;
    auto found=std::find_if(batches_.begin(),batches_.end(),[&](const Batch& b){return b.bloom==bloom;});
    if(found==batches_.end()){batches_.push_back({bloom,{},{}});found=batches_.end()-1;}
    if(found->vertices.size()+n>65535)flush(),found=batches_.begin(),batches_.front().bloom=bloom;
    const auto base=std::uint16_t(found->vertices.size());
    for(unsigned k=0;k<n;++k)found->vertices.push_back({at[k][0],at[k][1],at[k][2],rgb[k][0],rgb[k][1],rgb[k][2],255});
    for(unsigned k=1;k+1<n;++k)found->indices.insert(found->indices.end(),{base,std::uint16_t(base+k),std::uint16_t(base+k+1)});
}
void RemasterEffects::flush() {
    for(auto& b:batches_) {
        if(b.indices.empty())continue;
        scene_gl::emission_override(b.bloom);
        glVertexPointer(3,GL_FLOAT,sizeof(Vertex),&b.vertices[0].x);
        glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(Vertex),&b.vertices[0].r);
        glDrawElements(GL_TRIANGLES,GLsizei(b.indices.size()),GL_UNSIGNED_SHORT,b.indices.data());
        stats_.triangles+=b.indices.size()/3;
    }
    batches_.clear();
    batches_.push_back({1.f,{},{}});
}
// A streak that faces the viewer, from a cold tail to a hot head (draw_streak).
void RemasterEffects::streak(const float head[3],const float dir[3],float length,float width,
                             const std::uint8_t hot[3],const std::uint8_t cold[3],float bloom) {
    float side[3];cross3(dir,head,side);
    if(normalise(side)<1e-6f)return;
    float at[4][3];std::uint8_t rgb[4][3]{};
    for(unsigned k=0;k<4;++k) {
        const float back=k==0?length:k==2?0:length*.3f,across=k==1?width:k==3?-width:0;
        for(int q=0;q<3;++q)at[k][q]=head[q]-dir[q]*back+side[q]*across;
    }
    std::memcpy(rgb[0],cold,3);std::memcpy(rgb[2],hot,3);
    polygon(at,rgb,4,bloom);
}
// A soft disc across the direction n: its colour in the middle, black at the rim (draw_disc). torn: the seed by which its
// rim is uneven (draw_torn), or null.
void RemasterEffects::disc(const float centre[3],const float n[3],float radius,const std::uint8_t colour[3],unsigned sides,float bloom,const std::uint32_t* torn) {
    const float helper[3]={std::fabs(n[1])<.9f?0.f:1.f,std::fabs(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    float at[3][3];std::uint8_t rgb[3][3]{};
    std::memcpy(at[0],centre,sizeof at[0]);std::memcpy(rgb[0],colour,3);
    float previous[3]{};
    for(unsigned k=0;k<=sides;++k) {
        const unsigned i=k%sides;
        const float a=TAU*(torn?float(i)+TORN_TURN*(unit(*torn+2u*i)-.5f):float(i))/float(sides),out=torn?radius*(TORN_FROM+TORN_MORE*unit(*torn+2u*i+1u)):radius;
        const float ca=std::cos(a)*out,sa=std::sin(a)*out;
        const float point[3]={centre[0]+u[0]*ca+v[0]*sa,centre[1]+u[1]*ca+v[1]*sa,centre[2]+u[2]*ca+v[2]*sa};
        if(k){std::memcpy(at[1],previous,sizeof previous);std::memcpy(at[2],point,sizeof point);polygon(at,rgb,3,bloom);}
        std::memcpy(previous,point,sizeof point);
    }
}

void RemasterEffects::ground_fires() {
    if(!jets_ready())return;
    const float t=float(std::fmod(now_,8192.));
    for(const auto& q:particles_) {
        const double age_ms=now_-q.born;
        if(q.kind!=P_FLAME || age_ms<0 || age_ms>=q.life)continue;
        const float rel[3]={float(q.origin[0]-eye_[0]),float(q.origin[1]-eye_[1]),float(q.origin[2]-eye_[2])};
        if(!(-(q.normal[0]*rel[0]+q.normal[1]*rel[1]+q.normal[2]*rel[2])>0))continue;   // seen from in front of its surface only
        const float distance=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),half=q.size*FLAME_GLOW;
        if(!(distance>1.f))continue;
        const float phase=unit(q.seed)*TAU,flicker=.5f+.5f*std::sin(t*.031f+phase)*std::sin(t*.0127f+2.3f*phase);   // its tongues' (aftermath())
        const float keep=near_keep(pixels_per_unit_*half/distance,screen_height_);
        const auto card=mission::ground_card(half,float(age_ms/q.life),FLAME_CARD_LEVEL*(.75f+.25f*flicker)*(age_ms<160?float(age_ms)/160.f:1.f)*keep,q.seed);
        const double up=double(20.f+distance*.0006f+FLAME_CARD_LIFT*half);
        double at[3],centre[3];
        for(int k=0;k<3;++k)at[k]=q.origin[k]+double(q.normal[k])*up;
        for(int k=0;k<3;++k)centre[k]=view_[k]*at[0]+view_[4+k]*at[1]+view_[8+k]*at[2]+view_[12+k];
        if(dry_)drawn_.push_back({DRAWN_GROUND,unsigned(card.a),int(card.mirror),card.wide,card.level,{centre[0],centre[1],centre[2]}});
        else ground_card(centre,card);
    }
}
void RemasterEffects::aftermath() {
    if(!enabled_)return;
    tinted_lights();
    bool any=!thrown_.empty() || !bolts_.empty() || !falls_.empty() || !plasma_tails_.empty() || !plasma_pops_.empty() ||
        !energy_balls_.empty() || !energy_hits_.empty() || !bbq_flames_.empty() || !bbq_puffs_.empty() || !wakes_.empty() || !pings_.empty() || !crowns_.empty();
    for(const auto& q:particles_)any=any || q.kind;
    if(!any)return;
    glPushMatrix();
    glLoadMatrixd(view_);
    glTranslated(eye_[0],eye_[1],eye_[2]);
    batches_.clear();batches_.push_back({1.f,{},{}});
    const float ppu=pixels_per_unit_,height=screen_height_;
    // How much of something this wide is drawn this close (near_keep): all of
    // it under 5% of the screen's height in half-width, none from 18%.
    auto near_keep=[&](const float rel[3],float half_width) {
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        if(!(d>1.f) || !(height>0))return 0.f;
        return 1.f-smooth01((ppu*half_width/d/height-.05f)/.13f);
    };
    // A spark stays a thin line however close it is (thin).
    auto thin=[&](const float rel[3],float half_width) {
        if(!(ppu>0))return half_width;
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        return std::min(half_width,SPARK_THIN*height*d/ppu);
    };
    const float t=float(std::fmod(now_,8192.));
    for(auto& q:particles_) {
        if(!q.kind)continue;
        const double age_ms=now_-q.born;
        if(age_ms<0)continue;
        if(age_ms>=q.life){q.kind=P_FREE;continue;}
        const float age=float(age_ms/q.life);
        double pos[3];float vel[3];
        if(q.kind==P_SPARK || q.kind==P_EMBER)particle_state(q,age_ms,pos,vel);
        else {std::memcpy(pos,q.origin,sizeof pos);vel[0]=vel[1]=vel[2]=0;}
        const float rel[3]={float(pos[0]-eye_[0]),float(pos[1]-eye_[1]),float(pos[2]-eye_[2])};
        std::uint8_t hot[3],cold[3];
        if(q.kind==P_SPARK || q.kind==P_EMBER) {
            float dir[3]={vel[0],vel[1],vel[2]};
            const float speed=normalise(dir);
            if(speed<1e-6f)continue;
            float heat=q.heat,stretch=28.f;
            if(q.kind==P_SPARK)heat*=std::pow(1.f-age,1.2f);
            else {
                heat*=std::pow(1.f-age,.9f)*(.78f+.22f*std::sin(float(std::fmod(now_,4096.))*.021f+unit(q.seed)*TAU));
                stretch=42.f;
            }
            const float floor_length=q.size*3.f,length=std::max(speed*stretch,floor_length);
            colour_at(q.palette,heat,1.f,hot);colour_at(q.palette,heat*.3f,1.f,cold);
            float width=q.size*(1.f-.4f*age);
            if(q.soft==SOFT_LAUNCH) {
                if(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]<LAUNCH_SPARK_EYE*LAUNCH_SPARK_EYE)continue;
                width=thin(rel,width);
            } else if(q.soft) {
                const float keep=near_keep(rel,std::max(length*.5f,q.size));
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                if(q.soft==2)width=thin(rel,width);
            }
            streak(rel,dir,length,width,hot,cold,1.f);
        } else if(q.kind==P_HOTSPOT) {
            // Seen only from in front of the surface, lifted off it by more
            // than the depth buffer can confuse at that distance.
            const float facing=-(q.normal[0]*rel[0]+q.normal[1]*rel[1]+q.normal[2]*rel[2]);
            if(!(facing>0))continue;
            if(medium_ && q.light>0) {
                // Medium: a laser's scar lights what is around it while it is
                // hot, and a bomb's scorch while it cools, unsteadily as its
                // fires burn, both from a little above the surface.
                const double up=q.light*.12;
                const double at[3]={pos[0]+q.normal[0]*up,pos[1]+q.normal[1]*up,pos[2]+q.normal[2]*up};
                if(q.soft==3) {
                    const float simmer=.9f+.1f*std::sin(t*.027f+unit(q.seed)*TAU)*std::sin(t*.011f+1.7f);
                    light_at(at,q.light,q.palette,.62f,LASER_SCAR_LIGHT*q.heat*std::pow(1.f-age,1.4f)*simmer);
                } else if(q.soft==SOFT_BURN)light_at(at,q.light,q.palette,EPP_VIOLET,EPP_BURN_LIGHT*epp_burn_heat(q.heat,age_ms,q.life));
                else light_at(at,q.light,q.palette,.55f,SCORCH_LIGHT*std::pow(1.f-age,1.5f)*(.85f+.15f*std::sin(t*.023f)*std::sin(t*.0091f+1.3f)));
            }
            const float distance=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=16.f+distance*.0005f;
            const float centre[3]={rel[0]+q.normal[0]*lift,rel[1]+q.normal[1]*lift,rel[2]+q.normal[2]*lift};
            if(q.soft==SOFT_BURN || q.soft==SOFT_RIM || q.soft==SOFT_BED) {
                // An EPP's burn (a dark violet mark, its hot heart, the spots of its
                // rim) and a BBQ-BOMB's bed: each part loses some of its light where
                // it is large on the screen, and it fades where the eye is near its
                // plane, as a dome does (its disc would be cut there).
                auto lay=[&](float size,float heat,float gain,float close) {
                    const float keep=(1.f-close*crowd_weight(ppu*size/std::max(1.f,distance),height))*
                                     dome_keep(pos,{q.normal[0],q.normal[1],q.normal[2]},size);
                    colour_at(q.palette,heat,gain*keep,hot);
                    disc(centre,q.normal,size*(1.f-.25f*age),hot,24,.25f);
                };
                if(q.soft==SOFT_BURN) {
                    lay(EPP_MARK_R*EPP_HAZE_HALF,EPP_MARK*(1.f-age),1.f,EPP_BURN_CLOSE);
                    lay(q.size,epp_burn_heat(q.heat,age_ms,q.life),EPP_BURN,EPP_BURN_CLOSE);
                } else if(q.soft==SOFT_RIM)lay(q.size,q.heat*(1.f-age),1.f,EPP_BURN_CLOSE);
                else lay(q.size,q.heat*(1.f-age)*bed_share(q),1.f,BBQ_BED_CLOSE);
                continue;
            }
            // A hit beside the craft lays its disc in a plane that passes by
            // the eye, and the near plane cuts it in a straight edge across
            // the view: it fades there (near_keep), as the afterglow does.
            const float near=near_keep(rel,q.size);
            if(!(near>0))continue;
            if(q.soft==3) {
                // A laser's scar: three soft discs, each further up the haze's
                // colours, with embers in it; it simmers and cools.
                const float simmer=.9f+.1f*std::sin(t*.027f+unit(q.seed)*TAU)*std::sin(t*.011f+1.7f);
                const float cool=std::pow(1.f-age,1.4f)*simmer;
                const float keep=near*LASER_SCAR_GAIN*(1.f-LASER_SCAR_CLOSE*crowd_weight(ppu*q.size/std::max(1.f,distance),height));
                colour_at(q.palette,q.heat*.62f*cool,.8f*keep,hot);disc(centre,q.normal,q.size,hot,14,.25f);
                colour_at(q.palette,q.heat*.82f*cool,.8f*keep,hot);disc(centre,q.normal,q.size*.5f,hot,12,.25f);
                colour_at(q.palette,q.heat*cool,.7f*keep,hot);disc(centre,q.normal,q.size*.22f,hot,10,1.f);
                float u[3],v[3];const float helper[3]={std::fabs(q.normal[1])<.9f?0.f:1.f,std::fabs(q.normal[1])<.9f?1.f:0.f,0.f};
                cross3(helper,q.normal,u);
                if(normalise(u)>1e-6f) {
                    cross3(q.normal,u,v);
                    for(unsigned e=0;e<unsigned(LASER_EMBERS);++e) {
                        const std::uint32_t r=q.seed+e*97u;
                        const float turn=TAU*unit(r),out=q.size*(.2f+.5f*unit(r+1));
                        const float glow=.5f+.5f*std::sin(t*(.019f+.016f*unit(r+2))+TAU*unit(r+3));
                        const float ember=q.heat*std::pow(1.f-age,2.2f)*(.55f+.45f*glow);
                        const float at[3]={centre[0]+(u[0]*std::cos(turn)+v[0]*std::sin(turn))*out,centre[1]+(u[1]*std::cos(turn)+v[1]*std::sin(turn))*out,
                            centre[2]+(u[2]*std::cos(turn)+v[2]*std::sin(turn))*out};
                        colour_at(q.palette,ember,keep,hot);disc(at,q.normal,q.size*(.05f+.05f*unit(r+4)),hot,8,1.f);
                    }
                }
                continue;
            }
            // A Corsair Plasma's spot comes up under the pop, cools late, and loses some of its light where it is large on the screen.
            const float close=q.soft==4?plasma_spot_rise(now_-q.first)*(1.f-PLASMA_SPOT_CLOSE*crowd_weight(ppu*q.size/std::max(1.f,distance),height)):1.f;
            colour_at(q.palette,q.soft==4?plasma_spot_heat(q.heat,age):q.heat*std::pow(1.f-age,1.5f),(q.torn?PATCH_LEVEL:.9f)*near*close,hot);
            disc(centre,q.normal,q.size*(1.f-.25f*age),hot,10,.25f,q.torn?&q.seed:nullptr);
        } else if(q.kind==P_FLAME) {
            // A fire left burning on the ground where a bomb went off: a torn
            // card that stands over it (ground_fires()), and here three
            // tongues that lick up from the surface, hot at the foot. It comes
            // up in a moment, burns down and gutters out. Without the cards'
            // pictures it has a glow on the surface that flickers with them.
            const float phase=unit(q.seed)*TAU;
            const float burn=std::pow(1.f-age,.6f)*(age_ms<160?float(age_ms)/160.f:1.f);
            const float flicker=.5f+.5f*std::sin(t*.031f+phase)*std::sin(t*.0127f+2.3f*phase);
            const float facing=-(q.normal[0]*rel[0]+q.normal[1]*rel[1]+q.normal[2]*rel[2]);
            if(facing>0 && !jets_ready()) {
                const float distance=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=20.f+distance*.0006f;
                const float centre[3]={rel[0]+q.normal[0]*lift,rel[1]+q.normal[1]*lift,rel[2]+q.normal[2]*lift};
                // Its glow on the surface fades where it is large on the screen, as a hot spot's does.
                const float near=near_keep(rel,q.size*FLAME_GLOW);
                if(near>0) {
                    colour_at(q.palette,q.heat*.55f*std::sqrt(burn)*(.75f+.25f*flicker),.9f*near,hot);
                    disc(centre,q.normal,q.size*FLAME_GLOW,hot,10,.25f);
                    colour_at(q.palette,q.heat*std::sqrt(burn)*(.7f+.3f*flicker),near,hot);
                    disc(centre,q.normal,q.size*.8f*(.8f+.2f*flicker),hot,8,.6f);
                }
            }
            float across[3];cross3(q.normal,rel,across);
            if(normalise(across)<1e-6f)continue;
            for(unsigned k=0;k<3;++k) {
                const float lick=.5f+.5f*std::sin(t*(.019f+.008f*float(k))+phase*(1.f+float(k)));
                const float tall=q.size*burn*(k?1.7f:3.f)*(.55f+.45f*lick);
                const float off=(k==1?-.6f:k==2?.6f:0.f)*q.size,lean=.14f*std::sin(t*.011f+phase+2.f*float(k));
                const float foot[3]={rel[0]+across[0]*off,rel[1]+across[1]*off,rel[2]+across[2]*off};
                float dir[3]={-q.normal[0]-across[0]*lean,-q.normal[1]-across[1]*lean,-q.normal[2]-across[2]*lean};
                normalise(dir);
                colour_at(q.palette,q.heat*std::sqrt(burn)*(.8f+.2f*lick),1.f,hot);colour_at(q.palette,q.heat*.3f*std::sqrt(burn),1.f,cold);
                const float keep=near_keep(foot,tall*.5f);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                streak(foot,dir,tall,q.size*.5f*(.6f+.4f*burn),hot,cold,.6f);
            }
        } else {
            // An explosion's afterglow: a disc facing the viewer, rising and
            // falling. The ground cuts it in a straight line, which large on
            // the screen is a hard edge across the view: there it fades
            // (near_keep, as the first game's streaks do).
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            if(normalise(toward)<1e-6f)continue;
            const float radius=q.size*(.85f+.35f*age);
            if(q.soft==SOFT_LYING) {
                // An EPP's lies on the surface it hit, seen from in front of it only, under the burn's rules.
                if(-(q.normal[0]*rel[0]+q.normal[1]*rel[1]+q.normal[2]*rel[2])<=0)continue;
                const float distance=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=20.f+distance*.0006f;
                const float centre[3]={rel[0]+q.normal[0]*lift,rel[1]+q.normal[1]*lift,rel[2]+q.normal[2]*lift};
                colour_at(q.palette,q.heat*std::sin(3.14159265f*age),(1.f-EPP_AFTER_CLOSE*crowd_weight(ppu*radius/std::max(1.f,distance),height))*
                          dome_keep(pos,{q.normal[0],q.normal[1],q.normal[2]},radius),hot);
                disc(centre,q.normal,radius,hot,24,.25f);
                continue;
            }
            const float keep=near_keep(rel,radius);
            if(!(keep>0))continue;
            colour_at(q.palette,q.heat*std::sin(3.14159265f*age),keep,hot);
            disc(rel,toward,radius,hot,14,.25f);
        }
    }
    // A tail behind each bit a hit or a blast is throwing, as long as it is fast.
    for(const auto& m:thrown_) {
        float dir[3]={m.vel[0],m.vel[1],m.vel[2]};
        const float speed=normalise(dir);
        if(speed<.5f)continue;
        const float rel[3]={float(m.origin[0]-eye_[0]),float(m.origin[1]-eye_[1]),float(m.origin[2]-eye_[2])};
        const float length=std::min(speed*90.f,m.size*8.f);
        std::uint8_t hot[3],cold[3];
        colour_at(m.palette,.5f+.3f*m.heat,.8f,hot);colour_at(m.palette,.2f,.8f,cold);
        float width=m.size*.4f;
        if(m.laser) {
            const float keep=near_keep(rel,std::max(length*.5f,m.size));
            if(!(keep>0))continue;
            dim(hot,keep);dim(cold,keep);width=thin(rel,width);
        }
        streak(rel,dir,length,width,hot,cold,1.f);
    }
    draw_bolts(ppu,height);
    draw_threads(ppu,height);
    draw_plasma(ppu,height);draw_plasma_pops();
    draw_energy();
    draw_exhausts(ppu,height);draw_pings();draw_crowns();
    const GLboolean cull=glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    scene_gl::disable(GL_TEXTURE_2D);
    scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);
    glDepthMask(GL_FALSE);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    flush();
    glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
    glDepthMask(GL_TRUE);scene_gl::disable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
    scene_gl::emission_override(-1);
    glPopMatrix();
}

}
