#ifndef GP_ENGINE_GEOMETRY_H
#define GP_ENGINE_GEOMETRY_H
#include "native_render.h"

/* A contiguous interval borrowed for a single decode. Both addresses
 * are in guest space, end exclusive. Out-of-range reads fail unchanged. */
typedef struct {
    const uint8_t *bytes;
    uint32_t first,end;
} gp_engine_scratch;
int gp_engine_scratch_read(void *context,uint32_t address,void *out,size_t size);

/* A checked reader of engine data, not an instruction/API decoder. Return 0
 * for absent/unmapped data. The fixture uses bounded byte arrays; the game
 * binding must supply the original resource/arena lifetime checks. */
typedef int (*gp_engine_read)(void *context,uint32_t address,void *out,size_t size);
typedef struct {
    gp_engine_read read;
    void *context;
    uint32_t palette; /* OEM active 256 x RGB6 palette. */
    int width,height,origin_x,origin_y,depth_bias;
    float near_depth,far_depth;
    float depth_scale; /* GPU only: model depth to common world/16; 0 means 1. */
} gp_engine_view;
#define GP_ENGINE_FACE_VERTICES 256
typedef struct {
    gp_render_vertex vertices[GP_ENGINE_FACE_VERTICES];
    uint32_t indices[(GP_ENGINE_FACE_VERTICES-2)*3];
    size_t vertex_count,index_count;
    unsigned palette_index; /* Plain linked faces retain their source colour slot. */
} gp_engine_face;

int gp_engine_decode_flat_face(const gp_engine_view *view,uint32_t face_address,
                              gp_engine_face *out,char *error,size_t error_size);
/* GPU-only paths write only the counted vertex and index spans on success
 * and leave projected world coordinates intact for viewport clipping. */
int gp_engine_decode_flat_face_for_gpu(const gp_engine_view *view,uint32_t face_address,
                                      gp_engine_face *out,char *error,size_t error_size);
int gp_engine_decode_textured_face(const gp_engine_view *view,uint32_t face_address,
                                  const uint8_t tint[4],gp_engine_face *out,
                                  char *error,size_t error_size);
/* Native GPU variant: preserve projected XY so clipping interpolates UV/depth.
 * The original decoder above retains the OEM output for differential tests. */
/* Optional clip UV identities, in exactly the submitted vertex order. */
int gp_engine_decode_lit_edges(const gp_engine_view *view,uint32_t address,const uint8_t tint[4],uint32_t *uv_keys,gp_engine_face *out,char *message,size_t size);
int gp_engine_decode_textured_face_for_gpu(const gp_engine_view *view,uint32_t face_address,
                                  const uint8_t tint[4],gp_engine_face *out,
                                  char *error,size_t error_size);
/* Explicitly begin/end this limited engine slice. Unimplemented registered
 * primitives abort while it is active; disabled mode retains the reference. */
int gp_native_engine_begin(const gp_engine_view *view,const float clear_rgb[3]);
int gp_native_engine_begin_phase(const gp_engine_view *view,const float clear_rgb[3],gp_render_phase phase);
int gp_native_engine_end(void);
/* Optional native UI submitted while the engine frame is still open. */
typedef int (*gp_engine_overlay)(const gp_render_info *info,gp_render_phase phase);
/* Completed-frame GL owner callback; scene ownership is already released. */
void gp_native_engine_after_frame(void (*callback)(void));
/* Called after each completed game-phase engine pass; for diagnostic surveys
 * (docs/FRAMERATE-REWRITES.md). One observer; NULL removes it. */
void gp_native_engine_game_pass_observer(void (*callback)(void));
void gp_native_engine_overlay(gp_engine_overlay overlay);
int gp_native_engine_flat_face(uint32_t face_address);
int gp_native_engine_textured_face(uint32_t face_address,uint32_t descriptor_address,int fullbright);
int gp_native_engine_flat_alpha(uint32_t face_address);
int gp_native_engine_textured_alpha(uint32_t face_address,uint32_t descriptor_address,int fullbright);
int gp_native_engine_sprite(uint32_t resource_handle,uint32_t source_x,uint32_t source_y,uint32_t source_width,uint32_t argument_stack);
int gp_native_engine_flagged_sprite(uint32_t resource_handle,uint32_t source_x,uint32_t source_y,uint32_t source_width,uint32_t argument_stack);
/* Fog colour comes from native scene state, not a legacy graphics state
 * stream. Until it is bound, a fogged primitive fails explicitly. */
void gp_native_engine_fog_colour(const uint8_t rgb[3]);
int gp_native_textured_variant_entry(uint32_t entry,uint32_t address);
void gp_native_engine_require_primitive(uint32_t entry);
int gp_native_engine_active(void);
int gp_native_engine_view(gp_engine_view *out);
/* A hook that may write a decoded textured face's corner colours before it is
 * drawn (surface shading's map light, src/render/surface_lamps.c). */
void gp_native_engine_face_colours(int (*hook)(uint32_t polygon,gp_render_vertex *vertices,unsigned count,const uint32_t *uv_keys));
float gp_native_engine_depth_scale(void);
int gp_native_engine_phase(gp_render_phase *out);

typedef struct {int x,y,width,height;} gp_engine_rect;
typedef struct {
    int source_x,source_y,source_width,source_height;
    int x,y,width,height;
    uint8_t rgba[4];
} gp_engine_sprite;
/* Direct submission for native UI modules. Preserves original opacity-enable
 * state and viewport clipping without constructing an emulated stack. */
/* While a native page owns this target, suppress its earlier OEM direct-quad draw. Zero releases it. */
void gp_native_engine_menu_cursor(uint32_t resource_handle);
int gp_native_engine_sprite_draw(uint32_t resource_handle,const gp_engine_sprite *sprite);
/* 49E9F0 source/destination cropping, directly in engine image coordinates. */
int gp_engine_decode_sprite(const gp_engine_sprite *sprite,const gp_engine_rect *viewport,
                           unsigned texture_width,unsigned texture_height,gp_engine_face *out,
                           char *error,size_t error_size);
/* 49C778: unscaled source rectangle; width/height and RGBA are derived from
 * source_width/source_height and original flags. Atlas rotation is absent
 * because the native texture owns the canonical, unrotated source image. */
int gp_engine_decode_flagged_sprite(const gp_engine_sprite *sprite,const gp_engine_rect *viewport,
                                   unsigned texture_width,unsigned texture_height,uint32_t flags,
                                   int alpha_enabled,gp_engine_face *out,char *error,size_t error_size);
/* Same49C778 primitive with original TEX storage flags. Bit1 means transposed
 * source storage; logical crop dimensions and caller orientation are composed
 * exactly as49C8E3..49CD84. Physical texture pixels remain unchanged. */
int gp_engine_decode_flagged_texture_sprite(const gp_engine_sprite *sprite,const gp_engine_rect *viewport,
                                   unsigned texture_width,unsigned texture_height,uint32_t texture_flags,
                                   uint32_t flags,int alpha_enabled,gp_engine_face *out,char *error,size_t error_size);
#endif
