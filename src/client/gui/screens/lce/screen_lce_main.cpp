
#include "client/gui/screens/lce/lce_screen.h"
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include "platform/input.h"
#include "render/render_manager.h"

void appRequestExit();

namespace {

const char* kItems[] = {
    "Play Game",
    "Achievements",
    "Help & Options",
    "Exit Game",
};
const int kCount = (int)(sizeof(kItems) / sizeof(kItems[0]));

class MainScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void MainScreen::renderContent(LceState& s) {
    lceLogo();
    if (s.splash) {

        float cx, cy, box;
        lceSplashSpot(&cx, &cy, &box);
        lceSplash(cx, cy, s.splash, s.timeSec, box);
    }

    for (int i = 0; i < kCount; i++) {

        lceButton(LCE_BTN_X, LCE_BTN_Y0 + i * LCE_BTN_STEP, kItems[i],
                  s.mainSel == i, true);
    }

    lceTooltips("Select", 0, 0, 0, 0, 0, 0, 0, 0, s.padHeld);
}

void MainScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;
    if (pressed & BTN_UP)   s.mainSel = (s.mainSel + kCount - 1) % kCount;
    if (pressed & BTN_DOWN) s.mainSel = (s.mainSel + 1) % kCount;

    if (pressed & BTN_CROSS) {
        switch (s.mainSel) {
            case 0: lceGoTo(s, LCE_STARTGAME);   break;
            case 1: lceGoTo(s, LCE_ACHIEVEMENTS); break;
            case 2: lceGoTo(s, LCE_HELPOPTIONS); break;
            default: appRequestExit();           break;
        }
    }
}

MainScreen s_screen;

}

LceScreen& lceMainScreen() { return s_screen; }
