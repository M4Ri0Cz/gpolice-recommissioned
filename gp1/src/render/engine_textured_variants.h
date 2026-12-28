#ifndef GP_ENGINE_TEXTURED_VARIANTS_H
#define GP_ENGINE_TEXTURED_VARIANTS_H
#include "engine_geometry.h"

/* OEM 499138/499608 use indexed projected vertices and per-corner 16-bit UVs.
 * 49B5E4/49B5F4 pass a fixed/variable opacity into shared 49BC80. This
 * decoder handles only original geometry; material state is resolved by the
 * native adapter from the active texture and original engine state. */
typedef struct {
    gp_engine_face face;
    uint32_t resource_handle;
    uint32_t legacy_texture_binding;
    uint32_t texture_record_address;
    uint32_t texture_state_address;
    uint8_t opacity;
    int fullbright;
} gp_engine_textured_variant;
/* One face of a resident run (Rewrite 3, 12 December 2026;
 * docs/GPU-RESIDENT-GEOMETRY.md#resident-runs): its fan corners (0, i+1, i+2)
 * and the fade word 53E070 holds when its callback runs. A run has at most
 * GP_ENGINE_RUN_FACES faces, the faces a city shape may hold (64 until
 * 22 December 2026). */
enum { GP_ENGINE_RUN_FACES=160 };
typedef struct {
    const gp_render_vertex *vertices;
    uint32_t count;
    uint16_t fade_word;
} gp_engine_run_face;
int gp_engine_textured_corner(const gp_engine_view *view,const uint8_t record[32],uint16_t u,uint16_t v,
                              const uint8_t colour[4],gp_render_vertex *out);

int gp_engine_decode_textured_variant(const gp_engine_view *view,uint32_t entry,
    uint32_t face_address,gp_engine_textured_variant *out,
    char *error,size_t error_size);
/* Direct GPU presentation retains offscreen projected XY so clipping
 * interpolates the source UV/depth at the viewport edge. The exact OEM
 * decoder above remains available for original-code comparison. Only the
 * counted vertex/index spans are written; unused array capacity is preserved.
 * A rejected packet leaves the entire output unchanged. */
int gp_engine_decode_textured_variant_for_gpu(const gp_engine_view *view,uint32_t entry,
    uint32_t face_address,gp_engine_textured_variant *out,
    char *error,size_t error_size);
/* Rewrite 3 stage A2 (11 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#stage-a2):
 * the decoder above for the GPU, with every word read straight from guest
 * memory at guest + VA instead of through view->read. For the faces the native
 * face routine 489434 hands over, whose polygon, corner arrays, vertex records
 * and texture object the lifted face loops have just read or written. Returns 1
 * with exactly the result gp_engine_decode_textured_variant_for_gpu gives, or 0
 * where that call would fail or this one cannot vouch for it; the caller then
 * runs the checked decoder, which rejects with its own message. On 0 the
 * counted spans of out may have been written. */
int gp_engine_decode_textured_variant_direct(const gp_engine_view *view,const uint8_t *guest,uint32_t entry,
    uint32_t face_address,gp_engine_textured_variant *out);
#endif
