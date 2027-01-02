
#ifndef MCPSP_CLIENT_GUI_SCREENS_ABSTRACT_CONTAINER_SCREEN_H
#define MCPSP_CLIENT_GUI_SCREENS_ABSTRACT_CONTAINER_SCREEN_H

#include "client/gui/ui_large.h"
#include "client/gui/screens/screen.h"
#include "world/inventory/container_click.h"

static const float LCE_K = 22.0f / 26.0f;

enum { LCE_ALIGN_LEFT, LCE_ALIGN_RIGHT, LCE_ALIGN_CENTRE };
#if defined(PLATFORM_ANDROID)
extern float g_openPanelW;
bool guiPanelMakesRoom(float w);
void guiPanelFocus(float y, float w, float h);
#endif
void lceDrawLabel(MenuState& s, float x, float y, float w, float h, const char* text, int align);

UI_DIM(UI_PANEL_BOTTOM, UI_BIG ? 232.0f : UI_HINTS_Y - 2.0f);

UI_DIM(LCE_TITLE_Y, UI_BIG ? 6.0f : 10.0f);
UI_DIM(LCE_LABEL_GAP, UI_BIG ? 11.0f : 14.0f);

struct LceGrid { int first, cols, rows; float x, y, cell; bool big; bool frameless = false; };

class LceContainerScreen : public Screen {
public:
    enum Tap { TAP_NO_INPUT, TAP_NONE, TAP_UP, TAP_DOWN, TAP_LEFT, TAP_RIGHT };

    void renderBackground(MenuState& s);
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);

    virtual int hints(ButtonHint* h);
    void removed();
    void reopen() { active = false; }

    static LceContainerScreen* s_open;
    static ItemInstance* s_hand;
#if defined(PLATFORM_TV)
    void large(float w, float h, const LceGrid* g) { fits[1] = { w, h, g }; }
#endif
    float top() const { return py0; }
    bool  narrow() const { return panelW <= 176.0f; }
    void openAsBlockScreen() { reopen(); s_open = this; }

    static void removeOpen() { if (s_open) { LceContainerScreen* o = s_open; o->removed(); o->setClosed(); s_open = 0; } }

    void forgetCarried() { menu.carried.setNull(); }
protected:
    LceContainerScreen(float panelW, float panelH, const LceGrid* grids, int ngrids,
                       int invGrid, int useGrid, int startGrid);

    virtual void initMenu(ContainerMenu& m) = 0;

    virtual int  sectionInDirection(int grid, Tap dir, int* tx, int* ty) = 0;
    virtual void setClosed() = 0;
    virtual bool valid() { return true; }
    virtual void loadOwn() {}
    virtual void writeOwn(int slot) { (void)slot; }
    virtual void drawUnder(MenuState& s) { (void)s; }
    virtual void drawEmptySlot(MenuState& s, int slot, float x, float y) { (void)s; (void)slot; (void)x; (void)y; }

    virtual bool slotHighlights(int) const { return true; }
    virtual const char* quickMoveLabel(int slot);
    virtual bool extraInput(unsigned int pressed) { (void)pressed; return false; }

    virtual bool whatsThisOn() const { return true; }
#if defined(PLATFORM_3DS)

    virtual ItemInstance topItem() { return ItemInstance(); }
    virtual bool topShowsItem() const { return true; }
    virtual void drawTop(MenuState&) {}
    virtual bool hasTabs() const { return false; }
    virtual int  gridRows(int grid) const { return grids[grid].rows; }
    virtual bool scrollGrid(int grid, int rows);
    virtual const char* slotName(int) { return ""; }
    int  nextGrid(Tap dir, int* tx, int* ty) const;
    const char* title = "";
    int  gridTop[2] = { 0, 0 };
#endif
    virtual int  extraHints(ButtonHint* h) { (void)h; return 0; }

    virtual void drawPanel(MenuState& s);

    virtual bool preClick(int button, bool quick) { (void)button; (void)quick; return false; }

    virtual void click(int slot, int button, bool quick);
#if defined(PLATFORM_ANDROID)

    virtual void dragTake(int slot) { if (!preClick(0, false)) click(slot, 0, false); }
    virtual void dragDrop(int slot) { click(slot, 0, false); }
    virtual void dragBack(int from);
    virtual bool dragPanel(float, float, float, float) { return false; }
    void touchPointer();
    virtual ItemInstance rowBelow(int) { return ItemInstance(); }
    float slideUp = 0;
    bool dragging = false, dragged = false, dragOver = false;
    int  dragFrom = -1;
    float dragX = 0, dragY = 0;
#endif

    virtual void clickPanel(float x, float y, int button, bool quick) { (void)x; (void)y; (void)button; (void)quick; }

    void updateSlotPosition(int grid, int newGrid, Tap dir, int* tx, int* ty, int xOffset);

    void drawLabel(MenuState& s, float x, float y, float w, float h, const char* text, bool right);

    void drawTitle(MenuState& s, const char* text);
    void drawGridLabel(MenuState& s, int grid, const char* text);
    void close();

    void pointAt(int grid, int cx, int cy);
    void writeBack();
    int  slotUnder(float x, float y, int* grid, int* sx, int* sy) const;
    bool outsidePanel(float x, float y) const;

#if defined(PLATFORM_3DS)
    void stowCarried();
#endif
    float panelW, panelH;
    float px0;
    float py0;
    float ptrX, ptrY;
    const LceGrid* grids;
    ContainerMenu menu;

private:
#if defined(PLATFORM_3DS)
    int  topOf(int grid) const { return grid < 2 ? gridTop[grid] : 0; }
#endif
    int ngrids, invGrid, useGrid, startGrid;
    ItemInstance loaded[ContainerMenu::MAX_SLOTS];
    int  inputTicks, idleSteps;
    Tap  tap;
    int  curGrid, curX, curY;
    bool active;

#if defined(PLATFORM_TV)
    struct { float w, h; const LceGrid* g; } fits[2];
#endif
    void fit();
    void open();
    void load();
    void pointerTick();
    void slotRect(int i, float* x, float* y, float* cell) const;
    void centreOf(int grid, int cx, int cy);
    bool isPlayerSlot(int i) const;
    int  storageIndex(int i) const;
};

#endif
