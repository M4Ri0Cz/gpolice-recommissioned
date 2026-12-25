#ifndef GP_SHADOW_PROJECT_H
#define GP_SHADOW_PROJECT_H

#include <stddef.h>
#include <stdint.h>

#define GP_SHADOW_MAX_VERTICES 512u
#define GP_SHADOW_SHAPE_SCALE 256u

/* Basis rows are local X/Y/Z axes expressed in world XYZ, signed Q14.
 * Receiver rows are U/V/normal; its local XY plane has local Z=0.
 * Source vertices already include source shape scale and part translation.
 * Output uses one world unit per signed16 coordinate (shape scale256).
 * Returns0 on invalid inputs, non-orthonormal/right-handed basis, receiver
 * |normalY|<8192, origin height outside0..200000, or unrepresentable output.
 * On failure output is unchanged. The output must have room for count pairs.
 */
int gp_shadow_project(const double source[][3], size_t count,
                      const int32_t aircraft_origin[3],
                      const int16_t aircraft_basis[9],
                      const int32_t receiver_origin[3],
                      const int16_t receiver_basis[9],
                      int16_t xy[][2]);

#endif
