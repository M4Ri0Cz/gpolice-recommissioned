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
int gp_config_legacy_fallback(void);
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
/* Resolve schema 2 public settings into legacy runtime fields. */
void gp_config_resolve(GPConfig *config);
void gp_config_report(const GPConfig *config,FILE *out);
#endif
