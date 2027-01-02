
#include "client/gui/screens/menu.h"
#include "client/gui/game_hints.h"
#include "client/gui/screens/control_scheme.h"
#include <cmath>
#include <cstring>
#include "client/gui/screens/lce/lce_assets.h"
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_howto.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"

#include "platform/input.h"
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif

extern int g_southpaw;

namespace {

LceTextLine s_lines[LCE_HTP_MAX_LINES];
int s_lineCount = 0;
int s_lineTopic = -1;
char s_text[4096];
ButtonIcon s_icons[32];
unsigned char s_iconAt[LCE_HTP_MAX_LINES];
int s_iconCount = 0;

const LceHowToTopic& topic(const LceState& s) {
    int i = s.howtoSel;
    if (i < 0 || i >= LCE_HOWTO_COUNT) i = 0;
    return kLceHowTo[i];
}

float panelW(const LceState& s) {
    return topic(s).image ? LCE_HTP_PANEL_W : LCE_HTP_PANEL_WIDE;
}

void rewrap(const LceState& s) {
    int key = s.howtoSel * 64 + controlSchemeActive() * 4 + (g_southpaw ? 2 : 0);
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) key++;
#endif
    if (MENU_BIG) key |= 1 << 20;
    if (s_lineTopic == key) return;
    static char measure[sizeof s_text];
    s_iconCount = hintsButtons(topic(s).text, s_text, measure, sizeof s_text, s_icons, 32);
    s_lineCount = lceWrapLines(measure, panelW(s) - 2.0f * LCE_HTP_TEXT_PAD, s_lines, LCE_HTP_MAX_LINES);
    int icon = 0;
    for (int i = 0; i < s_lineCount; i++) {
        s_lines[i].p = s_text + (s_lines[i].p - measure);
        s_iconAt[i] = (unsigned char)icon;
        for (int k = 0; k < s_lines[i].n; k++) if (s_lines[i].p[k] == '\x02') icon++;
    }
    s_lineTopic = key;
}

unsigned int colourFor(unsigned char c) {
    return c == 6 ? LCE_HTP_T1_COL : c == 7 ? LCE_HTP_T2_COL : c == 8 ? LCE_HTP_T3_COL : c == 11 ? LCE_TEXT_COL : 0;
}

void drawRuns(float x, float y, const LceTextLine& line, int icon, bool buttons) {
    unsigned int col = LCE_TEXT_COL;
    int from = 0;
    for (int i = 0; i <= line.n; i++) {
        const unsigned char c = (i < line.n) ? (unsigned char)line.p[i] : 0;
        if (i < line.n && c != 2 && !colourFor(c)) continue;
        if (i > from) {
            LceTextLine run = { line.p + from, (short)(i - from) };
            if (!buttons) x += lceDrawLine(x, y, run, col, true);
            else {
                char buf[128];
                memcpy(buf, run.p, run.n);
                buf[run.n] = 0;
                x += lceTextWidth(buf, LCE_TEXT_1);
            }
        }
        if (c == 2 && icon < s_iconCount) {
            const ButtonIconRect r = buttonIconRect(s_icons[icon], false);
            if (buttons) buttonIconDraw(s_icons[icon], x, floorf(y + (LCE_TEXT_H - r.h) * 0.5f));
            icon++;
        } else if (c != 2 && i < line.n) col = colourFor(c);
        from = i + 1;
    }
}

int pageCount() {
    return (s_lineCount + LCE_HTP_TEXT_ROWS - 1) / LCE_HTP_TEXT_ROWS;
}

void rewrapForce(const LceState& s) {
    s_lineTopic = -1;
    rewrap(s);
}

void openTopic(LceState& s, int to, bool atEnd) {
    if (to < 0 || to >= LCE_HOWTO_COUNT) return;
    s.howtoSel = to;

    if (s.howtoSel < s.howtoScroll) s.howtoScroll = s.howtoSel;
    if (s.howtoSel >= s.howtoScroll + LCE_HTP_ROWS)
        s.howtoScroll = s.howtoSel - LCE_HTP_ROWS + 1;
    lceHowtoLoad(kLceHowTo[to].image);
    rewrapForce(s);
    s.howtoLine = atEnd ? (pageCount() - 1) * LCE_HTP_TEXT_ROWS : 0;
}

class HowToPageScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void HowToPageScreen::renderContent(LceState& s) {
#if defined(MENU_POINTER)

    inputPcWidget(0, 0, 480, 272, true, PC_WIDGET_BUTTON);
#endif

    rewrap(s);

    const float w = panelW(s);
    lceTextPanel(LCE_HTP_PANEL_X, LCE_HTP_PANEL_Y, w, LCE_HTP_PANEL_H);

    const float y = LCE_HTP_PANEL_Y + LCE_HTP_TEXT_PAD;
    const float x = LCE_HTP_PANEL_X + LCE_HTP_TEXT_PAD;
    int rows = LCE_HTP_TEXT_ROWS;
#if defined(MENU_SLIDE)
    const bool slid = lceTouchList(LCE_HTP_PANEL_X, y, w, LCE_LINE_H, LCE_HTP_TEXT_ROWS, s_lineCount, &s.howtoLine, 0);
    if (slid) rows++;
#endif
    for (int pass = s_iconCount ? 0 : 1; pass < 2; pass++)
        for (int i = 0; i < rows; i++) {
            const int idx = s.howtoLine + i;
            if (idx >= s_lineCount) break;
            if (pass || s_iconAt[idx] < (idx + 1 < s_lineCount ? s_iconAt[idx + 1] : s_iconCount))
                drawRuns(x, y + i * LCE_LINE_H, s_lines[idx], s_iconAt[idx], !pass);
        }
#if defined(MENU_SLIDE)
    if (slid) inputTouchClipEnd();
#endif

    const Texture* img = lceHowtoImage();
    if (img) {
        const float k = MENU_BIG ? 0.5f : 1.0f;
#if defined(PLATFORM_3DS)
        const CtrTop top;
        const float ix = (LCE_SCREEN_W - img->realW) * 0.5f;
        const float iy = 16.0f + (img->realH < 220 ? (220 - img->realH) * 0.5f : 0.0f);
#else
        const float ix = LCE_HTP_IMG_X + (LCE_HTP_IMG_W - img->realW * k) * 0.5f;
        const float iy = LCE_HTP_IMG_Y + (LCE_HTP_IMG_H - img->realH * k) * 0.5f;
#endif
        textureBind(img);
        spriteDraw(img, lceSnap(ix), lceSnap(iy), img->realW * k, img->realH * k,
                   0.0f, 0.0f, (float)img->realW, (float)img->realH, LCE_WHITE);
    }

    lceScrollArrows(LCE_HTP_PANEL_X + w - LCE_HTP_TEXT_PAD,
                    LCE_HTP_PANEL_Y + LCE_HTP_PANEL_H - LCE_JOIN_ARROW_H,
                    s.howtoLine > 0,
                    s.howtoLine + LCE_HTP_TEXT_ROWS < s_lineCount,
                    &s.howtoFlash, s.timeSec);

#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) {
        const ButtonHint h[] = { menuFaceHint(false, "Back"), { BTN_ICON_L, BTN_LTRIGGER, "Previous Page" },
                                 { BTN_ICON_R, BTN_RTRIGGER, "Next Page" } };
        buttonHintsDraw(*s.menu, h, 3);
        return;
    }
#endif
    lceTooltips("Next Page", "Back", "Previous Page", 0, 0, 0, 0, 0, "Scroll",
                s.padHeld);
}

void HowToPageScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;
    if (pressed & BTN_CIRCLE) {
        lceHowtoFree();
        s_lineTopic = -1;
        lceGoBack(s);
        return;
    }

#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) {
        if (pressed & BTN_RTRIGGER) openTopic(s, s.howtoSel + 1, false);
        if (pressed & BTN_LTRIGGER) openTopic(s, s.howtoSel - 1, false);
        return;
    }
#endif

    rewrap(s);
    const int last = (pageCount() - 1) * LCE_HTP_TEXT_ROWS;

    const int was = s.howtoLine;
    if (pressed & BTN_UP)   s.howtoLine--;
    if (pressed & BTN_DOWN) s.howtoLine++;

    if (pressed & BTN_CROSS) {

        if (s.howtoLine + LCE_HTP_TEXT_ROWS >= s_lineCount) { openTopic(s, s.howtoSel + 1, false); return; }
        s.howtoLine += LCE_HTP_TEXT_ROWS;
    }
    if (pressed & BTN_SQUARE) {
        if (s.howtoLine <= 0) { openTopic(s, s.howtoSel - 1, true); return; }
        s.howtoLine -= LCE_HTP_TEXT_ROWS;
    }

    if (s.howtoLine > last) s.howtoLine = last;
    if (s.howtoLine < 0)    s.howtoLine = 0;
    if (s.howtoLine != was)
        lceScrollFlashBump(s.howtoFlash, s.howtoLine > was, s.timeSec);
}

HowToPageScreen s_screen;

}

LceScreen& lceHowToPageScreen() { return s_screen; }
