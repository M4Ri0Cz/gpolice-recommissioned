#pragma once
#include "effects.hpp"
#include "steering.hpp"
#include "smoke_effects.hpp"
namespace woj::mission {
// Descriptor-level copies of MAING's common blast and missile contact cores.
// Rand is injectable so these constants/motion can be checked against the
// original callbacks without depending on the game's global RNG schedule.
template<class Rand> void explosive_contact_effects(std::vector<MeshEffect>& effects,
    const FlightImpact& hit,unsigned now,const steering::Matrix& basis,Rand&& random,const SteeringTables* tables=nullptr,bool space=false) {
    const bool bomb=hit.weapon==FlightWeapon::bomb;
    if((!bomb && hit.weapon!=FlightWeapon::missile && hit.weapon!=FlightWeapon::seeker) || hit.expired || hit.pulse)return;
    const bool actor=hit.actor_id>=0;
    MeshEffect rejected;
    auto add=[&](int model,int count,int duration,int delay,int from,int to,bool budget=false)->MeshEffect& {
        MeshEffect e;e.origin=hit.position;e.model=model;e.duration=duration;e.delay=delay;
        e.start_scale=from;e.end_scale=to;e.start=e.last=now;
        if(count>1)for(int k=0;k<count;++k)e.frames.push_back(model+k);
        e.alpha=model>=4942 && model<=4969;e.budgeted=budget;
        if(budget && std::count_if(effects.begin(),effects.end(),[](const MeshEffect& x){return x.budgeted;})>=35) {
            rejected=e;rejected.model=0;return rejected;
        }
        effects.push_back(e);return effects.back();
    };
    // MAING800645d0: delayed fire, plus a delayed glow for positive
    // clock arguments. Shell helpers pass a negative clock to omit the glow.
    auto smoke=[&](bool glow,int rise=0) {
        add(4942,15,900,100,356,556,true).velocity={0,rise,0};
        if(glow)add(4978,1,800,100,1100,4,true).velocity={0,rise,0};
    };
    if(!bomb && hit.type==17 && hit.age_clock<200) {
        if(!actor)smoke(true,1000);
        return;
    }
    // MAING80096bac/8009756c checks the prior urban/orbital drawable flag.
    // The unarmed type17 wall smoke above precedes that check in the source.
    // Detached trails are handled independently of this contact descriptor.
    if(!bomb && !hit.presentation_visible)return;
    auto velocity=[&](int x,int y,int z) {
        std::array<int,3> v{};
        for(int k=0;k<3;++k)v[k]=((int(basis[k])*x)>>14)+((int(basis[k+3])*y)>>14)+((int(basis[k+6])*z)>>14);
        return v;
    };
    auto spin=[&](MeshEffect& e) {const int a=std::int16_t(random());e.rotation=std::int16_t(a*4);e.angular_velocity=std::int16_t(a*4);};
    auto sparks=[&](int model,int duration,int size) {
        static constexpr int ranges[5][3]={{4000,4000,4000},{6000,4000,4000},{5000,4000,4000},{4000,3000,4000},{4000,4000,2000}};
        static constexpr int offsets[5][3]={{-2000,0,-2000},{-3000,0,-2000},{-3000,0,-2000},{-2000,0,-2000},{-2000,0,-1000}};
        unsigned count=std::count_if(effects.begin(),effects.end(),[](const MeshEffect& e){return e.budgeted;});
        for(int i=0;i<5;++i) {
            MeshEffect e;e.origin=hit.position;e.model=model;e.duration=duration;e.delay=200;e.start_scale=size;e.end_scale=4;
            e.start=e.last=now;e.gravity=!space;e.budgeted=true;
            for(int k=0;k<3;++k)e.velocity[k]=int(random())%ranges[i][k]+offsets[i][k];
            if(count<35){effects.push_back(e);++count;}
        }
    };
    auto shell_blast=[&](bool extended) {
        for(int k=0;k<2;++k){auto& e=add(4977,1,700,0,400,2500);e.fade=true;e.fade_rgb={240,240,240};e.normal=hit.normal;}
        smoke(false);
        auto pose=basis;
        if(actor)pose={16384,0,0,0,16384,0,0,0,16384};
        if(tables && actor)pose=effect_rotate(*tables,pose,0,-16384);
        if(tables && !extended)pose=effect_rotate(*tables,pose,0,-16384);
        const int divisor=extended?5:4;
        static constexpr int colours[3][3]={{70,70,70},{110,80,15},{200,120,50}};
        MeshEffect final;
        for(int k=0;k<3;++k) {
            auto& e=add(extended?3653:3506,1,1000,0,60,WAVE_SHELL_SIZES[k]/divisor);
            e.fade=true;e.fade_rgb={colours[k][0],colours[k][1],colours[k][2]};e.use_basis=true;e.basis=pose;
            if(k<2)e.angular_xyz[2]=k?40480:80480;
            else e.angular_xyz[extended?2:0]=extended?-40480:40480;
            e.wave_shell=k==2 && !actor?WAVE_TWICE:std::uint8_t(k+1);
            if(!actor && !extended){e.surface_from=hit.position;e.surface_normal=hit.normal;}
            final=e;
        }
        sparks(4987,1500,84);
        // World callback emits its final descriptor again after adding the
        // collision-only damage volume; actor callback does not.
        final.wave_shell=WAVE_SECOND;
        if(!actor)effects.push_back(final);
    };
    auto common=[&](bool column) {
        auto& first=add(4957,13,1000+(random()&200),0,256,1012,true);
        if(!column && first.model)first.rotation=std::int16_t(random()*4);
        auto& core=add(4942,15,1112,random()%50,456,1056,true);
        if(!column)spin(core);
        static constexpr int diagonals[4][2]={{1200,1200},{-1200,-1200},{-1200,1200},{1200,-1200}};
        int life=964;
        for(int k=0;k<4;++k) {
            auto& puff=add(4942,15,life,150,356,412,true);puff.velocity=velocity(diagonals[k][0],diagonals[k][1],0);
            if(!column) {
                spin(puff);const auto motion=puff;life-=life/5;
                auto& glow=add(4978,1,life,150,356,412,true);glow.velocity=motion.velocity;
                glow.rotation=motion.rotation;glow.angular_velocity=motion.angular_velocity;
                if(k==0) {auto& center=add(4978,1,life,150,356,412,true);center.rotation=motion.rotation;center.angular_velocity=motion.angular_velocity;}
            }
        }
        if(column)for(int k=0;k<5;++k) {
            auto& e=add(4942,15,1064,50+100*k,412,156,true);e.velocity=velocity(0,0,500*(k+1));
        }
        auto& glow=add(4972,1,1100,0,1100,4);glow.normal=hit.normal;
    };
    if(bomb) {if(hit.type>=10 && hit.type<=12)common(!actor && hit.type==11);return;}
    if(actor) {
        add(4957,13,800,0,164,264+random()%200);
        add(4978,1,300,0,764,2);
        add(4942,15,900,100,196,196);
        add(5092,1,200,0,568,4);
        if(hit.type==1 || hit.type==7 || hit.type==11 || hit.type==13 || hit.type==19)sparks(4981,900,44);
        if(hit.type==3 || hit.type==6 || hit.type==16)sparks(4993,900,44);
        if(hit.type==10 || hit.type==14)sparks(4982,900,44);
        if(hit.type==17 || hit.type==18)shell_blast(false);
        if(hit.type==12) {
            auto& e=add(4977,1,500,0,2500,16);e.normal=hit.normal;
            smoke(true);
            auto& glow=add(4902,1,750,0,16,7500);glow.fade=true;glow.fade_rgb={110,110,110};
        }
        if(hit.type==15)smoke(true);
        return;
    }
    if(hit.type==1 || hit.type==11 || hit.type==13 || hit.type==19) {common(false);return;}
    if(hit.type==7) {
        if(tables) {
            auto incoming=hit.launch_pose;
            if(std::all_of(incoming.begin(),incoming.end(),[](int v){return v==0;}))
                incoming=steering::direction_basis(*tables,{int(hit.velocity.x),int(hit.velocity.y),int(hit.velocity.z)});
            type7_contact_effects(effects,hit.position,basis,incoming,now,*tables,space,random);
        }
        return;
    }
    if(hit.type!=12 && hit.type!=15) {
        add(4942,15,900,100,356,556);
        auto& flash=add(5092,1,300,0,384,4);
        flash.rotation=std::int16_t(random());flash.angular_velocity=40000-int(random())%80000;
    }
    if(hit.type==15)smoke(true);
    if(hit.type==12) {
        add(4977,1,500,0,2500,16).normal=hit.normal;
        smoke(true);
        for(int k=0;k<2;++k){auto& e=add(4902,1,750,0,16,7500);e.fade=true;e.fade_rgb={110,110,110};}
    } else if(hit.type==17 || hit.type==18) {
        shell_blast(hit.type==18);
    } else {
        const bool warm=hit.type==3 || hit.type==5 || hit.type==6 || hit.type==10 || hit.type==14 || hit.type==16;
        const int model=hit.type==9?4977:warm?4972:5092;
        const int size=hit.type==9?1200:(hit.type==10 || hit.type==14)?1300:warm?1100:384;
        add(model,1,warm || hit.type==9?800:300,0,size,4).normal=hit.normal;
    }
}
}
