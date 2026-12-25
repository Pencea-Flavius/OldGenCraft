
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/menu.h"

#include "platform/input.h"

namespace {

const char* kItems[] = {
    "Options",
    "Audio",
    "Control",
    "Graphics",
    "User Interface",
    "Reset to Defaults",
};
const int kCount = (int)(sizeof(kItems) / sizeof(kItems[0]));

const char* const kResetTitle = "Reset Settings";
const char* const kResetText =
    "Are you sure you would like to reset your settings to their default "
    "values?";

class SettingsScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void SettingsScreen::renderContent(LceState& s) {

    lceLogo();
    for (int i = 0; i < kCount; i++)
        lceButton(LCE_BTN_X, LCE_BTN_Y0 + i * LCE_BTN_STEP, kItems[i],
                  s.settingsSel == i, true);
    if (s.confirmReset) {

        lceFill(0.0f, 0.0f, LCE_SCREEN_W, LCE_SCREEN_H, LCE_SHADE);
#if defined(MENU_POINTER)
        inputPcModal();
#endif
        lcePanel(LCE_MSG_X, LCE_MSG_Y, LCE_MSG_W, LCE_MSG_H);
        lceTextFlat(LCE_MSG_X + LCE_MSG_PAD, LCE_MSG_Y + LCE_MSG_PAD,
                    kResetTitle, LCE_PANEL_TEXT, LCE_TEXT_1);
        lceTextWrapped(LCE_MSG_X + LCE_MSG_PAD, LCE_MSG_TEXT_Y,
                       LCE_MSG_W - 2.0f * LCE_MSG_PAD, LCE_LINE_H, kResetText,
                       LCE_PANEL_TEXT, false, false);
        lceButton(LCE_BTN_X, LCE_MSG_BTN_Y, "Cancel", s.confirmSel == 0, true);
        lceButton(LCE_BTN_X, LCE_MSG_BTN_Y + LCE_BTN_STEP, "OK",
                  s.confirmSel == 1, true);
    }

    lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
}

void SettingsScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;

    if (s.confirmReset) {
        if (pressed & (BTN_UP | BTN_DOWN)) s.confirmSel ^= 1;
        if (pressed & BTN_CIRCLE) s.confirmReset = false;
        if (pressed & BTN_CROSS) {
            if (s.confirmSel == 1) { optionsResetDefaults(); optionsCommit(); }
            s.confirmReset = false;
        }
        return;
    }

    if (pressed & BTN_UP)   s.settingsSel = (s.settingsSel + kCount - 1) % kCount;
    if (pressed & BTN_DOWN) s.settingsSel = (s.settingsSel + 1) % kCount;

    if (pressed & BTN_CIRCLE) { lceGoBack(s); return; }
    if (pressed & BTN_CROSS) {
        if (s.settingsSel < LCE_SET_PAGES) {
            s.settingsPage = s.settingsSel;
            lceGoTo(s, LCE_SETTINGS_PAGE);
        } else {
            s.confirmReset = true;
            s.confirmSel = 1;
        }
    }
}

SettingsScreen s_screen;

}

LceScreen& lceSettingsScreen() { return s_screen; }
