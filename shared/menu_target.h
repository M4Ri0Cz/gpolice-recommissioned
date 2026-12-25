#ifndef GP_MENU_TARGET_H
#define GP_MENU_TARGET_H

#include <stdint.h>

/* Orange menu sight. Drawing coordinates are centred in a 32-unit square.
 * The two games compile this drawing independently of their media archives. */
enum { GP_MENU_TARGET_SIZE = 512 };

static inline float gp_target_min(float a, float b) { return a < b ? a : b; }
static inline float gp_target_max(float a, float b) { return a > b ? a : b; }
static inline float gp_target_abs(float x) { return x < 0 ? -x : x; }
static inline float gp_target_clamp(float x) { return gp_target_min(1, gp_target_max(0, x)); }

/* Signed distance to the edges of an annulus, in drawing units near each edge. */
static inline float gp_target_band(float radius_squared, float inner, float outer) {
    return gp_target_max((inner * inner - radius_squared) / (2 * inner),
                         (radius_squared - outer * outer) / (2 * outer));
}

static inline void gp_menu_target_pixels(uint8_t *rgba) {
    const float step = 32.0f / GP_MENU_TARGET_SIZE;
    for (int row = 0; row < GP_MENU_TARGET_SIZE; ++row) {
        const float y = (row + 0.5f) * step - 16;
        for (int col = 0; col < GP_MENU_TARGET_SIZE; ++col, rgba += 4) {
            const float x = (col + 0.5f) * step - 16;
            const float r2 = x * x + y * y;
            const float side = gp_target_min(gp_target_abs(x), gp_target_abs(y));
            const float along = gp_target_max(gp_target_abs(x), gp_target_abs(y));

            /* Four enamel arc segments, separated by diagonal expansion cuts. */
            const float cut = 0.44f - (along - side) * 0.7071f;
            const float rim = gp_target_max(cut, gp_target_band(r2, 12.35f, 14.65f));
            const float crown = gp_target_max(cut, gp_target_band(r2, 12.8f, 14.16f));
            const float lip = gp_target_max(cut, gp_target_band(r2, 13.9f, 14.18f));
            /* The four tapered index marks stop short of the open centre. */
            const float tip = gp_target_max(8.55f - along, along - 15.7f);
            const float tick = gp_target_max(tip, side - (0.30f + (along - 8.55f) * 0.083f));
            const float sight = gp_target_band(r2, 2.35f, 3.42f);
            const float sight_face = gp_target_band(r2, 2.65f, 3.22f);
            const float edge = gp_target_min(gp_target_min(rim, tick), sight);
            const float face = gp_target_clamp(0.5f - gp_target_min(crown, sight_face) / step);
            const float light = gp_target_clamp(0.58f - (x + y) * 0.019f);
            const float bevel = gp_target_clamp(0.5f - lip / step) * light;
            const float index = gp_target_clamp(0.5f - tick / step);
            const float inlay = index * gp_target_clamp((10.95f - along) / step);
            const float enamel = gp_target_max(face, index);
            rgba[0] = (uint8_t)(105 + (125 + 23 * light) * enamel + 2 * inlay);
            rgba[1] = (uint8_t)(45 + (64 + 30 * light) * enamel + 46 * bevel + 81 * inlay);
            rgba[2] = (uint8_t)(12 + 11 * enamel + 41 * bevel + 132 * inlay);
            rgba[3] = (uint8_t)(255 * gp_target_clamp(0.5f - edge / step) + 0.5f);
        }
    }
}
#endif
