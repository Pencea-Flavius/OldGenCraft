
#include "client/gui/screens/lce/lce_assets.h"
#include "client/gui/screens/lce/lce_layout.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include "platform/input.h"

static const char* const kSaveMsgLine1 =
    "This game has a level autosave feature. When you see the icon above "
    "displayed, the game is saving your data.";
static const char* const kSaveMsgLine2 =
#if defined(PLATFORM_PS2)
    "Please do not turn off your PlayStation 2 system while this icon is on-screen.";
#elif defined(PLATFORM_GC)
    "Please do not turn off your GameCube or touch the Memory Card while this icon is on-screen.";
#elif defined(PLATFORM_XBOX)
    "Please do not turn off your Xbox while this icon is on-screen.";
#elif defined(PLATFORM_WII)
    "Please do not turn off your Wii while this icon is on-screen.";
#elif defined(PLATFORM_3DS)
    "Please do not turn off your Nintendo 3DS system while this icon is on-screen.";
#elif defined(PLATFORM_PC)
#if defined(PLATFORM_ANDROID)
    "Please do not close the game or turn off your device while this icon is on-screen.";
#else
    "Please do not close the game or turn off your computer while this icon is on-screen.";
#endif
#else
    "Please do not turn off your PSP system while this icon is on-screen.";
#endif

namespace {

class SaveMessageScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void SaveMessageScreen::renderContent(LceState& s) {
    const MenuBig small(false);
    lceLogo();
    lcePanel(LCE_SAVE_MSG_X, LCE_SAVE_MSG_Y, LCE_SAVE_MSG_W, LCE_SAVE_MSG_H);

    const float iconX = LCE_SAVE_MSG_X + (LCE_SAVE_MSG_W - 2.0f * LCE_SAVE_ICON_W) * 0.5f;
    const float iconY = LCE_SAVE_ICON_Y + (73.0f - 2.0f * LCE_SAVE_ICON_H) * 0.5f;
    lceSaveIcon(iconX, iconY, 2, s.timeSec);

    const int lines = lceWrapCount(kSaveMsgLine1, LCE_SAVE_MSG_TXT_W);
    lceTextWrapped(LCE_SAVE_MSG_TXT_X, LCE_SAVE_MSG_TXT_Y, LCE_SAVE_MSG_TXT_W,
                   LCE_LINE_H, kSaveMsgLine1, LCE_PANEL_TEXT, false, false);
    lceTextWrapped(LCE_SAVE_MSG_TXT_X, LCE_SAVE_MSG_TXT_Y + lines * LCE_LINE_H,
                   LCE_SAVE_MSG_TXT_W, LCE_LINE_H, kSaveMsgLine2,
                   LCE_PANEL_TEXT, false, false);

    lceButton(LCE_BTN_X, LCE_SAVE_MSG_BTN_Y, "OK", true, true);

    lceTooltips("Select", 0, 0, 0, 0, 0, 0, 0, 0, s.padHeld);
}

void SaveMessageScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;

    if (pressed & BTN_CROSS) {
        lceGoTo(s, LCE_MAIN);
        s.depth = 0;
    }
}

SaveMessageScreen s_screen;

}

LceScreen& lceSaveMessageScreen() { return s_screen; }
