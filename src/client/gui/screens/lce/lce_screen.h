
#ifndef LCE_SCREEN_BASE_H
#define LCE_SCREEN_BASE_H

#include "world/level/local_players.h"
#include "client/gui/screens/lce/lce_widgets.h"

struct MenuState;

enum LceScreenId {

    LCE_SAVEMESSAGE = 0,
    LCE_MAIN,
    LCE_STARTGAME,
    LCE_LOAD,
    LCE_CREATE,
    LCE_MOREOPTIONS,
    LCE_HELPOPTIONS,
    LCE_SETTINGS,
    LCE_SETTINGS_PAGE,
    LCE_CONTROLS,
    LCE_SKINS,
    LCE_HOWTOPLAY,
    LCE_HOWTOPAGE,
    LCE_ACHIEVEMENTS,
    LCE_PAUSE,
    LCE_LOADING,
    LCE_SCREEN_COUNT
};

struct LceState {

    MenuState* menu;

    bool inGame;
    LceScreenId screen;

    LceScreenId stack[8];
    int depth;

    float timeSec;
    const char* splash;
    unsigned int padHeld;

    int mainSel;
    int helpSel;
    int startSel;

    int saveBox;
    int saveBoxSel;
    bool renamePending;
    int startScroll;
    bool joinPane;
    int joinSel, joinScroll;
    LceScrollFlash joinFlash;

    int loadSel;
    int loadFocus;

    LceScrollFlash startFlash;
    int createField;

    bool moreFlatWorld;
    bool moreStructures, moreBonusChest, morePvp, moreTrust, moreFireSpreads, moreTnt;
    bool moreHostPriv, moreInviteOnly, moreAllowFoF, moreResetNether, moreResetEnd, moreDisableSave;
    bool moreDaylight, moreKeepInv, moreMobSpawn, moreMobGrief, moreMobLoot;
    bool moreTileDrops, moreNaturalRegen;
    bool onlineGame;
    int  packSel;
    float createAt;
    float loadSlideAt;

    bool moreGenerate;
    int  morePage;
    int  moreSel;
    int settingsSel;

    bool confirmReset;

    bool confirmResetNether;
    bool confirmResetEnd;

    bool worldsFull;
    int  confirmSel;

    int  startBox;
    int  startBoxSel;
    int settingsPage;
    int settingsPageSel;

    int   gameMode;

    int   howtoSel;
    int   howtoScroll;
    int   howtoLine;
    LceScrollFlash howtoFlash;

    int   achSel;
    bool  achShowDesc;
    int   settingsScroll;
};

enum LceSettingsPage {
    LCE_SET_OPTIONS = 0,
    LCE_SET_AUDIO,
    LCE_SET_CONTROL,
    LCE_SET_GRAPHICS,
    LCE_SET_UI,
    LCE_SET_PAGES
};

class LceScreen {
public:
    virtual ~LceScreen() {}

    virtual void render(LceState& s);
    virtual void renderContent(LceState& s) = 0;

    virtual void handleInput(LceState& s, unsigned int pressed, unsigned int held) = 0;
};

LceScreen& lceMainScreen();
LceScreen& lceStartGameScreen();
LceScreen& lceLoadScreen();
LceScreen& lceCreateScreen();
LceScreen& lceMoreOptionsScreen();
LceScreen& lceHelpOptionsScreen();
LceScreen& lceSettingsScreen();
LceScreen& lceSettingsPageScreen();
LceScreen& lceControlsScreen();
LceScreen& lceSkinsScreen();
LceScreen& lceHowToPlayScreen();
LceScreen& lceHowToPageScreen();
LceScreen& lceAchievementsScreen();
void lceAchievementsLeave();
LceScreen& lcePauseScreen();
LceScreen& lceLoadingScreen();
LceScreen& lceSaveMessageScreen();

LceScreen* lceScreenFor(LceScreenId id);

void lceGoTo(LceState& s, LceScreenId to);

void lceLoadResetFocus(LceState& s);

#define LCE_GAMEMODES 2
const char* lceGameModeName(int mode);

int  lceDifficulty(void);
void lceDifficultyStep(int dir);

#define LCE_DIFFICULTIES 4
const char* lceDifficultyName(int difficulty);

void lceGoBack(LceState& s);

void lceStateInit(LceState& s);

void lceOpen(MenuState& m, LceScreenId to, bool inGame);
extern LceState g_lce;
void lceCreateWorld(LceState& s);

#define LCE_CAN_HOST (netGuestsHere() > 0)

enum LceStartBox { LCE_START_NONE = 0, LCE_START_CREATIVE, LCE_START_SAVEDINCREATIVE,
                   LCE_START_HOST_PRIVILEGES, LCE_START_WAY };
int  lceStartBoxFor(const LceState& s, bool loading);

bool lceWorldBeenCreative(const LceState& s, int index);
void lceStartBoxRender(const LceState& s);

int  lceStartBoxInput(LceState& s, unsigned int pressed);

void lceLoadWorld(LceState& s, int index);

int  lceHostOptionsOf(const LceState& s);
int  lceGameRulesOf(const LceState& s);
void lceOptionsIntoState(LceState& s, int hostOptions, int gameRules);
void lceCreateOptionsReset(LceState& s);

void lcePlayTutorial(LceState& s);
bool lceStartShowcase(LceState& s);
void lceWorldIcon(float x, float y, float size, int index);

#endif
