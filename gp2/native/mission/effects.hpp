#pragma once
#include "flight.hpp"
#include "effect_transform.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>
namespace woj::mission {
// The weapon whose builder emitted an effect, for [Graphics] Effects = low
// (remaster_effects.hpp, docs/WEAPON-EFFECTS.md). Engine glows, beacons,
// destruction and civilian effects keep none and always draw as the original.
// plasma: the player's Corsair Plasma (cannon 11), whose hits have shapes of their own.
// epp: the EPP's blue glows, haze, pulse and thrown bits; bbq: the BBQ-BOMB's
// (EPP type 1) puffs and flames, which stay the original's and only gain light
// round them. The spokes and orbiting glows of a craft hit (SHP 5092, 4978 and
// the fire sheets) keep none.
// launch: the puff at a launch of the player's (restored_effects.hpp).
enum class WeaponFx : std::uint8_t { none, cannon, laser, explosive, trail, muzzle, plasma, epp, bbq, launch };
// A contact of an EPP (a wall or the ground; a craft) or a BBQ-BOMB's first
// touch of a surface. normal: the surface's, or against the shot's flight on
// a craft. burn: it lights a burn of its own (EPP_BURN_REACH, EPP_BURN_CLOCKS),
// which a further hit on the same place only keeps alive, until burn_until.
struct EnergyContact {
    enum Kind : std::uint8_t { wall, craft, splash } kind=wall;
    Vec3 at{},normal{};
    unsigned clock=0;
    std::uint32_t serial=0;
    bool burn=false;
    unsigned burn_until=0;
};
// The three shells of a Harbinger's or a Mortar's hit (explosive_effects.hpp shell_blast(); wave_shells.hpp): their last
// scales, Q8, times 4 (SHP 3506) or 5 (SHP 3653), and what MeshEffect::wave_shell holds besides 1 to 3, the shell's number.
constexpr int WAVE_SHELL_SIZES[3]={6800,5600,4000};
constexpr std::uint8_t WAVE_TWICE=4,WAVE_SECOND=5;   // the third shell of a world hit, which the original emits twice; its second copy
constexpr float EPP_HAZE_HALF=1973.f*1356.f/256.f;     // the EPP hit's haze at its first size, half-width in world units
constexpr float EPP_BURN_REACH=.3f*EPP_HAZE_HALF;
constexpr unsigned EPP_BURN_CLOCKS=1800;
// A wall hit at `at`: true when no burn is alive there (it lights one);
// otherwise the live burn's time starts again.
inline bool epp_burn_new(std::vector<EnergyContact>& contacts,Vec3 at,unsigned now) {
    for(auto& c:contacts) {
        if(!c.burn || c.burn_until<=now)continue;
        const double x=at.x-c.at.x,y=at.y-c.at.y,z=at.z-c.at.z;
        if(x*x+y*y+z*z<double(EPP_BURN_REACH)*EPP_BURN_REACH){c.burn_until=now+EPP_BURN_CLOCKS;return false;}
    }
    return true;
}
struct CraftGlow {
    int model=0,minimum=0,maximum=0;
    unsigned attachment=0;
    int blank_start=-1;
    // MAING 8005f80c mode 8 holds the last visible scale inside its 100-clock blank.
    int beacon_scale(int age,int previous) const {
        if(age<0)return 0;
        const int phase=age%500;
        if(phase>blank_start && phase<blank_start+100)return previous?previous:minimum;
        const int t=phase>=blank_start+100?phase-100:phase;
        const int span=maximum-minimum;
        return t<=200?minimum+span*t/200:maximum-span*(t-200)/200;
    }
    int scale(unsigned random) const {return minimum+int(random%unsigned(std::max(1,maximum-minimum)));}
};
// MAING8006d098, table800b2c18 and attachment IDs800b2bd0. Type16
// consumes one original random value per visible update (8005f990).
inline CraftGlow craft_glow(unsigned descriptor,int slot) {
    static constexpr int shapes[]={4981,4983,4984,4982,4987,4988,4989,4990,
        4991,4992,4993,4994,4995,4996,4972,4973,4974,4976,4975,4977,
        4978,4999,5000,5001,5002,5003,5005,5004,5006,5007,5008,5009,5010,5011};
    static constexpr unsigned nodes[]={0x1004d,0x1004e,0x10060,0x10061};
    const unsigned kind=descriptor&31,subtype=(descriptor>>5)&2047;
    if((kind!=1 && kind!=4 && kind!=8) || subtype>=std::size(shapes) || slot<0 || slot>3)return {};
    if(kind==8) {
        const int signed_scale=std::int16_t(descriptor>>16);
        return {shapes[subtype],4,std::abs(signed_scale),nodes[slot],signed_scale<0?400:0};
    }
    const int maximum=descriptor>>16;
    return {shapes[subtype],maximum*11/16,maximum,nodes[slot]};
}
// Native copies of the single-cycle MAING effect descriptor paths. Durations
// and scales are milliseconds/Q8, not renderer frames or arbitrary radii.
struct MeshEffect {
    Vec3 origin;
    int model=0,duration=0,start_scale=256,end_scale=256;
    unsigned start=0;
    bool pulse=false,fade=false;
    int rotation=0,spin=0;
    Vec3 normal{};
    int delay=0;
    std::array<int,3> velocity{},fraction{};
    unsigned last=0;
    bool gravity=false,budgeted=false;
    std::vector<int> frames;
    unsigned cycles=1;
    bool alpha=false;
    bool solid=false;       // an opaque model (a shell casing), not a sheet of light or smoke
    bool flame=false;       // the Raptor's cannon fire: at Effects = low and higher a card of our own stands for it (jet_cards.hpp)
    int angular_velocity=0; // raw descriptor+5c; constructor divides by1024
    std::array<int,3> fade_rgb{227,227,227};
    steering::Matrix basis{};
    std::array<int,3> angular_xyz{};
    bool use_basis=false;
    bool reset_rotation_on_advance=false; // initial renderer angle differs from original angle accumulator
    int orbit_actor=-1,orbit_radius=0;
    std::array<int,3> orbit_angles{},orbit_rates{};
    unsigned orbit_last=0;
    std::vector<int> orbit_frames;
    int orbit_period=0,orbit_blank=0;
    int longitudinal_scale=0; // mode0x04000000 keeps its forward extent as width expands
    // Presentation only (Effects = low): which weapon emitted it and a serial
    // that seeds its remastered form. Never read by the simulation.
    WeaponFx weapon_fx=WeaponFx::none;
    std::uint32_t fx_serial=0;
    // A bomb's blast (bombs 11 and 12: 1, the 500 kg spec; bomb 2: 2, the
    // 1000 kg spec): its remastered aftermath (docs/WEAPON-EFFECTS.md#blasts).
    std::uint8_t bomb_blast=0;
    // A cannon or laser world contact's spike, haze dome and thrown bits
    // (Effects = low and medium) are drawn on the surface, where the hit's
    // mark lies, not at the contact or where the original scattered the spike
    // (docs/MARKS-DESIGN.md#spike-on-surface). The surface is looked for from
    // `surface_from` along `surface_path` (the round's direction of travel),
    // and the effect is moved by the found point less `surface_ref`. The
    // layers of one hit share `surface_key`. Presentation only.
    bool on_surface=false;
    Vec3 surface_from{},surface_ref{};
    float surface_path[3]{};
    std::uint32_t surface_key=0;
    // A missile's blast on a wall or street (Effects = low and medium): its
    // fire layers are drawn where the original draws them, but the explosion
    // their remastered form starts (embers and the glow left in the air)
    // stands over the missile's scorch. The surface is looked for as for an
    // on_surface effect, against `surface_normal`; the renderer puts the
    // point found in `blast_at` of the copy it draws
    // (docs/MARKS-DESIGN.md#missile-scorch). Presentation only.
    bool surface_blast=false;
    Vec3 surface_normal{},blast_at{};
    // Whether blast_at is a surface that was found: its fire sinks into it. A
    // Harbinger's spherical wave: found all round the hit. Presentation only.
    bool surface_found=false;
    // A BBQ-BOMB's flame: the number of its bomb (FlightProjectile::fx_number)
    // and its own among that bomb's flames, from 0. Presentation only.
    std::uint32_t fx_shot=0,fx_flame=0;
    // A Corsair Plasma hit (WeaponFx::plasma): where the ball struck, before the
    // original scattered its puff or star; the way its sparks fly (the hull's
    // normal, or against the ball's flight on a craft); and the struck craft's
    // velocity in units per millisecond. Presentation only.
    Vec3 contact{},contact_normal{};
    std::array<float,3> contact_drift{};
    // Presentation only (docs/WEAPON-EFFECTS.md#ring, #pings, #starburst-hit, #crown): the type of the Corsair's missile whose hit
    // made this shape (a SONIC's 12 or 15), or 9 for a Starburst's hit on a wall (0: none, or another weapon's; on a wall or street contact_normal is its normal), and the part of a craft's
    // destruction crown it carries (1 a ray sheet, SHP 5092; 2 the glow, SHP 4978; 0 none) with the
    // number that the shapes of one destruction share.
    std::uint8_t hit_type=0,crown=0;
    // Presentation only: the type of the missile whose hit made this shape, whoever fired it (0 none, or type 0); and which of
    // the four glows round a craft the EPP has struck this is (1 to 4; 0 none).
    std::uint8_t missile=0,orbit_glow=0;
    std::uint32_t crown_group=0;
    // Presentation only: which of a spherical wave's shells this is (0 none, WAVE_SHELL_SIZES). A Harbinger's on a wall or
    // street has the surface it stands on in blast_at and surface_normal, with surface_blast and surface_found.
    std::uint8_t wave_shell=0;
    int frame(unsigned age) const {
        if(frames.empty())return model;
        const auto phase=(std::uint64_t(age)*cycles)%unsigned(std::max(1,duration));
        return frames[std::min(frames.size()-1,std::size_t(phase*frames.size()/unsigned(std::max(1,duration))))];
    }
    void advance(unsigned now,const SteeringTables* tables=nullptr) {
        const unsigned ticks=now-last;
        if(ticks && reset_rotation_on_advance){rotation=0;reset_rotation_on_advance=false;}
        if(ticks && use_basis && tables) {
            for(int axis:{1,0,2})basis=effect_rotate(*tables,basis,axis,
                std::int16_t(std::int16_t(angular_xyz[axis]/1024)*int(ticks)));
        }
        if(ticks && angular_velocity)rotation=std::int16_t(rotation+16*std::int16_t(angular_velocity/1024));
        if(velocity[0] || velocity[1] || velocity[2]) {
            double* axes[]={&origin.x,&origin.y,&origin.z};
            for(int k=0;k<3;++k) {
                const auto delta=std::int64_t(velocity[k])*ticks+fraction[k];
                *axes[k]+=int(delta>>8);fraction[k]=unsigned(delta)&255;
            }
        }
        if(gravity) {
            velocity[1]-=int((14*ticks)>>2);
            if(velocity[1]<-5000){velocity[1]=-5000;gravity=false;}
        }
        last=now;
    }
    int scale(unsigned age) const {
        const int elapsed=cycles>1?int((std::uint64_t(age)*cycles)%unsigned(std::max(1,duration))):int(age),delta=end_scale-start_scale;
        if(!pulse)return start_scale+delta*elapsed/std::max(1,duration);
        const int half=std::max(1,duration/2);
        return elapsed<=half ? start_scale+delta*elapsed/half : end_scale-delta*(elapsed-half)/half;
    }
    int shade(unsigned age,int channel=0) const {
        if(!fade)return 128;
        const unsigned third=duration/3;
        const unsigned base=unsigned(fade_rgb[channel]);
        const unsigned value=age<third ? base-base*age*3/(unsigned(duration)*2) :
            (base>>1)-base*(age-third)*3/(unsigned(duration)*4);
        return value<256 ? int(value) : 255;
    }
};
// The size (RemasterEffects::spawn_explosion's) of the explosion the
// remastered effects start for a fireball (SHP 4942-4956) or fire cloud
// (4957-4969) first drawn at start_scale (Q8): 1.25 times the half-width of
// the first game's sprite it is drawn as. 0 for any other shape. The marks
// size a missile's scorch from it (docs/MARKS-DESIGN.md#missile-scorch).
inline float explosion_size(int model,int start_scale) {
    constexpr float SPRITE_HALF=3323.f;
    float size=0;
    if(model>=4957 && model<=4969)size=2973.f/SPRITE_HALF;        // GpExp01_2
    else if(model>=4942 && model<=4956)size=2272.f/SPRITE_HALF;   // GpExp2
    else return 0;
    return SPRITE_HALF*size*(float(start_scale)/256.f)*1.25f;
}
template<class Random> void choose_fire_animation(MeshEffect& e,bool& alternate,Random&& effect_random) {
    // 8005d9b0 mutates the caller's table; subsequent unchanged packets
    // retain it. The two tests can switch to the alternate and back.
    if(!alternate && effect_random()<18000)alternate=true;
    if(alternate && effect_random()>18000)alternate=false;
    if(alternate) {
        e.model=4881;
        e.frames={4881,4881,4882,4882,4883,4883,4884,4884,4885,4885,4886,4887,4888,
                  4889,4890,4891,4892,4893,4894,4895,4896,4897,4898,4899,4900};
        e.rotation=std::int16_t(effect_random()*4);
    }
}
inline unsigned effect_frame(unsigned age_ms,unsigned frames,unsigned duration_ms) {
    return std::min(frames-1,age_ms*frames/std::max(1u,duration_ms));
}
// MAING800653cc: the eleven secondary particles used by ordinary EPP
// wall contacts (family0) and aircraft destruction (family1).
inline void impact_sparks(std::vector<MeshEffect>& effects,Vec3 origin,
                          std::array<int,3> drift,int family,unsigned now,unsigned& random,bool space=false,unsigned other_budgeted=0) {
    if(family<0 || family>1)return;
    static constexpr int ranges[11][3]={{4000,5000,4000},{8000,6000,3000},
        {5000,5000,4000},{4000,5000,4000},{4000,7000,6000},{4000,5000,6000},
        {4000,4000,4000},{6000,4000,4000},{5000,4000,4000},{4000,3000,4000},
        {4000,4000,2000}};
    static constexpr int offsets[11][3]={{-2000,0,-2000},{-4000,0,-6000},
        {-3000,0,-2000},{-2000,0,-2000},{-2000,0,-1000},{-2000,0,-4000},
        {-2000,0,-2000},{-3000,0,-2000},{-3000,0,-2000},{-2000,0,-2000},
        {-2000,0,-1000}};
    unsigned count=other_budgeted+std::count_if(effects.begin(),effects.end(),[](const MeshEffect& e){return e.budgeted;});
    for(int i=0;i<11;++i) {
        MeshEffect e;e.origin=origin;e.start=e.last=now;e.delay=200;e.gravity=!space;e.budgeted=true;
        e.model=i<6?(family?5023:5053):(family?4987:4983);
        e.duration=i<6?(family?1500:1000):(family?1400:900);
        e.start_scale=i<6?64:(family?44:376);e.end_scale=4;
        for(int k=0;k<3;++k) {
            random=random*12345u+1u;
            e.velocity[k]=int(random&32767)%ranges[i][k]+offsets[i][k]+drift[k];
        }
        e.velocity[1]+=family*1000;
        if(count<35){effects.push_back(e);++count;}
    }
}
// EPP maintenance8007fb90. The Super EPP branches use the two original
// 25-frame fire tables, with special-sheet scale bounds from8005e7dc.
inline void epp_trail_effects(std::vector<MeshEffect>& effects,Vec3 origin,
                             std::array<int,3> velocity,int type,unsigned now,unsigned& random) {
    if(type<0 || (type>1 && type<10))return;
    const bool special=type!=0,reflected=type>=10;
    for(int layer=0;layer<2;++layer) {
        MeshEffect e;e.origin=origin;e.model=special?(reflected?3067:3087):4983;
        e.cycles=reflected?3:1;e.duration=(layer?650:300)*e.cycles;
        e.start_scale=special?(reflected?192:64):128;
        const int lower=layer?2:special?(reflected?144:48):96;
        e.end_scale=special?e.start_scale-((e.start_scale>>5)-(lower>>5)):lower;
        e.start=e.last=now;
        for(int k=0;k<3;++k) {
            random=random*12345u+1u;
            e.velocity[k]=velocity[k]/(special?10:3)+int(random&32767)%(reflected?400:2000)-(reflected?200:1000);
        }
        if(type==1)e.velocity[1]+=3000;
        if(special) {
            // First five authored shapes are repeated, then fifteen unique frames.
            for(int frame=0;frame<25;++frame)e.frames.push_back(e.model+(frame<10?frame/2:frame-5));
            random=random*12345u+1u;
            e.rotation=int((random&32767)*4);
        }
        effects.push_back(e);
    }
}
inline void epp_contact_effects(std::vector<MeshEffect>& effects,const FlightImpact& hit,unsigned now,unsigned& random,bool space=false) {
    if(hit.weapon!=FlightWeapon::epp || hit.type!=0 || hit.expired)return;
    auto angle=[&] {random=random*12345u+1u;return int((random&32767)*4);};
    auto add=[&](int model,int duration,int from,int to,bool pulse,bool fade,int spin) {
        effects.push_back({hit.position,model,duration,from,to,now,pulse,fade,spin?angle():0,0,model==5092?Vec3{}:hit.normal});
        effects.back().last=now;effects.back().angular_velocity=spin*64;
    };
    if(hit.actor_id>=0) {
        // Actor contact 8008082c: two independently rotating electric bursts.
        add(5092,200,256,204,false,true,320);
        add(5092,300,384,204,false,true,-320);
    } else {
        // World contact 80080438: electric burst, contraction and pulse ring.
        add(5092,300,384,204,false,true,320);
        add(4977,700,1356,4,false,false,0);
        add(4974,350,4,1356,true,false,0);
        impact_sparks(effects,hit.position,{},0,now,random,space);
    }
}
inline void update_mesh_effects(std::vector<MeshEffect>& effects,unsigned now,const SteeringTables* tables=nullptr) {
    effects.erase(std::remove_if(effects.begin(),effects.end(),[&](const MeshEffect& e){
        return e.orbit_actor>=0 ? now-e.start>unsigned(e.duration+e.delay) : now-e.start>=unsigned(e.duration+e.delay);
    }),effects.end());
    for(auto& effect:effects)effect.advance(now,tables);
}
}
