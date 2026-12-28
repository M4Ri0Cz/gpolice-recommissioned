/* The map light at every corner, surface shading element `lamps` (stage 1,
 * 20 December 2026; docs/SURFACE-SHADING.md#lamps, docs/SHADERS-DESIGN.md#brief-1c).
 *
 * Lamp lists. For the current map, each coarse cell's candidate list (4BF5F0:
 * the cell's own lamps, then from each of the eight neighbours, in the
 * engine's order, the lamps whose 2R reaches the cell, at most 10 per
 * neighbour with the engine's replacement of the farthest, then the cell's
 * sub-tile lamps) and each medium block's six strongest at its centre
 * (4BFDD8), with absolute positions, colours, radii and flicker channels read
 * from the lamp tables the engine holds at [536064]. Built once per block on
 * first use and kept for the map, so a corner never depends on which of the
 * engine's cache entries happens to be loaded. GP_SURFACE_TRACE=1 compares
 * each list with the engine's own entry whenever it is current.
 *
 * Ground (gp_surface_lamps_ground, from lit()): a corner on the 4,096-unit
 * lattice pools the lists of the 1, 2 or 4 medium blocks that touch it, takes
 * each lamp's strength by the engine's tile rule at the corner, the soft top
 * three (surface_lamps_rules.h), flicker, and lit()'s arithmetic.
 *
 * Pieces (gp_surface_lamps_face, at 489434's entry): the three lamps the
 * engine chose for the piece are found by applying its rule to the port's
 * list at the piece's origin and checked against the draw's light table;
 * each corner takes those lamps' strength at its own distance, with the
 * direction the engine stored, then 489434's arithmetic. The colours wait in
 * a side channel that the bridge's textured face takes (gp_surface_lamps_take).
 *
 * Grid vertices use the inverse of the scaled camera basis. Static pieces
 * use their model-space vertices, instance yaw and scale, independent of view. */
#include "win32hle.h"
#include "recomp_types.h"
#include "surface_lamps.h"
#include "surface_lamps_rules.h"
#include "relief_shape.h"
#include "native_render.h"
#include "engine_geometry.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline const uint8_t *at(uint32_t va) { return (const uint8_t *)ADDR(0) + va; }
static inline uint8_t r8(uint32_t va) { return *at(va); }
static inline uint16_t r16(uint32_t va) { uint16_t v; memcpy(&v, at(va), 2); return v; }
static inline uint32_t r32(uint32_t va) { uint32_t v; memcpy(&v, at(va), 4); return v; }
static inline int32_t s32(uint32_t va) { return (int32_t)r32(va); }
static inline int16_t s16(uint32_t va) { return (int16_t)r16(va); }
static inline int16_t b16s(const uint8_t *p) { int16_t v; memcpy(&v, p, 2); return v; }
/* Fixed-size comparisons the compiler keeps inline (no call for 6, 18 or 45 bytes). */
static inline uint64_t ld64(const void *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline uint32_t ld32(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint16_t ld16(const void *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline int eq6(const uint8_t *a, const uint8_t *b) { return !((ld32(a) ^ ld32(b)) | (uint32_t)(ld16(a + 4) ^ ld16(b + 4))); }
static inline int eq18(const uint8_t *a, const uint8_t *b) {
    return !((ld64(a) ^ ld64(b)) | (ld64(a + 8) ^ ld64(b + 8)) | (uint64_t)(ld16(a + 16) ^ ld16(b + 16)));
}
#define SL_FETCH(p) __builtin_prefetch((p), 0, 3)

typedef sl_lamp lamp;
typedef struct { int built, n; lamp *l; } list;

enum { CACHE_SLOTS = 1 << 16, CACHE_PROBE = 48, POOL = 24, SEEN_SLOTS = 1 << 14 };
enum { G_TAKEN, G_UNMAPPED, G_NO_LIST, G_RECORD, G_KEEP, G_REASONS };
static const char *const ground_text[G_REASONS] = { "given corners", "no map", "no list", "record differs from the light table", "too many corners" };
enum { W_TAKEN, W_NOT_LIT, W_LIGHTS, W_NO_MAP, W_NO_MATCH, W_CORNERS, W_VEHICLE, W_OTHER, W_RECORD, W_REASONS };
static const char *const wall_text[W_REASONS] = { "given corners", "not a lit textured face", "light table outside the covered path",
    "no map", "no list gives the light table's lamps", "corner count", "vehicles", "craft or other table", "cached record differs" };
static const char *const mode_text[4] = { "medium", "coarse", "coarse flat (2-D)", "fine (3-D choice)" };

typedef struct { int32_t x, y, z; int16_t dot; uint8_t kind, keep; uint64_t lamps[3]; } corner_key;
/* The first line holds the key and what a kept colour compares; the second
 * starts with the flicker factors the colour was worked out from, so a
 * corner whose colour stands is read from one or two lines of the entry. */
enum { FLICKERS = 8 };
typedef struct {
    corner_key key;
    uint64_t used;
    uint32_t fade_key, flat_key;
    uint8_t n, nm, coloured;
    uint8_t flickers;           /* once coloured: how many of l[] have a flicker channel */
    uint8_t rgb[3];
    uint8_t flicker_channel[FLICKERS];  /* the first FLICKERS of them, in l[]'s order, */
    int16_t flicker_factor[FLICKERS];   /* and the factor each had when the colour was worked out */
    struct { int16_t s; uint8_t channel, rgb[3]; int16_t dot; } l[POOL];
    uint32_t sig;
    int16_t factors[POOL];
    sl_light_term moving[8];
} __attribute__((aligned(64))) corner_entry;
_Static_assert(offsetof(corner_entry, flicker_channel) == 63 && sizeof(corner_entry) == 384, "corner entry lines");

/* Group immutable draw inputs at the tile or static-piece boundary.
 * A new input invalidates all dependent faces with one generation change.
 * Slot hashes only predict a location. Every reused value has an exact key.
 *
 * Each group owns one 2,048-byte block of face records (22 December 2026,
 * docs/SURFACE-SHADING.md#face-records). A ground face of up to six corners
 * takes one cache line, by face number. A piece's face of up to four takes
 * half a line, by face number: the first 64 in the group's block, later
 * ones in an extension block that one group and one run of 64 numbers owns
 * at a time (1,024 of them in two-way sets, cleared when the owner changes).
 * A record starts with every input its colours depend on, packed so that
 * one fixed-length comparison decides a reuse; its head carries the group's
 * generation, so one increment drops every face of the group. A ground
 * face with seven or eight corners or a number past the block, and a piece's
 * face with more than four corners or a number from 16,384, use the
 * four-way overflow set. */
enum { GROUPS = 4096, MODELS = 512, MODEL_BYTES = 4096, LAMP_OVERFLOW_CAPACITY = 16384, CHOICES = 2048, FACTORS = 16,
       SLOT_BYTES = 2048, TILE_FACES = SLOT_BYTES / 64, WALL_FACES = SLOT_BYTES / 32, GENERATIONS = 1 << 24,
       EXTENSIONS = 1024, WALL_RUNS = 256 };
typedef struct {
    /* The key and what every face of an open group compares. */
    int32_t x,y,z;
    uint32_t shape;
    uint32_t gen;                 /* 1..GENERATIONS-1 once opened: the head of its face records */
    uint16_t angle, scale;
    uint8_t path, relief, mode, count, m, channels, prepared;
    uint8_t down[6], table[45], id[FACTORS];
    int16_t value[FACTORS];
    uint64_t age, stamp, geometry;
    const lamp *chosen[3];
    int which[3], matched;
    int32_t strength[3];
    uint16_t next;                /* the group opened after this one, plus one: a prefetch hint only */
    uint16_t latest;              /* the group last opened for this key, plus one, while it is in another state: a hint only */
    uint32_t next_lines;          /* the face record lines that group used: a hint only */
} __attribute__((aligned(64))) lamp_group;
typedef struct {
    uint64_t stamp, age;
    unsigned size, format, count;
    uint8_t bytes[MODEL_BYTES];
} lamp_model;
typedef struct {
    uint64_t stamp;
    uint32_t fade, slot;
    uint8_t n, normal[6], rgb[8][3];
    union {
        struct { uint32_t point[8], term[3]; uint8_t flat[3]; } tile;
        uint16_t index[8];
    };
} lamp_result;
/* A ground face of up to six corners. Bytes 0 to 44 are its inputs; unused
 * terms, points and colours are 0, as are the terms and the flat colour when
 * the draw gave none (the lifted loop's faces). */
enum { TILE_INPUTS = 45, TILE_CORNERS = 6, PIECE_INPUTS = 20 };
typedef struct {
    uint32_t head;              /* generation << 8 | terms given << 6 | flat given << 5 | fade on << 4 | corners */
    uint16_t fade;              /* the fade word when the fade is on, otherwise 0 */
    uint8_t normal[6];
    uint32_t term[3];           /* lit()'s term of each light entry before the fade */
    uint8_t point[3 * TILE_CORNERS]; /* each corner's lattice code, three bytes (a code is below 2^21) */
    uint8_t flat[3];            /* lit()'s flat colour */
    uint8_t rgb[TILE_CORNERS][3];
    uint8_t unused;
} tile_face;
/* A piece's face of up to four corners. Bytes 0 to 19 are its inputs. */
typedef struct {
    uint32_t head;              /* generation << 8 | fade on << 4 | corners */
    uint16_t fade;              /* the fade word when the fade is on, otherwise 0 */
    uint8_t normal[6];
    uint16_t index[4];
    uint8_t rgb[4][3];
} piece_face;
_Static_assert(offsetof(tile_face, flat) + 3 == TILE_INPUTS && offsetof(tile_face, rgb) == TILE_INPUTS, "ground face inputs");
_Static_assert(offsetof(piece_face, rgb) == PIECE_INPUTS, "piece face inputs");
typedef union { tile_face tile[TILE_FACES]; piece_face wall[WALL_FACES]; } __attribute__((aligned(64))) face_block;
_Static_assert(sizeof(tile_face) == 64 && sizeof(piece_face) == 32 && sizeof(face_block) == SLOT_BYTES, "face record sizes");
typedef struct {
    lamp_group group[GROUPS];
    /* One line holds a set's four tags: the search reads a group only on a tag match. */
    uint32_t tag[GROUPS] __attribute__((aligned(64)));
    uint32_t model_shape[MODELS] __attribute__((aligned(64)));
    lamp_model model[MODELS];
    lamp_result overflow[LAMP_OVERFLOW_CAPACITY];
    /* Two-way sets: two pieces whose origins share a set no longer replace each other every frame. */
    struct piece_choice {
        const list *block;
        const lamp *lamp[3];
        int32_t x, y, z;
        int32_t strength[3];
        int flat, m;
    } choice[CHOICES];
    uint8_t choice_next[CHOICES / 2];
    uint64_t stamp;
    /* Extension blocks: the owner is group index << 8 | run of 64 face numbers (1 to 255), 0 for none. */
    uint32_t extension_owner[EXTENSIONS] __attribute__((aligned(64)));
    uint8_t extension_next[EXTENSIONS / 2];
    face_block block[GROUPS];
    face_block extension[EXTENSIONS];
} group_store;

/* Optional cross-frame observations, separate from the cache so the normal
 * render path need not allocate or update them. One sample per key/frame. */
typedef struct {
    uint64_t frame;
    uint32_t input;
    uint8_t rgb[3], flicker, moving;
    int32_t fade;
} corner_sample;
typedef struct {
    unsigned compared, changes, flicker, moving, fade, other_input, unexpected;
    uint64_t digest;
} sample_counts;

static struct {
    int configured, trace, detail, ground_disabled;
    enum sl_ground_mode ground_mode;
    corner_sample *samples;
    sample_counts counts[2];
    /* The map. */
    uint32_t M, grid, table, mission;
    int W, H, ox, oz;
    list *coarse, *medium;
    uint8_t *medium_seen, *coarse_seen; /* trace: 0 not compared, 1 matched, 2 differed */
    /* The corner cache and the side channel. */
    corner_entry *cache;
    uint16_t *cache_tag;        /* one a slot, allocated and cleared with the cache */
    group_store *groups;
    lamp_group *active[3];
    /* Per path: the group opened last and the one before it this frame, and
     * the face record lines the last one has used. They only steer prefetches. */
    lamp_group *last[3], *last2[3];
    uint32_t lines[3];
    /* Trace counts. chained: groups named by the last frame's order. compact,
     * wide: faces with a block record or an overflow entry. corners_of, band:
     * faces by corner count and by face number. renewed, displaced: block
     * records lost to a new generation or to another face. reset: groups
     * reset for a new owner, flicker alone, the light table alone, another input. */
    uint64_t chained[3], compact[3], wide[3], returned[3]; /* returned: groups found again in an earlier flicker state */
    uint64_t corners_of[3][9], band[3][5], renewed[3], displaced[3], reset[3][4];
    uint64_t opens[3], reused[3], hit[3], attempts[3], errors;
    int tile_ready;
    uint32_t tile_face;
    uint64_t choices_kept, choices_made;
    uint64_t clock;
    struct {
        int kind, mode, m;
        int32_t x, y, z, strength[3];
        uint16_t angle;
        int rotation_ready;
        double cosine, sine;
        const lamp *chosen[3];
        uint32_t count;
        uint8_t table[3 * 15];
    } source;
    uint64_t clipped, interpolated, clip_failed, record_ok, record_bad;
    struct { uint32_t base,key[64]; uint8_t rgb[64][3]; unsigned count; int active; } clip;
    struct { int set,ground; uint32_t polygon; unsigned n; uint8_t rgb[8][3]; } channel;
    struct { uint32_t generation; uint32_t gen[SEEN_SLOTS]; int32_t x[SEEN_SLOTS], y[SEEN_SLOTS], z[SEEN_SLOTS]; uint8_t rgb[SEEN_SLOTS][3];
        int32_t fade[SEEN_SLOTS]; uint8_t moving[SEEN_SLOTS];
    } seen;
    uint64_t different_fade, different_moving;
    /* Counts. */
    uint64_t ground[G_REASONS], wall[W_REASONS], mode[4];
    uint64_t lists_medium_matched, lists_medium_differed, lists_medium_order, lists_coarse_matched, lists_coarse_differed, lists_coarse_order;
    uint64_t compares_medium, compares_coarse;
    uint64_t ground_dir;
    uint64_t corners_worked, corners_reused, colours_worked, colours_kept, unsnapped, disagree, clears, taken, stale;
    uint64_t frame_worked, frame_reused, frames, frame_seen;
    int32_t worst_residual;
    uint32_t last_medium_entry, last_medium_stamp, last_coarse_entry, last_coarse_stamp;
} sl;

void gp_surface_lamps_ground_enabled(int enabled) {
    sl.ground_disabled = !enabled;
}

static void configure(void) {
    if (sl.configured) return;
    sl.configured = 1;
    sl.ground_mode = SL_GROUND_MIDDLE;
    const char *mode = getenv("GP_SURFACE_GROUND");
    if (mode && *mode) {
        if (!strcmp(mode, "original")) sl.ground_mode = SL_GROUND_ORIGINAL;
        else if (!strcmp(mode, "smooth")) sl.ground_mode = SL_GROUND_SMOOTH;
        else if (strcmp(mode, "middle"))
            fprintf(stderr, "[surface-lamps] GP_SURFACE_GROUND accepts original, middle or smooth; using middle\n");
    }
    fprintf(stderr, "[surface-lamps] ground=%s\n", sl.ground_disabled || sl.ground_mode == SL_GROUND_ORIGINAL ?
            "original" : sl.ground_mode == SL_GROUND_MIDDLE ? "middle" : "smooth");
    const char *t = getenv("GP_SURFACE_TRACE");
    sl.trace = t && !strcmp(t, "1");
    sl.detail = sl.trace && getenv("GP_SURFACE_TRACE_CORNERS");
    if (t && *t && strcmp(t, "0") && !sl.trace) fprintf(stderr, "[surface-lamps] GP_SURFACE_TRACE accepts 0 or 1; ignoring \"%s\"\n", t);
    gp_native_engine_face_colours(gp_surface_lamps_take);
    if (sl.detail) {
        sl.samples = calloc(CACHE_SLOTS, sizeof *sl.samples);
        if (!sl.samples) fprintf(stderr, "[surface-lamps] corner history unavailable\n");
    }
    /* Zero pages on demand, on a cache line boundary. Never freed once both exist. */
    void *raw_cache = calloc(1, CACHE_SLOTS * sizeof *sl.cache + 64);
    sl.cache_tag = calloc(CACHE_SLOTS, sizeof *sl.cache_tag);
    if (raw_cache && sl.cache_tag) sl.cache = (corner_entry *)(((uintptr_t)raw_cache + 63) & ~(uintptr_t)63);
    else free(raw_cache), free(sl.cache_tag), sl.cache_tag = NULL;
    if (sl.cache) {
        /* Zero pages on demand, on a cache line boundary. Never freed. */
        void *raw = calloc(1, sizeof *sl.groups + 64);
        if (raw) sl.groups = (group_store *)(((uintptr_t)raw + 63) & ~(uintptr_t)63);
    }
    if (!sl.cache) fprintf(stderr, "[surface-lamps] no memory for the corner cache; the map light stays flat\n");
    if (sl.trace) fprintf(stderr, "[surface-lamps] trace on: lists compared with the engine's entries, faces and corners counted; totals every 300 frames\n");
}

static void summary(const char *when) {
    if (!sl.trace) return;
    fprintf(stderr, "[surface-lamps] %s: medium lists matched %llu, differed %llu (same lamps, other order %llu) in %llu comparisons; "
        "coarse lists matched %llu, differed %llu (other order %llu) in %llu comparisons\n", when,
        (unsigned long long)sl.lists_medium_matched, (unsigned long long)sl.lists_medium_differed, (unsigned long long)sl.lists_medium_order,
        (unsigned long long)sl.compares_medium, (unsigned long long)sl.lists_coarse_matched, (unsigned long long)sl.lists_coarse_differed,
        (unsigned long long)sl.lists_coarse_order, (unsigned long long)sl.compares_coarse);
    fprintf(stderr, "[surface-lamps] %s: ground faces", when);
    for (int i = 0; i < G_REASONS; i++) fprintf(stderr, "%s %s %llu", i ? "," : "", ground_text[i], (unsigned long long)sl.ground[i]);
    fprintf(stderr, "; piece faces");
    for (int i = 0; i < W_REASONS; i++) fprintf(stderr, "%s %s %llu", i ? "," : "", wall_text[i], (unsigned long long)sl.wall[i]);
    fprintf(stderr, "; piece lists used:");
    for (int i = 0; i < 4; i++) fprintf(stderr, " %s %llu", mode_text[i], (unsigned long long)sl.mode[i]);
    fprintf(stderr, "\n[surface-lamps] %s: corners worked out %llu, reused %llu; colours worked %llu, kept %llu; shared ground corners that "
        "disagree %llu; ground vertices off the lattice %llu (largest residual on it %d); cache evictions %llu; side channel taken %llu, stale %llu\n",
        when, (unsigned long long)sl.corners_worked, (unsigned long long)sl.corners_reused, (unsigned long long)sl.colours_worked,
        (unsigned long long)sl.colours_kept, (unsigned long long)sl.disagree, (unsigned long long)sl.unsnapped, sl.worst_residual,
        (unsigned long long)sl.clears, (unsigned long long)sl.taken, (unsigned long long)sl.stale);
    fprintf(stderr, "[surface-lamps] %s: of shared differences, distinct face fades %llu, moving lights present %llu, remaining %llu\n",
        when, (unsigned long long)sl.different_fade, (unsigned long long)sl.different_moving,
        (unsigned long long)(sl.disagree - sl.different_fade - sl.different_moving));
    fprintf(stderr, "[surface-lamps] %s: piece records matched %llu, differed %llu; clipped draws %llu, interpolated vertices %llu, missing UV colours %llu\n",
        when, (unsigned long long)sl.record_ok, (unsigned long long)sl.record_bad,
        (unsigned long long)sl.clipped, (unsigned long long)sl.interpolated, (unsigned long long)sl.clip_failed);
    fprintf(stderr, "[surface-lamps] %s: face reuse %llu/%llu %llu/%llu %llu/%llu errors %llu\n",when,
        (unsigned long long)sl.hit[0],(unsigned long long)sl.attempts[0],
        (unsigned long long)sl.hit[1],(unsigned long long)sl.attempts[1],
        (unsigned long long)sl.hit[2],(unsigned long long)sl.attempts[2],(unsigned long long)sl.errors);
    fprintf(stderr, "[surface-lamps] %s: batch matches %llu/%llu %llu/%llu %llu/%llu\n",when,
        (unsigned long long)sl.reused[0],(unsigned long long)sl.opens[0],
        (unsigned long long)sl.reused[1],(unsigned long long)sl.opens[1],
        (unsigned long long)sl.reused[2],(unsigned long long)sl.opens[2]);
    fprintf(stderr, "[surface-lamps] %s: ground faces whose lamp direction is not 526D4E negated %llu\n", when, (unsigned long long)sl.ground_dir);
    fprintf(stderr, "[surface-lamps] %s: groups named by the last frame's order %llu %llu %llu; faces with a block record %llu %llu %llu, "
        "with an overflow entry %llu %llu %llu; groups found again in an earlier flicker state %llu %llu %llu\n", when,
        (unsigned long long)sl.chained[0],(unsigned long long)sl.chained[1],(unsigned long long)sl.chained[2],
        (unsigned long long)sl.compact[0],(unsigned long long)sl.compact[1],(unsigned long long)sl.compact[2],
        (unsigned long long)sl.wide[0],(unsigned long long)sl.wide[1],(unsigned long long)sl.wide[2],
        (unsigned long long)sl.returned[0],(unsigned long long)sl.returned[1],(unsigned long long)sl.returned[2]);
    for (int path = 0; path < 3; path++) {
        fprintf(stderr, "[surface-lamps] %s: path %d faces by corners", when, path);
        for (int i = 3; i < 9; i++) fprintf(stderr, " %llu", (unsigned long long)sl.corners_of[path][i]);
        fprintf(stderr, "; by number below 16, 32, 64, 128 and above");
        for (int i = 0; i < 5; i++) fprintf(stderr, " %llu", (unsigned long long)sl.band[path][i]);
        fprintf(stderr, "; block records lost to a new generation %llu, to another face %llu", (unsigned long long)sl.renewed[path], (unsigned long long)sl.displaced[path]);
        fprintf(stderr, "; groups reset for a new owner %llu, flicker alone %llu, the light table alone %llu, another input %llu", (unsigned long long)sl.reset[path][0],
                (unsigned long long)sl.reset[path][1], (unsigned long long)sl.reset[path][2], (unsigned long long)sl.reset[path][3]);
        fputc('\n', stderr);
    }
}

static void clear_grid(void);
static void chain_end(void);
static void note_channels(void);
static void map_reset(void) {
    if (sl.coarse) for (int i = 0; i < sl.W * sl.H; i++) free(sl.coarse[i].l);
    if (sl.medium) for (int i = 0; i < 16 * sl.W * sl.H; i++) free(sl.medium[i].l);
    free(sl.coarse), free(sl.medium), free(sl.medium_seen), free(sl.coarse_seen);
    sl.coarse = sl.medium = NULL, sl.medium_seen = sl.coarse_seen = NULL;
    if (sl.cache) memset(sl.cache, 0, CACHE_SLOTS * sizeof *sl.cache), memset(sl.cache_tag, 0, CACHE_SLOTS * sizeof *sl.cache_tag);
    if (sl.groups) memset(sl.groups, 0, sizeof *sl.groups);
    clear_grid();
    memset(sl.active, 0, sizeof sl.active);
    memset(sl.last, 0, sizeof sl.last), memset(sl.last2, 0, sizeof sl.last2);
    sl.source.kind = 0, sl.channel.set = 0, sl.clip.active = 0;
    sl.last_medium_entry = sl.last_coarse_entry = 0;
}
/* The map the engine holds; lists are rebuilt when it changes. */
static void sr_bake(void);
static unsigned sr_generation;
static int map_check(void) {
    const uint32_t M = r32(0x536064u);
    if (!M) return 0;
    const uint32_t grid = r32(M + 0x14), table = r32(M + 0x84);
    const int W = r16(M + 8), H = r16(M + 0xA), ox = s16(0x536040u), oz = s16(0x53603Cu);
    if (!grid || !table || W <= 0 || H <= 0 || W > 512 || H > 512) return 0;
    const uint32_t mission = r32(0x509E88u);
    if (mission == sl.mission && M == sl.M && grid == sl.grid && table == sl.table && W == sl.W && H == sl.H && ox == sl.ox && oz == sl.oz && sl.coarse) {
        if (sr_generation != gp_render_surface_generation() && (gp_render_surface_relief() & 2)) {
            sr_generation = gp_render_surface_generation();
            sr_bake();
        }
        return 1;
    }
    if (sl.coarse) summary("map changed");
    map_reset();
    sl.mission = mission;
    sl.M = M, sl.grid = grid, sl.table = table, sl.W = W, sl.H = H, sl.ox = ox, sl.oz = oz;
    sl.coarse = calloc((size_t)W * H, sizeof *sl.coarse);
    sl.medium = calloc((size_t)16 * W * H, sizeof *sl.medium);
    sl.medium_seen = calloc((size_t)16 * W * H, 1), sl.coarse_seen = calloc((size_t)W * H, 1);
    if (!sl.coarse || !sl.medium || !sl.medium_seen || !sl.coarse_seen) { map_reset(); sl.M = 0; return 0; }
    if (sl.trace) fprintf(stderr, "[surface-lamps] map %ux%u cells, origin cell (%d, %d)\n", W, H, ox, oz);
    sr_generation = gp_render_surface_generation();
    if (gp_render_surface_relief() & 2) sr_bake();
    return 1;
}
static uint32_t cell_entry(int cx, int cz) {
    if (cx < 0 || cz < 0 || cx >= sl.W || cz >= sl.H) return 0;
    return sl.grid + 2u * (uint32_t)(sl.W * (sl.H - cz - 1) + cx);
}
static void decode(uint32_t record, int32_t *x, int32_t *y, int32_t *z) {
    const uint32_t w = r32(record);
    *x = ((int32_t)w >> 22) * 128;
    *y = ((int32_t)(w << 10) >> 20) * 128;
    *z = ((int32_t)(w << 22) >> 22) * 128;
}
/* 4BF4DC: a quarter turn r of (x, z). */
static void turn(int32_t *x, int32_t *z, int r) {
    const int32_t a = *x, b = *z;
    switch (r & 3) {
    case 1: *x = b, *z = -a; break;
    case 2: *x = -a, *z = -b; break;
    case 3: *x = -b, *z = a; break;
    default: break;
    }
}
static uint64_t lamp_key(int cx, int cz, int sub, int k) {
    return ((uint64_t)(uint32_t)(cz * sl.W + cx) << 20) | ((uint64_t)(uint32_t)(sub + 1) << 12) | (uint64_t)(uint32_t)k;
}

typedef struct { lamp *l; int n, cap; } grow;
static int push(grow *g, lamp v) {
    if (g->n == g->cap) {
        const int cap = g->cap ? 2 * g->cap : 64;
        lamp *p = realloc(g->l, (size_t)cap * sizeof *p);
        if (!p) return 0;
        g->l = p, g->cap = cap;
    }
    g->l[g->n++] = v;
    return 1;
}
static void sub_centre(int i, int t, int32_t *x, int32_t *z) {
    *x = (i & 3) * 32768 - 49152;
    *z = 65536 - ((i >> 2) * 32768 + 16384);
    turn(x, z, t);
}
/* 4C09EC: the lamps of the neighbour (cx + dx, cz + dz) whose 2R reaches the
 * cell (cx, cz), at most 10, in the engine's order and replacement. */
static void gather(grow *g, int cx, int cz, int dx, int dz) {
    const uint32_t e = cell_entry(cx + dx, cz + dz);
    if (!e) return;
    const uint32_t M = sl.M;
    const int32_t CX = ((cx + sl.ox) * 131072) + 65536, CZ = ((cz + sl.oz) * 131072) + 65536;
    const int32_t ox = dx * 0x20000, oz = dz * 0x20000;
    const uint8_t type = r8(e);
    const int8_t attr = (int8_t)r8(e + 1);
    const int t = attr & 3;
    const int32_t ch = (int32_t)(attr >> 2) * 2048;
    struct { lamp l; int32_t d; } held[10];
    int n = 0;
    /* The test for both parts: at an edge the axis distance, at a corner the
     * octagonal one, against the reach of 2R. */
#define REACH(x, z, R, d) do { int32_t lim; \
        if (dx && dz) d = sl_oct2((x) + ox, (z) + oz), lim = 0x16A0A; \
        else if (dx) d = (x) + ox, lim = 0x10000; \
        else d = (z) + oz, lim = 0x10000; \
        d = sl_abs(d); ok = lim > d - 2 * (int32_t)(R); } while (0)
    {
        const uint32_t start = r16(r32(M + 0x78) + 2u * type), count = r8(r32(M + 0x6C) + type);
        for (uint32_t k = 0; k < count && n < 10; k++) {
            const uint32_t rec = sl.table + 8u * (start + k);
            int32_t x, y, z, d; int ok;
            decode(rec, &x, &y, &z);
            turn(&x, &z, t);
            const uint16_t R = r16(rec + 6);
            if (!R) continue;
            REACH(x, z, R, d);
            if (!ok) continue;
            held[n].l = (lamp){ CX + x + ox, y + ch, CZ + z + oz, r16(rec + 4), R, lamp_key(cx + dx, cz + dz, -1, (int)k) };
            held[n++].d = d;
        }
    }
    const uint32_t cell = r32(M + 0x18) + 32u * type;
    for (int i = 0; i < 16; i++) {
        const uint8_t st = r8(cell + 2u * (uint32_t)i);
        const int8_t sa = (int8_t)r8(cell + 2u * (uint32_t)i + 1);
        const int32_t sh = (int32_t)(sa >> 2) * 2048;
        int32_t scx, scz;
        sub_centre(i, t, &scx, &scz);
        const uint32_t start = r16(r32(M + 0x7C) + 2u * st), count = r8(r32(M + 0x70) + st);
        for (uint32_t k = 0; k < count; k++) {
            const uint32_t rec = sl.table + 8u * (start + k);
            int32_t x, y, z, d; int ok;
            decode(rec, &x, &y, &z);
            turn(&x, &z, ((uint8_t)sa + t) & 3);
            x += scx, z += scz;
            const uint16_t R = r16(rec + 6);
            if (!R) continue;
            REACH(x, z, R, d);
            if (!ok) continue;
            int slot = n;
            if (n >= 10) {
                int32_t worst = -999999; slot = -1;
                for (int j = 0; j < 10; j++) if (held[j].d > worst) worst = held[j].d, slot = j;
                if (slot < 0) continue;
            } else n++;
            held[slot].l = (lamp){ CX + x + ox, y + sh + ch, CZ + z + oz, r16(rec + 4), R, lamp_key(cx + dx, cz + dz, i, (int)k) };
            held[slot].d = d;
        }
    }
#undef REACH
    for (int j = 0; j < n; j++) push(g, held[j].l);
}
/* 4BF5F0's candidate list for the cell (cx, cz), in the engine's order. */
static const list *coarse_list(int cx, int cz) {
    if (cx < 0 || cz < 0 || cx >= sl.W || cz >= sl.H) return NULL;
    list *out = &sl.coarse[cz * sl.W + cx];
    if (out->built) return out;
    grow g = { 0 };
    const uint32_t M = sl.M, e = cell_entry(cx, cz);
    const int32_t CX = ((cx + sl.ox) * 131072) + 65536, CZ = ((cz + sl.oz) * 131072) + 65536;
    const uint8_t type = r8(e);
    const int8_t attr = (int8_t)r8(e + 1);
    const int t = attr & 3;
    const int32_t ch = (int32_t)(attr >> 2) * 2048;
    {
        const uint32_t start = r16(r32(M + 0x78) + 2u * type), count = r8(r32(M + 0x6C) + type);
        for (uint32_t k = 0; k < count; k++) {
            const uint32_t rec = sl.table + 8u * (start + k);
            int32_t x, y, z;
            decode(rec, &x, &y, &z);
            turn(&x, &z, t);
            if (!r16(rec + 6)) continue;
            push(&g, (lamp){ CX + x, y + ch, CZ + z, r16(rec + 4), r16(rec + 6), lamp_key(cx, cz, -1, (int)k) });
        }
    }
    static const int nb[8][2] = { { -1, 0 }, { 1, 0 }, { 0, 1 }, { 0, -1 }, { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    for (int i = 0; i < 8; i++) gather(&g, cx, cz, nb[i][0], nb[i][1]);
    const uint32_t cell = r32(M + 0x18) + 32u * type;
    for (int i = 0; i < 16; i++) {
        const uint8_t st = r8(cell + 2u * (uint32_t)i);
        const int8_t sa = (int8_t)r8(cell + 2u * (uint32_t)i + 1);
        const int32_t sh = (int32_t)(sa >> 2) * 2048;
        int32_t scx, scz;
        sub_centre(i, t, &scx, &scz);
        const uint32_t start = r16(r32(M + 0x7C) + 2u * st), count = r8(r32(M + 0x70) + st);
        for (uint32_t k = 0; k < count; k++) {
            const uint32_t rec = sl.table + 8u * (start + k);
            int32_t x, y, z;
            decode(rec, &x, &y, &z);
            turn(&x, &z, ((uint8_t)sa + t) & 3);
            if (!r16(rec + 6)) continue;
            push(&g, (lamp){ CX + x + scx, y + sh + ch, CZ + z + scz, r16(rec + 4), r16(rec + 6), lamp_key(cx, cz, i, (int)k) });
        }
    }
    out->l = g.l, out->n = g.n, out->built = 1;
    return out;
}
static int floor_shift(int32_t v, int s) { return v >> s; }
/* 4BFDD8: the medium block's six strongest at its centre (2-D, 2R). mx, mz
 * are absolute block numbers (position >> 15). */
static const list *medium_list(int mx, int mz) {
    const int cx = floor_shift(mx, 2) - sl.ox, cz = floor_shift(mz, 2) - sl.oz;
    if (cx < 0 || cz < 0 || cx >= sl.W || cz >= sl.H) return NULL;
    list *out = &sl.medium[(cz * sl.W + cx) * 16 + (mz & 3) * 4 + (mx & 3)];
    if (out->built) return out;
    const list *c = coarse_list(cx, cz);
    if (!c) return NULL;
    const int32_t MX = mx * 32768 + 16384, MZ = mz * 32768 + 16384;
    int32_t *f = malloc((size_t)(c->n ? c->n : 1) * sizeof *f);
    if (!f) return NULL;
    for (int k = 0; k < c->n; k++) f[k] = sl_falloff(sl_oct2(c->l[k].x - MX, c->l[k].z - MZ), 2 * (int32_t)c->l[k].radius);
    int slot[8];
    sl_choose(f, c->n, 6, slot);
    free(f);
    out->l = malloc(6 * sizeof *out->l);
    out->n = 0;
    if (out->l) for (int i = 0; i < 6; i++) if (slot[i] >= 0) out->l[out->n++] = c->l[slot[i]];
    out->built = 1;
    return out;
}

#include "relief_map.inc"
/* Trace: an engine cache entry against the port's list. The entry holds its
 * block's key at +8 and +0Ah (a medium block's absolute number, position >> 15;
 * a coarse cell's number within the grid) and its candidates at [+10h], 16
 * bytes each (x, y, z relative to the block's frame, colour, R); the frame's
 * x and z are the block's centre. The frame's y (the block's height) is not
 * rebuilt: y must differ from the port's by the same amount for every lamp. */
static int same_lamp(const lamp *a, int32_t x, int32_t z, uint16_t colour, uint16_t R) {
    return a->x == x && a->z == z && a->colour == colour && a->radius == R;
}
static void compare_entry(uint32_t entry, int32_t fx, int32_t fz, const list *mine, uint8_t *seen, uint64_t *matched, uint64_t *differed,
                          uint64_t *order, uint64_t *compares, const char *what) {
    const int n = r16(entry + 0xC);
    const uint32_t cands = r32(entry + 0x10);
    int result = 1, unordered = 1;
    if (!mine || n != mine->n || !cands) result = 0, unordered = 0;
    else {
        const int32_t dy = n ? s32(cands + 4) - mine->l[0].y : 0;
        for (int i = 0; i < n && result; i++) {
            const uint32_t c = cands + 16u * (uint32_t)i;
            if (!same_lamp(&mine->l[i], fx + s32(c), fz + s32(c + 8), r16(c + 12), r16(c + 14)) || s32(c + 4) - mine->l[i].y != dy) result = 0;
        }
        for (int i = 0; i < n && !result && unordered; i++) {
            const uint32_t c = cands + 16u * (uint32_t)i;
            int found = 0;
            for (int j = 0; j < n && !found; j++) found = same_lamp(&mine->l[j], fx + s32(c), fz + s32(c + 8), r16(c + 12), r16(c + 14));
            if (!found) unordered = 0;
        }
    }
    (*compares)++;
    if (*seen == 2 || (*seen && result)) return;
    if (*seen == 1) (*matched)--;
    *seen = result ? 1 : 2;
    if (result) (*matched)++;
    else {
        (*differed)++;
        if (unordered) (*order)++;
        static int reports;
        if (reports++ < 12) {
            fprintf(stderr, "[surface-lamps] %s list at (%d, %d) differs: engine %d lamps, port %d%s\n", what, fx, fz, n, mine ? mine->n : -1,
                unordered ? " (same lamps, other order)" : "");
            for (int i = 0; i < n && i < 12 && cands; i++) {
                const uint32_t c = cands + 16u * (uint32_t)i;
                fprintf(stderr, "[surface-lamps]   engine %d: (%d, rel %d, %d) colour %04x R %u", i, fx + s32(c), s32(c + 4), fz + s32(c + 8), r16(c + 12), r16(c + 14));
                if (mine && i < mine->n) fprintf(stderr, " | port (%d, %d, %d) colour %04x R %u", mine->l[i].x, mine->l[i].y, mine->l[i].z, mine->l[i].colour, mine->l[i].radius);
                fputc('\n', stderr);
            }
        }
    }
}
static void trace_lists(void) {
    if (!sl.trace) return;
    const uint32_t me = r32(0x8003B4u);
    if (me && r16(me + 0xC) && (me != sl.last_medium_entry || r32(me + 8) != sl.last_medium_stamp)) {
        sl.last_medium_entry = me, sl.last_medium_stamp = r32(me + 8);
        const int mx = s16(me + 8), mz = s16(me + 0xA);
        const int cx = floor_shift(mx, 2) - sl.ox, cz = floor_shift(mz, 2) - sl.oz;
        if (cx >= 0 && cz >= 0 && cx < sl.W && cz < sl.H)
            compare_entry(me, mx * 32768 + 16384, mz * 32768 + 16384, medium_list(mx, mz),
                &sl.medium_seen[(cz * sl.W + cx) * 16 + (mz & 3) * 4 + (mx & 3)],
                &sl.lists_medium_matched, &sl.lists_medium_differed, &sl.lists_medium_order, &sl.compares_medium, "medium");
    }
    const uint32_t ce = r32(0x8003ACu);
    if (ce && r16(ce + 0xC) && (ce != sl.last_coarse_entry || r32(ce + 8) != sl.last_coarse_stamp)) {
        sl.last_coarse_entry = ce, sl.last_coarse_stamp = r32(ce + 8);
        const int cx = s16(ce + 8), cz = s16(ce + 0xA);
        if (cx >= 0 && cz >= 0 && cx < sl.W && cz < sl.H)
            compare_entry(ce, ((cx + sl.ox) * 131072) + 65536, ((cz + sl.oz) * 131072) + 65536, coarse_list(cx, cz), &sl.coarse_seen[cz * sl.W + cx],
                &sl.lists_coarse_matched, &sl.lists_coarse_differed, &sl.lists_coarse_order, &sl.compares_coarse, "coarse");
    }
}

/* 476DFC/47725C fill the grid in camera space. The projection scales
 * the rows of 53DEA4, so the transpose alone is not its inverse. */
static int grid_offset(const uint8_t *record, int32_t out[3]) {
    static int16_t basis[9];
    static double inverse[3][3];
    static int valid;
    if (!valid || memcmp(basis, at(0x53DEA4u), sizeof basis)) {
        memcpy(basis, at(0x53DEA4u), sizeof basis);
        for (int i = 0; i < 3; i++) {
            const int16_t *a = basis + 3 * ((i + 1) % 3), *b = basis + 3 * ((i + 2) % 3);
            for (int j = 0; j < 3; j++) {
                int k = (j + 1) % 3, l = (j + 2) % 3;
                inverse[i][j] = (double)a[k] * b[l] - (double)a[l] * b[k];
            }
        }
        double det = 0;
        for (int i = 0; i < 3; i++) det += basis[i] * inverse[0][i];
        valid = det != 0;
        if (!valid) return 0;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) inverse[i][j] *= 16384.0 / det;
    }
    for (int i = 0; i < 3; i++) {
        double v = 0;
        for (int j = 0; j < 3; j++) v += inverse[i][j] * b16s(record + 0x18 + 2 * j);
        out[i] = (int32_t)lround(v);
    }
    return 1;
}
/* 4C2414 on a light entry's direction. */
static uint32_t dot_with(uint32_t normal, const int16_t d[3]) {
    const int32_t s = s16(normal) * d[0] + s16(normal + 2) * d[1] + s16(normal + 4) * d[2];
    return (uint32_t)(s >> 14);
}
/* 482180, as lit() reproduces it, for moving lights of types 2 and 4. */
#define SX16(v) ((uint32_t)(int32_t)(int16_t)(uint16_t)(v))
#define SAR(v, n) ((uint32_t)((int32_t)(uint32_t)(v) >> (n)))
#define NEG16(v) ((int16_t)(uint16_t)(v) < 0)
#define ROUND(w) (NEG16(w) ? 0xFFFFE000u : 0x2000u)
static uint32_t curve(uint32_t x) {
    uint32_t eax = x, ebx = eax;
    if ((int16_t)(uint16_t)eax > 0x4000) ebx = 0x4000;
    else { eax = SX16(eax); if ((int32_t)eax < (int32_t)0xFFFFC000u) ebx = 0xFFFFC000u; }
    eax = SX16(ebx);
    const uint32_t sign = (int32_t)eax < 0 ? 0xFFFFFFFFu : 0;
    eax = (eax ^ sign) - sign;
    if ((int16_t)(uint16_t)eax > 0x3C00) {
        eax -= 0x3C00; eax = SAR(SX16(eax) << 14, 14);
        eax = (eax & 0xFFFF0000u) | r16(eax * 2 + 0x522912u);
    } else {
        eax = SAR(SX16(eax) << 12, 14);
        eax = (eax & 0xFFFF0000u) | r16(eax * 2 + 0x520B12u);
    }
    if (NEG16(ebx)) eax = 0u - eax;
    eax = 0u - eax;
    eax = (eax & ~0xFF00u) | ((((eax >> 8) + 0x40u) & 0xFFu) << 8);
    return eax;
}
/* lit()'s term for one light entry (before the fade), as the engine computes
 * it for the whole face: the moving lights keep it at every corner. */
static uint16_t engine_term(uint32_t normal, uint32_t L) {
    const int16_t dir[3] = { s16(L), s16(L + 2), s16(L + 4) };
    uint32_t d = dot_with(normal, dir);
    const uint32_t type = r32(L + 0xB);
    if (type == 1 || type == 2 || type == 4) {
        if (type == 1 && NEG16(d)) return 0;
        uint32_t a = SX16(d);
        const uint32_t sign = (int32_t)a < 0 ? 0xFFFFFFFFu : 0;
        a = (a ^ sign) - sign;
        if ((int32_t)a > 0x4000) d = (int16_t)(uint16_t)d > 0 ? 0x4000u : 0xFFFFC000u;
        else d = SX16(d);
        if (type != 1) {
            uint32_t x = curve(SX16(d));
            x = (x & 0xFFFF0000u) | (uint16_t)((int16_t)(uint16_t)x >> 1);
            if (type == 2) { x = SX16(x); x += SAR(x, 1); }
            x &= 0xFFFFu; x += 8; x = SAR(x, 4);
            d = (x & 0xFFFF0000u) | r16(x * 2 + 0x51EB10u);
        }
        const uint32_t rnd = ROUND((uint16_t)d ^ r16(L + 6));
        d = SAR(SAR(r32(L + 4), 16) * SX16(d) + rnd, 14);
        if (type != 1 && NEG16(d)) d = 0;
    }
    return (uint16_t)d;
}

/* The corner cache: per corner (and for a piece, its lamps), the weighted
 * strengths before flicker; the colour is kept until a contributing
 * channel's flicker factor, the moving lights or the fade change. */
static uint64_t key_hash(const corner_key *k) {
    uint64_t h = (uint32_t)k->x * 0x9e3779b185ebca87ull ^ (uint32_t)k->z * 0xc2b2ae3d27d4eb4full;
    h ^= (uint32_t)k->y * 0x165667b19e3779f9ull ^ (uint16_t)k->dot ^ k->keep;
    for (int i = 0; i < 3; i++) h = (h ^ k->lamps[i]) * 0x9e3779b185ebca87ull;
    return h >> 32;
}
/* Each slot has a 16-bit tag beside the entries: 0 while the slot is empty,
 * otherwise bits of its key's hash. The search reads an entry only where
 * the tag matches, so a corner that is not in its first slot costs no other
 * entry's lines. The slot found is the one a search of the entries finds:
 * the first in probe order that is empty or holds the key. */
static inline uint16_t key_tag(uint64_t h) { return (uint16_t)((h >> 16) | 1u); }
/* The two lines a kept colour reads, of the slot the search below will most
 * likely return, ahead of cache_find and corner_colour. A hint only. */
static inline void cache_fetch(const corner_key *k) {
    const uint64_t h = key_hash(k);
    const uint16_t tag = key_tag(h);
    for (unsigned i = 0; i < 8; i++) {
        const uint32_t slot = (uint32_t)(h + i) & (CACHE_SLOTS - 1);
        const uint16_t t = sl.cache_tag[slot];
        if (!t || t == tag) {
            const char *e = (const char *)&sl.cache[slot];
            SL_FETCH(e); SL_FETCH(e + 64);
            return;
        }
    }
}
static corner_entry *cache_find(const corner_key *k, int *fresh) {
    const uint64_t h = key_hash(k);
    const uint16_t tag = key_tag(h);
    corner_entry *oldest = NULL;
    for (unsigned i = 0; i < CACHE_PROBE; i++) {
        const uint32_t slot = (uint32_t)(h + i) & (CACHE_SLOTS - 1);
        const uint16_t t = sl.cache_tag[slot];
        if (!t) { oldest = &sl.cache[slot]; break; }
        if (t == tag) {
            corner_entry *e = &sl.cache[slot];
            if (!memcmp(&e->key, k, sizeof *k)) { *fresh = 0; e->used = ++sl.clock; return e; }
        }
    }
    if (!oldest) {
        /* Neither the key nor an empty slot in the window: the least recently used of it. */
        oldest = &sl.cache[h & (CACHE_SLOTS - 1)];
        for (unsigned i = 1; i < CACHE_PROBE; i++) {
            corner_entry *e = &sl.cache[(h + i) & (CACHE_SLOTS - 1)];
            if (e->used < oldest->used) oldest = e;
        }
        sl.clears++;
    }
    oldest->key = *k;
    oldest->used = ++sl.clock;
    oldest->coloured = 0;
    sl.cache_tag[oldest - sl.cache] = tag;
    *fresh = 1;
    return oldest;
}
static uint32_t colour_sig(const corner_entry *e, const sl_light_term *moving, int nm, int fade_on, int32_t fade) {
    uint32_t h = 2166136261u;
#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIX(fade_on); MIX(fade_on ? fade : 0); MIX(nm);
    for (int i = 0; i < e->n; i++) if (e->l[i].channel) MIX(r16(0x57EDF0u + 2u * e->l[i].channel));
    for (int i = 0; i < nm; i++) { MIX(moving[i].term); MIX(moving[i].rgb[0] | moving[i].rgb[1] << 8 | moving[i].rgb[2] << 16); }
#undef MIX
    return h;
}
static void corner_colour(corner_entry *e, const sl_light_term *moving, int nm, int fade_on, int32_t fade,
                          const uint8_t *flat, uint8_t out[3]) {
    /* A digest is useful for tracing, but a cache hit must compare
     * every changing input, including the flat half of Middle. */
    const uint32_t fade_key = fade_on ? (uint32_t)fade : 65536u;
    const uint32_t flat_key = flat ? 0x1000000u | flat[0] | ((uint32_t)flat[1] << 8) | ((uint32_t)flat[2] << 16) : 0;
    int valid = e->coloured && e->fade_key == fade_key && e->flat_key == flat_key && e->nm == nm;
    /* Every lamp with a flicker channel still has the factor the colour was
     * worked out from: read from the entry's short list when it holds them all. */
    if (valid && e->flickers <= FLICKERS) {
        for (unsigned i = 0; i < e->flickers; ++i)
            if (e->flicker_factor[i] != s16(0x57EDF0u + 2u * e->flicker_channel[i])) valid = 0;
    } else for (int i = 0; valid && i < e->n; ++i)
        if (e->l[i].channel && e->factors[i] != s16(0x57EDF0u + 2u * e->l[i].channel)) valid = 0;
    for (int i = 0; valid && i < nm; ++i)
        if (e->moving[i].term != moving[i].term || memcmp(e->moving[i].rgb,moving[i].rgb,3)) valid = 0;
    if (valid) { memcpy(out,e->rgb,3); sl.colours_kept++; return; }
    e->fade_key = fade_key;
    e->flat_key = flat_key;
    e->nm = (uint8_t)nm;
    if (nm) memcpy(e->moving,moving,nm*sizeof *moving);
    if (sl.samples) e->sig = colour_sig(e,moving,nm,fade_on,fade) ^ flat_key;
    sl_light_term t[POOL + 8];
    int n = 0;
    unsigned flickers = 0;
    for (int i = 0; i < e->n; i++) {
        e->factors[i] = s16(0x57EDF0u + 2u * e->l[i].channel);
        if (e->l[i].channel) {
            if (flickers < FLICKERS) e->flicker_channel[flickers] = e->l[i].channel, e->flicker_factor[flickers] = e->factors[i];
            flickers++;
        }
        t[n].term = sl_lamp_term(e->l[i].s, e->l[i].channel, e->factors[i], (uint32_t)(int32_t)e->l[i].dot);
        memcpy(t[n].rgb, e->l[i].rgb, 3);
        n++;
    }
    e->flickers = (uint8_t)flickers;
    for (int i = 0; i < nm; i++) t[n++] = moving[i];
    sl_tint(t, n, fade_on, fade, e->rgb);
    if (flat) sl_ground_midpoint(e->rgb, flat);
    e->coloured = 1;
    memcpy(out, e->rgb, 3);
    sl.colours_worked++;
}

/* Compare the output for a corner seen in consecutive game frames. Report
 * changed inputs separately, including a flat contribution to Middle that
 * may come from a different lamp. Evicted entries are new observations. */
static void sample_corner(const corner_entry *e, int fresh, int moving, int fade, const uint8_t rgb[3]) {
    corner_sample *prev = &sl.samples[e - sl.cache];
    if (!fresh && prev->frame == sl.frame_seen) return;
    sample_counts *c = &sl.counts[e->key.kind - 1];
    int flicker = 0;
    for (int i = 0; i < e->n; i++) flicker |= e->l[i].channel != 0;
    if (!fresh && prev->frame + 1 == sl.frame_seen) {
        c->compared++;
        if (memcmp(prev->rgb, rgb, 3)) {
            c->changes++;
            if (prev->input == e->sig) c->unexpected++;
            else if (prev->moving || moving) c->moving++;
            else if (prev->fade != fade) c->fade++;
            else if (flicker || prev->flicker) c->flicker++;
            else c->other_input++;
        }
    }
    c->digest = (c->digest ^ (rgb[0] | rgb[1] << 8 | rgb[2] << 16)) * 1099511628211ull;
    prev->frame = sl.frame_seen;
    memcpy(prev->rgb, rgb, 3);
    prev->input = e->sig;
    prev->moving = moving;
    prev->fade = fade;
    prev->flicker = flicker;
}

/* The light table's entry for a lamp of strength s: the word after flicker
 * and the colour bytes. */
static void entry_of(const lamp *l, int32_t s, int32_t *word, uint8_t rgb[3]) {
    const uint8_t channel = (uint8_t)l->radius;
    if (channel) s = sl_flicker(s, s16(0x57EDF0u + 2u * channel));
    *word = sl_word(s);
    sl_rgb(l->colour, rgb);
}
/* Match the chosen lamps with the draw's light table: static[i] is the lamp
 * index (into chosen) of entry i, or -1 for a light that is not one of them.
 * Returns the number of chosen lamps found. */
static int match_table(uint32_t lights, uint32_t count, const lamp *const *chosen, const int32_t *s, int m, int *which) {
    int used[3] = { 0, 0, 0 }, found = 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t L = lights + 15u * i;
        which[i] = -1;
        if (r32(L + 0xB) != 1) continue;
        for (int j = 0; j < m; j++) {
            if (used[j] || s[j] <= 0) continue;
            int32_t word; uint8_t rgb[3];
            entry_of(chosen[j], s[j], &word, rgb);
            if (s16(L + 6) == word && r8(L + 8) == rgb[0] && r8(L + 9) == rgb[1] && r8(L + 10) == rgb[2]) { used[j] = 1, which[i] = j, found++; break; }
        }
    }
    return found;
}

/* A new game frame (gp_render_surface_frame moved on): the last frame's
 * counts, and a channel no face took. */
static void frame_check(void) {
    configure();
    const uint64_t f = gp_render_surface_frame();
    if (f == sl.frame_seen) return;
    sl.frame_seen = f;
    memset(sl.active, 0, sizeof sl.active);
    chain_end();
    note_channels();
    if (sl.trace && (sl.frame_worked || sl.frame_reused))
        fprintf(stderr, "[surface-lamps] frame %llu: corners worked out %llu, reused %llu\n", (unsigned long long)sl.frames,
            (unsigned long long)sl.frame_worked, (unsigned long long)sl.frame_reused);
    if (sl.samples) {
        for (int i = 0; i < 2; i++) {
            sample_counts *c = &sl.counts[i];
            fprintf(stderr, "[surface-lamps] sample %llu %s pairs=%u changed=%u flicker-capable=%u moving=%u fade=%u other-input=%u unexpected=%u rgb=%016llx\n",
                (unsigned long long)sl.frames, i ? "pieces" : "ground", c->compared, c->changes, c->flicker,
                c->moving, c->fade, c->other_input, c->unexpected, (unsigned long long)c->digest);
        }
        memset(sl.counts, 0, sizeof sl.counts);
    }
    sl.frames++;
    sl.frame_worked = sl.frame_reused = 0;
    sl.seen.generation++;
    if (sl.trace && sl.frames % 300 == 0) {
        summary("so far");
        fprintf(stderr, "[surface-lamps] piece selections reused %llu, calculated %llu\n",
                (unsigned long long)sl.choices_kept, (unsigned long long)sl.choices_made);
    }
    if (sl.channel.set) sl.stale++, sl.channel.set = 0;
}
/* Shared ground corners: the same lattice point must get the same colour
 * from every tile in a frame. */
static void seen_corner(int32_t x, int32_t y, int32_t z, const uint8_t rgb[3], int32_t fade, int moving) {
    const uint32_t h = ((uint32_t)(x >> 12) * 2654435761u ^ (uint32_t)(z >> 12) * 40503u ^ (uint32_t)(y >> 6)) & (SEEN_SLOTS - 1);
    for (unsigned i = 0; i < SEEN_SLOTS; i++) {
        const uint32_t k = (h + i) & (SEEN_SLOTS - 1);
        if (sl.seen.gen[k] != sl.seen.generation) {
            sl.seen.gen[k] = sl.seen.generation, sl.seen.x[k] = x, sl.seen.y[k] = y, sl.seen.z[k] = z;
            sl.seen.fade[k] = fade; sl.seen.moving[k] = moving;
            memcpy(sl.seen.rgb[k], rgb, 3);
            return;
        }
        if (sl.seen.x[k] == x && sl.seen.y[k] == y && sl.seen.z[k] == z) {
            if (memcmp(sl.seen.rgb[k], rgb, 3)) {
                sl.disagree++;
                if (sl.seen.fade[k] != fade) sl.different_fade++;
                else if (moving || sl.seen.moving[k]) sl.different_moving++;
            }
            return;
        }
    }
}

/* The register ABI is live only at the lifted call boundary. Read the
 * object and index there, before the engine reuses its block frame. */
enum { OTHER, VEHICLE, TILE, PIECE, MISMATCH };
void __real_sub_004BEE54(void);
void __real_sub_004C0ED8(void);
void __real_sub_00491EF0(void);
void __real_sub_0048C264(void);
void __real_sub_004C2EA4(void);

void __wrap_sub_00491EF0(void) {
    __real_sub_00491EF0();
    sl.source.kind = OTHER;
}
void __wrap_sub_004C0ED8(void) {
    __real_sub_004C0ED8();
    sl.source.kind = VEHICLE;
}
static int record_matches(uint32_t record) {
    unsigned used = 0;
    for (int j = 0; j < 3; j++) {
        int strength = r8(record + 4 + j);
        if (!strength) continue;
        int k;
        for (k = 0; k < sl.source.m; k++) {
            const lamp *l = sl.source.chosen[k];
            if (!(used & (1u << k)) && sl.source.strength[k] == strength &&
                (uint8_t)l->radius == r8(record + j) && l->colour == r16(record + 14 + 8 * j)) break;
        }
        if (k == sl.source.m) return 0;
        used |= 1u << k;
    }
    for (int k = 0; k < sl.source.m; k++)
        if (sl.source.strength[k] && !(used & (1u << k))) return 0;
    return 1;
}
void __wrap_sub_004BEE54(void) {
    const uint32_t obj = g_eax, index = g_edx, inst = g_ebx;
    __real_sub_004BEE54();
    sl.active[1] = sl.active[2] = NULL;
    sl.source.kind = OTHER;
    if (!gp_render_surface_lamps() || !obj) return;
    frame_check();
    if (!sl.cache || !map_check()) return;
    if (sl.trace) trace_lists();
    const uint32_t level = r32(obj + 16), count = r32(0x525718u);
    if (level > 3 || count > 3) return;
    sl.source.count = count;
    memcpy(sl.source.table, at(0x541CCCu), count * 15);
    if (level == 3) { sl.source.kind = TILE; return; }
    const uint32_t cache = r32(level == 0 ? 0x8003ACu : level == 1 ? 0x8003B4u : 0x8003B0u);
    if (!cache) return;
    const uint32_t record = level == 2 ? cache + 12 : r32(cache + 0x14) + 32 * index;
    int32_t x = s32(obj), y = s32(obj + 4), z = s32(obj + 8);
    int turn_count = r16(obj + 12) & 3;
    const list *li = level ? medium_list(x >> 15, z >> 15) : coarse_list((x >> 17) - sl.ox, (z >> 17) - sl.oz);
    if (!li || !record) return;
    int flat = 0;
    uint16_t angle = (uint16_t)(turn_count << 14);
    if (level != 2) {
        if (!inst || inst != r32(obj + 0x30) + 20 * index) return;
        int32_t dx = s32(inst), dz = s32(inst + 8);
        turn(&dx, &dz, turn_count);
        x += dx; y += s32(inst + 4); z += dz;
        angle += r16(inst + 12);
        if (!level) {
            const uint32_t handle = r32(r32(sl.M + 0x88) + 12u * r16(inst + 14));
            if (!handle || (r8(handle) & 3) || !r32(handle)) return;
            flat = r16(r32(handle) + 8) >= r32(0x8003A8u);
        }
    }
    /* The block owns the immutable ranked candidates for this map.
     * Still compare the live pre-flicker record on every use, even on a
     * hit. A different model can share an origin, but not a flat rule. */
    uint32_t h = (uint32_t)x * 2654435761u ^ (uint32_t)z * 2246822519u ^ (uint32_t)y * 3266489917u;
    struct piece_choice *p = NULL;
    int reuse = 0;
    if (sl.groups) {
        struct piece_choice *const set = &sl.groups->choice[h >> 22 << 1];
        uint8_t *const next = &sl.groups->choice_next[h >> 22];
        for (int i = 0; i < 2 && !reuse; i++) {
            p = set + i;
            reuse = p->block == li && p->x == x && p->y == y && p->z == z && p->flat == flat;
        }
        if (reuse) *next = (uint8_t)(p == set);
        else p = set + (*next & 1), *next ^= 1;
    }
    if (reuse) sl.choices_kept++;
    else sl.choices_made++;
    if (reuse && !sl.trace) {
        sl.source.m = p->m;
        memcpy(sl.source.chosen, p->lamp, sizeof p->lamp);
        memcpy(sl.source.strength, p->strength, sizeof p->strength);
    } else {
        sl.source.m = sl_choose_at(li->l, li->n, x, y, z, 0, flat, sl.source.chosen, sl.source.strength);
        if (p) {
            if (reuse && (p->m != sl.source.m || memcmp(p->lamp, sl.source.chosen, p->m * sizeof *p->lamp) ||
                          memcmp(p->strength, sl.source.strength, p->m * sizeof *p->strength))) sl.errors++;
            p->x = x; p->y = y; p->z = z; p->flat = flat; p->block = li; p->m = sl.source.m;
            memcpy(p->lamp, sl.source.chosen, sizeof p->lamp);
            memcpy(p->strength, sl.source.strength, sizeof p->strength);
        }
    }
    if (!record_matches(record)) {
        sl.record_bad++;
        sl.source.kind = MISMATCH;
        if (sl.detail && sl.record_bad <= 8)
            fprintf(stderr, "[surface-lamps] level %u origin %d,%d,%d cached %u,%u,%u selected %d,%d,%d\n",
                level,x,y,z,r8(record+4),r8(record+5),r8(record+6),sl.source.strength[0],sl.source.strength[1],sl.source.strength[2]);
        return;
    }
    sl.record_ok++;
    sl.source.kind = PIECE;
    sl.source.x = x; sl.source.y = y; sl.source.z = z;
    sl.source.mode = level == 2 ? 3 : flat ? 2 : level == 0 ? 1 : 0;
    sl.source.angle = angle;
    sl.source.rotation_ready = 0;
}

/* As in native_transform.c, format 2 uses signed references into three
 * consecutive axis arrays. 487B74 supplies the combined instance scale. */
static int piece_offset(uint32_t shape, uint32_t index, int32_t off[3]) {
    const uint32_t data = r32(shape + 0x22);
    const int format = r16(shape + 2) & 3;
    int32_t v[3];
    if (!data) return 0;
    if (format == 1) {
        for (int i = 0; i < 3; i++) v[i] = s16(data + index * 6 + 2 * i);
    } else if (format == 2) {
        uint32_t values = data + 6;
        const uint32_t refs = values + 2u * (r16(data) + r16(data + 2) + r16(data + 4)) + index * 6;
        for (int i = 0; i < 3; i++) {
            const uint16_t n = r16(data + 2 * i), k = r16(refs + 2 * i);
            if ((k & 0x7fff) >= n) return 0;
            v[i] = s16(values + 2 * (k & 0x7fff)) * ((k & 0x8000) ? -1 : 1);
            values += 2 * n;
        }
    } else return 0;
    if (!sl.source.rotation_ready) {
        const double radians = sl.source.angle * (6.28318530717958647692 / 65536.0);
        sl.source.cosine = cos(radians);
        sl.source.sine = sin(radians);
        sl.source.rotation_ready = 1;
    }
    const double c = sl.source.cosine, s = sl.source.sine, scale = r16(0x53E068u) / 256.0;
    off[0] = (int32_t)lround((c * v[0] + s * v[2]) * scale);
    off[1] = (int32_t)lround(v[1] * scale);
    off[2] = (int32_t)lround((c * v[2] - s * v[0]) * scale);
    return 1;
}

/* The transform reads this same span. Validate it once for the piece
 * instead of decoding, rotating and comparing every corner of every face.
 * Four-way sets by shape address (22 December 2026): two shapes in view no
 * longer replace each other's copy, which gave both a new stamp each time. */
static uint64_t model_stamp(uint32_t shape) {
    const unsigned fmt = r16(shape + 2) & 3, n = r16(0x53E052u);
    uint32_t data = r32(shape + 0x22);
    if (!data || !n || (fmt != 1 && fmt != 2)) return 0;
    unsigned size = 6*n;
    if (fmt == 2) size += 6 + 2u*(r16(data)+r16(data+2)+r16(data+4));
    if (size > MODEL_BYTES) return 0;
    const uint32_t first = (shape*2654435761u)>>25<<2;
    const uint32_t *shapes = &sl.groups->model_shape[first];
    lamp_model *set = &sl.groups->model[first], *m = NULL;
    for (int i=0;i<4 && !m;i++) if (shapes[i]==shape && set[i].stamp) m=set+i;
    if (!m) {
        m=set;
        for (int i=1;i<4;i++) if (set[i].age<m->age) m=set+i;
        sl.groups->model_shape[first+(uint32_t)(m-set)]=shape;
        m->size=0;
    }
    m->age=++sl.groups->stamp;
    if (m->size!=size || m->count!=n || m->format!=fmt || memcmp(m->bytes,at(data),size)) {
        m->size=size; m->count=n; m->format=fmt;
        memcpy(m->bytes,at(data),size);
        m->stamp=++sl.groups->stamp;
    }
    return m->stamp;
}
static void note_factor(lamp_group *g, uint8_t id) {
    if (!id || g->channels>=FACTORS+1) return;
    for (unsigned k=0;k<g->channels;k++) if (g->id[k]==id) return;
    unsigned k=g->channels++;
    if (k<FACTORS) {
        g->id[k]=id;
        g->value[k]=s16(0x57EDF0u+2u*id);
    }
}
/* Flicker states (22 December 2026, docs/SURFACE-SHADING.md#flicker-states).
 * Some channels switch between two values or climb and fall over the same
 * few, others take a new value each time. For a group that watches only the
 * first kind, a state that ends will come back, so its colours are kept: the
 * new state gets a group of its own. This only decides what is kept. A kept
 * group is used after the same comparisons as any other. */
enum { CHANNELS = 32, STATE_VALUES = 16 };
static struct {
    int16_t last[CHANNELS], seen[CHANNELS][STATE_VALUES];
    uint8_t at[CHANNELS];         /* the next entry of seen[] to replace */
    uint8_t fresh[CHANNELS];      /* one bit for each of the last eight changes: 1 when the value was not in seen[] */
} flicker;
static void note_channels(void) {
    for (unsigned c=1;c<CHANNELS;c++) {
        const int16_t v=s16(0x57EDF0u+2u*c);
        if (v==flicker.last[c]) continue;
        flicker.last[c]=v;
        int found=0;
        for (unsigned k=0;k<STATE_VALUES;k++) found|=flicker.seen[c][k]==v;
        flicker.fresh[c]=(uint8_t)(flicker.fresh[c]<<1|!found);
        if (!found) flicker.seen[c][flicker.at[c]++%STATE_VALUES]=v;
    }
}
static int states_return(const lamp_group *g) {
    if (!g->channels || g->channels>FACTORS) return 0;
    for (unsigned k=0;k<g->channels;k++)
        if (g->id[k]>=CHANNELS || __builtin_popcount(flicker.fresh[g->id[k]])>2) return 0;
    return 1;
}
static uint32_t state_hash(const lamp_group *g) {
    uint32_t h=0x6a09e667u;
    for (unsigned k=0;k<g->channels;k++) h=(h^((uint32_t)g->id[k]<<16|r16(0x57EDF0u+2u*g->id[k])))*0x9E3779B1u, h^=h>>15;
    return h;
}
static int same_factors(const lamp_group *g) {
    if (g->channels>FACTORS) return 0;
    for (unsigned k=0;k<g->channels;k++)
        if (g->value[k]!=s16(0x57EDF0u+2u*g->id[k])) return 0;
    return 1;
}
/* The engine fills one to three 15-byte entries. Every length is compared
 * inline, without reading past the entries. */
static inline int table_equal(const uint8_t *a,const uint8_t *b,unsigned count) {
    switch (count) {
    case 0: return 1;
    case 1: return !((ld64(a)^ld64(b)) | (ld64(a+7)^ld64(b+7)));
    case 2: return !((ld64(a)^ld64(b)) | (ld64(a+8)^ld64(b+8)) | (ld64(a+16)^ld64(b+16)) | (ld64(a+22)^ld64(b+22)));
    case 3: return !((ld64(a)^ld64(b)) | (ld64(a+8)^ld64(b+8)) | (ld64(a+16)^ld64(b+16)) |
                     (ld64(a+24)^ld64(b+24)) | (ld64(a+32)^ld64(b+32)) | (ld64(a+37)^ld64(b+37)));
    default: return !memcmp(a,b,count*15);
    }
}
static inline void copy_rgb(uint8_t *out,const uint8_t *in,unsigned n) {
    if (n==4) memcpy(out,in,12);
    else if (n==3) memcpy(out,in,9);
    else memcpy(out,in,3*n);
}
static inline face_block *block_of(const lamp_group *g) { return &sl.groups->block[g-sl.groups->group]; }
/* A group's inputs changed, or its slot has a new owner: one step of the
 * generation drops every face record of the block. The count never
 * returns to an earlier value with those records in place. */
static void renew(lamp_group *g) {
    g->stamp=++sl.groups->stamp;
    if (++g->gen>=GENERATIONS) {
        memset(block_of(g),0,sizeof(face_block));
        /* Every extension block is given up: the next use of one clears it. */
        memset(sl.groups->extension_owner,0,sizeof sl.groups->extension_owner);
        g->gen=1;
    }
}
/* The extension block of a piece's faces numbered 64 * run to 64 * run + 63, run 1 to 255. */
static face_block *extension_of(const lamp_group *g,uint32_t run) {
    group_store *const s=sl.groups;
    const uint32_t owner=(uint32_t)(g-s->group)<<8|run;
    const uint32_t set=(owner*0x9E3779B1u)>>23<<1;
    uint32_t i=set;
    if (s->extension_owner[i]!=owner && s->extension_owner[++i]!=owner) {
        i=set|s->extension_next[set>>1];
        memset(&s->extension[i],0,sizeof s->extension[i]);
        s->extension_owner[i]=owner;
    }
    s->extension_next[set>>1]=(uint8_t)(~i&1u);
    return &s->extension[i];
}
static inline int group_is(const lamp_group *t,int path,int32_t x,int32_t y,int32_t z,uint32_t shape,int relief) {
    return t->stamp && t->x==x && t->y==y && t->z==z && t->path==path && t->shape==shape && (path!=2 || t->relief==relief);
}
/* Draw order repeats from frame to frame. Each group remembers the one
 * opened after it and the face record lines that one used, so they are on
 * their way while this group's faces are drawn. Hints only: a wrong one
 * costs a wasted fetch, and the search runs as it does without them. */
static void chain_open(int path, lamp_group *g) {
    lamp_group *before=sl.last[path];
    if (before==g) return;
    if (before) {
        before->next=(uint16_t)(g-sl.groups->group+1);
        if (sl.last2[path]) sl.last2[path]->next_lines=sl.lines[path];
    }
    sl.last2[path]=before; sl.last[path]=g; sl.lines[path]=0;
    if (!g->next) return;
    const char *n=(const char *)&sl.groups->group[g->next-1], *b=(const char *)&sl.groups->block[g->next-1];
    SL_FETCH(n); SL_FETCH(n+64); SL_FETCH(n+128); SL_FETCH(n+192);
    for (uint32_t lines=g->next_lines;lines;lines&=lines-1) SL_FETCH(b+64*__builtin_ctz(lines));
}
static void chain_end(void) {
    for (int path=0;path<3;path++) {
        if (sl.last[path] && sl.last2[path]) sl.last2[path]->next_lines=sl.lines[path];
        sl.last[path]=sl.last2[path]=NULL; sl.lines[path]=0;
    }
}
static lamp_group *open_group(int path, int32_t x, int32_t y, int32_t z, uint32_t lights, uint32_t count) {
    if (!sl.groups || count>3) return NULL;
    const int wall=path==2;
    const uint32_t shape=wall?r32(0x53DFE4u):0;
    const uint16_t scale=wall?r16(0x53E068u):0;
    lamp_group *g=sl.active[path];
    if (g && g->x==x && g->y==y && g->z==z && g->path==path && g->shape==shape && g->scale==scale &&
        g->count==count && (!path || table_equal(g->table,at(lights),count))) return g->channels<=FACTORS?g:NULL;
    sl.active[path]=NULL;
    const uint64_t model=wall?model_stamp(shape):0;
    if (wall && !model) return NULL;
    const uint32_t h = (uint32_t)x*2654435761u ^ (uint32_t)z*2246822519u ^ (uint32_t)y*3266489917u ^ shape*0x27d4eb2du;
    const int relief = wall && (gp_render_surface_relief() & 1);
    /* Scramble the tile-aligned low bits and separate lifted tiles from
     * resident tiles, which can have the same centre. */
    const uint32_t mixed = (h ^ (h >> 16)) * 0x85ebca77u + path * 0x9e3779b1u + (unsigned)relief * 0x6a09e667u;
    const uint32_t first = mixed >> 22 << 2, tag = mixed | 1u;
    lamp_group *const groups=sl.groups->group, *const set=&groups[first];
    /* A key's first group is in one of the four slots of its set, and
     * names the group opened last for the key. The slot that the last
     * frame's order names is tried first. */
    g=NULL;
    lamp_group *home=NULL;
    const lamp_group *watched=NULL; /* the group whose flicker channels a new state takes over */
    uint32_t slot_tag=tag;
    const lamp_group *before=sl.last[path];
    if (before && before->next && group_is(&groups[before->next-1],path,x,y,z,shape,relief)) {
        g=&groups[before->next-1];
        ++sl.chained[path];
    }
    if (!g) {
        const uint32_t *tags=&sl.groups->tag[first];
        for (int i=0;i<4 && !home;i++) if (tags[i]==tag && group_is(set+i,path,x,y,z,shape,relief)) home=set+i;
        if ((g=home) && home->latest && group_is(&groups[home->latest-1],path,x,y,z,shape,relief)) {
            g=&groups[home->latest-1];
            home->age=sl.groups->stamp;
        }
    }
    if (g && !same_factors(g) && states_return(g)) {
        /* The same key in another state of its flickering lamps. */
        const uint32_t state=(mixed^state_hash(g))*0x85ebca77u, at_=state>>22<<2;
        lamp_group *found=NULL,*oldest=NULL;
        slot_tag=state|1u;
        for (uint32_t i=at_;i<at_+4 && !found;i++) {
            lamp_group *q=&groups[i];
            if (sl.groups->tag[i]==slot_tag && group_is(q,path,x,y,z,shape,relief) && same_factors(q)) found=q;
            else if (q!=g && q!=home && (!oldest || q->age<oldest->age)) oldest=q;
        }
        if (found) ++sl.returned[path];
        else { found=oldest; watched=g; }
        if (home) home->latest=(uint16_t)(found-groups+1);
        g=found;
    } else if (g) slot_tag=sl.groups->tag[g-groups];
    if (!g) {
        g=set;
        for (int i=1;i<4;i++) if (set[i].age<g->age) g=set+i;
    }
    ++sl.opens[path];
    if (g->stamp && g->x==x && g->y==y && g->z==z && g->path==path && g->shape==shape &&
        g->geometry==model && g->scale==scale && g->count==count && table_equal(g->table,at(lights),count) &&
        (wall ? (g->relief==relief && g->angle==sl.source.angle && g->m==sl.source.m && g->mode==sl.source.mode &&
                 !memcmp(g->chosen,sl.source.chosen,g->m*sizeof *g->chosen)) :
                eq6(g->down,at(0x526D4Eu))) && same_factors(g)) {
        ++sl.reused[path];
    } else {
        /* A block holds records of one layout. With the other layout's bytes
         * gone, a head can only be one this group wrote. */
        if ((g->path==2)!=wall) memset(block_of(g),0,sizeof(face_block));
        if (sl.trace) {
            const int same=group_is(g,path,x,y,z,shape,relief) && g->geometry==model && g->scale==scale && g->count==count &&
                (wall ? (g->angle==sl.source.angle && g->m==sl.source.m && g->mode==sl.source.mode &&
                         !memcmp(g->chosen,sl.source.chosen,g->m*sizeof *g->chosen)) : eq6(g->down,at(0x526D4Eu)));
            const int table=same && table_equal(g->table,at(lights),count);
            ++sl.reset[path][!group_is(g,path,x,y,z,shape,relief) ? 0 : table ? 1 : same && same_factors(g) ? 2 : 3];
        }
        renew(g);
        sl.groups->tag[g-groups]=slot_tag;
        g->prepared=0; g->latest=0;
        g->x=x; g->y=y; g->z=z; g->shape=shape; g->geometry=model; g->scale=scale;
        g->path=(uint8_t)path; g->count=(uint8_t)count; g->channels=0;
        memcpy(g->table,at(lights),count*15);
        if (wall) {
            g->relief=(uint8_t)relief;
            g->mode=(uint8_t)sl.source.mode; g->angle=sl.source.angle; g->m=(uint8_t)sl.source.m;
            memcpy(g->chosen,sl.source.chosen,g->m*sizeof *g->chosen);
            for (unsigned j=0;j<g->m;j++) note_factor(g,(uint8_t)g->chosen[j]->radius);
        } else memcpy(g->down,at(0x526D4Eu),6);
        /* The same list in the same order gives each state the same hash. */
        if (watched) for (unsigned k=0;k<watched->channels;k++) note_factor(g,watched->id[k]);
    }
    g->age=++sl.groups->stamp;
    sl.active[path]=g;
    chain_open(path,g);
    return g;
}
/* A face with more than four corners, or a face number beyond the group's
 * block: the four-way overflow set. A recycled entry still has to match the
 * group's stamp, the fade, the indices or points and the normal. */
static lamp_result *overflow_slot(lamp_group *g, uint32_t key) {
    const uint32_t index = (uint32_t)(g - sl.groups->group);
    uint32_t h = index * 0x9e3779b1u + key * 0x85ebca77u;
    lamp_result *set = &sl.groups->overflow[(h >> 20) * 4], *f = set;
    for (unsigned i = 0; i < 4; i++) {
        if (set[i].stamp == g->stamp && set[i].slot == key) return set + i;
        if (set[i].stamp < f->stamp) f = set + i;
    }
    f->stamp = 0;
    f->slot = key;
    return f;
}
static void store_result(lamp_result *f,lamp_group *g,int hit,unsigned n,const uint8_t *rgb,uint32_t normal,uint32_t fade) {
    if (hit && memcmp(f->rgb,rgb,n*3)) ++sl.errors;
    f->stamp=g->stamp; f->n=(uint8_t)n; f->fade=fade;
    memcpy(f->normal,at(normal),6); copy_rgb(&f->rgb[0][0],rgb,n);
}

/* Most cells repeat a small set of local grid offsets. Keep the exact
 * inverse-basis solution once per distinct tuple. A code represents a
 * lattice point relative to an aligned centre. Half-height ties and
 * unaligned or exceptional vertices stay on the original path.
 *
 * About 25 tuples are in use under one camera basis, and the table is empty
 * after every change of basis. A tuple goes to the first free entry from its
 * own on, so two tuples with one hash keep both entries (22 December 2026:
 * with one entry a hash they replaced each other, 1,828 times a frame in the
 * city at 4K, whose scaled basis gives other hashes than 1080p's 204). */
enum { GRID_SLOTS = 512, GRID_PROBE = 16 };
typedef struct { uint8_t in[6]; uint32_t point; } projection_entry;
static struct {
    uint8_t basis[18];
    projection_entry p[GRID_SLOTS];
} grid;
static void clear_grid(void) { memset(&grid,0,sizeof grid); }
static uint32_t grid_solve(const uint8_t *rec,projection_entry *entry) {
    int32_t off[3];
    if (!grid_offset(rec,off) || (off[1]&63)==32 || !sl_lattice(off,off+1,off+2)) return 0;
    if (off[0]<-8192 || off[0]>8192 || off[2]<-8192 || off[2]>8192 || off[1]<-2097152 || off[1]>2097088) return 0;
    memcpy(entry->in,rec+24,6);
    entry->point=1u+(uint32_t)(off[0]/4096+2)+5u*(uint32_t)(off[2]/4096+2)+32u*(uint16_t)(off[1]/64);
    return entry->point;
}
static inline uint32_t grid_point(const uint8_t *rec) {
    const uint8_t *p=rec+24;
    const uint32_t h=((uint32_t)b16s(p)*0x9e3779b1u ^ (uint32_t)b16s(p+2)*0x85ebca77u ^ (uint32_t)b16s(p+4)*0xc2b2ae3du)>>23;
    for (uint32_t i=0;i<GRID_PROBE;i++) {
        projection_entry *entry=&grid.p[(h+i)&(GRID_SLOTS-1)];
        if (!entry->point) return grid_solve(rec,entry);
        if (eq6(entry->in,p)) return entry->point;
    }
    return grid_solve(rec,&grid.p[h]);
}
/* The lattice codes of a tile face's corners: 0 when a corner has none or
 * the tile is not on the lattice, and the face is then never stored. */
static inline int tile_points(const lamp_group *g,const uint8_t *const *records,unsigned n,uint32_t point[8]) {
    if (!g || n<3 || ((g->x|g->z)&4095) || (g->y&63)) return 0;
    if (!eq18(at(0x53DEA4u),grid.basis)) {
        memcpy(grid.basis,at(0x53DEA4u),18);
        memset(grid.p,0,sizeof grid.p);
    }
    for (unsigned j=0;j<n;++j) if (!(point[j]=grid_point(records[j]))) return 0;
    return 1;
}
/* A stored face against this draw: every input the colours depend on, in one comparison. */
static inline int tile_is(const tile_face *a,const tile_face *b) {
    const uint8_t *p=(const uint8_t *)a, *q=(const uint8_t *)b;
    return !((ld64(p)^ld64(q)) | (ld64(p+8)^ld64(q+8)) | (ld64(p+16)^ld64(q+16)) |
             (ld64(p+24)^ld64(q+24)) | (ld64(p+32)^ld64(q+32)) | (ld64(p+37)^ld64(q+37)));
}
static inline int piece_is(const piece_face *a,const piece_face *b) {
    const uint8_t *p=(const uint8_t *)a, *q=(const uint8_t *)b;
    return !((ld64(p)^ld64(q)) | (ld64(p+8)^ld64(q+8)) | (uint64_t)(ld32(p+16)^ld32(q+16)));
}

/* A ground tile's corners; quiet: no reason counted when the light table is
 * not the tile's (489434's faces try this first). */
static int ground(const gp_surface_lamps_draw *draw, const uint8_t *const *records, unsigned n, uint8_t rgb[][3], int quiet) {
    if (sl.ground_disabled || sl.ground_mode == SL_GROUND_ORIGINAL) return 0;
    if (n > 8 || draw->count > 8) { if (!quiet) sl.ground[G_KEEP]++; return 0; }
    /* The tile's centre, as the city cell routine left it (474844). */
    const int32_t px = s32(0x535FFCu), py = s32(0x536000u), pz = s32(0x536004u);
    lamp_group *group = quiet ? open_group(1,px,py,pz,draw->lights,draw->count) : sl.active[0];
    uint32_t point[8];
    tile_face probe;            /* this draw's inputs, laid out as a record */
    tile_face *slot=NULL;       /* the face's record in the group's block, */
    lamp_result *face=NULL;     /* or its entry in the overflow set */
    const uint32_t fade_key=draw->f50&4?draw->fade_word:65536u;
    int hit=0;
    if (tile_points(group,records,n,point)) {
        const uint32_t key=group->path ? r32(0x53DFDCu) : sl.tile_face;
        if (n<=TILE_CORNERS && key<TILE_FACES) {
            memset(&probe,0,sizeof probe);
            probe.head=group->gen<<8|(draw->flat_terms?64u:0u)|(draw->flat_rgb?32u:0u)|(draw->f50&4?16u:0u)|n;
            probe.fade=(uint16_t)(draw->f50&4?draw->fade_word:0);
            memcpy(probe.normal,at(draw->normal),6);
            if (draw->flat_terms) for (uint32_t i=0;i<draw->count;i++) probe.term[i]=draw->flat_terms[i];
            for (unsigned j=0;j<n;j++) {
                probe.point[3*j]=(uint8_t)point[j]; probe.point[3*j+1]=(uint8_t)(point[j]>>8); probe.point[3*j+2]=(uint8_t)(point[j]>>16);
            }
            if (draw->flat_rgb) memcpy(probe.flat,draw->flat_rgb,3);
            slot=&block_of(group)->tile[key];
            sl.lines[quiet]|=1u<<key;
            hit=tile_is(slot,&probe);
            /* The stored colours of unused corners are 0, and no caller reads them. */
            if (hit && !sl.trace) { memcpy(rgb,slot->rgb,sizeof slot->rgb); return 1; }
        } else {
            face=overflow_slot(group,key);
            hit=face->stamp==group->stamp && face->n==n && face->fade==fade_key &&
                eq6(face->normal,at(draw->normal)) && !memcmp(face->tile.point,point,4*n) &&
                (!draw->flat_terms || !memcmp(face->tile.term,draw->flat_terms,4*draw->count)) &&
                (!draw->flat_rgb || !memcmp(face->tile.flat,draw->flat_rgb,3));
            if (hit && !sl.trace) { copy_rgb(*rgb,&face->rgb[0][0],n); return 1; }
        }
    }
    /* From here on a face is worked out: with the trace, every stored face too. */
    ++sl.attempts[quiet];
    sl.hit[quiet]+=(unsigned)hit;
    if (slot) ++sl.compact[quiet];
    else if (face) ++sl.wide[quiet];
    if (sl.trace && group) {
        const uint32_t key=group->path ? r32(0x53DFDCu) : sl.tile_face;
        ++sl.corners_of[quiet][n]; ++sl.band[quiet][key<16?0:key<32?1:key<64?2:key<128?3:4];
        if (slot && !hit) ++*((slot->head>>8)!=group->gen ? &sl.renewed[quiet] : &sl.displaced[quiet]);
    }
    uint32_t terms_from_engine[8];
    const uint32_t *terms_in = draw->flat_terms;
    if (!terms_in) {
        for (uint32_t i = 0; i < draw->count; i++)
            terms_from_engine[i] = engine_term(draw->normal, draw->lights + 15u * i);
        terms_in = terms_from_engine;
    }
    const lamp *chosen[3];
    int32_t s[3];
    int which[8], m, found;
    if (group && group->prepared && !sl.trace) {
        m=group->m;
        found=group->matched;
        memcpy(s,group->strength,(size_t)m*sizeof *s);
        memcpy(which,group->which,draw->count*sizeof *which);
    } else {
        const list *own=medium_list(floor_shift(px,15),floor_shift(pz,15));
        if (!own) { if (!quiet) sl.ground[G_NO_LIST]++; return 0; }
        m=sl_choose_at(own->l,own->n,px,py,pz,1,0,chosen,s);
        found=match_table(draw->lights,draw->count,chosen,s,m,which);
        if (group) {
            group->m=(uint8_t)m;
            group->matched=found;
            memcpy(group->which,which,draw->count*sizeof *which);
            memcpy(group->strength,s,(size_t)m*sizeof *s);
            for (int j=0;j<m;j++) note_factor(group,(uint8_t)chosen[j]->radius);
            group->prepared=1;
        }
    }
    int reaching = 0;
    for (int j = 0; j < m; j++) reaching += s[j] > 0;
    /* Every lamp of the record must be in the table, unless moving lights
     * filled it (the cap of 3 displaces the weakest). */
    int moving = 0;
    for (uint32_t i = 0; i < draw->count; i++) moving += which[i] < 0;
    if (quiet && sl.source.kind != TILE) return 0;
    if (found < reaching && found + moving < 3) sl.ground[G_RECORD]++;
    /* A type 1 entry that is not the record's, with the ground's direction:
     * the record differs. */
    const int16_t down[3] = { (int16_t)-s16(0x526D4Eu), (int16_t)-s16(0x526D50u), (int16_t)-s16(0x526D52u) };
    for (uint32_t i = 0; i < draw->count; i++) {
        const uint32_t L = draw->lights + 15u * i;
        if (which[i] < 0 && r32(L + 0xB) == 1 && s16(L) == down[0] && s16(L + 2) == down[1] && s16(L + 4) == down[2]) { sl.ground[G_RECORD]++; which[i] = 3; }
    }
    sl_light_term mv[8];
    int nm = 0;
    for (uint32_t i = 0; i < draw->count; i++) {
        if (which[i] >= 0) continue;
        const uint32_t L = draw->lights + 15u * i;
        mv[nm].term = (uint16_t)terms_in[i];
        mv[nm].rgb[0] = r8(L + 8), mv[nm].rgb[1] = r8(L + 9), mv[nm].rgb[2] = r8(L + 10);
        nm++;
    }
    const int keep = 3 - nm;
    /* The static lights' direction: a matched entry's own (the ground's fixed
     * direction, 526D4E negated; the trace counts any entry that differs). */
    uint32_t dot = dot_with(draw->normal, down);
    for (uint32_t i = 0; i < draw->count; i++) {
        if (which[i] < 0) continue;
        const uint32_t L = draw->lights + 15u * i;
        const int16_t dir[3] = { s16(L), s16(L + 2), s16(L + 4) };
        if (dir[0] != down[0] || dir[1] != down[1] || dir[2] != down[2]) sl.ground_dir++;
        dot = dot_with(draw->normal, dir);
        break;
    }
    const int fade_on = (draw->f50 & 4) != 0;
    const int32_t fade = (int16_t)draw->fade_word;
    const uint8_t *flat = NULL;
    uint8_t recovered[3];
    if (sl.ground_mode == SL_GROUND_MIDDLE) {
        flat = draw->flat_rgb;
        if (!flat) {
            /* The lifted path has the original terms before the shade loop.
             * Apply the same fade, round and clamp as the resident path. */
            sl_light_term terms[8];
            for (uint32_t i = 0; i < draw->count; ++i) {
                terms[i].term = (uint16_t)terms_in[i];
                memcpy(terms[i].rgb, at(draw->lights + 15u * i + 8u), 3);
            }
            sl_tint(terms, (int)draw->count, fade_on, fade, recovered);
            flat = recovered;
        }
    }
    /* Fetch the corners' cache entries together: the loop below reads them
     * one after another, each several lines long. A hint only. */
    for (unsigned j = 0; j < n; j++) {
        int32_t off[3];
        if (!grid_offset(records[j], off)) break;
        corner_key k;
        memset(&k, 0, sizeof k);
        k.x = px + off[0], k.y = py + off[1], k.z = pz + off[2];
        sl_lattice(&k.x, &k.y, &k.z);
        k.dot = (int16_t)dot, k.kind = 1, k.keep = (uint8_t)(keep < 0 ? 0 : keep);
        cache_fetch(&k);
    }
    for (unsigned j = 0; j < n; j++) {
        int32_t off[3];
        if (!grid_offset(records[j], off)) return 0;
        int32_t x = px + off[0], y = py + off[1], z = pz + off[2];
        const int32_t rx = x, rz = z;
        const int snapped = sl_lattice(&x, &y, &z);
        if (!snapped) sl.unsnapped++;
        else {
            const int32_t r = sl_abs(rx - x) > sl_abs(rz - z) ? sl_abs(rx - x) : sl_abs(rz - z);
            if (r > sl.worst_residual) sl.worst_residual = r;
        }
        corner_key k;
        memset(&k, 0, sizeof k);
        k.x = x, k.y = y, k.z = z, k.dot = (int16_t)dot, k.kind = 1, k.keep = (uint8_t)(keep < 0 ? 0 : keep);
        int fresh = 0;
        corner_entry *e = cache_find(&k, &fresh);
        if (!e) { sl.ground[G_KEEP]++; return 0; }
        if (fresh) {
            /* The pool: the lists of the medium blocks the corner touches. */
            const lamp *pool[POOL];
            int np = 0;
            const int mx0 = floor_shift(x, 15), mz0 = floor_shift(z, 15);
            const int nx = (x & 32767) == 0 ? 2 : 1, nz = (z & 32767) == 0 ? 2 : 1;
            for (int a = 0; a < nx; a++) for (int b = 0; b < nz; b++) {
                const list *li = medium_list(mx0 - a, mz0 - b);
                if (!li) continue;
                for (int q = 0; q < li->n && np < POOL; q++) {
                    int dup = 0;
                    for (int r = 0; r < np && !dup; r++) dup = pool[r]->key == li->l[q].key;
                    if (!dup) pool[np++] = &li->l[q];
                }
            }
            /* A fixed order, so that every tile sharing the corner agrees. */
            uint64_t keys[POOL]; int order[POOL];
            for (int q = 0; q < np; q++) keys[q] = pool[q]->key;
            sl_order(keys, np, order);
            const lamp *sorted[POOL];
            for (int q = 0; q < np; q++) sorted[q] = pool[order[q]];
            memcpy(pool, sorted, (size_t)np * sizeof *pool);
            int32_t st[POOL], weighted[POOL];
            for (int q = 0; q < np; q++) st[q] = sl_strength(sl_oct3(pool[q]->x - x, pool[q]->y - y, pool[q]->z - z), pool[q]->radius);
            sl_corner_strengths(st, np, keep, weighted);
            e->n = 0;
            for (int q = 0; q < np; q++) {
                const int32_t v = weighted[q];
                if (v <= 0) continue;
                e->l[e->n].s = (int16_t)v, e->l[e->n].channel = (uint8_t)pool[q]->radius, e->l[e->n].dot = (int16_t)dot;
                sl_rgb(pool[q]->colour, e->l[e->n].rgb);
                e->n++;
            }
            sl.corners_worked++, sl.frame_worked++;
        } else sl.corners_reused++, sl.frame_reused++;
        const uint8_t *interior = flat && sl_ground_interior(snapped, x - px, z - pz) ? flat : NULL;
        corner_colour(e, mv, nm, fade_on, fade, interior, rgb[j]);
        /* The group watches every flicker channel its faces' colours used.
         * A coloured entry lists them; the order of these two steps is free,
         * as nothing between them changes a factor. */
        if (face || slot) {
            if (e->flickers <= FLICKERS) for (unsigned i=0;i<e->flickers;i++) note_factor(group,e->flicker_channel[i]);
            else for (unsigned i=0;i<e->n;i++) note_factor(group,e->l[i].channel);
        }
        if (sl.samples) sample_corner(e, fresh, nm, fade_on ? fade : 65536, rgb[j]);
        if (sl.trace && snapped) seen_corner(x, y, z, rgb[j], fade_on ? fade : 65536, nm);
    }
    if (slot) {
        if (hit && memcmp(slot->rgb,rgb,3*n)) ++sl.errors;
        memcpy(probe.rgb,rgb,3*n);
        *slot=probe;
    } else if (face) {
        store_result(face,group,hit,n,*rgb,draw->normal,fade_key);
        memcpy(face->tile.point,point,4*n);
        memcpy(face->tile.term,terms_in,4*draw->count);
        if (draw->flat_rgb) memcpy(face->tile.flat,draw->flat_rgb,3);
    }
    sl.ground[G_TAKEN]++;
    return 1;
}
void gp_surface_lamps_tile_begin(uint32_t lights, uint32_t count) {
    frame_check();
    sl.active[0]=NULL;
    sl.tile_ready=sl.cache && map_check();
    if (sl.tile_ready) {
        if (sl.trace) trace_lists();
        open_group(0, s32(0x535FFCu), s32(0x536000u), s32(0x536004u), lights, count);
    }
}
int gp_surface_lamps_ground(unsigned face, const gp_surface_lamps_draw *draw, const uint8_t *const *records, unsigned n, uint8_t rgb[][3]) {
    sl.tile_face = face;
    if (!sl.tile_ready) { sl.ground[G_UNMAPPED]++; return 0; }
    return ground(draw, records, n, rgb, 0);
}

void gp_surface_lamps_face(void) {
    sl.channel.ground = sl.channel.set = sl.clip.active = 0;
    if (!gp_render_surface_lamps()) return;
    if (!sl.trace && (sl.source.kind == OTHER || sl.source.kind == VEHICLE || sl.source.kind == MISMATCH)) return;
    frame_check();
    /* A lit textured face that 489434 lights from the table (the path the
     * resident lit() covers): flags as 489434 merges and masks them. */
    const uint32_t word48 = (r16(0x53E048u) | r16(0x53E04Cu)) & r16(0x53E042u);
    uint32_t lo = word48 & 0xFFu;
    const uint32_t hi = word48 >> 8;
    if ((hi & 0x20) && (lo & 2)) lo = (lo ^ 2) | 1;
    if ((hi & 0x40) && (lo & 4)) lo = (lo ^ 4) | 1;
    const uint8_t f50 = r8(0x53E050u);
    const uint32_t entry = r32(hi & 1 ? 0x5256B0u : 0x525680u);
    if (!(lo & 0x80) || !(lo & 2) || (lo & 5) || (f50 & 3) || (entry != 0x499138u && entry != 0x499608u)) { sl.wall[W_NOT_LIT]++; return; }
    const uint32_t count = r32(0x525718u), lights = r32(0x53DF34u);
    if ((!count && sl.source.kind != TILE) || count > 8 || !lights) { sl.wall[W_LIGHTS]++; return; }
    const uint32_t polygon = r32(0x53E000u), n = r16(0x53E04Au);
    if (n < 3 || n > 8) { sl.wall[W_CORNERS]++; return; }
    if (sl.source.kind == VEHICLE) { sl.wall[W_VEHICLE]++; return; }
    if (sl.source.kind == MISMATCH) { sl.wall[W_RECORD]++; return; }
    if (sl.source.kind == OTHER || sl.source.count != count || !table_equal(sl.source.table, at(0x541CCCu), count)) {
        sl.wall[W_OTHER]++; return;
    }
    if (!sl.cache || !sl.coarse) { sl.wall[W_NO_MAP]++; return; }
    const uint32_t normal = r32(r32(0x53DFE4u) + 0x2E) + r32(0x53DFDCu) * 10u;
    const uint32_t vbase = r32(0x53E020u);
    /* A city cell's face that the resident path left to the lifted loop:
     * the tile's rule, when the light table is the tile's. */
    if (sl.source.kind == TILE) {
        const uint8_t *records[8];
        for (uint32_t j = 0; j < n; j++) records[j] = at(vbase + 32u * r16(polygon + 2u + 2u * n + 2u * j));
        const gp_surface_lamps_draw draw = { lights, count, normal, f50, r16(0x53E070u), NULL, NULL };
        if (ground(&draw, records, n, sl.channel.rgb, 1)) { sl.channel.ground = 1; sl.channel.polygon = polygon, sl.channel.n = n, sl.channel.set = 1; return; }
    }
    if (sl.source.kind != PIECE) return;
    if (gp_surface_lamps_piece(polygon,n,r32(0x53DFDCu),normal,f50,r16(0x53E070u),lights,count,sl.channel.rgb)) {
        sl.channel.polygon=polygon; sl.channel.n=n; sl.channel.set=1;
    }
}

/* Only a matched, static piece may use the ordinary resident face loop.
 * The clipped loop keeps its UV hand-off. As at 489434, compare the live
 * world table before using any selection from 4BEE54. */
int gp_surface_lamps_piece_ready(void) {
    if (sl.source.kind != PIECE || !gp_render_surface_lamps() || !sl.coarse) return 0;
    const uint32_t n = r32(0x525718u);
    return n && n == sl.source.count && r32(0x53DF34u) && table_equal(sl.source.table,at(0x541CCCu),n);
}

/* Either invoked at 489434 or directly by a verified ordinary piece
 * prediction. Return 2 for building faces (1 is reserved for ground). */
int gp_surface_lamps_piece(uint32_t polygon, uint32_t n, uint32_t face_id, uint32_t normal,
                           uint8_t f50, uint16_t fade_word, uint32_t lights, uint32_t count, uint8_t rgb[][3]) {
    const int32_t px = sl.source.x, py = sl.source.y, pz = sl.source.z;
    const int mode = sl.source.mode;
    int which[8];
    const lamp **chosen = sl.source.chosen;
    lamp_group *group=open_group(2,px,py,pz,lights,count);
    const uint32_t fade_key=f50&4?fade_word:65536u;
    const uint32_t ids=polygon+2u+2u*n;
    piece_face probe;           /* this face's inputs, laid out as a record */
    piece_face *slot=NULL;      /* the face's record in the group's block, */
    lamp_result *face=NULL;     /* or its entry in the overflow set */
    int hit=0;
    if (group) {
        if (n<=4 && face_id<WALL_FACES*WALL_RUNS) {
            if (face_id<WALL_FACES) {
                slot=&block_of(group)->wall[face_id];
                sl.lines[2]|=1u<<(face_id>>1);
            } else slot=&extension_of(group,face_id/WALL_FACES)->wall[face_id%WALL_FACES];
            memset(&probe,0,sizeof probe);
            probe.head=group->gen<<8|(f50&4?16u:0u)|n;
            probe.fade=(uint16_t)(f50&4?fade_word:0);
            memcpy(probe.normal,at(normal),6);
            if (n==4) memcpy(probe.index,at(ids),8); else memcpy(probe.index,at(ids),6);
            hit=piece_is(slot,&probe);
            /* The stored colours of unused corners are 0, and no caller reads them. */
            if (hit && !sl.trace) { memcpy(rgb,slot->rgb,sizeof slot->rgb); return 2; }
        } else {
            face=overflow_slot(group,face_id);
            hit=face->stamp==group->stamp && face->n==n && face->fade==fade_key &&
                eq6(face->normal,at(normal)) && !memcmp(face->index,at(ids),2*n);
            if (hit && !sl.trace) { copy_rgb(*rgb,&face->rgb[0][0],n); return 2; }
        }
    }
    /* From here on a face is worked out: with the trace, every stored face too. */
    ++sl.attempts[2];
    sl.hit[2]+=(unsigned)hit;
    if (slot) ++sl.compact[2];
    else if (face) ++sl.wide[2];
    if (sl.trace && group) {
        ++sl.corners_of[2][n<9?n:0]; ++sl.band[2][face_id<16?0:face_id<32?1:face_id<64?2:face_id<128?3:4];
        if (slot && !hit) ++*((slot->head>>8)!=group->gen ? &sl.renewed[2] : &sl.displaced[2]);
    }
    int found;
    if (group && group->prepared && !sl.trace) {
        found=group->matched;
        memcpy(which,group->which,count*sizeof *which);
    } else {
        found=match_table(lights,count,chosen,sl.source.strength,sl.source.m,which);
        if (group) {
            group->matched=found;
            memcpy(group->which,which,count*sizeof *which);
            group->prepared=1;
        }
    }
    if (!found) {
        sl.wall[W_NO_MATCH]++; return 0;
    }
    sl.mode[mode]++;
    sl_light_term mv[8];
    int nm = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (which[i] >= 0) continue;
        const uint32_t L = lights + 15u * i;
        mv[nm].term = engine_term(normal, L);
        mv[nm].rgb[0] = r8(L + 8), mv[nm].rgb[1] = r8(L + 9), mv[nm].rgb[2] = r8(L + 10);
        nm++;
    }
    /* Each static entry's lamp and the dot of its stored direction. */
    const int relief = gp_render_surface_relief() & 1;
    int origin[8];
    const lamp *lamp_of[8]; int16_t dots[8]; int ns = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (which[i] < 0) continue;
        const uint32_t L = lights + 15u * i;
        const int16_t dir[3] = { s16(L), s16(L + 2), s16(L + 4) };
        origin[ns] = sl.source.strength[which[i]];
        lamp_of[ns] = chosen[which[i]], dots[ns] = (int16_t)dot_with(normal, dir), ns++;
    }
    const int fade_on = (f50 & 4) != 0;
    const int32_t fade = (int16_t)fade_word;
    /* Fetch the corners' cache entries together, as for the ground. A hint only. */
    for (uint32_t j = 0; j < n; j++) {
        int32_t off[3];
        if (!piece_offset(r32(0x53DFE4u), r16(ids + 2u * j), off)) break;
        corner_key k;
        memset(&k, 0, sizeof k);
        k.x = px + off[0], k.y = py + off[1], k.z = pz + off[2], k.kind = 2, k.keep = (uint8_t)mode;
        for (int q = 0; q < ns && q < 3; q++) k.lamps[q] = (1 + lamp_of[q]->key) ^ ((uint64_t)(uint16_t)dots[q] << 48)
            ^ (relief ? (uint64_t)(uint8_t)origin[q] << 40 : 0);
        cache_fetch(&k);
    }
    for (uint32_t j = 0; j < n; j++) {
        const uint32_t index = r16(polygon + 2u + 2u * n + 2u * j);
        if (index>=r16(0x53E052u)) face=NULL, slot=NULL;
        int32_t off[3];
        if (!piece_offset(r32(0x53DFE4u), index, off)) { sl.wall[W_CORNERS]++; return 0; }
        const int32_t x = px + off[0], y = py + off[1], z = pz + off[2];
        corner_key k;
        memset(&k, 0, sizeof k);
        k.x = x, k.y = y, k.z = z, k.kind = 2, k.keep = (uint8_t)mode;
        for (int q = 0; q < ns && q < 3; q++) k.lamps[q] = (1 + lamp_of[q]->key) ^ ((uint64_t)(uint16_t)dots[q] << 48)
            ^ (relief ? (uint64_t)(uint8_t)origin[q] << 40 : 0);
        int fresh = 0;
        corner_entry *e = cache_find(&k, &fresh);
        if (!e) { sl.wall[W_CORNERS]++; return 0; }
        if (fresh) {
            e->n = 0;
            for (int q = 0; q < ns; q++) {
                const lamp *l = lamp_of[q];
                const int32_t d = mode == 2 ? sl_oct2(l->x - x, l->z - z) : sl_oct3(l->x - x, l->y - y, l->z - z);
                const int32_t v = sl_strength(d, 2 * (int32_t)l->radius);
                e->l[e->n].s = (int16_t)(relief ? sr_strength(v,origin[q]) : v);
                e->l[e->n].channel = (uint8_t)l->radius, e->l[e->n].dot = dots[q];
                sl_rgb(l->colour, e->l[e->n].rgb);
                e->n++;
            }
            sl.corners_worked++, sl.frame_worked++;
        } else sl.corners_reused++, sl.frame_reused++;
        corner_colour(e, mv, nm, fade_on, fade, NULL, rgb[j]);
        if (sl.samples) sample_corner(e, fresh, nm, fade_on ? fade : 65536, rgb[j]);
    }
    if (slot) {
        if (hit && memcmp(slot->rgb,rgb,3*n)) ++sl.errors;
        memcpy(probe.rgb,rgb,3*n);
        *slot=probe;
    } else if (face) {
        store_result(face,group,hit,n,*rgb,normal,fade_key);
        memcpy(face->index,at(ids),2*n);
    }
    sl.wall[W_TAKEN]++;
    return 2;
}

/* 48C264 sets up UV records for the linked polygon. Preserve the same
 * correspondence through every subsequent edge cut, including re-clips. */
static const uint8_t *clip_get(uint32_t key) {
    for (unsigned i = 0; i < sl.clip.count; i++) if (sl.clip.key[i] == key) return sl.clip.rgb[i];
    /* A cut can replace an earlier UV, so look at writes before the
     * original consecutive 12-byte records. No host pointer survives. */
    const uint32_t offset=key-sl.clip.base;
    if (key && offset%12==0 && offset/12<sl.channel.n) return sl.channel.rgb[offset/12];
    return NULL;
}
static void clip_put(uint32_t key, const uint8_t rgb[3]) {
    unsigned i = 0;
    while (i < sl.clip.count && sl.clip.key[i] != key) i++;
    if (!key || i>=64) return;
    if (i == sl.clip.count) sl.clip.count++;
    sl.clip.key[i] = key;
    memcpy(sl.clip.rgb[i], rgb, 3);
}
void __wrap_sub_0048C264(void) {
    gp_surface_lamps_face();
    __real_sub_0048C264();
    if (!sl.channel.set) return;
    sl.clip.count = 0;
    sl.clip.active = 1;
    /* 48C38E starts at 53DF94 and advances by 12 in polygon order.
     * Edge endpoints can already be clipped by the previous face, so
     * their current position addresses do not identify the source corner. */
    sl.clip.base = r32(0x53DF94u);
}
void __wrap_sub_004C2EA4(void) {
    if (sl.clip.active && sl.channel.set && gp_render_surface_lamps()) {
        const uint32_t edge = g_eax;
        const int forward = r16(edge + 0x2F) == 1;
        const uint8_t *a = clip_get(r32(edge + (forward ? 12 : 16)));
        const uint8_t *b = clip_get(r32(edge + (forward ? 16 : 12)));
        const int den = s16(edge + 0x27);
        if (a && b && den) {
            uint8_t rgb[3];
            sl_clip_colour(a, b, (double)s16(edge + 0x25) / den, rgb);
            clip_put(g_edx, rgb);
            sl.interpolated++;
        }
    }
    __real_sub_004C2EA4();
}
int gp_surface_lamps_take(uint32_t polygon, gp_render_vertex *vertices, unsigned n, const uint32_t *uv_keys) {
    if (!vertices) { gp_render_surface_corners(0); return 0; }
    if (!sl.channel.set || !gp_render_surface_lamps()) return 0;
    sl.channel.set = 0;
    if (polygon != sl.channel.polygon || !!uv_keys != sl.clip.active) { sl.stale++; return 0; }
    if (uv_keys) {
        const uint8_t *matched[256];
        if (n > 256) { sl.clip_failed++; return 0; }
        for (unsigned j = 0; j < n; j++) if (!(matched[j] = clip_get(uv_keys[j]))) {
            if (sl.detail && sl.clip_failed < 5) {
                fprintf(stderr, "[surface-lamps] missing UV %08x of %u, initial %u, keys:", uv_keys[j], n, sl.channel.n);
                for (unsigned k = 0; k < sl.channel.n; k++) fprintf(stderr, " %08x", sl.clip.base+12u*k);
                for (unsigned k = 0; k < sl.clip.count; k++) fprintf(stderr, " %08x", sl.clip.key[k]);
                fputc('\n', stderr);
            }
            sl.clip_failed++;
            return 0;
        }
        for (unsigned j = 0; j < n; j++) memcpy(vertices[j].rgba, matched[j], 3);
        sl.clipped++;
    } else {
        if (n != sl.channel.n) { sl.stale++; return 0; }
        for (unsigned j = 0; j < n; j++) memcpy(vertices[j].rgba, sl.channel.rgb[j], 3);
    }
    sl.taken++;
    gp_render_surface_corners(sl.channel.ground ? 1 : 2);
    return 1;
}
