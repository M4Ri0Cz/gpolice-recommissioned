/* Bullet holes and burn marks on the city's surfaces ([Graphics] Effects = low
 * and medium; docs/WEAPON-EFFECTS.md#marks). The rules of a mark are shared
 * with Weapons of Justice (mark_patterns.hpp and weapon_cooling.hpp in the
 * top-level shared/ folder); the way surfaces are found is this game's:
 * the world faces the engine draws.
 *
 * A hit is registered when the remastered effects see it (weapon_fx.c). On the
 * next frame the static city faces drawn round it are copied as they are
 * drawn, and when the opaque world is complete the mark is laid on them. Each
 * frame after that the faces a mark lies on are drawn again, multiplying the
 * scene by the soot in an atlas, and the mark's ember texels are added with
 * the aftermath. The module is C++ with this C interface. */
#ifndef GP_SURFACE_MARKS_H
#define GP_SURFACE_MARKS_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "native_render.h"
/* The engine's camera in this frame (weapon_fx.c view_read): camera[i] =
 * sum_j (world[j] - eye[j]) * c[j*3+i]; x = origin_x + focal_x * camera[0] /
 * camera[2] / 2, y = origin_y - focal_y * camera[1] / camera[2] / 2. */
typedef struct {
    int32_t eye[3];float c[9];
    float near_z,far_z,focal_x,focal_y,origin_x,origin_y,depth_k;
} gp_marks_view;
/* A missile's scorch (GP_MARK_MISSILE) is the scorch's rules with no patches
 * or fires, sized by its reach (docs/WEAPON-EFFECTS.md#missile-scorch). */
enum { GP_MARK_BULLET=0, GP_MARK_LASER=1, GP_MARK_SCORCH=2, GP_MARK_MISSILE=3 };
/* A missile's scorch reaches GP_MARK_MISSILE_SCORCH of its explosion's size
 * (spawn_explosion's), and the glow the explosion leaves, which lasts
 * GP_MARK_EXPLOSION_GLOW_MS, stands over it GP_MARK_EXPLOSION_LIFT of that
 * size off the surface. They are cooling::MISSILE_SCORCH, EXPLOSION_LIFT and
 * EXPLOSION_GLOW_MS of the shared weapon_cooling.hpp, which surface_marks.cpp
 * checks they match. */
#define GP_MARK_MISSILE_SCORCH .75f
#define GP_MARK_EXPLOSION_LIFT .012f
#define GP_MARK_EXPLOSION_GLOW_MS 1900
/* A scorch's spec: the 500 kg bomb's (BMB-500), the 1000 kg bomb's
 * (BMB-1000), or a cluster bomblet's. */
enum { GP_MARK_BOMB500=0, GP_MARK_BOMB1000=1, GP_MARK_BOMBLET=2 };
typedef struct {
    unsigned kind,spec;     /* GP_MARK_*; spec for a scorch */
    int32_t origin[3];      /* where the effect stands, in world units */
    float normal[3];        /* the hit's normal (the shape's Z axis) */
    uint32_t seed;          /* the effect's seed: the same seed gives the same mark */
    float reach;            /* a bomblet's scorch: the mark's reach (its disc / 0.55); a
                             * missile's: cooling::MISSILE_SCORCH of its explosion's size */
    unsigned fires;         /* a bomblet's flames: world x, y, z and char radius */
    float fire[4][4];
    unsigned cold;          /* a scorch without its embers (an EPP's) */
    float within;           /* a scorch: laid only where a surface is found this near the hit (every other mark: 600 units),
                             * and reported as the other kinds are (0: neither) */
} gp_mark_hit;
/* Level: 0 off (Effects = original), 1 low, 2 medium. Clears every mark. */
void gp_surface_marks_configure(int level);
/* The start of a frame: game_phase 0 for the menus. tick: the game clock
 * (ms); clock_ok 0 when it could not be read. A clock that goes back or
 * jumps by more than 1.5 s (a new mission or a loaded game) clears the marks,
 * as it clears the aftermath. */
void gp_surface_marks_frame_begin(int game_phase,uint32_t tick,int clock_ok);
/* A hit that may leave a mark (laid one frame later). Returns 1 when it waits
 * for its surface: a bullet, laser or missile hit, and a scorch with a reach to
 * its surface (within), is then reported, by its seed, through gp_weapon_fx_hit_surface once its surface is found or is known
 * not to be found; 0 when it is not taken (marks off, or too many hits wait). */
int gp_surface_marks_hit(const gp_mark_hit *hit);
/* Whether hits are taken now (marks on, a game frame): only then do cannon
 * and laser hits wait for their surface (weapon_fx.c, stand()). */
int gp_surface_marks_taking(void);
/* A bullet or laser hit that falls on a hole or burn already laid (the rule
 * that deepens it): 1 and the hit's own point on that mark's surface, found
 * along its normal, so it need not wait (docs/WEAPON-EFFECTS.md#marks-surface). */
int gp_surface_marks_on_mark(unsigned kind,const int32_t origin[3],const float normal[3],double out[3]);
/* A fire left on the ground by a bomb's blast (blast_fire): its char joins the
 * nearest scorch of the same bomb. */
void gp_surface_marks_fire(const float world[3],float radius,unsigned spec);
/* The opaque world is complete: lays the waiting hits and draws the soot. */
void gp_surface_marks_soot(void);
/* With the aftermath: the ember texels of the marks still cooling. */
void gp_surface_marks_embers(void);
/* Marks to draw or hits waiting: the frame defers its blended effects so they
 * are drawn over the soot. */
int gp_surface_marks_live(void);
/* This frame copies faces (a hit waits or a mark is kept): only then are the
 * shapes drawn told apart (native_shadow_live.c, gp_native_material_shape_moving). */
int gp_surface_marks_collecting(void);
/* The engine-live material observer (engine_live_material.h). */
void gp_surface_marks_face(uint32_t texture,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni,
                           float visibility,int moving_shape);
typedef struct {
    unsigned marks,laid,merged,dropped,pending,faces,full,triangles,uploads;
} gp_surface_marks_stats;
void gp_surface_marks_stats_read(gp_surface_marks_stats *out);

/* Provided by weapon_fx.c: this frame's camera (0 when it cannot be read),
 * and the colour a cooling ember glows at (the laser's palette or the fire's). */
int gp_weapon_fx_in_effect(void);
int gp_weapon_fx_view(gp_marks_view *out);
void gp_weapon_fx_ember_colour(int laser,float heat,uint8_t out[3]);
/* A waiting bullet or laser hit's surface (seed: the hit's): found, at the
 * point its mark lies (the mark's centre, or the hit's own point on a mark it
 * deepens), or not found (point NULL). Its remastered layers stand there. */
void gp_weapon_fx_hit_surface(uint32_t seed,unsigned kind,int found,const double point[3]);
#ifdef __cplusplus
}
#endif
#endif
