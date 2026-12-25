/* Native face processing 489434 (Rewrite 2, stage 4 step 4, 9 December 2026;
 * docs/FRAMERATE-REWRITES.md#rewrite-2--native-face-processing). Taken into
 * the game by Rewrite 3 stage A2 on 11 December 2026
 * (docs/GPU-RESIDENT-GEOMETRY.md#stage-a2), with the textured faces handed to
 * the bridge's direct entry, which reads them straight from guest memory
 * instead of decoding them through the checked reader.
 *
 * 489434 prepares one face of a shape and hands it to a drawing callback. It
 * reads the face flags at [53E048] (merged with [53E04C] and masked with
 * [53E042]), the face record at [53DFB8], and for a lit face the lights
 * ([525718] of them, 15-byte records at [53DF34]) and the face normal; it
 * writes the shade and colour globals at 53E004..53E080, advances [53DFB8],
 * and calls one of the callbacks in the tables at 525674 and 5256A4 (flat,
 * gouraud and textured). A textured face also takes a reference on its
 * texture descriptor before the call and releases it after (47F888, which
 * moves the texture to the head of the cache list at [532D58]).
 *
 * This file is a transliteration of the original instructions for the paths
 * the city uses: lit faces (one shade from up to the light count), faded
 * faces and plain faces, each flat, gouraud with the vertex list copied, or
 * textured. Every guest load and store happens in the original order, at the
 * original address and width, so overlapping data behaves as it did. The
 * registers are C variables and are published exactly where the lifted code
 * publishes them: at the callback (RECOMP_ICALL), at the lifted helpers it
 * still calls (4D4988 and 47F8B8), at a thread hand-over and at the return.
 * The lazy flags are computed only for those points, as the lifted
 * instruction that last set them leaves them. The small helpers 4C2414 (dot
 * product), 482180 (light curve) and 47F888 with 4707BC and 471174 (texture
 * release) are inlined, including the return addresses and registers they
 * push below the stack pointer.
 *
 * Back-edges. The lifted code counts a back-edge before each loop jump and
 * before most calls; when the count reaches RECOMP_YIELD_EVERY with a
 * hand-over hook set, other guest threads run there. The loops come before
 * any call, so a call in which their back-edges could reach a hand-over runs
 * the lifted routine instead (about one call in 65,536 back-edges). The
 * back-edges at the calls themselves are emulated exactly, hand-over
 * included.
 *
 * Callbacks. The callback address is resolved as RECOMP_ICALL resolves it
 * (manual table, then the dispatch table, then imports; the dispatch result
 * is cached because that table never changes). When it is one of the four
 * textured callbacks that the native bridge takes over (499138, 499608,
 * 49B5E4, 49B5F4) and the bridge is active, the face goes straight to
 * gp_native_textured_direct_entry (gp_native_textured_variant_entry with
 * GP_DIRECT_FACES=0), doing exactly what the lifted callback's first lines do;
 * otherwise the callback is called.
 *
 * Declined (the lifted routine runs; nothing has been written):
 *   [53E050] & 3      the lighting path that ends in 48F2DC;
 *   per-vertex gouraud shading with [53E040] non-zero (lit or faded);
 *   more than 32 lights, or a vertex list of 256 words or more;
 *   a guest stack that meets the globals the routine reads;
 *   a hand-over that could fall due inside the loops.
 * GP_NATIVE_FACES=0, or Rewrite 3's switch GP_RESIDENT_WORLD=0, always runs
 * the lifted routine. GP_NATIVE_FACES_STATS=1 logs the paths taken. */
#include "win32hle.h"
#include "recomp_types.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gp_native_faces_enabled(void);
int gp_native_faces_489434(void);

void sub_0047F8B8(void);
void sub_004D4988(void);
void sub_00499138(void);
void sub_00499608(void);
void sub_0049B5E4(void);
void sub_0049B5F4(void);
int gp_native_textured_variant_entry(uint32_t entry, uint32_t address);
int gp_native_textured_direct_entry(uint32_t entry, uint32_t address);
void gp_native_engine_direct_face_counts(uint64_t *direct, uint64_t *declined, uint64_t *checked);
int gp_native_engine_active(void);
void gp_native_session_require_frame(uint32_t entry);

enum { DECLINE_LIGHTING_3, DECLINE_PER_VERTEX, DECLINE_LIGHTS, DECLINE_LIST, DECLINE_STACK, DECLINE_REASONS };
static const char *const decline_text[DECLINE_REASONS] = {
    "[53E050] & 3 selects the 48F2DC lighting path",
    "per-vertex gouraud shading ([53E040] non-zero)",
    "more than 32 lights",
    "a vertex list of 256 words or more",
    "the guest stack meets the globals the routine reads",
};
/* Paths, for GP_NATIVE_FACES_STATS: lit/faded/plain x flat/gouraud/textured/none. */
static const char *const shade_text[3] = { "lit", "faded", "plain" };
static const char *const kind_text[4] = { "flat", "gouraud", "textured", "none" };
static struct {
    int configured, enabled, stats, direct_on;
    uint64_t handled, declined, handovers, direct, called, tagged, by_reason[DECLINE_REASONS], by_path[3][4];
    uint64_t lights_hist[9];
} nf;

int gp_native_faces_enabled(void) {
    if (!nf.configured) {
        nf.configured = 1;
        const char *w = getenv("GP_RESIDENT_WORLD"), *v = getenv("GP_NATIVE_FACES"), *d = getenv("GP_DIRECT_FACES");
        nf.enabled = !(w && !strcmp(w, "0")) && !(v && !strcmp(v, "0"));
        nf.direct_on = !(d && !strcmp(d, "0"));
        const char *s = getenv("GP_NATIVE_FACES_STATS");
        nf.stats = s && *s && strcmp(s, "0");
        if (!nf.enabled)
            fprintf(stderr, "[native-faces] off: 489434 runs lifted (%s=0)\n", w && !strcmp(w, "0") ? "GP_RESIDENT_WORLD" : "GP_NATIVE_FACES");
        else if (!nf.direct_on)
            fprintf(stderr, "[native-faces] textured faces take the checked decoder (GP_DIRECT_FACES=0)\n");
    }
    return nf.enabled;
}
static void report_stats(void) {
    uint64_t total = nf.handled + nf.declined + nf.handovers;
    fprintf(stderr, "[native-faces] %llu calls: %llu native (%llu straight to the bridge, %llu through a callback; "
            "%llu tagged descriptors), %llu left with a hand-over due, %llu declined",
            (unsigned long long)total, (unsigned long long)nf.handled, (unsigned long long)nf.direct,
            (unsigned long long)nf.called, (unsigned long long)nf.tagged, (unsigned long long)nf.handovers,
            (unsigned long long)nf.declined);
    for (int i = 0; i < DECLINE_REASONS; i++)
        if (nf.by_reason[i]) fprintf(stderr, "; %s %llu", decline_text[i], (unsigned long long)nf.by_reason[i]);
    fprintf(stderr, "\n[native-faces] paths:");
    for (int s = 0; s < 3; s++)
        for (int k = 0; k < 4; k++)
            if (nf.by_path[s][k]) fprintf(stderr, " %s-%s %llu", shade_text[s], kind_text[k], (unsigned long long)nf.by_path[s][k]);
    fprintf(stderr, "; lit faces by light count 0..7,8+:");
    for (int i = 0; i < 9; i++) fprintf(stderr, " %llu", (unsigned long long)nf.lights_hist[i]);
    uint64_t direct, checked_decoder, oracle;
    gp_native_engine_direct_face_counts(&direct, &checked_decoder, &oracle);
    fprintf(stderr, "\n[native-faces] bridge: %llu read directly, %llu through the checked decoder, %llu compared by the oracle\n",
            (unsigned long long)direct, (unsigned long long)checked_decoder, (unsigned long long)oracle);
}
static int decline(int reason) {
    if (!nf.by_reason[reason]++)
        fprintf(stderr, "[native-faces] 489434 call left to the lifted routine: %s (reported once)\n", decline_text[reason]);
    nf.declined++;
    return 0;
}

/* Guest memory: one block at g_mem_base on a 64-bit host, flat on a 32-bit
 * host. Addresses are formed in 32 bits, as the lifted code forms them. */
#define AT(va) ((uint8_t *)(mem + (uint32_t)(va)))
static inline uint16_t ld16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint32_t ld32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline void st16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }
static inline void st32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
#define R8(va) (*AT(va))
#define R16(va) ld16(AT(va))
#define R32(va) ld32(AT(va))
#define W8(va, v) (*AT(va) = (uint8_t)(v))
#define W16(va, v) st16(AT(va), (uint16_t)(v))
#define W32(va, v) st32(AT(va), (uint32_t)(v))

#define L8(r) ((uint32_t)(r) & 0xFFu)
#define H8(r) (((uint32_t)(r) >> 8) & 0xFFu)
#define SLO8(r, v) ((r) = ((r) & ~0xFFu) | ((uint32_t)(v) & 0xFFu))
#define SHI8(r, v) ((r) = ((r) & ~0xFF00u) | (((uint32_t)(v) & 0xFFu) << 8))
#define SLO16(r, v) ((r) = ((r) & ~0xFFFFu) | ((uint32_t)(v) & 0xFFFFu))
#define SX16(v) ((uint32_t)(int32_t)(int16_t)(uint16_t)(v))
#define SAR(v, n) ((uint32_t)((int32_t)(uint32_t)(v) >> (n)))
#define NEG16(v) ((int16_t)(uint16_t)(v) < 0)
/* Rounding term the original adds before a Q14 shift: -2000h when the sign
 * word is negative, else +2000h. */
#define ROUND(w) (NEG16(w) ? 0xFFFFE000u : 0x2000u)

/* The register file. Kept in a local struct whose address is never taken,
 * so the compiler holds it in registers between publications. */
typedef struct { uint32_t eax, ecx, edx, ebx, esp, esi, edi, ebp; } cpu;
#define PUBLISH(c) (g_eax = (c).eax, g_ecx = (c).ecx, g_edx = (c).edx, g_ebx = (c).ebx, \
                    g_esp = (c).esp, g_esi = (c).esi, g_edi = (c).edi, g_ebp = (c).ebp)
#define RELOAD(c) ((c).eax = g_eax, (c).ecx = g_ecx, (c).edx = g_edx, (c).ebx = g_ebx, \
                   (c).esp = g_esp, (c).esi = g_esi, (c).edi = g_edi, (c).ebp = g_ebp)
typedef struct { uint32_t k, a, b, cf; } lazy;
static inline void flags_out(lazy f) { g_flag_k = f.k, g_flag_a = f.a, g_flag_b = f.b, g_flag_cf = f.cf; }
static inline lazy flags_in(void) { return (lazy){ g_flag_k, g_flag_a, g_flag_b, g_flag_cf }; }
/* test r8, imm / test byte ptr [m], imm */
static inline lazy test8(uint32_t x, uint32_t imm) { return (lazy){ FK_NARROW(FK_TEST, 24), (x & 0xFFu) << 24, (imm & 0xFFu) << 24, 0 }; }

/* RECOMP_BACKEDGE at a call, with the state the lifted code has there. */
static inline void backedge(cpu *c, lazy f) {
    if (++g_backedges >= RECOMP_YIELD_EVERY && recomp_yield_hook) {
        g_backedges = 0;
        flags_out(f), PUBLISH(*c);
        recomp_yield_hook();
        RELOAD(*c), flags_out(f);
    }
}

/* RECOMP_CALL of a lifted helper. */
static inline void call_lifted(uintptr_t mem, cpu *c, lazy f, void (*fn)(void)) {
    const uint32_t caller = g_cur_func;
    c->esp -= 4, W32(c->esp, RECOMP_RETADDR);
    flags_out(f), PUBLISH(*c);
    fn();
    RELOAD(*c);
    g_cur_func = caller;
}

/* The dispatch table never changes, so its answers are cached. The manual
 * table (movie kernels) can, and is asked every time, as RECOMP_ICALL does. */
static struct { uint32_t va; recomp_func_t fn; } dispatch_cache[16];
static recomp_func_t resolve(uint32_t va) {
    recomp_func_t fn = recomp_lookup_manual(va);
    if (fn) return fn;
    const unsigned slot = (va >> 2) & 15u;
    if (dispatch_cache[slot].fn && dispatch_cache[slot].va == va) return dispatch_cache[slot].fn;
    fn = recomp_lookup(va);
    if (fn) { dispatch_cache[slot].va = va, dispatch_cache[slot].fn = fn; return fn; }
    return recomp_lookup_import(va);
}
static inline uint32_t bridge_entry(recomp_func_t fn) {
    if (fn == sub_00499138) return 0x00499138u;
    if (fn == sub_00499608) return 0x00499608u;
    if (fn == sub_0049B5E4) return 0x0049B5E4u;
    if (fn == sub_0049B5F4) return 0x0049B5F4u;
    return 0;
}

/* RECOMP_BACKEDGE then RECOMP_ICALL of the callback at [table]. */
static void icall(uintptr_t mem, cpu *c, lazy f, uint32_t table) {
    backedge(c, f);
    const uint32_t va = R32(table);
    g_icall_trace[g_icall_trace_idx & (ICALL_TRACE_SIZE - 1)] = va;
    g_icall_from[g_icall_trace_idx & (ICALL_TRACE_SIZE - 1)] = g_cur_func;
    g_icall_trace_idx++;
    g_icall_count++;
    const recomp_func_t fn = resolve(va);
    if (!fn) {
        fprintf(stderr, "ICALL: unresolved VA 0x%08X from 0x%08X\n", va, g_cur_func);
        RECOMP_DISPATCH_MISS();
        c->eax = 0;
        return;
    }
    const uint32_t caller = g_cur_func;
    c->esp -= 4, W32(c->esp, RECOMP_RETADDR);
    flags_out(f), PUBLISH(*c);
    const uint32_t entry = bridge_entry(fn);
    if (entry && gp_native_engine_active()) {
        /* The lifted callback's first lines: RECOMP_ENTER, the frame check,
         * then the bridge, which returns 1 whenever the bridge is active;
         * then esp += 4 and every register handed back as it came. */
        g_cur_func = entry;
        gp_native_session_require_frame(entry);
        if (!(nf.direct_on ? gp_native_textured_direct_entry : gp_native_textured_variant_entry)(entry, c->eax)) {
            fprintf(stderr, "[native-faces] the native bridge declined a textured face while active\n");
            abort();
        }
        c->esp += 4;
        PUBLISH(*c);
        nf.direct++;
    } else {
        fn();
        RELOAD(*c);
        nf.called++;
    }
    g_cur_func = caller;
}

/* 4C2414: Q14 dot product of the int16 triples at eax and edx, stored as a
 * word at [ebx]; returns the 32-bit result in eax. Pushes ecx, esi, edi, ebp
 * after its return address. */
static inline uint32_t dot_4c2414(uintptr_t mem, const cpu *c) {
    const uint32_t sp = c->esp;
    W32(sp - 4, RECOMP_RETADDR), W32(sp - 8, c->ecx), W32(sp - 12, c->esi), W32(sp - 16, c->edi), W32(sp - 20, c->ebp);
    const uint32_t a = c->eax, b = c->edx;
    uint32_t s = SAR(R32(a), 16) * SAR(R32(b), 16);
    s += SX16(R16(a)) * SX16(R16(b));
    const uint32_t r = SAR(SAR(R32(b + 2), 16) * SAR(R32(a + 2), 16) + s, 14);
    W16(c->ebx, r);
    return r;
}
/* 482180: light curve of the int16 in ax. Pushes ebx, edx, ebp after its
 * return address. */
static inline uint32_t curve_482180(uintptr_t mem, const cpu *c) {
    const uint32_t sp = c->esp;
    W32(sp - 4, RECOMP_RETADDR), W32(sp - 8, c->ebx), W32(sp - 12, c->edx), W32(sp - 16, c->ebp);
    uint32_t eax = c->eax, ebx = eax;
    if ((int16_t)(uint16_t)eax > 0x4000) ebx = 0x4000;
    else {
        eax = SX16(eax);
        if ((int32_t)eax < (int32_t)0xFFFFC000u) ebx = 0xFFFFC000u;
    }
    eax = SX16(ebx);
    const uint32_t sign = (int32_t)eax < 0 ? 0xFFFFFFFFu : 0;
    eax = (eax ^ sign) - sign;
    if ((int16_t)(uint16_t)eax > 0x3C00) {
        eax -= 0x3C00;
        eax = SAR(SX16(eax) << 14, 14);
        SLO16(eax, R16(eax * 2 + 0x522912u));
    } else {
        eax = SAR(SX16(eax) << 12, 14);
        SLO16(eax, R16(eax * 2 + 0x520B12u));
    }
    if (NEG16(ebx)) eax = 0u - eax;
    eax = 0u - eax;
    SHI8(eax, H8(eax) + 0x40u);
    return eax;
}

/* After the callback: eax = [53DF88]; RECOMP_BACKEDGE; RECOMP_CALL 47F888,
 * inlined with 4707BC and 471174. Returns the flags 47F888 leaves. */
static lazy release_47f888(uintptr_t mem, cpu *c, lazy f) {
    c->eax = R32(0x53DF88u);
    backedge(c, f);
    const uint32_t caller = g_cur_func;
    c->esp -= 4, W32(c->esp, RECOMP_RETADDR);
    /* 47F888 */
    c->esp -= 4, W32(c->esp, c->edx);
    c->esp -= 4, W32(c->esp, c->ebp);
    c->ebp = c->esp;
    const uint32_t tag = R8(c->eax);
    lazy out = test8(tag, 3);
    if (!(tag & 3)) {
        c->edx = R32(c->eax);
        const uint32_t word = R16(c->edx - 6);
        W16(c->edx - 6, word - 1);
        g_cur_func = 0x0047F888u;
        backedge(c, (lazy){ FK_NARROW(FK_DEC, 16), word << 16, 1u << 16, 0 });
        /* 4707BC */
        c->esp -= 4, W32(c->esp, RECOMP_RETADDR);
        c->esp -= 4, W32(c->esp, c->edx);
        c->esp -= 4, W32(c->esp, c->ebp);
        c->ebp = c->esp;
        c->edx = R32(c->eax) - 0x28u;
        c->eax = c->edx;
        /* 471174 */
        {
            const uint32_t sp = c->esp;
            W32(sp - 4, RECOMP_RETADDR), W32(sp - 8, c->ecx), W32(sp - 12, c->edx), W32(sp - 16, c->ebp);
            const uint32_t node = c->eax;
            uint32_t ecx = R32(node + 8), edx = R32(node + 0xC);
            W32(ecx + 0xC, edx);
            W32(edx + 8, ecx);
            ecx = R32(0x532D58u);
            edx = R32(ecx + 0xC);
            W32(node + 8, ecx);
            W32(node + 0xC, edx);
            W32(ecx + 0xC, node);
            W32(edx + 8, node);
            c->ebp = R32(sp - 16), c->edx = R32(sp - 12), c->ecx = R32(sp - 8);
        }
        SLO8(c->eax, R8(0x51DE88u));
        const uint32_t byte = (R8(c->edx + 0x21) | L8(c->eax)) & 0xFFu;
        W8(c->edx + 0x21, byte);
        out = (lazy){ FK_NARROW(FK_TEST, 24), byte << 24, byte << 24, 0 };
        c->ebp = R32(c->esp), c->esp += 4;
        c->edx = R32(c->esp), c->esp += 4;
        c->esp += 4;
    }
    c->ebp = R32(c->esp), c->esp += 4;
    c->edx = R32(c->esp), c->esp += 4;
    c->esp += 4;
    g_cur_func = caller;
    return out;
}

/* mov esp, ebp; pop ebp, edi, esi, edx, ecx, ebx; ret */
static inline void epilogue(uintptr_t mem, cpu *c, lazy f) {
    c->esp = c->ebp;
    c->ebp = R32(c->esp), c->edi = R32(c->esp + 4), c->esi = R32(c->esp + 8);
    c->edx = R32(c->esp + 12), c->ecx = R32(c->esp + 16), c->ebx = R32(c->esp + 20);
    c->esp += 28;
    PUBLISH(*c);
    flags_out(f);
}

/* The textured block (48A5F7 lit, 48A9B7 faded, 48AAEA plain). `which`
 * selects the register assignment of each copy; `plain` the plain copy's
 * order and callback table. */
enum { TEX_LIT, TEX_FADED, TEX_PLAIN };
static void textured(uintptr_t mem, cpu *c, int which) {
    c->ecx = R32(0x52A327u);
    uint32_t flags49;
    if (which == TEX_FADED) {
        SHI8(c->edx, R8(0x53E049u));
        if (!(H8(c->edx) & 2)) c->ebx = 0, W32(0x52A327u, c->ebx);
        SLO8(c->ebx, R8(0x53E049u));
        flags49 = L8(c->ebx);
    } else {
        SHI8(c->eax, R8(0x53E049u));
        if (!(H8(c->eax) & 2)) c->edi = 0, W32(0x52A327u, c->edi);
        SLO8(c->edx, R8(0x53E049u));
        flags49 = L8(c->edx);
    }
    if (flags49 & 8) c->eax = R32(0x800674u);
    else if (flags49 & 0x10) {
        c->eax = R32(R32(0x53DFB8u));
        call_lifted(mem, c, test8(flags49, 0x10), sub_004D4988);
    } else c->eax = R32(R32(0x53DFB8u));
    W32(0x53DF88u, c->eax);
    uint32_t tag;
    if (which == TEX_PLAIN) {
        c->eax = R32(0x53DFB8u) + 4;
        W32(0x53DFB8u, c->eax);
        SLO8(c->eax, R8(c->eax));
        W8(0x53E080u, c->eax);
        c->eax = R32(0x53DF88u);
        tag = R8(c->eax);
    } else if (which == TEX_FADED) {
        c->esi = R32(0x53DFB8u);
        c->eax = R32(0x53DF88u);
        c->esi += 4;
        SLO8(c->edx, R8(c->eax));
        W32(0x53DFB8u, c->esi);
        tag = L8(c->edx);
    } else {
        c->edx = R32(0x53DFB8u);
        c->eax = R32(0x53DF88u);
        c->edx += 4;
        SLO8(c->ebx, R8(c->eax));
        W32(0x53DFB8u, c->edx);
        tag = L8(c->ebx);
    }
    if (tag & 3) {
        const lazy f = test8(tag, 3);
        backedge(c, f);
        call_lifted(mem, c, f, sub_0047F8B8);
        nf.tagged++;
    } else {
        c->edx = R32(c->eax);
        W16(c->edx - 6, R16(c->edx - 6) + 1);
        c->eax = R32(c->eax);
    }
    const uint32_t f49 = R8(0x53E049u);
    const uint32_t table = which == TEX_PLAIN ? (f49 & 1 ? 0x5256ACu : 0x52567Cu) : (f49 & 1 ? 0x5256B0u : 0x525680u);
    icall(mem, c, test8(f49, 1), table);
    const lazy f = release_47f888(mem, c, flags_in());
    W32(0x52A327u, c->ecx);
    epilogue(mem, c, f);
}

/* A flat or gouraud callback, then the epilogue with the flags the callback
 * left. */
static inline void call_and_return(uintptr_t mem, cpu *c, lazy f, uint32_t table) {
    icall(mem, c, f, table);
    epilogue(mem, c, flags_in());
}

/* Vertex list copy (489FF2, 48A87B, 48ABD6): `count` is the 16-bit counter
 * register; returns it after the loop. */
static inline uint32_t copy_list(uintptr_t mem, cpu *c, uint32_t counter, int plain, uint32_t *edges) {
    for (;;) {
        counter--;
        if ((uint16_t)counter == 0xFFFFu) break;
        uint32_t src = R32(0x53DFB8u), dst = R32(0x53DFBCu);
        src += 2, dst += 2;
        SLO16(c->ebx, R16(src - 2));
        W32(0x53DFB8u, src), W32(0x53DFBCu, dst);
        W16(dst - 2, c->ebx);
        if (plain) c->edx = src, c->ecx = dst; else c->eax = src, c->edx = dst;
        ++*edges;
    }
    return counter;
}

int gp_native_faces_489434(void) {
    const uintptr_t mem = (uintptr_t)ADDR(0);
    cpu c = { g_eax, g_ecx, g_edx, g_ebx, g_esp, g_esi, g_edi, g_ebp };
    const uint32_t esp0 = c.esp;

    /* --- Decide from what the routine will read, before writing anything. */
    if (R8(0x53E050u) & 3) return decline(DECLINE_LIGHTING_3);
    const uint32_t word48 = (R16(0x53E048u) | R16(0x53E04Cu)) & R16(0x53E042u);
    uint32_t lo = word48 & 0xFFu;
    const uint32_t hi = word48 >> 8;
    if ((hi & 0x20) && (lo & 2)) lo = (lo ^ 2) | 1;
    if ((hi & 0x40) && (lo & 4)) lo = (lo ^ 4) | 1;
    const int lit = (lo & 0x80) != 0, faded = !lit && (R8(0x53E050u) & 4);
    const int shade = lit ? 0 : faded ? 1 : 2;
    uint32_t bound = 0;
    int32_t lights = 0;
    if ((lit || faded) && (lo & 4)) {
        if (R16(0x53E040u)) return decline(DECLINE_PER_VERTEX);
        bound += R16(0x53E04Au);
        if (R16(0x53E04Au) >= 0x100) return decline(DECLINE_LIST);
    }
    if (!lit && !faded && !(lo & 3) && (lo & 4)) {
        bound += R16(0x53E04Au);
        if (R16(0x53E04Au) >= 0x100) return decline(DECLINE_LIST);
    }
    if (lit) {
        lights = (int32_t)R32(0x525718u);
        if (lights > 32) return decline(DECLINE_LIGHTS);
        if (lights < 0) lights = 0;
        bound += 3u * (uint32_t)lights;
    }
    /* The stack the routine writes (its frame, the helpers' pushes, and the
     * light terms) must not meet the globals and pointers it reads; then the
     * light count and the list length cannot change under it. */
    {
        const uint64_t lo_sp = (uint64_t)esp0 - 0x48u, hi_sp = (uint64_t)esp0 + 0x48u;
        if (lo_sp < 0x543000u + 0x10u && hi_sp > 0x51D000u) return decline(DECLINE_STACK);
        if (lo_sp < 0x800678u && hi_sp > 0x800674u) return decline(DECLINE_STACK);
    }
    if (bound && recomp_yield_hook && (uint64_t)g_backedges + bound >= RECOMP_YIELD_EVERY) {
        nf.handovers++;
        return 0;
    }
    uint32_t edges = 0;

    /* --- Prologue: push ebx, ecx, edx, esi, edi, ebp; mov ebp, esp; sub esp, 18h. */
    W32(esp0 - 4, c.ebx), W32(esp0 - 8, c.ecx), W32(esp0 - 12, c.edx);
    W32(esp0 - 16, c.esi), W32(esp0 - 20, c.edi), W32(esp0 - 24, c.ebp);
    c.ebp = esp0 - 24;
    c.esp = c.ebp - 0x18;

    /* 48943F..489471 */
    SLO16(c.eax, R16(0x53E04Cu));
    SLO16(c.edx, R16(0x53E048u));
    c.ecx = 0;
    c.edx |= c.eax;
    SLO16(c.eax, R16(0x53E042u));
    c.ebx = c.edx;
    W16(0x53E048u, c.edx);
    c.ebx &= c.eax;
    SHI8(c.eax, R8(0x53E050u));
    W16(0x53E048u, c.ebx);
    /* 489AF2 */
    SHI8(c.edx, R8(0x53E049u));
    if (H8(c.edx) & 0x60) {
        if (H8(c.edx) & 0x20) {
            SHI8(c.ebx, R8(0x53E048u));
            if (H8(c.ebx) & 2) {
                SLO8(c.ecx, H8(c.ebx) ^ 2);
                c.edi = R32(0x53DFB8u);
                W8(0x53E048u, c.ecx);
                SHI8(c.ecx, L8(c.ecx));
                c.edi += 4;
                SHI8(c.ecx, H8(c.ecx) | 1);
                W32(0x53DFB8u, c.edi);
                W8(0x53E048u, H8(c.ecx));
            }
        }
        if (R8(0x53E049u) & 0x40) {
            SHI8(c.eax, R8(0x53E048u));
            if (H8(c.eax) & 4) {
                SLO8(c.edx, H8(c.eax) ^ 4);
                W8(0x53E048u, c.edx);
                SHI8(c.edx, L8(c.edx));
                SHI8(c.edx, H8(c.edx) | 1);
                W8(0x53E048u, H8(c.edx));
            }
        }
    }
    SLO8(c.ebx, R8(0x53E048u));                            /* 489B5C */

    if (shade == 0) {
        /* 489B6B: lit */
        c.eax = R32(0x53DFB8u);
        SLO8(c.eax, R8(c.eax + (L8(c.ebx) & 2 ? 4u : 0u)));
        W8(0x53E080u, c.eax);
        if (R8(0x53E048u) & 4) {
            /* 489B93, [53E040] = 0: copy the vertex list. */
            c.ecx = 0x53DD30u;
            c.edx = 0;
            SLO16(c.edi, R16(0x53E04Au));
            SLO8(c.edx, R8(0x53E080u));
            SLO16(c.ebx, R16(0x53E040u));
            c.eax = c.edx * 8;
            W32(0x53DFBCu, c.ecx);
            c.eax += c.edx;
            c.edx = R32(0x53DFB8u);
            c.eax += c.eax;
            c.edx += 2;
            c.eax++;
            W32(0x53DFB8u, c.edx);
            W32(0x53DFC4u, c.eax);
            c.edi = copy_list(mem, &c, c.edi, 0, &edges);
            c.eax = R32(0x53DFBCu) + 2;
            SLO16(c.edx, R16(0x53DD30u));
            W16(c.eax - 2, c.edx);
            W32(0x53DFBCu, c.eax);
        }
        /* 48A037: one term a light. */
        c.ecx = 0, c.esi = 0;
        int32_t count = (int32_t)R32(0x525718u);
        nf.lights_hist[count < 0 ? 0 : count > 8 ? 8 : count]++;
        while ((int32_t)c.esi < (int32_t)R32(0x525718u)) {
            c.eax = c.esi * 5;
            c.edi = c.eax * 4 - c.eax;
            c.eax = R32(0x53DFE4u);
            c.ebx = R32(0x53DFDCu);
            W32(c.ebp - 0xC, c.eax);
            c.eax = c.ebx * 4 + c.ebx;
            c.eax += c.eax;
            W32(c.ebp - 8, c.eax);
            c.eax = R32(c.ebp - 0xC);
            c.edx = R32(0x53DF34u);
            c.ebx = R32(c.ebp - 8);
            c.eax = R32(c.eax + 0x2E);
            c.edx += c.edi;
            c.eax += c.ebx;
            c.ebx = c.ebp - 4;
            c.eax = dot_4c2414(mem, &c);
            c.eax = R32(0x53DF34u) + c.edi;
            c.edi = R32(c.eax + 0xB);
            const uint32_t type = c.edi;
            if (type == 1 || type == 2 || type == 4) {
                if (type == 1 && NEG16(R16(c.ebp - 4))) {
                    c.edi = 0;
                    W32(c.ebp - 4, c.edi);
                    goto term;
                }
                c.eax = SX16(R16(c.ebp - 4));
                c.edx = (int32_t)c.eax < 0 ? 0xFFFFFFFFu : 0;
                c.eax = (c.eax ^ c.edx) - c.edx;
                if ((int32_t)c.eax > 0x4000) c.eax = (int16_t)R16(c.ebp - 4) > 0 ? 0x4000u : 0xFFFFC000u;
                else c.eax = SX16(R16(c.ebp - 4));
                W32(c.ebp - 4, c.eax);
                if (type != 1) {
                    c.eax = SX16(R16(c.ebp - 4));
                    edges++;                                /* back-edge before the call */
                    c.eax = curve_482180(mem, &c);
                    SLO16(c.eax, (uint16_t)((int16_t)(uint16_t)c.eax >> 1));
                    if (type == 2) {
                        c.eax = SX16(c.eax);
                        c.edx = SAR(c.eax, 1);
                        c.eax += c.edx;
                    }
                    c.eax &= 0xFFFFu;
                    c.eax += 8;
                    c.eax = SAR(c.eax, 4);
                    SLO16(c.eax, R16(c.eax * 2 + 0x51EB10u));
                    W32(c.ebp - 4, c.eax);
                }
                c.eax = c.esi * 15;
                c.edx = c.esi * 5;
                c.eax += R32(0x53DF34u);
                c.edx = R32(c.ebp - 4);
                SLO16(c.ebx, R16(c.eax + 6));
                c.eax = c.edx ^ c.ebx;
                c.ebx = ROUND(c.eax);
                c.eax = c.esi * 15;
                c.edx = type == 1 ? c.esi * 5 : c.esi * 15;
                {
                    const uint32_t light = R32(0x53DF34u);
                    if (type == 1) {
                        c.edx = SAR(R32(light + c.eax + 4), 16);
                        c.eax = SX16(R16(c.ebp - 4)) * c.edx;
                    } else {
                        c.edx = c.esi * 15;
                        c.eax = SAR(R32(c.edx + light + 4), 16);
                        c.edx = SX16(R16(c.ebp - 4));
                        c.eax *= c.edx;
                    }
                }
                c.eax += c.ebx;
                c.eax = SAR(c.eax, 14);
                W32(c.ebp - 4, c.eax);
                if (type != 1 && NEG16(R16(c.ebp - 4))) {
                    c.eax = 0;
                    W32(c.ebp - 4, c.eax);
                }
            }
        term:
            c.eax = R32(c.ebp - 4);
            W16(c.ebp + c.esi * 2 - 0x18, c.eax);
            c.eax = SX16(R16(c.ebp - 4));
            c.esi++;
            c.ecx += c.eax;
            edges++;
        }
        /* 48A30F */
        if ((int32_t)c.ecx > 0x4000) c.ecx = 0x4000;
        if (R8(0x53E050u) & 4) {
            c.eax = SAR(R32(0x53E06Eu), 16) * c.ecx;
            c.eax = SAR(c.eax, 14);
            c.ecx = SX16(c.eax);
        }
        c.esi = 0, c.eax = 0;
        W32(0x53E01Cu, c.esi), W32(0x53E00Cu, c.esi), W32(0x53E004u, c.esi);
        while ((int32_t)c.eax < (int32_t)R32(0x525718u)) {    /* 48A34C: colour a light */
            const uint32_t term = c.ebp + c.eax * 2 - 0x18, word = term - 2;
            if (R8(0x53E050u) & 4) {
                c.ebx = SAR(R32(word), 16);
                c.esi = SAR(R32(0x53E06Eu), 16);
                c.ebx *= c.esi;
                c.ebx = SAR(c.ebx, 14);
                W16(term, c.ebx);
            }
            c.esi = c.eax * 15;
            c.edx = R32(0x53DF34u);
            SHI8(c.ebx, 0);
            SLO8(c.ebx, R8(c.edx + c.esi + 8));
            SLO16(c.ebx, c.ebx ^ R16(term));
            c.ebx = ROUND(c.ebx);
            c.edx = R32(0x53DF34u) + c.esi;
            c.esi = R8(c.edx + 8);
            c.edi = SAR(R32(word), 16);
            W32(c.ebp - 8, c.edi);
            c.edi = c.esi * R32(c.ebp - 8);
            c.ebx += c.edi;
            c.esi = R32(0x53E01Cu);
            c.ebx = SAR(c.ebx, 14);
            SLO8(c.edx, R8(c.edx + 9));
            c.esi += c.ebx;
            W32(0x53E01Cu, c.esi);
            SHI8(c.edx, 0);
            SLO16(c.edx, c.edx ^ R16(term));
            c.ebx = ROUND(c.edx);
            c.edx = c.eax * 15;
            c.esi = R32(0x53DF34u) + c.edx;
            c.edx = R8(c.esi + 9);
            c.edi = SAR(R32(word), 16);
            W32(c.ebp - 8, c.edi);
            c.edi = c.edx * R32(c.ebp - 8);
            c.ebx += c.edi;
            c.edx = R32(0x53E00Cu);
            c.ebx = SAR(c.ebx, 14);
            c.edx += c.ebx;
            SHI8(c.ebx, 0);
            SLO8(c.ebx, R8(c.esi + 0xA));
            SLO16(c.esi, R16(term));
            c.ebx ^= c.esi;
            W32(0x53E00Cu, c.edx);
            c.ebx = ROUND(c.ebx);
            c.esi = c.eax * 15;
            c.edx = R32(0x53DF34u);
            c.esi = R8(c.edx + c.esi + 0xA);
            c.edx = SAR(R32(word), 16);
            c.edx *= c.esi;
            c.edx += c.ebx;
            c.ebx = R32(0x53E004u);
            c.edx = SAR(c.edx, 14);
            c.ebx += c.edx;
            c.eax++;
            W32(0x53E004u, c.ebx);
            edges++;
        }
        /* 48A4A5 */
        if ((int32_t)R32(0x53E01Cu) > 0xFF) W32(0x53E01Cu, 0xFFu);
        if ((int32_t)R32(0x53E00Cu) > 0xFF) W32(0x53E00Cu, 0xFFu);
        if ((int32_t)R32(0x53E004u) > 0xFF) W32(0x53E004u, 0xFFu);
        if ((int32_t)R32(0x53E01Cu) < 0) c.eax = 0, W32(0x53E01Cu, c.eax);
        if ((int32_t)R32(0x53E00Cu) < 0) c.ebx = 0, W32(0x53E00Cu, c.ebx);
        if ((int32_t)R32(0x53E004u) < 0) c.edi = 0, W32(0x53E004u, c.edi);
        /* 48A519 */
        c.eax = c.ecx;
        SLO8(c.eax, L8(c.eax) ^ 0xFFu);
        c.ebx = ROUND(c.eax);
        c.edx = SX16(c.ecx);
        c.eax = c.edx * 17;
        c.edx = c.eax;
        c.eax = c.eax * 16 - c.edx;
        c.ebx += c.eax;
        c.ebx = SAR(c.ebx, 14);
        W32(0x53E008u, c.ebx);
        if ((int32_t)c.ebx > 0xFF) W32(0x53E008u, 0xFFu);
        c.eax = SAR(R32(0x53E008u), 4);
        c.ecx = R32(0x53E008u);
        W16(0x53E072u, c.eax);
        if ((int32_t)c.ecx < 0) {
            c.edi = 0, c.ebx = 0;
            W16(0x53E072u, c.edi);
            W32(0x53E008u, c.ebx);
        }
        /* 48A585 */
        c.edx = 0;
        SLO8(c.edx, R8(0x53E080u));
        c.eax = c.edx * 18 + 1;
        W32(0x53DFC4u, c.eax);
        c.eax = R32(0x53E070u);
        c.esi = R32(0x53DFC4u);
        c.eax = SAR(c.eax, 16);
        c.ecx = R32(0x541D10u);
        c.eax += c.esi;
        SLO8(c.eax, R8(c.ecx + c.eax));
        SLO8(c.ebx, R8(0x53E048u));                        /* 48A5B7 */
        W8(0x53E080u, c.eax);
        g_backedges += edges, edges = 0;                   /* the loops are done */
        if (L8(c.ebx) & 1) {
            const uint32_t f49 = R8(0x53E049u);
            call_and_return(mem, &c, test8(f49, 1), f49 & 1 ? 0x5256A4u : 0x525674u);
            nf.by_path[0][0]++;
        } else if (L8(c.ebx) & 2) {
            textured(mem, &c, TEX_LIT);
            nf.by_path[0][2]++;
        } else if (L8(c.ebx) & 4) {
            c.edx = 0;
            SLO8(c.edx, c.eax);
            c.eax = c.edx * 18 + 1;
            SLO8(c.edx, R8(0x53E049u));
            W32(0x53DFC4u, c.eax);
            c.eax += c.ecx;
            call_and_return(mem, &c, test8(c.edx, 1), L8(c.edx) & 1 ? 0x5256A8u : 0x525678u);
            nf.by_path[0][1]++;
        } else {
            epilogue(mem, &c, test8(c.ebx, 4));
            nf.by_path[0][3]++;
        }
    } else if (shade == 1) {
        /* 48A6F1: faded */
        c.eax = R32(0x53DFB8u);
        SLO8(c.eax, R8(c.eax + (L8(c.ebx) & 2 ? 4u : 0u)));
        W8(0x53E080u, c.eax);
        if (R8(0x53E048u) & 4) {
            /* 48A719, [53E040] = 0: copy the vertex list. */
            c.ebx = 0x53DD30u;
            c.edx = 0;
            c.ecx = R32(0x53DFB8u);
            SLO8(c.edx, R8(0x53E080u));
            SLO16(c.esi, R16(0x53E04Au));
            c.eax = c.edx * 8;
            c.ecx += 2;
            c.eax += c.edx;
            W32(0x53DFBCu, c.ebx);
            c.eax += c.eax;
            W32(0x53DFB8u, c.ecx);
            c.eax++;
            SLO16(c.ecx, R16(0x53E040u));
            W32(0x53DFC4u, c.eax);
            c.esi = copy_list(mem, &c, c.esi, 0, &edges);
            c.eax = R32(0x53DFBCu) + 2;
            SLO16(c.edx, R16(0x53DD30u));
            W16(c.eax - 2, c.edx);
            W32(0x53DFBCu, c.eax);
        }
        /* 48A8C0 */
        c.ecx = SAR(R32(0x53E06Eu), 16);
        c.eax = c.ecx;
        SLO8(c.eax, L8(c.eax) ^ 0xFFu);
        c.ebx = ROUND(c.eax);
        c.edx = SX16(c.ecx);
        c.eax = c.edx * 17;
        c.edx = c.eax;
        c.eax = c.eax * 16 - c.edx;
        c.ebx += c.eax;
        c.ebx = SAR(c.ebx, 14);
        W32(0x53E008u, c.ebx);
        if ((int32_t)c.ebx > 0xFF) W32(0x53E008u, 0xFFu);
        c.eax = SAR(R32(0x53E008u), 4);
        c.edi = R32(0x53E008u);
        W16(0x53E072u, c.eax);
        if ((int32_t)c.edi < 0) {
            c.esi = 0, c.eax = 0;
            W16(0x53E072u, c.esi);
            W32(0x53E008u, c.eax);
        }
        c.edx = 0;
        c.eax = R32(0x53E008u);
        SLO8(c.edx, R8(0x53E080u));
        W32(0x53E01Cu, c.eax), W32(0x53E00Cu, c.eax), W32(0x53E004u, c.eax);
        c.eax = c.edx * 18 + 1;
        W32(0x53DFC4u, c.eax);
        c.eax = R32(0x53E070u);
        c.edx = R32(0x53DFC4u);
        c.eax = SAR(c.eax, 16);
        c.ecx = R32(0x541D10u);
        c.eax += c.edx;
        SLO8(c.eax, R8(c.ecx + c.eax));
        W8(0x53E080u, c.eax);
        SLO8(c.eax, R8(0x53E048u));
        g_backedges += edges, edges = 0;
        if (L8(c.eax) & 1) {
            const uint32_t f49 = R8(0x53E049u);
            call_and_return(mem, &c, test8(f49, 1), f49 & 1 ? 0x5256A4u : 0x525674u);
            nf.by_path[1][0]++;
        } else if (L8(c.eax) & 2) {
            textured(mem, &c, TEX_FADED);
            nf.by_path[1][2]++;
        } else if (L8(c.eax) & 4) {
            c.edx = 0;
            SLO8(c.edx, R8(0x53E080u));
            c.eax = c.edx * 18 + 1;
            SHI8(c.ebx, R8(0x53E049u));
            W32(0x53DFC4u, c.eax);
            c.eax += c.ecx;
            call_and_return(mem, &c, test8(H8(c.ebx), 1), H8(c.ebx) & 1 ? 0x5256A8u : 0x525678u);
            nf.by_path[1][1]++;
        } else {
            epilogue(mem, &c, test8(c.eax, 4));
            nf.by_path[1][3]++;
        }
    } else {
        /* 48AAA7: plain */
        if (L8(c.ebx) & 1) {
            c.eax = R32(0x53DFB8u);
            SLO8(c.eax, R8(c.eax));
            SHI8(c.ecx, R8(0x53E049u));
            W8(0x53E080u, c.eax);
            call_and_return(mem, &c, test8(H8(c.ecx), 1), H8(c.ecx) & 1 ? 0x5256A4u : 0x525674u);
            nf.by_path[2][0]++;
        } else if (L8(c.ebx) & 2) {
            textured(mem, &c, TEX_PLAIN);
            nf.by_path[2][2]++;
        } else if (L8(c.ebx) & 4) {
            c.edx = R32(0x53DFB8u);
            c.ecx = 0;
            SLO8(c.eax, R8(c.edx));
            SLO8(c.ecx, c.eax);
            W8(0x53E080u, c.eax);
            c.eax = c.ecx * 8;
            c.edx += 2;
            c.eax += c.ecx;
            W32(0x53DFB8u, c.edx);
            c.eax += c.eax;
            c.edx = 0x53DD30u;
            c.eax++;
            W32(0x53DFBCu, c.edx);
            W32(0x53DFC4u, c.eax);
            SLO16(c.eax, R16(0x53E04Au));
            c.eax = copy_list(mem, &c, c.eax, 1, &edges);
            c.eax = R32(0x53DFBCu) + 2;
            SLO16(c.edx, R16(0x53DD30u));
            SHI8(c.ecx, R8(0x53E049u));
            W16(c.eax - 2, c.edx);
            W32(0x53DFBCu, c.eax);
            const uint32_t base = R32(0x541D10u), index = R32(0x53DFC4u);
            c.eax = base + index;
            g_backedges += edges, edges = 0;
            call_and_return(mem, &c, (lazy){ FK_ADD, base, index, (uint32_t)(base + index < base) },
                            H8(c.ecx) & 1 ? 0x5256A8u : 0x525678u);
            nf.by_path[2][1]++;
        } else {
            epilogue(mem, &c, test8(c.ebx, 4));
            nf.by_path[2][3]++;
        }
    }
    g_backedges += edges;
    nf.handled++;
    if (nf.stats && !((nf.handled + nf.declined + nf.handovers) % 200000u)) report_stats();
    return 1;
}
