
#pragma once
#include "platform/input.h"
#include <cmath>

namespace {
bool slideMine();
unsigned int slideNow();

bool s_slideOn = false, s_slideSide = false, s_slideHeld = false, s_slideLet = false;
float s_slideBox[2][4];
int s_slideN = 0, s_slideAskedN = 0, s_slideI = 0;
float s_slideD = 0, s_slideV = 0;
float s_slideLeft = 0, s_slideTau = 120;
unsigned int s_slideAt = 0;
float s_clipT = -1e6f, s_clipB = 1e6f, s_clipShift = 0;
bool sliding() { return s_slideOn && fabsf(s_slideLeft) > 2; }
void slideFrame() {
    s_slideOn = s_slideAskedN > 0; s_slideN = s_slideAskedN; s_slideAskedN = 0;
    if (!s_slideOn) { s_slideHeld = s_slideLet = false; s_slideD = s_slideV = s_slideLeft = 0; }
    if (s_slideN && s_slideI >= s_slideN) s_slideI = 0;
}
bool slideAt(float x, float y) {
    for (int i = 0; i < s_slideN; i++) {
        const float* b = s_slideBox[i];
        if (x >= b[0] && x < b[0] + b[2] && y >= b[1] && y < b[1] + b[3]) { s_slideI = i; return true; }
    }
    return false;
}
}

bool inputTouchSlide(bool sideways, float* pos, float max, float snap, float x, float y, float w, float h) {
    const int i = s_slideAskedN < 2 ? s_slideAskedN : 1;
    const float dt = s_slideOn ? fminf(fmaxf((float)(slideNow() - s_slideAt), 1), 100) : 16;
    if (i == s_slideI) s_slideAt = slideNow();
    if (!slideMine()) return false;
    s_slideAskedN = i + 1;
    s_slideSide = sideways;
    s_slideBox[i][0] = x; s_slideBox[i][1] = y; s_slideBox[i][2] = w; s_slideBox[i][3] = h;
    if (i != s_slideI) { if (max >= 0) *pos = fminf(fmaxf(*pos, 0), max); return true; }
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
int inputTouchSlideList() { return s_slideI; }
void inputTouchSlideBy(float d) { s_slideLeft = d; s_slideTau = 120; }
