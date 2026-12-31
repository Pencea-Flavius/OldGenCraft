
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include "client/gui/screens/skin_page.h"
#include "client/gui/screens/control_scheme.h"

#include "platform/input.h"
#include "world/level/local_players.h"

namespace {

const char* kItems[] = {
    "Change Skin",
    "How To Play",
    "Controls",
    "Settings",
};

#define kCount (currentPlayerSlot() > 0 ? 3 : 4)

class HelpOptionsScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void HelpOptionsScreen::renderContent(LceState& s) {
    lceLogo();
    for (int i = 0; i < kCount; i++) {

        lceButton(LCE_BTN_X, LCE_BTN_Y0 + i * LCE_BTN_STEP, kItems[i],
                  s.helpSel == i, true);
    }
    lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
}

void HelpOptionsScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;
    if (pressed & BTN_UP)   s.helpSel = (s.helpSel + kCount - 1) % kCount;
    if (pressed & BTN_DOWN) s.helpSel = (s.helpSel + 1) % kCount;

    if (pressed & BTN_CIRCLE) { lceGoBack(s); return; }
    if (pressed & BTN_CROSS) {

        if (s.helpSel == 0)      skinPageOpen();
        else if (s.helpSel == 1) lceGoTo(s, LCE_HOWTOPLAY);
        else if (s.helpSel == 2) controlsPageOpen();
        else if (s.helpSel == 3) lceGoTo(s, LCE_SETTINGS);
    }
}

HelpOptionsScreen s_screen;

}

LceScreen& lceHelpOptionsScreen() { return s_screen; }
