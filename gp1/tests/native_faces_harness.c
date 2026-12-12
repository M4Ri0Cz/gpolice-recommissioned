/* Rewrite 2 check (9 December 2026; docs/FRAMERATE-REWRITES.md#rewrite-2--native-face-processing;
 * in the game since Rewrite 3 stage A2, 11 December 2026, docs/GPU-RESIDENT-GEOMETRY.md#stage-a2):
 * the lifted face processing 489434 against the native one
 * (src/native_faces.c) on random inputs, then a timing of both.
 * scripts/check_native_faces.sh builds it with copies of the lifted routine
 * and the helpers it calls (4C2414, 482180, 47F888, 4707BC, 471174) taken
 * from the ignored lift, which is why it is not a CTest target.
 *
 *   harness check CASES SEED   compare guest memory, registers, flags,
 *                              back-edge count, hand-overs, the indirect-call
 *                              trace and every callback's view of the state
 *   harness time               ns a call on typical city faces, both ways
 *
 * The callbacks, the native bridge, the two lifted helpers the routine still
 * calls (47F8B8 and 4D4988) and the hand-over hook are stand-ins. Each one
 * writes a digest of the registers, flags, current function and the return
 * address it was called with into a log in guest memory, then changes guest
 * memory and registers the way a lifted routine may, so a difference in what
 * either version hands them shows up in the compared memory.
 *
 * Guest memory: the globals from 51D000 to 543000, the page at 800000 and a
 * 256 KiB arena at 10000000 (faces, descriptors, texture nodes, lights,
 * normals, the shade table, the stack and the log). On a 64-bit host they
 * live in a 4 GiB reservation at g_mem_base; on a 32-bit host (flat) they are
 * mapped at those addresses. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "recomp_types.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/mman.h>
#endif
#include <time.h>

uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi, g_ebp, g_cur_func;
recomp_fp_t g_st[8];
int g_fp_top;
uint16_t g_fpu_cw;
ptrdiff_t g_mem_base;
uint32_t g_icall_trace[ICALL_TRACE_SIZE], g_icall_from[ICALL_TRACE_SIZE], g_icall_trace_idx, g_icall_count;
int gp_model_oracle_enter(uint32_t entry, void (*body)(void)) { (void)entry, (void)body; return 0; }
void sub_00489434(void);
int gp_native_faces_489434(void);

enum {
    GLOB = 0x51D000u, GLOB_SIZE = 0x26000u, HIGH = 0x800000u, HIGH_SIZE = 0x1000u,
    ARENA = 0x10000000u, ARENA_SIZE = 0x40000u,
    FACES = ARENA + 0x1000u, DESCS = ARENA + 0x2000u, NODES = ARENA + 0x3000u, LIGHTS = ARENA + 0x8000u,
    NORMALS = ARENA + 0x9000u, SHADES = ARENA + 0x20000u, STACK = ARENA + 0x30000u, LOG = ARENA + 0x3F000u,
    NODE_COUNT = 64, DESC_COUNT = 64,
};
static uint8_t *host(uint32_t va) { return (uint8_t *)((uintptr_t)va + (uintptr_t)g_mem_base); }
static uint32_t r32(uint32_t va) { uint32_t v; memcpy(&v, host(va), 4); return v; }
static void w8(uint32_t va, uint8_t v) { *host(va) = v; }
static void w16(uint32_t va, uint16_t v) { memcpy(host(va), &v, 2); }
static void w32(uint32_t va, uint32_t v) { memcpy(host(va), &v, 4); }

static uint64_t rng;
static uint32_t rnd(void) { rng ^= rng << 13, rng ^= rng >> 7, rng ^= rng << 17; return (uint32_t)(rng >> 16); }
static uint32_t below(uint32_t n) { return n ? rnd() % n : 0; }

/* --- Stand-ins. */
static int bridge_active, manual_on, quiet;   /* quiet: timing, no logging */
static uint32_t hook_calls;
static uint32_t mix(uint32_t h, uint32_t v) { h ^= v; h *= 0x01000193u; return h ^ (h >> 15); }
static uint32_t digest(uint32_t id) {
    const uint32_t v[] = { id, g_eax, g_ecx, g_edx, g_ebx, g_esp, g_esi, g_edi, g_ebp, g_flag_k, g_flag_a, g_flag_b,
                           g_flag_cf, g_cur_func, g_backedges, g_icall_trace_idx, r32(g_esp) };
    uint32_t h = 0x811C9DC5u;
    for (size_t i = 0; i < sizeof v / sizeof v[0]; i++) h = mix(h, v[i]);
    return h;
}
/* Log an event and return its digest. */
static uint32_t log_event(uint32_t id) {
    const uint32_t h = digest(id), n = r32(LOG);
    w32(LOG + 4 + 8 * (n % 500), id), w32(LOG + 8 + 8 * (n % 500), h), w32(LOG, n + 1);
    return h;
}
/* What a lifted callee may do: change memory the routine reads later
 * (a flag byte, the saved [52A327], data bytes, the release byte) and the
 * scratch registers, publish its own flags, and return. */
static void callee_effects(uint32_t id, uint32_t h) {
    switch (h % 6) {
    case 0: w8(0x53E049u, (uint8_t)(h >> 8)); break;
    case 1: w32(0x52A327u, h); break;
    case 2: w8(0x51DE88u, (uint8_t)(h >> 16)); break;
    default: w8(ARENA + 0x100 + (h >> 8) % 0x700, (uint8_t)h); break;
    }
    g_eax = h, g_ecx = mix(h, 1), g_edx = mix(h, 2);
    if (h & 0x100) g_esi = mix(h, 3), g_edi = mix(h, 4);
    g_flag_k = h % 8, g_flag_a = mix(h, 5), g_flag_b = mix(h, 6), g_flag_cf = (h >> 3) & 1;
    g_cur_func = id;
    g_esp += 4;   /* ret */
}
static void callback(uint32_t id) { callee_effects(id, log_event(id)); }
static void cb_flat(void) { callback(0x00496530u); }
static void cb_gouraud(void) { callback(0x00497368u); }
static void cb_import(void) { callback(0x7FF00000u); }
static void cb_manual(void) { callback(0x00777000u); }
/* 47F8B8: takes a reference on a tagged descriptor and returns the texture. */
void sub_0047F8B8(void) {
    const uint32_t h = log_event(0x0047F8B8u);
    w8(ARENA + 0x800 + h % 0x100, (uint8_t)(h >> 8));
    g_eax = mix(h, 7), g_flag_k = FK_TEST, g_flag_a = h, g_flag_b = h, g_flag_cf = 0;
    g_cur_func = 0x0047F8B8u, g_esp += 4;
}
/* 4D4988: the current frame of an animated texture: returns a descriptor. */
void sub_004D4988(void) {
    const uint32_t h = log_event(0x004D4988u);
    g_eax = DESCS + 8u * (h % DESC_COUNT), g_flag_k = FK_ADD, g_flag_a = h, g_flag_b = 1, g_flag_cf = h & 1;
    g_cur_func = 0x004D4988u, g_esp += 4;
}
/* 48F2DC: the other lighting path's renderer (reached only on declined calls). */
void sub_0048F2DC(void) { callback(0x0048F2DCu); }
int gp_native_engine_active(void) { return bridge_active; }
void gp_native_session_require_frame(uint32_t entry) { if (!quiet) log_event(entry ^ 0x40000000u); }
int gp_native_textured_variant_entry(uint32_t entry, uint32_t address) {
    if (!quiet) {
        const uint32_t h = log_event(mix(entry, address));
        w8(ARENA + 0x900 + h % 0x100, (uint8_t)h);
    }
    return bridge_active;
}
/* Rewrite 3 stage A2: the native routine hands textured faces to the bridge's
 * direct entry, which stands where the callback's first lines call
 * gp_native_textured_variant_entry; it logs the same event. */
int gp_native_textured_direct_entry(uint32_t entry, uint32_t address) { return gp_native_textured_variant_entry(entry, address); }
void gp_native_engine_direct_face_counts(uint64_t *direct, uint64_t *declined, uint64_t *checked) { *direct = *declined = *checked = 0; }
/* The textured callbacks' first lines, as lifted, then a stand-in body. */
static void textured_callback(uint32_t entry) {
    g_cur_func = entry;
    const uint32_t r[8] = { g_eax, g_ecx, g_edx, g_ebx, g_esp, g_esi, g_edi, g_ebp };
    gp_native_session_require_frame(entry);
    if (gp_native_textured_variant_entry(entry, r[0])) {
        g_eax = r[0], g_ecx = r[1], g_edx = r[2], g_ebx = r[3], g_esp = r[4] + 4, g_esi = r[5], g_edi = r[6], g_ebp = r[7];
        return;
    }
    callback(entry ^ 0x20000000u);
}
void sub_00499138(void) { textured_callback(0x00499138u); }
void sub_00499608(void) { textured_callback(0x00499608u); }
void sub_0049B5E4(void) { textured_callback(0x0049B5E4u); }
void sub_0049B5F4(void) { textured_callback(0x0049B5F4u); }
static void hook(void) {
    hook_calls++;
    const uint32_t h = log_event(0x59E1D000u);
    w8(ARENA + 0xA00 + h % 0x100, (uint8_t)h);
    g_cur_func = mix(h, 9);   /* another thread ran */
}

/* The dispatch table: a sorted table the size of the game's, searched as
 * recomp_lookup searches it, so the timing pays the same kind of search. */
enum { TABLE = 8192 };
static uint32_t table_va[TABLE];
static recomp_func_t table_fn[TABLE];
static void filler(void) { abort(); }
static void make_table(void) {
    static const struct { uint32_t va; recomp_func_t fn; } real[] = {
        { 0x00496530u, cb_flat }, { 0x00497368u, cb_gouraud }, { 0x00499138u, sub_00499138 },
        { 0x00499608u, sub_00499608 }, { 0x0049B5E4u, sub_0049B5E4 }, { 0x0049B5F4u, sub_0049B5F4 },
        { 0x00777000u, cb_gouraud },   /* the manual table answers first when manual_on */
    };
    const int n = (int)(sizeof real / sizeof real[0]);
    for (int i = 0; i < TABLE - n; i++) table_va[i] = 0x00401001u + 0x80u * (uint32_t)i, table_fn[i] = filler;
    for (int k = 0; k < n; k++) table_va[TABLE - n + k] = real[k].va, table_fn[TABLE - n + k] = real[k].fn;
    for (int i = 1; i < TABLE; i++)   /* insertion sort: only the last few are out of place */
        for (int j = i; j > 0 && table_va[j - 1] > table_va[j]; j--) {
            const uint32_t v = table_va[j]; table_va[j] = table_va[j - 1], table_va[j - 1] = v;
            const recomp_func_t f = table_fn[j]; table_fn[j] = table_fn[j - 1], table_fn[j - 1] = f;
        }
}
recomp_func_t recomp_lookup(uint32_t va) {
    int lo = 0, hi = TABLE - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (table_va[mid] == va) return table_fn[mid];
        if (table_va[mid] < va) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}
recomp_func_t recomp_lookup_manual(uint32_t va) { return manual_on && va == 0x00777000u ? cb_manual : NULL; }
recomp_func_t recomp_lookup_import(uint32_t va) { return va == 0x7FF00000u ? cb_import : NULL; }
static const uint32_t callback_pool[] = { 0x00496530u, 0x00497368u, 0x00499138u, 0x00499608u, 0x0049B5E4u,
                                          0x0049B5F4u, 0x7FF00000u, 0x00777000u };

/* --- State. */
typedef struct {
    uint32_t r[8], fk, fa, fb, fcf, backedges, hooks, cur, idx, count, trace[ICALL_TRACE_SIZE], from[ICALL_TRACE_SIZE];
} state;
static void save(state *s) {
    const uint32_t r[8] = { g_eax, g_ecx, g_edx, g_ebx, g_esp, g_esi, g_edi, g_ebp };
    memcpy(s->r, r, sizeof r);
    s->fk = g_flag_k, s->fa = g_flag_a, s->fb = g_flag_b, s->fcf = g_flag_cf;
    s->backedges = g_backedges, s->hooks = hook_calls, s->cur = g_cur_func;
    s->idx = g_icall_trace_idx, s->count = g_icall_count;
    memcpy(s->trace, g_icall_trace, sizeof s->trace), memcpy(s->from, g_icall_from, sizeof s->from);
}
static void load(const state *s) {
    g_eax = s->r[0], g_ecx = s->r[1], g_edx = s->r[2], g_ebx = s->r[3];
    g_esp = s->r[4], g_esi = s->r[5], g_edi = s->r[6], g_ebp = s->r[7];
    g_flag_k = s->fk, g_flag_a = s->fa, g_flag_b = s->fb, g_flag_cf = s->fcf;
    g_backedges = s->backedges, hook_calls = s->hooks, g_cur_func = s->cur;
    g_icall_trace_idx = s->idx, g_icall_count = s->count;
    memcpy(g_icall_trace, s->trace, sizeof s->trace), memcpy(g_icall_from, s->from, sizeof s->from);
}
static const struct { uint32_t va, size; } regions[] = { { GLOB, GLOB_SIZE }, { HIGH, HIGH_SIZE }, { ARENA, ARENA_SIZE } };
enum { MEM_TOTAL = GLOB_SIZE + HIGH_SIZE + ARENA_SIZE };
static void copy_mem(uint8_t *p) { for (int i = 0; i < 3; i++) memcpy(p, host(regions[i].va), regions[i].size), p += regions[i].size; }
static void put_mem(const uint8_t *p) { for (int i = 0; i < 3; i++) memcpy(host(regions[i].va), p, regions[i].size), p += regions[i].size; }
static int same_mem(const uint8_t *p) {
    for (int i = 0; i < 3; i++) {
        if (memcmp(host(regions[i].va), p, regions[i].size)) return 0;
        p += regions[i].size;
    }
    return 1;
}
static uint32_t first_difference(const uint8_t *p) {
    for (int i = 0; i < 3; i++) {
        for (uint32_t k = 0; k < regions[i].size; k++) if (host(regions[i].va)[k] != p[k]) return regions[i].va + k;
        p += regions[i].size;
    }
    return 0;
}

/* --- One random case. */
static const char *path_name;
static void make_case(void) {
    for (int i = 0; i < 3; i++) for (uint32_t k = 0; k < regions[i].size; k += 4) w32(regions[i].va + k, rnd());
    /* Texture nodes (the cache list) and descriptors. */
    for (uint32_t j = 0; j < NODE_COUNT; j++) {
        const uint32_t node = NODES + 0x40u * j;
        w32(node + 8, NODES + 0x40u * below(NODE_COUNT)), w32(node + 0xC, NODES + 0x40u * below(NODE_COUNT));
    }
    w32(0x532D58u, NODES + 0x40u * below(NODE_COUNT));
    for (uint32_t k = 0; k < DESC_COUNT; k++) {
        const uint32_t texture = NODES + 0x40u * below(NODE_COUNT) + 0x28u;
        w32(DESCS + 8u * k, below(5) ? texture : texture | (1u + below(3)));
    }
    /* Face flags. */
    static const uint8_t kinds[] = { 1, 2, 4, 2, 2, 1, 4, 0, 3, 5, 6, 7 };
    uint8_t lo = (uint8_t)((rnd() & 0x78u) | kinds[below(sizeof kinds)]);
    const uint32_t shade = below(3);
    if (shade == 0) lo |= 0x80; else lo &= 0x7F;
    uint8_t hi = (uint8_t)rnd();
    if (below(3)) hi &= (uint8_t)~0x60u;
    w16(0x53E048u, (uint16_t)(lo | hi << 8));
    w16(0x53E04Cu, below(4) ? 0 : (uint16_t)rnd());
    w16(0x53E042u, below(4) ? 0xFFFFu : (uint16_t)rnd());
    /* A 32-bit host maps only the compared regions, so it skips the declined
     * paths whose lifted code follows pointers this harness does not set up
     * ([53E050] & 3, per-vertex shading, long vertex lists); the 64-bit host,
     * which reserves all 4 GiB, covers them. */
    const int wide = UINTPTR_MAX > 0xFFFFFFFFu;
    w8(0x53E050u, (uint8_t)((below(10) || !wide ? 0 : 1 + below(3)) | (shade == 1 || below(2) ? 4 : 0) | (rnd() & 0xF8u)));
    path_name = shade == 0 ? "lit" : shade == 1 ? "faded" : "plain";
    /* The face: descriptor pointers at +0, +4 and +8 (it may be advanced). */
    const uint32_t face = FACES + below(0x200);
    w32(0x53DFB8u, face);
    for (int k = 0; k < 3; k++) w32(face + 4u * (uint32_t)k, DESCS + 8u * below(DESC_COUNT));
    w32(0x800674u, DESCS + 8u * below(DESC_COUNT));
    w16(0x53E040u, below(6) || !wide ? 0 : (uint16_t)rnd());
    /* 256 words or more reach 53DF34 and the face pointers (declined; the
     * lifted copy then follows the overwritten pointers: 64-bit host only). */
    w16(0x53E04Au, below(10) ? (uint16_t)below(8) : (uint16_t)below(wide ? 300 : 256));
    {   /* As in the game, the descriptor follows the vertex list that a
         * gouraud-textured face copies: put one where the routine reads it. */
        uint32_t m48, m4c, m42, m40, m4a;
        memcpy(&m48, host(0x53E048u), 2), memcpy(&m4c, host(0x53E04Cu), 2), memcpy(&m42, host(0x53E042u), 2);
        m48 &= 0xFFFF, m4c &= 0xFFFF, m42 &= 0xFFFF;
        memcpy(&m40, host(0x53E040u), 2), memcpy(&m4a, host(0x53E04Au), 2);
        m40 &= 0xFFFF, m4a &= 0xFFFF;
        const uint32_t word = (m48 | m4c) & m42, h = word >> 8, fade = *host(0x53E050u);
        uint32_t l = word & 0xFF, off = 0;
        if ((h & 0x20) && (l & 2)) l = (l ^ 2) | 1, off = 4;
        if ((h & 0x40) && (l & 4)) l = (l ^ 4) | 1;
        const int lit = (l & 0x80) != 0, faded = !lit && (fade & 4);
        if ((lit || faded) && (l & 4) && !m40) off += 2 + 2 * m4a;
        w32(face + off, DESCS + 8u * below(DESC_COUNT));
    }
    /* Lights and the normal. */
    const uint32_t lights = below(10) < 7 ? below(7) : below(4) ? below(40) : 0u - below(100);
    w32(0x525718u, lights);
    const uint32_t light = LIGHTS + below(16);
    w32(0x53DF34u, light);
    for (uint32_t i = 0; i < 40; i++) {
        static const uint32_t types[] = { 1, 1, 2, 2, 4, 0, 3 };
        w32(light + 15 * i + 0xB, below(10) ? types[below(7)] : rnd());
    }
    const uint32_t model = NORMALS + below(64);
    w32(0x53DFE4u, model), w32(model + 0x2E, NORMALS + 0x100 + below(256)), w32(0x53DFDCu, below(24));
    w32(0x541D10u, SHADES);
    /* Callbacks. */
    static const uint32_t slots[] = { 0x525674u, 0x525678u, 0x52567Cu, 0x525680u, 0x5256A4u, 0x5256A8u, 0x5256ACu, 0x5256B0u };
    for (int k = 0; k < 8; k++) w32(slots[k], callback_pool[below(sizeof callback_pool / sizeof callback_pool[0])]);
    w32(LOG, 0);
    /* Registers, flags, back-edges. */
    g_esp = STACK + 0x4000 + 4 * below(0x800);
    g_eax = rnd(), g_ecx = rnd(), g_edx = rnd(), g_ebx = rnd(), g_esi = rnd(), g_edi = rnd(), g_ebp = rnd();
    g_flag_k = rnd() % 8, g_flag_a = rnd(), g_flag_b = rnd(), g_flag_cf = rnd() & 1;
    g_backedges = below(4) ? rnd() % 0x10010u : 0xFFF0u + below(32);
    recomp_yield_hook = below(2) ? hook : NULL;
    hook_calls = 0;
    g_cur_func = 0x00489434u;
    g_icall_trace_idx = rnd(), g_icall_count = rnd();
    for (int i = 0; i < ICALL_TRACE_SIZE; i++) g_icall_trace[i] = rnd(), g_icall_from[i] = rnd();
    bridge_active = below(4) != 0, manual_on = below(2);
}

static int check(unsigned long cases, unsigned long long seed) {
    rng = seed * 0x9E3779B97F4A7C15ull | 1;
    uint8_t *before = malloc(MEM_TOTAL), *after_a = malloc(MEM_TOTAL);
    unsigned long compared = 0, declined = 0, handovers = 0, bad = 0, hooked = 0, by_path[3] = { 0 }, events = 0;
    for (unsigned long c = 0; c < cases; c++) {
        make_case();
        copy_mem(before);
        state s0, a, b;
        save(&s0);
        sub_00489434();
        save(&a);
        copy_mem(after_a);
        put_mem(before), load(&s0);
        if (!gp_native_faces_489434()) {
            state d;
            save(&d);
            if (a.hooks != s0.hooks) handovers++; else declined++;
            if (!same_mem(before) || memcmp(&d, &s0, sizeof d)) { printf("case %lu: declined but changed state\n", c); bad++; }
            continue;
        }
        save(&b);
        compared++, by_path[path_name[0] == 'l' ? 0 : path_name[0] == 'f' ? 1 : 2]++, events += r32(LOG);
        if (a.hooks != s0.hooks) hooked++;
        if (!same_mem(after_a) || memcmp(&a, &b, sizeof a)) {
            if (getenv("DUMP") && strtoul(getenv("DUMP"), NULL, 10) == c) {
                uint32_t off = 0;
                for (int i = 0; i < 3; i++) {
                    for (uint32_t k = 0; k < regions[i].size; k++)
                        if (host(regions[i].va)[k] != after_a[off + k])
                            printf("  %08x: before %02x lifted %02x native %02x\n", regions[i].va + k, before[off + k],
                                   after_a[off + k], host(regions[i].va)[k]);
                    off += regions[i].size;
                }
                printf("  regs lifted:"); for (int i = 0; i < 8; i++) printf(" %08x", a.r[i]);
                printf("\n  regs native:"); for (int i = 0; i < 8; i++) printf(" %08x", b.r[i]);
                printf("\n  start:"); for (int i = 0; i < 8; i++) printf(" %08x", s0.r[i]);
                printf("\n  [53DFB8] %08x [53DF88] %08x [532D58] %08x\n", r32(0x53DFB8u), r32(0x53DF88u), r32(0x532D58u));
                uint32_t g[16];
                const uint32_t at[16] = { 0x53E048u, 0x53E04Cu, 0x53E040u, 0x53E04Au, 0x53E050u, 0x53DFB8u, 0x525718u, 0x800674u,
                                          0x52567Cu, 0x525680u, 0x5256ACu, 0x5256B0u, 0x525674u, 0x5256A4u, 0x525678u, 0x5256A8u };
                for (int i = 0; i < 16; i++) { memcpy(&g[i], before + (at[i] >= HIGH ? GLOB_SIZE + at[i] - HIGH : at[i] - GLOB), 4);
                    printf("  start [%06x] %08x\n", at[i], g[i]); }
                printf("  bridge %d manual %d hook %d\n", bridge_active, manual_on, recomp_yield_hook != NULL);
            }
            if (bad++ < 10) {
                printf("case %lu (%s, flags %04x, [53E050] %02x, lights %d): MISMATCH memory %s; ", c, path_name,
                       before[0x53E048u - GLOB] | before[0x53E049u - GLOB] << 8, before[0x53E050u - GLOB],
                       (int)(before[0x525718u - GLOB] | before[0x525719u - GLOB] << 8), same_mem(after_a) ? "same" : "differs");
                for (int i = 0; i < 8; i++) if (a.r[i] != b.r[i]) printf("r%d %08x/%08x ", i, a.r[i], b.r[i]);
                printf("flags %x %x %x %x / %x %x %x %x backedges %u/%u hooks %u/%u cur %x/%x icalls %u/%u\n",
                       a.fk, a.fa, a.fb, a.fcf, b.fk, b.fa, b.fb, b.fcf, a.backedges, b.backedges, a.hooks, b.hooks,
                       a.cur, b.cur, a.idx, b.idx);
                if (!same_mem(after_a)) {
                    const uint32_t at = first_difference(after_a);
                    uint32_t off = 0;
                    for (int i = 0; i < 3; i++) {
                        if (at >= regions[i].va && at < regions[i].va + regions[i].size) { off += at - regions[i].va; break; }
                        off += regions[i].size;
                    }
                    printf("  first differing byte %08x: lifted %02x native %02x\n", at, after_a[off], *host(at));
                }
            }
        }
    }
    printf("%lu cases: %lu compared (lit/faded/plain %lu/%lu/%lu; %lu with a hand-over; %lu logged events), "
           "%lu mismatches; %lu left to the lifted routine with a hand-over due, %lu declined\n",
           cases, compared, by_path[0], by_path[1], by_path[2], hooked, events, bad, handovers, declined);
    free(before), free(after_a);
    return bad ? 1 : 0;
}

/* --- Timing: typical city faces, the bridge active and returning at once. */
static double now(void) {
#ifdef _WIN32
    LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);return (double)t.QuadPart/f.QuadPart;
#else
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;
#endif
}
static void time_one(const char *name, uint8_t lo, uint8_t hi, uint8_t fade, uint32_t lights, uint32_t table_va) {
    rng = 777;
    for (int i = 0; i < 3; i++) for (uint32_t k = 0; k < regions[i].size; k += 4) w32(regions[i].va + k, rnd() & 0x00FF00FFu);
    for (uint32_t j = 0; j < NODE_COUNT; j++) {
        const uint32_t node = NODES + 0x40u * j;
        w32(node + 8, NODES + 0x40u * ((j + 1) % NODE_COUNT)), w32(node + 0xC, NODES + 0x40u * ((j + NODE_COUNT - 1) % NODE_COUNT));
    }
    w32(0x532D58u, NODES);
    for (uint32_t k = 0; k < DESC_COUNT; k++) w32(DESCS + 8u * k, NODES + 0x40u * k + 0x28u);
    w32(0x53DF34u, LIGHTS);
    for (uint32_t i = 0; i < 8; i++) w32(LIGHTS + 15 * i + 0xB, i == 1 ? 2 : 1);
    w32(0x53DFE4u, NORMALS), w32(NORMALS + 0x2E, NORMALS + 0x100), w32(0x53DFDCu, 3);
    w32(0x541D10u, SHADES), w16(0x53E040u, 0), w16(0x53E04Au, 4);
    w32(0x525718u, lights);
    w32(0x5256B0u, table_va), w32(0x525680u, table_va), w32(0x5256ACu, table_va), w32(0x52567Cu, table_va);
    w32(0x5256A4u, 0x00496530u), w32(0x525674u, 0x00496530u);
    w32(0x5256A8u, 0x00497368u), w32(0x525678u, 0x00497368u);
    recomp_yield_hook = NULL, bridge_active = 1, manual_on = 0, quiet = 1;
    const int calls = 200000;
    double best[2] = { 1e9, 1e9 };
    for (int round = 0; round < 7; round++)
        for (int which = 0; which < 2; which++) {
            const double t0 = now();
            for (int i = 0; i < calls; i++) {
                /* A fresh face each call, as the model loop advances [53DFB8]. */
                w16(0x53E048u, (uint16_t)(lo | hi << 8)), w16(0x53E04Cu, 0), w16(0x53E042u, 0xFFFFu), w8(0x53E050u, fade);
                w32(0x53DFB8u, FACES + 16u * (uint32_t)(i & 63));
                w32(FACES + 16u * (uint32_t)(i & 63), DESCS + 8u * (uint32_t)(i & 63));
                w32(FACES + 16u * (uint32_t)(i & 63) + 4, DESCS + 8u * (uint32_t)((i + 1) & 63));
                g_esp = STACK + 0x8000, g_cur_func = 0x00489434u, w32(LOG, 0);
                if (which) {
                    if (!gp_native_faces_489434()) { fprintf(stderr, "timing case %s declined\n", name); exit(2); }
                } else sub_00489434();
            }
            const double ns = (now() - t0) * 1e9 / calls;
            if (ns < best[which]) best[which] = ns;
        }
    quiet = 0;
    printf("%-34s lifted %6.1f ns a call, native %6.1f ns, %.2f x, saves %5.1f ns\n", name, best[0], best[1],
           best[0] / best[1], best[0] - best[1]);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    /* Match the Linux harness: every guest address is zero-backed. Windows
     * charges 4 GiB commit, but only touched test pages occupy physical RAM. */
    void *m=VirtualAlloc(NULL,1ull<<32,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!m)return 2;
    g_mem_base=(ptrdiff_t)(uintptr_t)m;
    for(unsigned i=0;i<3;i++)
        if(!VirtualAlloc((void *)((uintptr_t)m+regions[i].va),regions[i].size,MEM_COMMIT,PAGE_READWRITE))return 2;
#else
    if (UINTPTR_MAX > 0xFFFFFFFFu) {
        void *m = mmap(NULL, 1ull << 32, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (m == MAP_FAILED) { perror("mmap"); return 2; }
        g_mem_base = (ptrdiff_t)(uintptr_t)m;
    } else {
        for (int i = 0; i < 3; i++)
            if (mmap((void *)(uintptr_t)regions[i].va, regions[i].size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) { perror("mmap"); return 2; }
        g_mem_base = 0;
    }
#endif
    make_table();
    if (argc >= 2 && !strcmp(argv[1], "check"))
        return check(argc > 2 ? strtoul(argv[2], NULL, 10) : 10000, argc > 3 ? strtoull(argv[3], NULL, 10) : 1);
    if (argc >= 2 && !strcmp(argv[1], "time")) {
        time_one("lit textured, 1 light", 0x82, 0x00, 0x00, 1, 0x00499138u);
        time_one("lit textured, 2 lights", 0x82, 0x00, 0x00, 2, 0x00499138u);
        time_one("lit textured, 3 lights, faded", 0x82, 0x00, 0x04, 3, 0x00499138u);
        time_one("lit flat, 2 lights", 0x81, 0x00, 0x00, 2, 0x00499138u);
        time_one("faded textured", 0x02, 0x00, 0x04, 0, 0x00499138u);
        time_one("plain textured", 0x02, 0x00, 0x00, 0, 0x00499138u);
        time_one("plain flat", 0x01, 0x00, 0x00, 0, 0x00499138u);
        time_one("plain gouraud, 4 vertices", 0x04, 0x00, 0x00, 0, 0x00499138u);
        return 0;
    }
    fprintf(stderr, "usage: harness check [CASES [SEED]] | harness time\n");
    return 2;
}
