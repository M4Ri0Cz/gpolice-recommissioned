#ifndef GP_AUDIO_REMASTER_H
#define GP_AUDIO_REMASTER_H
#include <stdint.h>
/* Activate all eight banks together. Missing or damaged releases use OEM audio. */
void gp_audio_remaster_configure(const char *executable);
uint32_t gp_audio_remaster_rate(uint32_t requested);
void gp_audio_remaster_load(void);
void gp_audio_remaster_select(int enabled);
void gp_audio_scanner_reduction(int enabled);
/* Optional, installed only at startup. The loader remains standalone. */
typedef struct {
    void (*reset)(void);
    unsigned (*wave)(void);
    void (*loaded)(unsigned wave, unsigned handle);
} gp_audio_observer;
void gp_audio_remaster_observe(const gp_audio_observer *callbacks);
#endif
