
#ifndef LCE_LAYOUT_H
#define LCE_LAYOUT_H

#include <cmath>

inline float lceSnapF(float v) { return floorf(v + 0.5f); }

inline void lceNineSpans(float cell, float x, float y, float w, float h,
                         float* dx, float* dy, float* outCorner) {
    x = lceSnapF(x); y = lceSnapF(y);
    w = lceSnapF(w); h = lceSnapF(h);

    float c = cell;
    if (w < 2.0f * c) c = floorf(w * 0.5f);
    if (h < 2.0f * c) c = floorf(h * 0.5f);
    if (c < 0.0f) c = 0.0f;

    dx[0] = x;         dx[1] = x + c;
    dx[2] = x + w - c; dx[3] = x + w;
    dy[0] = y;         dy[1] = y + c;
    dy[2] = y + h - c; dy[3] = y + h;
    *outCorner = c;
}

inline float lceTipAdvance(float glyphW, float labelW, float gap, float step) {
    return glyphW + (labelW > 0.0f ? gap + labelW : 0.0f) + step;
}

#define LCE_SPLASH_ROT_COS 0.95630f
#define LCE_SPLASH_ROT_SIN 0.29237f

inline float lceSplashScaleMax(float textWidthRaw, float box) {
    float s = 1.8f * box / (textWidthRaw + 32.0f);
    return s > 2.0f ? 2.0f : s;
}

inline void lceSplashExtent(float textWidthRaw, float box, float cell,
                            float* halfW, float* halfH) {
    const float s = lceSplashScaleMax(textWidthRaw, box);
    const float hw = textWidthRaw * s * 0.5f;
    const float hh = cell * s * 0.5f;
    *halfW = hw * LCE_SPLASH_ROT_COS + hh * LCE_SPLASH_ROT_SIN;
    *halfH = hw * LCE_SPLASH_ROT_SIN + hh * LCE_SPLASH_ROT_COS;
}

inline float lceSaveBob(float timeSec, float period, float amplitudePx) {
    float t = fmodf(timeSec, period);
    if (t < 0.0f) t += period;
    const float half = period * 0.5f;
    const float f = t < half ? t / half : (period - t) / half;
    return lceSnapF(f * amplitudePx);
}

inline int lceWrapLine(const char* s, int maxW,
                       int (*measure)(const char*, int)) {
    if (!s || !*s) return 0;
    int fit = 0;
    int at = 0;
    for (;;) {
        int ws = at;
        while (s[ws] == ' ') ws++;
        if (!s[ws]) break;
        int we = ws;
        while (s[we] && s[we] != ' ') we++;
        if (measure(s, we) > maxW) {

            if (fit == 0) fit = we;
            break;
        }
        fit = we;
        at = we;
        if (!s[at]) break;
    }
    return fit;
}

#endif
