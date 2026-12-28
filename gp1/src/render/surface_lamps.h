/* The map light at every corner, surface shading element `lamps` (stage 1,
 * 20 December 2026; docs/SURFACE-SHADING.md#lamps). The engine lights each
 * ground tile and each piece with its three strongest map lamps, one flat
 * tint per face. This element keeps those lamps (and the engine's lists they
 * come from) and works the light out at each corner instead, so it changes
 * across a face; the faces are drawn smooth. It runs on every renderer: the
 * corners reach the draw as vertex colours.
 *
 * Entry points:
 *   - gp_surface_lamps_ground: a ground tile's corners, from the resident
 *     path's lit() (resident_world_draw.c);
 *   - gp_surface_lamps_face: a piece's face at 489434's entry, native or
 *     lifted (model_oracle.c); the colours wait in the side channel;
 *   - gp_surface_lamps_take: the bridge's textured face takes them
 *     (engine_bridge.c), whichever routine handed it over.
 * Off (GP_SURFACE unset, off or without lamps, or the alternation's off
 * frames), every entry returns at once and nothing changes. */
#ifndef GP_SURFACE_LAMPS_H
#define GP_SURFACE_LAMPS_H
#include <stdint.h>
#include "native_render.h"

#ifdef __cplusplus
extern "C" {
#endif

/* [Graphics] GroundLighting only gates the ground part of the preview.
 * Applying a setting must never initialise or enable the element. */
void gp_surface_lamps_ground_enabled(int enabled);

/* The light entries of a draw as lit() sees them: each entry's term before
 * the fade (what lit() leaves in rw_tint.dot), for the moving lights that
 * are applied flat. */
typedef struct {
    uint32_t lights, count;   /* the 15-byte light table and its length */
    uint32_t normal;          /* the face normal (int16 x, y, z) */
    uint8_t f50;              /* [53E050]: & 4 fades the terms */
    uint16_t fade_word;
    const uint32_t *flat_terms; /* lit()'s term per entry, before the fade */
    const uint8_t *flat_rgb; /* lit()'s final RGB, or NULL to recover it from flat_terms */
} gp_surface_lamps_draw;

/* predict() holds the centre, matrix and light table fixed across this
 * one object. Call once before the first eligible resident face. */
void gp_surface_lamps_tile_begin(uint32_t lights, uint32_t count);
/* A ground tile's face of n corners (vertex records, 32 bytes each, in corner
 * order): writes each corner's colour and returns 1, or returns 0 to keep the
 * flat tint (the reason is counted). */
int gp_surface_lamps_ground(unsigned face, const gp_surface_lamps_draw *draw, const uint8_t *const *records, unsigned n,
                            uint8_t rgb[][3]);
/* At 489434's entry: works out the face's corner colours into the side
 * channel when the face is a lit piece face this element covers. */
void gp_surface_lamps_face(void);
/* A nonzero ready test covers the duration of one resident prediction. */
int gp_surface_lamps_piece_ready(void);
int gp_surface_lamps_piece(uint32_t polygon, uint32_t n, uint32_t face_id, uint32_t normal,
                           uint8_t f50, uint16_t fade_word, uint32_t lights, uint32_t count, uint8_t rgb[][3]);
/* The bridge's textured face: when the side channel holds the colours of the
 * polygon at `polygon` with n corners, writes them over the vertices' RGB
 * (alpha kept), clears the channel and marks the draws that follow as faces
 * with corner colours (gp_render_surface_corners). Returns 1 when it wrote.
 * Called with no vertices once that face is submitted: ends the mark. */
int gp_surface_lamps_take(uint32_t polygon, gp_render_vertex *vertices, unsigned n, const uint32_t *uv_keys);

#ifdef __cplusplus
}
#endif
#endif
