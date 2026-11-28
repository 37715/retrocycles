#ifndef AA_LIGHT_MATH_H
#define AA_LIGHT_MATH_H
#include <cmath>
inline float aaLightFraction(float value) {
    return std::isfinite(value) ? (value < 0 ? 0 : (value > 1 ? 1 : value)) : 0;
}
// Shared menu geometry: invisible/clipped rows and gaps cannot be activated.
inline int aaLightHit(float x, float y, float center, const float* rows,
                      int count, float halfHeight, float bottom, float top) {
    if (!std::isfinite(x) || !std::isfinite(y) || std::fabs(x-center) > .36f || y < bottom || y > top)
        return -1;
    for (int i=0; i<count; ++i)
        if (rows[i] >= bottom && rows[i] <= top && std::fabs(y-rows[i]) <= halfHeight)
            return i;
    return -1;
}
#endif
