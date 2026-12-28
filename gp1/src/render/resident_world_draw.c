/* GPU-resident world geometry (Rewrite 3), stage A1, 11 December 2026.
 * docs/GPU-RESIDENT-GEOMETRY.md#stage-a1-progress-11-december-2026 and
 * #stage-a1-resident-path-11-december-2026.
 *
 * For one city cell drawn by the ordinary face loop (489158 called from
 * 476A0C at 476DD6), this file computes, before the loop runs and without
 * writing guest memory, everything the loop will send to the renderer and
 * the guest state it will leave:
 *
 *   - the shape cache: each face's corner count, vertex indices, u and v,
 *     descriptor pointer, colour byte and flags, in entry order, keyed by the
 *     shape record's address and checked by a hash of the face data;
 *   - the projection of the vertex records still flagged at +1Eh, exactly as
 *     489158 does it (489296-48937B), on a private copy of the records;
 *   - each face's fade word 53E070 and the haze keep (4893A9-489412, with the
 *     native hooks the lifted code calls there);
 *   - each face's lighting tint, as 489434's lit path computes it (48A037-
 *     48A4A5: the Q14 dot product 4C2414, the light curve 482180 and the
 *     table at 51EB10);
 *   - each corner's position, depth, reciprocal, u, v and colour, through the
 *     decoder's own conversion (gp_engine_textured_corner, the same
 *     checked_vertex the bridge runs);
 *   - each face's texture record, slot binding, owner handle, opacity and
 *     fog visibility, as the bridge reads them;
 *   - the end state: the projected vertex records, the face loop's
 *     scratch words 53DF00-53E080, and the 140 bytes of stack below the
 *     call as the loop and its callees leave them (added later on 11
 *     December 2026).
 *
 * Draw oracle. GP_RESIDENT_ORACLE=1 computes this for every city cell it can
 * take, lets the lifted loop run, and compares: each face the bridge decodes
 * (entry, texture object, vertex and index counts, every vertex as bytes,
 * texture identity, opacity, fullbright, fog visibility), that no other face
 * reaches the bridge, the face count, and the end state, including the stack
 * words below the call and that nothing below them changed. It prints the first
 * differences in full and running counts. The oracle draws and writes
 * nothing: it only reads. Off unless set.
 *
 * An object the computation cannot take is counted by reason and left to the
 * lifted loop; see decline_text.
 *
 * The oracle also checks the back-edge count (RECOMP_BACKEDGE) the loop takes,
 * which the computation predicts from the entries, corners, lights and light
 * curves (added later on 11 December 2026).
 *
 * Resident path. On by default (GP_RESIDENT_WORLD=0 turns it off) it skips the lifted loop
 * for every city cell the computation takes, and does what the loop does:
 * each face goes, in the loop's order, to the bridge's own submission
 * (gp_native_engine_textured_submit in engine_bridge.c: texture identity,
 * material events, fog and draw) with the predicted corners and fade word,
 * around the texture reference, 52A327 and cache-list steps of 48A5F7-48A68C;
 * then the projected vertex records and the scratch words are written as the
 * loop leaves them, and the predicted back-edges are added to the yield count,
 * handing the machine over when one falls due. An object it cannot take runs
 * the lifted loop unchanged. The oracle and this path are exclusive: with both
 * set the oracle runs and the loop still draws.
 *
 * Resident runs (12 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#resident-runs,
 * on unless GP_RESIDENT_RUNS=0): where no guest code can run inside a cell,
 * its consecutive faces with the same texture state are submitted together
 * after their guest steps (face_run, run_flush). */
#include "win32hle.h"
#include "recomp_types.h"
#include "engine_geometry.h"
#include "engine_textured_material.h"
#include "engine_textured_variants.h"
#include "native_haze.h"
#include "native_render.h"
#include "surface_lamps.h"
#include <stddef.h>
#include "oem_resources.h"
#include "../world_options.h"
#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int gp_native_engine_world_view(gp_engine_view *out);
int gp_native_engine_textured_submit(uint32_t entry, uint32_t address, const gp_engine_textured_variant *decoded,
                                     uint16_t fade_word,
                                     void (*direct)(uint32_t record, uint32_t address, gp_engine_material_words *out));
void gp_native_engine_material_memo_counts(uint64_t *hits, uint64_t *misses);
int gp_native_engine_identity_ready(const gp_engine_textured_variant *decoded);
int gp_native_engine_textured_run(uint32_t entry, uint32_t address, const gp_engine_textured_variant *shared,
                                  const gp_engine_run_face *faces, size_t count,
                                  void (*direct)(uint32_t record, uint32_t address, gp_engine_material_words *out));
int gp_native_material_effect_trace(void);

void gp_native_engine_decoded_observer(void (*observer)(uint32_t, uint32_t, const gp_engine_textured_variant *),
                                       void (*submitted)(void));
const char *gp_bench_section(void);

int gp_resident_oracle_configure(void);
void gp_resident_oracle_begin(uint32_t object, int piece);
void gp_resident_oracle_end(void);
void gp_resident_oracle_note(uint32_t entry);
void gp_resident_oracle_pass_end(void);

static inline const uint8_t *at(uint32_t va) { return (const uint8_t *)ADDR(0) + va; }
static inline uint8_t r8(uint32_t va) { return *at(va); }
static inline uint16_t r16(uint32_t va) { uint16_t v; memcpy(&v, at(va), 2); return v; }
static inline uint32_t r32(uint32_t va) { uint32_t v; memcpy(&v, at(va), 4); return v; }
static inline uint16_t b16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint32_t b32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline void w16(uint8_t *p, uint32_t v) { uint16_t x = (uint16_t)v; memcpy(p, &x, 2); }
static inline void w32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static inline uint8_t *guest(uint32_t va) { return (uint8_t *)ADDR(0) + va; }

#define SX16(v) ((uint32_t)(int32_t)(int16_t)(uint16_t)(v))
#define SAR(v, n) ((uint32_t)((int32_t)(uint32_t)(v) >> (n)))
#define NEG16(v) ((int16_t)(uint16_t)(v) < 0)
#define ROUND(w) (NEG16(w) ? 0xFFFFE000u : 0x2000u)

enum {
    /* Faces a city shape may hold. A tile has at most 64; a building's list
     * of visible faces runs longer (22 December 2026: at 64, a dozen towers a
     * frame, with half the city's lit faces, stayed in the lifted loop). */
    RW_FACES = GP_ENGINE_RUN_FACES,
    RW_CORNERS = 8,     /* corners a face may have */
    RW_VERTS = 192,     /* vertex records an object may have */
    RW_LIGHTS = 5,      /* the light words at [ebp-18h] stay clear of the other locals */
    RW_SHAPES = 512,
    /* Bytes below the call that the lifted loop writes: 489158's frame, the
     * last drawn face's 489434 frame and its 47F888-4707BC-471174 frames. */
    RW_RESIDUE = 140,
    RW_DEEP = 1024      /* the oracle checks that nothing from here to RW_RESIDUE changes */
};

/* Reasons a city cell is left to the lifted loop. */
enum {
    D_VIEW, D_LIGHTING_PATH, D_LIGHTS, D_CHILD, D_SHAPE, D_VERTS, D_FLAGS, D_CALLBACK,
    D_DESCRIPTOR, D_CORNER, D_FIRST_USE, D_REASONS
};
static const char *const decline_text[D_REASONS] = {
    "no world view", "[53E050] & 3 lighting path", "more than five lights",
    "child object", "shape larger than the cache entry", "vertex records", "face flags outside the lit textured path",
    "callback not a textured bridge entry", "tagged descriptor (47F8B8)", "corner outside the depth domain",
    "lamp texture pending or piece hand-over due",
};

typedef struct {
    uint32_t face, desc;
    uint16_t raw_flags, n, e;
    uint16_t nulls_before;   /* null entries between the previous non-null face and this one */
    uint8_t colour;
    uint16_t idx[RW_CORNERS], u[RW_CORNERS], v[RW_CORNERS];
} rw_face;

typedef struct {
    uint32_t shape, list, table, entries;
    uint64_t hash;
    int nfaces;          /* non-null faces */
    int ok;              /* no child entry, every face within the cache's bounds */
    uint32_t last_e;     /* the last entry's word, null face or not */
    uint32_t last_face;  /* [table + 4 * last_e]: 0 when the last entry is a null face */
    uint32_t nulls_after;/* null entries after the last non-null face */
    rw_face f[RW_FACES];
} rw_shape;

typedef struct rw_draw_s {
    uint32_t entry, address, record, state, binding, handle;
    uint32_t desc;          /* the face's descriptor P: [P] is the texture object */
    uint16_t fade_word;     /* 53E070 when the callback runs */
    uint8_t opacity, hi;    /* hi: [53E049], the merged and masked flags' high byte */
    uint32_t lit_edges;     /* back-edges of the light and shade loops before the callback */
    int fullbright;
    int corners;            /* 0 flat, 1 ground, 2 piece (City Shadows distinguishes them) */
    size_t count, index_count;
    gp_render_vertex v[RW_CORNERS];
    float visibility;
    /* The callback's entry, where a texture's first use calls guest code:
     * ebx, ecx, edx, esi, edi, ebp (esp is the call's less 104, eax is T),
     * and the stack below the call (#the-stack-the-loop-leaves). */
    uint32_t regs[6];
    uint8_t stack[RW_RESIDUE];
} rw_draw;

/* What the loop leaves (docs/GPU-RESIDENT-GEOMETRY.md#guest-state-the-face-loop-leaves-behind). */
typedef struct {
    uint32_t df00, df20, df88, dfb8, dfc4, dfdc, e000, e004, e008, e00c, e01c;
    uint16_t e048, e04a, e070, e072;
    int drawn;   /* a face reached 489434: the tint and texture words are its */
    int faced;   /* a non-null face was read: 53E000, 53E048 and 53E04A are its */
    int cornered;/* a corner was read: 53DF00 is its vertex record */
    uint8_t e080;
} rw_end;

static struct {
    int configured, enabled;
    long report_left;
    /* The object being checked. */
    int active;
    uint32_t object, shape, vbase, nverts, entries;
    int ndraws, seen, object_failed;
    uint32_t backedges, backedge_start;   /* predicted; g_backedges at the call */
    const rw_shape *cur;                  /* the object's shape */
    int16_t seq[RW_FACES];                /* each non-null face's draw, or -1 when the haze dropped it */
    uint32_t inner, inner_start;          /* back-edges of guest code the bridge ran for this object */
    int inner_handover;
    rw_draw draws[RW_FACES];
    rw_end end;
    uint32_t esp;                          /* g_esp at the call */
    uint8_t stack[RW_RESIDUE];             /* [esp-RW_RESIDUE, esp) as the loop leaves it */
    uint8_t deep[RW_DEEP - RW_RESIDUE];    /* the oracle's copy of the bytes below that */
    uint8_t verts[RW_VERTS * 32];
    /* Counts for the run. */
    uint64_t objects, checked, declined[D_REASONS], faces, face_diffs, object_diffs, end_diffs, extra, missing,
             other_entry, shapes_built, shapes_rebuilt, hazed, faded, backedge_diffs, backedge_handovers, list_diffs,
             stack_diffs, deep_changes, callback_diffs;
    uint64_t pass;
    rw_shape cache[RW_SHAPES];
} oc;

static uint64_t mix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); return h; }

/* The shape's face data as the loop will read it: the entry list [53DE84],
 * the face table [53DEA0] and each face record. */
static uint64_t shape_hash(uint32_t list, uint32_t entries, uint32_t table) {
    uint64_t h = mix(1469598103934665603ull, entries);
    for (uint32_t i = 0; i < entries; i++) {
        uint16_t e = r16(list + 2 * i);
        h = mix(h, e);
        if (e == 0xFFFFu) return mix(h, 0xFFFFFFFFull);   /* a child: the cache refuses the shape */
        uint32_t face = r32(table + 4u * e);
        h = mix(h, face);
        if (!face) continue;
        uint32_t n = r16(face + 2);
        h = mix(h, r16(face) | (uint64_t)n << 16);
        if (n > RW_CORNERS) continue;
        for (uint32_t j = 0; j < n; j++) h = mix(h, r16(face + 4 + 2 * n + 2 * j));
        h = mix(h, r32(face + 4 + 4 * n));
        h = mix(h, r8(face + 8 + 4 * n));
        for (uint32_t j = 0; j < n; j++) h = mix(h, r32(face + 10 + 4 * n + 4 * j));
    }
    return h;
}

static void shape_build(rw_shape *s, uint32_t shape, uint32_t list, uint32_t table, uint32_t entries, uint64_t hash) {
    /* Active spans are filled below. Do not clear the unused face
     * records for each short-lived model list. */
    memset(s, 0, offsetof(rw_shape, f));
    s->shape = shape, s->list = list, s->table = table, s->entries = entries, s->hash = hash, s->ok = 1;
    uint32_t nulls = 0;
    for (uint32_t i = 0; i < entries; i++) {
        uint16_t e = r16(list + 2 * i);
        if (e == 0xFFFFu) { s->ok = 0; return; }
        uint32_t face = r32(table + 4u * e);
        s->last_e = e, s->last_face = face;
        if (!face) { nulls++; continue; }
        uint32_t n = r16(face + 2);
        if (s->nfaces >= RW_FACES || n > RW_CORNERS || nulls > 0xFFFFu) { s->ok = 0; return; }
        rw_face *f = &s->f[s->nfaces++];
        f->face = face, f->e = e, f->raw_flags = r16(face), f->n = (uint16_t)n, f->nulls_before = (uint16_t)nulls;
        nulls = 0;
        for (uint32_t j = 0; j < n; j++) {
            f->idx[j] = r16(face + 4 + 2 * n + 2 * j);
            f->u[j] = r16(face + 10 + 4 * n + 4 * j);
            f->v[j] = r16(face + 12 + 4 * n + 4 * j);
        }
        f->desc = r32(face + 4 + 4 * n);
        f->colour = r8(face + 8 + 4 * n);
    }
    s->nulls_after = nulls;
}

static rw_shape *shape_lookup(uint32_t shape, uint32_t list, uint32_t table, uint32_t entries) {
    uint64_t h = shape_hash(list, entries, table);
    uint32_t i = (shape * 2654435761u) & (RW_SHAPES - 1);
    for (uint32_t probe = 0; probe < RW_SHAPES; probe++, i = (i + 1) & (RW_SHAPES - 1)) {
        rw_shape *s = &oc.cache[i];
        if (!s->shape) { shape_build(s, shape, list, table, entries, h); oc.shapes_built++; return s; }
        if (s->shape == shape && s->list == list && s->table == table && s->entries == entries) {
            if (s->hash != h) { shape_build(s, shape, list, table, entries, h); oc.shapes_rebuilt++; }
            return s;
        }
    }
    return NULL;
}

/* 489296-48937B: project a vertex record still flagged at +1Eh. The lifted
 * idiv leaves eax 0 when the divisor is 0. */
static uint32_t idiv32(uint32_t n, uint32_t d) {
    int32_t dv = (int32_t)d;
    if (!dv) return 0;
    return (uint32_t)(int32_t)((int64_t)(int32_t)n / dv);
}
/* The same idiv with edx = n's sign, leaving the remainder too. */
static uint32_t idivrem(uint32_t n, uint32_t d, uint32_t *rem) {
    int32_t dv = (int32_t)d;
    if (!dv) { *rem = 0; return 0; }
    *rem = (uint32_t)(int32_t)((int64_t)(int32_t)n % dv);
    return (uint32_t)(int32_t)((int64_t)(int32_t)n / dv);
}
/* 4892CE-48937B; *t14 and *product are what it leaves at [ebp-14h] and [ebp-10h]. */
static void project(uint8_t *rec, uint32_t *t14_out, uint32_t *product) {
    const uint32_t z = SAR(b32(rec + 0x1A), 16);
    const uint32_t t14 = r32(0x53E010u) + z;
    *t14_out = t14;
    *product = SAR(b32(rec + 0x18), 16) * SAR(r32(0x53E05Cu), 16);
    uint32_t cl = r16(0x53E064u) & 31u;
    uint32_t edx = SAR(b32(rec + 0x16), 16) * SAR(r32(0x53E05Au), 16);
    edx = SAR(edx, cl) + r32(0x53DFD8u);
    w16(rec, SAR(idiv32(edx, SAR(t14, cl)), 1));
    cl = r16(0x53E060u) & 31u;
    edx = SAR(b32(rec + 0x18), 16) * SAR(r32(0x53E05Cu), 16);
    edx = SAR(edx, cl) + r32(0x53DFC8u);
    w16(rec + 2, SAR(idiv32(edx, SAR(t14, cl)), 1));
    const uint32_t scale = r16(r32(0x53E018u) + 0x4Au);
    rec[0x1E] = 0;
    w32(rec + 0x10, r32(r32(0x53E030u) + 8) + SAR(scale * z, 8));
}

/* 4C2414: Q14 dot product of the int16 triples at a and b. */
static uint32_t dot(uint32_t a, uint32_t b) {
    uint32_t s = SAR(r32(a), 16) * SAR(r32(b), 16);
    s += SX16(r16(a)) * SX16(r16(b));
    return SAR(SAR(r32(b + 2), 16) * SAR(r32(a + 2), 16) + s, 14);
}
/* 482180: light curve of the int16 in x. */
static uint32_t curve(uint32_t x) {
    uint32_t eax = x, ebx = eax;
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

/* 48A037-48A584: the lit tint of face entry e, and the shade words. */
typedef struct {
    uint32_t r, g, b, e008, curves;
    uint16_t e072;
    /* For the stack: each light's last write to [ebp-4] (a whole dword, or
     * only its low word when the light type is not 1, 2 or 4) and the light
     * words at [ebp-18h] as the shade loop leaves them. */
    uint32_t dot[RW_LIGHTS], type[RW_LIGHTS];
    uint8_t whole[RW_LIGHTS];
    uint16_t raw[RW_LIGHTS], term[RW_LIGHTS];
    /* For the registers at the callback: 53E008 before its clamp, and
     * whether the blue sum was negative. */
    uint32_t e008_raw;
    int blue_negative;
} rw_tint;
static void lit(uint32_t shape, uint32_t e, uint32_t lights, uint32_t count, uint8_t f50, uint16_t fade_word, rw_tint *t) {
    const uint32_t normal = r32(shape + 0x2E) + e * 10u;
    uint16_t term[RW_LIGHTS];
    uint32_t ecx = 0;
    t->curves = 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t L = lights + 15u * i;
        uint32_t d = dot(normal, L);         /* low word at [ebp-4] */
        const uint32_t type = r32(L + 0xB);
        t->whole[i] = type == 1 || type == 2 || type == 4;
        t->type[i] = type, t->raw[i] = (uint16_t)d;
        if (type == 1 || type == 2 || type == 4) {
            if (type == 1 && NEG16(d)) { d = 0; goto store; }
            uint32_t a = SX16(d);
            const uint32_t sign = (int32_t)a < 0 ? 0xFFFFFFFFu : 0;
            a = (a ^ sign) - sign;
            if ((int32_t)a > 0x4000) d = (int16_t)(uint16_t)d > 0 ? 0x4000u : 0xFFFFC000u;
            else d = SX16(d);
            if (type != 1) {
                t->curves++;
                uint32_t x = curve(SX16(d));
                x = (x & 0xFFFF0000u) | (uint16_t)((int16_t)(uint16_t)x >> 1);
                if (type == 2) { x = SX16(x); x += SAR(x, 1); }
                x &= 0xFFFFu;
                x += 8;
                x = SAR(x, 4);
                d = (x & 0xFFFF0000u) | r16(x * 2 + 0x51EB10u);
            }
            const uint32_t rnd = ROUND((uint16_t)d ^ r16(L + 6));
            d = SAR(SAR(r32(L + 4), 16) * SX16(d) + rnd, 14);
            if (type != 1 && NEG16(d)) d = 0;
        }
    store:
        t->dot[i] = d;
        term[i] = (uint16_t)d;
        ecx += SX16(d);
    }
    if ((int32_t)ecx > 0x4000) ecx = 0x4000;
    const uint32_t fade = SX16(fade_word);   /* [53E06E] >> 16 */
    if (f50 & 4) ecx = SX16(SAR(fade * ecx, 14));
    uint32_t acc[3] = { 0, 0, 0 };
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t L = lights + 15u * i;
        if (f50 & 4) term[i] = (uint16_t)SAR(SX16(term[i]) * fade, 14);
        for (int c = 0; c < 3; c++) {
            const uint32_t colour = r8(L + 8 + (uint32_t)c);
            acc[c] += SAR(ROUND(colour ^ term[i]) + colour * SX16(term[i]), 14);
        }
    }
    t->blue_negative = (int32_t)acc[2] < 0;
    for (int c = 0; c < 3; c++) {
        if ((int32_t)acc[c] > 0xFF) acc[c] = 0xFF;
        if ((int32_t)acc[c] < 0) acc[c] = 0;
    }
    t->r = acc[0], t->g = acc[1], t->b = acc[2];
    memcpy(t->term, term, sizeof term);
    uint32_t e008 = SAR(ROUND(ecx) + SX16(ecx) * 255u, 14);
    t->e008_raw = e008;
    if ((int32_t)e008 > 0xFF) e008 = 0xFF;
    uint16_t e072 = (uint16_t)SAR(e008, 4);
    if ((int32_t)e008 < 0) e072 = 0, e008 = 0;
    t->e008 = e008, t->e072 = e072;
}

static int textured_entry(uint32_t entry) {
    return entry == 0x499138u || entry == 0x499608u || entry == 0x49B5E4u || entry == 0x49B5F4u;
}

/* Everything the loop will draw and leave, or the reason it cannot be taken. */
static int predict(uint32_t object, int piece) {
    gp_engine_view view;
    if (!gp_native_engine_world_view(&view)) return D_VIEW;
    const int fades = r16(object + 2) & 4;
    const uint8_t f50 = r8(0x53E050u);
    if (f50 & 3) return D_LIGHTING_PATH;
    const uint32_t count = r32(0x525718u);
    if (count > RW_LIGHTS) return D_LIGHTS;
    const uint32_t shape = r32(0x53DFE4u);
    const uint32_t entries = (uint32_t)r16(shape) + r16(0x53E046u);
    const uint32_t list = r32(0x53DE84u), table = r32(0x53DEA0u);
    /* The model loop can change its face list for every object. Check
     * the raw flags before touching any textured payload and decode
     * the current list once. An unready texture can call back into the
     * engine and move the cache list, so keep the entire piece lifted. */
    static rw_shape transient;
    rw_shape *s;
    if (piece) {
        if (!entries || entries > RW_FACES || !list || !table) return D_SHAPE;
        const uint16_t merge = r16(0x53E04Cu), mask = r16(0x53E042u);
        for (uint32_t i = 0; i < entries; i++) {
            const uint16_t e = r16(list + 2u*i);
            if (e == 0xFFFFu) return D_CHILD;
            const uint32_t face = r32(table + 4u*e);
            if (!face) continue;
            const uint16_t raw = r16(face), flags = (raw | merge) & mask;
            if ((raw & 0x802u) != 2 || (flags & 0x7887u) != 0x82u) {
                return D_FLAGS;
            }
        }
        /* Model lists vary with visibility. Keep them out of the
         * persistent ground shape table. */
        s = &transient;
        shape_build(s, shape, list, table, entries, 0);
    } else s = shape_lookup(shape, list, table, entries);
    if (!s) return D_SHAPE;
    if (!s->ok) {
        for (uint32_t i = 0; i < entries; i++) if (r16(list + 2 * i) == 0xFFFFu) return D_CHILD;
        return D_SHAPE;
    }
    const uint32_t vbase = r32(0x53E020u), nverts = r16(0x53E052u);
    if (!vbase || nverts > RW_VERTS) return D_VERTS;
    memcpy(oc.verts, at(vbase), nverts * 32u);
    const uint16_t merge = r16(0x53E04Cu), mask = r16(0x53E042u);
    const uint32_t lights = r32(0x53DF34u);
    const uint32_t fog_on = r32(0x579618u), opacity_word = r32(0x579608u);
    const uint32_t far = r32(0x53DFF8u), fade_near = r32(0x53DFFCu), bias = r32(0x53DFE0u);
    const uint32_t depth_scale = r16(0x53E068u);
    uint16_t fade_word = r16(0x53E070u);
    /* The stack below the call as the loop leaves it
     * (docs/GPU-RESIDENT-GEOMETRY.md#the-stack-the-loop-leaves): start from the
     * bytes there now and write what each step of the loop writes. ST(k) is
     * the word at esp - k. */
    const uint32_t esp = g_esp;
    uint8_t *const st = oc.stack;
    oc.esp = esp;
    memcpy(st, at(esp - RW_RESIDUE), RW_RESIDUE);
#define ST32(k, v) w32(st + RW_RESIDUE - (k), (v))
#define ST16(k, v) w16(st + RW_RESIDUE - (k), (v))
    /* 489158: the return address, six registers and its count words. */
    ST32(4, RECOMP_RETADDR);
    ST32(8, g_ebx), ST32(12, g_ecx), ST32(16, g_edx), ST32(20, g_esi), ST32(24, g_edi), ST32(28, g_ebp);
    ST32(32, 0), ST32(40, entries);
    /* Registers 489158 carries from face to face; 489434 pushes them. */
    uint32_t ebx = g_ebx, ecx = g_ecx, edx, esi;
    rw_end *end = &oc.end;
    memset(end, 0, sizeof *end);
    end->df20 = list + 2 * entries;
    end->dfdc = s->last_e;
    end->e070 = fade_word;
    /* Back-edges: one per entry (48923C or 489423) and one per corner (489381);
     * per drawn face below, one per light in the light loop (48A150, 48A233 or
     * 48A30A), one per call to 482180, one per light in the shade loop
     * (48A4A0), and three around the callback (the indirect call, the call to
     * 47F888 and its call to 4707BC). */
    uint32_t backedges = entries;
    int ndraws = 0, tile_started = 0;
    const int lamps_on = gp_render_surface_lamps();
    rw_tint tint;
    uint8_t prior_normal[6];
    uint32_t prior_fade = UINT32_MAX;
    uint32_t next_entry = 0;
    for (int k = 0; k < s->nfaces; k++) {
        const rw_face *f = &s->f[k];
        const uint32_t at_entry = next_entry + f->nulls_before;   /* 489158's [ebp-4] at this face */
        next_entry = at_entry + 1u;
        uint32_t sum = 0;
        ecx = f->face + 4u + 2u * f->n;          /* 489277 */
        ST32(36, f->n);                           /* [ebp-8], the corner count */
        for (uint32_t j = 0; j < f->n; j++) {
            if (f->idx[j] >= nverts) return D_VERTS;
            uint8_t *rec = oc.verts + 32u * f->idx[j];
            sum += SAR(b32(rec + 0x1A), 16);
            ebx = ecx = vbase + 32u * f->idx[j];
            if (rec[0x1E]) {
                uint32_t t14, product;
                project(rec, &t14, &product);
                ST32(48, t14), ST32(44, product);
                ecx = SAR(t14, r8(0x53E060u) & 31u);
            }
            end->df00 = vbase + 32u * f->idx[j];
            end->cornered = 1;
        }
        edx = f->n, esi = sum;
        backedges += f->n;
        end->faced = 1;
        /* What 489158 leaves for every face it reaches. */
        end->e000 = f->face + 2, end->e048 = f->raw_flags, end->e04a = f->n, end->dfb8 = f->face + 4 + 4u * f->n;
        /* 489386: [53E049] & 8 on the face's own flags calls 4C6E4C. */
        if (f->raw_flags & 0x800) return D_FLAGS;
        if (fades) {
            /* 4893A9-489412: mean depth of four corners (a triangle repeats its last). */
            if (f->n != 4 && f->n) sum += SAR(b32(oc.verts + 32u * f->idx[f->n - 1] + 0x1A), 16);
            uint32_t depth = SAR(depth_scale * SAR(sum, 2), 8) + bias;
            ebx = bias, esi = far;
            if ((int32_t)depth >= (int32_t)far) {
                if (!gp_native_haze_keep_polygon(f->face + 4 + 2u * f->n, f->n, vbase)) { oc.hazed++; oc.seq[k] = -1; continue; }
                depth = far - 1;
            }
            edx = depth;
            if (gp_native_distance_active() || (int32_t)depth <= (int32_t)fade_near) fade_word = 0x4000;
            else {
                const uint32_t delta = far - depth;
                ecx = r32(0x53DFECu);
                if (gp_world_extended()) {
                    const GPWorldDivision q = gp_world_fade((int32_t)delta);
                    fade_word = (uint16_t)q.quotient, edx = q.remainder;
                } else fade_word = (uint16_t)idivrem(delta << 14, ecx, &edx);
            }
            if (fade_word != 0x4000) oc.faded++;
            end->e070 = fade_word;
        }
        const uint16_t flags = (uint16_t)((f->raw_flags | merge) & mask);
        const uint8_t lo = (uint8_t)flags, hi = (uint8_t)(flags >> 8);
        if (!(lo & 0x80) || !(lo & 2) || (lo & 5) || (hi & 0x78)) return D_FLAGS;
        /* All faces in this prediction share one table and f50. Coplanar
         * lit tile faces can replay every shade and stack word unchanged. */
        const uint32_t normal = r32(shape + 0x2E) + f->e * 10u;
        if (!lamps_on || prior_fade != fade_word || memcmp(prior_normal, at(normal), 6)) {
            lit(shape, f->e, lights, count, f50, fade_word, &tint);
            if (lamps_on) {
                prior_fade = fade_word;
                memcpy(prior_normal, at(normal), 6);
            }
        }
        const uint32_t entry = r32(hi & 1 ? 0x5256B0u : 0x525680u);
        if (!textured_entry(entry)) return D_CALLBACK;
        if (piece && !f->desc) return D_DESCRIPTOR;
        if (r8(f->desc) & 3) return D_DESCRIPTOR;
        const uint32_t texture = r32(f->desc);
        if (piece && (texture < 40 || texture > UINT32_MAX - 8)) return D_DESCRIPTOR;
        /* 489434's frame: its six pushes, then [ebp-4], [ebp-8], [ebp-0Ch] and
         * the light words as the light and shade loops leave them. */
        ST32(52, RECOMP_RETADDR);
        ST32(56, ebx), ST32(60, ecx), ST32(64, edx), ST32(68, esi), ST32(72, object), ST32(76, esp - 28u);
        /* Each light calls 4C2414, which pushes ecx (the sum so far), esi (the
         * light), edi (15 times it) and ebp; light types 2 and 4 then call
         * 482180, which pushes ebx ([ebp-4]'s address), edx (the dot's sign)
         * and ebp. */
        uint32_t lit_sum = 0;
        for (uint32_t i = 0; i < count; i++) {
            ST32(104, RECOMP_RETADDR), ST32(108, lit_sum), ST32(112, i), ST32(116, 15u * i), ST32(120, esp - 76u);
            if (tint.type[i] == 2 || tint.type[i] == 4)
                ST32(104, RECOMP_RETADDR), ST32(108, esp - 80u), ST32(112, NEG16(tint.raw[i]) ? 0xFFFFFFFFu : 0u),
                    ST32(116, esp - 76u);
            if (tint.whole[i]) ST32(80, tint.dot[i]);
            else ST16(80, tint.dot[i]);
            ST16(100u - 2u * i, tint.term[i]);
            lit_sum += SX16(tint.dot[i]);
        }
        if (count) ST32(84, SX16(tint.term[count - 1])), ST32(88, shape);
        ST32(32, at_entry);
        ST32(104, RECOMP_RETADDR);   /* the callback's own return address */
        rw_draw *d = &oc.draws[ndraws++];
        /* Clear the fields before the corners only: the corners are read up
         * to the face's count, which writes them, and the registers, stack
         * and visibility are always written (later on 11 December 2026). */
        memset(d, 0, offsetof(rw_draw, v));
        memcpy(d->stack, st, RW_RESIDUE);
        {
            /* 48A4E7-48A669: ebx is 53E008 before its clamp (0 when negative)
             * under the descriptor's low byte; edi is the last light's green
             * times its word, cleared by a negative blue or 53E008 or by
             * [53E049] & 2 clear; esi is 53DFC4. */
            uint32_t cb_edi = count ? (uint32_t)r8(lights + 15u * (count - 1u) + 9u) * SX16(tint.term[count - 1u]) : object;
            if (tint.blue_negative || (int32_t)tint.e008_raw < 0 || !(hi & 2)) cb_edi = 0;
            const uint32_t cb_ebx = ((int32_t)tint.e008_raw < 0 ? 0u : tint.e008_raw & 0xFFFFFF00u) | r8(f->desc);
            const uint32_t regs[6] = { cb_ebx, r32(0x52A327u), texture, (uint32_t)f->colour * 18u + 1u, cb_edi, esp - 76u };
            memcpy(d->regs, regs, sizeof regs);
        }
        /* After the callback, 47F888 pushes edx (T) and ebp, 4707BC pushes T
         * and ebp, and 471174 pushes ecx (52A327 as 48A5F7 read it), T-28h
         * and ebp. */
        ST32(104, RECOMP_RETADDR), ST32(108, texture), ST32(112, esp - 76u);
        ST32(116, RECOMP_RETADDR), ST32(120, texture), ST32(124, esp - 112u);
        ST32(128, RECOMP_RETADDR), ST32(132, r32(0x52A327u)), ST32(136, texture - 0x28u), ST32(140, esp - 124u);
        d->entry = entry, d->address = texture, d->desc = f->desc, d->fade_word = fade_word, d->hi = hi;
        d->lit_edges = 2u * count + tint.curves;
        backedges += d->lit_edges + 3u;
        oc.seq[k] = (int16_t)(ndraws - 1);
        d->fullbright = entry == 0x49B5E4u || entry == 0x49B5F4u;
        d->opacity = entry == 0x499608u || entry == 0x49B5F4u ? (uint8_t)opacity_word : 255;
        if ((entry == 0x499608u || entry == 0x49B5F4u) && opacity_word > 255) return D_CALLBACK;
        if (f->n >= 3) {
            const uint32_t record = 0x5429E0u + 72u * r16(texture + 4);
            const uint32_t slot = r32(record + 0x44);
            if (piece && slot > (0x800000u - 12u - 0x5694D0u) / 24u) return D_DESCRIPTOR;
            const uint32_t state = 0x5694D0u + 24u * slot;
            d->record = record, d->state = state, d->binding = r32(state + 8), d->handle = r32(record);
            if (lamps_on) {
                /* A first-use upload may invoke the guest, including on
                 * a ground tile. Decline before committing any draws. */
                static gp_engine_textured_variant identity;
                identity.texture_record_address=record;
                identity.resource_handle=d->handle;
                identity.legacy_texture_binding=d->binding;
                if (!gp_native_engine_identity_ready(&identity)) return D_FIRST_USE;
            }
            const uint8_t colour[4] = { d->fullbright ? 255 : (uint8_t)tint.r, d->fullbright ? 255 : (uint8_t)tint.g,
                                        d->fullbright ? 255 : (uint8_t)tint.b, d->opacity };
            /* The map light at each corner (surface shading, src/render/surface_lamps.c);
             * the shade words and the stack above keep the flat tint. */
            uint8_t corner_rgb[RW_CORNERS][3];
            int corners = 0;
            if (!d->fullbright && piece) {
                corners = gp_surface_lamps_piece(f->face + 2u, f->n, f->e, normal, f50, fade_word, lights, count, corner_rgb);
            } else if (!d->fullbright && lamps_on) {
                if (!tile_started) {
                    gp_surface_lamps_tile_begin(lights, count);
                    tile_started = 1;
                }
                const uint8_t *records[RW_CORNERS];
                for (uint32_t j = 0; j < f->n; j++) records[j] = oc.verts + 32u * f->idx[j];
                const gp_surface_lamps_draw lamps = { lights, count, r32(shape + 0x2E) + f->e * 10u, f50, fade_word, tint.dot, colour };
                corners = gp_surface_lamps_ground(k, &lamps, records, f->n, corner_rgb);
            }
            d->corners = corners;
            for (uint32_t j = 0; j < f->n; j++) {
                uint8_t corner[4] = { colour[0], colour[1], colour[2], colour[3] };
                if (corners) memcpy(corner, corner_rgb[j], 3);
                if (!gp_engine_textured_corner(&view, oc.verts + 32u * f->idx[j], f->u[j], f->v[j], corner, &d->v[j]))
                    return D_CORNER;
            }
            d->count = f->n, d->index_count = (f->n - 2u) * 3u;
        }
        d->visibility = 1;
        if (!d->fullbright && fog_on) {
            const uint32_t fog = (uint32_t)(int32_t)(int16_t)fade_word >> 6;
            d->visibility = (fog < 255 ? fog : 255) / 255.f;
        }
        /* 489434 rewrites the flags merged and masked, and the tint and texture words. */
        end->drawn = 1;
        end->e048 = flags;
        end->df88 = f->desc, end->e01c = tint.r, end->e00c = tint.g, end->e004 = tint.b, end->e008 = tint.e008;
        end->e072 = tint.e072;
        end->dfc4 = (uint32_t)f->colour * 18u + 1u;
        end->e080 = r8(r32(0x541D10u) + end->dfc4 + SX16(tint.e072));
        end->dfb8 = f->face + 8 + 4u * f->n;
    }
    ST32(32, entries);
#undef ST32
#undef ST16
    if (!s->last_face) end->dfb8 = 0;
    oc.ndraws = ndraws, oc.shape = shape, oc.vbase = vbase, oc.nverts = nverts, oc.entries = entries, oc.cur = s;
    if (piece && recomp_yield_hook && (uint64_t)g_backedges + backedges >= RECOMP_YIELD_EVERY)
        return D_FIRST_USE;
    oc.backedges = backedges;
    return -1;
}

/* The oracle's private overlay of guest bytes: the resident path's texture
 * steps (face_draw below) replayed at the start of an object without touching
 * guest memory, then compared with what the lifted loop leaves. */
enum { OV_SLOTS = 8192 };
static struct { uint32_t addr[OV_SLOTS], gen[OV_SLOTS], generation; uint8_t val[OV_SLOTS]; int full; } ov;
static uint32_t ov_slot(uint32_t va) {
    uint32_t i = (va * 2654435761u) >> 19;
    for (uint32_t probe = 0; probe < OV_SLOTS; probe++, i = (i + 1) & (OV_SLOTS - 1)) {
        if (ov.gen[i] != ov.generation) { ov.gen[i] = ov.generation, ov.addr[i] = va, ov.val[i] = r8(va); return i; }
        if (ov.addr[i] == va) return i;
    }
    ov.full = 1;
    return 0;
}
static uint32_t ov_r32(uint32_t va) {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) v |= (uint32_t)ov.val[ov_slot(va + (uint32_t)i)] << (8 * i);
    return v;
}
static void ov_w32(uint32_t va, uint32_t v) { for (int i = 0; i < 4; i++) ov.val[ov_slot(va + (uint32_t)i)] = (uint8_t)(v >> (8 * i)); }

static void report(const char *what, int face, const char *detail) {
    if (oc.report_left <= 0) return;
    oc.report_left--;
    const char *section = gp_bench_section();
    fprintf(stderr, "[resident-oracle] difference pass=%llu section=%s object=%08x shape=%08x face=%d: %s%s%s\n",
            (unsigned long long)oc.pass, section ? section : "-", oc.object, oc.shape, face, what,
            detail ? " " : "", detail ? detail : "");
}

static void decoded(uint32_t entry, uint32_t address, const gp_engine_textured_variant *got) {
    if (!oc.active) return;
    oc.inner_start = g_backedges;
    if (oc.seen >= oc.ndraws) { oc.extra++; oc.object_failed = 1; report("extra face", oc.seen, NULL); return; }
    const int k = oc.seen++;
    const rw_draw *d = &oc.draws[k];
    oc.faces++;
    char detail[512];
    const char *what = NULL;
    detail[0] = 0;
    if (entry != d->entry || address != d->address) {
        what = "entry or texture object";
        snprintf(detail, sizeof detail, "predicted %08x/%08x got %08x/%08x", d->entry, d->address, entry, address);
    } else if (got->face.vertex_count != d->count || got->face.index_count != d->index_count) {
        what = "counts";
        snprintf(detail, sizeof detail, "predicted %zu/%zu got %zu/%zu", d->count, d->index_count,
                 got->face.vertex_count, got->face.index_count);
    } else if (d->count && (got->texture_record_address != d->record || got->texture_state_address != d->state ||
                            got->legacy_texture_binding != d->binding || got->resource_handle != d->handle)) {
        what = "texture identity";
        snprintf(detail, sizeof detail, "predicted %08x %08x %08x %08x got %08x %08x %08x %08x", d->record, d->state,
                 d->binding, d->handle, got->texture_record_address, got->texture_state_address,
                 got->legacy_texture_binding, got->resource_handle);
    } else if (got->opacity != d->opacity || !!got->fullbright != !!d->fullbright) {
        what = "opacity or fullbright";
    } else {
        for (size_t j = 0; j < d->count; j++)
            if (memcmp(&got->face.vertices[j], &d->v[j], sizeof d->v[j])) {
                const gp_render_vertex *a = &d->v[j], *b = &got->face.vertices[j];
                what = "vertex";
                snprintf(detail, sizeof detail,
                         "%zu predicted x=%g y=%g depth=%a rw=%a u=%g v=%g rgba=%u,%u,%u,%u got x=%g y=%g depth=%a rw=%a u=%g v=%g rgba=%u,%u,%u,%u",
                         j, a->x, a->y, a->depth, a->reciprocal_w, a->u, a->v, a->rgba[0], a->rgba[1], a->rgba[2], a->rgba[3],
                         b->x, b->y, b->depth, b->reciprocal_w, b->u, b->v, b->rgba[0], b->rgba[1], b->rgba[2], b->rgba[3]);
                break;
            }
        if (!what && got->face.vertex_count) {
            /* The bridge's fog visibility, from the same words it reads after the decode. */
            float visibility = 1;
            if (!got->fullbright && r32(0x579618u)) {
                const uint32_t fog = (uint32_t)(int32_t)(int16_t)(r32(0x53E06Eu) >> 16) >> 6;
                visibility = (fog < 255 ? fog : 255) / 255.f;
            }
            if (memcmp(&visibility, &d->visibility, sizeof visibility)) what = "fog visibility";
        }
    }
    if (what) { oc.face_diffs++; oc.object_failed = 1; report(what, k, detail); return; }
    /* The machine as the callback finds it: registers and the stack below the call. */
    const uint32_t got_regs[6] = { g_ebx, g_ecx, g_edx, g_esi, g_edi, g_ebp };
    static const char *const names[6] = { "ebx", "ecx", "edx", "esi", "edi", "ebp" };
    if (g_esp != oc.esp - 104u || g_eax != d->address) {
        what = "esp or eax at the callback";
        snprintf(detail, sizeof detail, "predicted %08x/%08x got %08x/%08x", oc.esp - 104u, d->address, g_esp, g_eax);
    }
    for (int i = 0; !what && i < 6; i++)
        if (got_regs[i] != d->regs[i]) {
            what = "register at the callback";
            snprintf(detail, sizeof detail, "%s predicted %08x got %08x", names[i], d->regs[i], got_regs[i]);
        }
    if (!what && memcmp(at(oc.esp - RW_RESIDUE), d->stack, RW_RESIDUE))
        for (uint32_t kk = 4; kk <= RW_RESIDUE; kk += 4) {
            const uint32_t got = r32(oc.esp - kk), want = b32(d->stack + RW_RESIDUE - kk);
            if (got != want) {
                what = "stack at the callback";
                snprintf(detail, sizeof detail, "word esp-%u predicted %08x got %08x", kk, want, got);
                break;
            }
        }
    if (what) { oc.callback_diffs++; oc.object_failed = 1; report(what, k, detail); }
}

/* After the bridge's submission of a decoded face: guest code it ran
 * (descriptor resolves on a texture's first use) took these back-edges, which
 * the resident path's own submission takes too. */
static void submitted(void) {
    if (!oc.active) return;
    if (g_backedges < oc.inner_start) oc.inner_handover = 1;
    else oc.inner += g_backedges - oc.inner_start;
}

void gp_resident_oracle_note(uint32_t entry) {
    if (!oc.active || textured_entry(entry)) return;
    oc.other_entry++; oc.object_failed = 1;
    char detail[32];
    snprintf(detail, sizeof detail, "entry %08x", entry);
    report("face through another entry", oc.seen, detail);
}

int gp_resident_oracle_configure(void) {
    if (oc.configured) return oc.enabled;
    oc.configured = 1;
    const char *v = getenv("GP_RESIDENT_ORACLE");
    if (!v || !*v || !strcmp(v, "0")) return 0;
    oc.enabled = 1;
    oc.report_left = 12;
    gp_native_engine_decoded_observer(decoded, submitted);
    fprintf(stderr, "[resident-oracle] checking city cells of the ordinary face loop (476DD6)\n");
    return 1;
}

/* GP_RESIDENT_STACK_LOG=PATH (with the oracle; 11 December 2026; a measuring
 * run, not a check): for game passes 6,000 to 6,009, fill the RW_STACK bytes of
 * guest stack below each checked city cell's call with a pattern, let the
 * lifted loop run, append the bytes before and after, then put back every byte
 * the loop left at the pattern. A byte the loop wrote with its pattern value
 * (1 in 256) is put back too, so guest state can differ from an unlogged run.
 * docs/GPU-RESIDENT-GEOMETRY.md#the-stack-the-loop-leaves */
static uint8_t canary(uint32_t va) { return (uint8_t)(((va * 2654435761u) >> 24) ^ 0x5Au); }
enum { RW_STACK = 4096 };
static struct { int configured, logged; FILE *file; uint32_t esp, regs[8]; uint8_t before[RW_STACK]; } sl;
static void stack_log_begin(void) {
    if (!sl.configured) {
        sl.configured = 1;
        const char *path = getenv("GP_RESIDENT_STACK_LOG");
        if (path && *path && !(sl.file = fopen(path, "wb"))) fprintf(stderr, "[resident-oracle] cannot write %s\n", path);
    }
    sl.esp = 0;
    /* The game ends without running destructors: close the log after the last pass. */
    if (sl.file && oc.pass >= 6010) {
        fprintf(stderr, "[resident-oracle] stack log closed at pass %llu\n", (unsigned long long)oc.pass);
        fclose(sl.file);
        sl.file = NULL;
    }
    if (!sl.file || oc.pass < 6000) return;
    if (!sl.logged++) fprintf(stderr, "[resident-oracle] stack log starts at pass %llu, esp %08x\n", (unsigned long long)oc.pass, g_esp);
    sl.esp = g_esp;
    const uint32_t regs[8] = {g_eax, g_ebx, g_ecx, g_edx, g_esi, g_edi, g_ebp, oc.vbase};
    memcpy(sl.regs, regs, sizeof regs);
    memcpy(sl.before, at(g_esp - RW_STACK), RW_STACK);
    for (uint32_t i = 0; i < RW_STACK; i++) *guest(g_esp - RW_STACK + i) = canary(g_esp - RW_STACK + i);
}
static void stack_log_end(void) {
    if (!sl.esp) return;
    const uint32_t head[8] = {0x4B4C5352u, (uint32_t)oc.pass, oc.object, oc.shape, sl.esp, (uint32_t)oc.ndraws,
                              oc.ndraws ? oc.draws[oc.ndraws - 1].address : 0u, oc.ndraws ? oc.draws[oc.ndraws - 1].desc : 0u};
    fwrite(head, sizeof head, 1, sl.file);
    fwrite(sl.before, RW_STACK, 1, sl.file);
    fwrite(at(sl.esp - RW_STACK), RW_STACK, 1, sl.file);
    /* Candidates for what the words hold: the scratch block after the loop,
     * the object's vertex records, and its call registers. */
    fwrite(at(0x53DE80u), 0x240u, 1, sl.file);
    uint8_t verts[RW_VERTS * 32];
    memset(verts, 0, sizeof verts);
    memcpy(verts, at(oc.vbase), oc.nverts * 32u);
    fwrite(verts, sizeof verts, 1, sl.file);
    fwrite(sl.regs, sizeof sl.regs, 1, sl.file);
    for (uint32_t i = 0; i < RW_STACK; i++)
        if (r8(sl.esp - RW_STACK + i) == canary(sl.esp - RW_STACK + i)) *guest(sl.esp - RW_STACK + i) = sl.before[i];
    sl.esp = 0;
}

void gp_resident_oracle_begin(uint32_t object, int piece) {
    if (!oc.enabled || oc.active) return;
    oc.objects++;
    const int reason = predict(object, piece);
    if (reason >= 0) { oc.declined[reason]++; return; }
    oc.active = 1, oc.object = object, oc.seen = 0, oc.object_failed = 0;
    oc.backedge_start = g_backedges, oc.inner = 0, oc.inner_handover = 0;
    stack_log_begin();
    memcpy(oc.deep, at(oc.esp - RW_DEEP), RW_DEEP - RW_RESIDUE);
    /* Replay face_draw's cache-list steps (48A663-48A687) on the overlay. */
    ov.generation++, ov.full = 0;
    if (!ov.generation) { memset(ov.gen, 0, sizeof ov.gen); ov.generation = 1; }
    for (int k = 0; k < oc.ndraws; k++) {
        const uint32_t node = oc.draws[k].address - 0x28u;
        const uint32_t prev = ov_r32(node + 8u), next = ov_r32(node + 0xCu);
        ov_w32(prev + 0xCu, next);
        ov_w32(next + 8u, prev);
        const uint32_t head = ov_r32(0x532D58u), after = ov_r32(head + 0xCu);
        ov_w32(node + 8u, head);
        ov_w32(node + 0xCu, after);
        ov_w32(head + 0xCu, node);
        ov_w32(after + 8u, node);
        ov.val[ov_slot(node + 0x21u)] |= ov.val[ov_slot(0x51DE88u)];
    }
}

#define END_CHECK(field, addr, read)                                                                    \
    do {                                                                                              \
        uint32_t got_ = (uint32_t)read(addr), want_ = (uint32_t)oc.end.field;                         \
        if (got_ != want_) {                                                                          \
            char d_[96];                                                                              \
            snprintf(d_, sizeof d_, "%s predicted %08x got %08x", #addr, want_, got_);                \
            oc.end_diffs++, oc.object_failed = 1, report("end state", -1, d_);                         \
        }                                                                                             \
    } while (0)

void gp_resident_oracle_end(void) {
    if (!oc.active) return;
    oc.active = 0;
    if (oc.seen < oc.ndraws) { oc.missing++; oc.object_failed = 1; report("missing faces", oc.seen, NULL); }
    if (memcmp(at(oc.vbase), oc.verts, oc.nverts * 32u)) {
        for (uint32_t i = 0; i < oc.nverts; i++)
            if (memcmp(at(oc.vbase + 32u * i), oc.verts + 32u * i, 32)) {
                char d[64];
                snprintf(d, sizeof d, "vertex record %u", i);
                oc.end_diffs++, oc.object_failed = 1, report("end state", -1, d);
                break;
            }
    }
    if (oc.end.cornered) END_CHECK(df00, 0x53DF00u, r32);
    if (oc.end.faced) { END_CHECK(e000, 0x53E000u, r32); END_CHECK(e048, 0x53E048u, r16); END_CHECK(e04a, 0x53E04Au, r16); }
    /* g_backedges is reset at each hand-over, and other guest threads add to it
     * while they hold the machine, so an object with a hand-over inside it is
     * counted apart instead of compared. */
    if (!ov.full) {
        for (uint32_t i = 0; i < OV_SLOTS; i++)
            if (ov.gen[i] == ov.generation && r8(ov.addr[i]) != ov.val[i]) {
                char d[96];
                snprintf(d, sizeof d, "cache-list byte %08x predicted %02x got %02x", ov.addr[i], ov.val[i], r8(ov.addr[i]));
                oc.list_diffs++, oc.object_failed = 1, report("end state", -1, d);
                break;
            }
    }
    if (g_backedges < oc.backedge_start || oc.inner_handover) oc.backedge_handovers++;
    else if (g_backedges - oc.backedge_start - oc.inner != oc.backedges) {
        char d[128];
        snprintf(d, sizeof d, "back-edges predicted %u got %u (%u more in the bridge)", oc.backedges,
                 g_backedges - oc.backedge_start - oc.inner, oc.inner);
        oc.backedge_diffs++, oc.object_failed = 1, report("end state", -1, d);
    }
    if (oc.end.drawn) {
        END_CHECK(df88, 0x53DF88u, r32); END_CHECK(dfc4, 0x53DFC4u, r32); END_CHECK(e004, 0x53E004u, r32);
        END_CHECK(e008, 0x53E008u, r32); END_CHECK(e00c, 0x53E00Cu, r32); END_CHECK(e01c, 0x53E01Cu, r32);
        END_CHECK(e072, 0x53E072u, r16); END_CHECK(e080, 0x53E080u, r8);
    }
    END_CHECK(e070, 0x53E070u, r16);
    END_CHECK(df20, 0x53DF20u, r32);
    if (oc.entries) { END_CHECK(dfdc, 0x53DFDCu, r32); END_CHECK(dfb8, 0x53DFB8u, r32); }
    /* The stack below the call, word by word, and nothing changed below it. */
    if (memcmp(at(oc.esp - RW_RESIDUE), oc.stack, RW_RESIDUE)) {
        for (uint32_t k = 4; k <= RW_RESIDUE; k += 4) {
            const uint32_t got = r32(oc.esp - k), want = b32(oc.stack + RW_RESIDUE - k);
            if (got != want) {
                char d[96];
                snprintf(d, sizeof d, "stack word esp-%u predicted %08x got %08x", k, want, got);
                report("end state", -1, d);
                break;
            }
        }
        oc.stack_diffs++, oc.object_failed = 1;
    }
    if (memcmp(at(oc.esp - RW_DEEP), oc.deep, RW_DEEP - RW_RESIDUE)) {
        for (uint32_t i = 0; i < RW_DEEP - RW_RESIDUE; i++)
            if (r8(oc.esp - RW_DEEP + i) != oc.deep[i]) {
                char d[96];
                snprintf(d, sizeof d, "stack byte esp-%u changed below the footprint", RW_DEEP - i);
                report("end state", -1, d);
                break;
            }
        oc.deep_changes++, oc.object_failed = 1;
    }
    stack_log_end();
    oc.checked++;
    if (oc.object_failed) oc.object_diffs++;
}

static void summary(const char *when) {
    uint64_t declined = 0;
    for (int i = 0; i < D_REASONS; i++) declined += oc.declined[i];
    fprintf(stderr, "[resident-oracle] %s passes=%llu objects=%llu checked=%llu declined=%llu faces=%llu "
            "objects_differing=%llu face_differences=%llu end_differences=%llu extra=%llu missing=%llu other_entry=%llu "
            "shapes=%llu rebuilt=%llu hazed_faces=%llu faded_faces=%llu backedge_differences=%llu backedge_handovers=%llu list_differences=%llu "
            "stack_differences=%llu stack_below_changed=%llu callback_state_differences=%llu\n", when,
            (unsigned long long)oc.pass, (unsigned long long)oc.objects, (unsigned long long)oc.checked,
            (unsigned long long)declined, (unsigned long long)oc.faces, (unsigned long long)oc.object_diffs,
            (unsigned long long)oc.face_diffs, (unsigned long long)oc.end_diffs, (unsigned long long)oc.extra,
            (unsigned long long)oc.missing, (unsigned long long)oc.other_entry, (unsigned long long)oc.shapes_built,
            (unsigned long long)oc.shapes_rebuilt, (unsigned long long)oc.hazed, (unsigned long long)oc.faded,
            (unsigned long long)oc.backedge_diffs, (unsigned long long)oc.backedge_handovers,
            (unsigned long long)oc.list_diffs, (unsigned long long)oc.stack_diffs, (unsigned long long)oc.deep_changes,
            (unsigned long long)oc.callback_diffs);
    for (int i = 0; i < D_REASONS; i++)
        if (oc.declined[i]) fprintf(stderr, "[resident-oracle]   declined %llu: %s\n", (unsigned long long)oc.declined[i], decline_text[i]);
}

void gp_resident_oracle_pass_end(void) {
    if (!oc.enabled) return;
    oc.active = 0;
    if (++oc.pass % 1000 == 0) summary("running");
}

__attribute__((destructor)) static void oracle_exit(void) {
    if (sl.file) fclose(sl.file);
    if (oc.enabled) summary("final");
}

/* ------------------------------------------------------------ resident path */

static struct {
    int configured, enabled, perf;
    uint64_t objects, taken, declined[D_REASONS], faces, backedges, handovers, pass;
    /* GP_ENGINE_PERF=1: time in the computation and in the drawing steps
     * (the bridge's own stages are in its [engine-perf] lines). */
    uint64_t predict_ns, draw_ns;
    gp_engine_textured_variant face;
    /* The face being submitted, and the registers to put back after it when
     * a guest call inside its submission was given the callback's state. */
    const rw_draw *inflight;
    pthread_t inflight_thread;
    uint32_t inflight_ecx, staged, saved[8];
    uint64_t guest_calls;
    /* Runs: consecutive drawn faces of one object with the same texture
     * object, callback and fog visibility (the resident buffers' measure,
     * later on 11 December 2026). */
    uint64_t runs;
    /* Resident runs (12 December 2026, #resident-runs): GP_RESIDENT_RUNS=0
     * turns them off. run_objects began in runs; run_calls and run_faces
     * count the bridge's run submissions and their faces; run_alone counts
     * faces of those objects drawn alone because their identity was not in the
     * memo; per_face_objects are objects a hand-over could fall inside, which
     * keep per-face submission, and objects that finished face by face after
     * guest code ran for a texture's first use. */
    int runs_on;
    uint64_t run_objects, run_calls, run_faces, run_alone, per_face_objects;
    struct { const struct rw_draw_s *first; size_t count; gp_engine_run_face faces[GP_ENGINE_RUN_FACES]; } run;
} tk;

static uint64_t now_ns(void) {
    struct timespec t;
    return clock_gettime(CLOCK_MONOTONIC, &t) == 0 ? (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec : 0;
}

static void put32(uint32_t va, uint32_t v) { w32(guest(va), v); }
static void put16(uint32_t va, uint32_t v) { w16(guest(va), v); }

/* RECOMP_BACKEDGE n times: the count resets at RECOMP_YIELD_EVERY and the
 * machine is offered to waiting guest threads each time it does. The caller
 * takes them where the lifted loop does, between the texture-cache steps, so a
 * thread that gets the machine finds the cache list, references and used
 * marks as the loop would leave them at that back-edge. */
static void take_backedges(uint32_t n) {
    tk.backedges += n;
    if (!recomp_yield_hook) { g_backedges += n; return; }
    uint64_t total = (uint64_t)g_backedges + n;
    g_backedges = (uint32_t)(total % RECOMP_YIELD_EVERY);
    for (uint64_t i = total / RECOMP_YIELD_EVERY; i; i--) { tk.handovers++; recomp_yield_hook(); }
}

/* 48A5F7-48A68C for one face whose descriptor P has its low bits clear, with
 * the back-edges between its steps: 52A327 is cleared unless [53E049] & 2;
 * the texture object T = [P] gains a reference ([T-6]); the indirect call
 * (back-edge) draws the face; the call to 47F888 (back-edge) drops the
 * reference and calls 4707BC (back-edge), which moves T's cache node (T-28h)
 * to the head of the list at [532D58] (471174) and ORs the used mark [51DE88]
 * into T-7; 52A327 is restored. */
static void material_words(uint32_t record, uint32_t address, gp_engine_material_words *out);
/* The steps before the callback: 52A327, the reference and its back-edge.
 * Returns 52A327 as it was. */
static uint32_t face_begin(const rw_draw *d) {
    const uint32_t t = d->address;
    const uint32_t saved = r32(0x52A327u);
    w32(oc.stack + RW_RESIDUE - 132u, saved);   /* 471174's push of ecx, as 48A5F7 read it */
    if (!(d->hi & 2)) put32(0x52A327u, 0);
    put16(t - 6u, r16(t - 6u) + 1u);
    take_backedges(1);
    return saved;
}
/* The steps after the callback: the release, the cache-list move, the used
 * mark and 52A327 put back. */
static void face_end(const rw_draw *d, uint32_t saved) {
    const uint32_t t = d->address, node = t - 0x28u;
    take_backedges(1);
    put16(t - 6u, r16(t - 6u) - 1u);
    take_backedges(1);
    const uint32_t prev = r32(node + 8u), next = r32(node + 0xCu);
    put32(prev + 0xCu, next);
    put32(next + 8u, prev);
    const uint32_t head = r32(0x532D58u), after = r32(head + 0xCu);
    put32(node + 8u, head);
    put32(node + 0xCu, after);
    put32(head + 0xCu, node);
    put32(after + 8u, node);
    *guest(node + 0x21u) |= r8(0x51DE88u);
    put32(0x52A327u, saved);
}
static void face_shared(gp_engine_textured_variant *v, const rw_draw *d) {
    v->resource_handle = d->handle, v->legacy_texture_binding = d->binding;
    v->texture_record_address = d->record, v->texture_state_address = d->state;
    v->opacity = d->opacity, v->fullbright = d->fullbright;
}
static void face_draw(const rw_draw *d) {
    const uint32_t t = d->address;
    const uint32_t saved = face_begin(d);
    gp_engine_textured_variant *v = &tk.face;
    face_shared(v, d);
    v->face.vertex_count = d->count, v->face.index_count = d->index_count;
    memcpy(v->face.vertices, d->v, d->count * sizeof d->v[0]);
    for (uint32_t i = 0; i + 2u < d->count; i++)
        v->face.indices[3u * i] = 0, v->face.indices[3u * i + 1u] = i + 1u, v->face.indices[3u * i + 2u] = i + 2u;
    tk.inflight = d, tk.inflight_ecx = saved, tk.staged = 0, tk.inflight_thread = pthread_self();
    if (d->corners) gp_render_surface_corners(d->corners);   /* only these faces are drawn smooth */
    const int ok = gp_native_engine_textured_submit(d->entry, t, v, d->fade_word, material_words);
    if (d->corners) gp_render_surface_corners(0);
    if (tk.staged) {
        g_eax = tk.saved[0], g_ebx = tk.saved[1], g_ecx = tk.saved[2], g_edx = tk.saved[3];
        g_esi = tk.saved[4], g_edi = tk.saved[5], g_ebp = tk.saved[6], g_esp = tk.saved[7];
    }
    tk.inflight = NULL;
    if (!ok) {
        fprintf(stderr, "[resident-world] the bridge closed inside a city cell; refusing to continue\n");
        abort();
    }
    face_end(d, saved);
}

/* Resident runs (Rewrite 3, 12 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#resident-runs).
 * In a cell where no guest code can run between its faces, a face's
 * submission reads nothing the guest steps around the other faces write (the
 * reference word, the cache list, the used mark and 52A327), and those steps
 * read nothing the submission writes (the renderer, the material owner and
 * the cache words at 57963C). So consecutive faces with the same callback,
 * texture object, record, slot and opacity can be submitted together, after
 * their guest steps, in the same order: gp_native_engine_textured_run does
 * per run what textured_submit does per face, and the renderer receives the
 * same packets. A face whose identity is not in the memo (a first use can call
 * guest code) is drawn alone by face_draw. */
static int same_run(const rw_draw *a, const rw_draw *b) {
    return a->entry == b->entry && a->address == b->address && a->record == b->record && a->state == b->state &&
           a->binding == b->binding && a->handle == b->handle && a->opacity == b->opacity &&
           !!a->fullbright == !!b->fullbright && a->corners == b->corners;
}
static void run_flush(void) {
    if (!tk.run.count) return;
    const rw_draw *d = tk.run.first;
    face_shared(&tk.face, d);
    if (d->corners) gp_render_surface_corners(d->corners);   /* only these faces are drawn smooth */
    const int ran = gp_native_engine_textured_run(d->entry, d->address, &tk.face, tk.run.faces, tk.run.count, material_words);
    if (d->corners) gp_render_surface_corners(0);
    if (!ran) {
        fprintf(stderr, "[resident-world] the bridge closed inside a city cell; refusing to continue\n");
        abort();
    }
    tk.run_calls++, tk.run_faces += tk.run.count;
    tk.run.count = 0, tk.run.first = NULL;
}
/* One face in an object drawn in runs. A face whose identity is not in the
 * memo is drawn alone, by face_draw, with no run pending. Its lookup usually
 * runs no guest code (the memo slot was taken by another texture); when it
 * does (a first use), that code takes back-edges the object's count does not
 * include, so this returns 0 and the rest of the object is drawn face by face
 * (every guest call the bridge makes passes guest_call, which sets staged). */
static int face_run(const rw_draw *d) {
    if (!d->index_count) { face_end(d, face_begin(d)); return 1; }   /* the bridge would draw nothing */
    if (tk.run.count && !same_run(tk.run.first, d)) run_flush();
    if (!tk.run.count) {
        face_shared(&tk.face, d);
        if (!gp_native_engine_identity_ready(&tk.face)) {
            face_draw(d);
            tk.run_alone++;
            if (tk.staged) { tk.per_face_objects++; return 0; }
            return 1;
        }
        tk.run.first = d;
    }
    const uint32_t saved = face_begin(d);
    tk.run.faces[tk.run.count++] = (gp_engine_run_face){ d->v, (uint32_t)d->count, d->fade_word };
    face_end(d, saved);
    return 1;
}

/* The material words a face's events read (engine_textured_material.h), read
 * straight from guest memory, as the rest of this path reads it. The bridge
 * calls this after the texture identity, so a first use's guest code has run. */
static void material_words(uint32_t record, uint32_t address, gp_engine_material_words *out) {
    memcpy(out->opacity_fog, at(0x579604u), sizeof out->opacity_fog);
    memcpy(out->blend, at(0x5429B8u), sizeof out->blend);
    out->alpha_capability = r32(0x5796A0u);
    out->texture_flags5 = r8(record + 5u);
    out->face_flags6 = r8(address + 6u);
}

/* oem_runtime.c's call_engine, before the bridge calls guest code (a
 * texture's first use resolves its descriptor through 47F8B8): inside a
 * resident face, give that code the machine the lifted loop's callback would
 * give it, the stack below the call and the registers, once per face. */
static void guest_call(void) {
    const rw_draw *d = tk.inflight;
    /* Only the thread drawing the face; another guest thread that holds the
     * machine during a hand-over keeps its own state. */
    if (!d || tk.staged || !pthread_equal(pthread_self(), tk.inflight_thread)) return;
    tk.staged = 1, tk.guest_calls++;
    const uint32_t keep[8] = { g_eax, g_ebx, g_ecx, g_edx, g_esi, g_edi, g_ebp, g_esp };
    memcpy(tk.saved, keep, sizeof keep);
    memcpy(guest(oc.esp - RW_RESIDUE), d->stack, RW_RESIDUE);
    g_eax = d->address, g_ebx = d->regs[0], g_ecx = tk.inflight_ecx, g_edx = d->regs[2];
    g_esi = d->regs[3], g_edi = d->regs[4], g_ebp = d->regs[5], g_esp = oc.esp - 104u;
}

/* What the loop leaves: the projected vertex records, its scratch words and
 * the stack below its call (an original routine, 4BFC6C, reads one of those
 * stack words uninitialised; #the-stack-the-loop-leaves).
 * They are written after the last face. A hand-over inside the object finds
 * earlier values there; the A0 reader audit shows every reader of them is a
 * drawing routine that writes them before reading. */
static void write_end(void) {
    const rw_end *e = &oc.end;
    memcpy(guest(oc.vbase), oc.verts, oc.nverts * 32u);
    memcpy(guest(oc.esp - RW_RESIDUE), oc.stack, RW_RESIDUE);
    put32(0x53DF20u, e->df20);
    put16(0x53E070u, e->e070);
    if (oc.entries) put32(0x53DFDCu, e->dfdc), put32(0x53DFB8u, e->dfb8);
    if (e->cornered) put32(0x53DF00u, e->df00);
    if (e->faced) put32(0x53E000u, e->e000), put16(0x53E048u, e->e048), put16(0x53E04Au, e->e04a);
    if (e->drawn) {
        put32(0x53DF88u, e->df88), put32(0x53DFC4u, e->dfc4);
        put32(0x53E004u, e->e004), put32(0x53E008u, e->e008), put32(0x53E00Cu, e->e00c), put32(0x53E01Cu, e->e01c);
        put16(0x53E072u, e->e072);
        *guest(0x53E080u) = e->e080;
    }
}

/* The object in entry order: each null entry's back-edge, each face's corner
 * back-edges, its light and shade loops, its callback steps and its entry
 * back-edge, then the end state. */
static void object_draw(void) {
    const rw_shape *s = oc.cur;
    uint32_t taken = 0;
    const rw_draw *last = NULL;
    /* Runs only where no back-edge hand-over can fall due inside the object
     * (the bridge's guest calls are excluded face by face, in face_run). */
    int runs = tk.runs_on && !gp_native_material_effect_trace();
    if (runs && recomp_yield_hook && (uint64_t)g_backedges + oc.backedges >= RECOMP_YIELD_EVERY)
        runs = 0, tk.per_face_objects++;
    tk.run_objects += (uint64_t)runs;
    for (int k = 0; k < s->nfaces; k++) {
        const rw_face *f = &s->f[k];
        const int di = oc.seq[k];
        if (di < 0) { take_backedges(f->nulls_before + f->n + 1u); taken += f->nulls_before + f->n + 1u; continue; }
        const rw_draw *d = &oc.draws[di];
        if (!last || last->address != d->address || last->entry != d->entry || memcmp(&last->visibility, &d->visibility, sizeof d->visibility))
            tk.runs++;
        last = d;
        take_backedges(f->nulls_before + f->n + d->lit_edges);
        if (runs) runs = face_run(d);
        else face_draw(d);
        take_backedges(1);
        taken += f->nulls_before + f->n + d->lit_edges + 4u;
    }
    run_flush();
    take_backedges(s->nulls_after);
    taken += s->nulls_after;
    if (taken != oc.backedges) {
        fprintf(stderr, "[resident-world] back-edge steps %u differ from the count %u; refusing to continue\n", taken, oc.backedges);
        abort();
    }
    write_end();
}

int gp_resident_world_configure(void) {
    if (tk.configured) return tk.enabled;
    tk.configured = 1;
    /* On unless GP_RESIDENT_WORLD=0 (the default since 11 December 2026,
     * Rewrite 3 completion; it was off before). */
    const char *v = getenv("GP_RESIDENT_WORLD");
    if (v && !strcmp(v, "0")) {
        fprintf(stderr, "[resident-world] off: city cells take the lifted loop (GP_RESIDENT_WORLD=0)\n");
        return 0;
    }
    if (v && *v && strcmp(v, "1")) fprintf(stderr, "[resident-world] GP_RESIDENT_WORLD accepts 0 or 1; on\n");
    {
        if (gp_resident_oracle_configure()) {
            fprintf(stderr, "[resident-world] GP_RESIDENT_ORACLE is set: the oracle runs and the lifted loop draws\n");
            return 0;
        }
        tk.enabled = 1;
        const char *perf = getenv("GP_ENGINE_PERF");
        tk.perf = perf && !strcmp(perf, "1");
        /* Resident runs (#resident-runs): on unless GP_RESIDENT_RUNS=0.
         * GP_ENGINE_PERF times each face's bridge stages, so it keeps
         * per-face submission. */
        const char *runs = getenv("GP_RESIDENT_RUNS");
        tk.runs_on = !(runs && !strcmp(runs, "0")) && !tk.perf;
        if (runs && *runs && strcmp(runs, "0") && strcmp(runs, "1"))
            fprintf(stderr, "[resident-world] GP_RESIDENT_RUNS accepts 0 or 1; on\n");
        if (!tk.runs_on)
            fprintf(stderr, "[resident-world] runs off: each face is submitted alone (%s)\n",
                    tk.perf ? "GP_ENGINE_PERF=1" : "GP_RESIDENT_RUNS=0");
        gp_oem_runtime_guest_call_hook(guest_call);
        fprintf(stderr, "[resident-world] drawing city cells of the ordinary face loop (476DD6) without the lifted loop\n");
        return 1;
    }
}

/* 1 when the object was drawn here and the lifted loop must be skipped. */
int gp_resident_world_take(uint32_t object, int piece) {
    if (!tk.enabled) return 0;
    tk.objects++;
    gp_render_part_span span = gp_render_part_open();
    const uint64_t a = tk.perf ? now_ns() : 0;
    const int reason = predict(object, piece);
    if (reason >= 0) {
        tk.declined[reason]++;
        gp_render_part_close(GP_PART_BRIDGE, span);
        return 0;
    }
    const uint64_t b = tk.perf ? now_ns() : 0;
    object_draw();
    if (tk.perf) tk.predict_ns += b - a, tk.draw_ns += now_ns() - b;
    tk.taken++, tk.faces += (uint64_t)oc.ndraws;
    gp_render_part_close(GP_PART_BRIDGE, span);
    return 1;
}

void gp_resident_take_pass_end(void) {
    if (!tk.enabled || ++tk.pass % 1000) return;
    uint64_t declined = 0, memo_hits, memo_misses;
    for (int i = 0; i < D_REASONS; i++) declined += tk.declined[i];
    gp_native_engine_material_memo_counts(&memo_hits, &memo_misses);
    fprintf(stderr, "[resident-world] running passes=%llu objects=%llu taken=%llu declined=%llu faces=%llu "
            "shapes=%llu rebuilt=%llu backedges=%llu handovers=%llu guest_calls=%llu material_memo_hits=%llu misses=%llu runs=%llu "
            "run_objects=%llu run_calls=%llu run_faces=%llu run_alone=%llu per_face_objects=%llu\n",
            (unsigned long long)tk.pass, (unsigned long long)tk.objects, (unsigned long long)tk.taken,
            (unsigned long long)declined, (unsigned long long)tk.faces, (unsigned long long)oc.shapes_built,
            (unsigned long long)oc.shapes_rebuilt, (unsigned long long)tk.backedges, (unsigned long long)tk.handovers,
            (unsigned long long)tk.guest_calls, (unsigned long long)memo_hits, (unsigned long long)memo_misses,
            (unsigned long long)tk.runs, (unsigned long long)tk.run_objects, (unsigned long long)tk.run_calls,
            (unsigned long long)tk.run_faces, (unsigned long long)tk.run_alone, (unsigned long long)tk.per_face_objects);
    for (int i = 0; i < D_REASONS; i++)
        if (tk.declined[i]) fprintf(stderr, "[resident-world]   declined %llu: %s\n", (unsigned long long)tk.declined[i], decline_text[i]);
    if (tk.perf) {
        fprintf(stderr, "[resident-world]   last 1000 passes: computation %.3f ms/pass, drawing steps %.3f ms/pass (bridge stages included)\n",
                tk.predict_ns / 1000.0 / 1e6, tk.draw_ns / 1000.0 / 1e6);
        tk.predict_ns = tk.draw_ns = 0;
    }
}
