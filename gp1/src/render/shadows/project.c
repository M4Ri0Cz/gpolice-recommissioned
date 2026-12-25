#include "project.h"

#include <math.h>
#include <string.h>

#define GP_Q14 16384.0
#define GP_BASIS_TOLERANCE 0.01
#define GP_LOCAL_LIMIT 200000.0

static double dot3(const double a[3], const double b[3])
{
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

static void cross3(const double a[3], const double b[3], double out[3])
{
    out[0] = a[1]*b[2] - a[2]*b[1];
    out[1] = a[2]*b[0] - a[0]*b[2];
    out[2] = a[0]*b[1] - a[1]*b[0];
}

static int basis_valid(const int16_t packed[9], double rows[3][3])
{
    double cross[3];
    size_t i, j;
    for (i = 0; i < 3; ++i)
        for (j = 0; j < 3; ++j)
            rows[i][j] = (double)packed[i*3+j] / GP_Q14;
    for (i = 0; i < 3; ++i) {
        if (fabs(dot3(rows[i], rows[i]) - 1.0) > GP_BASIS_TOLERANCE)
            return 0;
        for (j = i + 1; j < 3; ++j)
            if (fabs(dot3(rows[i], rows[j])) > GP_BASIS_TOLERANCE)
                return 0;
    }
    cross3(rows[0], rows[1], cross);
    return fabs(dot3(cross, rows[2]) - 1.0) <= 2.0*GP_BASIS_TOLERANCE;
}

static int round16(double value, int16_t *out)
{
    double rounded;
    if (!isfinite(value)) return 0;
    /* Explicit ties away from zero; independent of the current FP rounding mode. */
    rounded = value < 0.0 ? ceil(value - 0.5) : floor(value + 0.5);
    if (rounded < (double)INT16_MIN || rounded > (double)INT16_MAX)
        return 0;
    *out = (int16_t)rounded;
    return 1;
}

int gp_shadow_project(const double source[][3], size_t count,
                      const int32_t aircraft_origin[3],
                      const int16_t aircraft_basis[9],
                      const int32_t receiver_origin[3],
                      const int16_t receiver_basis[9],
                      int16_t xy[][2])
{
    double aircraft[3][3], receiver[3][3];
    double offset[3], inverse_u[3], inverse_v[3], plane_normal[3];
    double determinant, height;
    int16_t temporary[GP_SHADOW_MAX_VERTICES][2];
    size_t i, j;
    if (!source || !aircraft_origin || !aircraft_basis || !receiver_origin ||
        !receiver_basis || !xy || count == 0 || count > GP_SHADOW_MAX_VERTICES)
        return 0;
    if (!basis_valid(aircraft_basis, aircraft) ||
        !basis_valid(receiver_basis, receiver)) return 0;
    if (receiver_basis[7] > -8192 && receiver_basis[7] < 8192) return 0;

    /* Q14 rounding makes dot products only an approximate inverse. The cross
     * products form the actual inverse and keep the result on the native XY
     * plane, even when its rounded axes are not exactly perpendicular. */
    cross3(receiver[0], receiver[1], plane_normal);
    cross3(receiver[1], receiver[2], inverse_u);
    cross3(receiver[2], receiver[0], inverse_v);
    determinant = dot3(plane_normal, receiver[2]);
    if (fabs(plane_normal[1]) < 0.49 || !isfinite(determinant) ||
        determinant < 0.98 || determinant > 1.02) return 0;
    for (j = 0; j < 3; ++j)
        offset[j] = (double)aircraft_origin[j] - (double)receiver_origin[j];
    height = dot3(offset, plane_normal) / plane_normal[1];
    if (!isfinite(height) || height < 0.0 || height > GP_LOCAL_LIMIT) return 0;

    for (i = 0; i < count; ++i) {
        double point[3], travel, local_u, local_v;
        for (j = 0; j < 3; ++j)
            if (!isfinite(source[i][j]) || fabs(source[i][j]) > GP_LOCAL_LIMIT)
                return 0;
        for (j = 0; j < 3; ++j)
            point[j] = offset[j] + source[i][0]*aircraft[0][j] +
                       source[i][1]*aircraft[1][j] + source[i][2]*aircraft[2][j];
        travel = dot3(point, plane_normal) / plane_normal[1];
        point[1] -= travel;
        local_u = dot3(point, inverse_u) / determinant;
        local_v = dot3(point, inverse_v) / determinant;
        if (!round16(local_u, &temporary[i][0]) ||
            !round16(local_v, &temporary[i][1])) return 0;
    }
    memcpy(xy, temporary, count*sizeof temporary[0]);
    return 1;
}
