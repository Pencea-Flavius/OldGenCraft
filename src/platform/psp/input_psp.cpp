
#include "platform/input.h"
#include <pspctrl.h>

#define SAME(n) static_assert((unsigned)BTN_##n == (unsigned)PSP_CTRL_##n, "BTN_" #n " != PSP_CTRL_" #n);
SAME(SELECT)
SAME(START)
SAME(UP)
SAME(RIGHT)
SAME(DOWN)
SAME(LEFT)
SAME(LTRIGGER)
SAME(RTRIGGER)
SAME(TRIANGLE)
SAME(CIRCLE)
SAME(CROSS)
SAME(SQUARE)
SAME(L3)
SAME(R3)
SAME(L1)
SAME(R1)
#undef SAME

void inputInit() {
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}

static void fromSce(const SceCtrlData& d, InputPad* pad) {
    pad->buttons = d.Buttons;
    pad->lx = d.Lx; pad->ly = d.Ly;
    pad->rx = d.Rx; pad->ry = d.Ry;
}

void inputRead(InputPad* pad) {
    SceCtrlData d;
    sceCtrlReadBufferPositive(&d, 1);
    fromSce(d, pad);
}

void inputPeek(InputPad* pad) {
    SceCtrlData d;
    sceCtrlPeekBufferPositive(&d, 1);
    fromSce(d, pad);
}

bool inputStripSystem(InputPad* pad) {

    const bool systemFrame = (pad->buttons & (PSP_CTRL_HOME | PSP_CTRL_HOLD)) != 0;
    if (systemFrame) {
        pad->buttons = 0;
        pad->lx = pad->ly = 128;
        pad->rx = pad->ry = 128;
    }

    pad->buttons &= ~(PSP_CTRL_HOME | PSP_CTRL_HOLD |
                      PSP_CTRL_NOTE | PSP_CTRL_SCREEN |
                      PSP_CTRL_VOLUP | PSP_CTRL_VOLDOWN |
                      PSP_CTRL_WLAN_UP | PSP_CTRL_REMOTE |
                      PSP_CTRL_DISC | PSP_CTRL_MS);
    return systemFrame;
}
