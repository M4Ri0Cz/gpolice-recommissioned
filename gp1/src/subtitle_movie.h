#ifndef GP_SUBTITLE_MOVIE_H
#define GP_SUBTITLE_MOVIE_H

#include <string.h>
#include <strings.h>

/* Disc names can arrive as DOS paths, bare stems or MPG leaf names.
 * Match only whole stock cuts. Suffixes and unknown numbers have no track. */
static inline const char *gp_subtitle_movie_key(const char *file) {
    static const char keys[][8] = {
        "INTA", "INTH", "HORTA", "OUTA",
        "CAM1A", "CAM2A", "CAM3A", "CAM4A", "CAM5A", "CAM6A", "CAM7A",
        "STR1A", "STR2A", "STR3A", "STR4A", "STR5A", "STR6A"
    };
    const char *leaf = file;
    for (const char *p = file; *p; ++p)
        if (*p == '/' || *p == '\\') leaf = p + 1;
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        size_t n = strlen(keys[i]);
        if (!strncasecmp(leaf, keys[i], n) && (!leaf[n] || !strcasecmp(leaf+n, ".MPG")))
            return keys[i];
    }
    return "";
}

#endif
