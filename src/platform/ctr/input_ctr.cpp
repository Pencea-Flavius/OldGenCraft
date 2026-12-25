
#include "platform/input.h"
#include "platform/ctr/ctr_touch.h"
#include "platform/ctr/circle_pad_pro.h"
#include <3ds.h>

bool g_ctrStick2 = false;

int g_circlePadPro = 0;
bool g_new3ds = false;
namespace {
struct Map { unsigned int from, to; };
unsigned char axis(int v, int range) {
    v = 128 + v * 127 / range;
    return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
}
}

bool ctrIsNew() { bool n = false; APT_CheckNew3DS(&n); return n; }
void inputInit() {
    APT_CheckNew3DS(&g_new3ds);
    if (g_new3ds && R_FAILED(irrstInit())) g_new3ds = false;
}
void inputPeek(InputPad* pad) {
    hidScanInput();
    cppSet(g_circlePadPro && !g_new3ds);
    circlePosition right;
    const u32 pro = g_new3ds ? 0 : cppRead(&right);
    const unsigned int h = hidKeysHeld() | (pro & ~CPP_THERE);
    static const Map kMap[] = {
        { KEY_A, BTN_CROSS }, { KEY_B, BTN_CIRCLE }, { KEY_Y, BTN_SQUARE }, { KEY_X, BTN_TRIANGLE },
        { KEY_L, BTN_LTRIGGER }, { KEY_R, BTN_RTRIGGER }, { KEY_ZL, BTN_L1 }, { KEY_ZR, BTN_R1 },
        { KEY_START, BTN_START }, { KEY_SELECT, BTN_SELECT },
        { KEY_DUP, BTN_UP }, { KEY_DDOWN, BTN_DOWN }, { KEY_DLEFT, BTN_LEFT }, { KEY_DRIGHT, BTN_RIGHT } };
    pad->buttons = 0;
    for (const Map& m : kMap) if (h & m.from) pad->buttons |= m.to;
    circlePosition c;
    hidCircleRead(&c);
    pad->lx = axis(c.dx, 150);
    pad->ly = axis(-c.dy, 150);
    pad->rx = pad->ry = 128;
    if (g_new3ds) {
        irrstScanInput();
        irrstCstickRead(&right);
    }
    g_ctrStick2 = g_new3ds || (pro & CPP_THERE);
    if (g_ctrStick2) {
        pad->rx = axis(right.dx, 140);
        pad->ry = axis(-right.dy, 140);
    }
    touchPosition t;
    hidTouchRead(&t);
    const bool keys = (h & (KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT | KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT)) != 0;
    pad->buttons |= ctrTouchFrame((h & KEY_TOUCH) != 0, t.px, t.py, keys);
}
void inputRead(InputPad* pad) { gspWaitForVBlank(); inputPeek(pad); }
bool inputStripSystem(InputPad*) { return false; }
