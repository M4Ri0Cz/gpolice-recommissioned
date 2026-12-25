/* Mathematical oracle for signed object projection. Keep division and the
 * historical wrap model here, outside the player's setup loop. */
#include "projection_range.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t magnitude(int32_t t)
{
    return (uint32_t)llabs((long long)t);
}

static int64_t floor_shift(int64_t n, unsigned s)
{
    int64_t d = INT64_C(1) << s;
    return n / d - (n % d < 0);
}

static void boundary(int32_t f, int32_t t, int64_t limit)
{
    unsigned shift = 0;
    int32_t value = t;
    for (;;) {
        int safe = gp_object_projection_safe(magnitude(value), (uint16_t)f);
        assert(safe == (magnitude(value) <= limit));
        if (safe) break;
        assert(++shift <= 17);
        value = (int32_t)floor_shift(t, shift);
    }
    int64_t product = (int64_t)value * f;
    assert(llabs(product) <= INT32_MAX);
    for (int v = INT16_MIN; v <= INT16_MAX; v += 65535) {
        int64_t sum = product + floor_shift((int64_t)v * f, shift);
        assert(llabs(sum) <= INT32_MAX);
    }
}

static int64_t project(int32_t t, int f, int v, int depth, int guarded)
{
    unsigned shift = 0;
    while (guarded ? !gp_object_projection_safe(magnitude(t), (uint16_t)f)
                   : magnitude(t) > 6500000u) {
        t = (int32_t)floor_shift(t, 1);
        ++shift;
    }
    int64_t n = (int64_t)t * f + floor_shift((int64_t)v * f, shift);
    if (guarded) assert(llabs(n) <= INT32_MAX);
    /* Model the old wrapped numerator without overflowing a signed C type. */
    uint32_t bits = (uint32_t)n;
    n = bits <= INT32_MAX ? bits : (int64_t)bits - (INT64_C(1) << 32);
    int64_t divisor = floor_shift(depth, shift);
    return divisor ? floor_shift(n / divisor, 1) : 0;
}

int main(void)
{
    for (int32_t f = INT16_MIN; f <= INT16_MAX; ++f) {
        int64_t limit = f ? INT32_MAX / llabs(f) - 32768 : 6500000;
        if (limit > 6500000) limit = 6500000;
        for (int sign = -1; sign <= 1; sign += 2) {
            for (int delta = -1; delta <= 1; ++delta)
                boundary(f, sign * (int32_t)(limit + delta), limit);
            boundary(f, sign * 6500000, limit);
            boundary(f, sign * 6500001, limit);
        }
        boundary(f, 0, limit);
        boundary(f, INT32_MAX, limit);
        boundary(f, INT32_MIN, limit);
    }
    static const struct { int t, f, v, depth, old, corrected; } examples[] = {
        {1119671, 1919, -1869, 2242926, 478, 478},
        {1119671, 1919, 1868, 2242926, -478, 479},
        {-557919, 3839, -2077, 645856, 1660, -1664},
        {-557919, 3839, 901, 645856, -1655, -1655},
        {-557919, 3839, 1815, 646153, -1652, -1652},
        {-557919, 3839, -1163, 646153, -1661, -1661},
        {-559395, 3839, -2140, 584868, 1828, -1843},
        {1100001, 1919, 0, 2198856, 480, 479},
        {1, -32768, -32768, 0, 0, 0},
    };
    for (unsigned i = 0; i < sizeof examples / sizeof *examples; ++i) {
        int t = examples[i].t, f = examples[i].f, v = examples[i].v, d = examples[i].depth;
        assert(project(t, f, v, d, 0) == examples[i].old);
        assert(project(t, f, v, d, 1) == examples[i].corrected);
    }
    puts("Projection boundaries passed for every signed word and both translation signs.");
}
