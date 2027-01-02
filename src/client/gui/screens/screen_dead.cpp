
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "platform/input.h"
#include <cstdio>

#include "client/player/player.h"
#include "client/gui/screens/screen.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "gpu/sprite.h"
#include "platform/audio/sound.h"
#include "platform/time.h"
#include "gpu/gui_atlas.h"
#include "client/gui/hud.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

bool g_deadScreen = false;
PLAYER_STATE(g_deadScreen)
static int   s_deadSel  = 0;
PLAYER_STATE(s_deadSel)
static bool  s_exitBox  = false;
PLAYER_STATE(s_exitBox)
static int   s_exitSel  = 0;
PLAYER_STATE(s_exitSel)
static float s_openTime = 0.0f;
PLAYER_STATE(s_openTime)

static const float DEAD_WAIT = 1.5f;

void closeGameScreens() {
    extern bool g_invOpen, g_creativeOpen, g_craftOpen, g_furnaceOpen;
    if (g_invOpen) lceInventoryRemoved();
    if (g_creativeOpen) lceCreativeRemoved();
    if (g_furnaceOpen) lceFurnaceRemoved();
    if (g_tradingOpen) lceTradingRemoved();
    LceContainerScreen::removeOpen();
    g_invOpen = g_creativeOpen = g_craftOpen = g_furnaceOpen = false;
    chestClose();
}

void deadScreenOpen() {
    closeGameScreens();
    g_deadScreen = true;
    s_deadSel = 0;
    s_exitBox = false;
    s_openTime = nowSeconds();
}
struct DeadScreen : Screen {
    void renderBackground(MenuState& s);
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

void DeadScreen::handleInput(MenuState& s, unsigned int pressed, unsigned int ) {
    if (s_exitBox) {
        const int before = s_exitSel;
        if (pressed & BTN_UP)   s_exitSel = (s_exitSel + 2) % 3;
        if (pressed & BTN_DOWN) s_exitSel = (s_exitSel + 1) % 3;
        if (s_exitSel != before) uiSound(UI_SFX_FOCUS);
        if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); s_exitBox = false; return; }
        if (pressed & BTN_CROSS) {
            uiSound(UI_SFX_PRESS);
            s_exitBox = false;
            if (s_exitSel == 1) {
                g_saveRequested = true;
                g_quitAfterSave = true;
                g_deadScreen = false;
            } else if (s_exitSel == 2) {
                g_deadScreen = false;
                quitToMenuNoSave(s);
            }
        }
        return;
    }

    const int before = s_deadSel;
    if (pressed & (BTN_UP | BTN_DOWN)) s_deadSel ^= 1;
    if (s_deadSel != before) uiSound(UI_SFX_FOCUS);

    if (nowSeconds() - s_openTime < DEAD_WAIT) return;

    if (pressed & BTN_CROSS) {
        uiSound(UI_SFX_PRESS);
        if (s_deadSel == 0) {
            if (g_dimHopTarget != DIM_NO_HOP) return;
            playerRespawn();
            g_deadScreen = false;
#if MAX_LOCAL_PLAYERS > 1
        } else if (g_level.currentPlayerIdx()) {
            g_leaveRequested = true;
#endif
        } else {
            s_exitBox = true;
            s_exitSel = 0;
        }
    }
}

void DeadScreen::renderBackground(MenuState& s) {
    (void)s;
    g_renderer.StateSetDepthTestEnable(false);

    g_renderer.UiFill(true);
    guiFillGradient(0.0f, 0.0f, 480.0f, 272.0f, 0x60000050u, 0xA0303080u);
    g_renderer.UiFill(false);
}

void DeadScreen::renderContent(MenuState& s) {
    const MenuBig big;
    g_renderer.StateSetDepthTestEnable(false);
    const bool active = (nowSeconds() - s_openTime >= DEAD_WAIT);

    const float H = LCE_SCREEN_H;
    lceTextCentered(LCE_SCREEN_W * 0.5f, H / 4 + 20, "You Died!", LCE_WHITE, LCE_TEXT_2);
    lceButton(LCE_BTN_X, H / 2 + 20, "Respawn",   s_deadSel == 0, active);
    lceButton(LCE_BTN_X, H / 2 + 45, "Exit Game", s_deadSel == 1, active);

    if (s_exitBox) {
        static const char* const kExit[3] = { "Cancel", "Exit and save", "Exit without saving" };
        lceMessageBox("Exit Game",
                      "Are you sure you want to exit to the main menu? Any unsaved progress will be lost.",
                      kExit, 3, s_exitSel);
    }

    ButtonHint h[2];
    int n = 0;
    h[n++] = menuFaceHint(true, "Select");
    if (s_exitBox) h[n++] = menuFaceHint(false, "Cancel");
    buttonHintsDraw(s, h, n);

    g_renderer.StateSetDepthTestEnable(true);
}

static DeadScreen s_deadScreen;
Screen& deadScreen() { return s_deadScreen; }
