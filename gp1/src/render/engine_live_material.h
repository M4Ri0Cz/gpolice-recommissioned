#ifndef GP_ENGINE_LIVE_MATERIAL_H
#define GP_ENGINE_LIVE_MATERIAL_H
#include "engine_material_state.h"
#include "engine_texture.h"
#include "oem_resources.h"
/* One session owns state; standalone geometry fixtures may leave it unbound. */
void gp_native_material_bind(gp_engine_material_owner *owner,const gp_oem_memory *memory);
gp_engine_material_owner *gp_native_material_owner(void);
void gp_native_material_commit(void);
int gp_native_material_draw(uint32_t texture,int keyed_texture,const gp_render_vertex *vertices,size_t count,
    const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog[3]);
/* World-projected source geometry carries reciprocal W even when the OEM
 * software-device state disables hardware texture perspective. */
int gp_native_material_draw_projected(uint32_t texture,int keyed_texture,const gp_render_vertex *vertices,size_t count,
    const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog[3]);
/* 0 original/menu, 1 world, 2 cockpit/HUD; does not mutate OEM state. */
void gp_native_material_depth_layer(unsigned layer);
/* All resolved shape draws, independent of the shadow toggle. Nested source
 * scopes preserve identity through queue consumption and clipped polygons. */
void gp_native_material_shape_begin(uint32_t archive_location,size_t bytes,uint32_t payload);
void gp_native_material_shape_end(void);
int gp_native_material_draw_plain(unsigned palette_index,const gp_render_vertex *vertices,size_t count,
    const uint32_t *indices,size_t index_count);
typedef void (*gp_world_surface_observer)(const gp_render_vertex *,size_t,const uint32_t *,size_t);
void gp_native_material_world_observer(gp_world_surface_observer observer);
/* The surface marks (docs/WEAPON-EFFECTS.md#marks): the same opaque world
 * faces, with their texture, visibility, and whether a shape bracket open
 * around them belongs to something that moves (a craft, a vehicle: marked by
 * gp_native_material_shape_moving after shape_begin). The city's cells and
 * its buildings are not marked so. */
typedef void (*gp_world_face_observer)(uint32_t texture,const gp_render_vertex *,size_t,const uint32_t *,size_t,
                                       float visibility,int moving_shape);
void gp_native_material_marks_observer(gp_world_face_observer observer);
void gp_native_material_shape_moving(void);
/* Cockpit shadows: opaque projected draws of the cockpit/HUD layer, and the
 * cockpit extension's fills (cockpit_extension.c), in drawing order. */
typedef void (*gp_cockpit_surface_observer)(uint32_t texture,int cutout,const gp_render_vertex *,size_t,const uint32_t *,size_t);
void gp_native_material_cockpit_observer(gp_cockpit_surface_observer observer);
void gp_native_material_cockpit_draw(uint32_t texture,int cutout,const gp_render_vertex *,size_t,const uint32_t *,size_t);
int gp_native_material_lines(const gp_render_vertex *vertices,size_t count);
/* Resident runs (docs/GPU-RESIDENT-GEOMETRY.md#resident-runs): the material
 * gp_native_material_draw_projected would resolve now, and the draw of a group
 * of fan faces in that material, equal to one projected draw per face. The
 * caller keeps per-face draws while gp_native_material_effect_trace() is set. */
int gp_native_material_effect_trace(void);
gp_render_material gp_native_material_projected(uint32_t texture,int keyed_texture);
int gp_native_material_draw_projected_fans(const gp_render_material *material,uint32_t texture,int keyed_texture,
    const gp_render_fan *fans,size_t count,float visibility,const uint8_t fog[3]);
#endif
