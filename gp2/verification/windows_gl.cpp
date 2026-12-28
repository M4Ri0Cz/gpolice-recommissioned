#define SDL_MAIN_HANDLED
#include "../native/mission/windows_gl.hpp"
#include <cassert>
#include <iostream>
int main(){assert(!woj::glbinding::crt_available() && !woj::glbinding::hud_available() && !woj::glbinding::instancing_available());assert(!gp::gl_proc("glCreateShader"));bool failed=false;try{gp::require_gl_proc<void(*)()>("glCreateShader");}catch(const std::runtime_error&){failed=true;}assert(failed);std::cout<<"PASS no-current-context refuses GL dispatch; no GL window created\n";return 0;}
