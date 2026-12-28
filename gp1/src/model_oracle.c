/* Model-path oracle (Rewrite 2 step 1, 9 December 2026; docs/FRAMERATE-REWRITES.md).
 *
 * For a sampled call of a selected lifted routine, the oracle saves the
 * register file and every tracked guest range, runs the routine (run A),
 * records every byte it changed, puts those bytes and the registers back, and
 * runs a candidate from the same state (run B). Run B must change the same
 * bytes to the same values and leave the same registers. The candidate is the
 * native transform (native_transform.c); with GP_NATIVE_TRANSFORM=0 run B is
 * the lifted routine again, the self-replay that made later comparisons
 * trustworthy.
 *
 * The entry hook also dispatches the native transform (Rewrite 2, 9 December
 * 2026): every call that the oracle does not sample runs it, unless
 * GP_NATIVE_TRANSFORM=0. A call it declines (a hand-over due, or inputs that
 * overlap what it writes) runs the lifted routine.
 *
 * GP_MODEL_ORACLE=4875b8[:every] selects the routine and the sampling interval
 * (default 97: one call in 97 is compared). Unset, it only dispatches.
 * The machine is held, and the lifted loops' yield hook is cleared for both
 * runs (imports are not reached: the routine calls none), so no other guest
 * thread runs in between. The runtime's own yield code is left untouched. Routines that call native draw hooks are not
 * eligible yet: run A would draw twice. */
#include "win32hle.h"
#include "recomp_types.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gp_model_oracle_enter(uint32_t entry, void (*body)(void));
int gp_native_transform_enabled(void);
int gp_native_transform_4875b8(void);
int gp_native_faces_enabled(void);
int gp_native_faces_489434(void);
void gp_surface_lamps_face(void);
void gp_native_transform_stats(uint64_t *handled, uint64_t *fallbacks, uint64_t *handovers);
void gp_native_engine_game_pass_observer(void (*callback)(void));

/* World-geometry survey (Rewrite 3 step 1, 9 December 2026). GP_WORLD_SURVEY=1
 * records, at each call of 4875B8, the shape record (eax), its format bits
 * ([shape+2] & 3) and its vertex-data pointer ([shape+0x22]), and a hash of
 * the 0x26-byte record. At exit it reports how many distinct shapes a game
 * pass transforms, how many it transforms in total, and how many shape records
 * or data pointers changed while in use: the inventory a GPU-resident world
 * (one buffer per shape, one matrix per object) would have to hold. It reads
 * only; the transform and the pictures are unchanged. */
enum { SURVEY_SLOTS = 1 << 16 };
typedef struct {
    uint32_t shape, data, hash, last_pass, passes, changes;
    uint64_t calls;
    uint8_t format;
} survey_shape;
static struct {
    int configured, enabled;
    survey_shape *slots;
    uint64_t passes, calls, pass_calls, pass_unique, max_calls, max_unique, sum_unique, distinct, overflow;
    uint64_t format_calls[4];
} sv;
static void survey_print(const char *when);
/* The game normally leaves through ExitProcess, which ends the process without
 * running atexit handlers, so the survey also reports every 1000 game passes. */
static void survey_pass(void) {
    if (!sv.pass_calls) return;
    sv.passes++;
    sv.sum_unique += sv.pass_unique;
    if (sv.pass_calls > sv.max_calls) sv.max_calls = sv.pass_calls;
    if (sv.pass_unique > sv.max_unique) sv.max_unique = sv.pass_unique;
    sv.pass_calls = sv.pass_unique = 0;
    if (sv.passes % 1000 == 0) survey_print("so far");
}
static void survey_report(void) { survey_pass(); survey_print("at exit"); }
static void survey_print(const char *when) {
    uint64_t changed = 0, repeated = 0;
    for (size_t i = 0; i < SURVEY_SLOTS; i++) {
        if (!sv.slots[i].shape) continue;
        changed += sv.slots[i].changes != 0;
        repeated += sv.slots[i].passes > 1;
    }
    const double passes = sv.passes ? (double)sv.passes : 1.0;
    fprintf(stderr, "[world-survey] %s: game passes=%llu shape transforms=%llu (%.1f a pass, max %llu); "
        "distinct shapes a pass %.1f (max %llu); distinct shapes in the run %llu, %llu seen in more than one pass, "
        "%llu whose record or data pointer changed; formats 0/1/2/3 = %llu/%llu/%llu/%llu calls; table overflow %llu\n",
        when, (unsigned long long)sv.passes, (unsigned long long)sv.calls, sv.calls / passes, (unsigned long long)sv.max_calls,
        sv.sum_unique / passes, (unsigned long long)sv.max_unique, (unsigned long long)sv.distinct,
        (unsigned long long)repeated, (unsigned long long)changed,
        (unsigned long long)sv.format_calls[0], (unsigned long long)sv.format_calls[1],
        (unsigned long long)sv.format_calls[2], (unsigned long long)sv.format_calls[3], (unsigned long long)sv.overflow);
}
/* Guest dump (developer diagnostic, 9 December 2026): GP_GUEST_DUMP_DIR=DIR
 * and GP_GUEST_DUMP_PASSES=N[,N...] write every tracked guest range at the end
 * of those game passes, counted from the first call of 4875B8, to
 * DIR/guest-N.bin: for each range its start and size (little-endian uint32)
 * and its bytes. Two runs dumped at the same passes show where their game
 * state first differs. Read only; nothing is dumped unless both are set. */
enum { DUMP_MAX = 64 };
static struct { const char *dir; uint32_t want[DUMP_MAX]; int wants; uint64_t passes; } gd;
static uint32_t dump_start[65536], dump_size[65536];
static void guest_dump_pass(void) {
    gd.passes++;
    for (int i = 0; i < gd.wants; i++) {
        if (gd.want[i] != gd.passes) continue;
        const size_t n = hle_vm_ranges(dump_start, dump_size, 65536);
        char path[4096];
        if (n > 65536 || snprintf(path, sizeof path, "%s/guest-%u.bin", gd.dir, gd.want[i]) >= (int)sizeof path) return;
        FILE *f = fopen(path, "wb");
        if (!f) { fprintf(stderr, "[guest-dump] cannot write %s\n", path); return; }
        uint64_t bytes = 0;
        for (size_t r = 0; r < n; r++) {
            fwrite(&dump_start[r], 4, 1, f), fwrite(&dump_size[r], 4, 1, f);
            fwrite(hle_ptr(dump_start[r]), 1, dump_size[r], f);
            bytes += dump_size[r];
        }
        fclose(f);
        /* The guest stack below esp is free; a comparison can leave it out
         * (esp is current: the frame end arrives through a publishing entry). */
        fprintf(stderr, "[guest-dump] game pass %u: %zu ranges, %llu bytes, esp=%08x\n", gd.want[i], n,
                (unsigned long long)bytes, g_esp);
    }
}
static void pass_observer(void) {
    if (sv.enabled) survey_pass();
    if (gd.wants) guest_dump_pass();
}
static void survey_configure(void) {
    sv.configured = 1;
    const char *dir = getenv("GP_GUEST_DUMP_DIR"), *list = getenv("GP_GUEST_DUMP_PASSES");
    if (dir && *dir && list) {
        gd.dir = dir;
        for (char *end = NULL; *list && gd.wants < DUMP_MAX; list = *end ? end + 1 : end) {
            unsigned long n = strtoul(list, &end, 10);
            if (end == list || (*end && *end != ',') || !n || n > 0xFFFFFFFFul) {
                fprintf(stderr, "[guest-dump] GP_GUEST_DUMP_PASSES accepts N[,N...] game passes; dump off\n");
                gd.wants = 0;
                break;
            }
            gd.want[gd.wants++] = (uint32_t)n;
        }
        if (gd.wants) fprintf(stderr, "[guest-dump] dumping guest memory at %d game passes to %s\n", gd.wants, gd.dir);
    }
    const char *v = getenv("GP_WORLD_SURVEY");
    if (v && !strcmp(v, "1")) {
        sv.slots = calloc(SURVEY_SLOTS, sizeof *sv.slots);
        if (!sv.slots) fprintf(stderr, "[world-survey] out of memory; survey off\n");
        else {
            sv.enabled = 1;
            atexit(survey_report);
            fprintf(stderr, "[world-survey] recording shape records transformed by 4875b8 (read only)\n");
        }
    }
    if (sv.enabled || gd.wants) gp_native_engine_game_pass_observer(pass_observer);
}
static void survey_shape_call(uint32_t shape) {
    uint8_t record[0x26];
    if (!shape || !hle_vm_read_owned(shape, record, sizeof record)) return;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < sizeof record; i++) hash = (hash ^ record[i]) * 16777619u;
    const uint32_t data = (uint32_t)record[0x22] | (uint32_t)record[0x23] << 8 |
        (uint32_t)record[0x24] << 16 | (uint32_t)record[0x25] << 24;
    const uint8_t format = record[2] & 3u;
    sv.calls++, sv.pass_calls++, sv.format_calls[format]++;
    uint32_t at = (shape * 2654435761u) >> 16;
    for (uint32_t probe = 0; probe < SURVEY_SLOTS; probe++, at = (at + 1) & (SURVEY_SLOTS - 1)) {
        survey_shape *e = &sv.slots[at];
        if (!e->shape) {
            *e = (survey_shape){ shape, data, hash, (uint32_t)sv.passes + 1, 1, 0, 1, format };
            sv.distinct++, sv.pass_unique++;
            return;
        }
        if (e->shape != shape) continue;
        e->calls++;
        if (e->data != data || e->hash != hash) e->changes++, e->data = data, e->hash = hash;
        if (e->last_pass != (uint32_t)sv.passes + 1) e->last_pass = (uint32_t)sv.passes + 1, e->passes++, sv.pass_unique++;
        return;
    }
    sv.overflow++;
}

typedef struct {
    uint32_t eax, ecx, edx, ebx, esp, esi, edi, ebp;
    uint32_t flag_k, flag_a, flag_b, flag_cf;
    recomp_fp_t st[8];
    int fp_top;
    uint16_t fpu_cw;
} oracle_regs;
static void regs_get(oracle_regs *r) {
    memset(r, 0, sizeof *r);
    r->eax = g_eax, r->ecx = g_ecx, r->edx = g_edx, r->ebx = g_ebx;
    r->esp = g_esp, r->esi = g_esi, r->edi = g_edi, r->ebp = g_ebp;
    r->flag_k = g_flag_k, r->flag_a = g_flag_a, r->flag_b = g_flag_b, r->flag_cf = g_flag_cf;
    memcpy(r->st, g_st, sizeof r->st);
    r->fp_top = g_fp_top, r->fpu_cw = g_fpu_cw;
}
static void regs_set(const oracle_regs *r) {
    g_eax = r->eax, g_ecx = r->ecx, g_edx = r->edx, g_ebx = r->ebx;
    g_esp = r->esp, g_esi = r->esi, g_edi = r->edi, g_ebp = r->ebp;
    g_flag_k = r->flag_k, g_flag_a = r->flag_a, g_flag_b = r->flag_b, g_flag_cf = r->flag_cf;
    memcpy(g_st, r->st, sizeof r->st);
    g_fp_top = r->fp_top, g_fpu_cw = r->fpu_cw;
}
/* The flag snapshot is lazily evaluated; two runs that leave the same
 * architectural flags may leave different operand snapshots only if the
 * routine ends in different instructions, which a replay cannot. Compare
 * every field, x87 stack slots by their bytes. */
static int regs_equal(const oracle_regs *a, const oracle_regs *b) {
    return a->eax == b->eax && a->ecx == b->ecx && a->edx == b->edx && a->ebx == b->ebx &&
        a->esp == b->esp && a->esi == b->esi && a->edi == b->edi && a->ebp == b->ebp &&
        a->flag_k == b->flag_k && a->flag_a == b->flag_a && a->flag_b == b->flag_b &&
        a->flag_cf == b->flag_cf && !memcmp(a->st, b->st, sizeof a->st) &&
        a->fp_top == b->fp_top && a->fpu_cw == b->fpu_cw;
}

enum { MAX_RANGES = 65536 };
typedef struct { uint32_t start, size; size_t offset; } oracle_range;
typedef struct { uint32_t address, length; size_t offset; } oracle_run;
static struct {
    int configured, enabled, busy;
    uint32_t entry, every;
    int (*candidate)(void);
    uint64_t calls, compared, mismatches, bytes_written, runs_written, declined, by_format[4];
    uint32_t range_start[MAX_RANGES], range_size[MAX_RANGES];
    oracle_range ranges[MAX_RANGES];
    size_t range_count;
    uint8_t *snapshot; size_t snapshot_capacity;
    oracle_run *runs; size_t run_count, run_capacity;
    uint8_t *after; size_t after_size, after_capacity;   /* run A's bytes, in run order */
} o;

static void report(void) {
    if (!o.enabled) return;
    uint64_t handled = 0, fallbacks = 0, handovers = 0;
    gp_native_transform_stats(&handled, &fallbacks, &handovers);
    fprintf(stderr, "[model-oracle] %06x: %llu calls, %llu compared, %llu mismatches, "
        "%.1f bytes and %.2f runs written per compared call (%s; %llu compared calls declined; "
        "compared by vertex format 0/1/2/3: %llu/%llu/%llu/%llu; native transform ran %llu calls, left %llu with a hand-over due to the lifted routine and declined %llu)\n", o.entry,
        (unsigned long long)o.calls, (unsigned long long)o.compared, (unsigned long long)o.mismatches,
        o.compared ? (double)o.bytes_written / o.compared : 0.0,
        o.compared ? (double)o.runs_written / o.compared : 0.0,
        o.candidate ? "native candidate" : "lifted self-replay", (unsigned long long)o.declined,
        (unsigned long long)o.by_format[0], (unsigned long long)o.by_format[1],
        (unsigned long long)o.by_format[2], (unsigned long long)o.by_format[3], (unsigned long long)handled,
        (unsigned long long)handovers, (unsigned long long)fallbacks);
}
static void configure(void) {
    o.configured = 1;
    const char *v = getenv("GP_MODEL_ORACLE");
    if (!v || !*v || !strcmp(v, "0")) return;
    char *end = NULL;
    unsigned long entry = strtoul(v, &end, 16), every = 97;
    if (end && *end == ':') every = strtoul(end + 1, &end, 10);
    if (entry < 0x400000ul || entry > 0x4fffffful || !every || (end && *end)) {
        fprintf(stderr, "[model-oracle] GP_MODEL_ORACLE accepts <routine hex>[:every], for example 4875b8:97; oracle off\n");
        return;
    }
    if (entry != 0x4875b8ul) {
        fprintf(stderr, "[model-oracle] routine %06lx is not eligible (only 4875b8, which calls no native hooks); oracle off\n", entry);
        return;
    }
    o.entry = (uint32_t)entry, o.every = (uint32_t)every, o.enabled = 1;
    o.candidate = gp_native_transform_enabled() ? gp_native_transform_4875b8 : NULL;
    fprintf(stderr, "[model-oracle] comparing one call in %u of %06x against %s\n", o.every, o.entry,
        o.candidate ? "the native transform" : "a lifted self-replay");
    atexit(report);
}

static int grow(void **buffer, size_t *capacity, size_t need, size_t unit) {
    if (need <= *capacity) return 1;
    size_t next = *capacity ? *capacity : 1024;
    while (next < need) next *= 2;
    void *p = realloc(*buffer, next * unit);
    if (!p) return 0;
    *buffer = p, *capacity = next;
    return 1;
}
/* Copy every tracked range. Ranges belong to this thread's machine: no guest
 * code runs until the comparison ends, so the list stays valid. */
static int snapshot(void) {
    size_t n = hle_vm_ranges(o.range_start, o.range_size, MAX_RANGES);
    if (n > MAX_RANGES) { fprintf(stderr, "[model-oracle] more than %d guest ranges; skipping\n", MAX_RANGES); return 0; }
    size_t total = 0;
    for (size_t i = 0; i < n; i++) {
        o.ranges[i] = (oracle_range){ o.range_start[i], o.range_size[i], total };
        total += o.range_size[i];
    }
    if (!grow((void **)&o.snapshot, &o.snapshot_capacity, total, 1)) return 0;
    for (size_t i = 0; i < n; i++) memcpy(o.snapshot + o.ranges[i].offset, hle_ptr(o.ranges[i].start), o.ranges[i].size);
    o.range_count = n;
    return 1;
}
/* Record the runs of bytes that differ from the snapshot. With keep set the
 * new bytes are stored (run A); otherwise they are compared with run A's. */
static int changed_runs(int keep, uint64_t *first_difference) {
    size_t count = 0, stored = 0;
    int same = 1;
    for (size_t r = 0; r < o.range_count; r++) {
        const uint8_t *now = hle_ptr(o.ranges[r].start), *was = o.snapshot + o.ranges[r].offset;
        const size_t size = o.ranges[r].size;
        size_t i = 0;
        while (i < size) {
            /* Skip equal 64-byte blocks quickly, then find the exact run. */
            if (i + 64 <= size && !memcmp(now + i, was + i, 64)) { i += 64; continue; }
            if (now[i] == was[i]) { i++; continue; }
            size_t j = i + 1;
            while (j < size && now[j] != was[j]) j++;
            const uint32_t address = o.ranges[r].start + (uint32_t)i, length = (uint32_t)(j - i);
            if (keep) {
                if (!grow((void **)&o.runs, &o.run_capacity, count + 1, sizeof *o.runs) ||
                    !grow((void **)&o.after, &o.after_capacity, stored + length, 1)) return -1;
                o.runs[count] = (oracle_run){ address, length, stored };
                memcpy(o.after + stored, now + i, length);
            } else if (same) {
                if (count >= o.run_count || o.runs[count].address != address || o.runs[count].length != length ||
                    memcmp(o.after + o.runs[count].offset, now + i, length)) {
                    same = 0;
                    *first_difference = address;
                }
            }
            count++, stored += length;
            i = j;
        }
    }
    if (keep) { o.run_count = count, o.after_size = stored; return 1; }
    if (same && count != o.run_count) { same = 0; *first_difference = count < o.run_count ? o.runs[count].address : 0; }
    return same;
}
static void restore_runs(void) {
    for (size_t k = 0; k < o.run_count; k++) {
        const oracle_run *run = &o.runs[k];
        for (size_t r = 0; r < o.range_count; r++) {
            const oracle_range *range = &o.ranges[r];
            if (run->address < range->start || run->address - range->start >= range->size) continue;
            memcpy(hle_ptr(run->address), o.snapshot + range->offset + (run->address - range->start), run->length);
            break;
        }
    }
}

int gp_model_oracle_enter(uint32_t entry, void (*body)(void)) {
    /* 489434 (native face processing, Rewrite 3 stage A2, 11 December 2026;
     * src/native_faces.c) is not compared by this oracle: it calls the drawing
     * callbacks. tests/native_faces_harness.c compares it on random input, and
     * GP_FACES_ORACLE=1 checks each face it hands to the bridge. */
    if (entry == 0x489434u) {
        /* The map light's corner colours for the face, for whichever routine
         * draws it (surface shading, src/render/surface_lamps.c). */
        if (!o.busy) gp_surface_lamps_face();
        return !o.busy && gp_native_faces_enabled() && gp_native_faces_489434();
    }
    if (!sv.configured) survey_configure();
    if (sv.enabled && entry == 0x4875b8u && !o.busy && hle_machine_held()) survey_shape_call(g_eax);
    if (!o.configured) configure();
    if (o.busy || entry != 0x4875b8u) return 0;          /* inside a comparison: the lifted body */
    if (!o.enabled || ++o.calls % o.every || !hle_machine_held())
        return gp_native_transform_enabled() && gp_native_transform_4875b8();
    o.busy = 1;
    void (*const yield)(void) = recomp_yield_hook;
    recomp_yield_hook = NULL;
    int handled = 0;
    oracle_regs before, after_a, after_b;
    regs_get(&before);
    if (!snapshot()) goto done;
    o.by_format[*(const uint16_t *)hle_ptr(g_eax + 2) & 3u]++;   /* the shape's vertex format */
    body();                                       /* run A: the lifted routine */
    regs_get(&after_a);
    if (changed_runs(1, NULL) < 0) { fprintf(stderr, "[model-oracle] out of memory; oracle off\n"); o.enabled = 0; handled = 1; goto done; }
    restore_runs();
    regs_set(&before);
    if (!o.candidate) body();                     /* run B: lifted replay */
    else if (!o.candidate()) { o.declined++; regs_set(&before); body(); }   /* declined: lifted */
    regs_get(&after_b);
    uint64_t first = 0;
    int same = changed_runs(0, &first) == 1 && regs_equal(&after_a, &after_b);
    o.compared++;
    o.bytes_written += o.after_size, o.runs_written += o.run_count;
    if (!same) {
        o.mismatches++;
        fprintf(stderr, "[model-oracle] MISMATCH %06x call %llu: first differing guest byte %08llx; "
            "registers %s (A eax=%08x esp=%08x, B eax=%08x esp=%08x)\n", o.entry, (unsigned long long)o.calls,
            (unsigned long long)first, regs_equal(&after_a, &after_b) ? "equal" : "differ",
            after_a.eax, after_a.esp, after_b.eax, after_b.esp);
        if (getenv("GP_MODEL_ORACLE_CONTINUE") == NULL) abort();
    }
    if (o.compared % 2000 == 0) report();
    handled = 1;
done:
    recomp_yield_hook = yield;
    o.busy = 0;
    return handled;
}
