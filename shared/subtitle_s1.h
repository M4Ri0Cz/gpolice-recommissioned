#ifndef GP_SUBTITLE_S1_H
#define GP_SUBTITLE_S1_H
#ifdef __cplusplus
extern "C" {
#endif
/* Configure before worker threads and when the menu changes. Assets are
 * immutable after initial load. Size is 0..2, opacity a percentage. */
void s2_configure(const char *game, int enabled, int size, int opacity, int speakers);
int s2_available(void);
void s2_preview(int active);
int s2_drawing(void);
/* Existing game adapters and the opt-in GP_SUBTITLE_S1 test route. */
void s1_init(void);
int s1_enabled(void);
void s1_voice(unsigned slot, const char *key, unsigned long long source_ms);
void s1_clear(void);
void s1_draw(int output_width, int output_height);
#ifdef __cplusplus
}
#endif
#endif
