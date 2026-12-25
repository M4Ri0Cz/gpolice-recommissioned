#pragma once
#include "effects.hpp"
#include <cmath>
namespace woj::mission {
// MAING8008bc8c and8008c3b4; original contact cores and the four
// player-owned world sparks. Sprite/mesh orientation follows each SHP flag.
template<class Random> void laser_contact_effects(std::vector<MeshEffect>& effects,const FlightImpact& hit,
    unsigned now,bool player,const steering::Matrix& normal_basis,Random&& random,const SteeringTables* tables=nullptr) {
    if(hit.weapon!=FlightWeapon::laser || hit.expired)return;
    const int glow=hit.type==10?4973:hit.type==12?4975:(hit.type==16 || hit.type==24)?4977:0;
    if(!glow)return;
    auto add=[&](int model,int duration,int from,int to) -> MeshEffect& {
        MeshEffect e;e.origin=hit.position;e.model=model;e.duration=duration;e.start_scale=from;e.end_scale=to;e.start=e.last=now;
        effects.push_back(e);return effects.back();
    };
    if(hit.actor_id>=0) {
        Vec3 normal{};const double length=std::sqrt(hit.velocity.x*hit.velocity.x+hit.velocity.y*hit.velocity.y+hit.velocity.z*hit.velocity.z);
        if(length)normal={-hit.velocity.x/length,-hit.velocity.y/length,-hit.velocity.z/length};
        add(5021,300,400,4).normal=normal;
        add(glow,400,800,4).normal=normal;
        return;
    }
    add(glow,1600,1100,8).normal=hit.normal;
    const int angle=std::int16_t(int(random()%65536)-32768);
    auto& cone=add(5020,300,400,4);cone.use_basis=true;
    // Presentation only: the original draws the cone by its basis, whose
    // axis on the street points into it. The remastered spike and its scar
    // stand on the surface's own normal, as a cannon hit's do (render.cpp).
    cone.normal=hit.normal;
    for(int i=0;i<3;++i)for(int j=0;j<3;++j)cone.basis[i*3+j]=normal_basis[j*3+i];
    if(tables)cone.basis=effect_rotate(*tables,cone.basis,2,angle);
    if(!player)return;
    static constexpr int ranges[4][3]={{4000,4000,4000},{8000,6000,3000},{5000,4000,4000},{4000,5000,4000}};
    static constexpr int offsets[4][3]={{-2000,0,-2000},{-4000,0,-6000},{-3000,0,-2000},{-2000,0,-2000}};
    unsigned count=std::count_if(effects.begin(),effects.end(),[](const MeshEffect& e){return e.budgeted;});
    for(int i=0;i<4;++i) {
        MeshEffect e;e.origin=hit.position;e.model=5023;e.duration=600;e.start_scale=96;e.end_scale=16;e.start=e.last=now;e.budgeted=true;
        for(int k=0;k<3;++k)e.velocity[k]=int(random())%ranges[i][k]+offsets[i][k];
        if(count<35){effects.push_back(e);++count;}
    }
}
}
