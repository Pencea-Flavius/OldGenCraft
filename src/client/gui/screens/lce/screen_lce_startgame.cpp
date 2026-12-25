
#include "platform/audio/sound.h"
#include "client/gui/screens/lce/lce_assets.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "platform/dialog.h"
#include "client/gui/screens/menu.h"
#include "world/level/storage/worldlist.h"

#include <cstring>

#include "platform/input.h"

namespace {

const char* const kStartHead[] = {
    "Create New World",
    "Play Tutorial",
};
const int kStartHeadCount = (int)(sizeof(kStartHead) / sizeof(kStartHead[0]));

int startCount() { return kStartHeadCount + g_lce.menu->worlds.count; }

const char* startRow(int i) {
    if (i < kStartHeadCount) return kStartHead[i];
    return g_lce.menu->worlds.displayNames[i - kStartHeadCount];
}

const float FRAME_W = LCE_JOIN_W + 2.0f * LCE_JOIN_PAD;
const float FRAME_X = (LCE_SCREEN_W - FRAME_W) * 0.5f;
const float PANE_X  = FRAME_X + LCE_JOIN_PAD;

class StartGameScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void StartGameScreen::renderContent(LceState& s) {
    lceLogo();
    lcePanel(FRAME_X, LCE_JOIN_FRAME_Y, FRAME_W, LCE_JOIN_FRAME_H);

    const float y = LCE_JOIN_LIST_Y;
    const float h = LCE_JOIN_LIST_H;
    lcePanelRecess(PANE_X, y, LCE_JOIN_W, h, LCE_JOIN_WELL_FOCUS);
    lceTextFlatCentered(PANE_X + LCE_JOIN_W * 0.5f, y + LCE_JOIN_HDR_TY, "Start Game",
                        LCE_JOIN_HDR_COL, LCE_TEXT_1);

    const int count = startCount();
    const float rowX = PANE_X + LCE_JOIN_ROW_DX;
    int rows = LCE_JOIN_ROWS;
#if defined(MENU_SLIDE)
    const bool slid = lceTouchList(PANE_X, y + LCE_JOIN_HDR_H, LCE_JOIN_W, LCE_ROW_STEP, LCE_JOIN_ROWS, count,
                                   &s.startScroll, &s.startSel, !s.saveBox);
    if (slid) rows++;
#endif
    for (int i = 0; i < rows; i++) {
        const int idx = s.startScroll + i;
        if (idx >= count) break;
        const float ry = y + LCE_JOIN_HDR_H + i * LCE_ROW_STEP;
        lceRow(rowX, ry, startRow(idx), s.startSel == idx, true, idx >= kStartHeadCount);

        if (idx >= kStartHeadCount)
            lceWorldIcon(rowX + LCE_ROW_ICON_X0, ry + (LCE_ROW_H - LCE_WORLD_ICON) * 0.5f,
                         (float)LCE_WORLD_ICON, idx - kStartHeadCount);
#if defined(PLATFORM_ANDROID)
        if (idx >= kStartHeadCount && !s.saveBox && inputTouchActive())
            inputTouchRowIcon(5, i, rowX + LCE_ROW_W - 26.0f, ry + 1.0f, LCE_ROW_H - 2.0f);
#endif
    }
#if defined(MENU_SLIDE)
    if (slid) inputTouchClipEnd();
#endif
    lceScrollArrows(PANE_X + LCE_JOIN_W - LCE_JOIN_PAD,
                    y + h - LCE_JOIN_ARROW_H + LCE_JOIN_ARROW_TY,
                    s.startScroll > 0, s.startScroll + LCE_JOIN_ROWS < count,
                    &s.startFlash, s.timeSec);

    if (s.saveBox == 1) {
        static const char* const kOpts[3] = { "Cancel", "Rename Save", "Delete Save" };
        lceMessageBox("Save Options", "What would you like to do with this save game?",
                      kOpts, 3, s.saveBoxSel);
    } else if (s.saveBox == 2) {
        static const char* const kDel[2] = { "Cancel", "OK" };
        lceMessageBox("Delete Save", "Are you sure you want to delete this save game?",
                      kDel, 2, s.saveBoxSel);
    }

    else if (s.saveBox == 3) lceRenameBox(s.menu->newWorldName, s.startSel - kStartHeadCount, s.saveBoxSel);

    const bool onWorld = s.startSel >= kStartHeadCount;
#if defined(PLATFORM_ANDROID)
    if (onWorld && !s.saveBox) inputTouchHold(BTN_RTRIGGER);
#endif
    if (s.saveBox) lceTooltips("Select", "Cancel", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
    else lceTooltips("Select", "Back", 0, 0, 0, onWorld ? "Save Options" : 0, 0, 0, "Move",
                     s.padHeld);
}

void StartGameScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;
    WorldList& wl = s.menu->worlds;
    const int world = s.startSel - kStartHeadCount;

    if (s.renamePending) {
        s.renamePending = false;
#if defined(PLATFORM_PC)

        const int by = keyboardEndedBy();
        if (by == KEYBOARD_END_CLICK) s.saveBoxSel = 0;
        else {
            s.saveBox = 0;
            if (by == KEYBOARD_END_ENTER) worldListRename(&wl, world, s.menu->newWorldName);
            return;
        }
#else
        s.saveBox = 0;
        worldListRename(&wl, world, s.menu->newWorldName);
#endif
    }
#if defined(PLATFORM_PC)
    if (s.saveBox == 3) {
        if (pressed & BTN_UP)   s.saveBoxSel = (s.saveBoxSel + 2) % 3;
        if (pressed & BTN_DOWN) s.saveBoxSel = (s.saveBoxSel + 1) % 3;
        if (pressed & BTN_CIRCLE) { s.saveBox = 0; return; }
        if (!(pressed & BTN_CROSS)) return;
        if (s.saveBoxSel == 0) {
            startOsk(OSK_TARGET_RENAME, "Rename Your World", s.menu->newWorldName, 25);
            s.renamePending = true;
            return;
        }
        s.saveBox = 0;
        if (s.saveBoxSel == 1) worldListRename(&wl, world, s.menu->newWorldName);
        return;
    }
#endif

    if (s.saveBox) {
        const int n = s.saveBox == 1 ? 3 : 2;
        if (pressed & BTN_UP)   s.saveBoxSel = (s.saveBoxSel + n - 1) % n;
        if (pressed & BTN_DOWN) s.saveBoxSel = (s.saveBoxSel + 1) % n;
        if (pressed & BTN_CIRCLE) { s.saveBox = 0; return; }
        if (!(pressed & BTN_CROSS)) return;
        if (s.saveBox == 1) {
            s.saveBox = 0;
            if (s.saveBoxSel == 1) {
                std::strncpy(s.menu->newWorldName, wl.displayNames[world],
                             sizeof(s.menu->newWorldName) - 1);
                s.menu->newWorldName[sizeof(s.menu->newWorldName) - 1] = 0;
                startOsk(OSK_TARGET_RENAME, "Rename Your World", s.menu->newWorldName, 25);
                s.renamePending = true;
                s.saveBox = 3;
                s.saveBoxSel = 0;
            } else if (s.saveBoxSel == 2) {
                s.saveBox = 2;
                s.saveBoxSel = 0;
            }
        } else {
            s.saveBox = 0;
            if (s.saveBoxSel == 1 && worldListDelete(&wl, world) &&
                s.startSel >= startCount())
                s.startSel = startCount() - 1;
            if (s.startScroll > 0 && s.startScroll + LCE_JOIN_ROWS > startCount())
                s.startScroll = startCount() > LCE_JOIN_ROWS ? startCount() - LCE_JOIN_ROWS : 0;
        }
        return;
    }

    if (pressed & BTN_CIRCLE) { lceGoBack(s); return; }
#if defined(PLATFORM_ANDROID)
    const int row = inputTouchRowTaken();
    if (row >= 0 && s.startScroll + row >= kStartHeadCount && s.startScroll + row < startCount()) {
        s.startSel = s.startScroll + row;
        uiSound(UI_SFX_PRESS);
        s.saveBox = 1;
        s.saveBoxSel = 0;
        return;
    }
#endif

    if ((pressed & BTN_RTRIGGER) && world >= 0) {
        s.saveBox = 1;
        s.saveBoxSel = 0;
        return;
    }

    lceListCursor(pressed, startCount(), LCE_JOIN_ROWS, &s.startSel, &s.startScroll,
                  &s.startFlash, s.timeSec);

    if (pressed & BTN_CROSS) {
        if (s.startSel == 0) lceGoTo(s, LCE_CREATE);
        else if (s.startSel == 1) lcePlayTutorial(s);
        else if (s.startSel >= kStartHeadCount) {

            s.loadSel = s.startSel - kStartHeadCount;

            s.moreResetNether = false;
            s.moreResetEnd = false;
            lceGoTo(s, LCE_LOAD);
        }
    }
}

StartGameScreen s_screen;

}

LceScreen& lceStartGameScreen() { return s_screen; }
