
#include "net/net_game.h"
#include "net/socket.h"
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

const float FRAME_W = LCE_JOIN_FRAME_W;
const float FRAME_X = LCE_JOIN_FRAME_X;
#if defined(PLATFORM_3DS)
const bool  TABS    = true;
const float PANE_X  = LCE_MORE_X + 4.0f, JOIN_X = PANE_X, LIST_Y = LCE_MORE_Y + 5.0f, LIST_H = 178.0f, HEAD_H = 5.0f;
const float SLIDE_L = -1e4f, SLIDE_W = 2e4f, SLIDE_JOIN_L = SLIDE_L, SLIDE_JOIN_W = SLIDE_W;
#else
const bool  TABS    = false;
const float PANE_X  = LCE_JOIN_L_X, JOIN_X = LCE_JOIN_R_X, LIST_Y = LCE_JOIN_LIST_Y, LIST_H = LCE_JOIN_LIST_H, HEAD_H = LCE_JOIN_HDR_H;
#if defined(MENU_SLIDE)
const float SLIDE_L = -1e4f, SLIDE_W = 1e4f + 240.0f, SLIDE_JOIN_L = 240.0f, SLIDE_JOIN_W = 1e4f;
#endif
#endif

#if defined(PLATFORM_PC)
const bool LOOKS_ALWAYS = true;
#else
const bool LOOKS_ALWAYS = false;
#endif

const int WAYS = NET_LOCAL;
#if defined(PLATFORM_PSP)

bool s_wifi = false;
bool offline() { return !g_netLocal && net::sockState() != 1; }
bool looks(bool pane) {
    if (g_netLocal || net::sockSwitchOff() || net::sockState() == -1) s_wifi = false;
    return g_netLocal ? pane && !net::sockSwitchOff() : s_wifi;
}
#else
bool offline() { return false; }
bool looks(bool pane) { return (pane || LOOKS_ALWAYS) && !net::sockSwitchOff(); }
#endif
void looksNoMore() {
#if defined(PLATFORM_PSP)
    s_wifi = false;
#endif
    netFind(false);
}
int joinHeads() { return WAYS + offline(); }
int joinCount() { return joinHeads() + netFound(); }
const char* joinRow(int i) {
    return i < WAYS ? g_netLocal ? "Network: " NET_LOCAL_NAME : "Network: Wi-Fi" : i < joinHeads() ? net::sockState() ? "Connect to Wi-Fi" : "Connecting..." : netFoundName(i - joinHeads());
}
void joinRender(LceState& s) {
    const float x = JOIN_X, y = LIST_Y;
    lcePanelRecess(x, y, LCE_JOIN_W, LIST_H, s.joinPane ? LCE_JOIN_WELL_FOCUS : LCE_JOIN_WELL_IDLE);
    if (!TABS) lceTextFlatCentered(x + LCE_JOIN_W * 0.5f, y + LCE_JOIN_HDR_TY, "Join Game", LCE_JOIN_HDR_COL, LCE_TEXT_1);
    int rows = LCE_JOIN_ROWS;
#if defined(MENU_SLIDE)
    const bool slid = lceTouchList(x, y + HEAD_H, LCE_JOIN_W, LCE_ROW_STEP, LCE_JOIN_ROWS, joinCount(),
                                   &s.joinScroll, &s.joinSel, !s.saveBox && !netJoinSays(), SLIDE_JOIN_L, SLIDE_JOIN_W);
    if (slid) rows++;
#endif
    for (int i = 0; i < rows && s.joinScroll + i < joinCount(); i++) {
        const int idx = s.joinScroll + i;
        lceRow(x + LCE_JOIN_ROW_DX, y + HEAD_H + i * LCE_ROW_STEP, joinRow(idx),
               s.joinPane && s.joinSel == idx, true, false);
    }
#if defined(MENU_SLIDE)
    if (slid) inputTouchClipEnd();
#endif
    if ((s.joinPane || LOOKS_ALWAYS) && !netFound()) {
        const char* off = net::sockOff();
        if (off || !offline())
            lceTextWrapped(x + 8.0f, y + HEAD_H + LCE_ROW_STEP * (off ? 0.4f + joinHeads() : 1 + joinHeads()), LCE_JOIN_W - 16.0f, LCE_LINE_H,
                           off ? off : "Searching for games...", LCE_JOIN_HDR_COL, true, false);
    }
    lceScrollArrows(x + LCE_JOIN_W - LCE_JOIN_PAD, y + LIST_H - LCE_JOIN_ARROW_H + LCE_JOIN_ARROW_TY,
                    s.joinScroll > 0, s.joinScroll + LCE_JOIN_ROWS < joinCount(), &s.joinFlash, s.timeSec);
}

bool joinInput(LceState& s, unsigned int pressed) {
    if (netJoinSays()) {
        if (pressed & (BTN_CIRCLE | BTN_CROSS)) netJoinForget();
        return true;
    }
    if (s.saveBox || s.renamePending) return false;
#if defined(MENU_SLIDE)
    if (!TABS && inputTouchLast()) { pressed &= ~(BTN_LEFT | BTN_RIGHT); s.joinPane = inputTouchSlideList() == 1; }
    if (TABS && ((pressed & BTN_LTRIGGER) || ((pressed & BTN_RTRIGGER) && inputTouchLast()))) pressed = BTN_RIGHT;
#endif
    if (pressed & (BTN_LEFT | BTN_RIGHT)) { s.joinPane = !s.joinPane; s.joinSel = s.joinScroll = 0; }
    netFind(looks(s.joinPane));
    if (!s.joinPane) return (pressed & (BTN_LEFT | BTN_RIGHT)) != 0;
    if (s.joinSel >= joinCount()) s.joinSel = joinCount() ? joinCount() - 1 : 0;
    if (pressed & BTN_CIRCLE) { s.joinPane = false; looksNoMore(); lceGoBack(s); return true; }
    lceListCursor(pressed, joinCount(), LCE_JOIN_ROWS, &s.joinSel, &s.joinScroll, &s.joinFlash, s.timeSec);
    if (!(pressed & BTN_CROSS) || !joinCount()) return true;
    if (s.joinSel < WAYS) { g_netLocal = !g_netLocal; optionsSaveLater(); }
    else if (s.joinSel >= joinHeads()) netJoinFound(s.joinSel - joinHeads());
#if defined(PLATFORM_PSP)
    else s_wifi = true;
#endif
    return true;
}

class StartGameScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void StartGameScreen::renderContent(LceState& s) {
    const MenuBig small(false);
    lceLogo();
    if (TABS) lceTabPanel(s.joinPane, "Start Game", "Join Game", LIST_H + 10.0f);
    else lcePanel(FRAME_X, LCE_JOIN_FRAME_Y, FRAME_W, LCE_JOIN_FRAME_H);

    const float y = LIST_Y;
    const float h = LIST_H;
    if (!TABS || !s.joinPane) {
    lcePanelRecess(PANE_X, y, LCE_JOIN_W, h, s.joinPane ? LCE_JOIN_WELL_IDLE : LCE_JOIN_WELL_FOCUS);
    if (!TABS) lceTextFlatCentered(PANE_X + LCE_JOIN_W * 0.5f, y + LCE_JOIN_HDR_TY, "Start Game",
                        LCE_JOIN_HDR_COL, LCE_TEXT_1);

    const int count = startCount();
    const float rowX = PANE_X + LCE_JOIN_ROW_DX;
    int rows = LCE_JOIN_ROWS;
#if defined(MENU_SLIDE)
    const bool slid = lceTouchList(PANE_X, y + HEAD_H, LCE_JOIN_W, LCE_ROW_STEP, LCE_JOIN_ROWS, count,
                                   &s.startScroll, &s.startSel, !s.saveBox && !netJoinSays(), SLIDE_L, SLIDE_W);
    if (slid) rows++;
#endif
    for (int i = 0; i < rows; i++) {
        const int idx = s.startScroll + i;
        if (idx >= count) break;
        const float ry = y + HEAD_H + i * LCE_ROW_STEP;
        lceRow(rowX, ry, startRow(idx), !s.joinPane && s.startSel == idx, true, idx >= kStartHeadCount);

        if (idx >= kStartHeadCount)
            lceWorldIcon(rowX + LCE_ROW_ICON_X0, ry + (LCE_ROW_H - LCE_WORLD_ICON) * 0.5f,
                         (float)LCE_WORLD_ICON, idx - kStartHeadCount);
#if defined(PLATFORM_ANDROID)
        if (idx >= kStartHeadCount && !s.saveBox && !netJoinSays() && inputTouchActive())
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
    }

    if (!TABS || s.joinPane) joinRender(s);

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

    const bool onWorld = !s.joinPane && s.startSel >= kStartHeadCount;
    if (const char* says = netJoinSays()) {
        const char* const k[1] = { netJoining() ? "Cancel" : "OK" };
        lceMessageBox("Join Game", says, k, 1, 0);
        lceTooltips("Select", 0, 0, 0, 0, 0, 0, 0, 0, s.padHeld);
        return;
    }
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
    if (joinInput(s, pressed)) return;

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

    if (pressed & BTN_CIRCLE) { looksNoMore(); lceGoBack(s); return; }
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
        looksNoMore();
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
