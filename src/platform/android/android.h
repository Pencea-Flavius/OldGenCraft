
#pragma once

void androidScreen(int* w, int* h);
float androidDpi();
bool androidContextLost();
void androidSwap(bool half);
int  androidKeyboardPan(int oy, float k);

struct GlesQuad { float x, y, w, h, sx, sy, sw, sh; unsigned int abgr; int kind; };
void glesOverlayDraw(const unsigned int* rgba, int tw, int th, const GlesQuad* q, int n);
void glesOverlayLost();
void glesToCanvas(float px, float py, float* x, float* y);
void glesUiShift(float* x, float* y);
void glesSlide(float dy);
float glesUiScale();
void glesUiFocus(float w, float midY, float h);
void glesPanelSize(int step);
float glesUiPlainScale();
float glesUiTall();
float glesAspect();
float glesWorldTan();

const unsigned int ANDROID_BACK = 0x40000000u;
void androidDrawOverlay(int w, int h);
bool androidMenuJump();
void androidTouch(int id, int action, float x, float y);
void androidPadButton(unsigned int bit, bool down);
void androidPadAxes(float lx, float ly, float rx, float ry, float lt, float rt, float hx, float hy);
void androidLook(float dx, float dy);
extern bool g_androidXperiaPlay;
bool androidFocusedField(float* top, float* bottom);
