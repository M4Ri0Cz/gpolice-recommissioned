#include "../../shared/subtitle_s1.h"
#include "../../shared/subtitle_pack.hpp"
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <string>
#include <windows.h>
#include <vector>
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

static bool preview_in_private_contexts() {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO)) return false;
    bool passed = true;
    for (int attempt=0; attempt<2 && passed; ++attempt) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_Window* window=SDL_CreateWindow("Subtitle regression",0,0,320,240,
                                             SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
        SDL_GLContext context=window?SDL_GL_CreateContext(window):nullptr;
        passed=context!=nullptr;
        if (context) {
            glViewport(0,0,320,240);
            glClearColor(0,0,0,1);
            glClear(GL_COLOR_BUFFER_BIT);
            s1_draw(320,240);
            std::vector<unsigned char> pixels(320*240*4);
            glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            size_t lit=0;
            for (size_t i=0;i<pixels.size();i+=4) lit+=pixels[i]||pixels[i+1]||pixels[i+2];
            std::printf("private GL context %d: %zu lit caption pixels\n",attempt+1,lit);
            passed=lit>0 && glGetError()==GL_NO_ERROR;
            SDL_GL_DeleteContext(context);
        }
        if (window) SDL_DestroyWindow(window);
    }
    SDL_Quit();
    return passed;
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 4 || !SetEnvironmentVariableW(L"GP_SUBTITLE_PACK", argv[1])) return 2;
    if (!SetEnvironmentVariableW(L"GP_SUBTITLE_S1", nullptr)) return 3;
    gp_sub::Pack previous;
    const auto trusted=std::filesystem::path(argv[3]).u8string();
    const auto candidate=std::filesystem::path(argv[1]).u8string();
    if (!gp_sub::load(trusted.c_str(), "gp2", previous) || previous.empty()) return 10;
    const auto recording_count=previous.size();
    const auto* original_records=previous.data();
    const auto first_key=std::string(previous.front().key);
    const bool expected = std::wcscmp(argv[2], L"valid") == 0;
    if (gp_sub::load(candidate.c_str(), "gp2", previous)!=expected ||
        previous.size()!=recording_count || previous.front().key!=first_key ||
        (!expected && previous.data()!=original_records)) return 11;
    s2_configure("gp2", 0, 1, 75, 1);
    if (bool(s2_available()) != expected || s1_enabled() || s2_drawing()) return 5;
    s2_preview(1);
    if (!s2_drawing() || s1_enabled()) return 6;
    if (expected && !preview_in_private_contexts()) return 9;
    s2_preview(0);
    s2_configure("gp2", 1, 2, 50, 0);
    if (bool(s1_enabled()) != expected || bool(s2_drawing()) != expected) return 7;
    // With no GL context, the production presenter may be called safely.
    s1_draw(960, 720);
    s2_configure("gp2", 0, 1, 75, 1);
    if (s1_enabled() || s2_drawing()) return 8;
    std::puts(expected ? "PASS: wide environment, valid pack and preview/enabled transitions" :
                         "PASS: invalid pack leaves playback disabled");
}
