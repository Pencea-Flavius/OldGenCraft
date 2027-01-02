
#include "client/achievements.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/audio/sound.h"

#include <algorithm>
#include <cmath>
#include "platform/input.h"
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif

namespace {

#if defined(PLATFORM_3DS)
const int   COLS = 6;
const float PX = 88.0f, PY = 18.0f, PW = 304.0f;
#else
#define COLS (MENU_BIG ? 6 : 10)
UI_DIM(PX, MENU_BIG ? 88.0f : 24.0f);
UI_DIM(PY, MENU_BIG ? 30.0f : 18.0f);
UI_DIM(PW, MENU_BIG ? 304.0f : 432.0f);
#endif
const float CELL = ACH_SLOT_SIZE + 2.0f;
const float PAD = 12.0f;
UI_DIM(NAME_Y, PY + 24.0f);
const float NAME_H = 18.0f;
UI_DIM(LIST_Y, NAME_Y + NAME_H + 6.0f);
#define ROWS ((ACH_COUNT + COLS - 1) / COLS)
#define SHOWN (MENU_BIG ? 3 : 4)
UI_DIM(LIST_H, SHOWN * CELL + 8.0f);
UI_DIM(PH, LIST_Y + LIST_H + PAD - PY);
UI_DIM(DESC_W, MENU_BIG ? 140.0f : (PW - 2 * PAD) / 3.0f);

bool s_artHeld = false;
int s_top = 0;

class AchievementsScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

float gridX() { return floorf(PX + (PW - COLS * CELL + 2.0f) * 0.5f); }

void AchievementsScreen::renderContent(LceState& s) {
    if (!s_artHeld) { achievementsArtAcquire(); s_artHeld = true; }
    const Texture* art = achievementsArt();
    if (s.achSel < 0 || s.achSel >= ACH_COUNT) s.achSel = 0;
    const AchievementInfo& sel = kAchievements[s.achSel];
    const int row = s.achSel / COLS;
#if defined(MENU_SLIDE)
    static float s_pos = 0.0f;
    static int s_at = -1;
    const bool slid = inputTouchActive();
    if (slid) {
        if (!inputTouchLast()) { s_top = std::max(std::min(s_top, row), row - SHOWN + 1); s_at = -1; }
        if (s_at != s_top) s_pos = s_top * CELL;
        inputTouchSlide(false, &s_pos, (ROWS - SHOWN) * CELL);
        s_at = s_top = (int)(s_pos / CELL + 0.001f);
    } else
#endif
    s_top = std::max(std::min(s_top, row), row - SHOWN + 1);
    int from = s_top, to = s_top + SHOWN;

    lcePanel(PX, PY, PW, PH);
    lceTextFlat(PX + PAD, PY + 8.0f, "Achievements", LCE_PANEL_TEXT, LCE_TEXT_1);
    lcePanelRecess(PX + PAD, NAME_Y, PW - 2 * PAD, NAME_H);
    lceText(PX + PAD + 6.0f, NAME_Y + (NAME_H - LCE_TEXT_H) * 0.5f, sel.name, LCE_WHITE, LCE_TEXT_1);
    lcePanelRecess(PX + PAD, LIST_Y, PW - 2 * PAD, LIST_H);

    const float gx = gridX(), gy = LIST_Y + 4.0f;
    float selX = gx, selY = gy;
#if defined(MENU_SLIDE)
    if (slid) { from = 0; to = ROWS; inputTouchClip(PX + PAD, LIST_Y + 2.0f, PW - 2 * PAD, LIST_H - 4.0f, s_pos); }
#endif
    if (art) {
        for (int i = from * COLS; i < ACH_COUNT && i < to * COLS; i++) {
            const AchievementInfo& a = kAchievements[i];
            const float x = gx + (i % COLS) * CELL, y = gy + (i / COLS - from) * CELL;
            textureBind(art);
            achievementsNine(ACH_SLOT_NINE, x, y, ACH_SLOT_SIZE, ACH_SLOT_SIZE);
            if (achievementUnlocked(a.id))
                achievementsDrawIcon(a, x + 3.0f, y + 3.0f);
            else
                spriteDraw(art, x + 3.0f, y + 3.0f, ACH_ICON_SIZE, ACH_ICON_SIZE, ACH_LOCK, LCE_WHITE);
            if (i == s.achSel) { selX = x; selY = y; }
#if defined(MENU_POINTER)
            inputPcWidget(x, y, ACH_SLOT_SIZE, ACH_SLOT_SIZE, i == s.achSel, PC_WIDGET_BUTTON);
#endif
        }

        textureBind(art);
        achievementsNine(ACH_HIGHLIGHT_NINE, selX - 1.0f, selY - 1.0f, ACH_HIGHLIGHT_SIZE, ACH_HIGHLIGHT_SIZE);
    }

#if defined(MENU_SLIDE)
    if (slid) { inputTouchClipEnd(); selY -= s_pos; }
#endif
    lceScrollArrows(PX + PW - PAD, PY + 8.0f, s_top > 0, s_top + SHOWN < ROWS);

    const char* descHint = s.achShowDesc ? "Hide Description" : "Show Description";
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) { s.achShowDesc = inputTouchFocusShown(); descHint = 0; }
#endif
#if defined(PLATFORM_3DS)
    descHint = 0;
    {
        const CtrTop top;
        LceTextLine lines[8];
        const float w = 300.0f;
        const int n = lceWrapLines(sel.desc, w - 16.0f, lines, 8);
        const float h = (n + 1) * LCE_LINE_H + 20.0f, x = (LCE_SCREEN_W - w) * 0.5f, y = floorf(120.0f - h * 0.5f);
        lceTextPanel(x, y, w, h);
        lceText(x + 8.0f, y + 8.0f, sel.name, LCE_ACCENT, LCE_TEXT_1);
        for (int i = 0; i < n; i++) lceDrawLine(x + 8.0f, y + 12.0f + (i + 1) * LCE_LINE_H, lines[i], LCE_WHITE, true);
    }
#else
    if (s.achShowDesc) {
        LceTextLine lines[8];
        const int n = lceWrapLines(sel.desc, DESC_W - 8.0f, lines, 8);
        const float h = n * LCE_LINE_H + 8.0f;
        float x = selX + ACH_SLOT_SIZE + 2.0f;
        if (x + DESC_W > (MENU_BIG ? 392.0f : LCE_SCREEN_W - 8.0f)) x = selX - DESC_W - 4.0f;
        const float y = floorf(selY + ACH_SLOT_SIZE * 0.5f - h * 0.5f);
        lceTextPanel(x, y, DESC_W, h);
        for (int i = 0; i < n; i++) lceDrawLine(x + 4.0f, y + 4.0f + i * LCE_LINE_H, lines[i], LCE_WHITE, true);
    }

#endif

    lceTooltips(0, "Back", descHint,
                0, 0, 0, 0, 0, 0, s.padHeld);
}

void AchievementsScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;
    if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); lceGoBack(s); return; }
    if (pressed & BTN_SQUARE) { uiSound(UI_SFX_PRESS); s.achShowDesc = !s.achShowDesc; }
    const int was = s.achSel;
    if ((pressed & BTN_LEFT) && s.achSel > 0) s.achSel--;
    if ((pressed & BTN_RIGHT) && s.achSel < ACH_COUNT - 1) s.achSel++;
    if ((pressed & BTN_UP) && s.achSel >= COLS) s.achSel -= COLS;
    if ((pressed & BTN_DOWN) && s.achSel / COLS < ROWS - 1) {
        s.achSel += COLS;
        if (s.achSel >= ACH_COUNT) s.achSel = ACH_COUNT - 1;
    }
    if (s.achSel != was) uiSound(UI_SFX_FOCUS);
}

AchievementsScreen s_screen;

}

LceScreen& lceAchievementsScreen() { return s_screen; }

void lceAchievementsLeave() {
    if (s_artHeld) { achievementsArtRelease(); s_artHeld = false; }
}
