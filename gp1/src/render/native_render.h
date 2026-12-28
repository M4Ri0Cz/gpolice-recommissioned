#ifndef GP_NATIVE_RENDER_H
#define GP_NATIVE_RENDER_H
#include <stddef.h>
#include <stdint.h>
#include "../../../shared/crt_presentation.h"
#include "haze_model.h"

typedef enum { GP_RENDER_GAME, GP_RENDER_FRONTEND } gp_render_phase;
typedef enum { GP_RENDER_OPAQUE, GP_RENDER_CUTOUT, GP_RENDER_BLEND,
               GP_RENDER_ADDITIVE, GP_RENDER_UI } gp_render_class;
/* Native blend and depth state is explicit. The engine adapter must resolve
 * inherited original state before draw; texture flags alone are insufficient. */
/* GP_BLEND_MODULATE2X (GL_DST_COLOR, GL_SRC_COLOR) doubles the product of the
 * source and the scene colour: a source of 128 leaves the scene as it is. Only
 * the surface marks' soot draws with it (docs/WEAPON-EFFECTS.md#marks). */
typedef enum { GP_BLEND_OFF, GP_BLEND_ALPHA, GP_BLEND_ONE_ONE,
               GP_BLEND_ALPHA_ONE, GP_BLEND_MODULATE2X } gp_render_blend_mode;
typedef struct {
    gp_render_blend_mode blend;
    int depth_test,depth_write,cutout;
    int flat_shading,affine_texture;
    int surface_decal; /* Constant depth-rounding offset for an overlay on a receiver. */
    float hud_width,hud_height; /* Analytic phosphor primitive extent; zero disables. */
    float hud_axis_x,hud_axis_y; /* Unit direction of the primitive's first axis, in logical pixels. */
    float emission_gain; /* Explicit source-classified plain face; never inferred from brightness. */
    float ui_emission_gain; /* Explicit HUD/menu primitive; zero excludes. */
    int world_haze; /* Transparent projected world draw; never HUD/cockpit. */
    int dome_lattice; /* Additive dome-lattice panel, raised in the dome scope (gp_render_dome_scope). */
    int lamp_surface; /* Only set by the relief trial. 1 ground, 2 building piece. */
    int glare_engine; /* A craft engine jet's hot layer: its glare has its own rectangle (bloom_pass.inc, 21 December 2026). */
} gp_render_material;
typedef enum { GP_RENDER_NEAREST, GP_RENDER_BILINEAR, GP_RENDER_CRISP, GP_RENDER_SHARP_BILINEAR } gp_render_filter;
typedef enum { GP_RENDER_ASPECT_AUTO, GP_RENDER_ASPECT_4_3,
               GP_RENDER_ASPECT_16_10, GP_RENDER_ASPECT_16_9 } gp_render_aspect;
typedef struct {
    unsigned msaa; /* 0, 2 or 4; frontend is always single-sampled. */
    int vsync;
    gp_render_filter filter;
    unsigned anisotropy;
    int mipmaps;
    int smaa; /* Official SMAA1x, gameplay only; mutually exclusive with MSAA. */
    gp_render_aspect aspect; /* Gameplay viewport ratio; AUTO uses drawable ratio. */
    unsigned shadow_softness; /* Physical pixel radius, 0=hard, 1..512=GPU feather. */
    unsigned bloom_strength; /* 0 disables; 1..100 selective world and interface glow. */
} gp_render_options;
/* Coordinates are directly supplied by the engine, not D3D vertices or
 * execute buffers. Screen X/Y use top-left logical pixels; depth is 0..1;
 * reciprocal_w retains perspective-correct UV interpolation. */
typedef struct {
    float x, y, depth, reciprocal_w;
    float u, v;
    uint8_t rgba[4];
} gp_render_vertex;
typedef struct {
    int drawable_width, drawable_height;
    int x, y, width, height, logical_width, logical_height;
    unsigned samples;
    uint64_t submitted_frames, presented_frames;
    uint64_t submitted_packets; /* Validated logical draw packets. */
    uint64_t draw_calls; /* Actual GL draw submissions after gameplay batching. */
    uint64_t triangles;
    uint64_t smoke_runs, smoke_draws; /* Ordered single-sample groups and source draws. */
    uint64_t smoke_edge_replays; /* MSAA draws restricted to sample/primitive edges. */
    uint64_t shadow_casters, shadow_groups, shadow_batches; /* Stencil casters drawn, screen-disjoint groups, batch calls. */
    uint64_t frontend_reused_frames; /* Identical native command streams; swaps still counted separately. */
    uint64_t frontend_skipped_presentations; /* Exact repeats; bounded idle refresh. */
    uint64_t last_present_ns; /* Monotonic SDL ticks, millisecond resolution; window-system submission, not scanout. */
    gp_render_phase last_present_phase; /* Valid only once presented_frames is nonzero. */
    char vendor[128], renderer[256], version[128];
} gp_render_info;

/* Configure before SDL creates its GL window. Screen owns the SDL window;
 * this module owns the context, frame targets, shaders and texture objects. */
int gp_render_is_legacy(void);
int gp_render_msaa_supported(int samples);
float gp_render_max_anisotropy(void);
int gp_render_scene_shaders(void);
/* Atmospheric haze and radial fade fit the fragment shader limit. */
int gp_render_atmosphere_shaders(void);
void gp_render_legacy_effects_configure(int enabled);
int gp_render_legacy_effects_available(void);
/* Request a stencil buffer for the legacy window: cockpit shadows at
 * Shadows Medium and above (docs/SHADOWS.md#cockpit-shadows). Before the window. */
void gp_render_legacy_stencil_configure(int enabled);
void gp_render_legacy_configure(int enabled);
void gp_render_version_configure(int version);
void gp_render_version_reporter(void (*report)(const char*));
int gp_render_configure(const gp_render_options *options);
/* GL owner, between frames. Validates capabilities before applying. */
int gp_render_update(const gp_render_options *options);
void *gp_render_window(void);
int gp_render_crt_configure(int enabled,const char *asset_path);
int gp_render_crt_select(int enabled);
void gp_render_menu_controls(int blocked);
int gp_render_crt_enabled(void);
/* 1 after the monitor pack failed to load and the CRT was turned off. */
int gp_render_crt_asset_failed(void);
void gp_render_crt_content(gp_crt_mode mode);
int gp_render_crt_map_pointer(int x,int y,int *gx,int *gy);
/* Presentation-only, outside the CRT; reset at every scene begin. */
void gp_render_screen_label(const char *label);
/* After SDL_InitSubSystem(SDL_INIT_VIDEO), before SDL_CreateWindow. All
 * requested attributes are checked, and open verifies the actual core profile. */
int gp_render_prepare_window(void);
int gp_render_open(void *sdl_window);
void gp_render_close(void);
void gp_render_present(void);
/* Optional observer of every presented swap (the T43 benchmark frame log,
 * src/bench_input.c). Times are SDL performance-counter ticks: `ready` when
 * the frame was ready to present, `swap_begin` after any presentation
 * throttle, `swap_end` after SDL_GL_SwapWindow returned (and, when the
 * game thread owns the context, after the GPU frame limit's wait,
 * docs/RENDER-THREAD.md#gpu-frame-limit). Runs on the
 * presenting thread; NULL removes it. */
typedef struct {
    gp_render_phase phase;
    int startup; /* a black boot frame before the original intro sequence */
    uint64_t ready,swap_begin,swap_end;
    /* When the previously presented frame's swap returned, on the thread that
     * swapped it: the render thread's when it owns the context
     * (docs/RENDER-THREAD.md#latency), otherwise the previous swap_end.
     * Zero when unknown. */
    uint64_t shown_previous;
} gp_render_present_sample;
/* Register before creating the GL thread. Output composition happens on
 * the context owner, after the final blit and before the swap. */
void gp_render_output_hook(void (*draw)(int,int),int (*refresh)(void));
void gp_render_present_hook(void (*hook)(const gp_render_present_sample *sample));
/* Frame parts for the benchmark frame log (GP_FRAME_PARTS=off|cpu|finish,
 * docs/FRAME-PARTS.md). CPU ticks spent in each part since the previous
 * presented frame. Each part excludes renderer submission (DRAW) made inside
 * it, so the parts never overlap. GPU is the glFinish wait before presenting,
 * recorded only in finish mode. Everything else in the frame is the original
 * engine's own work. */
typedef enum {
    GP_PART_BEGIN, GP_PART_BRIDGE, GP_PART_DRAW, GP_PART_SHADOWS, GP_PART_OVERLAY, GP_PART_GPU, GP_PART_COUNT
} gp_render_part;
typedef struct { uint64_t start, draw; } gp_render_part_span;
int gp_render_parts_mode(void); /* 0 off, 1 cpu, 2 finish */
gp_render_part_span gp_render_part_open(void);
void gp_render_part_close(gp_render_part part,gp_render_part_span span);
/* Copies the ticks of the frame being presented, from the present hook. */
void gp_render_parts_last(uint64_t ticks[GP_PART_COUNT]);
/* Estimated time the presented frame's part samples spent reading the clock. */
double gp_render_parts_clock_ms(void);
/* One-shot boot presentation: only movie-owned frames may reach the window
 * until the original intro sequence finishes (including its skip paths). */
void gp_render_startup(int pending);
void gp_render_startup_movie(int active);
const char *gp_render_error(void);
int gp_render_get_info(gp_render_info *out);
int gp_render_begin(gp_render_phase phase, int logical_width, int logical_height,
                    const float clear_rgb[3]);
int gp_render_end(void);
int gp_render_haze_set(const gp_haze_frame *frame);
int gp_render_haze_active(void);
int gp_render_haze_world_pending(void);
void gp_render_haze_original(int enabled);
void gp_render_haze_legacy_overlay(int active);
int gp_render_haze_opaque_end(void);
/* Hold blended, depth-tested world packets until the complete stencil pass.
 * End replays them in submission order; geometry/material data are owned copies. */
int gp_render_bloom_active(void);
/* Session switch, independent of configured strength. No GL calls/input polling. */
void gp_render_bloom_shortcut(int scancode,int (*extra)(void));
typedef struct {
    int32_t position[3];
    int16_t basis[9];
    int origin_x,origin_y,focal_x,focal_y;
    float near_z,far_z;
    uint32_t time_ms,mission,player;
    int32_t health;
    /* The player's craft: its world position, model basis (16384 is 1) and
     * mesh bounds about that position in its own axes (craft_high[0] <=
     * craft_low[0] when unknown). The flight blur keeps the craft sharp and
     * measures speed from it. */
    int32_t craft[3];
    int16_t craft_basis[9],craft_low[3],craft_high[3];
} gp_shutter_pose;
void gp_render_film_probe(const double *(*focus)(void));
int gp_render_film_visibility(void);
void gp_render_shutter_enable(int enabled);
/* [Graphics] BlurIntensity, 10..100: the Remastered trails' length in percent
 * of the longest (100 doubles the 10 December 2026 blur). */
void gp_render_shutter_intensity(int percent);
/* Distant-ground composites for known coarse ground textures (GroundDetail). */
void gp_render_ground_textures(int enabled);
int gp_render_shutter_enabled(void);
void gp_render_shutter_pose(const gp_shutter_pose *pose);
void gp_render_bloom_set_enabled(int enabled);
int gp_render_bloom_world_end(void);
/* Remastered effects at the medium level (docs/WEAPON-EFFECTS.md#glare and
 * #cast-light). Neither exists on the legacy renderer, where the level is low.
 *
 * Glare: while enabled, a plain world material may carry an emission gain up
 * to GP_RENDER_EMISSION_MAX, and the part of the emission above what ordinary
 * emitters write feeds a second, wide halo. Disabled, nothing changes.
 *
 * Cast light: after the opaque world and its haze, multiply the colour already
 * drawn by one plus the light that reaches each surface. Positions are in the
 * engine's camera space as the effect module projects them; axis turns each
 * camera axis into world units, in which radius is given. rgb is the light's
 * colour times its strength. Returns 1 when there was nothing to do. */
#define GP_RENDER_EMISSION_MAX 8.f
#define GP_RENDER_FX_GLARE_GAIN 3.f /* emission gain of a hot effect layer at medium */
enum { GP_RENDER_FX_LIGHTS=16 };
typedef struct { float position[3],radius,rgb[3]; } gp_render_fx_light;
typedef struct { float origin_x,origin_y,focal_x,focal_y,near_z,far_z,axis[3]; } gp_render_fx_view;
void gp_render_fx_glare_enable(int enabled);
/* The threshold of the craft engine jets' own glare pass (bloom_pass.inc; weapon_fx.c sets its
 * ENGINE_GLARE_CUT when the effects are configured, 21 December 2026, verdict 3). The weapons' pass keeps its own. */
void gp_render_fx_engine_glare_cut(float cut);
void gp_render_fx_lights_enable(int enabled);
int gp_render_fx_lights_available(void);
int gp_render_fx_lights(const gp_render_fx_view *view,const gp_render_fx_light *lights,unsigned count);
/* Optional R8 mask follows the original texture UVs; NULL means full image. */
int gp_render_texture_emission(uint32_t handle,float gain,const uint8_t *mask,size_t bytes);
/* Surface class (shared/surface_shading.h) of a newly registered texture, from
 * src/render/surface_catalog.h; ignored by the legacy renderer (docs/SURFACE-SHADING.md). */
int gp_render_texture_surface(uint32_t handle,int surface_class);
/* GP_SURFACE_TIMERS=1: the next available GPU time of a game frame's world drawing, in ms.
 * Returns 1 with a new result, 0 without one since the last call, -1 when the timers are off. */
int gp_render_world_gpu_ms(double *ms);
/* Surface shading, stage 1 (docs/SURFACE-SHADING.md). The Effects level the
 * options apply (0 original, 1 low, 2 medium), taking effect at the next
 * frame. GP_SURFACE_ALTERNATE: its number of game frames (0 unset), the
 * state of the frame being drawn or just presented and the state of the
 * frame that issued the last world_gpu_ms result (1 on, 0 off, -1 when the
 * switch is unset). gp_render_surface_lamps: the map light's CPU path runs
 * in this frame (src/render/surface_lamps.c). */
void gp_render_surface_level(int level);
/* The game clock in milliseconds, once a game frame: it stops on pause, and the dome pulse with it. */
void gp_render_surface_clock(uint32_t ms);
int gp_render_surface_alternate_frames(void);
int gp_render_surface_state(void);
int gp_render_world_gpu_state(void);
/* Game presentation number that issued the last complete timer result. */
uint64_t gp_render_world_gpu_frame(void);
int gp_render_surface_lamps(void);
uint64_t gp_render_surface_frame(void);
/* The world draws that follow are faces the map light gave corner colours:
 * they ignore the flat-shading request (other world faces keep it). */
void gp_render_surface_corners(int on);
int gp_render_surface_relief(void);
unsigned gp_render_surface_generation(void);
void gp_render_surface_mask(const uint8_t *pixels,int width,int height,int x,int z,int pitch);
/* Separate reviewed interface source; never enables world emission. */
int gp_render_texture_ui_emission(uint32_t handle,float gain);
int gp_render_world_effects_begin(void);
int gp_render_world_effects_end(void);
int gp_render_draw(gp_render_class draw_class, uint32_t texture,
                   const gp_render_vertex *vertices, size_t vertex_count,
                   const uint32_t *indices, size_t index_count);
int gp_render_draw_fog(gp_render_class draw_class,uint32_t texture,
                       const gp_render_vertex *vertices,size_t vertex_count,
                       const uint32_t *indices,size_t index_count,
                       float visibility,const uint8_t fog_rgb[3]);
int gp_render_draw_material(const gp_render_material *material,uint32_t texture,
                            const gp_render_vertex *vertices,size_t vertex_count,
                            const uint32_t *indices,size_t index_count,
                            float visibility,const uint8_t fog_rgb[3]);
/* A run of fan faces (corners 0, i+1, i+2) that share one material, texture,
 * visibility and fog, in face order (Rewrite 3 resident runs, 12 December
 * 2026; docs/GPU-RESIDENT-GEOMETRY.md#resident-runs). The result is the same
 * as one gp_render_draw_material call per face, packet for packet: the same
 * validation, haze coverage, batching and counts. Each face has 3 to 8
 * corners. */
typedef struct { const gp_render_vertex *vertices; size_t count; } gp_render_fan;
int gp_render_draw_fans(const gp_render_material *material,uint32_t texture,
                        const gp_render_fan *fans,size_t fan_count,
                        float visibility,const uint8_t fog_rgb[3]);
/* Scoped native enhancement: still validates complete packets, but omits GL
 * submission while the caller's original shape queue processes one selected
 * player shadow. Reset before submitting the replacement geometry. */
void gp_render_suppress_draws(int enabled);
/* Scoped original projection fade. Multiplies vertex alpha; 1 restores OEM state. */
void gp_render_draw_opacity(float opacity);
unsigned gp_render_suppressed_draws(void);
/* Shows each validated packet that suppression holds back to one observer.
 * A measurement aid: the weapon effects trace uses it to report the size,
 * blend, visibility and fog the engine gave the shape being replaced
 * (docs/WEAPON-EFFECTS.md#diagnostics). NULL removes it; nothing is drawn. */
typedef void (*gp_render_suppressed_observer)(const gp_render_material *material,const gp_render_vertex *vertices,
                                               size_t vertex_count,float visibility,const uint8_t fog_rgb[3]);
void gp_render_observe_suppressed(gp_render_suppressed_observer observer);
/* Independent pairs of logical-pixel endpoints. Uses native OpenGL width-1
 * diamond-exit rasterization (final endpoint excluded). Endpoints scale with
 * the viewport; line width is one physical drawable pixel.
 * RGBA interpolates across each segment; draw class controls depth/alpha as
 * for triangles. No legacy AA quad or hidden coordinate shift is generated. */
int gp_render_lines_material(const gp_render_material *material,const gp_render_vertex *vertices,size_t count);
int gp_render_lines(gp_render_class draw_class,const gp_render_vertex *vertices,size_t vertex_count);
/* Input is original/canonical image pixels, never a rendered 3D framebuffer.
 * Texture 0 denotes an untextured primitive. Pixels use top-to-bottom RGBA8. */
/* Fixed UI sampling keeps small overlay art smooth across graphics presets. */
enum { GP_SAMPLE_WORLD, GP_SAMPLE_NEAREST, GP_SAMPLE_UI_TRILINEAR, GP_SAMPLE_UI_LINEAR };
uint32_t gp_render_texture_rgba(int width, int height, const uint8_t *pixels,
                              size_t bytes, int sampling);
/* Update the same source image allocation without changing its handle. */
int gp_render_texture_update_rgba(uint32_t texture,int width,int height,const uint8_t *pixels,size_t bytes);
int gp_render_texture_release(uint32_t texture);
/* The size in texels a texture was registered with; 0 for an unknown handle. */
int gp_render_texture_size(uint32_t texture,int *width,int *height);
/* An atlas with explicit mip levels (the surface marks, docs/WEAPON-EFFECTS.md#marks):
 * size x size RGBA8 (a power of two), `levels` levels each cleared to `fill`,
 * sampled with the world textures' filter. Its levels are never generated, so
 * each update gives every level it changes. */
uint32_t gp_render_atlas_rgba(int size,int levels,const uint8_t fill[4]);
/* Replaces a width x height block of one level of an atlas at (x, y). */
int gp_render_atlas_update(uint32_t texture,int level,int x,int y,int width,int height,const uint8_t *pixels);
/* A texture of our own fire (fx_card.h): RGBA8 with every mipmap level given, sides powers of two, always filtered
 * smoothly and clamped, whatever Texture Filtering says. Drawn additively it takes its material's emission_gain,
 * and consecutive packets of it become one draw (fx_art.inc). 0 when the driver has no room for it. */
uint32_t gp_render_fx_art(int width,int height,int levels,const uint8_t *const *rgba);
/* Source-owner classification, not a blend-state guess. Updates flush queued
 * draws first; replacement pixels revoke the classification. */
int gp_render_texture_diffuse_smoke(uint32_t texture,int enabled);
/* A small number the owner of a texture's source gives it (0: none), kept with
 * the image until its pixels are replaced or it is released. A hook may then
 * take over every validated packet drawn with a tagged texture: it returns
 * nonzero when it has drawn the packet's replacement itself (with untagged
 * draws), and 0 to let the packet be drawn as it is. The remastered effects
 * use this for the lens flare images (docs/WEAPON-EFFECTS.md#flare). NULL
 * removes the hook. */
int gp_render_texture_tag(uint32_t texture,unsigned tag);
typedef int (*gp_render_tagged_hook)(unsigned tag,const gp_render_material *material,const gp_render_vertex *vertices,
                                     size_t vertex_count,float visibility,const uint8_t fog_rgb[3]);
void gp_render_tagged_draws(gp_render_tagged_hook hook);
/* Reviewed HUD: original logical canvas plus explicit transparent margins. */
/* Source cell, isolated padded export tile, and core-ink bounds relative to
 * the source cell. Metadata is copied into the GPU image's lifetime. */
typedef struct {
    uint32_t sx,sy,sw,sh,x,y,w,h;
    float ink[4];
} gp_hud_glyph;
int gp_render_texture_hud(uint32_t texture,unsigned width,unsigned height,unsigned padding,int atlas);
int gp_render_texture_hud_glyphs(uint32_t texture,const gp_hud_glyph *glyphs,unsigned count);
void gp_render_hud_configure(int enabled);
void gp_render_hud_intensity(unsigned percent);
typedef enum { GP_HUD_RADAR=1, GP_HUD_HEADING, GP_HUD_SHIELD,
               GP_HUD_ALTITUDE, GP_HUD_WEAPONS } gp_hud_layout_group;
void gp_render_hud_layout_begin(gp_hud_layout_group group);
void gp_render_hud_layout_end(void);
void gp_render_hud_number_scope(int enabled);
void gp_render_hud_scope(int enabled);
/* While enabled, additive world-haze draws are dome-lattice panels: the native
 * dome scope (gp_world_dome_begin/end) brackets them (docs/DOME-REVEAL-20261219.md). */
void gp_render_dome_scope(int enabled);
int gp_render_read_rgb(uint8_t *pixels, size_t bytes); /* full drawable, top down */
/* Bounded, opt-in diagnostic during an open native frame. Reads scene depth
 * at one logical pixel without changing the active draw target/state. */
int gp_render_debug_depth_at(float logical_x,float logical_y,float *out);
/* Opt-in open-frame pixel observation; preserves both framebuffer bindings. */
int gp_render_debug_color_at(float logical_x,float logical_y,uint8_t rgba[4]);
/* Returns an owned RGBA snapshot of a bounded logical rectangle. Caller frees. */
int gp_render_debug_color_region(int x0,int y0,int x1,int y1,
    uint8_t **rgba,size_t *pixels);
/* Test hook: glEnable(0xffffffff) through the renderer's own OpenGL table, so
 * a fixture can raise GL_INVALID_ENUM where a real error would arise: recorded
 * while the render thread owns the context (docs/RENDER-THREAD.md#errors). */
void gp_render_debug_inject_gl_error(void);
void gp_render_fit_view(int width,int height,gp_render_phase phase,
                       int *x,int *y,int *w,int *h);
#endif
