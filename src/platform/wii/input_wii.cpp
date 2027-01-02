
#include "platform/input.h"
#include "world/level/level.h"
#include <gccore.h>
#if defined(REMOTE_POINTER)
#include <wiiuse/wpad.h>
#include "client/gui/screens/skin_page.h"
#include "client/gui/ui_large.h"
#include "platform/menu_pointer.h"
#include "platform/sys.h"
#include "render/render_manager.h"
#endif

#if defined(REMOTE_POINTER)

extern "C" {
int __real_wiiuse_read_data(wiimote_t* wm, unsigned char* buf, uint addr, uword len, cmd_blk_cb cb);
int wiiuse_write_data(wiimote_t* wm, uint addr, unsigned char* data, unsigned char len, cmd_blk_cb cb);
}
namespace {
const uint EXP_DATA = 0x04A40020, EXP_WAKE1 = 0x04A400F0, EXP_WAKE2 = 0x04A400FB;
const uword EXP_BYTES = 224;
cmd_blk_cb s_expDone = 0;
int s_expTries = 0;
void expRead(wiimote_t* wm, unsigned char* data, uword len) {
    const unsigned char* id = data + 220;
    const bool blank = len < EXP_BYTES || !(id[0] | id[1] | id[2] | id[3]) || (id[0] & id[1] & id[2] & id[3]) == 0xFF;
    if (blank && s_expTries++ < 200) {
        unsigned char on = 0x55, off = 0;
        wiiuse_write_data(wm, EXP_WAKE1, &on, 1, 0);
        wiiuse_write_data(wm, EXP_WAKE2, &off, 1, 0);
        if (__real_wiiuse_read_data(wm, data, EXP_DATA, EXP_BYTES, expRead)) return;
    }
    s_expDone(wm, data, len);
}
}
extern "C" int __wrap_wiiuse_read_data(wiimote_t* wm, unsigned char* buf, uint addr, uword len, cmd_blk_cb cb) {
    if (addr != EXP_DATA || len != EXP_BYTES || !cb) return __real_wiiuse_read_data(wm, buf, addr, len, cb);
    s_expDone = cb;
    s_expTries = 0;
    return __real_wiiuse_read_data(wm, buf, addr, len, expRead);
}
#endif

int  g_wiiPad = 0;
bool g_wiiPlaying = false;
bool g_wiiNunchuk = false;
PLAYER_STATE(g_wiiPad) PLAYER_STATE(g_wiiPlaying) PLAYER_STATE(g_wiiNunchuk)
int  g_wiiRemoteMap = 0;
PLAYER_STATE(g_wiiRemoteMap)

extern int g_splitVertical;
bool playerInHalf();

namespace {
bool s_taken = false;
int s_which = -1;
PLAYER_STATE(s_taken) PLAYER_STATE(s_which)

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

void stick(const joystick_t& j, unsigned char* x, unsigned char* y, int full = 0) {
    const int cx = (int)j.pos.x - (int)j.center.x, cy = (int)j.pos.y - (int)j.center.y;
    int rx = ((int)j.max.x - (int)j.min.x) / 2, ry = ((int)j.max.y - (int)j.min.y) / 2;
    if (full && rx > full) rx = full;
    if (full && ry > full) ry = full;
    if (rx <= 0 || ry <= 0) return;
    *x = axis(cx, rx);
    *y = axis(-cy, ry);
}
bool pushed(const InputPad& p) {
    return p.lx < 80 || p.lx > 176 || p.ly < 80 || p.ly > 176;
}

unsigned int s_frame = ~0u, s_heldWas = 0, s_mute = 0, s_second = 0, s_noneUs = 0;
bool s_ir = false;
bool s_seen = false;
bool s_keys = false;
float s_keysX = 0, s_keysY = 0, s_hovX = 0, s_hovY = 0;
bool s_container = false, s_containerAsked = false, s_ownAsked = false;
InputPad s_last;
unsigned int s_lookUs = 0;
float s_ease = 0;

PLAYER_STATE(s_frame) PLAYER_STATE(s_heldWas) PLAYER_STATE(s_mute) PLAYER_STATE(s_second) PLAYER_STATE(s_noneUs)
PLAYER_STATE(s_ir) PLAYER_STATE(s_seen) PLAYER_STATE(s_keys) PLAYER_STATE(s_keysX) PLAYER_STATE(s_keysY)
PLAYER_STATE(s_hovX) PLAYER_STATE(s_hovY) PLAYER_STATE(s_container) PLAYER_STATE(s_containerAsked) PLAYER_STATE(s_ownAsked)
PLAYER_STATE(s_last) PLAYER_STATE(s_lookUs) PLAYER_STATE(s_ease)
PLAYER_STATE(s_moved) PLAYER_STATE(s_drawn) PLAYER_STATE(s_drawnN) PLAYER_STATE(s_cur) PLAYER_STATE(s_mx) PLAYER_STATE(s_my)
PLAYER_STATE(s_tx) PLAYER_STATE(s_ty) PLAYER_STATE(s_clickPending) PLAYER_STATE(s_dragging) PLAYER_STATE(s_tries)
PLAYER_STATE(s_lastDir) PLAYER_STATE(s_synth) PLAYER_STATE(s_lastSynth)

void askPointer(int port, const WPADData* w) {
    const unsigned int now = sysTimeUs();
    if (!w || w->exp.type != WPAD_EXP_NONE) s_noneUs = now;
    const bool want = w && (w->exp.type == WPAD_EXP_NUNCHUK || (w->exp.type == WPAD_EXP_NONE && now - s_noneUs > 3000000u));
    if (want == s_ir) return;
    s_ir = want;
    WPAD_SetDataFormat(port, want ? WPAD_FMT_BTNS_ACC_IR : WPAD_FMT_BTNS);
    if (want) WPAD_SetVRes(port, 640, 480);
}

void movePointer(const WPADData* w) {
    const bool was = s_seen;
    s_seen = s_ir && w->ir.valid;
    if (!s_seen) { s_tx = -1; s_clickPending = false; return; }
    float x = w->ir.x - (640 - 480) / 2, y = w->ir.y - (480 - 272) / 2;
#if MAX_LOCAL_PLAYERS > 1
    if (playerInHalf()) {
        const float off = g_level.currentPlayerIdx() ? 0.25f : -0.25f;
        if (g_splitVertical) x -= off * 640; else y -= off * 480;
    }
#endif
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
        if (!g_wiiRemoteMap) return mapped(b, kPlay);

        const unsigned int two = WPAD_BUTTON_1 | WPAD_BUTTON_2 | WPAD_BUTTON_HOME;
        s_second = (s_second & b) | (b & WPAD_NUNCHUK_BUTTON_C ? edge & two : 0);
        static const Map kStick[] = {
            { WPAD_BUTTON_A, BTN_R3 }, { WPAD_BUTTON_MINUS, BTN_L1 }, { WPAD_BUTTON_PLUS, BTN_R1 },
            { WPAD_BUTTON_1, BTN_TRIANGLE }, { WPAD_BUTTON_2, BTN_SQUARE }, { WPAD_BUTTON_HOME, BTN_START },
            { WPAD_NUNCHUK_BUTTON_C, BTN_CROSS } };
        static const Map kSecond[] = { { WPAD_BUTTON_1, BTN_CIRCLE }, { WPAD_BUTTON_2, BTN_L3 }, { WPAD_BUTTON_HOME, BTN_SELECT } };
        const bool left = g_wiiRemoteMap == 2;
        return mapped(s_second ? b & ~(s_second | WPAD_NUNCHUK_BUTTON_C) : b, kStick) | mapped(s_second, kSecond)
             | (b & WPAD_BUTTON_B ? left ? BTN_LTRIGGER : BTN_RTRIGGER : 0)
             | (b & WPAD_NUNCHUK_BUTTON_Z ? left ? BTN_RTRIGGER : BTN_LTRIGGER : 0);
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
    const float k = g_menuBig && skinPageIsOpen() ? 2.0f : g_uiBig ? guiLargeScale() : 1.0f;
    if (on) { *x = 240 + (*x - 240) / k; *y = 136 + (*y - 136) / k; }
    return on;
}
bool inputPointerShown(float* x, float* y, bool* playing) {
    *x = s_mx; *y = s_my;
    *playing = g_wiiPlaying;
    if (g_wiiPad < 2 || !s_seen || s_keys || s_ownAsked) return false;
    if (!g_wiiPlaying) return true;
    if (g_wiiRemoteMap) return false;
    const float dx = (s_mx - 240) / 240, dy = (s_my - 136) / 240;
    return dx * dx + dy * dy > 0.16f * 0.16f;
}
#endif

void inputPointerLook(float* x, float* y) {
    s_taken = true;
    *x = *y = 0;
#if defined(REMOTE_POINTER)
    const unsigned int now = sysTimeUs();
    float dt = (now - s_lookUs) * 1e-6f;
    s_lookUs = now;
    if (dt > 0.1f) { dt = 0; s_ease = 0; }
    if (g_wiiPad < 2 || !s_seen || g_wiiRemoteMap) return;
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

static void peek(int port, InputPad* pad) {
#if defined(REMOTE_POINTER)
    if (g_renderer.FrameId() == s_frame) { *pad = s_last; return; }
    s_frame = g_renderer.FrameId();
#endif
    const bool changed = g_wiiPlaying != s_taken;
    g_wiiPlaying = s_taken;
    s_taken = false;
    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;

    PAD_ScanPads();
    unsigned int gc = PAD_ButtonsHeld(port);

    if (PAD_TriggerL(port) > 60) gc |= PAD_TRIGGER_L;
    if (PAD_TriggerR(port) > 60) gc |= PAD_TRIGGER_R;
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
    pad->lx = axis(PAD_StickX(port), 72);
    pad->ly = axis(-PAD_StickY(port), 72);
    pad->rx = axis(PAD_SubStickX(port), 60);
    pad->ry = axis(-PAD_SubStickY(port), 60);

    if (gc) s_which = 0;

#if defined(REMOTE_POINTER)
    WPAD_ScanPads();
    unsigned int ext = 0;
    const bool there = WPAD_Probe(port, &ext) == WPAD_ERR_NONE;
    const WPADData* w = there ? WPAD_Data(port) : 0;
    askPointer(port, w);
    const unsigned int b = w ? WPAD_ButtonsHeld(port) : 0;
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

        const bool wiiU = w->exp.classic.type == 2;
        stick(w->exp.classic.ljs, &pad->lx, &pad->ly, wiiU ? 0 : 20);
        stick(w->exp.classic.rjs, &pad->rx, &pad->ry, wiiU ? 0 : 10);
    }
#endif
    if (pad->buttons & BTN_DOWN) pad->buttons |= BTN_R3;
    if (pad->buttons & BTN_UP)   pad->buttons |= BTN_L3;
#if defined(REMOTE_POINTER)
    if (changed) s_mute = b;
    if (w && !classic) {
        const bool stickLook = g_wiiPlaying && g_wiiRemoteMap;
        if (g_wiiNunchuk) stick(w->exp.nunchuk.js, stickLook ? &pad->rx : &pad->lx, stickLook ? &pad->ry : &pad->ly);
        if (stickLook) {
            const int x = !!(b & WPAD_BUTTON_RIGHT) - !!(b & WPAD_BUTTON_LEFT), y = !!(b & WPAD_BUTTON_DOWN) - !!(b & WPAD_BUTTON_UP);
            if (x) pad->lx = axis(x, 1);
            if (y) pad->ly = axis(y, 1);
        }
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
void inputPeek(InputPad* pad) { peek(g_level.currentPlayerIdx(), pad); }
#if MAX_LOCAL_PLAYERS > 1
bool inputSecondPad() {
#if defined(REMOTE_POINTER)
    unsigned int ext;
    if (WPAD_Probe(1, &ext) == WPAD_ERR_NONE) return true;
#endif
    return PAD_ScanPads() & 2;
}
void inputPeekPlayer(int port, InputPad* pad) {
    if (port == g_level.currentPlayerIdx()) { peek(port, pad); return; }

    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
    PAD_ScanPads();
    bool start = PAD_ButtonsHeld(port) & PAD_BUTTON_START;
#if defined(REMOTE_POINTER)
    unsigned int ext;
    WPAD_ScanPads();
    if (WPAD_Probe(port, &ext) == WPAD_ERR_NONE) start |= (WPAD_ButtonsHeld(port) & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME | WPAD_CLASSIC_BUTTON_PLUS)) != 0;
#endif
    if (start) pad->buttons = BTN_START;
}
#endif
void inputRead(InputPad* pad) { inputPeek(pad); }
bool inputStripSystem(InputPad*) { return false; }
