#ifndef GP_CONFIG_H
#define GP_CONFIG_H
#include <stdio.h>
#define GP_CONFIG_MAX_OPTIONS 360
#define GP_CONFIG_VALUE_SIZE 80
typedef struct {
    char values[GP_CONFIG_MAX_OPTIONS][GP_CONFIG_VALUE_SIZE];
    int loaded;
} GPConfig;
typedef struct {const char *section,*key,*value;} GPConfigChange;
size_t gp_config_diff(const GPConfig *before,const GPConfig *after,GPConfigChange changes[GP_CONFIG_MAX_OPTIONS]);
void gp_config_defaults(GPConfig *config);
int gp_config_legacy_renderer(const GPConfig *config);
/* Set at startup when Renderer=opengl with OpenGLVersion=auto cannot create an
 * OpenGL 3.2 context: that configuration then means the legacy renderer for
 * this process only. The INI is not changed (docs/OPENGL-VERSION.md). */
void gp_config_set_legacy_fallback(int enabled);
/* Transactional read: errors preserve the caller's entire configuration. */
int gp_config_read(GPConfig *config,const char *path,char *error,size_t error_size);
/* Parse an already-open stream without taking ownership; the checked store
 * uses this to consume the same locked file identity it has already read. */
int gp_config_read_stream(GPConfig *config,FILE *stream,const char *path,char *error,size_t error_size);
/* Cross-field capabilities of the direct OpenGL backend, also used by the
 * diagnostic override when the saved renderer remains reference. */
int gp_config_validate_opengl(const GPConfig *config,char *error,size_t error_size);
const char *gp_config_string(const GPConfig *config,const char *section,const char *key);
int gp_config_int(const GPConfig *config,const char *section,const char *key);
/* The feather radius the renderer receives. Soft shadows were retired on
 * 10 December 2026: [Shadows] SoftnessPixels applies only when the hidden
 * EnableAbandonedSoftShadows flag is true; otherwise 0 (hard edges). */
int gp_config_shadow_softness(const GPConfig *config);
/* Validate and change one in-memory option; no file writes. */
int gp_config_set(GPConfig *config,const char *section,const char *key,
                  const char *value,char *error,size_t error_size);
/* HD presentation (docs/GRAPHICS-MENU.md#hd-presentation). The game records at
 * start-up whether each pack beside the player is present and readable. The
 * saved [HUD] Style and [Frontend] Style are never changed; what can be shown
 * here is derived from them, these pack states and the renderer. */
enum { GP_PACK_HUD, GP_PACK_MENUS, GP_PACK_FONTS, GP_PACK_MONITOR, GP_PACK_COUNT };
enum { GP_PACK_PRESENT, GP_PACK_MISSING, GP_PACK_DAMAGED, GP_PACK_OFF /* GP_HUD_PHOSPHOR=0 */ };
void gp_config_set_pack(int pack,int state);
int gp_config_pack(int pack);
/* The pack's path in the game folder, for example assets/hud/GPoliceHUD.bin. */
const char *gp_config_pack_path(int pack);
/* 1 when a choice cannot be shown here, with the reason in why (may be NULL).
 * menus=0: the HUD row, choice 0 original, 1 hd. menus=1: the Menus row,
 * choice 0 original, 1 hd-4x3, 2 recommissioned. */
int gp_config_presentation_unavailable(const GPConfig *config,int menus,int choice,char *why,size_t size);
/* What this system shows for the saved style: the HUD as 0 original or 1 hd;
 * the menus as 0 original, 1 hd-4x3 or 2 recommissioned. Each falls back to the
 * nearest choice that can be shown. */
int gp_config_hud_shown(const GPConfig *config);
int gp_config_menus_shown(const GPConfig *config);
/* Resolve schema 2 public settings into legacy runtime fields. [HUD] Remastered,
 * [Frontend] Enabled and [CRT] Enabled follow what can be shown, above. */
void gp_config_resolve(GPConfig *config);
/* After a pack state changes: resolve schema 2, or switch off schema 1's
 * separate [HUD] Remastered, [Frontend] Enabled and [CRT] Enabled where they
 * cannot be shown. Only the runtime copy changes; nothing is written. */
void gp_config_settle_presentation(GPConfig *config);
void gp_config_report(const GPConfig *config,FILE *out);
#endif
