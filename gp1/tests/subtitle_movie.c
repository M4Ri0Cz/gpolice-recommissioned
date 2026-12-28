#include "../src/subtitle_movie.h"
#include <stdio.h>

int main(void) {
    const char *keys[] = {
        "INTA", "INTH", "HORTA", "OUTA", "CAM1A", "CAM2A", "CAM3A",
        "CAM4A", "CAM5A", "CAM6A", "CAM7A", "STR1A", "STR2A",
        "STR3A", "STR4A", "STR5A", "STR6A"
    };
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        char path[64];
        snprintf(path, sizeof path, "D:\\data/%s.mPg", keys[i]);
        if (strcmp(gp_subtitle_movie_key(path), keys[i]) ||
            strcmp(gp_subtitle_movie_key(keys[i]), keys[i])) return 1;
    }
    if (strcmp(gp_subtitle_movie_key("data\\str2a.mpg"), "STR2A")) return 2;
    const char *bad[] = {"", "CAM8A", "STR7A", "STR1A.MPG.bak", "INTA.STR",
                         "outa.mp", "HORTAX.MPG", "INTH/", "/xINTA.MPG"};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        if (*gp_subtitle_movie_key(bad[i])) return 3;
    return 0;
}
