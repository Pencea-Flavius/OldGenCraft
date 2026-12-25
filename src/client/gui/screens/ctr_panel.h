
#pragma once
#include "client/gui/hud.h"
#include "client/gui/screens/menu.h"
#include "world/item/item_instance.h"
#include <vector>

const float CTR_X0 = 80, CTR_Y0 = 16;
const float CTR_CELL = 34;
const float CTR_BAR_X = 8, CTR_BAR_Y = 4;
const unsigned int CTR_GREEN = 0xFF79E9ADu, CTR_DARK = 0xFF454545u;

void ctrPanel(float x, float y, float h);
void ctrSlot(float x, float y, float size = 33, unsigned int fill = 0xFF8B8B8Bu);
void ctrCursor(float x, float y, float size = 33);
void ctrBox(float x, float y, float w, float h, bool down = false);
void ctrButton(MenuState& s, float x, float y, float w, float h, const char* label, bool lit = false);
void ctrHotbar(MenuState& s, float x, float y, int selected);
void ctrText(MenuState& s, float x, float y, const char* t, unsigned int colour, float room, int align);
void ctrArrow(float x, float cy, float w, unsigned int colour, float lit = 1.0f, int step = 2);
void ctrScroll(float x, float y, float h, bool up, bool down);

void ctrTopItem(MenuState& s, const ItemInstance& big, const char* title);
void ctrTopName(MenuState& s, const char* name, unsigned int colour);
void ctrTopBack(MenuState& s);
struct CtrRecipe { ItemInstance in[9], out; unsigned short missing; int cols, rows; bool can; };
void ctrTopRecipe(MenuState& s, const CtrRecipe* r, const char* name);

void ctrTabs(MenuState& s, int selected);
int  ctrTabAt(float x, float y);
void ctrGoTab(int tab);
int  ctrTabCount();
extern int g_ctrCraftSize;
void lceCreativeSetTab(int tab);
void craftSetTab(int tab);

struct CtrList {
    int pick = 0, top = 0;
    enum Tap { NONE, PICKED, MAKE, OTHER };
    void show(int n);
    bool keys(unsigned int pressed, int n);
    Tap  tap(float x, float y, int n);
    void drag(int n);
    void draw(MenuState& s, const char* title, int n, ItemInstance (*at)(int, bool* can)) const;
};
