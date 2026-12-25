
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_howto.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include "platform/input.h"

namespace {

class HowToPlayScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void HowToPlayScreen::renderContent(LceState& s) {
    lceLogo();
    lcePanel(LCE_HTP_X, LCE_HTP_Y, LCE_HTP_W, LCE_HTP_H);

    int rows = LCE_HTP_ROWS;
#if defined(MENU_SLIDE)
    const bool slid = lceTouchList(LCE_HTP_X, LCE_HTP_ROW0, LCE_HTP_W, LCE_BTN_STEP, LCE_HTP_ROWS, LCE_HOWTO_COUNT,
                                   &s.howtoScroll, &s.howtoSel);
    if (slid) rows++;
#endif
    for (int i = 0; i < rows; i++) {
        const int idx = s.howtoScroll + i;
        if (idx >= LCE_HOWTO_COUNT) break;
        lceButton(LCE_BTN_X, LCE_HTP_ROW0 + i * LCE_BTN_STEP,
                  kLceHowTo[idx].title, s.howtoSel == idx, true);
    }
#if defined(MENU_SLIDE)
    if (slid) inputTouchClipEnd();
#endif

    lceScrollArrows(LCE_HTP_X + LCE_HTP_W - LCE_HTP_PAD, LCE_HTP_ARROW_Y,
                    s.howtoScroll > 0,
                    s.howtoScroll + LCE_HTP_ROWS < LCE_HOWTO_COUNT,
                    &s.howtoFlash, s.timeSec);

    lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
}

void HowToPlayScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;
    if (pressed & BTN_CIRCLE) { lceGoBack(s); return; }
    lceListCursor(pressed, LCE_HOWTO_COUNT, LCE_HTP_ROWS, &s.howtoSel,
                  &s.howtoScroll, &s.howtoFlash, s.timeSec);
    if (pressed & BTN_CROSS) lceGoTo(s, LCE_HOWTOPAGE);
}

HowToPlayScreen s_screen;

}

LceScreen& lceHowToPlayScreen() { return s_screen; }
