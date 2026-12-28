/* Native English subtitle playback. Follow consumed audio, not queued Communicate
 * actions. The lifted game and its mixing thread serialize guest accesses
 * under the host machine lock. Publish only completed spans to GL. */
#include "subtitle_pc.h"
#include "subtitle_movie.h"
#include "audio_remaster.h"
#include "win32hle.h"
#include "render/native_render.h"
#include "../../shared/subtitle_s1.h"
#include <SDL2/SDL.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { HANDLES = 128, VOICES = 32, FILM = VOICES };
typedef struct {
    unsigned wave, data, length, rate;
} Sample;
typedef struct {
    unsigned wave, rate, start, end, step;
} Span;
typedef struct {
    unsigned object, slot, frames;
    unsigned serial, issued[2], consumed, at;
    Span halves[2][VOICES];
} Mixer;
typedef struct {
    unsigned object, slot, frames, rate;
    unsigned start[4], count[4], consumed;
    char key[8];
} Movie;

typedef struct {
    unsigned wave[VOICES+1], time[VOICES+1];
    char film_key[8];
} Playback;

static Playback current;
static Sample samples[HANDLES];
static unsigned before[VOICES], lock_offset;
static unsigned film_frames, film_start;
static int trace;
static pthread_mutex_t clock_lock = PTHREAD_MUTEX_INITIALIZER;
static Mixer mixer;
static Movie movie;
static SDL_atomic_t refresh;

static void pc_reset(void) {
    memset(samples, 0, sizeof samples);
    pthread_mutex_lock(&clock_lock);
    mixer = (Mixer){0};
    current = (Playback){0};
    pthread_mutex_unlock(&clock_lock);
    SDL_AtomicSet(&refresh, 1);
}

/* At 4A9E16 ESI is the VAG descriptor and its first word is the WAV
 * handle address, even when the descriptor has another catalogue name.
 * Resolve against the same pages that 47F1F0 registers with the engine. */
static unsigned pc_wave(void) {
    if (!s1_enabled()) return 0;
    unsigned handle = MEM32(g_esi), pages = MEM32(0x51daf0);
    if (pages > 256 || !handle || (handle & 3)) return 0;
    for (unsigned i = 0; i < pages; ++i) {
        unsigned base = MEM32(0x51daf4 + i*4);
        if (base && handle - base < 1024) return i*256 + (handle - base)/4;
    }
    return 0;
}

static void pc_loaded(unsigned wave, unsigned handle) {
    if (handle >= HANDLES) return;
    /* A reused handle for an unknown recording must retire its old key. */
    if (!wave) {
        samples[handle] = (Sample){0};
        return;
    }
    uint32_t base = 0x57985c + handle*20;
    unsigned rate = MEM16(base+12);
    /* At 4A7EC1 the OEM loader defaults the handle to 22050 Hz. On
     * low quality it only updates that field when decimating a 22050 Hz
     * input (4A7EED). Native 11025 Hz recordings still advance one frame
     * per low-rate tick. The high mixer can hold a sample for two ticks. */
    if (MEM32(0x8007EC) == 11025) rate = 11025;
    else if (MEM8(base+15) & 8) rate /= 2;
    samples[handle] = (Sample){wave, MEM32(base), MEM32(base+8), rate};
    if (trace) fprintf(stderr, "[pc-s1] load wave=%u handle=%u hz=%u frames=%u\n",
                       wave, handle, rate, samples[handle].length);
}

static recomp_func_t original_lock, original_unlock, original_stop, original_release;

/* One half of the effects ring per notification. Pending chained voices
 * already occupy slots, so require a real cursor delta across this mix. */
static void observe_lock(void) {
    if (!s1_enabled()) { original_lock(); return; }
    unsigned obj = A32(0);
    if (obj == MEM32(0x57e408)) {
        lock_offset = A32(1);
        for (unsigned i = 0; i < VOICES; ++i) {
            unsigned v = MEM32(0x57a268 + i*8);
            before[i] = v ? MEM32(v+20) : 0;
        }
    } else if (obj == MEM32(0x526840)) {
        film_start = film_frames;
    }
    original_lock();
}

static void submit_effects(unsigned obj, unsigned offset, unsigned bytes) {
    unsigned n = MEM32(0x579858), block = MEM16(0x8007f4);
    if (!block || !n || bytes != n/2 || (offset && offset != bytes)) return;
    Span spans[VOICES] = {0};
    int active = 0;
    for (unsigned i = 0; i < VOICES; ++i) {
        unsigned v = MEM32(0x57a268 + i*8);
        if (!v) continue;
        unsigned end = MEM32(v+20), data = MEM32(v+12);
        if (end <= before[i]) continue;
        for (unsigned j = 0; j < HANDLES; ++j) {
            const Sample *s = &samples[j];
            if (!s->wave || !s->rate || s->data != data ||
                s->length != MEM32(v+28) || MEM32(0x57985c+j*20) != data) continue;
            active = 1;
            spans[i] = (Span){s->wave, s->rate, before[i], end, MEM16(v+38)};
            if (trace && (!before[i] || end >= s->length))
                fprintf(stderr, "[pc-s1] mix t=%llu slot=%u wave=%u offset=%u source=%u..%u/%u step=%u gain=%u\n",
                        (unsigned long long)SDL_GetTicks64(), i, s->wave, offset, before[i], end,
                        s->length, spans[i].step, MEM8(v+44));
            break;
        }
    }
    pthread_mutex_lock(&clock_lock);
    mixer.object = obj;
    mixer.slot = MEM32(obj+8);
    mixer.frames = bytes/block;
    mixer.issued[offset != 0] = ++mixer.serial;
    memcpy(mixer.halves[offset != 0], spans, sizeof spans);
    if (active) SDL_AtomicSet(&refresh, 1);
    pthread_mutex_unlock(&clock_lock);
}

/* STR uses a separate stereo ring in four quarters. Count the original
 * decoder's complete 18-byte blocks, including priming and excluding
 * underruns, rather than assuming a video frame number is an audio time. */
static void submit_movie(unsigned obj, unsigned offset, unsigned bytes) {
    if (!bytes || bytes != MEM32(0x8033b8) || offset % bytes || offset/bytes >= 4) return;
    unsigned quarter = offset/bytes;
    pthread_mutex_lock(&clock_lock);
    movie.object = obj;
    movie.slot = MEM32(obj+8);
    movie.rate = MEM32(0x8033d0);
    movie.frames = bytes/4;
    movie.start[quarter] = film_start;
    movie.count[quarter] = film_frames - film_start;
    pthread_mutex_unlock(&clock_lock);
    if (trace && (!film_start || film_frames == film_start))
        fprintf(stderr, "[pc-s1] film t=%llu offset=%u source=%u..%u\n",
                (unsigned long long)SDL_GetTicks64(), offset, film_start, film_frames);
}

static void observe_unlock(void) {
    unsigned obj = A32(0), ptr = A32(1), bytes = A32(2);
    original_unlock();
    if (!s1_enabled() || g_eax || !obj || !ptr) return;
    if (obj == MEM32(0x57e408)) {
        /* The mixer locks half 0 or 1. The initial full clear is ignored. */
        submit_effects(obj, lock_offset, bytes);
    } else if (obj == MEM32(0x526840)) {
        /* 4EB0F6 advances the write offset before Unlock. */
        unsigned next = MEM32(0x8033ac);
        submit_movie(obj, next ? next - bytes : 3*bytes, bytes);
    }
}

static void stop_clock(unsigned obj) {
    pthread_mutex_lock(&clock_lock);
    if (obj == mixer.object || obj == movie.object) current = (Playback){0};
    if (obj == mixer.object) mixer = (Mixer){0};
    if (obj == movie.object) movie = (Movie){0};
    pthread_mutex_unlock(&clock_lock);
    SDL_AtomicSet(&refresh, 1);
}
static void observe_stop(void) {
    if (s1_enabled()) stop_clock(A32(0));
    original_stop();
}
static void observe_release(void) {
    if (s1_enabled() && MEM32(A32(0)+4) == 1) stop_clock(A32(0));
    original_release();
}

/* DirectSound buffers can outlive Game Setup. Install observers at creation
 * when a pack exists, then bypass their work until captions are enabled. */
uint32_t __real_hle_com_vtable(const win32hle_shim *);
uint32_t __wrap_hle_com_vtable(const win32hle_shim *methods) {
    if (!s2_available() || !methods[0].name || strcmp(methods[0].name, "IDirectSoundBuffer::QueryInterface"))
        return __real_hle_com_vtable(methods);
    static win32hle_shim copy[32];
    for (unsigned i = 0; i < 32; ++i) {
        copy[i] = methods[i];
        if (!copy[i].name) return __real_hle_com_vtable(copy);
        if (!strcmp(copy[i].name, "IDirectSoundBuffer::Lock")) {
            original_lock = copy[i].fn; copy[i].fn = observe_lock;
        } else if (!strcmp(copy[i].name, "IDirectSoundBuffer::Unlock")) {
            original_unlock = copy[i].fn; copy[i].fn = observe_unlock;
        } else if (!strcmp(copy[i].name, "IDirectSoundBuffer::Stop")) {
            original_stop = copy[i].fn; copy[i].fn = observe_stop;
        } else if (!strcmp(copy[i].name, "IDirectSoundBuffer::Release")) {
            original_release = copy[i].fn; copy[i].fn = observe_release;
        }
    }
    return __real_hle_com_vtable(methods);
}

void __real_sub_004EA298(void);
void __wrap_sub_004EA298(void) {
    if (s1_enabled()) film_frames += MEM32(0x8033dc)*16u;
    __real_sub_004EA298();
}

void __real_sub_004D8780(void);
void __wrap_sub_004D8780(void) {
    if (!s1_enabled()) { __real_sub_004D8780(); return; }
    char file[260] = {0};
    for (unsigned i = 0; i+1 < sizeof file && g_ebx; ++i)
        if (!hle_vm_read(g_ebx+i, file+i, 1) || !file[i]) break;
    const char *key = gp_subtitle_movie_key(file);
    film_frames = film_start = 0;
    pthread_mutex_lock(&clock_lock);
    movie = (Movie){0};
    current = (Playback){0};
    strcpy(movie.key, key);
    pthread_mutex_unlock(&clock_lock);
    if (trace) fprintf(stderr, "[pc-s1] movie %s\n", *key ? key : "-");
    __real_sub_004D8780();
    pthread_mutex_lock(&clock_lock);
    movie = (Movie){0};
    current = (Playback){0};
    pthread_mutex_unlock(&clock_lock);
    SDL_AtomicSet(&refresh, 1);
}

static int refresh_needed(void) { return SDL_AtomicGet(&refresh); }

/* Audio thread, just before the DirectSound mixer consumes this block.
 * A bounded metadata copy only. No text lookup, allocation or logging. */
static void sample_clock(void) {
    if (!s1_enabled()) return;
    Playback block = {0};
    unsigned pos = 0;
    pthread_mutex_lock(&clock_lock);
    if (movie.object && movie.key[0] && movie.frames && movie.rate &&
        gp_dsound_cursor(movie.slot, &pos) && pos/movie.frames < 4) {
        unsigned q = pos/movie.frames, at = pos%movie.frames;
        if (at < movie.count[q]) {
            unsigned source = movie.start[q] + at;
            if (source > movie.consumed) movie.consumed = source;
            block.wave[FILM] = 1;
            memcpy(block.film_key, movie.key, sizeof block.film_key);
            block.time[FILM] = (uint64_t)movie.consumed*1000/movie.rate;
        }
    } else if (mixer.object && mixer.frames &&
               gp_dsound_cursor(mixer.slot, &pos) && pos/mixer.frames < 2) {
        unsigned index = pos/mixer.frames, at = pos%mixer.frames;
        /* A delayed OEM mixing thread can let DirectSound loop a stale
         * half. Never bring back a finished line or an earlier prefix.
         * Serial numbers follow writes, independent of voice slot reuse,
         * so a fresh play of the same recording starts from zero. */
        unsigned serial = mixer.issued[index];
        if (serial < mixer.consumed) {
            pthread_mutex_unlock(&clock_lock);
            return;
        }
        if (serial == mixer.consumed && at < mixer.at) at = mixer.at;
        mixer.consumed = serial;
        mixer.at = at;
        const Span *half = mixer.halves[index];
        for (unsigned i = 0; i < VOICES; ++i) {
            const Span *s = &half[i];
            if (!s->wave) continue;
            unsigned source = s->start + at*s->step/256;
            if (source >= s->end) continue;
            block.wave[i] = s->wave;
            block.time[i] = (uint64_t)source*1000/s->rate;
        }
    }
    current = block;
    pthread_mutex_unlock(&clock_lock);
}

/* GL owner, immediately before swap. Read no guest memory here. */
static void draw(int width, int height) {
    static unsigned previous[VOICES+1];
    int visible = 0;
    SDL_AtomicSet(&refresh, 0);
    if (!s2_drawing()) return;
    if (!s1_enabled()) {
        s1_draw(width, height); /* Settings preview also works with speech off. */
        return;
    }
    pthread_mutex_lock(&clock_lock);
    Playback shown = current;
    pthread_mutex_unlock(&clock_lock);
    for (unsigned i = 0; i <= VOICES; ++i) {
        if (!shown.wave[i] && !previous[i]) continue;
        char number[12];
        if (i != FILM) snprintf(number, sizeof number, "%u", shown.wave[i]);
        const char *take = i == FILM ? shown.film_key : number;
        s1_voice(i, shown.wave[i] ? take : NULL, shown.time[i]);
        if (trace && previous[i] != shown.wave[i])
            fprintf(stderr, "[pc-s1] visible t=%llu slot=%u key=%s ms=%u\n",
                    (unsigned long long)SDL_GetTicks64(), i, shown.wave[i] ? take : "-", shown.time[i]);
        previous[i] = shown.wave[i];
        visible |= !!shown.wave[i];
    }
    if (visible) SDL_AtomicSet(&refresh, 1);
    s1_draw(width, height);
}

void gp_subtitle_pc_configure(const GPConfig *config) {
    const char *size = gp_config_string(config, "Subtitles", "Size");
    int was_enabled = s1_enabled();
    s2_configure("gp1", gp_config_int(config, "Subtitles", "Enabled"),
                 !strcmp(size, "small") ? 0 : !strcmp(size, "large") ? 2 : 1,
                 gp_config_int(config, "Subtitles", "Background"),
                 gp_config_int(config, "Subtitles", "Speakers"));
    if (was_enabled && !s1_enabled()) pc_reset();
    SDL_AtomicSet(&refresh, 1);
}

void gp_subtitle_pc_init(const GPConfig *config) {
    gp_subtitle_pc_configure(config);
    gp_render_output_hook(draw, refresh_needed);
    if (!s2_available()) return;
    static const gp_audio_observer observer = { pc_reset, pc_wave, pc_loaded };
    gp_dsound_observe(sample_clock);
    gp_audio_remaster_observe(&observer);
    trace = getenv("GP_SUBTITLE_PC_TRACE") != NULL;
}
