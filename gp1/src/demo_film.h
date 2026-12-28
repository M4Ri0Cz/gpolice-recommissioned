#ifndef GP_DEMO_FILM_H
#define GP_DEMO_FILM_H
#include <stdint.h>
#include <stdio.h>
#include "camera_tools_math.h"

/* Times are relative to the marked start of the clip, angles in radians.
 * Optional focus is a world point used only for a depth check. */
typedef struct {
    uint64_t ms;
    GPCameraPose pose;
    int emit, probe;
    double focus[3];
} GPFilmRow;
typedef struct {
    unsigned fps, lens, count;
    char digest[65];
    GPFilmRow *rows;
} GPFilmTable;
int gp_film_parse(FILE *in, GPFilmTable *table);
int gp_film_configure(void);
int gp_film_requested(void);
void gp_film_start(FILE *demo, uint64_t duration);
const GPFilmRow *gp_film_target(void);
const GPFilmRow *gp_film_view(void);
unsigned gp_film_lens(void);
void gp_film_ready(uint64_t reached, unsigned differences, const int32_t craft[3]);
int gp_film_present(int (*read_rgb)(uint8_t *,size_t), int width, int height, int visible);
_Noreturn void gp_film_fail(const char *why);
#endif
