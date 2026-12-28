#ifndef GP_CAMERA_TOOLS_H
#define GP_CAMERA_TOOLS_H
#include <stdint.h>
#include "input_host.h"
/* Configure after guest heap initialization. Runtime calls are made under the
 * existing machine lock. No function polls/consumes SDL input a second time. */
void gp_camera_tools_configure(int enabled,unsigned speed,unsigned sensitivity,
                              int invert,int hud_visible,int fov_numpad);
/* Call before aircraft mouse/strafe processing. Return1 consumes aircraft
 * input (Escape remains). Caller must reset its transients and skip applying
 * aircraft mouse motion/strafe; publish the returned mask normally. */
int gp_camera_tools_input(uint32_t *mask,const uint8_t keys[256],
                         const struct gp_input_sample *sample,int focused,unsigned generation);
void gp_camera_tools_menu(void);
void gp_camera_tools_end(void);
/* Native playback owns its timeline instead of the original wall clock. Begin
 * once after entering playback and end once on exit; repeated calls preserve
 * the pre-playback HUD preference. Seek/restart may call end() independently. */
void gp_camera_tools_playback(int enabled);
void gp_camera_tools_film_lens(unsigned mm);
void gp_camera_tools_playback_paused(int paused);
int gp_camera_tools_active(void);
int gp_camera_tools_timestopped(void);
int gp_camera_tools_hud_visible(void);
int gp_camera_tools_hide_hud(void);
int gp_camera_tools_hide_cockpit(void);
struct gp_camera_view {uint32_t position,matrix,velocity;};
/* These are guest-address render copies, never aircraft/physics writes. */
struct gp_camera_view gp_camera_tools_view(uint32_t position,uint32_t matrix,uint32_t velocity);
/* Read-only state for diagnostics/tests. */
struct gp_camera_tools_status {int active,hud_visible,waiting_for_release;unsigned speed,fov_degrees;double position[3],yaw,pitch;int timestopped;};
void gp_camera_tools_status(struct gp_camera_tools_status *out);
#endif
