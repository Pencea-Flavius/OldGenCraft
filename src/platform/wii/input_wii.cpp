
#include "platform/input.h"
#include <gccore.h>
#if defined(REMOTE_POINTER)
#include <wiiuse/wpad.h>
#include "platform/menu_pointer.h"
#include "platform/sys.h"
#include "render/render_manager.h"
#endif

int  g_wiiPad = 0;
bool g_wiiPlaying = false;
bool g_wiiNunchuk = false;

namespace {
bool s_taken = false;

unsigned char axis(int v, int range) {
    v = 128 + v * 127 / range;
    return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
}
struct Map { unsigned int from, to; };
template <int N> unsigned int mapped(unsigned int held, const Map (&m)[N]) {
    unsigned int b = 0;
    for (const Map& k : m) if (held & k.from) b |= k.to;
    return b;
}

#if defined(REMOTE_POINTER)

void stick(const joystick_t& j, unsigned char* x, unsigned char* y) {
    const int cx = (int)j.pos.x - (int)j.center.x, cy = (int)j.pos.y - (int)j.center.y;
    const int rx = ((int)j.max.x - (int)j.min.x) / 2, ry = ((int)j.max.y - (int)j.min.y) / 2;
    if (rx <= 0 || ry <= 0) return;
    *x = axis(cx, rx);
    *y = axis(-cy, ry);
}
bool pushed(const InputPad& p) {
    return p.lx < 80 || p.lx > 176 || p.ly < 80 || p.ly > 176;
}

unsigned int s_frame = ~0u, s_heldWas = 0, s_mute = 0, s_noneUs = 0;
bool s_ir = false;
bool s_seen = false;
bool s_keys = false;
float s_keysX = 0, s_keysY = 0, s_hovX = 0, s_hovY = 0;
bool s_container = false, s_containerAsked = false, s_ownAsked = false;

void askPointer(const WPADData* w) {
    const unsigned int now = sysTimeUs();
    if (!w || w->exp.type != WPAD_EXP_NONE) s_noneUs = now;
    const bool want = w && (w->exp.type == WPAD_EXP_NUNCHUK || (w->exp.type == WPAD_EXP_NONE && now - s_noneUs > 3000000u));
    if (want == s_ir) return;
    s_ir = want;
    WPAD_SetDataFormat(WPAD_CHAN_0, want ? WPAD_FMT_BTNS_ACC_IR : WPAD_FMT_BTNS);
    if (want) WPAD_SetVRes(WPAD_CHAN_0, 640, 480);
}

void movePointer(const WPADData* w) {
    const bool was = s_seen;
    s_seen = s_ir && w->ir.valid;
    if (!s_seen) { s_tx = -1; s_clickPending = false; return; }
    int spareX, spareY;
    g_renderer.UiSpare(&spareX, &spareY);
    const float x = w->ir.x - spareX, y = w->ir.y - spareY;
    if (!was) { s_mx = x; s_my = y; }
    const float d = fabsf(x - s_mx) + fabsf(y - s_my), k = d < 3 ? 0.25f : d > 12 ? 1.0f : d / 12.0f;
    s_mx += (x - s_mx) * k;
    s_my += (y - s_my) * k;
}

unsigned int remote(const WPADData* w, unsigned int raw, bool stickPushed) {
    s_mute &= raw;
    const unsigned int b = raw & ~s_mute, edge = b & ~s_heldWas;
    if (s_heldWas & ~b & (WPAD_BUTTON_A | WPAD_BUTTON_B)) s_hovX = -1000;
    s_heldWas = b;
    s_container = s_containerAsked; s_containerAsked = false;
    s_ownAsked = false;
    const int last = s_cur;
    s_cur ^= 1;
    s_drawnN[s_cur] = 0;
    movePointer(w);
    s_lastSynth = s_synth;
    s_synth = 0;

    if (g_wiiPlaying) {
        s_tx = -1; s_keys = false;
        static const Map kPlay[] = {
            { WPAD_BUTTON_A, BTN_CROSS }, { WPAD_BUTTON_B, BTN_RTRIGGER }, { WPAD_BUTTON_1, BTN_SELECT },
            { WPAD_BUTTON_MINUS, BTN_TRIANGLE }, { WPAD_BUTTON_PLUS, BTN_SQUARE }, { WPAD_BUTTON_HOME, BTN_START },
            { WPAD_BUTTON_LEFT, BTN_L1 }, { WPAD_BUTTON_RIGHT, BTN_R1 }, { WPAD_BUTTON_UP, BTN_L3 },
            { WPAD_BUTTON_DOWN, BTN_CIRCLE },
            { WPAD_NUNCHUK_BUTTON_Z, BTN_LTRIGGER }, { WPAD_NUNCHUK_BUTTON_C, BTN_R3 } };
        return mapped(b, kPlay);
    }

    static const Map kMenu[] = {
        { WPAD_BUTTON_1, BTN_SQUARE }, { WPAD_BUTTON_2, BTN_TRIANGLE },
        { WPAD_NUNCHUK_BUTTON_Z, BTN_SQUARE }, { WPAD_NUNCHUK_BUTTON_C, BTN_TRIANGLE },
        { WPAD_BUTTON_MINUS, BTN_L1 }, { WPAD_BUTTON_PLUS, BTN_R1 }, { WPAD_BUTTON_HOME, BTN_START },
        { WPAD_BUTTON_LEFT, BTN_LEFT }, { WPAD_BUTTON_RIGHT, BTN_RIGHT }, { WPAD_BUTTON_UP, BTN_UP },
        { WPAD_BUTTON_DOWN, BTN_DOWN } };
    unsigned int out = mapped(b, kMenu);
    if (b & WPAD_BUTTON_B) out |= menuFaceSwap(BTN_CIRCLE);
    const bool a = b & WPAD_BUTTON_A;

    if (stickPushed || (out & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT))) {
        s_keys = true; s_keysX = s_mx; s_keysY = s_my; s_tx = -1; s_clickPending = false;
    } else if (s_keys && s_seen && fabsf(s_mx - s_keysX) + fabsf(s_my - s_keysY) > 10) s_keys = false;

    const bool points = s_seen && !s_keys;

    s_moved = points && fabsf(s_mx - s_hovX) + fabsf(s_my - s_hovY) > 3;
    if (s_moved) { s_hovX = s_mx; s_hovY = s_my; }

    if (!points || s_container || !s_drawnN[last]) {
        s_tx = -1;
        return a ? out | menuFaceSwap(BTN_CROSS) : out;
    }
    menuMouse(s_drawn[last], s_drawnN[last], a, a && (edge & WPAD_BUTTON_A), false);
    return out | s_synth;
}
#endif
}

#if defined(REMOTE_POINTER)
void inputPcOwnCursor() { s_ownAsked = true; }
void inputPcModal() { s_drawnN[s_cur] = 0; }
bool inputPcPointer(float* x, float* y) {
    s_containerAsked = true;
    const bool on = g_wiiPad >= 2 && s_seen && !s_keys;
    *x = on ? s_mx : -1000.0f;
    *y = on ? s_my : -1000.0f;
    return on;
}
bool inputPointerShown(float* x, float* y, bool* playing) {
    *x = s_mx; *y = s_my;
    *playing = g_wiiPlaying;
    if (g_wiiPad < 2 || !s_seen || s_keys || s_ownAsked) return false;
    if (!g_wiiPlaying) return true;
    const float dx = (s_mx - 240) / 240, dy = (s_my - 136) / 240;
    return dx * dx + dy * dy > 0.16f * 0.16f;
}
#endif

void inputPointerLook(float* x, float* y) {
    s_taken = true;
    *x = *y = 0;
#if defined(REMOTE_POINTER)
    static unsigned int s_was = 0;
    static float s_ease = 0;
    const unsigned int now = sysTimeUs();
    float dt = (now - s_was) * 1e-6f;
    s_was = now;
    if (dt > 0.1f) { dt = 0; s_ease = 0; }
    if (g_wiiPad < 2 || !g_wiiNunchuk || !s_seen) return;
    s_ease = fminf(1.0f, s_ease + dt * 2);
    const float DEAD = 0.16f, FULL = 0.85f, SPEED = 180.0f;
    const float dx = (s_mx - 240) / 240, dy = (s_my - 136) / 240, off = sqrtf(dx * dx + dy * dy);
    if (off <= DEAD) return;
    const float t = fminf(1.0f, (off - DEAD) / (FULL - DEAD));
    const float turn = SPEED / 0.15f * t * (0.35f + 0.65f * t) * dt * s_ease;
    *x = dx / off * turn;
    *y = dy / off * turn;
#endif
}

void inputInit() {
    PAD_Init();
#if defined(REMOTE_POINTER)
    WPAD_Init();
#endif
}

void inputPeek(InputPad* pad) {
#if defined(REMOTE_POINTER)
    static InputPad s_last;
    if (g_renderer.FrameId() == s_frame) { *pad = s_last; return; }
    s_frame = g_renderer.FrameId();
#endif
    const bool changed = g_wiiPlaying != s_taken;
    g_wiiPlaying = s_taken;
    s_taken = false;
    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;

    PAD_ScanPads();
    const unsigned int gc = PAD_ButtonsHeld(0);
    static const Map kGc[] = {
        { PAD_BUTTON_A, BTN_CROSS }, { PAD_BUTTON_X, BTN_CIRCLE }, { PAD_BUTTON_B, BTN_SQUARE },
        { PAD_BUTTON_Y, BTN_TRIANGLE }, { PAD_TRIGGER_L, BTN_LTRIGGER }, { PAD_TRIGGER_R, BTN_RTRIGGER },
        { PAD_BUTTON_UP, BTN_UP }, { PAD_BUTTON_DOWN, BTN_DOWN }, { PAD_BUTTON_LEFT, BTN_LEFT },
        { PAD_BUTTON_RIGHT, BTN_RIGHT } };
    pad->buttons |= mapped(gc, kGc);
    if (gc & PAD_BUTTON_START) pad->buttons |= gc & PAD_TRIGGER_Z ? BTN_SELECT : BTN_START;
    else if (gc & PAD_TRIGGER_Z) pad->buttons |= BTN_R1;
    if (g_wiiPlaying && (gc & PAD_BUTTON_LEFT))  pad->buttons |= BTN_L1;
    if (g_wiiPlaying && (gc & PAD_BUTTON_RIGHT)) pad->buttons |= BTN_R1;
    pad->lx = axis(PAD_StickX(0), 72);
    pad->ly = axis(-PAD_StickY(0), 72);
    pad->rx = axis(PAD_SubStickX(0), 60);
    pad->ry = axis(-PAD_SubStickY(0), 60);

    static int s_which = -1;
    if (gc) s_which = 0;

#if defined(REMOTE_POINTER)
    WPAD_ScanPads();
    unsigned int ext = 0;
    const bool there = WPAD_Probe(WPAD_CHAN_0, &ext) == WPAD_ERR_NONE;
    const WPADData* w = there ? WPAD_Data(0) : 0;
    askPointer(w);
    const unsigned int b = w ? WPAD_ButtonsHeld(0) : 0;
    const bool classic = w && w->exp.type == WPAD_EXP_CLASSIC;
    g_wiiNunchuk = w && w->exp.type == WPAD_EXP_NUNCHUK;
    if (w && (b || s_which < 0)) s_which = classic ? 1 : 2;
    if (classic) {
        static const Map kCc[] = {
            { WPAD_CLASSIC_BUTTON_B, BTN_CROSS }, { WPAD_CLASSIC_BUTTON_A, BTN_CIRCLE },
            { WPAD_CLASSIC_BUTTON_Y, BTN_SQUARE }, { WPAD_CLASSIC_BUTTON_X, BTN_TRIANGLE },
            { WPAD_CLASSIC_BUTTON_ZL, BTN_LTRIGGER }, { WPAD_CLASSIC_BUTTON_ZR, BTN_RTRIGGER },
            { WPAD_CLASSIC_BUTTON_FULL_L, BTN_L1 }, { WPAD_CLASSIC_BUTTON_FULL_R, BTN_R1 },
            { WPAD_CLASSIC_BUTTON_HOME, BTN_START }, { WPAD_CLASSIC_BUTTON_PLUS, BTN_START }, { WPAD_CLASSIC_BUTTON_MINUS, BTN_SELECT },
            { WPAD_CLASSIC_BUTTON_UP, BTN_UP }, { WPAD_CLASSIC_BUTTON_DOWN, BTN_DOWN },
            { WPAD_CLASSIC_BUTTON_LEFT, BTN_LEFT }, { WPAD_CLASSIC_BUTTON_RIGHT, BTN_RIGHT } };
        pad->buttons |= mapped(b, kCc);
        stick(w->exp.classic.ljs, &pad->lx, &pad->ly);
        stick(w->exp.classic.rjs, &pad->rx, &pad->ry);
    }
#endif
    if (pad->buttons & BTN_DOWN) pad->buttons |= BTN_R3;
    if (pad->buttons & BTN_UP)   pad->buttons |= BTN_L3;
#if defined(REMOTE_POINTER)
    if (changed) s_mute = b;
    if (w && !classic) {
        if (g_wiiNunchuk) stick(w->exp.nunchuk.js, &pad->lx, &pad->ly);
        pad->buttons |= remote(w, b, g_wiiNunchuk && pushed(*pad));
    } else { s_seen = false; s_heldWas = 0; }
#else
    (void)changed;
#endif
    g_wiiPad = s_which < 0 ? 0 : s_which == 2 && !g_wiiPlaying ? 3 : s_which;

    if (!pad->rx && !pad->ry) pad->rx = 1;
#if defined(REMOTE_POINTER)
    s_last = *pad;
#endif
}
void inputRead(InputPad* pad) { inputPeek(pad); }
bool inputStripSystem(InputPad*) { return false; }
