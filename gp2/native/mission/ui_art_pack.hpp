#pragma once
#include <SDL.h>
#ifdef _WIN32
#include "platform/windows_child.hpp"
#endif
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string_view>
#include <vector>

namespace woj::mission::ui_art {
inline std::filesystem::path installed_pack(const std::filesystem::path& menu,const char* pack) {
    // Self-contained menu imports can carry the install. The launcher normally
    // uses a shared private UI cache, alongside native-menu and native-mission.
    std::error_code ec;
    if(!menu.empty() && std::filesystem::is_directory(menu/pack,ec))return menu/pack;
    if(menu.parent_path().filename()=="native-menu") {
        const auto sibling=menu.parent_path().parent_path()/"ui"/pack;
        if(std::filesystem::is_directory(sibling,ec))return sibling;
    }
#ifdef _WIN32
    if(const auto launcher=gp::host::environment_path(L"WOJ_LAUNCHER")) {
        const auto root=launcher->parent_path();
        if(root.is_absolute())return root/".local/ui"/pack;
    }
    const auto executable=gp::host::executable_path();
    if(executable.empty())return {};
    return executable.parent_path()/"../.local/ui"/pack;
#else
    if(const auto launcher=SDL_getenv("WOJ_LAUNCHER")) {
        const auto root=std::filesystem::path(launcher).parent_path();
        if(root.is_absolute())return root/".local/ui"/pack;
    }
    std::unique_ptr<char,decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
    if(!base)return {};
    return std::filesystem::path(base.get())/"../.local/ui"/pack;
#endif
}

inline std::vector<unsigned char> read_plane(const std::filesystem::path& path,int id,int level,int base_width,int base_height,std::string_view signature) {
    std::ifstream in(path,std::ios::binary | std::ios::ate);
    std::streamoff size=12, offset=12;
    for(int i=0;i<=6;++i) {
        const auto length=4+std::streamoff(base_width<<i)*(base_height<<i)*3;
        size+=length;
        if(i<level)offset+=length;
    }
    if(in.tellg()!=size)return {};
    in.seekg(0);
    std::array<char,8> magic{};
    std::uint32_t stored_id=0,crc=0;
    in.read(magic.data(),magic.size());
    in.read(reinterpret_cast<char*>(&stored_id),4);
    if(!in || std::string_view(magic.data(),8)!=signature || stored_id!=unsigned(id))return {};
    in.seekg(offset);
    in.read(reinterpret_cast<char*>(&crc),4);
    std::vector<unsigned char> pixels(std::size_t(base_width<<level)*(base_height<<level)*3);
    in.read(reinterpret_cast<char*>(pixels.data()),std::streamsize(pixels.size()));
    if(!in || SDL_crc32(0,pixels.data(),pixels.size())!=crc)return {};
    return pixels;
}
}
