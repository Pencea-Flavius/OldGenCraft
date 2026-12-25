
#pragma once
#include "platform/input.h"
#include <cmath>

namespace {
bool slideMine();
unsigned int slideNow();

bool s_slideOn = false, s_slideAsked = false, s_slideSide = false, s_slideHeld = false, s_slideLet = false;
float s_slideBox[4], s_slideD = 0, s_slideV = 0;
float s_slideLeft = 0, s_slideTau = 120;
unsigned int s_slideAt = 0;
float s_clipT = -1e6f, s_clipB = 1e6f, s_clipShift = 0;
bool sliding() { return s_slideOn && fabsf(s_slideLeft) > 2; }
}

bool inputTouchSlide(bool sideways, float* pos, float max, float snap, float x, float y, float w, float h) {
    const float dt = s_slideOn ? fminf(fmaxf((float)(slideNow() - s_slideAt), 1), 100) : 16;
    s_slideAt = slideNow();
    if (!slideMine()) return false;
    s_slideAsked = true;
    s_slideSide = sideways;
    s_slideBox[0] = x; s_slideBox[1] = y; s_slideBox[2] = w; s_slideBox[3] = h;
    if (s_slideHeld || s_slideLet) {
        *pos += s_slideD;
        s_slideV += (s_slideD / dt - s_slideV) * fminf(1, dt / 50);
        s_slideLeft = 0;
        if (s_slideLet) {
            s_slideTau = fabsf(s_slideV) > 0.15f ? 325 : 120;
            s_slideLeft = s_slideV * s_slideTau;
            if (snap > 0) s_slideLeft = floorf((*pos + s_slideLeft) / snap + 0.5f) * snap - *pos;
        }
    } else {
        if (max >= 0) *pos = fminf(fmaxf(*pos, 0), max);
        if (!s_slideLeft && snap > 0) { s_slideLeft = floorf(*pos / snap + 0.5f) * snap - *pos; s_slideTau = 120; }
        if (max >= 0) s_slideLeft = fminf(fmaxf(s_slideLeft, -*pos), max - *pos);
        const float d = fabsf(s_slideLeft) < 0.2f ? s_slideLeft : s_slideLeft * (1 - expf(-dt / s_slideTau));
        *pos += d;
        s_slideLeft -= d;
        if (!s_slideLeft && snap > 0) *pos = floorf(*pos / snap + 0.5f) * snap;
    }
    s_slideD = 0; s_slideLet = false;
    if (max >= 0) *pos = fminf(fmaxf(*pos, 0), max);
    return true;
}
void inputTouchSlideBy(float d) { s_slideLeft = d; s_slideTau = 120; }
