// woj-remaster-effects-check: the remastered sparks and embers fall in the
// city and not in space (docs/WEAPON-EFFECTS.md#space), with the same drag.
#include "../remaster_effects.hpp"
#include <cmath>
#include <iostream>
#include <string>
using woj::mission::RemasterEffects;
namespace {
int failures=0,checks=0;
void expect(bool ok,const std::string& what) {++checks;if(!ok){++failures;std::cerr<<"FAIL: "<<what<<'\n';}}
}
int main() {
    const double origin[3]={1000,2000,3000};
    // A blast's ember and a cannon hit's spark, from spawn_explosion and spawn_impact.
    struct Case {const char* name;float vel[3],gravity,drag;} cases[]={
        {"ember",{2.f,1.5f,-1.f},2600*2.2e-6f,900},
        {"spark",{-3.f,4.f,2.f},3600*1.6e-5f,600},
        {"still",{0,0,0},.016f,2500}};
    for(const auto& c:cases) {
        for(double age:{0.,100.,500.,1500.}) {
            double city[3],space[3];float vc[3],vs[3];
            RemasterEffects::particle_path(origin,c.vel,c.gravity,c.drag,false,age,city,vc);
            RemasterEffects::particle_path(origin,c.vel,c.gravity,c.drag,true,age,space,vs);
            const std::string at=std::string(c.name)+" at "+std::to_string(int(age))+" ms";
            // Across: the same drag in both.
            expect(city[0]==space[0] && city[2]==space[2] && vc[0]==vs[0] && vc[2]==vs[2],at+": the same path across");
            // Up and down: drag alone in space, so it ends where its own speed carries it.
            const double decay=std::exp(-age/c.drag),coast=origin[1]+c.vel[1]*c.drag*(1-decay);
            expect(std::fabs(space[1]-coast)<1e-6*std::max(1.,std::fabs(coast)),at+": no fall in space");
            expect(std::fabs(vs[1]-c.vel[1]*decay)<1e-6,at+": its upward speed only decays in space");
            if(age>0)expect(city[1]<space[1] && vc[1]<vs[1],at+": it falls in the city");
            else expect(city[1]==space[1],at+": both start at the origin");
        }
    }
    // A still particle stays put in space and sinks in the city.
    double pos[3];float vel[3];
    RemasterEffects::particle_path(origin,cases[2].vel,cases[2].gravity,cases[2].drag,true,2000,pos,vel);
    expect(pos[0]==origin[0] && pos[1]==origin[1] && pos[2]==origin[2],"a still particle stays put in space");
    RemasterEffects::particle_path(origin,cases[2].vel,cases[2].gravity,cases[2].drag,false,2000,pos,vel);
    expect(pos[1]<origin[1]-1,"a still particle sinks in the city");
    std::cout<<(checks-failures)<<" of "<<checks<<" remastered effects checks passed\n";
    return failures?1:0;
}
