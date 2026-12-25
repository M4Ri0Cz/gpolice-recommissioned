// Check authored joins against the exact streams opened by the custom-map player.
// Input rows give region, lane centre (world units), road level, heading and length.
#pragma once
#include "collision.hpp"
#include "steering.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
inline int probe_connections(const std::filesystem::path& package) {
    const auto tables=load_steering_tables(package/"steering.bin");
    const auto colliders=load_collision(package/"collision.bin");
    constexpr int dx[]={0,1,0,-1},dz[]={1,0,-1,0};
    int region,x,y,z,h,steps;
    while(std::cin>>region>>x>>y>>z>>h>>steps) {
        if(region<0 || std::size_t(region)>=tables.roads.regions.size() ||
           std::size_t(region)>=colliders.regions.size() || x<0 || x>=8192000 || z<0 || z>=8192000 ||
           y < -500000 || y>500000 || h<0 || h>3 || steps<1 || steps>256)
            throw std::runtime_error("Invalid GPed road sample");
        RoadDriver car;
        RoadMap::Point start{x,y+1536,z};
        const RoadMap::Point target{x+dx[h]*4096*steps,y+1536,z+dz[h]*4096*steps};
        const char* result="clear";
        if(!car.begin(tables.roads,region,start,h*16384,4000,1536,0))
            result="junction or no straight lane";
        else if(std::abs(car.position[1]-start[1])>256) result="start height mismatch";
        else for(int i=0;i<steps;++i) {
            const auto before=car.position;
            if(!car.plan(tables,region,target,4000,false)) {result="lane ends";break;}
            if(car.heading!=h) {result="turn needs review";break;}
            car.advance_clock(car.previous_clock+car.interval);
            auto velocity=car.position;
            auto origin=before;
            for(int j=0;j<3;++j) {
                velocity[j]=(velocity[j]-before[j])*4;
                origin[j]*=256;
            }
            const auto travel=colliders.sweep(region,origin,velocity,64,{900*256,768*256,900*256},false);
            if(travel.tick<=64) {result="blocked";break;}
            const auto support=colliders.sweep(region,origin,{0,-256,0},3072,{384*256,128*256,384*256},false);
            if(support.tick>3072) {result="missing support";break;}
            if(std::abs(car.position[1]-before[1])>1152) {result="step";break;}
            if(std::abs(car.position[h&1?0:2]-before[h&1?0:2])<3900) {result="lane change needs review";break;}
        }
        std::cout<<result<<'\n';
    }
    return 0;
}
}
