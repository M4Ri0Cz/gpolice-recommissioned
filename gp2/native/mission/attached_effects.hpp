#pragma once
#include "effects.hpp"
namespace woj::mission {
// MAING80064b28 families1/2: independent three-second orbiting glows/fire.
template<class Rand> MeshEffect epp_orbit_effect(int actor,Vec3 origin,int radius,
    unsigned now,int pitch,Rand&& random,bool super=false) {
        MeshEffect e;e.origin=origin;e.model=4978;e.start_scale=e.end_scale=300;
        e.start=e.last=e.orbit_last=now;e.duration=3000;e.orbit_actor=actor;e.orbit_radius=super?radius/4:radius;
        e.orbit_angles={pitch,0,0};
        e.orbit_rates[0]=int(random()%2000)/1024;
        e.orbit_rates[2]=int(random()%2000)/1024;
        e.orbit_rates[1]=(-82768-int(random()%52768))/1024;
        if(super) {
            // The source effect constructor chooses between its two fire
            // sheets before configuring the separate three-second deadline.
            const bool alternate=random()<18001;
            for(int k=0;k<(alternate?25:15);++k)
                e.orbit_frames.push_back(alternate?4881+(k<10?k/2:k-5):4942+k);
            e.model=0;e.alpha=true;e.orbit_period=1000;e.orbit_blank=pitch/32+1;
        }
        e.use_basis=true;e.basis={16384,0,0,0,16384,0,0,0,16384};
        return e;
}
template<class Rand> void epp_orbit_effects(std::vector<MeshEffect>& effects,int actor,
    Vec3 origin,int radius,unsigned now,Rand&& random,bool super=false) {
    if(radius<=0)return;
    std::uint8_t number=0;
    for(int pitch:{0,8192,16384,32000}) {
        effects.push_back(epp_orbit_effect(actor,origin,radius,now,pitch,random,super));
        effects.back().orbit_glow=super?0:++number;   // presentation only: a fire of the Super EPP's is not a glow
    }
}
// MAING80060f00: radius effects rotate in world axes and follow target
// translation. The target's own attitude does not rotate their orbit.
inline void advance_attached_effect(MeshEffect& e,unsigned now,Vec3 target,
                                    bool visible,const SteeringTables& tables) {
    const unsigned elapsed=now-e.orbit_last;e.orbit_last=now;
    if(!e.orbit_frames.empty()) {
        unsigned phase=(now-e.start)%unsigned(e.orbit_period+e.orbit_blank);
        if(!phase || phase>=unsigned(e.orbit_blank)) {
            if(phase>=unsigned(e.orbit_blank))phase-=e.orbit_blank;
            const auto frame=std::min(e.orbit_frames.size()-1,std::size_t(phase*e.orbit_frames.size()/unsigned(e.orbit_period)));
            e.model=e.orbit_frames[frame];
        }
    }
    Vec3 offset{};
    if(visible) {
        for(int k=0;k<3;++k)e.orbit_angles[k]=std::int16_t(e.orbit_angles[k]+int(elapsed)*e.orbit_rates[k]);
        e.basis=effect_rotate(tables,{16384,0,0,0,16384,0,0,0,16384},2,e.orbit_angles[2]);
        e.basis=effect_rotate(tables,e.basis,0,e.orbit_angles[0]);
        e.basis=effect_rotate(tables,e.basis,1,e.orbit_angles[1]);
        offset={double(int(e.basis[6])*e.orbit_radius>>14),double(int(e.basis[7])*e.orbit_radius>>14),double(int(e.basis[8])*e.orbit_radius>>14)};
    }
    e.origin={target.x+offset.x,target.y+offset.y,target.z+offset.z};
}
}
