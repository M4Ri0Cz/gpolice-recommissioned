#ifndef GP_SETTINGS_UI_H
#define GP_SETTINGS_UI_H
#include <stdint.h>
#include "../../shared/settings_layout.h"
#define GP_INK 0xe2edf3ffu
#define GP_INK_HOT 0x85ccefffu
#define GP_INK_DIM 0x8494a0ffu
int gp_settings_available(void);
int gp_settings_pointer(float *x,float *y,unsigned *buttons);
void gp_settings_layout(int width,int height);
int gp_settings_panel(int width,int height);
void gp_settings_box(float x,float y,float w,float h,unsigned colour);
void gp_settings_title(const char *text,float y,unsigned colour);
void gp_settings_text(const char *text,float x,float y,float size,unsigned colour);
void gp_settings_center(const char *text,float x,float y,float size,unsigned colour);
void gp_settings_scrollbar(float top,float height,int total,int visible,int first);
int gp_settings_scroll_to(float y,float top,float height,int total,int visible);
void gp_settings_arrow(float x,float y,int right,unsigned colour);
int gp_settings_cursor(float x,float y);
#endif
