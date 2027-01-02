
#include "net/net_game.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/lce/lce_packs.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include <cstdio>

#include "platform/input.h"

namespace {

UI_DIM(COL_X, LCE_CREATE_COL_X);
const float COL_W = LCE_CREATE_COL_W;

enum Field {
    F_NAME = 0,
    F_MODE,
    F_DIFFICULTY,
    F_PACKS,
    F_ONLINE,
    F_MORE,
    F_CREATE,
    F_COUNT
};

class CreateScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

float slideEase(const LceState& s) {
#if defined(PLATFORM_3DS)
    return 0.0f;
#endif
    if (MENU_BIG) return 0.0f;
    if (s.createAt < 0.0f) return 0.0f;
    const float t = (s.timeSec - s.createAt) / LCE_CREATE_SLIDE;
    if (t >= 1.0f) return 1.0f;
    if (t <= 0.0f) return 0.0f;
    const float inv = 1.0f - t;
    return 1.0f - inv * inv;
}

void CreateScreen::renderContent(LceState& s) {
    const float py = LCE_CREATE_PANEL_Y;

    const float e = slideEase(s);
    const float centreX = (480.0f - LCE_CREATE_W) * 0.5f;
    const float hiddenX = centreX + LA_TIP_CORNER;

    const float px = lceSnap(LCE_CREATE_X + (centreX - LCE_CREATE_X) * (1.0f - e));
    const float dx = lceSnap(LCE_CREATE_DETAIL_X + (hiddenX - LCE_CREATE_DETAIL_X) * (1.0f - e));
    const float colX = px + (LCE_CREATE_COL_X - LCE_CREATE_X);

    if (!MENU_BIG) lcePackDetails(dx, LCE_CREATE_DETAIL_Y, LCE_CREATE_DETAIL_H, s.packSel);
    lcePanel(px, py, LCE_CREATE_W, LCE_CREATE_PANEL_H);

    lceEditBox(colX, py + LCE_CREATE_NAME_Y, COL_W, LCE_CREATE_EDIT_H,
               "World Name", s.menu->newWorldName, "New World", s.createField == F_NAME);

    char buf[48];
    snprintf(buf, sizeof(buf), "Game Mode: %s", lceGameModeName(s.gameMode));
    lceButton(colX, py + LCE_CREATE_MODE_Y, buf, s.createField == F_MODE, true);

    snprintf(buf, sizeof(buf), "Difficulty: %s", lceDifficultyName(lceDifficulty()));
    lceSliderButton(colX, py + LCE_CREATE_DIFF_Y, COL_W, buf,
                    lceDifficulty() / (float)(LCE_DIFFICULTIES - 1),
                    s.createField == F_DIFFICULTY, true);

    lcePackStrip(colX, py + LCE_CREATE_PACKS_Y, COL_W, LCE_CREATE_STRIP_H,
                 s.packSel,
                 s.createField == F_PACKS);

    lceCheckRow(colX + 1.0f, py + LCE_CREATE_ONLINE_Y, "Online Game",
                s.onlineGame, s.createField == F_ONLINE, LCE_CAN_HOST);

    lceButton(colX, py + LCE_CREATE_MORE_Y, "More Options",
              s.createField == F_MORE, true);
    lceButton(colX, py + LCE_CREATE_MAKE_Y, "Create New World",
              s.createField == F_CREATE, true);

    if (s.startBox) { lceStartBoxRender(s); return; }
    if (s.worldsFull) {
        static const char* const kOk[1] = { "OK" };
        lceMessageBox("Create New World",
                      "There is no room for another world. Delete a save game from "
                      "Load to make room.", kOk, 1, 0);
        lceTooltips("Select", 0, 0, 0, 0, 0, 0, 0, 0, s.padHeld);
        return;
    }
    lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, "Change", s.padHeld);
}

void CreateScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;

    if (s.startBox) {
        if (lceStartBoxInput(s, pressed) == 1) lceCreateWorld(s);
        return;
    }
    if (s.worldsFull) {
        if (pressed & (BTN_CROSS | BTN_CIRCLE)) s.worldsFull = false;
        return;
    }
    if (pressed & BTN_CIRCLE) { lceGoBack(s); return; }

    if (pressed & BTN_UP) {
        s.createField = (s.createField + F_COUNT - 1) % F_COUNT;
        if (!LCE_CAN_HOST && s.createField == F_ONLINE) s.createField = (s.createField + F_COUNT - 1) % F_COUNT;
    }
    if (pressed & BTN_DOWN) {
        s.createField = (s.createField + 1) % F_COUNT;
        if (!LCE_CAN_HOST && s.createField == F_ONLINE) s.createField = (s.createField + 1) % F_COUNT;
    }

    if (s.createField == F_PACKS && s.createAt < 0.0f) s.createAt = s.timeSec;

    const int dir = (pressed & BTN_RIGHT) ? 1 : (pressed & BTN_LEFT) ? -1 : 0;
    if (dir) {
        if (s.createField == F_DIFFICULTY) {
            lceDifficultyStep(dir);
        } else if (s.createField == F_PACKS) {
            s.packSel += dir;
            if (s.packSel < 0) s.packSel = 0;
            if (s.packSel >= lcePackCount()) s.packSel = lcePackCount() - 1;
        }
    }

    if (pressed & BTN_CROSS) {
        switch (s.createField) {
            case F_NAME: startOsk(OSK_TARGET_WORLD_NAME, "World name:", s.menu->newWorldName, 25); break;

            case F_MODE: s.gameMode = (s.gameMode + 1) % LCE_GAMEMODES; break;
            case F_CREATE:
                s.startBox = lceStartBoxFor(s, false);
                s.startBoxSel = s.startBox == LCE_START_WAY && !g_netLocal;
                if (!s.startBox) lceCreateWorld(s);
                break;

            case F_ONLINE: s.onlineGame = !s.onlineGame; break;
            case F_MORE: s.moreGenerate = true; lceGoTo(s, LCE_MOREOPTIONS); break;
            default: break;
        }
    }
}

CreateScreen s_screen;

}

LceScreen& lceCreateScreen() { return s_screen; }
