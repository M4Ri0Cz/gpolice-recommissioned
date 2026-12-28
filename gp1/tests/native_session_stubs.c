#include "native_session.h"
#include <stdlib.h>
int gp_native_session_register_texture(uint32_t handle,uint32_t flags){(void)handle;(void)flags;return 0;}
int gp_native_session_texture_link(uint32_t handle,uint32_t index,gp_engine_texture_slot_link *out){(void)handle;(void)index;(void)out;abort();}
/* The bridge's direct face reads (Rewrite 3 stage A2, 11 December 2026) take
 * the guest image from here. These tests link the bridge but never reach that
 * path (only native_faces.c calls it), so the stand-in only has to link. It
 * must not be read as "no image": on flat i686 the real image starts at 0. */
const uint8_t *gp_oem_runtime_guest(void){return NULL;}
/* The map light (src/render/surface_lamps.c, 22 December 2026) is off here, so
 * the bridge keeps the paths these tests check. */
int gp_render_surface_lamps(void){return 0;}
