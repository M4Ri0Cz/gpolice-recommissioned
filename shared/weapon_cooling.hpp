// The light a weapon leaves cooling on a surface and the mark laid under it
// share these figures, so the two cannot drift apart: the remastered effects
// (remaster_effects.cpp, docs/WEAPON-EFFECTS.md) draw the hot spot, the laser's
// scar, a bomb's scorch and a missile's explosion, and the surface marks (surface_marks.cpp,
// docs/MARKS-DESIGN.md) lay the soot under them. The figures are the first
// game's (gp1/src/render/weapon_fx.c), unchanged.
#pragma once
#include <cmath>
#include <cstdint>

namespace woj::mission::cooling {
constexpr float TAU=6.2831853f;
// weapon_fx.c's hash and unit: a stable value in [0, 1) from a seed.
inline std::uint32_t hash(std::uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
inline float unit(std::uint32_t x){return float(hash(x)>>8)/16777216.f;}

// A cannon round's hot spot (spawn_impact): the impact is IMPACT_SIZE times the
// spike's first size (impact_effects.hpp: start scale 128 of 256), and its hot
// spot HOT_SPOT of that, at HOT_SPOT_HEAT, for HOT_SPOT_MS.
constexpr float IMPACT_SIZE=3600.f,CANNON_FIRST_SIZE=128.f/256.f;
constexpr float HOT_SPOT=.15f,HOT_SPOT_MS=900.f,HOT_SPOT_HEAT=.55f;
// A laser's hit (spawn_laser_hit): LASER_HIT_SIZE times the cone's first size
// (laser_effects.hpp: SHP 5020 at 400 of 256). Its scar is LASER_SCAR of that,
// growing by LASER_SCAR_GROW as the heat climbs from LASER_SCAR_HEAT to 1 by
// LASER_SCAR_STEP a hit; a hit within LASER_SCAR_REACH of the size joins it.
constexpr float LASER_HIT_SIZE=2600.f,LASER_FIRST_SIZE=400.f/256.f;
constexpr float LASER_SCAR=.55f,LASER_SCAR_GROW=.6f,LASER_SCAR_MS=3400.f,LASER_SCAR_HEAT=.8f,LASER_SCAR_STEP=.07f;
constexpr float LASER_SCAR_REACH=.32f;
inline float laser_scar_size(float size,float heat) {
    return size*LASER_SCAR*(1.f+LASER_SCAR_GROW*(heat-LASER_SCAR_HEAT)/(1.f-LASER_SCAR_HEAT));
}
// A bomb's blast (weapon_fx.c bombs[]): the 500 kg bomb's, for the Vanguard
// Mk II and Cluster Bombs, and the 1000 kg bomb's, for bomb type 2. reach: how
// far its fire runs along the ground; spread: how fast, in units per ms (a
// fire on the ground lights when that reaches it); rise: how high its embers
// are thrown.
struct Bomb {float reach,spread,rise;unsigned fan,high,rain,fires,patches;float scorch_ms,fire_ms,ripple_ms,glow;};
inline constexpr Bomb BOMBS[2]={
    {7400.f,6.6f,7000.f,32,10,12,3,3,3000.f,2400.f,650.f,1.f},
    {14700.f,12.2f,12000.f,44,14,18,5,5,3600.f,2700.f,0.f,.5f}};
// A missile's or rocket's explosion (spawn_explosion), sized by `size`: 1.25
// times the half-width of the fireball the original first draws for it. It
// throws embers and leaves a glow in the air EXPLOSION_GLOW of its size across,
// at EXPLOSION_GLOW_HEAT, for EXPLOSION_GLOW_MS. On a wall or street it also
// leaves a scorch (marks::missile_scorch) whose reach is MISSILE_SCORCH of the
// size: its rays end within the fireball's first size, under that glow, which
// stands over the scorch EXPLOSION_LIFT of the size off the surface, as a
// bomb's blast lifts its own (docs/MARKS-DESIGN.md#missile-scorch).
constexpr float EXPLOSION_GLOW=1.15f,EXPLOSION_GLOW_MS=1900.f,EXPLOSION_GLOW_HEAT=.3f;
constexpr float MISSILE_SCORCH=.75f,EXPLOSION_LIFT=.012f;
// The scorch's hot patches and the fires near its middle (spawn_bomb), in the
// blast's plane: `out` from the centre at angle `turn` about the plane's axes
// (plane_axes), `size` across, lasting `life` ms from `delay` ms after the blast.
struct Spot {float out,turn,size,life,delay;};
inline Spot scorch_patch(const Bomb& s,unsigned k,std::uint32_t seed) {
    const std::uint32_t r=seed+1200u+k*61u;
    const float out=s.reach*(.3f+.45f*unit(r)),turn=TAU*(float(k)+.7f*unit(r+1))/float(s.patches);
    return {out,turn,s.reach*(.1f+.08f*unit(r+2)),s.scorch_ms*(.7f+.3f*unit(r+3)),0.f};
}
inline Spot scorch_fire(const Bomb& s,unsigned k,std::uint32_t seed) {
    const std::uint32_t r=seed+1600u+k*59u;
    const float out=s.reach*(.06f+.26f*unit(r)),turn=TAU*unit(r+1);
    return {out,turn,s.reach*(.035f+.03f*unit(r+4)),s.fire_ms*(.75f+.5f*unit(r+3)),out/s.spread};
}
// The axes a disc on a surface is laid along: u across the normal from the
// world's +Y (or +X on a level surface), v = n x u. False for a zero normal.
inline bool plane_axes(const float n[3],float u[3],float v[3]) {
    const float helper[3]={std::fabs(n[1])<.9f?0.f:1.f,std::fabs(n[1])<.9f?1.f:0.f,0.f};
    u[0]=helper[1]*n[2]-helper[2]*n[1];u[1]=helper[2]*n[0]-helper[0]*n[2];u[2]=helper[0]*n[1]-helper[1]*n[0];
    const float length=std::sqrt(u[0]*u[0]+u[1]*u[1]+u[2]*u[2]);
    if(length<1e-6f)return false;
    for(int k=0;k<3;++k)u[k]/=length;
    v[0]=n[1]*u[2]-n[2]*u[1];v[1]=n[2]*u[0]-n[0]*u[2];v[2]=n[0]*u[1]-n[1]*u[0];
    return true;
}
} // namespace woj::mission::cooling
