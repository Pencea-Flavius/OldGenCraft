
#ifndef MCPSP_CLIENT_GUI_SCREENS_SCREEN_H
#define MCPSP_CLIENT_GUI_SCREENS_SCREEN_H

#include "client/gui/screens/menu.h"

class Screen {
public:
    virtual ~Screen() {}

    virtual void render(MenuState& s);

    virtual void renderBackground(MenuState& s);

    virtual void renderContent(MenuState& s) = 0;
    virtual void handleInput(MenuState& s, unsigned int pressed, unsigned int held) = 0;

    virtual int tutorialState() const { return -1; }
};

void createFormReset(MenuState& s);
Screen& lceHostScreen();
Screen& pauseScreen();

Screen& gameInfoScreen();
void gameInfoOpen();
void gamePrivilegesSay(unsigned int oldPrivs, unsigned int newPrivs);
Screen& craftScreen();

Screen& lceInventoryScreen();
void lceInventoryOpen();

void lceInventoryRemoved();

Screen& lceCreativeScreen();
void lceCreativeOpen();
void lceCreativeRemoved();

class FurnaceTileEntity;
Screen& lceFurnaceScreen();

bool lcePointerScreenUp();

bool lceWorldBehindUp();
void lceFurnaceOpen(FurnaceTileEntity* fe);
void lceFurnaceRemoved();

class Container;
Screen& lceChestScreen();
bool lceChestScreenIs(const Screen* s);
void lceChestOpen(Container* c);
void lceChestRemoved();

Screen& lceTradingScreen();
void lceTradingRemoved();
Screen& inBedScreen();
Screen& deadScreen();
Screen& endPoemScreen();
Screen& signScreen();

Screen* menuScreen(AppScreen which);
Screen* overlayScreen();

#endif
