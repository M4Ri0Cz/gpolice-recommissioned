#include "player_entry.hpp"

#ifdef _WIN32
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

int wmain(int argc, wchar_t** argv) {
    std::vector<std::string> utf8;
    std::vector<char*> arguments;
    try {
        utf8.reserve(argc);
        arguments.reserve(argc + 1);
        for (int i = 0; i < argc; ++i)
            utf8.push_back(std::filesystem::path(argv[i]).u8string());
        for (auto& argument : utf8) arguments.push_back(argument.data());
        arguments.push_back(nullptr);
    } catch (const std::exception&) {
        std::fputs("Cannot decode Windows command line as UTF-8\n", stderr);
        return 64;
    }
    SDL_SetMainReady();
    return woj::mission::campaign_entry(argc, arguments.data());
}
#else
int main(int argc, char** argv) {
    return woj::mission::campaign_entry(argc, argv);
}
#endif
