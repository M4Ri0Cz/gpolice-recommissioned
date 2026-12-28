#ifndef GP_WEAPON_FX_H
#define GP_WEAPON_FX_H
#include <stdint.h>
/* Remastered effects (docs/WEAPON-EFFECTS.md), [Graphics] Effects. The
 * original weapon effect shapes of Mission 1's weapons (cannon tracer, muzzle
 * flash and impact; rocket launch puff, impact flash and explosion; missile
 * engine glow, explosion and shockwave) are drawn as animated 3D meshes at
 * the original shape's own pose, in its place in the draw order. The original
 * simulation, sounds, damage and timing are untouched; only the matched
 * shape's own draws are left out while its replacement is shown.
 *
 * Levels: 0 original (the module does nothing), 1 low (the meshes and their
 * aftermath: sparks, embers, hot spots, afterglow and the missile ribbon,
 * all drawn as ordinary additive triangles, so every renderer shows them),
 * 2 medium (low, plus hot layers that drive the bloom into a wide glare and
 * light cast on the surroundings; both need the full renderer). The caller
 * maps medium to low on the legacy renderer.
 *
 * Since 15 December 2026, at low and medium: a missile in flight leaves a
 * thread that cools for a few seconds, sheds sparks and throws a back-blast
 * when its engine lights, and at medium lights what it passes; the engine's
 * lens flare discs are redrawn smooth (gp_render_tagged_draws). */
/* The largest layer the runtime shades in one go. The bake refuses a larger
 * one and tests/weapon_fx.c checks every baked layer against it. */
enum { GP_WEAPON_FX_MAX_VERTICES=2048, GP_WEAPON_FX_MAX_INDICES=6144 };
void gp_weapon_fx_configure(int level);
int gp_weapon_fx_enabled(void);
int gp_weapon_fx_level(void);
/* Medium, and the renderer can cast the light: the world's blended effects
 * must then wait until the light is applied (native_shadow_live.c). */
int gp_weapon_fx_lights(void);
/* Low or medium with a surface mark to draw or a hit waiting to lay one
 * (surface_marks.h): the world's blended effects wait for the soot as well. */
int gp_weapon_fx_marks(void);
/* Running totals since the start: effects replaced, triangles submitted,
 * aftermath pieces started, ribbon lengths drawn, lights cast, missiles
 * followed in flight and lens flare discs redrawn. Craft engine jets (since
 * 21 December 2026) are counted apart: the jets drawn and their triangles,
 * which the effects and triangles before them leave out. */
typedef struct { uint64_t effects,triangles,kinds[20],particles,ribbons,lights,missiles,flares,engines,engine_triangles; } gp_weapon_fx_stats;
void gp_weapon_fx_stats_read(gp_weapon_fx_stats *out);
/* The engine frame owner and the world boundary (458A44): replacements are
 * drawn only in the world pass of a game frame. */
void gp_weapon_fx_frame_begin(int game_phase);
void gp_weapon_fx_world_complete(void);
/* After the opaque world and its haze, before the blended effects: cast the
 * frame's lights on what is drawn. Does nothing below the medium level. */
void gp_weapon_fx_lights_apply(void);
/* The resolved shape bracket of native_shadow_live.c (487988 and 48E6C4). */
void gp_weapon_fx_shape_begin(uint32_t record);
void gp_weapon_fx_shape_end(void);
#endif
