#ifndef GP_CONTROLS_STRAFE_H
#define GP_CONTROLS_STRAFE_H
#include <stdint.h>
/* Call after guest heap initialization. No other initialization is needed.
 * Scan codes are DirectInput codes (255 means unbound); keys use bit 0x80.
 * All entry points run under the normal guest machine lock. */
void gp_controls_strafe_configure(int enabled,unsigned left_scan,unsigned right_scan);
void gp_controls_strafe_menu(void);
void gp_controls_strafe_input(uint32_t *mask,const uint8_t keys[256],
                              unsigned pad_bits,unsigned mouse_bits,int valid,int focused,int active);
/* Player flight paths immediately after native damping, before original
 * thrust/hover processing, transform velocity setter and collision handling. */
void gp_controls_strafe_flight(unsigned branch,int thrust,uint32_t player,uint32_t frame);
/* The same roll matrix is consumed by the craft, camera, attachments and shadows. */
uint32_t gp_controls_strafe_roll(uint32_t player,uint32_t base_roll);
/* Read-only observable for adapter tests and diagnostics. */
int gp_controls_strafe_lean(void);
int gp_controls_strafe_record_direction(void);
void gp_controls_strafe_replay_direction(int direction);
/* Milliseconds already counted towards the slide's next 20 ms update, or NONE
 * when nothing of a slide is left: a pause, a stopped clock, a lost focus, the
 * free camera or the opening sequence clears it. Playback can reach the end of
 * the opening a step later than the flight did, so it takes the timer from the
 * recording, before the direction. */
enum { GP_STRAFE_TIMER_END=20, GP_STRAFE_TIMER_NONE=255 };
unsigned gp_controls_strafe_record_timer(void);
void gp_controls_strafe_replay_timer(unsigned timer);
#endif
