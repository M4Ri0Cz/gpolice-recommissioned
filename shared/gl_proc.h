/* Shared C/C++ proc lookup. Never cache across contexts or threads. */
#ifndef GP_GL_PROC_H
#define GP_GL_PROC_H
#include <SDL.h>
static inline void *gp_gl_get_proc(const char *name) {
    return SDL_GL_GetCurrentContext()?SDL_GL_GetProcAddress(name):NULL;
}
#endif
