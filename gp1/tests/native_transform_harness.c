/* Rewrite 2 check (9 December 2026; docs/FRAMERATE-REWRITES.md): the lifted
 * 4875B8 against the native transform (src/native_transform.c) on random
 * inputs, then a timing of both. scripts/check_native_transform.sh builds it
 * with a copy of the lifted routine taken from the ignored lift, which is why
 * it is not a CTest target.
 *
 *   harness check CASES SEED   compare guest memory, registers, flags,
 *                              back-edge count and hand-overs on CASES inputs
 *   harness time               ns a call and a vertex, lifted and native
 *
 * Guest memory: a 1 MiB arena at 0x10000000 and the page holding 53E020,
 * 53E02C and 53E052. On a 64-bit host they live in a 4 GiB reservation at
 * g_mem_base; on a 32-bit host (flat) they are mapped at those addresses. */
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
int gp_model_oracle_enter(uint32_t entry, void (*body)(void)) { (void)entry, (void)body; return 0; }
void sub_004875B8(void);
int gp_native_transform_4875b8(void);

enum { ARENA = 0x10000000u, ARENA_SIZE = 1u << 20, GPAGE = 0x53E000u, GPAGE_SIZE = 0x1000u };
static uint8_t *host(uint32_t va) { return (uint8_t *)((uintptr_t)va + (uintptr_t)g_mem_base); }

static uint64_t rng;
static uint32_t rnd(void) { rng ^= rng << 13, rng ^= rng >> 7, rng ^= rng << 17; return (uint32_t)(rng >> 16); }
static uint32_t below(uint32_t n) { return n ? rnd() % n : 0; }
static uint16_t i16(void) {
    static const uint16_t edge[] = { 0x8000, 0x7FFF, 0, 1, 0xFFFF, 0x4000, 0xC000, 0x3FFF };
    return below(5) ? (uint16_t)rnd() : edge[below(8)];
}
static void w16(uint32_t va, uint16_t v) { memcpy(host(va), &v, 2); }
static void w32(uint32_t va, uint32_t v) { memcpy(host(va), &v, 4); }

static uint32_t hook_calls;
static void hook(void) { hook_calls++; }

typedef struct {
    uint32_t r[8], fk, fa, fb, fcf, backedges, hooks;
} state;
static void save(state *s) {
    const uint32_t r[8] = { g_eax, g_ecx, g_edx, g_ebx, g_esp, g_esi, g_edi, g_ebp };
    memcpy(s->r, r, sizeof r);
    s->fk = g_flag_k, s->fa = g_flag_a, s->fb = g_flag_b, s->fcf = g_flag_cf;
    s->backedges = g_backedges, s->hooks = hook_calls;
}
static void load(const state *s) {
    g_eax = s->r[0], g_ecx = s->r[1], g_edx = s->r[2], g_ebx = s->r[3];
    g_esp = s->r[4], g_esi = s->r[5], g_edi = s->r[6], g_ebp = s->r[7];
    g_flag_k = s->fk, g_flag_a = s->fa, g_flag_b = s->fb, g_flag_cf = s->fcf;
    g_backedges = s->backedges, hook_calls = s->hooks;
}

/* One random case. layout 0: records below the table (bounded check);
 * 1: records after the table (exact index scan); 2: an overlap the native
 * transform must decline or reproduce. */
static int format_of_case, layout_of_case;
static void make_case(void) {
    for (uint32_t i = 0; i < ARENA_SIZE; i += 4) w32(ARENA + i, rnd());
    for (uint32_t i = 0; i < GPAGE_SIZE; i += 4) w32(GPAGE + i, rnd());
    const uint32_t weights = below(100);
    const uint32_t format = weights < 5 ? 0 : weights < 30 ? 1 : weights < 95 ? 2 : 3;
    const uint32_t layout = below(10) < 6 ? 0 : below(10) < 7 ? 1 : 2;
    format_of_case = (int)format, layout_of_case = (int)layout;
    const uint32_t shape = ARENA + 0x100 + below(64), basis = ARENA + 0x200 + below(64);
    uint32_t data = ARENA + 0x1000 + below(256), table = ARENA + 0x20000 + below(256) * 4;
    uint32_t records = layout == 1 ? ARENA + 0x60000 + below(256) : ARENA + 0x8000 + below(256);   /* 1: inside the index bound */
    uint32_t esp = ARENA + 0xF8000 + below(256) * 4;
    uint32_t count = below(10) < 8 ? below(120) : below(10) ? below(700) : below(3000);
    w16(shape + 2, (uint16_t)((rnd() & ~3u) | format));
    for (int k = 0; k < 9; k++) w16(basis + 2 * k, i16());
    if (format == 1) for (uint32_t i = 0; i < 3 * count; i++) w16(data + 2 * i, i16());
    if (format == 2) {
        int32_t n[3];
        for (int k = 0; k < 3; k++) {
            n[k] = below(10) ? (int32_t)below(64) : -(int32_t)below(40000);
            if (n[k] < -32768) n[k] = -32768;
            w16(data + 2 * k, (uint16_t)n[k]);
        }
        uint32_t entries = 0, v = data + 6;
        for (int k = 0; k < 3; k++) if (n[k] > 0) entries += (uint32_t)n[k];
        for (uint32_t i = 0; i < entries; i++, v += 2) w16(v, i16());
        for (uint32_t i = 0; i < count; i++)
            for (int k = 0; k < 3; k++, v += 2) {
                const uint32_t m = n[k] > 0 ? (uint32_t)n[k] : 0;
                uint32_t index = below(20) ? below(m ? m : 4) : below(20) || layout == 1 ? m + below(40) : below(0x8000);
                w16(v, (uint16_t)(index | (rnd() & 0x8000u)));
            }
    }
    if (layout == 2) {   /* make one written region meet one read region */
        /* A 32-bit host maps only the arena and the page area: skip the
         * cases where the stack frame meets the shape record or the records,
         * or the table meets the vertex count, because the lifted routine
         * then reads a pushed register or a clobbered local as a pointer, or
         * writes records over its stack frame (all covered on the 64-bit
         * host, which reserves the whole 4 GiB). */
        uint32_t choice = below(6);
        if (UINTPTR_MAX == 0xFFFFFFFFu && (choice == 5 || choice == 2 || choice == 4)) choice = below(3) ? (below(2) ? 0 : 1) : 3;
        switch (choice) {
        case 0: records = data + below(64); break;
        case 1: table = data + 2 + below(32); break;
        case 2: esp = records + 0x30 + below(64); break;
        case 3: records = basis - 0x18; break;
        case 4: table = GPAGE + 0x02C - below(12) * 4; break;   /* table meets 53E052 or 53E02C */
        default: esp = shape + 0x30 + below(8); break;
        }
        if (table >= GPAGE && table < GPAGE + GPAGE_SIZE) count = below(4);   /* stay inside the page */
    }
    w32(shape + 0x22, data);
    w32(0x53E020, records), w32(0x53E02C, table), w16(0x53E052, (uint16_t)count);
    g_eax = shape, g_edx = basis, g_esp = esp;
    g_ecx = rnd(), g_ebx = rnd(), g_esi = rnd(), g_edi = rnd(), g_ebp = rnd();
    g_flag_k = rnd() % 8, g_flag_a = rnd(), g_flag_b = rnd(), g_flag_cf = rnd() & 1;
    g_backedges = below(4) ? rnd() % 0x10010u : 0xFFF0u + below(32);
    recomp_yield_hook = below(2) ? hook : NULL;
    hook_calls = 0;
}

static uint8_t *copy_mem(void) {
    uint8_t *p = malloc(ARENA_SIZE + GPAGE_SIZE);
    memcpy(p, host(ARENA), ARENA_SIZE), memcpy(p + ARENA_SIZE, host(GPAGE), GPAGE_SIZE);
    return p;
}
static void put_mem(const uint8_t *p) { memcpy(host(ARENA), p, ARENA_SIZE), memcpy(host(GPAGE), p + ARENA_SIZE, GPAGE_SIZE); }
static int same_mem(const uint8_t *p) {
    return !memcmp(host(ARENA), p, ARENA_SIZE) && !memcmp(host(GPAGE), p + ARENA_SIZE, GPAGE_SIZE);
}

static int check(unsigned long cases, unsigned long long seed) {
    rng = seed * 0x9E3779B97F4A7C15ull | 1;
    unsigned long compared = 0, declined = 0, wrong_decline = 0, bad = 0, by_format[4] = { 0 }, hooked = 0;
    unsigned long declined_by_layout[3] = { 0 }, cases_by_layout[3] = { 0 }, handover_declines = 0;
    for (unsigned long c = 0; c < cases; c++) {
        make_case();
        cases_by_layout[layout_of_case]++;
        uint8_t *before = copy_mem();
        state s0, a, b;
        save(&s0);
        sub_004875B8();
        save(&a);
        uint8_t *after_a = copy_mem();
        put_mem(before), load(&s0);
        if (!gp_native_transform_4875b8()) {
            state d;
            save(&d);
            /* A call whose lifted run handed over must be declined (the
             * game then runs the lifted routine); any other decline needs an
             * overlap. */
            if (a.hooks != s0.hooks) handover_declines++;
            else declined++, declined_by_layout[layout_of_case]++;
            if (!same_mem(before) || memcmp(&d, &s0, sizeof d)) { printf("case %lu: declined but changed state\n", c); bad++; }
            if (a.hooks == s0.hooks && layout_of_case != 2) wrong_decline++;
        } else {
            save(&b);
            compared++, by_format[format_of_case]++;
            if (b.hooks != s0.hooks || a.hooks != s0.hooks) { printf("case %lu: accepted although a hand-over fell due\n", c); bad++; }
            if (recomp_yield_hook) hooked++;
            if (!same_mem(after_a) || memcmp(&a, &b, sizeof a)) {
                if (bad++ < 10) {
                    printf("case %lu: MISMATCH format %d layout %d memory %s; ", c, format_of_case, layout_of_case,
                           same_mem(after_a) ? "same" : "differs");
                    for (int i = 0; i < 8; i++) if (a.r[i] != b.r[i]) printf("r%d %08x/%08x ", i, a.r[i], b.r[i]);
                    printf("flags %x %x %x %x / %x %x %x %x backedges %u/%u hooks %u/%u\n", a.fk, a.fa, a.fb, a.fcf,
                           b.fk, b.fa, b.fb, b.fcf, a.backedges, b.backedges, a.hooks, b.hooks);
                    if (!same_mem(after_a))
                        for (uint32_t i = 0; i < ARENA_SIZE + GPAGE_SIZE; i++) {
                            const uint8_t *m = i < ARENA_SIZE ? host(ARENA + i) : host(GPAGE + i - ARENA_SIZE);
                            if (*m != after_a[i]) {
                                printf("  first differing byte %08x: lifted %02x native %02x\n",
                                       i < ARENA_SIZE ? ARENA + i : GPAGE + i - ARENA_SIZE, after_a[i], *m);
                                break;
                            }
                        }
                }
            }
        }
        free(before), free(after_a);
    }
    printf("%lu cases (layouts 0/1/2: %lu/%lu/%lu): %lu compared (formats 0/1/2/3: %lu/%lu/%lu/%lu; "
           "%lu with the hand-over hook set), %lu mismatches; %lu left to the lifted routine because it handed over; "
           "%lu declined for an overlap (layouts 0/1/2: %lu/%lu/%lu), %lu declined without a reason\n",
           cases, cases_by_layout[0], cases_by_layout[1], cases_by_layout[2],
           compared, by_format[0], by_format[1], by_format[2], by_format[3], hooked, bad, handover_declines, declined,
           declined_by_layout[0], declined_by_layout[1], declined_by_layout[2], wrong_decline);
    return bad || wrong_decline ? 1 : 0;
}

static double now(void) {
#ifdef _WIN32
    LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);return (double)t.QuadPart/f.QuadPart;
#else
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;
#endif
}
/* A typical city call (format 2, 12 entries an axis, 80 vertices) and a
 * format 1 call of 48 vertices, with valid indexes and no hand-over. */
static void time_one(int format, uint32_t count, uint32_t entries_per_axis) {
    rng = 12345;
    const uint32_t shape = ARENA + 0x100, basis = ARENA + 0x200, data = ARENA + 0x1000;
    const uint32_t table = ARENA + 0x20000, records = ARENA + 0x8000, esp = ARENA + 0xF8000;
    w16(shape + 2, (uint16_t)format), w32(shape + 0x22, data);
    for (int k = 0; k < 9; k++) w16(basis + 2 * k, (uint16_t)(rnd() % 32768 - 16384));
    uint32_t v = data;
    if (format == 1) for (uint32_t i = 0; i < 3 * count; i++) w16(data + 2 * i, (uint16_t)(rnd() % 4096 - 2048));
    else {
        for (int k = 0; k < 3; k++) w16(data + 2 * k, (uint16_t)entries_per_axis);
        v = data + 6;
        for (uint32_t i = 0; i < 3 * entries_per_axis; i++, v += 2) w16(v, (uint16_t)(rnd() % 4096 - 2048));
        for (uint32_t i = 0; i < 3 * count; i++, v += 2) w16(v, (uint16_t)(rnd() % entries_per_axis | (rnd() & 0x8000u)));
    }
    w32(0x53E020, records), w32(0x53E02C, table), w16(0x53E052, (uint16_t)count);
    recomp_yield_hook = NULL;
    const int calls = 200000;
    double best[2] = { 1e9, 1e9 };
    for (int round = 0; round < 5; round++)
        for (int which = 0; which < 2; which++) {
            const double t0 = now();
            for (int i = 0; i < calls; i++) {
                g_eax = shape, g_edx = basis, g_esp = esp;
                if (which) gp_native_transform_4875b8(); else sub_004875B8();
            }
            const double ns = (now() - t0) * 1e9 / calls;
            if (ns < best[which]) best[which] = ns;
        }
    printf("format %d, %u vertices%s: lifted %.1f ns a call (%.2f a vertex), native %.1f ns (%.2f a vertex), %.2f x\n",
           format, count, format == 2 ? ", 12 entries an axis" : "", best[0], best[0] / count, best[1], best[1] / count,
           best[0] / best[1]);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    /* Match the Linux harness: every guest address is zero-backed. Windows
     * charges 4 GiB commit, but only touched test pages occupy physical RAM. */
    void *m=VirtualAlloc(NULL,1ull<<32,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!m)return 2;
    g_mem_base=(ptrdiff_t)(uintptr_t)m;
    if(!VirtualAlloc((void *)((uintptr_t)m+ARENA),4u<<20,MEM_COMMIT,PAGE_READWRITE)||
       !VirtualAlloc((void *)((uintptr_t)m+GPAGE),1u<<20,MEM_COMMIT,PAGE_READWRITE))return 2;
#else
    if (UINTPTR_MAX > 0xFFFFFFFFu) {
        void *m = mmap(NULL, 1ull << 32, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (m == MAP_FAILED) { perror("mmap"); return 2; }
        g_mem_base = (ptrdiff_t)(uintptr_t)m;
    } else {
        /* 4 MiB: an overlap test can let the lifted routine write records
         * past the compared 1 MiB. */
        if (mmap((void *)(uintptr_t)ARENA, 4u << 20, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED ||
            /* 1 MiB from the page: out-of-range index tests read past it. */
            mmap((void *)(uintptr_t)GPAGE, 1u << 20, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) { perror("mmap"); return 2; }
        g_mem_base = 0;
    }
#endif
    if (argc >= 2 && !strcmp(argv[1], "check"))
        return check(argc > 2 ? strtoul(argv[2], NULL, 10) : 10000, argc > 3 ? strtoull(argv[3], NULL, 10) : 1);
    if (argc >= 2 && !strcmp(argv[1], "time")) {
        time_one(2, 80, 12), time_one(2, 257, 24), time_one(1, 48, 0), time_one(1, 200, 0);
        return 0;
    }
    fprintf(stderr, "usage: harness check [CASES [SEED]] | harness time\n");
    return 2;
}
