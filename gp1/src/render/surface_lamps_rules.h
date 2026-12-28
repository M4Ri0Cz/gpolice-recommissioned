/* The map light's rules (surface shading stage 1, 20 December 2026;
 * docs/SURFACE-SHADING.md#lamps, docs/SHADERS-DESIGN.md#brief-1c).
 *
 * The engine's own integer arithmetic for choosing and weighing map lamps,
 * and the corner rules that spread that light over a face. Pure functions
 * with no guest memory, so the unit tests (tests/surface_lamps.c) check the
 * same code the game runs (src/render/surface_lamps.c).
 *
 * Engine routines reproduced:
 *   4C22E0  octagonal distance in 3-D            sl_oct3
 *   4C2334  octagonal distance in 2-D (x, z)     sl_oct2
 *   4C0084  three strongest, replacing the weakest slot (strictly greater)
 *   4BFDD8  the medium block's six strongest     (same replacement, six slots)
 *   4AB6F8  a lamp's flicker                      sl_flicker
 *   491F00  the light table's strength word       sl_word
 *   48A037  489434's light and shade loops for a type 1 light (sl_type1_term,
 *           sl_tint), as lit() in resident_world_draw.c reproduces them. */
#ifndef GP_SURFACE_LAMPS_RULES_H
#define GP_SURFACE_LAMPS_RULES_H
#include <stdint.h>
#include <math.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline int32_t sl_abs(int32_t v) { return v < 0 ? -v : v; }
/* 4C22E0: x and y first, then z. */
static inline int32_t sl_oct3(int32_t x, int32_t y, int32_t z) {
    const int32_t a = sl_abs(x), b = sl_abs(y), c = sl_abs(z);
    const int32_t e = a < b ? (a >> 1) + b : (b >> 1) + a;
    return e < c ? (e >> 1) + c : e + (c >> 1);
}
/* 4C2334: x and z. */
static inline int32_t sl_oct2(int32_t x, int32_t z) {
    const int32_t a = sl_abs(x), c = sl_abs(z);
    return a < c ? (a >> 1) + c : a + (c >> 1);
}
/* The falloff over L (R for ground tiles, 2R for pieces): ((L - d) << 8) / L
 * with x86 idiv (towards zero). Negative beyond L. */
static inline int32_t sl_falloff(int32_t d, int32_t L) {
    if (L <= 0) return 0;
    return (int32_t)(((int64_t)(L - d) * 256) / L);
}
/* A strength as the engine stores it: min(255, |L - d| << 8 / L), for a kept
 * lamp (falloff above 0); 0 otherwise. */
static inline int32_t sl_strength(int32_t d, int32_t L) {
    const int32_t s = sl_falloff(d, L);
    if (s <= 0) return 0;
    return s > 255 ? 255 : s;
}
/* 4AB6F8: s * f >> 14 with the engine's rounding, f the channel's factor. */
static inline int32_t sl_flicker(int32_t s, int16_t f) {
    const int32_t round = (int32_t)((uint32_t)s ^ (uint32_t)(int32_t)f) < 0 ? -0x2000 : 0x2000;
    return (int32_t)(((int64_t)s * f + round) >> 14);
}
/* 491F00: (min(s, 255) << 14) / 255. */
static inline int32_t sl_word(int32_t s) {
    if (s < 0) s = 0;
    if (s > 255) s = 255;
    return (s << 14) / 255;
}
/* RGB555 to the light table's bytes. */
static inline void sl_rgb(uint16_t c, uint8_t out[3]) {
    out[0] = (uint8_t)(((c >> 10) & 31) << 3);
    out[1] = (uint8_t)(((c >> 5) & 31) << 3);
    out[2] = (uint8_t)((c & 31) << 3);
}

/* 4C0084 / 4BFDD8: keep the n strongest by replacing the current weakest slot
 * when strictly greater and above 0; the weakest is the first minimum. The
 * slots start at INT32_MIN and index -1. falloff[i] is each item's raw
 * falloff. Writes each slot's item index (or -1). */
static inline void sl_choose(const int32_t *falloff, int count, int n, int *slot_item) {
    int32_t s[8];
    int cur = 0;
    for (int i = 0; i < n; i++) s[i] = INT32_MIN, slot_item[i] = -1;
    for (int k = 0; k < count; k++) {
        if (falloff[k] > s[cur] && falloff[k] > 0) {
            s[cur] = falloff[k], slot_item[cur] = k;
            int32_t m = INT32_MAX;
            for (int i = 0; i < n; i++) if (s[i] < m) m = s[i], cur = i;
        }
    }
}

typedef struct { int32_t x, y, z; uint16_t colour, radius; uint64_t key; } sl_lamp;

/* Narrow the preselected block list at the origin. Fine objects rank
 * all six in 3-D, including height even when two lamps share x and z.
 * Only a flat piece uses horizontal distance. Keep strict slot order. */
static inline int sl_choose_at(const sl_lamp *lamps, int count, int32_t x, int32_t y, int32_t z,
                               int tile, int flat, const sl_lamp **out, int32_t *s) {
    int32_t best[3] = { 0 };
    int m = 0, weak = 0;
    for (int k = 0; k < count; k++) {
        const sl_lamp *l = &lamps[k];
        const int32_t L = tile ? l->radius : 2 * (int32_t)l->radius;
        const int32_t d = flat ? sl_oct2(l->x - x, l->z - z) : sl_oct3(l->x - x, l->y - y, l->z - z);
        const int32_t f = sl_falloff(d, L);
        if (f <= best[weak]) continue;
        if (m < 3) m++;
        best[weak] = f;
        out[weak] = l;
        weak = 0;
        for (int i = 1; i < 3; i++) if (best[i] < best[weak]) weak = i;
    }

    for (int i = 0; i < m; i++) s[i] = best[i] > 255 ? 255 : best[i];
    return m;
}

/* The soft top: weights w = clamp(0.5 + (s - tau) / width, 0, 1) for the
 * lamps that reach (s > 0), with tau chosen so the weights add up to keep;
 * all weights 1 when keep or fewer lamps reach. s must be given in a fixed
 * order (the caller sorts by lamp identity) so that shared corners agree bit
 * for bit. Returns tau (or -INFINITY when every weight is 1). */
#define SL_SOFT_WIDTH 32.0
static inline double sl_soft_sum(const int32_t *s, int n, double tau, double width) {
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double w = 0.5 + ((double)s[i] - tau) / width;
        sum += w < 0 ? 0 : w > 1 ? 1 : w;
    }
    return sum;
}
static inline double sl_soft_weights(const int32_t *s, int n, int keep, double width, double *w) {
    int reach = 0;
    for (int i = 0; i < n; i++) reach += s[i] > 0;
    if (keep <= 0) { for (int i = 0; i < n; i++) w[i] = 0; return INFINITY; }
    if (reach <= keep) { for (int i = 0; i < n; i++) w[i] = s[i] > 0; return -INFINITY; }
    /* The sum falls piecewise linearly with tau; its corners are s +- width/2.
     * Find the two neighbouring corners around the target, then interpolate. */
    double corner[64];
    int nc = 0;
    for (int i = 0; i < n && nc < 64; i++) if (s[i] > 0) corner[nc++] = s[i] - width / 2, corner[nc++] = s[i] + width / 2;
    for (int i = 1; i < nc; i++) { double v = corner[i]; int j = i - 1; while (j >= 0 && corner[j] > v) corner[j + 1] = corner[j], j--; corner[j + 1] = v; }
    /* Lamps that do not reach take no weight: count them out of the sum. */
    int32_t r[32];
    int nr = 0;
    for (int i = 0; i < n && nr < 32; i++) if (s[i] > 0) r[nr++] = s[i];
    double lo = corner[0], hi = corner[nc - 1], tau = lo;
    for (int i = 0; i + 1 < nc; i++) {
        const double a = sl_soft_sum(r, nr, corner[i], width), b = sl_soft_sum(r, nr, corner[i + 1], width);
        if (a >= keep && b <= keep) {
            lo = corner[i], hi = corner[i + 1];
            tau = a == b ? lo : lo + (hi - lo) * (a - keep) / (a - b);
            break;
        }
    }
    for (int i = 0; i < n; i++) {
        if (s[i] <= 0) { w[i] = 0; continue; }
        const double v = 0.5 + ((double)s[i] - tau) / width;
        w[i] = v < 0 ? 0 : v > 1 ? 1 : v;
    }
    return tau;
}
/* A weighted strength as an integer the engine's arithmetic takes. */
static inline int32_t sl_weighted(int32_t s, double w) {
    if (w >= 1) return s;
    if (w <= 0) return 0;
    return (int32_t)lround((double)s * w);
}

/* The order a corner's pool is weighed in: by lamp identity, so that every
 * tile sharing the corner gets the same result whatever order it gathered
 * the lamps in. Sorts order[0..n) (indices into key). */
static inline void sl_order(const uint64_t *key, int n, int *order) {
    for (int i = 0; i < n; i++) order[i] = i;
    for (int i = 1; i < n; i++) {
        const int v = order[i];
        int j = i - 1;
        while (j >= 0 && key[order[j]] > key[v]) order[j + 1] = order[j], j--;
        order[j + 1] = v;
    }
}
/* A corner's weighted strengths: the soft top keep of the pool's strengths
 * (given in sl_order's order). */
#define SL_POOL 32
static inline void sl_corner_strengths(const int32_t *s, int n, int keep, int32_t *out) {
    double w[SL_POOL];
    if (n > SL_POOL) n = SL_POOL;
    sl_soft_weights(s, n, keep, SL_SOFT_WIDTH, w);
    for (int i = 0; i < n; i++) out[i] = sl_weighted(s[i], w[i]);
}

/* 489434's light loop for a type 1 light (a map lamp): the Q14 dot of the
 * face normal with the light's direction (as 4C2414 returns it, its low
 * word), then the strength word. Returns the light's term. */
static inline uint16_t sl_type1_term(uint32_t dot, int32_t word) {
    if ((int16_t)(uint16_t)dot < 0) return 0;
    int32_t d = (int16_t)(uint16_t)dot;
    if (d > 0x4000) d = 0x4000;
    const int32_t round = (int16_t)(uint16_t)((uint16_t)d ^ (uint16_t)word) < 0 ? -0x2000 : 0x2000;
    return (uint16_t)(((int32_t)(int16_t)(uint16_t)word * d + round) >> 14);
}
/* A map lamp's term at a corner: its strength there, flickered when its
 * channel is not 0 (factor from 57EDF0), as the light table's word. */
static inline uint16_t sl_lamp_term(int32_t s, int channel, int16_t factor, uint32_t dot) {
    if (channel) s = sl_flicker(s, factor);
    return sl_type1_term(dot, sl_word(s));
}
/* The shade loop: each light's term (faded when fade_on) times its colour,
 * summed and clamped per channel. */
typedef struct { uint16_t term; uint8_t rgb[3]; } sl_light_term;
static inline void sl_tint(const sl_light_term *t, int n, int fade_on, int32_t fade, uint8_t out[3]) {
    int32_t acc[3] = { 0, 0, 0 };
    for (int i = 0; i < n; i++) {
        uint16_t term = t[i].term;
        if (fade_on) term = (uint16_t)(((int32_t)(int16_t)term * fade) >> 14);
        for (int c = 0; c < 3; c++) {
            const int32_t colour = t[i].rgb[c];
            const int32_t round = (int16_t)(uint16_t)((uint16_t)colour ^ term) < 0 ? -0x2000 : 0x2000;
            acc[c] += (round + colour * (int32_t)(int16_t)term) >> 14;
        }
    }
    for (int c = 0; c < 3; c++) out[c] = (uint8_t)(acc[c] > 255 ? 255 : acc[c] < 0 ? 0 : acc[c]);
}

/* The ground lattice: a vertex within 128 units of a 4,096-unit lattice point
 * in x and z is evaluated at that point, its height rounded to 64 units. */
static inline int32_t sl_round_to(int32_t v, int32_t step) {
    const int32_t h = step / 2;
    return v >= 0 ? (v + h) / step * step : -((-v + h) / step * step);
}
static inline int sl_lattice(int32_t *x, int32_t *y, int32_t *z) {
    const int32_t lx = sl_round_to(*x, 4096), lz = sl_round_to(*z, 4096);
    if (sl_abs(*x - lx) <= 128 && sl_abs(*z - lz) <= 128) { *x = lx, *y = sl_round_to(*y, 64), *z = lz; return 1; }
    return 0;
}

/* Private ground comparison. The original mode leaves the engine's flat
 * draw alone. The middle mode keeps the same sixteen shared perimeter
 * vertices as smooth and mixes only the nine interior ones. */
enum sl_ground_mode { SL_GROUND_SMOOTH, SL_GROUND_MIDDLE, SL_GROUND_ORIGINAL };
static inline int sl_ground_interior(int snapped, int32_t dx, int32_t dz) {
    return snapped && dx >= -4096 && dx <= 4096 && dz >= -4096 && dz <= 4096;
}
static inline void sl_ground_midpoint(uint8_t rgb[3], const uint8_t flat[3]) {
    for (int c = 0; c < 3; ++c) rgb[c] = (uint8_t)((rgb[c] + flat[c] + 1) >> 1);
}

/* A clip vertex's colour: the corners' colours interpolated with the clip's
 * parameter t (0 at a, 1 at b), rounded. */
static inline void sl_clip_colour(const uint8_t a[3], const uint8_t b[3], double t, uint8_t out[3]) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    for (int c = 0; c < 3; c++) out[c] = (uint8_t)lround(a[c] + (b[c] - a[c]) * t);
}

#ifdef __cplusplus
}
#endif
#endif
