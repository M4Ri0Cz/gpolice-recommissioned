#ifndef GP_GRAPHICS_SETTINGS_H
#define GP_GRAPHICS_SETTINGS_H
#include "config.h"
#include "config_store.h"
enum { GP_GRAPHICS_PRESET, GP_GRAPHICS_WINDOW_MODE, GP_GRAPHICS_RESOLUTION, GP_GRAPHICS_BLUR, GP_GRAPHICS_BLUR_INTENSITY, GP_GRAPHICS_FOV, GP_GRAPHICS_VSYNC,
 GP_GRAPHICS_AA, GP_GRAPHICS_FILTER, GP_GRAPHICS_GAMMA, GP_GRAPHICS_VIEW,
 GP_GRAPHICS_BLOOM, GP_GRAPHICS_BLOOM_STRENGTH, GP_GRAPHICS_SHADOWS,
 GP_GRAPHICS_SHADOW_OPACITY, GP_GRAPHICS_HAZE, GP_GRAPHICS_TRAFFIC,
 GP_GRAPHICS_LENSFLARE, GP_GRAPHICS_ANIMATIONS, GP_GRAPHICS_EFFECTS, GP_GRAPHICS_HUD,
 GP_GRAPHICS_MENUS, GP_GRAPHICS_DETAIL, GP_GRAPHICS_UNLOCKED, GP_GRAPHICS_FPS, GP_GRAPHICS_COUNT };
typedef struct {const char *label,*section,*key,*values,*labels,*hint;int low,high;} GPGraphicsOption;
extern const GPGraphicsOption gp_graphics_options[GP_GRAPHICS_COUNT];
extern const char *const gp_graphics_presets[5];
/* Presets only own quality/style choices, never personal preferences. */
void gp_graphics_capabilities(float anisotropy,int msaa2,int msaa4,int shaders,int atmosphere);
int gp_graphics_preset(GPConfig *config,int preset);
int gp_graphics_identify(const GPConfig *config); /* -1 is Custom */
int gp_graphics_disabled(const GPConfig *config,int row);
int gp_graphics_value_available(const GPConfig *config,int row);
/* Why a HUD or Menus choice is greyed out here, for example "HUD pack missing:
 * assets/hud/GPoliceHUD.bin"; 0 and an empty string when every choice can be shown. */
int gp_graphics_hint(const GPConfig *config,int row,char *out,size_t size);
int gp_graphics_can_step(const GPConfig *config,int row,int direction);
int gp_graphics_step(GPConfig *config,int row,int direction);
void gp_graphics_label(const GPConfig *config,int row,char *out,size_t size);
/* All public graphics keys, plus version and display dimensions. */
size_t gp_graphics_changes(const GPConfig *config,GPConfigChange *out,size_t capacity);
int gp_graphics_first_run(const char *path,GPConfig *config,char *error,size_t size);
void gp_graphics_upgrade(GPConfig *config);
#endif
