
#include "render/render_manager.h"
#include "platform/input.h"
#include "platform/dialog.h"
#include <cstdio>
#include <cstring>

#include "client/player/player.h"
#include "client/gui/screens/screen.h"
#include "gpu/sprite.h"
#include "platform/audio/sound.h"
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/hud.h"
#include "client/gui/screens/control_scheme.h"
#include "world/level/world.h"

extern World g_world;

bool g_paused        = false;
int  g_pauseSel      = 0;
int  g_thirdPerson   = 0;
bool g_quitConfirm   = false;
int  g_quitConfirmSel = 0;
bool g_optionsOpen   = false;

static const char* const kPauseButtons[] = {
    "Resume Game", "Help & Options", "Achievements", "Save Game", "Exit Game",
};
static const int PAUSE_BUTTONS = (int)(sizeof(kPauseButtons) / sizeof(kPauseButtons[0]));

static bool s_saveConfirm = false;
static int  s_saveConfirmSel = 0;

const char* pausePlayerName() {
#if defined(PLATFORM_ASKS_NAME)
    return g_playerName;
#endif
    static char s_name[64];
    static bool s_read = false;
    if (!s_read) {
        s_read = true;
        systemNickname(s_name, sizeof(s_name));
        if (!s_name[0]) std::snprintf(s_name, sizeof(s_name), "Player");
    }
    return s_name;
}

struct PauseScreen : Screen {

#if defined(PLATFORM_3DS)
    void renderBackground(MenuState& s) { Screen::renderBackground(s); }
#else
    void renderBackground(MenuState&) {}
#endif
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

static void confirmMove(unsigned int pressed, int* sel, int n) {
    const int before = *sel;
    if (pressed & BTN_UP)   *sel = (*sel + n - 1) % n;
    if (pressed & BTN_DOWN) *sel = (*sel + 1) % n;
    if (*sel != before) uiSound(UI_SFX_FOCUS);
}

void PauseScreen::handleInput(MenuState& s, unsigned int pressed, unsigned int ) {

    if (g_quitConfirm) {
        confirmMove(pressed, &g_quitConfirmSel, 3);
        if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); g_quitConfirm = false; return; }
        if (pressed & BTN_CROSS) {
            uiSound(UI_SFX_PRESS);
            g_quitConfirm = false;
            if (g_quitConfirmSel == 1) {
                g_quitAfterSave = true;
                g_saveRequested = true;
                g_paused = false;
            } else if (g_quitConfirmSel == 2) {
                quitToMenuNoSave(s);
                g_paused = false;
            }
        }
        return;
    }

    if (s_saveConfirm) {
        confirmMove(pressed, &s_saveConfirmSel, 2);
        if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); s_saveConfirm = false; return; }
        if (pressed & BTN_CROSS) {
            uiSound(UI_SFX_PRESS);
            s_saveConfirm = false;
            if (s_saveConfirmSel == 1) { g_saveRequested = true; g_paused = false; }
        }
        return;
    }

    const int selBefore = g_pauseSel;
    if (pressed & BTN_UP)   g_pauseSel = (g_pauseSel + PAUSE_BUTTONS - 1) % PAUSE_BUTTONS;
    if (pressed & BTN_DOWN) g_pauseSel = (g_pauseSel + 1) % PAUSE_BUTTONS;
    if (g_pauseSel != selBefore) uiSound(UI_SFX_FOCUS);

    const bool lceMap = controlSchemeIsPad(controlSchemeActive()) || controlSchemeActive() == SCHEME_VITA;
    if (pressed & (BTN_CIRCLE | (lceMap ? BTN_START : BTN_SELECT))) {
        uiSound(UI_SFX_BACK);
        g_paused = false;
        return;
    }
    if (pressed & BTN_CROSS) {
        uiSound(UI_SFX_PRESS);
        switch (g_pauseSel) {
            case 0: g_paused = false; break;
            case 1:

                lceOpen(s, LCE_HELPOPTIONS, true);
                g_optionsOpen = true;
                g_paused = false;
                break;
            case 2:
                lceOpen(s, LCE_ACHIEVEMENTS, true);
                g_optionsOpen = true;
                g_paused = false;
                break;
            case 3: s_saveConfirm = true; s_saveConfirmSel = 0; break;
            case 4: g_quitConfirm = true; g_quitConfirmSel = 0; break;
        }
    }
}

void PauseScreen::renderContent(MenuState& s) {
    g_renderer.StateSetDepthTestEnable(false);

    lceFill(0.0f, 0.0f, LCE_SCREEN_W, LCE_SCREEN_H, LCE_SHADE);
    lceLogo();
    for (int i = 0; i < PAUSE_BUTTONS; i++)
        lceButton(LCE_BTN_X, LCE_BTN_Y0 + i * LCE_BTN_STEP, kPauseButtons[i],
                  g_pauseSel == i, true);

    if (g_quitConfirm) {
        static const char* const kExit[3] = { "Cancel", "Exit and save", "Exit without saving" };
        lceMessageBox("Exit Game",
                   "Are you sure you want to exit to the main menu? Any unsaved progress will be lost.",
                   kExit, 3, g_quitConfirmSel);
    } else if (s_saveConfirm) {
        static const char* const kSave[2] = { "Cancel", "OK" };
        lceMessageBox("Save Game",
                   "Are you sure you want to overwrite any previous save for this world with the current version of this world?",
                   kSave, 2, s_saveConfirmSel);
    }

    {
        ButtonHint h[4];
        int n = 0;
        h[n++] = menuFaceHint(true, "Select");
        h[n++] = menuFaceHint(false, (g_quitConfirm || s_saveConfirm) ? "Cancel" : "Back");
        buttonHintsDraw(s, h, n);
    }

    g_renderer.StateSetDepthTestEnable(true);
}

static PauseScreen s_pauseScreen;
Screen& pauseScreen() { return s_pauseScreen; }
