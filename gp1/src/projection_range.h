#ifndef GP_PROJECTION_RANGE_H
#define GP_PROJECTION_RANGE_H
#include <stdint.h>
#include <limits.h>

/* OEM 48EF80 and 487988 shift the object translation before multiplying by the axis
 * focal coefficient. Reserve the entire signed-16 vertex domain as well:
 * abs((vertex*focal >> shift) + (translation >> shift)*focal) <= INT32_MAX.
 * The old 6,500,000 cap remains where it is already safe. This changes neither
 * geometry nor clipping; it extends the engine's existing range reduction. */
static inline uint32_t gp_light_projection_limit(uint32_t packed_focal){
    int32_t focal=(int16_t)(packed_focal>>16);
    uint32_t magnitude=(uint32_t)(focal<0?-focal:focal);
    if(!magnitude)return 6500000u;
    uint32_t limit=(uint32_t)INT32_MAX/magnitude-32768u;
    return limit<6500000u?limit:6500000u;
}
#endif
