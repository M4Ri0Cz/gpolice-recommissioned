#pragma once
#ifdef _WIN32
#include "platform/windows_child.hpp"
#include <SDL.h>
#include <cstdlib>
namespace woj::platform {
struct RouteComplete {std::vector<std::string> words;};
inline bool pump_helper() {
    SDL_Event event;
    while(SDL_PollEvent(&event))if(event.type==SDL_QUIT)return false;
    return true;
}
inline DWORD python(std::vector<std::string> args,const std::function<void(std::string_view)>& output={},
    const std::function<bool()>& service=pump_helper,unsigned timeout=600000) {
    args.insert(args.begin(),{"-X","utf8"});
    return gp::host::run_child(gp::host::helper_python(),args,output,service,timeout);
}
inline std::filesystem::path executable(std::error_code& ec) {ec.clear();return gp::host::executable_path();}
inline void environment(const char* key,const char* value) {
    const auto name=gp::host::wide(key),text=value?gp::host::wide(value):std::wstring();
    // Keep CRT getters and inherited helper environment consistent.
    if(_wputenv_s(name.c_str(),text.c_str()))throw std::runtime_error("Cannot set GP2 process environment");
}
[[noreturn]] inline void launch(std::vector<std::string> words) {
    if(auto window=SDL_GetKeyboardFocus())SDL_HideWindow(window);
    words.erase(words.begin());
    // Spawn only AFTER the caller unwinds GL/audio/session state in main.
    throw RouteComplete{std::move(words)};
}
}
#endif
