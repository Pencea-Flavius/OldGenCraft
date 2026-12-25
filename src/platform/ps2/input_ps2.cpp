
#include "platform/input.h"
#include <libpad.h>
#include <loadfile.h>

namespace {
alignas(64) char s_padBuf[256];
bool s_open = false, s_analogSet = false;

void neutral(InputPad* pad) {
    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
}
}

void inputInit() {

    extern bool g_ps2OwnIop;
    if (!g_ps2OwnIop) {
        SifLoadModule("rom0:SIO2MAN", 0, 0);
        SifLoadModule("rom0:PADMAN", 0, 0);
    }
    if (padInit(0) != 1) return;
    s_open = padPortOpen(0, 0, s_padBuf) != 0;
}

void inputPeek(InputPad* pad) {
    neutral(pad);
    if (!s_open) return;
    const int state = padGetState(0, 0);
    if (state != PAD_STATE_STABLE && state != PAD_STATE_FINDCTP1) {
        if (state == PAD_STATE_DISCONN) s_analogSet = false;
        return;
    }

    if (!s_analogSet && state == PAD_STATE_STABLE) {
        padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
        s_analogSet = true;
        return;
    }
    struct padButtonStatus st;
    if (padRead(0, 0, &st) == 0) return;
    pad->buttons = 0xFFFFu ^ st.btns;
    if ((st.mode >> 4) == 0x7) {
        pad->lx = st.ljoy_h; pad->ly = st.ljoy_v;
        pad->rx = st.rjoy_h; pad->ry = st.rjoy_v;

        if (!pad->rx && !pad->ry) pad->rx = 1;
    }
}

void inputRead(InputPad* pad) { inputPeek(pad); }
bool inputStripSystem(InputPad*) { return false; }
