#include "render/render_manager.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/screens/screen.h"
#include "platform/dialog.h"
#include "client/gui/screens/panorama.h"
#include "client/player/player.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"

extern bool g_worldBuilt;
extern bool g_invOpen, g_creativeOpen;
extern bool g_craftOpen, g_furnaceOpen, g_chestOpen, g_deadScreen, g_tradingOpen;

#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/skin_page.h"
#include "client/gui/screens/control_scheme.h"
#endif

void Screen::render(MenuState& s) {
#if defined(PLATFORM_3DS)
    renderBackground(s);
    ctrMenuBottom(s);
    g_renderer.StateSetDepthTestEnable(false);
    const char* key = (const char*)this;
    if (this == &lceHostScreen()) key += 1 + (controlsPageIsOpen() ? 100 : skinPageIsOpen() ? 101 : (int)g_lce.screen);
    ctrMenuBegin(key);
    renderContent(s);
    ctrMenuEnd();
    return;
#endif
    renderBackground(s);

    g_renderer.StateSetDepthTestEnable(false);
    renderContent(s);
}

void Screen::renderBackground(MenuState& s) {
    g_renderer.StateSetDepthTestEnable(false);
    if (g_worldBuilt)           drawRect(0.0f, 0.0f, 480.0f, 272.0f, 0x7F000000u);
    else if (!panoramaRender()) drawDirtBackground(s);
    g_renderer.StateSetDepthTestEnable(true);
}

Screen* menuScreen(AppScreen which) {
    switch (which) {
        case SCREEN_LCE:     return &lceHostScreen();
        case SCREEN_GAME:    break;
    }
    return 0;
}

bool lcePointerScreenUp() {
    Screen* o = overlayScreen();
    return o && (o == &lceInventoryScreen() || o == &lceCreativeScreen() ||
                 o == &lceFurnaceScreen() || o == LceContainerScreen::s_open || lceChestScreenIs(o));
}

#if MAX_LOCAL_PLAYERS > 1

bool containerScreenOpen(const LceContainerScreen* s) {
    const Screen* o = s;
    return s == LceContainerScreen::s_open || (g_invOpen && o == &lceInventoryScreen()) ||
           (g_creativeOpen && o == &lceCreativeScreen()) || (g_furnaceOpen && o == &lceFurnaceScreen()) ||
           (g_chestOpen && lceChestScreenIs(o));
}
#endif

bool lceWorldBehindUp() {
    return lcePointerScreenUp() || (g_craftOpen && overlayScreen() == &craftScreen()) ||
           (g_tradingOpen && overlayScreen() == &lceTradingScreen());
}

#if defined(PLATFORM_TV)
bool g_guiLarge = true, g_uiBig = false, g_uiBigNow = false;

bool g_menuBig = false;
void guiLargeUpdate() {
    g_menuBig = g_guiLarge && g_level.localCount() < 2 && keyboardStatus() == KEYBOARD_CLOSED;
    g_uiBig = (g_level.localCount() > 1 && !menuOskUp()) || (g_guiLarge && lceWorldBehindUp() && keyboardStatus() == KEYBOARD_CLOSED);
}
void guiLargeDraw(bool on) { g_uiBigNow = on && g_uiBig; g_renderer.UiScale(g_uiBigNow ? guiLargeScale() : 1.0f); }
static bool s_menuNow = false;
float guiScaleNow() { return s_menuNow ? 2.0f : g_uiBigNow ? guiLargeScale() : 1.0f; }
static void menuScale(bool on) { s_menuNow = on; g_renderer.UiScale(guiScaleNow()); }
MenuBig::MenuBig(bool on) : was(s_menuNow) { on = on && g_menuBig; if (on != was) menuScale(on); }
MenuBig::~MenuBig() { if (s_menuNow != was) menuScale(was); }
float guiLargeScale() { return g_level.localCount() < 2 ? 2.0f : 1.0f; }
#endif

Screen* overlayScreen() {

    if (g_signEditing)  return &signScreen();
    if (g_deadScreen)   return &deadScreen();
    if (g_endPoemOpen)  return &endPoemScreen();
    if (g_paused)       return &pauseScreen();
    if (g_optionsOpen)  return &lceHostScreen();
    if (g_gameInfoOpen) return &gameInfoScreen();
    if (g_worldBuilt && g_level.player && g_level.player->isSleeping())
        return &inBedScreen();
    if (g_craftOpen)    return &craftScreen();
    if (g_tradingOpen)  return &lceTradingScreen();
    if (g_furnaceOpen)  return &lceFurnaceScreen();
    if (LceContainerScreen::s_open) return LceContainerScreen::s_open;
    if (g_chestOpen)    return &lceChestScreen();
    if (g_creativeOpen && g_level.player) return &lceCreativeScreen();
    if (g_invOpen && g_level.player)      return &lceInventoryScreen();
    return 0;
}
