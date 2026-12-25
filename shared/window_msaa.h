#ifndef GP_WINDOW_MSAA_H
#define GP_WINDOW_MSAA_H
#include <SDL.h>

/* Legacy renderers allocate samples in the window pixel format. The maximum
 * FBO sample count does not identify which exact window formats exist. */
static inline int gp_window_msaa_supported(int samples) {
    SDL_Window *current=SDL_GL_GetCurrentWindow();
    SDL_GLContext previous=SDL_GL_GetCurrentContext();
    if(!current || !previous)return 0;
    int buffers=0,count=0;
    SDL_GL_GetAttribute(SDL_GL_MULTISAMPLEBUFFERS,&buffers);
    SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES,&count);
    if(buffers && count==samples)return 1;
    int display=SDL_GetWindowDisplayIndex(current);
    int position=SDL_WINDOWPOS_UNDEFINED_DISPLAY(display<0?0:display);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,samples);
    SDL_Window *window=SDL_CreateWindow("",position,position,16,16,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    SDL_GLContext probe=window?SDL_GL_CreateContext(window):NULL;
    int actual=0,ok=probe && !SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES,&actual) && actual==samples;
    if(probe){
        SDL_GL_DeleteContext(probe);
        if(SDL_GL_MakeCurrent(current,previous)!=0)ok=0;
    }
    if(window)SDL_DestroyWindow(window);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,buffers);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,count);
    return ok;
}
#endif
