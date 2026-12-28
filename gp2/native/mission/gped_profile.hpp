#pragma once
#include "view_depth.hpp"
#include <filesystem>
#include <iostream>
#include <fstream>

namespace woj::mission {
struct MapProfile {
    ViewRange range;
    int step, flare;
};
inline MapProfile map_profile(const std::filesystem::path& assets,const display::Settings& settings) {
    namespace fs=std::filesystem;
    auto range_for_play=view_range(settings);
    int animation_step=1, flare=0;
    if(fs::exists(assets/"custom-map.txt") && fs::exists(assets/"custom-graphics.txt")) {
        std::ifstream profile(assets/"custom-graphics.txt");
        int distance=0;
        if(!(profile>>distance>>animation_step>>flare) || (distance && (distance<50000 || distance>8388608)) ||
           (animation_step!=1 && animation_step!=2 && animation_step!=4 && animation_step!=0) ||
           (flare!=0 && flare!=1))
            throw std::runtime_error("Invalid GPed graphics settings");
        if(distance && !range_for_play.unlocked)range_for_play=view_range(distance);
        std::cerr<<"[graphics] GPed animation step "<<animation_step<<", lens flare "<<flare<<'\n';
    }
    return {range_for_play,animation_step,flare};
}
int live_preview(int argc,char** argv);
}
