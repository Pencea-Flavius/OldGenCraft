
#pragma once
#include "platform/input.h"
#include "world/level/local_players.h"
#if MAX_LOCAL_PLAYERS > 1
#include "world/level/level.h"
extern Level g_level;
#endif
#include <cmath>

unsigned int menuFaceSwap(unsigned int buttons);
namespace {
bool s_moved = false;
struct Widget { float x, y, w, h; bool focused; int kind; float value, t, b; };
Widget s_drawn[2][128];
int s_drawnN[2];
int s_cur = 0;
float s_mx = -1, s_my = -1;
int s_menuWheel = 0;
float s_cutT = -1e6f, s_cutB = 1e6f, s_cutUp = 0;

float s_tx = -1, s_ty = -1;
bool s_clickPending = false, s_dragging = false;
int s_tries = 0, s_lastDir = 0;
unsigned int s_synth = 0, s_lastSynth = 0;

int hit(const Widget* w, int n, float x, float y) {
    for (int i = n - 1; i >= 0; i--)
        if (x >= w[i].x && x < w[i].x + w[i].w && y >= fmaxf(w[i].y, w[i].t) && y < fminf(w[i].y + w[i].h, w[i].b)) return i;
    return -1;
}

void menuMouse(const Widget* w, int n, bool leftDown, bool leftEdge, bool rightEdge) {
    s_synth = 0;
    if (rightEdge) { s_synth |= menuFaceSwap(BTN_CIRCLE); return; }
    const int hov = hit(w, n, s_mx, s_my);
    if (hov >= 0 && w[hov].kind == PC_WIDGET_TAB) {
        if (leftEdge && !s_lastSynth) { s_synth |= BTN_RTRIGGER; s_tx = -1; s_clickPending = false; }
        return;
    }
    if ((s_moved || leftEdge) && hov >= 0) { s_tx = s_mx; s_ty = s_my; s_tries = 0; s_lastDir = 0; }
    if (leftEdge && hov >= 0) {
        s_clickPending = w[hov].kind != PC_WIDGET_SLIDER;
        s_dragging = w[hov].kind == PC_WIDGET_SLIDER;
    }
    if (!leftDown) s_dragging = false;
    if (s_lastSynth) return;
    if (s_menuWheel) { s_synth |= s_menuWheel > 0 ? BTN_UP : BTN_DOWN; s_menuWheel += s_menuWheel > 0 ? -1 : 1; return; }
    if (s_tx < 0) return;
    const int t = hit(w, n, s_tx, s_ty);
    if (t < 0) { s_tx = -1; s_clickPending = false; return; }
    if (!w[t].focused) {
        if (++s_tries > 16) { s_tx = -1; s_clickPending = false; return; }
        int f = -1;
        for (int i = n - 1; i >= 0; i--) if (w[i].focused) { f = i; break; }
        if (f < 0) { s_synth |= BTN_DOWN; return; }
        const float dx = (w[t].x + w[t].w / 2) - (w[f].x + w[f].w / 2);
        const float dy = (w[t].y + w[t].h / 2) - (w[f].y + w[f].h / 2);

        if (fabsf(dy) >= w[f].h / 2) s_synth |= dy > 0 ? BTN_DOWN : BTN_UP;
        else if (w[f].kind == PC_WIDGET_BUTTON && fabsf(dx) >= w[f].w / 2) s_synth |= dx > 0 ? BTN_RIGHT : BTN_LEFT;
        else s_tx = -1;
        return;
    }
    if (s_clickPending) { s_synth |= menuFaceSwap(BTN_CROSS); s_clickPending = false; s_tx = -1; return; }
    if (s_dragging && w[t].kind == PC_WIDGET_SLIDER) {
        const float want = (s_mx - w[t].x) / w[t].w;
        const int dir = want > w[t].value + 0.02f ? 1 : want < w[t].value - 0.02f ? -1 : 0;
        if (dir && dir != -s_lastDir) { s_synth |= dir > 0 ? BTN_RIGHT : BTN_LEFT; s_lastDir = dir; }
        if (!dir) s_lastDir = 0;
        s_tx = s_mx; s_ty = w[t].y + w[t].h / 2;
    }
}
}

void inputPcWidget(float x, float y, float w, float h, bool focused, int kind, float value) {
#if MAX_LOCAL_PLAYERS > 1
#if !defined(REMOTE_POINTER)
    if (g_level.currentPlayerIdx()) return;
#endif
#endif
#if defined(PLATFORM_TV)
    if (g_uiBigNow) { const float k = guiLargeScale(); x = 240 + (x - 240) * k; y = 136 + (y - 136) * k; w *= k; h *= k; }
#endif
    int& n = s_drawnN[s_cur];
    if (n < 128) s_drawn[s_cur][n++] = { x, y - s_cutUp, w, h, focused, kind, value, s_cutT, s_cutB };
}
