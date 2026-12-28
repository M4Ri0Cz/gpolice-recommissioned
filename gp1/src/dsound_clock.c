/* Keep the pinned mixer unchanged. The opt-in observer samples the same
 * play cursor as GetCurrentPosition, just before SDL consumes each block.
 * No guest code, file access or rendering runs on the audio thread. */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include "subtitle_pc.h"
static SDL_AudioDeviceID open_device(const char *, int, const SDL_AudioSpec *,
                                     SDL_AudioSpec *, int);
#define SDL_OpenAudioDevice open_device
#include "dsound.c"
#undef SDL_OpenAudioDevice

static void (*sample_clock)(void);
void gp_dsound_observe(void (*observer)(void)) {
    sample_clock = observer;
}

static void observe_mix(void *user, Uint8 *stream, int bytes) {
    sample_clock();
    mix(user, stream, bytes);
}

static SDL_AudioDeviceID open_device(const char *name, int capture, const SDL_AudioSpec *want,
                                     SDL_AudioSpec *have, int changes) {
    SDL_AudioSpec spec = *want;
    if (sample_clock && spec.callback == mix) spec.callback = observe_mix;
    return SDL_OpenAudioDevice(name, capture, &spec, have, changes);
}

int gp_dsound_cursor(unsigned slot, unsigned *frame) {
    int playing = 0;
    pthread_mutex_lock(&g_mix);
    dsbuf *b = slot < MAX_BUFS ? g_buf[slot] : NULL;
    if (b && b->playing && b->block > 0) {
        *frame = (unsigned)b->pos;
        playing = 1;
    }
    pthread_mutex_unlock(&g_mix);
    return playing;
}
