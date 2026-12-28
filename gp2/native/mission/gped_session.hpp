#pragma once

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <cstdlib>
#ifdef _WIN32
#include "platform/windows_host_file.hpp"
#endif

namespace woj::mission {
inline int player_capabilities(bool custom) {
#if defined(__x86_64__)
    constexpr auto arch="x86_64";
#elif defined(__i386__)
    constexpr auto arch="i686";
#elif defined(__aarch64__)
    constexpr auto arch="aarch64";
#else
    constexpr auto arch="unknown";
#endif
#ifdef _WIN32
    constexpr int live=0;
#else
    const int live=custom?1:0;
#endif
    // Flight protocol stays compatible with the Stage 2 editor.
    std::cout << "{\"protocol\":1,\"player\":\"" << (custom?"custom":"gp2")
              << "\",\"arch\":\"" << arch
              << "\",\"rules\":2,\"graphics\":1,\"terrain\":3,\"seams\":1,"
                 "\"stills\":" << (custom?1:0) << ",\"preview\":" << live << ",\"worlds\":[\"City\",\"Orbital\"],\"environments\":1}\n";
    return 0;
}

inline std::string check_gped_session(const std::filesystem::path& assets,
                                      const std::filesystem::path& ini) {
    namespace fs=std::filesystem;
    const auto root=assets.parent_path();
    auto matches=[](const char* key,const fs::path& expected) {
#ifdef _WIN32
        const std::string name(key);
        const auto value=gp::host::environment_path(std::wstring(name.begin(),name.end()).c_str());
        return value && *value==expected;
#else
        auto value=std::getenv(key);
        return value && fs::path(value)==expected;
#endif
    };
    if(!assets.is_absolute() || assets!=root/"mission" || !fs::is_directory(assets) || fs::canonical(assets)!=assets ||
       ini!=root/"home/config/GPoliceWOJ.ini" || !fs::is_regular_file(ini) || fs::canonical(ini)!=ini ||
       !matches("HOME",root/"home") || !matches("XDG_CONFIG_HOME",ini.parent_path()) ||
       !matches("XDG_DATA_HOME",root/"home/data") || !matches("WOJ_CONFIG",ini))
        throw std::runtime_error("Expected a private GPed mission and configuration. Start again with F5.");
    for(auto name:{"custom-map.txt","custom-graphics.txt","custom-hud.txt","mission.txt","world.bin","gped-session.txt"}) {
        const auto file=assets/name;
        if(!fs::is_regular_file(file) || fs::is_symlink(file))
            throw std::runtime_error(std::string("Missing or unsafe ")+name+". Rebuild the map with F5.");
    }
    std::ifstream in(assets/"gped-session.txt");
    int protocol=0,version=0;
    std::string kind,id,extra;
    if(!(in>>protocol>>version>>kind>>id) || in>>extra || protocol!=1 ||
       (version!=2 && version!=3) || (kind!="City" && !(kind=="Orbital" && version==2)) ||
       id!="primary" || fs::exists(assets/"cinematic") || fs::exists(assets/"attract"))
        throw std::runtime_error("Invalid or outdated GPed session. Rebuild with a matching editor.");
    return kind;
}
}
