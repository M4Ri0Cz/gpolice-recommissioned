/* Unit tests for the map light's rules (surface shading stage 1, 20 December
 * 2026; docs/SHADERS-DESIGN.md#brief-1c, check 1): the centre test, the
 * origin test, shared corners bit-identical, the soft top three continuous,
 * and clip interpolation. src/render/surface_lamps_rules.h is the code the
 * game's src/render/surface_lamps.c runs. */
#undef NDEBUG
#include "surface_lamps_rules.h"
#include "relief_visibility.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

typedef sl_lamp lamp;

/* Straight down onto an upward face: 4C2414 of (0, -16384, 0) with (0, 16384, 0)
 * gives 0x4000 as the engine's ground does. */
static const uint32_t DOWN_DOT = 0x4000;

/* Today's flat tint of a tile: the engine's three (4C0084, tile rule, L = R)
 * at the centre, their words, the shade loop. */
static void today_tile(const lamp *l, int n, int32_t x, int32_t y, int32_t z, uint8_t out[3]) {
    int32_t f[16]; int slot[8];
    for (int i = 0; i < n; i++) f[i] = sl_falloff(sl_oct3(l[i].x - x, l[i].y - y, l[i].z - z), l[i].radius);
    sl_choose(f, n, 3, slot);
    sl_light_term t[3]; int m = 0;
    for (int i = 0; i < 3; i++) {
        if (slot[i] < 0) continue;
        const int32_t s = f[slot[i]] > 255 ? 255 : f[slot[i]];
        t[m].term = sl_type1_term(DOWN_DOT, sl_word(s));
        sl_rgb(l[slot[i]].colour, t[m].rgb);
        m++;
    }
    sl_tint(t, m, 0, 0x4000, out);
}
/* The corner rule: the pool in identity order, strengths at the corner,
 * the soft top three, the shade loop. */
static void corner(const lamp *l, int n, int32_t x, int32_t y, int32_t z, int keep, uint8_t out[3]) {
    uint64_t key[SL_POOL]; int order[SL_POOL]; int32_t s[SL_POOL], w[SL_POOL];
    for (int i = 0; i < n; i++) key[i] = l[i].key;
    sl_order(key, n, order);
    for (int i = 0; i < n; i++) {
        const lamp *p = &l[order[i]];
        s[i] = sl_strength(sl_oct3(p->x - x, p->y - y, p->z - z), p->radius);
    }
    sl_corner_strengths(s, n, keep, w);
    sl_light_term t[SL_POOL]; int m = 0;
    for (int i = 0; i < n; i++) {
        if (w[i] <= 0) continue;
        t[m].term = sl_lamp_term(w[i], 0, 0, DOWN_DOT);
        sl_rgb(l[order[i]].colour, t[m].rgb);
        m++;
    }
    sl_tint(t, m, 0, 0x4000, out);
}

static void centre_test(void) {
    /* A block's six, three of them well ahead of the rest at the tile centre. */
    const lamp six[6] = {
        { 2000, 3000, 1000, 0x7C00, 12000, 6 }, { -3000, 2500, -2000, 0x03E0, 11000, 2 }, { 4000, 2000, -4000, 0x001F, 13000, 4 },
        { 15000, 4000, 15000, 0x7FFF, 9000, 1 }, { -16000, 3000, 14000, 0x4210, 8000, 5 }, { 14000, 3500, -15000, 0x56B5, 7000, 3 },
    };
    uint8_t a[3], b[3];
    today_tile(six, 6, 0, 0, 0, a);
    corner(six, 6, 0, 0, 0, 3, b);
    printf("centre: today %u %u %u, corner rule %u %u %u\n", a[0], a[1], a[2], b[0], b[1], b[2]);
    assert(a[0] == b[0] && a[1] == b[1] && a[2] == b[2]);
    assert(a[0] == 156 && a[1] == 129 && a[2] == 115);
    /* Fewer than three reach: every weight is 1 and the tints still agree. */
    today_tile(six, 2, 0, 0, 0, a);
    corner(six, 2, 0, 0, 0, 3, b);
    assert(a[0] == b[0] && a[1] == b[1] && a[2] == b[2]);
}

static void origin_test(void) {
    /* A piece's three (L = 2R, 3-D) at its origin, with stored directions. */
    const lamp l[3] = { { 9000, 6000, 2000, 0x7C00, 9000, 1 }, { -7000, 4000, 5000, 0x03E0, 10000, 2 }, { 1000, 9000, -8000, 0x001F, 12000, 3 } };
    const int32_t ox = 300, oy = 1200, oz = -500;
    const uint32_t dots[3] = { 0x2D41, 0x1000, 0x3A00 };
    int32_t f[3]; int slot[8];
    for (int i = 0; i < 3; i++) f[i] = sl_falloff(sl_oct3(l[i].x - ox, l[i].y - oy, l[i].z - oz), 2 * l[i].radius);
    sl_choose(f, 3, 3, slot);
    sl_light_term today[3], here[3];
    for (int i = 0; i < 3; i++) {
        assert(slot[i] >= 0);
        const int k = slot[i];
        const int32_t stored = f[k] > 255 ? 255 : f[k];
        const int32_t at_origin = sl_strength(sl_oct3(l[k].x - ox, l[k].y - oy, l[k].z - oz), 2 * l[k].radius);
        assert(stored == at_origin);
        today[i].term = sl_type1_term(dots[k], sl_word(stored));
        here[i].term = sl_lamp_term(at_origin, 0, 0, dots[k]);
        sl_rgb(l[k].colour, today[i].rgb), sl_rgb(l[k].colour, here[i].rgb);
    }
    uint8_t a[3], b[3];
    sl_tint(today, 3, 1, 0x3000, a);
    sl_tint(here, 3, 1, 0x3000, b);
    assert(a[0] == 41 && a[1] == 20 && a[2] == 85);
    printf("origin: today %u %u %u, corner rule %u %u %u\n", a[0], a[1], a[2], b[0], b[1], b[2]);
    assert(a[0] == b[0] && a[1] == b[1] && a[2] == b[2]);
}

static void shared_corner_test(void) {
    /* Two tiles meet at a lattice point; each found its vertex about 29 units
     * from the other and gathered the pool in its own order. */
    lamp pool[8];
    srand(7);
    for (int i = 0; i < 8; i++)
        pool[i] = (lamp){ 8192 + rand() % 16000 - 8000, 3000 + rand() % 4000, -4096 + rand() % 16000 - 8000, (uint16_t)(rand() & 0x7FFF),
                          (uint16_t)(8000 + rand() % 8000), (uint64_t)(100 + i * 7) };
    lamp other[8];
    for (int i = 0; i < 8; i++) other[i] = pool[(i * 5 + 3) % 8];
    int32_t ax = 8192 + 17, ay = 2048 + 9, az = -4096 - 12, bx = 8192 - 12, by = 2048 - 20, bz = -4096 + 11;
    assert(sl_lattice(&ax, &ay, &az) && sl_lattice(&bx, &by, &bz));
    assert(ax == bx && ay == by && az == bz);
    uint8_t a[3], b[3];
    corner(pool, 8, ax, ay, az, 3, a);
    corner(other, 8, bx, by, bz, 3, b);
    printf("shared corner: %u %u %u and %u %u %u\n", a[0], a[1], a[2], b[0], b[1], b[2]);
    assert(a[0] == b[0] && a[1] == b[1] && a[2] == b[2]);
    assert(a[0] || a[1] || a[2]);   /* the lamps reach the corner */
    /* A vertex more than 128 units off the lattice keeps its own position. */
    int32_t x = 8192 + 129, y = -43, z = -128;
    assert(!sl_lattice(&x, &y, &z) && x == 8192 + 129 && y == -43 && z == -128);
    x--;
    assert(sl_lattice(&x, &y, &z) && x == 8192 && y == -64 && z == 0);
    int32_t tie[24], weighted[24];
    for (int i = 0; i < 24; i++) tie[i] = 160;
    sl_corner_strengths(tie, 24, 3, weighted);
    for (int i = 0; i < 24; i++) assert(weighted[i] == 20);
}

static void ground_mix_test(void) {
    int interior = 0, perimeter = 0;
    for (int x = -8192; x <= 8192; x += 4096) {
        for (int z = -8192; z <= 8192; z += 4096) {
            const int mix = sl_ground_interior(1, x, z);
            if (abs(x) == 8192 || abs(z) == 8192) {
                assert(!mix);
                ++perimeter;
            } else {
                assert(mix);
                ++interior;
            }
            assert(!sl_ground_interior(0, x, z));
        }
    }
    assert(interior == 9 && perimeter == 16);
    /* The two tiles have different tints but use the same shared edge. */
    for (int z = -8192; z <= 8192; z += 4096)
        assert(!sl_ground_interior(1, 8192, z) && !sl_ground_interior(1, -8192, z));
    const uint8_t flat[3] = {185, 213, 229};
    uint8_t corner_rgb[3] = {216, 241, 246};
    sl_ground_midpoint(corner_rgb, flat);
    assert(corner_rgb[0] == 201 && corner_rgb[1] == 227 && corner_rgb[2] == 238);
    for (int a = 0; a <= 255; ++a) for (int b = 0; b <= 255; ++b) {
        uint8_t rgb[3] = {(uint8_t)a, (uint8_t)b, 255};
        const uint8_t ref[3] = {(uint8_t)b, (uint8_t)a, 255};
        sl_ground_midpoint(rgb, ref);
        assert(rgb[0] == rgb[1] && rgb[2] == 255);
        assert(2 * rgb[0] >= a + b && 2 * rgb[0] <= a + b + 1);
    }
    puts("ground midpoint: 9 interior, 16 perimeter, all channel pairs passed");
}

static void soft_top_test(void) {
    /* Sweep one lamp's strength through another's in steps of 1: no colour
     * channel changes by more than 9 of 255 in one step. Colours are chosen
     * so that no channel saturates; the engine's hard top three jumps when
     * the swept lamp replaces the third. */
    int worst = 0, hard_worst = 0;
    uint8_t prev[3] = { 0 }, hard_prev[3] = { 0 };
    const uint8_t rgb[4][3] = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 }, { 128, 128, 128 } };
    for (int s = 40; s <= 200; s++) {
        const int32_t st[4] = { 150, 140, 100, s };
        int32_t w[4];
        sl_corner_strengths(st, 4, 3, w);
        sl_light_term t[4], h[4];
        int hn = 0;
        int32_t f[4]; int slot[8];
        for (int i = 0; i < 4; i++) { t[i].term = sl_lamp_term(w[i], 0, 0, DOWN_DOT), memcpy(t[i].rgb, rgb[i], 3); f[i] = st[i]; }
        sl_choose(f, 4, 3, slot);
        for (int i = 0; i < 3; i++) if (slot[i] >= 0) { h[hn].term = sl_lamp_term(st[slot[i]], 0, 0, DOWN_DOT); memcpy(h[hn].rgb, rgb[slot[i]], 3); hn++; }
        uint8_t c[3], hc[3];
        sl_tint(t, 4, 0, 0x4000, c);
        sl_tint(h, hn, 0, 0x4000, hc);
        for (int k = 0; k < 3; k++) assert(c[k] < 255);
        if (s > 40) for (int k = 0; k < 3; k++) {
            const int d = abs(c[k] - prev[k]), hd = abs(hc[k] - hard_prev[k]);
            if (d > worst) worst = d;
            if (hd > hard_worst) hard_worst = hd;
        }
        memcpy(prev, c, 3), memcpy(hard_prev, hc, 3);
        double sum = 0, wd[4];
        sl_soft_weights(st, 4, 3, SL_SOFT_WIDTH, wd);
        for (int i = 0; i < 4; i++) sum += wd[i];
        assert(fabs(sum - 3) < 1e-9);
    }
    printf("soft top three: largest change in one step %d of 255 (hard top three %d)\n", worst, hard_worst);
    assert(worst <= 9);
    /* Where the strongest three stand 32 or more above the rest, the soft
     * rule is the engine's. */
    const int32_t apart[5] = { 200, 180, 150, 100, 40 };
    int32_t w[5];
    sl_corner_strengths(apart, 5, 3, w);
    assert(w[0] == 200 && w[1] == 180 && w[2] == 150 && w[3] == 0 && w[4] == 0);
}

static void fine_choice_test(void) {
    const lamp six[] = {
        { 0, 15000, 0, 1, 8192, 1 }, { 1024, 0, 0, 2, 8192, 2 },
        { 0, 0, 2048, 3, 8192, 3 }, { 3072, 0, 0, 4, 8192, 4 },
        { 4096, 0, 0, 5, 8192, 5 }, { 0, 0, 5120, 6, 8192, 6 }
    };
    const lamp *picked[3];
    int32_t s[3];
    assert(sl_choose_at(six, 6, 0, 0, 0, 0, 0, picked, s) == 3);
    assert(picked[0] == six + 3 && picked[1] == six + 1 && picked[2] == six + 2);
    assert(s[0] == 208 && s[1] == 240 && s[2] == 224);
    assert(sl_choose_at(six, 6, 0, 0, 0, 0, 1, picked, s) == 3);
    assert(picked[0] == six && s[0] == 255);
    puts("fine objects: three of six in 3-D, flat exception passed");
}

static void clip_test(void) {
    const uint8_t a[3] = { 10, 200, 40 }, b[3] = { 250, 0, 41 };
    uint8_t c[3];
    sl_clip_colour(a, b, 0, c); assert(!memcmp(c, a, 3));
    sl_clip_colour(a, b, 1, c); assert(!memcmp(c, b, 3));
    sl_clip_colour(a, b, 0.5, c); assert(c[0] == 130 && c[1] == 100 && c[2] == 41);
    sl_clip_colour(a, b, 0.25, c); assert(c[0] == 70 && c[1] == 150 && c[2] == 40);
    /* Monotone along the edge. */
    uint8_t last = 10;
    for (int i = 0; i <= 100; i++) { sl_clip_colour(a, b, i / 100.0, c); assert(c[0] >= last); last = c[0]; }
    printf("clip interpolation: ok\n");
}

/* Shape tests use the same footprint, edge and corner functions as the bake. */
static void relief_test(void) {
    for (int centre=0;centre<=255;centre++) {
        assert(sr_strength(centre,centre)==centre);
        assert(sr_strength(0,centre)==0 && sr_strength(255,centre)==255);
        for (int i=1;i<=255;i++) {
            int v=sr_strength(i,centre);
            assert(v>=sr_strength(i-1,centre) && v<=255);
            if (i<centre) assert(v<=i);
            if (i>centre) assert(v>=i);
        }
    }
    sr_point points[]={{1,1},{-1,1},{1,-1},{0,0},{1,-1},{-1,-1},{-1,0}};
    sr_point hull[14], line[]={{0,0},{1,1},{2,2},{2,2}};
    assert(sr_hull(line,4,hull)==0);
    assert(sr_hull(points,2,hull)==0);
    int n=sr_hull(points,7,hull);
    assert(n==4);
    sr_edge edges[4];
    sr_edges(hull,n,edges);
    assert(sr_inside(edges,n,0,0)==1);
    assert(sr_inside(edges,n,0,1)==0);
    assert(sr_inside(edges,n,-3,1)==-2);
    assert(sr_base_distance(edges,n,0,0,8)==0);
    assert(sr_base_distance(edges,n,0,-3,8)==2);
    assert(sr_base_distance(edges,n,4,5,8)==5);
    assert(sr_base_distance(edges,n,-4,-5,4)==4);
    float radius=sr_contact_radius(16384);
    assert(sr_contact_radius(3000)==3000 && radius==6656);
    assert(sr_contact(0,radius)==189 && !sr_contact(radius,radius));
    for (int i=1;i<=radius;i++)
        assert(sr_contact(i,radius)<=sr_contact(i-1,radius));
    for (int c=0;c<=189;c++) for (int d=0;d<=184;d++) {
        int shade=sr_combine(c,d);
        assert(shade>=c && shade>=d && shade<=204);
        assert(c || shade==d);
        assert(d || shade==c);
        if (d) assert(shade>=sr_combine(c,d-1));
        if (c) assert(shade>=sr_combine(c-1,d));
    }
    assert(!sr_loss(0,0) && !sr_loss(0,1) && !sr_loss(.0001f,.0001f));
    assert(sr_loss(.5f,1)<sr_loss(.5f,.5f));
    assert(sr_loss(2,1)==sr_loss(1,1));
    for (int i=1;i<=1024;i++) {
        float a=(i-1)/256.f,b=i/256.f;
        assert(sr_loss(b,4)>=sr_loss(a,4));
        if (a>=.25f) assert(sr_loss(.25f,b)<=sr_loss(.25f,a));
        assert(sr_loss(b,b)>=sr_loss(a,a) && sr_loss(b,b)<=184);
    }
    /* A vertical wall at x=12 spans z=11..21. From L=(4,16) the
     * silhouette fans out. A half-height wall ends at x=20. */
    enum { side=32 };
    uint8_t mask[side*side];
    for (int height=4;height<=12;height+=4) for (int flip=0;flip<2;flip++) {
        memset(mask,0,sizeof mask);
        int x=flip?20:12;
        sr_vertex source={flip?28:4,16,8};
        sr_vertex a={x,11,0},b={x,21,0},c={x,21,height},d={x,11,height};
        sr_project(mask,side,source,(sr_vertex[]){a,b,c});
        sr_project(mask,side,source,(sr_vertex[]){a,c,d});
        for (int j=0;j<side;j++) for (int i=0;i<side;i++) {
            double receiver=(flip?31-i:i)+.5;
            double t=8./(receiver-4.);
            int hits=t>0&&t<1&&8.*(1.-t)<height&&fabs((j+.5-16.)*t)<5.;
            assert(mask[j*side+i]==hits);
        }
    }
    memset(mask,0,sizeof mask);
    sr_vertex tri[3]={{8,3,10},{8,20,10},{15,7,12}};
    sr_project(mask,side,(sr_vertex){0,0,8},tri);
    for (int i=0;i<side*side;i++) assert(!mask[i]);
    puts("relief: base distances, contrast, overlap, lamp fractions and 6144 analytic ray comparisons passed");

}

int main(void) {
    relief_test();
    centre_test();
    origin_test();
    fine_choice_test();
    shared_corner_test();
    ground_mix_test();
    soft_top_test();
    clip_test();
    puts("surface lamps: all tests passed");
    return 0;
}
