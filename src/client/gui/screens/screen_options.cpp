
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>

#include "platform/dialog.h"
#include "platform/platform.h"
#include "world/level/local_players.h"
#include "client/gui/screens/menu.h"
#include <ctime>
#include "platform/sys.h"
#include "platform/audio/sound.h"
#include "client/gui/game_hints.h"
#if defined(PLATFORM_GC)
#include "platform/gc/gc.h"
#endif
#include <string>
#include "net/net_game.h"
#include "platform/path.h"
#include "client/skin/skin_pack.h"
#include "world/level/world.h"
#include "client/renderer/particle.h"
#include "client/gui/screens/control_scheme.h"
#include "client/gui/screens/skin_page.h"
#include "platform/power.h"
#include "client/achievements.h"

struct OptionRowDef {

    const char* group;
    const char* label;

    const char* values[9];
    int numValues;
    int def;
    bool percent;
    int percentMin;
    int percentStep;

    bool button;
};

#define OPT_CATEGORIES 4
#define OPT_MAX_ROWS   20

static const OptionRowDef g_optionRows[OPT_CATEGORIES][OPT_MAX_ROWS] = {
    {

        { "Game", "Difficulty",   {"Peaceful", "Easy", "Normal", "Hard"}, 4, 2 },

        { 0,      "Third Person", {"Off", "Behind", "In Front", 0}, 3, 0 },

        { 0,      "Autosave Interval", {"Off", "15 Minutes", "30 Minutes", "45 Minutes", "60 Minutes",
                                   "75 Minutes", "90 Minutes", "105 Minutes", "120 Minutes"}, 9, 2 },

        { 0,      "Change Skin",  {0, 0, 0, 0}, 1, 0, false, 0, 0, true },

#if defined(PLATFORM_ANDROID)
        { "Interface", "HUD Size",  {"1", "2", "3", 0}, 3, 1 },
#elif defined(PLATFORM_TV)
        { "Interface", "HUD Size",  {"1", "2", "3", 0}, 3, 2 },
#else
        { "Interface", "HUD Size",  {"1", "2", "3", 0}, 3, 0 },
#endif
        { 0,           "Show FPS",   {"Off", "On", 0, 0}, 2, 0 },

        { 0,           "Show Coordinates", {"Off", "On", 0, 0}, 2, 0 },
        { 0,           "Block Outline",    {"Off", "On", 0, 0}, 2, 1 },

        { 0,           "Hide GUI",         {"Off", "On", 0, 0}, 2, 0 },

        { 0,           "Animated Character", {"Off", "On", 0, 0}, 2, 0 },

        { 0,           "Interface Opacity", {0, 0, 0, 0}, 11, 8, true, 0, 10 },

        { 0,           "In-Game Tooltips",      {"Off", "On", 0, 0}, 2, 1 },
        { 0,           "Display Hand",          {"Off", "On", 0, 0}, 2, 1 },
        { 0,           "Custom Skin Animation", {"Off", "On", 0, 0}, 2, 1 },
        { 0,           "Hints",                 {"Off", "On", 0, 0}, 2, 1 },
#if defined(PLATFORM_ANDROID)
        { 0,           "Pocket HUD",            {"Off", "On", 0, 0}, 2, 0 },
        { 0,           "GUI Size",              {0, 0, 0, 0}, 11, 0, true, 0, 10 },
#elif defined(PLATFORM_TV)
        { 0,           "GUI Size",              {"Normal", "Large", 0, 0}, 2, 1 },
#elif defined(PLATFORM_3DS)
        { 0,           "Mirror Touch Screen",   {"Off", "On", 0, 0}, 2, 0 },
#endif
#if SPLIT_SCREEN

        { 0,           "Large Crosshair",       {"Off", "On", 0, 0}, 2, 1 },
        { 0,           "Large Split Crosshair", {"Off", "On", 0, 0}, 2, 0 },
        { 0,           "Vertical Split Screen", {"Off", "On", 0, 0}, 2, 0 },
#endif
    },
    {

        { "Input", "Sensitivity",  {0, 0, 0, 0}, 21, 10, true, 0, 10 },

#if defined(PLATFORM_PS2)
        { 0,       "Dead Zone",     {0, 0, 0, 0}, 11, 6, true, 0, 5 },
#else
        { 0,       "Dead Zone",     {0, 0, 0, 0}, 11, 4, true, 0, 5 },
#endif
        { 0,       "Auto Jump",     {"Off", "On", 0, 0}, 2, 1 },

        { 0,       "Japanese Layout", {"Off", "On", 0, 0}, 2, 0 },

#if defined(PLATFORM_PC) || defined(PLATFORM_TV)
#if defined(PLATFORM_ANDROID)
        { 0,       "Control Scheme", {"Layout 1", "Layout 2", "Layout 3", "Layout 4", 0}, 4, 0,
          false, 0, 0, true },

        { 0,       "Split Controls", {"Off", "On", 0, 0}, 2, 0 },
        { 0,       "Button Opacity", {0, 0, 0, 0}, 10, 5, true, 10, 10 },
        { 0,       "Button Size", {"Small", "Normal", "Large", 0}, 3, 1 },
        { 0,       "Swap Jump and Sneak", {"Off", "On", 0, 0}, 2, 0 },
        { 0,       "Vibrate", {"Off", "On", 0, 0}, 2, 1 },
        { 0,       "Sword Block", {"Hold", "Toggle", 0, 0}, 2, 1 },
#else
#if defined(SCHEME_STICK)
        { 0,       "Control Scheme", {"Layout 1", "Layout 2", "Layout 3", "Layout 4", "Layout 5"}, 5, 0,
          false, 0, 0, true },
#else
        { 0,       "Control Scheme", {"Layout 1", "Layout 2", "Layout 3", 0, 0}, 3, 0,
          false, 0, 0, true },
#endif
#endif
#else
        { 0,       "Control Scheme", {"Layout 1", "Layout 2", "Layout 3", "Layout 4", "Layout 5"}, 5, 0,
          false, 0, 0, true },
#endif

#if defined(PLATFORM_ANDROID) || !(defined(PLATFORM_PC) || defined(PLATFORM_TV) || defined(PLATFORM_3DS))
        { 0,       "Auto Swim",     {"Off", "On", 0, 0}, 2, 1 },
#else
        { 0,       "Auto Swim",     {"Off", "On", 0, 0}, 2, 0 },
#endif
    },
    {

#if defined(PLATFORM_PC)

        { "Graphics", "View Distance",   {"Tiny", "Short", "Normal", "Far", "Very Far"}, 5, 3 },
#elif defined(PLATFORM_GC)
        { "Graphics", "View Distance",   {"Tiny", "Short", "Normal"}, 3, 1 },
#elif defined(PLATFORM_3DS)
        { "Graphics", "View Distance",   {"Tiny", "Short", "Normal", "Far", "Very Far"}, 5, 1 },
#elif defined(PLATFORM_XBOX)
        { "Graphics", "View Distance",   {"Tiny", "Short", "Normal", "Far", "Very Far"}, 5, 2 },
#elif defined(PLATFORM_WII)
        { "Graphics", "View Distance",   {"Tiny", "Short", "Normal", "Far"}, 4, 2 },
#elif !defined(PLATFORM_PS2)

        { "Graphics", "View Distance",   {"Tiny", "Short", "Normal", "Far"}, 4, 1 },
#else
        { "Graphics", "View Distance",   {"Tiny", "Short", "Normal"}, 3, 1 },
#endif

        { 0,          "Clouds",          {"Off", "Fast", "Fancy"}, 3, 1 },

        { 0,          "Leaves",          {"Fast", "Smart", "Fancy"}, 3, 0 },
        { 0,          "View Bobbing",    {"Off", "On", 0, 0}, 2, 1 },

        { 0,          "Animate Textures",{"Off", "On", 0, 0}, 2, 1 },

        { 0,          "Particles",       {"Off", "On", 0, 0}, 2, 1 },
        { 0,          "Smooth Lighting", {"Off", "On", 0, 0}, 2, 1 },

#if defined(PLATFORM_PC) || defined(PLATFORM_XBOX) || defined(PLATFORM_WII) && !defined(PLATFORM_GC)

#if defined(PLATFORM_ANDROID)
        { 0,          "Gamma",           {0, 0, 0, 0}, 11, 4, true, 0, 10 },
#else
        { 0,          "Gamma",           {0, 0, 0, 0}, 11, 5, true, 0, 10 },
#endif
#else
        { 0,          "Brightness",      {0, 0, 0, 0}, 11, 0, true, 0, 10 },
#endif

        { 0,          "60 FPS",          {"Off", "On", 0, 0}, 2, 0 },
        { "Experimental", "Mipmapping",  {"Off", "On", 0, 0}, 2, 1 },

        { 0,              "Bedrock Fog", {"Off", "On", 0, 0}, 2, 0 },

        { 0,              "Distance Fog", {0, 0, 0, 0}, 12, 1, true, -10, 10 },
#if defined(PLATFORM_TV)

        { 0,              "Widescreen",  {"Off", "On", 0, 0}, 2, 0 },
#endif
#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
        { 0,              "Deflicker",   {"Off", "On", 0, 0}, 2, 0 },
        { 0,              "Fit HUD to TV", {"Off", "On", 0, 0}, 2, 0 },
#endif
#if defined(PLATFORM_PS2)

        { 0,              "Progressive Scan", {"Off", "On", 0, 0}, 2, 0 },
#endif

    },
    {

        { "Audio", "Master",        {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "Music",         {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "Blocks",        {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "Hostile Mobs",  {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "Friendly Mobs", {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "Players",       {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "Ambient",       {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "Weather",       {0, 0, 0, 0}, 11, 10, true, 0, 10 },
        { 0,       "UI",            {0, 0, 0, 0}, 11, 10, true, 0, 10 },
    },
};

#if defined(PLATFORM_PS2)
static const int g_optionRowCount[OPT_CATEGORIES] = { 19, 6, 14, 9 };
#elif defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
static const int g_optionRowCount[OPT_CATEGORIES] = { 19, 6, 15, 9 };
#elif defined(PLATFORM_ANDROID)
static const int g_optionRowCount[OPT_CATEGORIES] = { 17, 12, 12, 9 };
#elif SPLIT_SCREEN
static const int g_optionRowCount[OPT_CATEGORIES] = { 18, 6, 12, 9 };
#elif defined(PLATFORM_3DS)
static const int g_optionRowCount[OPT_CATEGORIES] = { 16, 6, 12, 9 };
#else
static const int g_optionRowCount[OPT_CATEGORIES] = { 15, 6, 12, 9 };
#endif
static int g_optionValueIdx[OPT_CATEGORIES][OPT_MAX_ROWS];

extern float g_viewDist;
extern int   g_viewBobbing;
extern int   g_fancyGraphics;
extern int   g_fancyLeaves;
extern int   g_cloudMode;

bool g_bedrockFog = false;
extern int   g_noMipmap;
extern int   g_showFps;
extern int   g_showCoords;
extern int   g_difficulty;
extern int   g_autosave;
extern int   g_blockOutline;
extern int   g_animatedCharacter;
extern int   g_autoJump;
extern int   g_autoSwim;
extern int   g_fpsCap30;
extern int   g_hudStyle;
extern float g_sensitivity;
extern int   g_fineAim;
extern int   g_thirdPerson;
extern int   g_invertY;
extern int   g_southpaw;
extern int   g_animateTextures;
extern int   g_hideGui;
extern float g_hudOpacity;
extern int   g_particles;
extern int   g_gameTooltips;
int g_largeCrosshair[2] = { 1, 0 };
int g_splitVertical = 0;
extern int   g_displayHand;
extern int   g_skinAnim;
extern float g_analogDeadzone;
extern bool  g_worldBuilt;
extern bool  g_paused;
extern bool  g_optionsOpen;
extern World g_world;

#if defined(PLATFORM_PS2)
void renderPs2SetWidescreen(bool wide);
void renderPs2SetProgressive(bool prog);
#elif defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
void renderGxSetWidescreen(bool wide);
bool renderGxTvIsWide();
void renderGxSetDeflicker(bool on);
void renderGxSetMargins(bool on);
void renderGxSetGamma(float slider);
#endif

#define CAT_GRAPHICS    2
#define ROW_RENDERDIST  0
#define ROW_CLOUDS      1
#define ROW_LEAVES      2
#define ROW_BOBBING     3
#define ROW_ANIMTEX     4
#define ROW_PARTICLES   5
#define ROW_SMOOTHLIGHT 6
#define ROW_BRIGHTNESS  7
#define ROW_FPSCAP30    8
#define ROW_MIPMAP      9
#define ROW_BEDROCKFOG  10
#define ROW_FOG         11
#define ROW_WIDESCREEN  12
#define ROW_PROGRESSIVE 13
#define ROW_DEFLICKER   13
#define ROW_FITHUD   14

#if defined(PLATFORM_PC)

static const float kRenderDist[5] = { 16.0f, 24.0f, 40.0f, 56.0f, 88.0f };
static const int   kSquareChunks[5] = { 3, 4, 6, 8, 12 };
#define RENDER_DIST_RUNGS 5
#elif defined(PLATFORM_GC)

static const float kRenderDist[3] = { 12.0f, 16.0f, 24.0f };
static const int   kSquareChunks[3] = { 2, 3, 4 };
#define RENDER_DIST_RUNGS 3
#elif defined(PLATFORM_XBOX)

static const float kRenderDist[5] = { 16.0f, 24.0f, 40.0f, 56.0f, 88.0f };
static const int   kSquareChunks[5] = { 3, 4, 6, 8, 12 };
#define RENDER_DIST_RUNGS 5
#elif defined(PLATFORM_WII)

static const float kRenderDist[4] = { 16.0f, 24.0f, 40.0f, 56.0f };
static const int   kSquareChunks[4] = { 3, 4, 6, 8 };
#define RENDER_DIST_RUNGS 4
#elif defined(PLATFORM_3DS)

static const float kRenderDist[5] = { 12.0f, 16.0f, 24.0f, 40.0f, 56.0f };
static const int   kSquareChunks[5] = { 2, 3, 4, 6, 8 };
#define RENDER_DIST_RUNGS 5
#elif !defined(PLATFORM_PS2)

static const float kRenderDist[4] = { 12.0f, 16.0f, 24.0f, 40.0f };
static const int   kSquareChunks[4] = { 2, 3, 4, 6 };
#define RENDER_DIST_RUNGS 4
#else
static const float kRenderDist[3] = { 12.0f, 16.0f, 24.0f };
static const int   kSquareChunks[3] = { 2, 3, 4 };
#define RENDER_DIST_RUNGS 3
#endif
int g_squareChunks = 3;
extern int g_lowMemPsp;

#if defined(PLATFORM_GC) || defined(PLATFORM_PS2)
static int renderDistChoices() { return RENDER_DIST_RUNGS; }
#else
static int renderDistChoices() { return g_lowMemPsp ? 2 : RENDER_DIST_RUNGS; }
#endif

unsigned chunkMeshPoolBytes();
#if defined(PLATFORM_GC)
static bool fancyLeavesFit() { return true; }
#else
static bool fancyLeavesFit() { return !g_lowMemPsp || chunkMeshPoolBytes() >= (6u << 20); }
#endif

#if defined(PLATFORM_PS2)
static bool fancyFits(int rd) { return rd < 2; }
#elif (defined(PLATFORM_TV) && !defined(PLATFORM_GC)) || defined(PLATFORM_PC)
static bool fancyFits(int) { return true; }
#else
static bool fancyFits(int rd) { return !g_lowMemPsp || rd == 0; }
#endif

#define CAT_CONTROLS     1
#define ROW_SENS         0
#define ROW_DEADZONE     1
#define ROW_AUTOJUMP     2
#define ROW_JPLAYOUT     3
#define ROW_SCHEME       4
#if defined(PLATFORM_ANDROID)
#define ROW_AUTOSWIM    11
#else
#define ROW_AUTOSWIM     5
#endif

#define CAT_GAME        0
#define ROW_DIFFICULTY  0
#define ROW_THIRDPERSON 1
#define ROW_AUTOSAVE    2
#define ROW_SKIN         3
#define ROW_HUDSTYLE     4
#define ROW_SHOWFPS      5
#define ROW_SHOWCOORDS   6
#define ROW_BLOCKOUTLINE 7
#define ROW_HIDEGUI      8
#define ROW_ANIMCHAR     9
#define ROW_HUDOPACITY  10
#define ROW_TOOLTIPS    11
#define ROW_DISPLAYHAND 12
#define ROW_SKINANIM    13
#define ROW_HINTS       14
#define ROW_GUISIZE     16
#define ROW_MIRROR      15

#define CAT_AUDIO       3
#define ROW_SOUNDVOL    0
#define ROW_CATVOL0     1

static const int kAutosaveTicks[9] = { 0, 18000, 36000, 54000, 72000, 90000, 108000, 126000, 144000 };

static const struct { const char* label; int* value; int def; } kPageSettings[] = {
    { "Invert Look", &g_invertY,  0 },
    { "Southpaw",    &g_southpaw, 0 },
    { "Fine Aim",    &g_fineAim,  1 },
};
#define PAGE_SETTINGS (int)(sizeof(kPageSettings) / sizeof(kPageSettings[0]))

#if MAX_LOCAL_PLAYERS > 1
static int s_guest[PAGE_SETTINGS + 1] = { 0, 0, 1, 0 };
static bool guestNow() { return currentPlayerSlot() > 0; }
#endif
static void pageKeep() {
#if MAX_LOCAL_PLAYERS > 1
    if (guestNow()) for (int i = 0; i < PAGE_SETTINGS; i++) s_guest[i] = *kPageSettings[i].value;
#endif
    optionsSaveLater();
}
void optionsSetInvertLook(int on) { g_invertY  = on ? 1 : 0; pageKeep(); }
void optionsSetSouthpaw(int on)   { g_southpaw = on ? 1 : 0; pageKeep(); }
void optionsSetFineAim(int on)    { g_fineAim  = on ? 1 : 0; pageKeep(); }

static void applyScheme(int pos) {
    const int* listed;
    const int n = controlSchemeListed(&listed);
    if (pos < 0 || pos >= n) pos = 0;
    g_controlScheme = listed[pos];
#if defined(SCHEME_STICK)
    extern int g_wiiRemoteMap;
    g_wiiRemoteMap = g_controlScheme >= SCHEME_STICK ? g_controlScheme - SCHEME_STICK + 1 : 0;
#endif
}
#if MAX_LOCAL_PLAYERS > 1

void optionsFpsCap(bool two) {
#if defined(PLATFORM_TV)
    g_fpsCap30 = two || !g_optionValueIdx[CAT_GRAPHICS][ROW_FPSCAP30];
#endif
}

#if defined(PLATFORM_PC)
static const int RENDER_DIST_TWO = 3;
#else
static const int RENDER_DIST_TWO = 1;
#endif
void optionsViewDist(bool two) {
    int rd = g_optionValueIdx[CAT_GRAPHICS][ROW_RENDERDIST];
    if (two && rd > RENDER_DIST_TWO) rd = RENDER_DIST_TWO;
    g_viewDist = kRenderDist[rd];
    g_squareChunks = kSquareChunks[rd];
}
void optionsGuestApply() {
    for (int i = 0; i < PAGE_SETTINGS; i++) *kPageSettings[i].value = s_guest[i];
    applyScheme(s_guest[PAGE_SETTINGS]);
}
#endif

unsigned int optionsValueSig() {
    unsigned int h = 2166136261u;
    for (int c = 0; c < OPT_CATEGORIES; c++)
        for (int r = 0; r < g_optionRowCount[c]; r++)
            h = (h ^ (unsigned int)g_optionValueIdx[c][r]) * 16777619u;
    return h;
}

static float s_meshedGamma = 0.0f;

static void optionsApply() {

    int leaves = g_optionValueIdx[CAT_GRAPHICS][ROW_LEAVES];
    if (!fancyLeavesFit() && leaves > 1) leaves = 1;

    const int dist = g_optionValueIdx[CAT_GRAPHICS][ROW_RENDERDIST];
    if (leaves > 1 && dist < renderDistChoices() && !fancyFits(dist)) leaves = 1;
    g_optionValueIdx[CAT_GRAPHICS][ROW_LEAVES] = leaves;
    g_fancyGraphics = (leaves > 0);
    g_fancyLeaves   = (leaves == 2);
    g_cloudMode     = g_optionValueIdx[CAT_GRAPHICS][ROW_CLOUDS];
    g_viewBobbing = g_optionValueIdx[CAT_GRAPHICS][ROW_BOBBING];
    int rd = g_optionValueIdx[CAT_GRAPHICS][ROW_RENDERDIST];
    if (rd < 0) rd = 0; else if (rd > RENDER_DIST_RUNGS - 1) rd = RENDER_DIST_RUNGS - 1;

    if (rd >= renderDistChoices()) rd = 0;
    g_optionValueIdx[CAT_GRAPHICS][ROW_RENDERDIST] = rd;
    g_viewDist    = kRenderDist[rd];
    g_squareChunks = kSquareChunks[rd];
    g_noMipmap    = (g_optionValueIdx[CAT_GRAPHICS][ROW_MIPMAP] == 1) ? 0 : 1;
    g_showFps     = g_optionValueIdx[CAT_GAME][ROW_SHOWFPS];
    g_showCoords  = g_optionValueIdx[CAT_GAME][ROW_SHOWCOORDS];
    g_hudStyle    = g_optionValueIdx[CAT_GAME][ROW_HUDSTYLE];
#if defined(PLATFORM_TV)
    extern bool g_guiLarge;
    g_guiLarge = g_optionValueIdx[CAT_GAME][15] != 0;
#endif
#if SPLIT_SCREEN
    const int* last = &g_optionValueIdx[CAT_GAME][g_optionRowCount[CAT_GAME] - 1];
    g_splitVertical = last[0];
    g_largeCrosshair[1] = last[-1];
    g_largeCrosshair[0] = last[-2];
#endif
#if defined(PLATFORM_ANDROID)
    extern int g_pocketHud;
    g_pocketHud = g_optionValueIdx[CAT_GAME][15];
    extern int g_panelSize;
    g_panelSize = g_optionValueIdx[CAT_GAME][ROW_GUISIZE];
    void glesPanelSize(int step);
    glesPanelSize(g_panelSize);
#endif
    int ai = g_optionValueIdx[CAT_GAME][ROW_AUTOSAVE];
    if (ai < 0) ai = 0; else if (ai > 8) ai = 8;
    g_autosave    = kAutosaveTicks[ai];
    g_blockOutline = g_optionValueIdx[CAT_GAME][ROW_BLOCKOUTLINE];
    g_animatedCharacter = g_optionValueIdx[CAT_GAME][ROW_ANIMCHAR];
    g_autoJump     = g_optionValueIdx[CAT_CONTROLS][ROW_AUTOJUMP];
    g_autoSwim     = g_optionValueIdx[CAT_CONTROLS][ROW_AUTOSWIM];
#if defined(PLATFORM_ANDROID)
    extern int g_splitControls;
    g_splitControls = g_optionValueIdx[CAT_CONTROLS][5];
    extern int g_touchOpacity;
    g_touchOpacity = 10 + 10 * g_optionValueIdx[CAT_CONTROLS][6];
    extern int g_touchSize, g_touchSwap, g_vibrate;
    g_touchSize = g_optionValueIdx[CAT_CONTROLS][7];
    g_touchSwap = g_optionValueIdx[CAT_CONTROLS][8];
    g_vibrate   = g_optionValueIdx[CAT_CONTROLS][9];
    extern int g_blockToggle;
    g_blockToggle = g_optionValueIdx[CAT_CONTROLS][10];
#endif
    g_japaneseLayout = g_optionValueIdx[CAT_CONTROLS][ROW_JPLAYOUT];
    g_fpsCap30     = !g_optionValueIdx[CAT_GRAPHICS][ROW_FPSCAP30];
    g_bedrockFog   = g_optionValueIdx[CAT_GRAPHICS][ROW_BEDROCKFOG] != 0;
    extern float g_fogAmount;
    g_fogAmount    = (g_optionValueIdx[CAT_GRAPHICS][ROW_FOG] - 1) * 0.035f;
#if defined(PLATFORM_PS2)
    renderPs2SetWidescreen(g_optionValueIdx[CAT_GRAPHICS][ROW_WIDESCREEN] != 0);
    renderPs2SetProgressive(g_optionValueIdx[CAT_GRAPHICS][ROW_PROGRESSIVE] != 0);
#elif defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    renderGxSetWidescreen(g_optionValueIdx[CAT_GRAPHICS][ROW_WIDESCREEN] != 0);
    renderGxSetDeflicker(g_optionValueIdx[CAT_GRAPHICS][ROW_DEFLICKER] != 0);
    renderGxSetMargins(g_optionValueIdx[CAT_GRAPHICS][ROW_FITHUD] != 0);
#endif
    g_difficulty  = g_optionValueIdx[CAT_GAME][ROW_DIFFICULTY];
    soundSetVolume(g_optionValueIdx[CAT_AUDIO][ROW_SOUNDVOL] / 10.0f);
    for (int c = 0; c < SND_CAT_COUNT; c++)
        soundSetCategoryVolume(c, g_optionValueIdx[CAT_AUDIO][ROW_CATVOL0 + c] / 10.0f);

    g_sensitivity = g_optionValueIdx[CAT_CONTROLS][ROW_SENS] / 10.0f;
#if MAX_LOCAL_PLAYERS > 1
    if (!guestNow())
#endif
        applyScheme(g_optionValueIdx[CAT_CONTROLS][ROW_SCHEME]);

    g_analogDeadzone = g_optionValueIdx[CAT_CONTROLS][ROW_DEADZONE] * 0.05f;
    int tp = g_optionValueIdx[CAT_GAME][ROW_THIRDPERSON];
    g_thirdPerson = (tp < 0 || tp > 2) ? 0 : tp;
    g_animateTextures= g_optionValueIdx[CAT_GRAPHICS][ROW_ANIMTEX];
    g_hideGui        = g_optionValueIdx[CAT_GAME][ROW_HIDEGUI];
    g_gameTooltips   = g_optionValueIdx[CAT_GAME][ROW_TOOLTIPS];
    g_displayHand    = g_optionValueIdx[CAT_GAME][ROW_DISPLAYHAND];
    g_skinAnim       = g_optionValueIdx[CAT_GAME][ROW_SKINANIM];
    g_hints          = g_optionValueIdx[CAT_GAME][ROW_HINTS];
#if defined(PLATFORM_3DS)
    extern int g_ctrMirror;
    g_ctrMirror      = g_optionValueIdx[CAT_GAME][ROW_MIRROR];
#endif

    g_hudOpacity     = g_optionValueIdx[CAT_GAME][ROW_HUDOPACITY] / 10.0f;

    int wantParticles = g_optionValueIdx[CAT_GRAPHICS][ROW_PARTICLES];
    if (!wantParticles && g_particles) particlesReset();
    g_particles = wantParticles;

    bool wantSmooth = g_optionValueIdx[CAT_GRAPHICS][ROW_SMOOTHLIGHT] != 0;
    if (wantSmooth != g_smoothLighting) {
        g_smoothLighting = wantSmooth;
        if (g_worldBuilt) worldMarkAllDirty(&g_world);
    }

#if defined(PLATFORM_PC)
    void renderGlSetGamma(float slider);
    renderGlSetGamma(g_optionValueIdx[CAT_GRAPHICS][ROW_BRIGHTNESS] / 10.0f);
    float wantGamma = 0.0f;
#elif defined(PLATFORM_XBOX) || defined(PLATFORM_WII) && !defined(PLATFORM_GC)
    renderGxSetGamma(g_optionValueIdx[CAT_GRAPHICS][ROW_BRIGHTNESS] / 10.0f);
    float wantGamma = 0.0f;
#else
    float wantGamma = (g_optionValueIdx[CAT_GRAPHICS][ROW_BRIGHTNESS] / 10.0f) * BRIGHT_GAMMA_MAX;
#endif
    if (wantGamma != g_brightGamma) {
        g_brightGamma = wantGamma;
        chunkInitBrightRamp();
    }

    if (!g_worldBuilt) s_meshedGamma = g_brightGamma;
}

static void optionsBrightnessCommit() {
    if (s_meshedGamma == g_brightGamma) return;
    s_meshedGamma = g_brightGamma;
    if (g_worldBuilt) worldMarkAllDirty(&g_world);
}

#if defined(PLATFORM_3DS)
bool ctrIsNew();
#endif
static void optionsSetDefaults() {
    for (int c = 0; c < OPT_CATEGORIES; c++)
        for (int r = 0; r < g_optionRowCount[c]; r++)
            g_optionValueIdx[c][r] = g_optionRows[c][r].def;
    for (int i = 0; i < PAGE_SETTINGS; i++)
        *kPageSettings[i].value = kPageSettings[i].def;
#if defined(PLATFORM_3DS)
    if (ctrIsNew()) g_optionValueIdx[CAT_GRAPHICS][ROW_RENDERDIST] = 2;
#endif
#if defined(PLATFORM_ANDROID)
    extern bool g_androidXperiaPlay;
    if (g_androidXperiaPlay) g_optionValueIdx[CAT_CONTROLS][ROW_SCHEME] = 3;
#endif

    if (g_lowMemPsp) g_optionValueIdx[CAT_GRAPHICS][ROW_CLOUDS] = 2;
#if defined(PLATFORM_TV) && !defined(PLATFORM_GC)
    g_optionValueIdx[CAT_GRAPHICS][ROW_LEAVES] = 2;
#endif
#if defined(PLATFORM_PS2)
    g_optionValueIdx[CAT_GRAPHICS][ROW_FPSCAP30] = 1;
#endif
#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    g_optionValueIdx[CAT_GRAPHICS][ROW_WIDESCREEN] = renderGxTvIsWide();
    g_optionValueIdx[CAT_GRAPHICS][ROW_FPSCAP30] = 1;
#if defined(PLATFORM_GC)
    g_optionValueIdx[CAT_GRAPHICS][ROW_FITHUD] = 1;
#endif
#endif
}

void optionsInitDefaults() {
    optionsSetDefaults();
    optionsApply();
}

void optionsCycleCameraMode() {
    int tp = g_optionValueIdx[CAT_GAME][ROW_THIRDPERSON] + 1;
    g_optionValueIdx[CAT_GAME][ROW_THIRDPERSON] = (tp < 0 || tp > 2) ? 0 : tp;
    optionsApply();
}

void optionsSetControlScheme(int scheme) {
    const int* listed;
    const int n = controlSchemeListed(&listed);
    for (int pos = 0; pos < n; pos++)
        if (listed[pos] == scheme) {
#if MAX_LOCAL_PLAYERS > 1
            if (guestNow()) { s_guest[PAGE_SETTINGS] = pos; applyScheme(pos); pageKeep(); return; }
#endif
            g_optionValueIdx[CAT_CONTROLS][ROW_SCHEME] = pos;
            optionsApply();
            pageKeep();
            return;
        }
}

static const char* optionsFile() { return savePath("options.txt"); }

static bool s_saveLater = false;

static unsigned int s_netId = 0;
unsigned int netIdOption() {
    if (s_netId) return s_netId;
    s_netId = (sysTimeUs() * 2654435761u ^ (unsigned int)time(0) * 40503u ^ (unsigned int)rand()) | 1;
    optionsSave();
    char line[64], mine[32];
    bool kept = false;
    snprintf(mine, sizeof mine, "NetId=%u", s_netId);
    if (FILE* f = fopen(optionsFile(), "r")) { while (fgets(line, sizeof line, f)) kept |= !strncmp(line, mine, strlen(mine)); fclose(f); }
#if defined(PLATFORM_GC)
    kept = true;
#endif
    if (kept) return s_netId;
    return s_netId = 0;
}
void optionsSaveLater() { s_saveLater = true; }
void optionsFlush() { if (s_saveLater) optionsSave(); }
void optionsSave() {
#if MAX_LOCAL_PLAYERS > 1
    if (guestNow()) { s_saveLater = true; return; }
#endif
    s_saveLater = false;
    PowerHold hold;
#if defined(PLATFORM_GC)

    char* text = 0;
    size_t size = 0;
    FILE* f = open_memstream(&text, &size);
#elif defined(PLATFORM_PC)

    const std::string path = optionsFile(), part = path + "_new";
    FILE* f = fopen(part.c_str(), "w");
#else
    FILE* f = fopen(optionsFile(), "w");
#endif
    if (!f) return;
    for (int c = 0; c < OPT_CATEGORIES; c++)
        for (int r = 0; r < g_optionRowCount[c]; r++) {
#if defined(PLATFORM_PS2)

            if (c == CAT_GRAPHICS && r == ROW_PROGRESSIVE) continue;
#endif
            fprintf(f, "%s=%d\n", g_optionRows[c][r].label, g_optionValueIdx[c][r]);
        }

    for (int i = 0; i < PAGE_SETTINGS; i++)
        fprintf(f, "%s=%d\n", kPageSettings[i].label, *kPageSettings[i].value);
    {
        char done[96];
        hintsCompletionGet(done, sizeof(done));
        fprintf(f, "TutorialCompletion=%s\n", done);
    }
    {
        char ach[96];
        achievementsOptionGet(ach, sizeof(ach));
        fprintf(f, "Achievements=%s\n", ach);
    }
    fprintf(f, "Skin=%s\n", skinOptionGet());
    if (g_netLocal) fprintf(f, "LocalPlay=1\n");
    if (s_netId) fprintf(f, "NetId=%u\n", s_netId);
#if MAX_LOCAL_PLAYERS > 1
    for (int i = 0; i <= PAGE_SETTINGS; i++)
        fprintf(f, "P2 %s=%d\n", i < PAGE_SETTINGS ? kPageSettings[i].label : "Layout", s_guest[i]);
    fprintf(f, "P2 Skin=%s\n", skinGuestOptionGet());
#endif
#if defined(PLATFORM_ANDROID)
    char lay[128];
    touchLayoutGet(lay, sizeof lay);
    fprintf(f, "TouchLayout=%s\n", lay);
#endif
#if defined(PLATFORM_ASKS_NAME)
    fprintf(f, "PlayerName=%s\n", g_playerName);
#endif
#if MAX_LOCAL_PLAYERS > 1
    fprintf(f, "GuestName=%s\n", g_guestName);
#endif
    {
        char favs[SKIN_MAX_FAVORITES * 96];
        skinFavoritesOptionGet(favs, sizeof(favs));
        fprintf(f, "SkinFavorites=%s\n", favs);
    }
#if defined(PLATFORM_PC)
    const bool ok = !ferror(f);
    if (fclose(f) == 0 && ok) rename(part.c_str(), path.c_str());
#else
    fclose(f);
#endif
#if defined(PLATFORM_GC)
    gcWriteLater(optionsFile(), text, size);
#endif
}

void optionsLoad() {
    optionsSetDefaults();
    FILE* f = fopen(optionsFile(), "r");

    if (f) {
        char line[1100];
        while (fgets(line, sizeof(line), f)) {
#if defined(PLATFORM_ASKS_NAME)
            if (strncmp(line, "PlayerName=", 11) == 0) { playerNameSet(line + 11); continue; }
#endif
#if MAX_LOCAL_PLAYERS > 1
            if (strncmp(line, "GuestName=", 10) == 0) { guestNameSet(line + 10); continue; }
#endif
            char* eq = strrchr(line, '=');
            if (!eq) continue;
            *eq = '\0';
            if (strcmp(line, "Skin") == 0) { skinOptionSet(eq + 1); continue; }
#if defined(PLATFORM_ANDROID)
            if (strcmp(line, "TouchLayout") == 0) { touchLayoutSet(eq + 1); continue; }
#endif
            if (strcmp(line, "LocalPlay") == 0) { g_netLocal = atoi(eq + 1) != 0; continue; }
            if (strcmp(line, "NetId") == 0) { s_netId = (unsigned int)strtoul(eq + 1, 0, 10); continue; }
            if (strcmp(line, "SkinFavorites") == 0) { skinFavoritesOptionSet(eq + 1); continue; }
            if (strcmp(line, "TutorialCompletion") == 0) { hintsCompletionSet(eq + 1); continue; }
            if (strcmp(line, "Achievements") == 0) { achievementsOptionSet(eq + 1); continue; }
            int val = atoi(eq + 1);
#if MAX_LOCAL_PLAYERS > 1
            if (strcmp(line, "P2 Skin") == 0) { skinGuestOptionSet(eq + 1); continue; }
            if (strncmp(line, "P2 ", 3) == 0) {
                for (int i = 0; i <= PAGE_SETTINGS; i++)
                    if (strcmp(line + 3, i < PAGE_SETTINGS ? kPageSettings[i].label : "Layout") == 0)
                        s_guest[i] = i < PAGE_SETTINGS ? val != 0 : val;
                continue;
            }
#endif
            if (strcmp(line, "Sound Volume") == 0) strcpy(line, "Master");
            if (strcmp(line, "Fog") == 0) { val = val > 0 ? 1 + val * 3 : 1; strcpy(line, "Distance Fog"); }

            if (strcmp(line, "Auto Save") == 0) {
                static const int kFromAutoSave[5] = { 0, 1, 1, 1, 2 };
                val = kFromAutoSave[val < 0 ? 0 : (val > 4 ? 4 : val)];
                strcpy(line, "Autosave Interval");
            } else if (strcmp(line, "Autosave") == 0) {
                static const int kFromAutosave[4] = { 0, 1, 1, 2 };
                val = kFromAutosave[val < 0 ? 0 : (val > 3 ? 3 : val)];
                strcpy(line, "Autosave Interval");
            }

            {
                bool claimed = false;
                for (int i = 0; i < PAGE_SETTINGS && !claimed; i++)
                    if (strcmp(line, kPageSettings[i].label) == 0) {
                        *kPageSettings[i].value = val ? 1 : 0;
                        claimed = true;
                    }
                if (claimed) continue;
            }
            for (int c = 0; c < OPT_CATEGORIES; c++)
                for (int r = 0; r < g_optionRowCount[c]; r++)
                    if (strcmp(line, g_optionRows[c][r].label) == 0) {
                        int nv = g_optionRows[c][r].numValues;
                        if (val < 0) val = 0; else if (val >= nv) val = nv - 1;
                        g_optionValueIdx[c][r] = val;
                    }
        }
        fclose(f);
    }
    optionsApply();
}

static int rowValueCount(int category, int row) {
    if (category == CAT_GRAPHICS && row == ROW_RENDERDIST) return renderDistChoices();

    if (category == CAT_GRAPHICS && row == ROW_LEAVES && !fancyLeavesFit()) return 2;
    return g_optionRows[category][row].numValues;
}

static bool optionRowIsBoolean(const OptionRowDef& row) {
    return row.numValues == 2 && strcmp(row.values[0], "Off") == 0 && strcmp(row.values[1], "On") == 0;
}

bool optionFind(const char* label, int* cat, int* row) {
    for (int c = 0; c < OPT_CATEGORIES; c++)
        for (int r = 0; r < g_optionRowCount[c]; r++)
            if (strcmp(g_optionRows[c][r].label, label) == 0) { *cat = c; *row = r; return true; }
    return false;
}
int  optionIndex(int c, int r)    { return g_optionValueIdx[c][r]; }
int  optionSteps(int c, int r)    { return rowValueCount(c, r); }
bool optionIsToggle(int c, int r) { return optionRowIsBoolean(g_optionRows[c][r]); }
bool optionIsDoor(int c, int r)   { return g_optionRows[c][r].button; }
void optionSetIndex(int c, int r, int v) {
    int n = rowValueCount(c, r);
    if (v < 0) v = 0; else if (v >= n) v = n - 1;
    g_optionValueIdx[c][r] = v;

    if (c == CAT_GRAPHICS && r == ROW_LEAVES && v == 2)
        while (!fancyFits(g_optionValueIdx[CAT_GRAPHICS][ROW_RENDERDIST])) g_optionValueIdx[CAT_GRAPHICS][ROW_RENDERDIST]--;
    optionsApply();
}
void optionValueText(int c, int r, char* buf, int cap) {
    const OptionRowDef& d = g_optionRows[c][r];
    int v = g_optionValueIdx[c][r];
    if (c == CAT_GRAPHICS && r == ROW_FOG && v < 2) snprintf(buf, cap, v ? "Minimal" : "Off");
#if defined(PLATFORM_ANDROID)
    else if (c == CAT_GAME && r == ROW_GUISIZE && v == 0) snprintf(buf, cap, "Auto");
#endif
    else if (d.percent) snprintf(buf, cap, "%d%%", d.percentMin + v * d.percentStep);
    else if (d.button && !d.values[0]) buf[0] = 0;
    else snprintf(buf, cap, "%s", d.values[v] ? d.values[v] : "");
}
void optionOpenDoor(int c, int r) {
    if (c == CAT_GAME && r == ROW_SKIN) skinPageOpen();
    else controlsPageOpen();
}

void optionsCommit() { optionsSave(); optionsBrightnessCommit(); }
void optionsResetDefaults() { optionsSetDefaults(); optionsApply(); }
