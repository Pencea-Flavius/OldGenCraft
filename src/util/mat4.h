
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

static inline void mat4Eye(const float* m, float* eye) {
    const float *a = m, *b = m + 4, *c = m + 8, *t = m + 12;
    const float bc[3] = { b[1] * c[2] - b[2] * c[1], b[2] * c[0] - b[0] * c[2], b[0] * c[1] - b[1] * c[0] };
    const float ca[3] = { c[1] * a[2] - c[2] * a[1], c[2] * a[0] - c[0] * a[2], c[0] * a[1] - c[1] * a[0] };
    const float ab[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    const float k = -1.0f / (a[0] * bc[0] + a[1] * bc[1] + a[2] * bc[2]);
    eye[0] = k * (t[0] * bc[0] + t[1] * bc[1] + t[2] * bc[2]);
    eye[1] = k * (t[0] * ca[0] + t[1] * ca[1] + t[2] * ca[2]);
    eye[2] = k * (t[0] * ab[0] + t[1] * ab[1] + t[2] * ab[2]);
}
