#include "graphics.hpp"
#include "crash_log.hpp"
#include "../../shared/opengl_version.h"
#include "../../shared/window_msaa.h"
#include <csignal>
#include <thread>
#include <sys/mman.h>
#include <iostream>
#include <sys/resource.h>
using namespace woj::mission;
int main(int argc,char**argv)try {
    if(argc!=4)return 2;
    const int version=gp_gl_version_parse(argv[2]);if(version<0)return 2;
    const std::string mode=argv[3];struct rlimit limit{0,0};setrlimit(RLIMIT_CORE,&limit);
    install_crash_log(std::filesystem::absolute(argv[1]));select_opengl_version(version);
    crash_activity("context fixture mode="+mode);
    if(mode=="worker-fault") {
        void* guard=mmap(nullptr,4096,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(guard==MAP_FAILED)return 2;
        std::thread([guard]{*static_cast<volatile char*>(guard)=1;}).join();
        return 2;
    }
    if(mode=="crash-before")raise(SIGABRT);
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    request_opengl_context();request_colour_depth();
    auto* window=SDL_CreateWindow("Private context check",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window)throw std::runtime_error(SDL_GetError());
    if(mode=="recover-core") {
        // Reproduce a driver returning core-only for a legacy request.
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    }
    auto context=create_opengl_context(window);const auto caps=query_caps();
    if(version && caps.major*10+caps.minor!=version)throw std::runtime_error("incorrect feature ceiling");
    if(version && version<30 && caps.framebuffers)throw std::runtime_error("FBO ceiling leaked");
    if(version && version<30 && caps.post_processing)throw std::runtime_error("SMAA ceiling leaked");
    if(version && caps.glsl_major*100+caps.glsl_minor>gp_gl_version_glsl(version))throw std::runtime_error("GLSL ceiling leaked");
    if(mode=="window-samples") {
        const int two=gp_window_msaa_supported(2),four=gp_window_msaa_supported(4);
        if(SDL_GL_GetCurrentWindow()!=window || SDL_GL_GetCurrentContext()!=context)
            throw std::runtime_error("window sample probe lost the rendering context");
        std::cout<<"window-samples-2="<<two<<" window-samples-4="<<four<<'\n';
    }
    if(mode=="crash-after")raise(SIGSEGV);
    glClearColor(1,0,0,1);glClear(GL_COLOR_BUFFER_BIT);unsigned char pixel[4]{};glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
    if(pixel[0]!=255 || pixel[1] || pixel[2] || glGetError()!=GL_NO_ERROR)throw std::runtime_error("context pixel/error check failed");
    SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();std::cout<<"context and capability checks passed\n";return 0;
}catch(const std::exception&e){log_fatal_error(e.what());std::cerr<<e.what()<<'\n';return 1;}
