#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_ttf.h>

#include <stdio.h>

int main(void)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 10;
    }
    if (TTF_Init() != 0) {
        fprintf(stderr, "TTF_Init: %s\n", TTF_GetError());
        SDL_Quit();
        return 11;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window *window = SDL_CreateWindow("G-Police Phase 1A capability probe",
        SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 320, 200,
        SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
    if (window == NULL) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return 12;
    }
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (context == NULL) {
        fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 13;
    }

    GLint major = 0, minor = 0, profile = 0;
    const GLubyte *version = glGetString(GL_VERSION);
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    printf("SDL=%u.%u.%u SDL_ttf=%d.%d.%d GL=%d.%d version=%s profile=0x%x\n",
        SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL,
        TTF_MAJOR_VERSION, TTF_MINOR_VERSION, TTF_PATCHLEVEL,
        major, minor, version ? (const char *)version : "(null)", profile);

    const int dependencies_match = SDL_MAJOR_VERSION == 2 &&
        SDL_MINOR_VERSION == 32 && SDL_PATCHLEVEL == 10 &&
        TTF_MAJOR_VERSION == 2 && TTF_MINOR_VERSION == 24 &&
        TTF_PATCHLEVEL == 0;
    const int success = dependencies_match && version != NULL &&
        (major > 3 || (major == 3 && minor >= 3)) &&
        (profile & GL_CONTEXT_CORE_PROFILE_BIT) != 0;
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    return success ? 0 : 14;
}
