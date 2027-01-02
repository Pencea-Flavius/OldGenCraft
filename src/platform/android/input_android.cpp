
#include "platform/input.h"
#include "platform/sys.h"
#include "platform/android/android.h"
#include "render/render_manager.h"
#include "client/gamemode/gamemode.h"
#include "client/gui/screens/screen.h"
#include "client/player/player.h"
#include "client/gui/screens/menu.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "client/gui/screens/control_scheme.h"
#include <png.h>
#include "platform/audio/sound.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

int g_touchOpacity = 60;
int g_touchSize = 1;
int g_touchSwap = 0;
bool g_androidXperiaPlay = false;
bool g_touchEdit = false;
int g_blockToggle = 1;
int g_splitControls = 0;

unsigned int menuFaceSwap(unsigned int buttons);

namespace {
enum Role { R_NONE, R_ROW, R_LOOK, R_DPAD, R_BUTTON, R_PAUSE, R_HOTBAR, R_MENU, R_HINT, R_EDIT };
struct Finger { bool on; Role role; float x0, y0, x, y; unsigned int t0; bool moved, held; unsigned int bit; int row; bool slide, fwd; };
struct Ev { int id, action; float x, y; };
const int MAXF = 10;
Finger s_f[MAXF];
std::mutex s_lock;
std::vector<Ev> s_queue;
unsigned int s_padBits = 0, s_padHit = 0;
float s_axes[8], s_turnX = 0, s_turnY = 0;
bool s_stick = false;

bool s_gameplay = false, s_taken = false, s_touch = true;
bool s_container = false, s_containerAsked = false;
unsigned int s_frame = ~0u, s_now = 0;

struct Widget { float x, y, w, h; bool focused; int kind; float value, t, b; };
struct Hint { float x, y, w, h; unsigned int btn; };
Widget s_drawn[2][128]; int s_drawnN[2];
Hint s_hint[2][16]; int s_hintN[2];
struct Icon { int art; unsigned int btn; int row; float x, y, px, top, bottom; };
Icon s_icon[2][16]; int s_iconN[2];
int s_cur = 0;
float s_hot[4]; unsigned int s_hotFrame = 0;

float s_mx = -100, s_my = -100;
bool s_moved = false;
float s_tx = -1, s_ty = -1;
bool s_clickPending = false, s_dragging = false;
int s_ti = -1, s_tn = 0;
bool s_jump = false; unsigned int s_jumpAt = 0;
int s_tries = 0, s_lastDir = 0;

}
#include "platform/menu_slide.h"
namespace {
bool slideMine() { return s_touch; }
unsigned int slideNow() { return s_now; }
unsigned int s_synth = 0, s_lastSynth = 0;
std::vector<unsigned int> s_pulse;

unsigned int s_bits = 0;
int s_dir = -1;
bool s_northJump = false;
bool s_crouch = false, s_jumpWas = false, s_guard = false;
int s_slot = -1;
float s_lookX = 0, s_lookY = 0;
float s_pickX = -1, s_pickY = -1; unsigned int s_pickUntil = 0;
float s_ring = 0, s_ringX = 0, s_ringY = 0;
int s_row = 0;
unsigned int s_wingAt = 0;
unsigned int s_lastTap = 0; float s_lastTapX = 0, s_lastTapY = 0;

const unsigned int HOLD_MS = 320, DOUBLE_MS = 300;
float slop() { const float s = androidDpi() * 0.07f; return s < 6 ? 6 : s; }

struct Place { float cell, art, small;
               float dx, dy, bx, jy, sx, sy, px, py, ix, iy, cx, cy, vx, vy, mx, my;
               float fy, lx, ly, rx, ry, mstep; };

enum { G_ARROWS, G_JUMP, G_SWORD, G_PAUSE, G_INV, G_CRAFT, G_CAMERA, G_MENU, GROUPS };
int s_lay[GROUPS][2] = { { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 } };
int s_editing = -1; float s_grabX = 0, s_grabY = 0;
int s_rowTapped = -1;
int s_drag = 0; float s_dragX = 0, s_dragY = 0;
float clampTo(float v, float hi) { return v > hi ? hi < 0 ? 0 : hi : v < 0 ? 0 : v; }
void group(Place& p, int g, float** x, float** y, float* size) {
    float* const at[GROUPS][2] = { { &p.dx, &p.dy }, { &p.bx, &p.jy }, { &p.sx, &p.sy }, { &p.px, &p.py }, { &p.ix, &p.iy }, { &p.cx, &p.cy }, { &p.vx, &p.vy }, { &p.mx, &p.my } };
    *x = at[g][0]; *y = at[g][1];
    *size = g == G_ARROWS ? 3 * p.cell : g < G_PAUSE ? p.cell : p.small;
}
void putGroup(Place& p, int g, int W, int H) {
    if (s_lay[g][0] < 0) return;
    float *x, *y, size;
    group(p, g, &x, &y, &size);
    *x = clampTo(floorf(s_lay[g][0] * W / 10000.0f - size / 2 + 0.5f), W - size);
    *y = clampTo(floorf(s_lay[g][1] * H / 10000.0f - size / 2 + 0.5f), H - size);
}
Place place(int W, int H) {
    Place p;

    float want = H * 0.16f;
    const float mm = androidDpi() * 0.4f;
    if (want > mm && mm > 26) want = mm;
    p.art = floorf(want / 26 + 0.5f);
    if (g_touchSize != 1) p.art += (g_touchSize - 1) * fmaxf(1, floorf(p.art / 4 + 0.5f));
    if (p.art < 1) p.art = 1;
    p.cell = 26 * p.art;
    p.small = 18 * p.art;
    const float m = floorf(p.cell * 0.25f);
    const float k = glesUiScale();
    float cx, cy;
    glesToCanvas(0, 0, &cx, &cy);
    const float hl = (s_hot[0] - cx) * k, ht = (s_hot[1] - cy) * k, hr = hl + s_hot[2] * k;
    const bool bar = s_hot[2] > 0;
    p.dx = m; p.dy = H - m - 3 * p.cell;
    if (bar && p.dx + 3 * p.cell > hl) p.dy = ht - 3 * p.cell - p.art * 2;

    p.iy = H - m / 2 - p.small;
    if (bar && W - m / 2 - 2 * p.small - p.art * 2 < hr) p.iy = ht - p.small - p.art * 2;
    p.cy = p.iy;
    p.cx = W - m / 2 - p.small;
    p.ix = p.cx - p.small - p.art * 2;
    p.bx = W - m - p.cell;
    p.jy = p.iy - p.art * 4 - p.cell * 1.5f;
    p.px = floorf(W / 2 - p.small) - p.art; p.vx = p.px + p.small + p.art * 2;
    p.py = p.vy = floorf(m / 2);
    if (p.dy < 0) p.dy = 0;
    p.mx = p.cell * 0.125f; p.my = H - p.mx - p.small;
    p.lx = m; p.rx = W - m - 2 * p.cell;
    p.ly = p.ry = p.iy - p.art * 4 - 2 * p.cell;
    for (int g = 0; g < GROUPS; g++) if (g != G_SWORD) putGroup(p, g, W, H);
    p.mstep = p.small + p.art * 2;
    if (p.mx + p.small / 2 > W / 2) p.mstep = -p.mstep;
    p.sx = p.bx - p.cell * 1.25f; p.sy = p.jy;
    if (p.sx < 0) p.sx = p.bx + p.cell * 1.25f;
    putGroup(p, G_SWORD, W, H);
    p.fy = p.jy - p.cell / 2;
    if (s_lay[G_JUMP][0] >= 0) {
        p.fy = p.cell + clampTo(p.fy - p.cell, H - 3 * p.cell);
        p.rx = clampTo(p.bx - p.cell / 2, W - 2 * p.cell); p.ry = clampTo(p.jy - p.cell / 2, H - 2 * p.cell);
    }
    if (s_lay[G_ARROWS][0] >= 0) {
        p.lx = clampTo(p.dx + p.cell / 2, W - 2 * p.cell); p.ly = clampTo(p.dy + p.cell / 2, H - 2 * p.cell);
    }
    if (p.lx > p.rx) { std::swap(p.lx, p.rx); std::swap(p.ly, p.ry); }
    return p;
}
bool in(float x, float y, float l, float t, float w, float h, float grow = 0) {
    return x >= l - grow && x < l + w + grow && y >= t - grow && y < t + h + grow;
}

int rowHit(const Place& p, float x, float y, int ride) {
    if (in(x, y, p.lx, p.ly, 2 * p.cell, 2 * p.cell, p.art * 4)) return 1;
    if (ride == 1 && in(x, y, p.rx, p.ry, 2 * p.cell, 2 * p.cell, p.art * 4)) return 2;
    return 0;
}
bool flying() { return g_level.player && g_level.player->flying; }

float iconX(const Place& p, int i, int list) {
    if (!i || p.mstep > 0) return p.mx + i * p.mstep;
    int n = 0;
    for (int k = 0; k < s_iconN[list]; k++) n += s_icon[list][k].row < 0;
    return p.mx + (n - i) * p.mstep;
}
int hit(const Widget* w, int n, float x, float y) {
    for (int i = n - 1; i >= 0; i--)
        if (x >= w[i].x && x < w[i].x + w[i].w && y >= fmaxf(w[i].y, w[i].t) && y < fminf(w[i].y + w[i].h, w[i].b)) return i;

    int best = -1;
    float bd = androidDpi() * 0.14f / glesUiScale();
    for (int i = n - 1; i >= 0; i--) {
        const float t = fmaxf(w[i].y, w[i].t), b = fminf(w[i].y + w[i].h, w[i].b);
        if (w[i].w <= 0 || t >= b) continue;
        const float dx = fmaxf(fmaxf(w[i].x - x, x - (w[i].x + w[i].w)), 0), dy = fmaxf(fmaxf(t - y, y - b), 0);
        const float d = sqrtf(dx * dx + dy * dy);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
const Hint* hintAt(float x, float y) {
    const int l = s_cur ^ 1;
    const float g = androidDpi() * 0.08f / glesUiScale();
    for (int i = 0; i < s_hintN[l]; i++) {
        const Hint& h = s_hint[l][i];
        if (in(x, y, h.x, h.y, h.w, h.h)) return &h;
    }
    for (int i = 0; i < s_hintN[l]; i++) {
        const Hint& h = s_hint[l][i];
        if (in(x, y, h.x, h.y, h.w, h.h, g)) return &h;
    }
    return 0;
}

bool s_pressHit = false;
void chase(const Widget* w, int n, bool down, bool tap, bool press) {
    if (press && !s_dragging) {
        const int t = hit(w, n, s_mx, s_my);
        if (t >= 0 && w[t].kind != PC_WIDGET_TAB) { s_tx = s_mx; s_ty = s_my; s_tries = 0; s_lastDir = 0; s_ti = t; s_tn = n; s_jumpAt = s_now; s_clickPending = false; }
    }
    if (tap) {
        if (!n) { s_pulse.push_back(menuFaceSwap(BTN_CROSS)); return; }
        const int hov = hit(w, n, s_mx, s_my);
        if (hov >= 0 && w[hov].kind == PC_WIDGET_TAB) { s_pulse.push_back(BTN_RTRIGGER); s_tx = -1; s_clickPending = false; return; }
        if (hov >= 0) {
            s_tx = in(s_mx, s_my, w[hov].x, w[hov].y, w[hov].w, w[hov].h) ? s_mx : w[hov].x + w[hov].w / 2;
            s_ty = in(s_mx, s_my, w[hov].x, w[hov].y, w[hov].w, w[hov].h) ? s_my : w[hov].y + w[hov].h / 2;
            s_tries = 0; s_lastDir = 0; s_ti = hov; s_tn = n; s_jumpAt = s_now;
            s_clickPending = w[hov].kind != PC_WIDGET_SLIDER;
        }
    }
    if (!down) s_dragging = false;
    if (s_lastSynth || !s_pulse.empty()) return;
    if (s_tx < 0) return;
    const int t = s_ti >= 0 && s_tn == n ? s_ti : hit(w, n, s_tx, s_ty);
    if (t < 0) { s_tx = -1; s_clickPending = false; return; }
    if (!w[t].focused) {
        if (++s_tries > 40) { s_tx = -1; s_clickPending = false; return; }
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
    if (w[t].kind == PC_WIDGET_SLIDER) {
        if (down && !s_dragging) { s_tx = -1; return; }
        const float want = (s_mx - w[t].x) / w[t].w;
        const int dir = want > w[t].value + 0.02f ? 1 : want < w[t].value - 0.02f ? -1 : 0;
        if (dir && dir != -s_lastDir) { s_synth |= dir > 0 ? BTN_RIGHT : BTN_LEFT; s_lastDir = dir; }
        else if (!s_dragging) s_tx = -1;
        if (!dir) s_lastDir = 0;
    } else s_tx = -1;
}

int dpadCell(const Place& p, float x, float y) {
    int c = (int)floorf((x - p.dx) / p.cell), r = (int)floorf((y - p.dy) / p.cell);
    c = c < 0 ? 0 : c > 2 ? 2 : c; r = r < 0 ? 0 : r > 2 ? 2 : r;
    return r * 3 + c;
}
void aim(float x, float y, unsigned int ms) { s_pickX = x; s_pickY = y; s_pickUntil = s_now + ms; }

void crouchTap() {
    static unsigned int at = 0;
    if (at && s_now - at < DOUBLE_MS) { s_crouch = !s_crouch; at = 0; }
    else at = s_now;
}

bool grabSlider(float cx, float cy) {
    if (s_container) return false;
    const int l = s_cur ^ 1, t = hit(s_drawn[l], s_drawnN[l], cx, cy);
    if (t < 0 || s_drawn[l][t].kind != PC_WIDGET_SLIDER) return false;
    s_dragging = true; s_clickPending = false; s_tries = 0; s_lastDir = 0; s_ti = t; s_tn = s_drawnN[l]; s_jumpAt = s_now;
    s_tx = cx; s_ty = s_drawn[l][t].y + s_drawn[l][t].h / 2;
    return true;
}
bool s_pressNow = false;
void fingerDown(Finger& f, int W, int H) {
    f.role = R_NONE;
    float cx, cy;
    glesToCanvas(f.x, f.y, &cx, &cy);
    bool onList = false;
    if (!s_gameplay) {
        const Place p = place(W, H);
        onList = slideAt(cx, cy);
        if (g_touchEdit) {
            Place q = p;
            for (int g = GROUPS - 1; g >= 0; g--) {
                float *x, *y, size;
                group(q, g, &x, &y, &size);
                if (!in(f.x, f.y, *x, *y, size, size, p.art)) continue;
                f.role = R_EDIT; s_editing = g;
                s_grabX = *x + size / 2 - f.x; s_grabY = *y + size / 2 - f.y;
                return;
            }
        }
        for (int i = 0, n = 0; i < s_iconN[s_cur ^ 1]; i++) {
            const Icon& c = s_icon[s_cur ^ 1][i];
            if (c.row >= 0 && sliding()) continue;
            if (c.row >= 0 ? f.y >= c.top && f.y < c.bottom && in(f.x, f.y, c.x, c.y, 18 * c.px, 18 * c.px, c.px) : in(f.x, f.y, iconX(p, n++, s_cur ^ 1), p.my, p.small, p.small, p.art)) {
                f.role = R_HINT; f.bit = c.btn; f.row = c.row; return; }
        }
    }
    if (const Hint* h = hintAt(cx, cy)) {
        f.role = R_HINT;
        if (h->btn != TOUCH_LEAVE) s_pulse.push_back(h->btn);
        else if (g_level.player && g_level.player->riding) g_level.player->ride(0);
        return;
    }
    if (!s_gameplay) {
        f.role = R_MENU;
        s_mx = cx; s_my = cy; s_moved = true;
        const int l = s_cur ^ 1, t = hit(s_drawn[l], s_drawnN[l], cx, cy);
        s_pressHit = t >= 0 && s_drawn[l][t].kind != PC_WIDGET_TAB;
        if (s_slideOn && onList) {
            if (sliding()) {
                f.moved = f.slide = s_slideHeld = true;
                s_pressNow = false;
                if (s_container) s_mx = s_my = -100;
            }
            s_slideLeft = s_slideV = 0;
            if (f.slide) return;
        }
        if (!s_slideOn || s_slideSide) grabSlider(cx, cy);
        return;
    }
    const Place p = place(W, H);
    if (in(f.x, f.y, p.px, p.py, p.small, p.small, p.art)) { f.role = R_PAUSE; return; }
    if (in(f.x, f.y, p.vx, p.vy, p.small, p.small, p.art)) { f.role = R_BUTTON; uiSound(UI_SFX_PRESS); optionsCycleCameraMode(); return; }
    if (in(f.x, f.y, p.ix, p.iy, p.small, p.small, p.art)) { f.role = R_BUTTON; s_pulse.push_back(BTN_TRIANGLE); return; }
    if (in(f.x, f.y, p.cx, p.cy, p.small, p.small, p.art)) { f.role = R_BUTTON; s_pulse.push_back(BTN_SQUARE); return; }
    const int ride = gameModeTouchRide();
    if (ride) {
        if (ride < 3 && rowHit(p, f.x, f.y, ride)) { f.role = R_ROW; return; }
    } else if (in(f.x, f.y, p.dx, p.dy, 3 * p.cell, 3 * p.cell, p.art * 2)) {
        f.role = R_DPAD;
        const int c = dpadCell(p, f.x, f.y);
        if (c == 4 && !flying() && !g_touchSwap) crouchTap();
        return;
    }
    const float g = p.art * 3;
    if (ride) {
    } else if (flying()) {
        if (in(f.x, f.y, p.bx, p.fy - p.cell, p.cell, p.cell, g)) { f.role = R_BUTTON; f.bit = BTN_CROSS; return; }
        if (in(f.x, f.y, p.bx, p.fy, p.cell, p.cell, 0)) {
            f.role = R_BUTTON;
            if (s_wingAt && s_now - s_wingAt < DOUBLE_MS) { g_level.player->flying = false; g_level.player->yd = 0; s_wingAt = 0; }
            else s_wingAt = s_now;
            return;
        }
        if (in(f.x, f.y, p.bx, p.fy + p.cell, p.cell, p.cell, g)) { f.role = R_BUTTON; f.bit = BTN_R3; return; }
    } else if (in(f.x, f.y, p.bx, p.jy, p.cell, p.cell, g)) {
        f.role = R_BUTTON;
        if (g_touchSwap) crouchTap(); else f.bit = BTN_CROSS;
        return;
    }
    if (!ride && gameModeTouchBlocks() && in(f.x, f.y, p.sx, p.sy, p.cell, p.cell, g)) {
        f.role = R_BUTTON;
        if (g_blockToggle) s_guard = !s_guard; else f.bit = BTN_LTRIGGER;
        return;
    }
    if (s_hot[2] > 0 && in(cx, cy, s_hot[0], s_hot[1], s_hot[2], s_hot[3] + 40)) {
        f.role = R_HOTBAR;
        int s = (int)((cx - s_hot[0]) * 9 / s_hot[2]);
        s_slot = s < 0 ? 0 : s > 8 ? 8 : s;
        return;
    }
    f.role = R_LOOK;
}

void fingerMove(Finger& f, float x, float y, int W, int H) {
    if (f.role == R_EDIT && s_editing >= 0) {
        const Place p = place(W, H);
        const float s = p.cell / 8, half = (s_editing == G_ARROWS ? 3 * p.cell : s_editing < G_PAUSE ? p.cell : p.small) / 2;
        const float cx = clampTo(floorf((x + s_grabX - half) / s + 0.5f) * s, W - 2 * half) + half;
        const float cy = clampTo(floorf((y + s_grabY - half) / s + 0.5f) * s, H - 2 * half) + half;
        s_lay[s_editing][0] = (int)(cx * 10000 / W + 0.5f); s_lay[s_editing][1] = (int)(cy * 10000 / H + 0.5f);
        return;
    }
    const float dx = x - f.x, dy = y - f.y;
    f.x = x; f.y = y;
    const bool was = f.moved;
    if (fabsf(x - f.x0) > slop() || fabsf(y - f.y0) > slop()) f.moved = true;
    if (f.role == R_LOOK && f.moved) {

        if (was) { const float k = 900.0f / H; s_lookX += dx * k; s_lookY += dy * k; }
    } else if (f.role == R_MENU) {
        float cx, cy;
        glesToCanvas(x, y, &cx, &cy);
        if (f.slide) { s_slideD -= (s_slideSide ? dx : dy) / glesUiScale(); return; }
        if (f.moved && !was && s_slideOn && !s_dragging) {
            float x0, y0;
            glesToCanvas(f.x0, f.y0, &x0, &y0);
            const bool side = fabsf(x - f.x0) > fabsf(y - f.y0);

            if (side == s_slideSide && slideAt(x0, y0)
                && !(overlayScreen() == &lceCreativeScreen() && s_now - f.t0 > 180)) {
                f.slide = s_slideHeld = true;
                s_slideV = s_slideD = 0;
                if (s_container) s_mx = s_my = -100;
                return;
            }
            if (side) grabSlider(x0, y0);
        }
        if (s_container) {
            s_mx = cx; s_my = cy;
            if (f.moved && !was) { s_drag = 1; glesToCanvas(f.x0, f.y0, &s_dragX, &s_dragY); }
        }
        else if (s_dragging) { s_mx = cx; s_tx = cx; }
    }
}

bool s_tapNow = false, s_pressing = false;
unsigned int s_holdBtn = 0;
void fingerUp(Finger& f) {
    if (f.slide) { s_slideHeld = false; s_slideLet = true; f.on = false; return; }
    if (f.role == R_LOOK && !f.moved && !f.held) {
        aim(f.x, f.y, 250);
        const unsigned int b = gameModeTouchButton(false);
        if (b) s_pulse.push_back(b);
        if (b == BTN_RTRIGGER) { s_ring = 1; s_ringX = f.x; s_ringY = f.y; }
    } else if (f.role == R_MENU && !f.moved && !f.held) {
        if (!s_container) s_tapNow = true;
        else if (!s_slideSide && s_now - s_lastTap < DOUBLE_MS && fabsf(f.x - s_lastTapX) + fabsf(f.y - s_lastTapY) < 2 * slop()) {
            s_pulse.push_back(menuFaceSwap(BTN_CROSS));
            s_pulse.push_back(BTN_TRIANGLE);
            s_lastTap = 0;
        } else {
            s_pulse.push_back(menuFaceSwap(BTN_CROSS));
            s_lastTap = s_now; s_lastTapX = f.x; s_lastTapY = f.y;
        }
    }
    if (f.role == R_PAUSE && !f.held) s_pulse.push_back(BTN_START);
    if (f.role == R_HINT && f.row >= 0 && !f.moved) s_rowTapped = f.row;
    if (f.role == R_EDIT) s_editing = -1;
    if (f.role == R_MENU && f.moved && s_container) s_drag |= 2;
    if (f.role == R_HINT && f.bit && !f.moved) s_pulse.push_back(f.bit);
    f.on = false;
}

void perFrame() {
    s_now = sysTimeUs64() / 1000;
    if (s_gameplay != s_taken) {
        s_gameplay = s_taken;
        for (Finger& f : s_f) f.role = R_NONE;
        s_pulse.clear();
        s_drag = 0;
        s_tx = -1; s_lookX = s_lookY = 0; s_tapNow = false;
    }
    s_taken = false;
    if (s_containerAsked && !s_container) s_mx = s_my = -100;
    s_container = s_containerAsked; s_containerAsked = false;
    slideFrame();
    if (!s_slideOn) s_slideSide = false;
    s_cur ^= 1;
    s_drawnN[s_cur] = s_hintN[s_cur] = s_iconN[s_cur] = 0;
    s_moved = false;
    s_jump = false;
    s_lastSynth = s_synth;
    s_synth = 0;

    int W, H;
    androidScreen(&W, &H);
    std::vector<Ev> ev;
    { std::lock_guard<std::mutex> l(s_lock); ev.swap(s_queue); }
    for (const Ev& e : ev) {
        if (e.action == 3) { for (Finger& f : s_f) f = Finger(); s_slideHeld = false; continue; }
        Finger& f = s_f[e.id % MAXF];
        if (e.action == 0) {
            s_touch = true;
            s_pressNow = true;
            f = Finger();
            f.row = -1;
            f.on = true; f.x0 = f.x = e.x; f.y0 = f.y = e.y; f.t0 = s_now;
            fingerDown(f, W, H);
        } else if (f.on) {
            fingerMove(f, e.x, e.y, W, H);
            if (e.action == 2) fingerUp(f);
        }
    }

    s_bits = 0;
    s_dir = -1;
    s_northJump = false;
    s_row = 0;
    float ring = -0.04f;
    bool down = false;
    s_pressing = false;
    const Place p = place(W, H);
    for (Finger& f : s_f) {
        if (!f.on) continue;
        const bool longPress = !f.moved && s_now - f.t0 >= HOLD_MS;
        switch (f.role) {
            case R_DPAD: {
                const int c = dpadCell(p, f.x, f.y);
                if (c != 4) { s_dir = c; f.fwd = c < 3; }
                else if (g_touchSwap && !flying()) {
                    s_bits |= BTN_CROSS;
                    if (f.fwd) { s_dir = 1; s_northJump = true; }
                }
                break;
            }
            case R_BUTTON: s_bits |= f.bit; break;
            case R_PAUSE: if (longPress && !f.held) { f.held = true; s_pulse.push_back(BTN_SELECT); } break;
            case R_ROW: s_row |= rowHit(p, f.x, f.y, gameModeTouchRide()); break;
            case R_HOTBAR: if (s_now - f.t0 >= HOLD_MS + 100) s_bits |= BTN_CIRCLE; break;
            case R_LOOK:
                if (longPress && !f.held) { f.held = true; aim(f.x, f.y, 250);
                    bool once = false;
                    f.bit = gameModeTouchButton(true, &once);
                    if (once) { s_pulse.push_back(f.bit); f.bit = 0; } }
                if (f.held) { aim(f.x, f.y, 250); s_bits |= f.bit; }
                if (f.held ? f.bit == BTN_RTRIGGER : !f.moved) {
                    const float a = (s_now - f.t0) / (float)HOLD_MS;
                    if (!f.held && a * a > s_ring) s_ring = a * a;
                    ring = f.held ? 0.02f : 0;
                    s_ringX = f.x; s_ringY = f.y;
                }
                break;
            case R_MENU:
                down = true;
                if (s_container && longPress && s_holdBtn) {
                    if (!f.held || s_now - f.t0 >= HOLD_MS + 100u * f.row) { f.row = f.held ? f.row + 1 : 1; s_pulse.push_back(menuFaceSwap(s_holdBtn)); }
                    f.held = true;
                }
                else if (s_container && !s_slideSide && longPress && !f.held && overlayScreen() != &lceCreativeScreen()) {
                    f.held = true; s_pulse.push_back(BTN_SQUARE); }
                if (!s_container) {
                    if (!f.moved || s_dragging) s_pressing = s_pressHit;
                    else if (!f.held) s_tx = -1;
                    if (s_pressing && longPress && !f.held && s_holdBtn && s_tx < 0) { f.held = true; s_pulse.push_back(s_holdBtn); }
                }
                break;
            default: break;
        }
    }
    s_ring += ring;
    if (s_ring > 1) s_ring = 1;
    if (s_ring < 0 || !s_gameplay) s_ring = 0;
    if (!g_level.player || flying() || gameModeTouchRide()) s_crouch = false;
    if (s_gameplay && s_crouch) s_bits |= BTN_R3;
    if (!s_gameplay || !g_blockToggle || gameModeTouchRide() || !gameModeTouchBlocks()) s_guard = false;
    if (s_guard) s_bits |= BTN_LTRIGGER;

    const int last = s_cur ^ 1;
    if (!s_gameplay) {
        if (s_container) {
            s_tx = -1;
        } else {
            chase(s_drawn[last], s_drawnN[last], down, s_tapNow, s_pressNow && down);

            s_jump = s_tx >= 0 && (s_synth || s_lastSynth) && s_now - s_jumpAt < 500;
        }
    }
    s_tapNow = s_pressNow = false;
    s_holdBtn = 0;
    if (!s_lastSynth && !s_synth && !s_pulse.empty()) { s_synth = s_pulse.front(); s_pulse.erase(s_pulse.begin()); }
}
unsigned char axis(float v) { v = (v + 1) * 127.5f; return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); }
}

void androidTouch(int id, int action, float x, float y) {
    std::lock_guard<std::mutex> l(s_lock);
    s_queue.push_back({ id, action, x, y });
}
void androidPadButton(unsigned int bit, bool down) {
    std::lock_guard<std::mutex> l(s_lock);
    if (down) { s_padBits |= bit; s_padHit |= bit; } else s_padBits &= ~bit;
}
void androidPadAxes(float lx, float ly, float rx, float ry, float lt, float rt, float hx, float hy) {
    const float a[8] = { lx, ly, rx, ry, lt, rt, hx, hy };
    std::lock_guard<std::mutex> l(s_lock);
    memcpy(s_axes, a, sizeof a);
    if (fabsf(lx) + fabsf(ly) > 0.2f) s_stick = true;
}
void androidLook(float dx, float dy) {
    std::lock_guard<std::mutex> l(s_lock);
    s_turnX += dx; s_turnY += dy;
}

void inputPcWidget(float x, float y, float w, float h, bool focused, int kind, float value) {
    float sx, sy;
    glesUiShift(&sx, &sy);
    int& n = s_drawnN[s_cur];
    if (n < 128) s_drawn[s_cur][n++] = { x + sx, y + sy, w, h, focused, kind, value, s_clipT, s_clipB };
}
void inputTouchClip(float x, float y, float w, float h, float up) {
    float sx;
    glesUiShift(&sx, &s_clipShift);
    g_renderer.StateSetScissor((int)x, (int)y, (int)w, (int)h);
    s_clipT = y + s_clipShift; s_clipB = s_clipT + h;
    const float k = glesUiScale();
    glesSlide(s_clipShift - floorf(up * k + 0.5f) / k);
}
void inputTouchClipEnd() {
    glesSlide(s_clipShift);
    g_renderer.StateSetScissor(0, 0, 480, 272);
    s_clipT = -1e6f; s_clipB = 1e6f;
}
void inputTouchIcon(int art, unsigned int btn) {
    int& n = s_iconN[s_cur];
    if (n < 16 && art >= 0) s_icon[s_cur][n++] = { art, btn, -1, 0, 0, 0, 0, 0 };
}
int inputTouchDrag(float* x, float* y) { const int d = s_drag; s_drag = 0; *x = s_dragX; *y = s_dragY; return d; }
void inputTouchRowIcon(int art, int row, float x, float y, float h) {
    int& n = s_iconN[s_cur];
    if (n >= 16) return;
    float ox, oy;
    float sx, sy;
    glesToCanvas(0, 0, &ox, &oy);
    glesUiShift(&sx, &sy);
    const float k = glesUiScale(), px = fmaxf(1, floorf(h * k / 18));
    s_icon[s_cur][n++] = { art, 0, row, floorf((x + sx - ox) * k), floorf((y + sy - oy) * k + (h * k - 18 * px) / 2), px,
                               (s_clipT - oy) * k, (s_clipB - oy) * k };
}
int inputTouchRowTaken() { const int r = s_rowTapped; s_rowTapped = -1; return r; }
void touchLayoutReset() { for (auto& g : s_lay) g[0] = g[1] = -1; }
void touchLayoutGet(char* out, int n) {
    for (int g = 0, at = 0; g < GROUPS && at < n; g++) at += snprintf(out + at, n - at, g ? ",%d,%d" : "%d,%d", s_lay[g][0], s_lay[g][1]);
}
void touchLayoutSet(const char* s) {
    for (auto& g : s_lay) {
        int x, y, used = 0;
        if (sscanf(s, "%d,%d%n", &x, &y, &used) != 2) return;
        const bool ok = x >= 0 && y >= 0 && x <= 10000 && y <= 10000;
        g[0] = ok ? x : -1; g[1] = ok ? y : -1;
        s += used;
        if (*s == ',') s++;
    }
}
void inputTouchHint(float x, float y, float w, float h, unsigned int btn) {
    float sx, sy;
    glesUiShift(&sx, &sy);
    int& n = s_hintN[s_cur];
    if (n < 16 && btn) s_hint[s_cur][n++] = { x + sx, y + sy, w, h, btn };
}
void inputTouchHotbar(float x, float y, float w, float h) {
    float sx, sy;
    glesUiShift(&sx, &sy);
    s_hot[0] = x + sx; s_hot[1] = y + sy; s_hot[2] = w; s_hot[3] = h;
}
bool inputTouchActive() { return s_touch; }
bool inputTouchMayBlock() {
    if (!s_touch || s_guard) return true;
    for (const Finger& f : s_f) if (f.on && f.role == R_BUTTON && (f.bit & BTN_LTRIGGER)) return true;
    return false;
}
bool inputTouchFocusShown() { return !s_touch || s_pressing; }
void inputTouchHold(unsigned int btn) { s_holdBtn = btn; }
bool inputTouchPointer() { return s_container; }
bool androidMenuJump() { return s_jump; }
bool androidFocusedField(float* top, float* bottom) {
    const int l = s_cur ^ 1;
    for (int i = s_drawnN[l] - 1; i >= 0; i--)
        if (s_drawn[l][i].focused) { *top = s_drawn[l][i].y; *bottom = *top + s_drawn[l][i].h; return true; }
    return false;
}
void inputPcOwnCursor() {}
void inputPcModal() { s_drawnN[s_cur] = 0; }
int inputPcWheel() { return 0; }
bool inputPcPointer(float* x, float* y) {
    s_containerAsked = true;
    *x = s_mx; *y = s_my;
    return s_moved;
}

bool inputTouchCrosshair() { return g_splitControls != 0; }
bool inputTouchAiming() { return s_touch && !g_splitControls && s_pickX >= 0 && (int)(s_pickUntil - s_now) >= 0; }

void inputTouchPick(float* yRot, float* xRot) {
    extern int g_thirdPerson;
    if (g_thirdPerson || !inputTouchAiming()) return;
    int W, H;
    androidScreen(&W, &H);
    const float t = glesWorldTan();
    const float tx = (2 * s_pickX / W - 1) * t * glesAspect(), ty = (1 - 2 * s_pickY / H) * t;
    const float D = 3.14159265f / 180;
    const float cy = cosf(*yRot * D), sy = sinf(*yRot * D), cp = cosf(*xRot * D), sp = sinf(*xRot * D);

    const float x = -cp * sy - cy * tx + sp * sy * ty, y = sp + cp * ty, z = cp * cy - sy * tx - sp * cy * ty;
    *yRot = atan2f(-x, z) / D;
    *xRot = asinf(y / sqrtf(x * x + y * y + z * z)) / D;
}

void inputInit() { s_touch = !g_androidXperiaPlay; }

bool inputSecondPad() { return false; }
void inputPeekPlayer(int slot, InputPad* pad) {
    if (!slot) { inputPeek(pad); return; }
    pad->buttons = 0; pad->lx = pad->ly = pad->rx = pad->ry = 128;
}
void inputPeek(InputPad* pad) {
    static unsigned int hit = 0;
    unsigned int b;
    if (g_renderer.FrameId() != s_frame) {
        s_frame = g_renderer.FrameId();
        perFrame();
        std::lock_guard<std::mutex> l(s_lock);
        hit = s_padHit; s_padHit = 0;
    }
    float a[8];
    {
        std::lock_guard<std::mutex> l(s_lock);
        b = s_padBits | hit; memcpy(a, s_axes, sizeof a);
        if (s_turnX || s_turnY) s_touch = false;
        if (s_gameplay) { s_lookX += s_turnX; s_lookY += s_turnY; }
        s_turnX = s_turnY = 0;
    }
    if (a[4] > 0.4f) b |= BTN_LTRIGGER;
    if (a[5] > 0.4f) b |= BTN_RTRIGGER;
    if (a[6] < -0.5f) b |= BTN_LEFT;
    if (a[6] > 0.5f) b |= BTN_RIGHT;
    if (a[7] < -0.5f) b |= BTN_UP;
    if (a[7] > 0.5f) b |= BTN_DOWN;
    if (g_controlScheme == SCHEME_VITA)
        b = (b & ~(BTN_L1 | BTN_R1)) | (b & BTN_L1 ? BTN_LTRIGGER : 0) | (b & BTN_R1 ? BTN_RTRIGGER : 0);
    if (g_androidXperiaPlay && !s_stick && s_gameplay) {
        const unsigned int d = b & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT);
        if (d) {
            a[0] = (float)!!(d & BTN_RIGHT) - !!(d & BTN_LEFT);
            a[1] = (float)!!(d & BTN_DOWN) - !!(d & BTN_UP);
            s_touch = false; s_crouch = false;
            b &= ~d;
        }
    }
    pad->lx = axis(a[0]); pad->ly = axis(a[1]); pad->rx = axis(a[2]); pad->ry = axis(a[3]);
    if (!pad->rx && !pad->ry) pad->rx = 1;
    if ((b & ~ANDROID_BACK) || fabsf(a[0]) + fabsf(a[1]) + fabsf(a[2]) + fabsf(a[3]) > 0.2f) { s_touch = false; s_crouch = false; }

    static unsigned int backBit = 0;
    if (!(b & ANDROID_BACK)) backBit = 0;
    else if (!backBit) backBit = s_gameplay ? BTN_START : menuFaceSwap(BTN_CIRCLE);
    b = (b & ~ANDROID_BACK) | backBit | s_bits | s_synth;

    extern int g_southpaw;
    unsigned char& wx = g_southpaw ? pad->rx : pad->lx;
    unsigned char& wy = g_southpaw ? pad->ry : pad->ly;
    if (s_row) wy = 1;
    if (s_dir >= 0) {
        const int c = s_dir % 3, r = s_dir / 3;
        if (c != 1) wx = c ? 255 : 1;
        if (r != 1) wy = r ? 255 : 1;
    }
    pad->buttons = b;
}
void inputPcTake(InputPcExtra* out) {
    s_taken = true;
    memset(out, 0, sizeof *out);
    out->lookX = (int)s_lookX; out->lookY = (int)s_lookY;
    s_lookX -= out->lookX; s_lookY -= out->lookY;
    out->slotSet = s_slot;
    s_slot = -1;
}
void inputRead(InputPad* pad) { inputPeek(pad); }
bool inputStripSystem(InputPad*) { return false; }

void androidDrawOverlay(int W, int H) {
    const bool game = s_gameplay && s_taken;
    const bool edit = !game && g_touchEdit;
    if (!s_touch || (!game && !edit && !s_iconN[s_cur])) return;
    static std::vector<unsigned int> art;
    static int aw = 0, ah = 0;
    if (art.empty()) {
        art.assign(1, 0);
        png_image img;
        memset(&img, 0, sizeof img);
        img.version = PNG_IMAGE_VERSION;
        FILE* f = fopen("data/images/gui/touch.png", "rb");
        if (f && png_image_begin_read_from_stdio(&img, f)) {
            img.format = PNG_FORMAT_RGBA;
            aw = img.width; ah = img.height;
            art.resize((size_t)aw * ah);
            if (!png_image_finish_read(&img, 0, art.data(), 0, 0)) aw = 0;
            fclose(f);

            const int top = 128;
            ah = 256;
            art.resize((size_t)aw * ah);
            for (int y = 0; y < 128; y++)
                for (int x = 0; x < 128; x++) {
                    const float r = sqrtf((x - 63.5f) * (x - 63.5f) + (y - 63.5f) * (y - 63.5f));
                    auto in = [&](float edge) { const float v = edge - r + 0.5f; return v < 0 ? 0 : v > 1 ? 1 : v; };
                    art[(top + y) * aw + x] = (unsigned int)((in(62) - in(58.9f)) * 255) << 24 | 0xFFFFFFu;
                    art[(top + y) * aw + 128 + x] = (unsigned int)(in(58.9f) * 255) * 0x01010101u;
                }
        }
    }
    if (!aw) return;
    const Place p = place(W, H);
    GlesQuad q[24];
    int n = 0;
    auto put = [&](float x, float y, int sx, int sy, int size, bool down) {
        q[n++] = { x, y, size * p.art, size * p.art, (float)sx, (float)sy, (float)size, (float)size, (unsigned int)(g_touchOpacity * 255 / 100) << 24 | (down ? 0xC0C0C0u : 0xFFFFFFu), 0 };
    };
    if (!game && !edit) {
        for (int i = 0, k = 0; i < s_iconN[s_cur]; i++) {
            const Icon& c = s_icon[s_cur][i];
            bool down = false;
            for (const Finger& f : s_f) if (f.on && f.role == R_HINT && f.bit == c.btn && f.row == c.row) down = true;
            const float x = c.row >= 0 ? c.x : iconX(p, k++, s_cur);
            put(x, c.row >= 0 ? c.y : p.my, c.art % 12 * 20, 64 + c.art / 12 * 20, 18, down);
            if (c.row >= 0) {
                GlesQuad& r = q[n - 1];
                const float y0 = fmaxf(c.y, c.top), y1 = fminf(c.y + 18 * c.px, c.bottom);
                if (y1 <= y0) { n--; continue; }
                r.w = 18 * c.px; r.y = y0; r.h = y1 - y0;
                r.sy += (y0 - c.y) / c.px; r.sh = r.h / c.px;
            }
        }
        glesOverlayDraw(art.data(), aw, ah, q, n);
        return;
    }
    const int ride = edit ? 0 : gameModeTouchRide();
    const bool fly = !edit && flying();
    if (ride == 1 || ride == 2)
        for (int i = 0; i < 3 - ride; i++) {
            put(i ? p.rx : p.lx, i ? p.ry : p.ly, 0, 0, 26, (s_row & (i + 1)) != 0);
            q[n - 1].w = q[n - 1].h = 2 * p.cell;
        }
    const bool fwd = !ride && s_dir >= 0 && s_dir < 3;
    if (fwd) { put(p.dx, p.dy, 0, 26, 26, s_dir == 0); put(p.dx + 2 * p.cell, p.dy, 26, 26, 26, s_dir == 2); }
    if (!ride) {
    put(p.dx + p.cell, p.dy, 0, 0, 26, s_dir == 1 && !s_northJump);
    put(p.dx, p.dy + p.cell, 26, 0, 26, s_dir == 3 || s_dir == 6);
    put(p.dx + p.cell, p.dy + 2 * p.cell, 52, 0, 26, s_dir >= 6);
    put(p.dx + 2 * p.cell, p.dy + p.cell, 78, 0, 26, s_dir == 5 || s_dir == 8);
    auto jump = [&](float x, float y) { put(x, y, 104, 0, 26, (s_bits & BTN_CROSS) != 0); };
    auto crouch = [&](float x, float y) { put(x, y, s_crouch ? 156 : 130, 26, 26, s_crouch); };
    if (!fly) { if (g_touchSwap) jump(p.dx + p.cell, p.dy + p.cell); else crouch(p.dx + p.cell, p.dy + p.cell); }
    if (fly) {
        put(p.bx, p.fy - p.cell, 52, 26, 26, (s_bits & BTN_CROSS) != 0);
        put(p.bx, p.fy, 104, 26, 26, false);
        put(p.bx, p.fy + p.cell, 78, 26, 26, (s_bits & BTN_R3) != 0);
    } else if (g_touchSwap) crouch(p.bx, p.jy);
    else jump(p.bx, p.jy);
    }
    if (edit || (!ride && gameModeTouchBlocks())) put(p.sx, p.sy, 182, 26, 26, (s_bits & BTN_LTRIGGER) != 0);
    put(p.px, p.py, 172, 0, 18, false);
    put(p.vx, p.vy, 180 + 20 * (edit ? 0 : g_thirdPerson), 64, 18, false);
    put(p.ix, p.iy, 192, 0, 18, false);
    const bool creative = g_level.player && g_level.player->inventory->isCreative();
    put(p.cx, p.cy, creative ? 160 : 212, creative ? 64 : 0, 18, false);
    if (edit) {
        put(p.mx, p.my, 0, 64, 18, false);
        for (int i = 1; i < 3; i++) {
            put(p.mx + (p.mstep > 0 ? i : 3 - i) * p.mstep, p.my, i * 20, 64, 18, false);
            q[n - 1].abgr = (q[n - 1].abgr >> 25) << 24 | 0xFFFFFFu;
        }
    }
    if (edit && s_editing >= 0) {
        Place r = p;
        float *x, *y, size;
        group(r, s_editing, &x, &y, &size);
        for (int i = 0; i < n; i++)
            q[i].abgr = in(q[i].x, q[i].y, *x, *y, size, size) ? 0xFFFFFFFFu : (q[i].abgr & 0xFF000000u) | 0xA0A0A0u;
    }

    if (!g_splitControls && s_ring > 0) {
        const float r = 40 * fmaxf(glesUiScale(), 1),
                    g = g_mining.active ? r * (0.5f + 0.5f * g_mining.progress) * 126 / 128 : 0;
        q[n++] = { s_ringX - r, s_ringY - r, 2 * r, 2 * r, 0, 128, 128, 128, (unsigned int)(s_ring * 204) << 24 | 0xFFFFFFu, 1 };
        if (g > 0) q[n++] = { s_ringX - g, s_ringY - g, 2 * g, 2 * g, 129, 129, 126, 126, 0xFFFFFFFFu, 2 };
    }
    glesOverlayDraw(art.data(), aw, ah, q, n);
}
