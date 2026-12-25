#ifndef GP_PROJECTION_RANGE_H
#define GP_PROJECTION_RANGE_H

#include <stdint.h>

/* The lifted loop already computes the unsigned magnitude of the shifted
 * translation, including 0x80000000 for INT32_MIN. Keep the original limit.
 * Reserve a whole signed word for the local vertex, even before its shift.
 * This bounds both the signed multiply and the sum without a division. */
static inline int gp_object_projection_safe(uint32_t magnitude, uint16_t focal_word)
{
    uint32_t scale = focal_word & 0x8000u ? 65536u - focal_word : focal_word;
    return magnitude <= 6500000u &&
           ((uint64_t)magnitude + 32768u) * scale <= INT32_MAX;
}

#endif
