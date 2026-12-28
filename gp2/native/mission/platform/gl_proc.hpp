#pragma once
#include "../../../../shared/gl_proc.h"
#ifdef GPED_QT_WGL
#include "windows_headers.hpp"
#include <cstdint>
#endif
#include <stdexcept>
#include <string>
namespace gp {
// No process-global function-pointer cache. Resolve in the calling thread's
// CURRENT context, including after context replacement or driver changes.
inline void* gl_proc(const char* name) {
#if defined(GPED_QT_WGL)
    // The pilot runs with a Qt-owned desktop context; SDL did not bind it.
    if(!wglGetCurrentContext())return nullptr;
    auto proc=wglGetProcAddress(name);
    const auto address=reinterpret_cast<std::uintptr_t>(proc);
    if(address<=3 || address==static_cast<std::uintptr_t>(-1)) {
        const auto module=GetModuleHandleW(L"opengl32.dll");
        proc=module?GetProcAddress(module,name):nullptr;
    }
    return reinterpret_cast<void*>(proc);
#elif defined(GPED_CORE)
    // Preserve the existing editor-owned context lookup; S1 ports the native player only.
    return SDL_GL_GetProcAddress(name);
#else
    return gp_gl_get_proc(name);
#endif
}
template<class T> inline T require_gl_proc(const char* name) {
    auto proc=reinterpret_cast<T>(gl_proc(name));
    if(!proc)throw std::runtime_error(std::string("Missing OpenGL function in current context: ")+name);
    return proc;
}
}
