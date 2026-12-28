/* GPU-resident world geometry (Rewrite 3), 11 December 2026.
 * docs/GPU-RESIDENT-GEOMETRY.md.
 *
 * scripts/integrate_resident_world.py puts one call before and one after every
 * lifted call of the two world face loops:
 *   489158, the ordinary face loop, from the city cell routine 476A0C (476DD6)
 *           and from the model family 487988 (488084), 48E6C4 (48EF4C) and
 *           48EF80 (48F270);
 *   48866C, the clipping face loop, from the same routines (476DAE, 488063,
 *           48EF42, 48F267).
 * [Earlier on 11 December 2026; superseded later that day]
 * gp_resident_world_faces() returns 0, so the lifted loop always runs: stage A0 only counts, and the stage A1 draw
 * oracle only compares.
 *
 * Since later on 11 December 2026: with the resident path on (the default since its completion that day), a city
 * cell at 476DD6 that resident_world_draw.c can take is drawn there, and
 * gp_resident_world_faces() returns 1 so the lifted call is skipped. Every
 * other call returns 0 and runs the lifted loop. The survey and the oracle
 * only read; the survey counts what reaches the lifted loops, so run it with
 * the switch off. The draw oracle (GP_RESIDENT_ORACLE) and the resident path
 * are in resident_world_draw.c.
 *
 * Stage A0 survey. GP_RESIDENT_SURVEY=/absolute/file.csv writes one row per
 * game pass: the route section, and for city cells and for models the objects,
 * face entries, child objects, faces, corners and vertex records each face loop
 * met, what every face became at the bridge (indexed opaque textured 499138,
 * translucent 499608, fullbright 49B5E4/49B5F4, plain polygons, clipped faces),
 * faded faces, objects with vehicle-shadow receivers, the light table, distinct
 * shapes, and the objects and faces stage A1 could take. Off unless set. */
#include "win32hle.h"
#include "surface_lamps.h"
#include "recomp_types.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gp_resident_world_faces(uint32_t site, uint32_t object);
void gp_resident_world_faces_done(uint32_t site);
int gp_resident_world_linked(uint32_t site, uint32_t object);
void gp_resident_world_linked_done(uint32_t site);
void gp_resident_world_pass_end(void);
/* Bridge and shadow-receiver observers (engine_bridge.c, native_shadow_surfaces.c). */
void gp_native_engine_face_observer(void (*observer)(uint32_t entry, uint32_t address), void (*pass_end)(void));
void gp_native_polygon_face_observer(void (*observer)(uint32_t entry, uint32_t address));
uint64_t gp_native_shadow_surfaces_retained_total(void);
/* Stage A1 draw oracle (resident_world_draw.c). */
int gp_resident_oracle_configure(void);
void gp_resident_oracle_begin(uint32_t object, int piece);
void gp_resident_oracle_end(void);
void gp_resident_oracle_note(uint32_t entry);
void gp_resident_oracle_pass_end(void);
/* Stage A1 resident path (resident_world_draw.c). */
int gp_resident_world_configure(void);
int gp_resident_world_take(uint32_t object, int piece);
void gp_resident_take_pass_end(void);
static int taken;
static unsigned ordinary_depth; /* a declined parent can call the loop for a child */
/* Bench route section of the current frame, "-" without a route (bench_input.c). */
const char *gp_bench_section(void);

/* Guest memory, read only. A VA is an offset from ADDR(0) on both hosts. */
static inline const uint8_t *at(uint32_t va) { return (const uint8_t *)ADDR(0) + va; }
static inline uint16_t r16(uint32_t va) { uint16_t v; memcpy(&v, at(va), 2); return v; }
static inline uint32_t r32(uint32_t va) { uint32_t v; memcpy(&v, at(va), 4); return v; }

enum { CITY, MODEL, OWNERS };
enum {
    K_TEX = 0,      /* 499138: indexed, opaque, lit or plain tint */
    K_TEX_ALPHA,    /* 499608: indexed, translucent */
    K_TEX_FULL,     /* 49B5E4 / 49B5F4: fullbright */
    K_POLY,         /* plain polygon variants (flat and gouraud) */
    K_CLIPPED,      /* faces drawn by the clipping loop's callbacks */
    K_OTHER,
    KINDS
};
static const char *const kind_name[KINDS] = { "tex", "tex_alpha", "tex_full", "poly", "clipped", "other" };

typedef struct {
    uint64_t objects, linked_objects, entries, children, null_faces, faces, corners, vertices;
    uint64_t drawn[KINDS], linked_drawn, child_drawn, faded, lit, animated, env_faces, receiver_objects, receiver_faces;
    uint64_t eligible_objects, eligible_faces, eligible_corners, eligible_faded_faces;
    uint64_t textured_flag;   /* faces whose effective flags select a textured callback */
} owner_counts;

static struct {
    int configured, enabled;
    long debug;               /* GP_RESIDENT_SURVEY_DEBUG: lines of per-object detail left to print */
    FILE *out;
    uint64_t pass;
    owner_counts c[OWNERS];
    uint64_t shapes_pass, light_tables, light_changes, lit_light_count;
    /* The face loop now running. */
    int scope;                /* 0 none, 1 ordinary, 2 clipping */
    int owner, child_depth;
    uint64_t drawn[KINDS], faded, receivers_before;
    uint32_t faces_in_object, object_corners;
    int object_children;
    uint64_t light_hash;
    /* Distinct shapes: this pass and the whole run, with the run's face hash. */
    uint32_t pass_keys[8192];
    uint32_t run_keys[65536];
    uint64_t run_hash[65536];
    uint64_t run_shapes, run_changes, run_changes_by[OWNERS];
} sv;

static void observe(uint32_t entry, uint32_t address);

static void configure(void) {
    sv.configured = 1;
    if (gp_resident_world_configure()) gp_native_engine_face_observer(NULL, gp_resident_world_pass_end);
    if (gp_resident_oracle_configure()) {
        gp_native_engine_face_observer(observe, gp_resident_world_pass_end);
        gp_native_polygon_face_observer(observe);
    }
    const char *path = getenv("GP_RESIDENT_SURVEY");
    if (!path || !*path) return;
    if (path[0] != '/') { fprintf(stderr, "[resident-survey] GP_RESIDENT_SURVEY must be an absolute path\n"); exit(2); }
    sv.out = fopen(path, "w");
    if (!sv.out) { fprintf(stderr, "[resident-survey] cannot write %s\n", path); exit(2); }
    fprintf(sv.out, "pass,section");
    static const char *const owner_name[OWNERS] = { "city", "model" };
    for (int o = 0; o < OWNERS; o++) {
        const char *p = owner_name[o];
        fprintf(sv.out, ",%s_objects,%s_linked_objects,%s_entries,%s_children,%s_null_faces,%s_faces,%s_corners,%s_vertices",
                p, p, p, p, p, p, p, p);
        for (int k = 0; k < KINDS; k++) fprintf(sv.out, ",%s_%s", p, kind_name[k]);
        fprintf(sv.out, ",%s_linked_drawn,%s_child_drawn,%s_faded,%s_lit,%s_animated,%s_env_faces,%s_receiver_objects,%s_receiver_faces,"
                "%s_eligible_objects,%s_eligible_faces,%s_eligible_corners,%s_eligible_faded_faces,%s_textured_flag",
                p, p, p, p, p, p, p, p, p, p, p, p, p);
    }
    fprintf(sv.out, ",shapes_pass,run_shapes,run_shape_changes,run_city_shape_changes,run_model_shape_changes,light_tables,light_changes,lit_light_count\n");
    setvbuf(sv.out, NULL, _IOFBF, 1 << 16);
    sv.enabled = 1;
    const char *d = getenv("GP_RESIDENT_SURVEY_DEBUG");
    sv.debug = d ? strtol(d, NULL, 10) : 0;
    gp_native_engine_face_observer(observe, gp_resident_world_pass_end);
    gp_native_polygon_face_observer(observe);
    fprintf(stderr, "[resident-survey] writing %s\n", path);
}

static int owner_of(uint32_t site) { return site == 0x00476DD6u || site == 0x00476DAEu ? CITY : MODEL; }

static uint64_t mix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); return h; }

/* Insert key into an open-addressed table of power-of-two size n; returns the
 * slot, and sets *fresh when the key was not there. Key 0 is never stored. */
static uint32_t slot_of(uint32_t *keys, uint32_t n, uint32_t key, int *fresh) {
    uint32_t i = (key * 2654435761u) & (n - 1);
    for (uint32_t probe = 0; probe < n; probe++, i = (i + 1) & (n - 1)) {
        if (keys[i] == key) { *fresh = 0; return i; }
        if (!keys[i]) { keys[i] = key; *fresh = 1; return i; }
    }
    *fresh = 0; return UINT32_MAX;
}

/* Face record (docs/GPU-RESIDENT-GEOMETRY.md#a0-face-record): flags word,
 * corner count n, n edge-link words, n vertex indices, then for a textured face
 * the descriptor pointer, a colour byte and pad, and n (u, v) word pairs. */
static uint64_t shape_hash(uint32_t list, uint32_t entries, uint32_t faces_table) {
    uint64_t h = 1469598103934665603ull;
    for (uint32_t i = 0, at_entry = list; i < entries; i++) {
        uint16_t e = r16(at_entry);
        /* A child entry's argument is the child object, which changes from
         * frame to frame; only its position in the list belongs to the shape. */
        if (e == 0xFFFFu) { h = mix(h, 0xFFFF0000u | i); at_entry += 6; continue; }
        at_entry += 2;
        uint32_t face = r32(faces_table + 4u * e);
        h = mix(h, face);
        if (!face) continue;
        uint32_t flags = r16(face), n = r16(face + 2);
        if (n > 64) n = 64;
        h = mix(h, flags | (uint64_t)n << 16);
        for (uint32_t j = 0; j < 2 * n; j++) h = mix(h, r16(face + 4 + 2 * j));
        h = mix(h, r32(face + 4 + 4 * n));
        if (flags & 2) for (uint32_t j = 0; j < n; j++) h = mix(h, r32(face + 10 + 4 * n + 4 * j));
    }
    return h;
}

int gp_resident_world_faces(uint32_t site, uint32_t object) {
    if (!sv.configured) configure();
    /* All four ordinary sites call 489158 with eax as the object.
     * In addition to 476DD6 take only top-level, table-verified static
     * building pieces. Recursion and every clipped site stay lifted. */
    const int piece = site != 0x00476DD6u;
    if (!ordinary_depth++ && (!piece || gp_surface_lamps_piece_ready())) {
        if (gp_resident_world_take(object, piece)) { taken = 1; return 1; }
        gp_resident_oracle_begin(object, piece);
    }
    if (!sv.enabled) return 0;
    if (sv.scope) { sv.child_depth++; return 0; }  /* a child object's own face loop */
    (void)object;
    int o = owner_of(site);
    owner_counts *c = &sv.c[o];
    sv.scope = 1; sv.owner = o; sv.child_depth = 0;
    memset(sv.drawn, 0, sizeof sv.drawn); sv.faded = 0;
    sv.receivers_before = gp_native_shadow_surfaces_retained_total();
    c->objects++;
    /* The context 489158 reads (4871A8 and the caller filled it). */
    uint32_t shape = r32(0x53DFE4u);
    uint32_t entries = (uint32_t)r16(shape) + r16(0x53E046u);
    uint32_t list = r32(0x53DE84u), table = r32(0x53DEA0u);
    uint16_t merge = r16(0x53E04Cu), mask = r16(0x53E042u);
    c->entries += entries;
    c->vertices += r16(0x53E052u);
    uint32_t faces = 0, children = 0;
    sv.object_corners = 0;
    for (uint32_t i = 0, e_at = list; i < entries; i++) {
        uint16_t e = r16(e_at);
        if (e == 0xFFFFu) { children++; e_at += 6; continue; }
        e_at += 2;
        uint32_t face = r32(table + 4u * e);
        if (!face) { c->null_faces++; continue; }
        uint16_t flags = (uint16_t)((r16(face) | merge) & mask);
        faces++;
        sv.object_corners += r16(face + 2);
        if (flags & 0x80) c->lit++;
        if (flags & 0x1000) c->animated++;
        if (flags & 0x800) c->env_faces++;
        if (flags & 2) c->textured_flag++;
    }
    c->children += children; c->faces += faces; c->corners += sv.object_corners;
    sv.faces_in_object = faces; sv.object_children = (int)children;
    /* Distinct shapes, and face data that changes under one shape address. */
    int fresh;
    uint32_t s = slot_of(sv.pass_keys, 8192, shape, &fresh);
    if (fresh && s != UINT32_MAX) sv.shapes_pass++;
    uint32_t r = slot_of(sv.run_keys, 65536, shape, &fresh);
    if (r != UINT32_MAX) {
        uint64_t h = shape_hash(list, entries, table);
        if (fresh) { sv.run_shapes++; sv.run_hash[r] = h; }
        else if (sv.run_hash[r] != h) { sv.run_changes++; sv.run_changes_by[o]++; sv.run_hash[r] = h; }
    }
    if (sv.debug > 0 && o == CITY) {
        const char *section = gp_bench_section();
        if (section && !strcmp(section, "city-ahead")) {
            sv.debug--;
            uint32_t n = r32(0x525718u);
            fprintf(stderr, "[resident-debug] pass=%llu shape=%08x entries=%u list=%08x table=%08x lights=%u:",
                    (unsigned long long)sv.pass, shape, entries, list, table, n);
            for (uint32_t i = 0; i < n && i < 4; i++) {
                fprintf(stderr, " ");
                for (uint32_t j = 0; j < 15; j++) fprintf(stderr, "%02x", *at(0x541CCCu + 15u * i + j));
            }
            uint32_t face = entries ? r32(table + 4u * r16(list)) : 0;
            if (face) {
                uint32_t n2 = r16(face + 2);
                fprintf(stderr, " face0=%08x flags=%04x n=%u words:", face, r16(face), n2);
                for (uint32_t j = 0; j < 5 + 4 * n2 && j < 40; j++) fprintf(stderr, " %04x", r16(face + 2 * j));
            }
            fprintf(stderr, "\n");
        }
    }
    /* City cells copy the light table (541CCC, count 525718) into their context. */
    if (o == CITY) {
        uint32_t n = r32(0x525718u);
        uint64_t h = mix(1, n);
        for (uint32_t i = 0; i < n && i < 32; i++)
            for (uint32_t j = 0; j < 15; j++) h = mix(h, *at(0x541CCCu + 15u * i + j));
        if (!sv.light_tables) sv.light_tables = 1, sv.light_hash = h, sv.lit_light_count = n;
        else if (h != sv.light_hash) sv.light_changes++, sv.light_hash = h;
    }
    return 0;
}

void gp_resident_world_faces_done(uint32_t site) {
    if (!--ordinary_depth) {
        if (taken) { taken = 0; return; }
        gp_resident_oracle_end();
    }
    if (!sv.enabled || !sv.scope) return;
    if (sv.child_depth) { sv.child_depth--; return; }
    owner_counts *c = &sv.c[sv.owner];
    uint64_t drawn = 0;
    for (int k = 0; k < KINDS; k++) c->drawn[k] += sv.drawn[k], drawn += sv.drawn[k];
    c->faded += sv.faded;
    uint64_t receivers = gp_native_shadow_surfaces_retained_total() - sv.receivers_before;
    if (receivers) c->receiver_objects++, c->receiver_faces += drawn;
    /* Stage A1: no child object, every drawn face an opaque indexed textured
     * face, every face drawn (no haze or short-face drop), and no receiver. */
    if (!sv.object_children && drawn && sv.drawn[K_TEX] == drawn && drawn == sv.faces_in_object && !receivers) {
        c->eligible_objects++;
        c->eligible_faces += drawn;
        c->eligible_corners += sv.object_corners;
        if (sv.faded) c->eligible_faded_faces += drawn;
    }
    sv.scope = 0;
}

int gp_resident_world_linked(uint32_t site, uint32_t object) {
    (void)object;
    if (!sv.configured) configure();
    if (!sv.enabled) return 0;
    if (sv.scope) { sv.child_depth++; return 0; }
    sv.scope = 2; sv.owner = owner_of(site); sv.child_depth = 0;
    sv.c[sv.owner].linked_objects++;
    return 0;
}

void gp_resident_world_linked_done(uint32_t site) {
    (void)site;
    if (!sv.enabled || !sv.scope) return;
    if (sv.child_depth) { sv.child_depth--; return; }
    sv.scope = 0;
}

static void observe(uint32_t entry, uint32_t address) {
    (void)address;
    gp_resident_oracle_note(entry);
    if (!sv.scope) return;
    if (sv.scope == 2) { sv.c[sv.owner].linked_drawn++; return; }
    if (sv.child_depth) { sv.c[sv.owner].child_drawn++; return; }  /* drawn by a child object */
    int k;
    switch (entry) {
    case 0x499138u: k = K_TEX; break;
    case 0x499608u: k = K_TEX_ALPHA; break;
    case 0x49B5E4u: case 0x49B5F4u: k = K_TEX_FULL; break;
    case 0x496530u: case 0x4968ACu: case 0x497368u: case 0x49777Cu: case 0x497BACu: case 0x497FD4u:
    case 0x496C30u: case 0x496FC4u: k = K_POLY; break;
    case 0x498430u: case 0x498440u: case 0x49A668u: case 0x49A678u: k = K_CLIPPED; break;
    default: k = K_OTHER; break;
    }
    sv.drawn[k]++;
    if (r16(0x53E070u) != 0x4000u) sv.faded++;
}

void gp_resident_world_pass_end(void) {
    gp_resident_oracle_pass_end();
    gp_resident_take_pass_end();
    if (!sv.enabled) return;
    const char *section = gp_bench_section();
    fprintf(sv.out, "%llu,%s", (unsigned long long)sv.pass++, section ? section : "-");
    for (int o = 0; o < OWNERS; o++) {
        owner_counts *c = &sv.c[o];
        fprintf(sv.out, ",%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu",
                (unsigned long long)c->objects, (unsigned long long)c->linked_objects, (unsigned long long)c->entries,
                (unsigned long long)c->children, (unsigned long long)c->null_faces, (unsigned long long)c->faces,
                (unsigned long long)c->corners, (unsigned long long)c->vertices);
        for (int k = 0; k < KINDS; k++) fprintf(sv.out, ",%llu", (unsigned long long)c->drawn[k]);
        fprintf(sv.out, ",%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu",
                (unsigned long long)c->linked_drawn, (unsigned long long)c->child_drawn, (unsigned long long)c->faded, (unsigned long long)c->lit,
                (unsigned long long)c->animated, (unsigned long long)c->env_faces,
                (unsigned long long)c->receiver_objects, (unsigned long long)c->receiver_faces,
                (unsigned long long)c->eligible_objects, (unsigned long long)c->eligible_faces,
                (unsigned long long)c->eligible_corners, (unsigned long long)c->eligible_faded_faces,
                (unsigned long long)c->textured_flag);
    }
    fprintf(sv.out, ",%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n", (unsigned long long)sv.shapes_pass,
            (unsigned long long)sv.run_shapes, (unsigned long long)sv.run_changes,
            (unsigned long long)sv.run_changes_by[CITY], (unsigned long long)sv.run_changes_by[MODEL],
            (unsigned long long)sv.light_tables, (unsigned long long)sv.light_changes,
            (unsigned long long)sv.lit_light_count);
    memset(sv.c, 0, sizeof sv.c);
    memset(sv.pass_keys, 0, sizeof sv.pass_keys);
    sv.shapes_pass = sv.light_tables = sv.light_changes = 0;
    sv.scope = 0; sv.child_depth = 0;
}
