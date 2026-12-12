/* Hidden Windows GL benchmark surface: never focuses, changes monitor mode,
 * hides the user's cursor or calls a guest entry point. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win32hle.h"
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static SDL_GLContext context;
static int prepare(void){
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);return 0;
}
static int open_context(void *raw){
    SDL_Window *window=raw;
    assert(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN);
    assert(!(SDL_GetWindowFlags(window)&(SDL_WINDOW_SHOWN|SDL_WINDOW_FULLSCREEN_DESKTOP)));
    assert(SDL_GetKeyboardFocus()!=window);
    context=SDL_GL_CreateContext(window);assert(context);
    assert(!SDL_GetRelativeMouseMode());
    return 0;
}
static void close_context(void){SDL_GL_DeleteContext(context);context=NULL;}
int main(void){
    assert(getenv("GP_WINDOW_HIDDEN")&&!strcmp(getenv("GP_WINDOW_HIDDEN"),"1"));
    hle_screen_native_prepare_hook=prepare;hle_screen_native_open_hook=open_context;
    hle_screen_native_close_hook=close_context;
    assert(hle_screen_open("GP1-007 private hidden surface",1,0)==0);
    SDL_Window *window=hle_screen_window();assert(window);
    assert(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN);
    assert(!SDL_GetRelativeMouseMode());
    puts("Hidden native Windows GL surface: no fullscreen/focus/relative mouse; no guest execution");
    return 0;
}
