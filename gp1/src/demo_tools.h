#ifndef GP_DEMO_TOOLS_H
#define GP_DEMO_TOOLS_H
#include <stdint.h>
#define GP_DEMO_VISIBILITY_SITES 54u
void gp_demo_tools_history_enabled(int enabled);
uint8_t gp_demo_tools_visibility(uint8_t current,unsigned site);
/* Resolve animation-only shadow eligibility before recording the bit. Playback
 * consumes the recorded decision without evaluating the spectator's camera. */
uint8_t gp_demo_tools_animation_visibility(uint32_t flags,uint8_t current,unsigned site);
/* All game-facing calls run under the machine lock. Native recordings use a
 * separate versioned file format; no original resource or save is modified. */
void gp_demo_tools_init(const char *save_directory);
int gp_demo_tools_directory_ready(void);
void gp_demo_tools_shutdown(void);
void gp_demo_tools_refresh(void);
unsigned gp_demo_tools_count(void);
const char *gp_demo_tools_name(unsigned index);
unsigned gp_demo_tools_mission(unsigned index);
const char *gp_demo_tools_status(void);
/* The on-screen sign for a recording that has just started, stopped or failed
 * to start: the status text for GP_DEMO_SIGN_MS after the event, otherwise NULL.
 * `now` is hle_ticks_ms(), which neither pause nor time-stop holds. */
#define GP_DEMO_SIGN_MS 2500u
const char *gp_demo_tools_sign(uint32_t now);
int gp_demo_tools_mode(void); /* 0 idle, 1 recording, 2 native playback */
int gp_demo_tools_record_start(void);
int gp_demo_tools_play_start(unsigned index);
void gp_demo_tools_stop(void);
void gp_demo_tools_frontend(void);
/* Checked lifted-code seams. */
void gp_demo_tools_record_open(void);
void gp_demo_tools_record_write(uint32_t time,uint32_t mask);
void gp_demo_tools_record_close(void);
uint32_t gp_demo_tools_play_buffer(void);
int gp_demo_tools_input(uint32_t output);
void gp_demo_tools_capture(void);
void gp_demo_tools_simulation_begin(void);
void gp_demo_tools_scan_begin(uint32_t mission_record,uint32_t time);
void gp_demo_tools_scan_end(void);
void gp_demo_tools_animation_begin(uint32_t time);
void gp_demo_tools_animation_end(void);
int gp_demo_tools_effect_begin(uint32_t origin,uint32_t position,uint32_t descriptor,uint32_t axis,uint32_t angle);
int gp_demo_tools_linked_effect_begin(uint32_t origin,uint32_t shape,uint32_t descriptor,uint32_t segment);
void gp_demo_tools_effect_end(void);
int gp_demo_tools_next(uint32_t buffer);
void gp_demo_tools_replay_step(void);
void gp_demo_tools_after_step(void);
void gp_demo_tools_play_end(void);
void gp_demo_tools_restart(void);
/* Streaming transport; timestamps and file offsets have no fixed duration cap. */
unsigned gp_demo_tools_version(void);
uint64_t gp_demo_tools_duration_ms64(void);
uint64_t gp_demo_tools_position_ms64(void);
int gp_demo_tools_paused(void);
void gp_demo_tools_set_paused(int paused);
void gp_demo_tools_seek_ms64(uint64_t time);
int gp_demo_tools_frame(void);
int gp_demo_tools_clock(uint32_t *time);
void gp_demo_tools_mission_end(void);
/* Called once from the normal mouse/key input path, before aircraft writes. */
struct gp_input_sample;
void gp_demo_tools_live_input(uint32_t output,const uint8_t keys[256],
    const struct gp_input_sample *sample,int focused,unsigned generation);
void gp_demo_tools_hotkeys(const uint8_t keys[256],int focused,unsigned generation);
#endif
