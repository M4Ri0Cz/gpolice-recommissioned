#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
static SDL_GLContext context;
static unsigned calls;
static int one,two;
static SDL_GLContext current(void){return context;}
static void *lookup(const char *name){++calls;if(!strcmp(name,"missing"))return NULL;return context==&one?&one:&two;}
#define SDL_GL_GetCurrentContext current
#define SDL_GL_GetProcAddress lookup
#include "../../shared/gl_proc.h"
int main(void){
 assert(!gp_gl_get_proc("probe") && !calls);
 context=&one;assert(gp_gl_get_proc("probe")==&one && calls==1);
 context=&two;assert(gp_gl_get_proc("probe")==&two && calls==2);
 assert(!gp_gl_get_proc("missing") && calls==3);
 context=NULL;assert(!gp_gl_get_proc("probe") && calls==3);
 puts("PASS shared C lookup: no context, context replacement, missing function, no stale cache");return 0;
}
