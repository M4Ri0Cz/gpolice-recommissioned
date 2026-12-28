#ifndef GP_SUBTITLE_PC_H
#define GP_SUBTITLE_PC_H
#include <stdint.h>
#include "config.h"
void gp_subtitle_pc_init(const GPConfig *config);
void gp_subtitle_pc_configure(const GPConfig *config);
void gp_dsound_observe(void (*observer)(void));
int gp_dsound_cursor(unsigned slot, unsigned *frame);
#endif
