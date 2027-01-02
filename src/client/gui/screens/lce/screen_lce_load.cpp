
#include "world/level/storage/worldlist.h"
#include "world/level/dimension.h"
#include "client/gui/screens/lce/lce_assets.h"
#include "net/net_game.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/lce/lce_packs.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include <cstdio>

#include "platform/input.h"

namespace {

enum Focus {
    LS_GAMETYPE = 0,
    LS_DIFFICULTY,
    LS_PACKS,
    LS_ONLINE,
    LS_MORE,
    LS_LOAD,
    LS_COUNT
};

float slideEase(const LceState& s) {
#if defined(PLATFORM_3DS)
    return 0.0f;
#endif
    if (MENU_BIG) return 0.0f;
    if (s.loadSlideAt < 0.0f) return 0.0f;
    const float t = (s.timeSec - s.loadSlideAt) / LCE_CREATE_SLIDE;
    if (t >= 1.0f) return 1.0f;
    if (t <= 0.0f) return 0.0f;
    const float inv = 1.0f - t;
    return 1.0f - inv * inv;
}

bool focusEnabled(const LceState&, int) { return true; }

class LoadScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void LoadScreen::renderContent(LceState& s) {

#if defined(PLATFORM_3DS)
    if (s.loadSlideAt < 0.0f)
#endif
    if (!MENU_BIG) lceLogo();

    const float py = LCE_LOADSET_Y;
    const WorldList& wl = s.menu->worlds;
    const int sel = (s.loadSel >= 0 && s.loadSel < wl.count) ? s.loadSel : 0;

    const float ease = slideEase(s);
    const float px = lceSnap(LCE_LOADSET_X + (LCE_LOADSET_SLID_X - LCE_LOADSET_X) * ease);
    const float hiddenX = LCE_LOADSET_X + LA_TIP_CORNER;
    const float dx = lceSnap(hiddenX + (LCE_LOADSET_DETAIL_X - hiddenX) * ease);
    if (s.loadSlideAt >= 0.0f)
        lcePackDetails(dx, py + 5.0f, LCE_LOADSET_H - 10.0f, s.packSel);
    lcePanel(px, py, LCE_LOADSET_W, LCE_LOADSET_H);

    const float cx = px + (LCE_LOADSET_W - LCE_BTN_W) * 0.5f;
    const float cw = LCE_BTN_W;
    const float iy = py + LCE_LOADSET_ICON_DY;

    lceBlitStretchXY(LA_SQUARE_RECESS, cx, iy, LCE_LOADSET_ICON, LCE_LOADSET_ICON, 1.0f, 1.0f);
    lceWorldIcon(cx + 1.0f, iy + 1.0f, (float)LCE_WORLD_ICON, sel);

    const float tx = cx + LCE_LOADSET_ICON + 6.0f;
    lceTextClipped(tx, py + LCE_LOADSET_NAME_DY, wl.displayNames[sel], LCE_PANEL_TEXT,
                   LCE_TEXT_1, cx + cw - tx);

    lceTextFlat(tx, py + LCE_LOADSET_MODE_DY,
                lceWorldBeenCreative(s, sel) ? "Created in Creative Mode" : "Created in Survival Mode",
                LCE_PANEL_DIM, LCE_TEXT_1);

    {
        char seed[48];
        snprintf(seed, sizeof(seed), "Seed: %lld", wl.seeds[sel]);
        lceTextFlat(cx, py + LCE_LOADSET_SEED_DY, seed, LCE_PANEL_DIM, LCE_TEXT_1);
    }

    const bool typeOn = focusEnabled(s, LS_GAMETYPE);
    char mode[48];
    snprintf(mode, sizeof(mode), "Game Mode: %s", lceGameModeName(s.gameMode));
    lceButton(cx, py + LCE_LOADSET_TYPE_DY, mode,
              s.loadFocus == LS_GAMETYPE, typeOn);

    snprintf(mode, sizeof(mode), "Difficulty: %s", lceDifficultyName(lceDifficulty()));
    lceSliderButton(cx, py + LCE_LOADSET_DIFF_DY, cw, mode,
                    lceDifficulty() / 3.0f,
                    s.loadFocus == LS_DIFFICULTY, true);

    lcePackStrip(cx, py + LCE_LOADSET_PACKS_DY, cw, LCE_LOADSET_STRIP_H,
                 s.packSel, s.loadFocus == LS_PACKS);

    lceCheckRow(cx + 1.0f, py + LCE_LOADSET_ONLINE_DY, "Online Game",
                s.onlineGame, s.loadFocus == LS_ONLINE, LCE_CAN_HOST);

    lceButton(cx, py + LCE_LOADSET_MORE_DY, "More Options",
              s.loadFocus == LS_MORE, true);
    lceButton(cx, py + LCE_LOADSET_LOAD_DY, "Load",
              s.loadFocus == LS_LOAD, true);

    if (s.startBox) { lceStartBoxRender(s); return; }
    if (s.confirmResetNether) {
        static const char* const kButtons[2] = { "Don't Reset Nether", "Reset Nether" };
        lceMessageBox("Reset Nether",
                      "Are you sure you want to reset the Nether in this savegame to its default "
                      "state? You will lose anything you have built in the Nether!",
                      kButtons, 2, s.confirmSel);
        lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
        return;
    }
    if (s.confirmResetEnd) {
        static const char* const kButtons[2] = { "Don't Reset End", "Reset End" };
        lceMessageBox("Reset End",
                      "Are you sure you want to reset The End in this savegame to its default "
                      "state? You will lose anything you have built in The End!",
                      kButtons, 2, s.confirmSel);
        lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
        return;
    }
    lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, "Change", s.padHeld);
}

static void launchGame(LceState& s) {
    s.startBox = lceStartBoxFor(s, true);
    s.startBoxSel = s.startBox == LCE_START_WAY && !g_netLocal;
    if (!s.startBox) lceLoadWorld(s, s.loadSel);
}

void LoadScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;

    if (s.startBox) {
        if (lceStartBoxInput(s, pressed) == 1) lceLoadWorld(s, s.loadSel);
        return;
    }
    if (s.confirmResetNether || s.confirmResetEnd) {
        const bool nether = s.confirmResetNether;
        if (pressed & BTN_UP)   s.confirmSel = 0;
        if (pressed & BTN_DOWN) s.confirmSel = 1;
        if (pressed & BTN_CIRCLE) { s.confirmResetNether = s.confirmResetEnd = false; return; }
        if (pressed & BTN_CROSS) {
            if (s.confirmSel == 1)
                worldListResetDimension(&s.menu->worlds, s.loadSel, nether ? DIM_NETHER : DIM_END);
            if (nether) { s.confirmResetNether = false; s.moreResetNether = false; }
            else        { s.confirmResetEnd = false;    s.moreResetEnd = false; }
            if (s.moreResetEnd) { s.confirmResetEnd = true; s.confirmSel = 0; return; }
            launchGame(s);
        }
        return;
    }
    if (pressed & BTN_CIRCLE) { lceGoBack(s); return; }

    if (pressed & BTN_UP) {
        s.loadFocus = (s.loadFocus + LS_COUNT - 1) % LS_COUNT;
        if (!LCE_CAN_HOST && s.loadFocus == LS_ONLINE) s.loadFocus = (s.loadFocus + LS_COUNT - 1) % LS_COUNT;
    }
    if (pressed & BTN_DOWN) {
        s.loadFocus = (s.loadFocus + 1) % LS_COUNT;
        if (!LCE_CAN_HOST && s.loadFocus == LS_ONLINE) s.loadFocus = (s.loadFocus + 1) % LS_COUNT;
    }

    if (s.loadFocus == LS_PACKS && s.loadSlideAt < 0.0f)
        s.loadSlideAt = s.timeSec;

    const int dir = (pressed & BTN_RIGHT) ? 1 : (pressed & BTN_LEFT) ? -1 : 0;
    if (dir) {
        if (s.loadFocus == LS_DIFFICULTY) {
            lceDifficultyStep(dir);
        } else if (s.loadFocus == LS_PACKS) {
            s.packSel += dir;
            if (s.packSel < 0) s.packSel = 0;
            if (s.packSel >= lcePackCount()) s.packSel = lcePackCount() - 1;
        }
    }

    if ((pressed & BTN_CROSS) && focusEnabled(s, s.loadFocus)) {

        if (s.loadFocus == LS_GAMETYPE)
            s.gameMode = (s.gameMode + 1) % LCE_GAMEMODES;

        else if (s.loadFocus == LS_ONLINE) s.onlineGame = !s.onlineGame;
        else if (s.loadFocus == LS_MORE) {
            s.moreGenerate = false;
            lceGoTo(s, LCE_MOREOPTIONS);
        }
        else if (s.loadFocus == LS_LOAD) {

            if (s.moreResetNether)   { s.confirmResetNether = true; s.confirmSel = 0; }
            else if (s.moreResetEnd) { s.confirmResetEnd = true;    s.confirmSel = 0; }
            else launchGame(s);
        }
    }
}

LoadScreen s_screen;

}

LceScreen& lceLoadScreen() { return s_screen; }

void lceLoadResetFocus(LceState& s) { s.loadFocus = LS_LOAD; }
