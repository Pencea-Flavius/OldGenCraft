
#ifndef MCPSP_MENU_MENU_H
#define MCPSP_MENU_MENU_H

#include "gpu/texture.h"
#include "gpu/font.h"
#include "world/level/storage/worldlist.h"

enum AppScreen { SCREEN_LCE, SCREEN_GAME };

static const float UI_SCALE = 2.0f;

inline float G(float v) { return v * UI_SCALE; }
static const float VW = 480.0f / UI_SCALE;
static const float VH = 272.0f / UI_SCALE;
static const unsigned int WHITE = 0xFFFFFFFFu;
static const unsigned int DIRT_TINT = 0xFF404040u;

struct MenuState {
    AppScreen screen;

    Font    font;         bool haveFont;

    Texture guiAtlas;     bool haveGui;
    Texture logo;         bool haveLogo;
    Texture dirtBg;       bool haveBg;
    Texture defaultWorld; bool haveDefaultWorld;

    WorldList worlds;
    int  worldSelected;
    int  newWorldGamemode;
    int  newWorldType;
    char newWorldName[64];
    char newWorldSeed[64];

    bool findSeedPending;

    char statusMsg[128];
};

void drawRect(float x, float y, float w, float h, unsigned int color);

void drawDirtBackground(MenuState& s, float y = 0.0f, float h = -1.0f,
                        float uOffset = 0.0f, unsigned int tint = DIRT_TINT);

struct HoldCharge {
    int          key;
    unsigned int start;
    float        share;
    HoldCharge() : key(-1), start(0), share(0.0f) {}
    void reset() { key = -1; share = 0.0f; }
};

int holdChargeUpdate(HoldCharge& c, int slotKey, int count, bool crossHeld);

void drawNinePatch(MenuState& s, float sx, float sy, float sw, float sh, float corner,
                   float gx, float gy, float gw, float gh, float destCorner = -1.0f,
                   unsigned int tint = 0xFFFFFFFFu, Texture* tex = nullptr);
void fontDrawTextClipped(const Font* font, float x, float y, const char* text,
                         unsigned int color, float scale, float maxWidthRaw);

void fontDrawTextWrapped(const Font* font, float x, float y, const char* text,
                         unsigned int color, float scale, float maxWidthRaw,
                         bool shadow = true);

enum OskTarget {
    OSK_TARGET_WORLD_NAME = 1,
    OSK_TARGET_WORLD_SEED = 2,
    OSK_TARGET_SIGN       = 4,
    OSK_TARGET_ANVIL      = 8,
    OSK_TARGET_BOOK       = 16,
    OSK_TARGET_PLAYER     = 32,
    OSK_TARGET_RENAME     = 64,
    OSK_TARGET_GUEST      = 128,
};
void startOsk(int target, const char* desc, const char* intext, int maxLen = 64, int caret = -1);

bool menuOskUpdate(MenuState& s);
#if defined(PLATFORM_PSP)
bool menuWifiUpdate(MenuState& s, unsigned int pressed);
#endif
bool menuOskUp();

void anvilOskDone(const unsigned short* text);
void fontBytesFromUtf16(const unsigned short* in, char* out, int cap, bool lines = false);
void bookOskDone(const char* text, const Font* font);
#if defined(PLATFORM_PC)
void bookPcTypingEnded(int by);
#endif
bool bookOskFits(const unsigned short* text);

#include "gpu/button_icons.h"
#include "gpu/gui_atlas.h"
struct ButtonHint { ButtonIcon icon; unsigned int btn; const char* label; };

#define UI_HINT_S   1.0f

#define UI_HINT_GAP 2.0f
#define UI_HINTS_Y  (272.0f - 15.0f * UI_HINT_S - UI_HINT_GAP)

ButtonIcon menuShoulderIcon(bool right);

void drawNameTag(MenuState& s, float centreX, float y, const char* name,
                 float scale = UI_SCALE);

const char* pausePlayerName();
ButtonHint menuFaceHint(bool confirm, const char* label);
void buttonHintsDraw(MenuState& s, const ButtonHint* hints, int n, float y = UI_HINTS_Y,
                     float scale = UI_HINT_S);
void menuHintsDraw(MenuState& s);

extern unsigned int g_heldButtons;

void optionsInitDefaults();
void optionsLoad();
void optionsSave();
void optionsSaveLater();
void optionsFlush();
unsigned int netIdOption();

bool optionFind(const char* label, int* cat, int* row);
int  optionIndex(int cat, int row);
int  optionSteps(int cat, int row);
bool optionIsToggle(int cat, int row);
bool optionIsDoor(int cat, int row);
void optionSetIndex(int cat, int row, int v);
void optionValueText(int cat, int row, char* buf, int cap);
void optionOpenDoor(int cat, int row);
void optionsCommit();
void optionsResetDefaults();

unsigned int lceSelectionSig();

void optionsSetControlScheme(int scheme);

void optionsSetInvertLook(int on);
void optionsSetSouthpaw(int on);
void optionsSetFineAim(int on);

void optionsCycleCameraMode();

unsigned int menuSelectionSig(const MenuState& s);

unsigned int optionsValueSig();

extern bool g_craftOpen;
void craftOpen(int craftingSize);
int  menuOskPlayer();
void craftAtTable(int x, int y, int z);
bool craftTableStillThere();

extern bool g_uiParentIsInventory;

int lceInventoryHints(ButtonHint* h);
int lceFurnaceHints(ButtonHint* h);
int lceChestHints(ButtonHint* h);
int lceCraftHints(ButtonHint* h);
int lceCreativeHints(ButtonHint* h);

extern bool g_tradingOpen;
int lceTradingHints(ButtonHint* h);

void gameHintsDraw(MenuState& s);

extern bool g_furnaceOpen;
extern bool g_chestOpen;

void chestClose();

void inBedRenderFade(MenuState& s);

extern bool g_deadScreen;
void deadScreenOpen();

void closeGameScreens();

extern bool g_endPoemOpen;

class SignTileEntity;
extern SignTileEntity* g_signEditing;

SignTileEntity* signEditLive();
void signEditRemember(int x, int y, int z);
void signStopEdit();
void signOskForget();
void signStartEdit(SignTileEntity* ste);
void signEditLine(int line);

#endif
