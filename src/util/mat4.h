
#pragma once

#ifdef __psp__
#include <pspgum.h>
static inline void mat4Mul(float* out, const float* a, const float* b) {
    gumMultMatrix((ScePspFMatrix4*)out, (const ScePspFMatrix4*)a, (const ScePspFMatrix4*)b);
}
#else
static inline void mat4Mul(float* out, const float* a, const float* b) {
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
            out[c * 4 + r] = a[0 * 4 + r] * b[c * 4 + 0] + a[1 * 4 + r] * b[c * 4 + 1] +
                             a[2 * 4 + r] * b[c * 4 + 2] + a[3 * 4 + r] * b[c * 4 + 3];
}
#endif
