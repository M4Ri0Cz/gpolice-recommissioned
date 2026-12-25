#pragma once
#include "scenario.hpp"
#include <filesystem>
#include <string>

namespace woj::mission {
struct MissionFiles {
    std::string title;
    int custom_required = -1; // -1 keeps the original campaign rules
    bool gp1_hud = false;
    bool cinematic = false;
    int cinematic_mood = 0;
    std::vector<std::string> weapon_names;
    Scenario::Bytes script, objectives;
    Scenario::Profiles profiles;
};
MissionFiles load_mission_files(const std::filesystem::path& dir);
}
