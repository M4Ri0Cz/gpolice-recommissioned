#pragma once
// Three parts of the original's firing that the port lacked until 23 December 2026 (docs/WEAPON-EFFECTS.md#restored):
// the puff of light at the player's launches, the flame of the Raptor's cannon and the shell casings. They are the
// original's own shapes, drawn at every [Graphics] Effects level; at low and medium the puff becomes a remastered
// form (WeaponFx::launch, remaster_effects.cpp), and at medium the flame lights what is near. Presentation only: they have a random
// sequence and serials of their own and take no place in the original's pool of 35, so the simulation, a replay and
// every other effect stay exactly as they were. All of it steps once a field, on the original's clock.
#include "armament.hpp"
#include "effects.hpp"
#include "hierarchy.hpp"
#include "player_jets.hpp"
#include "steering.hpp"
#include "vehicle_raptor.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
namespace woj::mission {
struct RestoredEffects {
    unsigned random=1,turn_random=1;           // the original's draws in its own order; the rolls and the fire's table apart
    std::uint32_t serial=0x80000000u;          // far from fx_serial's, whose forms stay as they were
    // The Raptor's cannon: a shot shows its flame one field later (GAMERAPP 801219c8, 80121db8).
    bool fired=false,burnt=false,alternate=false;
    unsigned last_fire=0;
    Vec3 muzzle{},axis{};                      // where it burns and along what
    std::uint32_t flames=0;                    // how many shots have shown it
    PlayerJets jets;                           // the Havoc's and Venom's cannon flash and engines
};
constexpr unsigned RAPTOR_SMOKE_CLOCKS=500;    // its smoke goes on this long after a shot

// Which launches call the original's puff (MAING 80064dd8). Havoc and Venom: every missile and falling bomb and the
// BBQ-BOMB (GAMEGYRO 801140e4, 8011475c, 8011548c and the rails). Raptor: every missile but type 17. Corsair: every
// missile. Never a cannon, a laser, an EPP's ball, the Corsair's mine or anything the Rhino fires.
inline bool launch_puff_shown(PlayerVehicle vehicle,WeaponEffect effect,int type) {
    switch(vehicle) {
    case PlayerVehicle::havoc:case PlayerVehicle::venom:
        return effect==WeaponEffect::missile || effect==WeaponEffect::bomb || (effect==WeaponEffect::epp && type==1);
    case PlayerVehicle::raptor:return effect==WeaponEffect::missile && type!=17;
    case PlayerVehicle::corsair:return effect==WeaponEffect::missile;
    default:return false;
    }
}
// MAING 80064dd8: SHP 4978 from 124 to 2 in 120 clocks at the muzzle. It takes half the muzzle node's own velocity,
// which is 0 on every craft of the player's, so the puff stands still in the world.
inline void launch_puff(std::vector<MeshEffect>& effects,RestoredEffects& state,Vec3 muzzle,unsigned clock) {
    MeshEffect e;e.origin=muzzle;e.model=4978;e.duration=120;e.start_scale=124;e.end_scale=2;e.start=e.last=clock;
    e.weapon_fx=WeaponFx::launch;e.fx_serial=++state.serial;effects.push_back(e);
}
// The shell casing of the Havoc's, Venom's and Rhino's cannon (GAMEGYRO 801133f4 and 801139c0, GAME 80123cd4): SHP 4980
// for 650 clocks from the gun's own node, to the right and up, with the craft's velocity. It is thrown in a pose
// of three random turns, which it keeps, and falls in the city. The Rhino throws a second one to the left.
inline void shell_casings(std::vector<MeshEffect>& effects,RestoredEffects& state,PlayerVehicle vehicle,Vec3 muzzle,
                          const steering::Matrix& pose,steering::Vector velocity,const SteeringTables& tables,unsigned clock,bool space) {
    if(vehicle!=PlayerVehicle::havoc && vehicle!=PlayerVehicle::venom && vehicle!=PlayerVehicle::rhino)return;
    auto random=[&] {return steering::next_random(state.random);};
    const int across=350+random()%100,up=4*(15+random()%150);
    const int roll=random()%12000,pitch=random()%12000,yaw=random()%12000;
    MeshEffect e;e.origin=muzzle;e.model=4980;e.duration=650;e.start=e.last=clock;
    e.gravity=!space;e.solid=e.use_basis=true;e.basis=steering::euler(tables,roll,pitch,yaw);
    auto part=[&](int row,int k,int speed) {return int((std::int64_t(pose[row*3+k])*speed)>>14);};
    for(int k=0;k<3;++k)e.velocity[k]=velocity[k]+part(0,k,across)+part(1,k,up);
    effects.push_back(e);
    if(vehicle!=PlayerVehicle::rhino)return;
    // 80124000 subtracts the upward part of X where Y and Z add it.
    for(int k=0;k<3;++k)e.velocity[k]=velocity[k]+part(0,k,-across)+(k?1:-1)*part(1,k,up);
    effects.push_back(e);
}

// Where the Raptor's flame hangs: its right gun (GAMERAPT 801106dc keeps HRC node 0x100dd at +240, GAMERAPP 80121aa4 hands it over),
// a part of the upper body that bends, sinks and rises. The weapon mounts are the same node at rest, where the port starts every shot.
// The pose is the drawn one (Renderer::actor_mesh). False if the hierarchy has no such node.
constexpr std::uint32_t RAPTOR_GUN_NODE=0x100dd;
inline bool raptor_gun(const std::vector<HierarchyNode>& hierarchy,const RaptorMotion& raptor,const SteeringTables& tables,Vec3 at,
                       Vec3& muzzle,steering::Matrix& pose) {
    auto nodes=hierarchy;
    auto rotations=raptor.local_rotations(tables);
    const auto& drawn=raptor.rendered_pose;
    const auto positions=drawn.positions.empty()?raptor.standing_positions(tables):drawn.positions;
    for(auto& node:nodes)if(const auto found=positions.find(node.name);found!=positions.end())node.position=found->second;
    for(const auto& [name,turn]:drawn.rotations.empty()?raptor.standing_rotations(tables):drawn.rotations)rotations[name]=turn;
    const auto poses=hierarchy_pose(nodes,rotations);
    const auto gun=poses.find(RAPTOR_GUN_NODE);
    if(gun==poses.end())return false;
    const auto body=raptor.body(tables);
    double place[3]{};
    for(int c=0;c<3;++c)for(int k=0;k<3;++k)place[c]+=double(gun->second.position[k])*body[k*3+c]/16384.;
    muzzle={at.x+place[0],at.y+place[1],at.z+place[2]};
    for(int row=0;row<3;++row)for(int c=0;c<3;++c) {
        std::int64_t sum=0;
        for(int k=0;k<3;++k)sum+=std::int64_t(gun->second.basis[row*3+k])*body[k*3+c];
        pose[row*3+c]=std::int16_t(sum>>14);
    }
    return true;
}

// The Raptor's cannon, once a field (GAMERAPP 801219c8). On the field after a shot MAING 80064ec0 puts eight
// sprites along the barrel, each for that field alone; on the others smoke rises at the muzzle (800651c4) until
// RAPTOR_SMOKE_CLOCKS after the last shot. shot: the cannon fires on this field, so that its flame comes on the next.
inline void raptor_flame(std::vector<MeshEffect>& effects,RestoredEffects& state,Vec3 muzzle,const steering::Matrix& pose,
                         bool shot,unsigned clock) {
    auto random=[&] {return steering::next_random(state.random);};
    auto turned=[&] {return steering::next_random(state.turn_random);};
    auto along=[&](int distance) {
        auto at=[&](int k) {return double((std::int64_t(pose[6+k])*distance)>>14);};
        return Vec3{muzzle.x+at(0),muzzle.y+at(1),muzzle.z+at(2)};
    };
    auto steam=[&](Vec3 at,int duration,int from,int to) {
        MeshEffect e;e.origin=at;e.model=5012;e.duration=duration;e.start_scale=from;e.end_scale=to;e.start=e.last=clock;
        for(int i=0;i<8;++i)e.frames.push_back(5012+i);
        e.velocity={0,200,0};e.rotation=std::int16_t(turned()*4);return e;
    };
    const bool burst=state.fired;
    state.fired=shot;
    if(burst) {
        state.last_fire=clock;state.burnt=true;++state.flames;
        for(int i=0;i<8;++i) {
            const int k=8-i,first=10*k+10,last=std::max(20,10*k-10);
            const Vec3 at=along(400*i+400-random()%200);
            const bool ball=random()<8000,cloud=!ball && random()>=2000;
            const int from=first-int((std::int64_t(first)*random())>>16);
            if(!ball && !cloud){effects.push_back(steam(at,500,from,last));continue;}
            MeshEffect e;e.origin=at;e.model=ball?4942:4957;e.duration=20;e.start_scale=from;e.end_scale=last;e.start=e.last=clock;e.alpha=e.flame=true;
            for(int n=0;n<(ball?15:13);++n)e.frames.push_back(e.model+n);
            e.rotation=std::int16_t(turned()*4);
            if(ball)choose_fire_animation(e,state.alternate,turned);
            effects.push_back(e);
        }
        if(random()<4000)effects.push_back(steam(muzzle,500,80,180));
    } else if(state.burnt && clock-state.last_fire<RAPTOR_SMOKE_CLOCKS) {
        const int step=400*(random()%4)-400,back=random()%200,less=(60*random())>>16;
        auto e=steam(along(step-back),200,60-less,40);
        for(int k=0;k<3;++k)e.velocity[k]=int((std::int64_t(pose[6+k])*-400)>>14)+(k==1?1500:0);
        effects.push_back(e);
    }
    state.muzzle=muzzle;state.axis={pose[6]/16384.,pose[7]/16384.,pose[8]/16384.};
}
}
