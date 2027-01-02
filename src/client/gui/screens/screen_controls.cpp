
#include "render/render_manager.h"
#include "platform/input.h"
#include "world/level/level.h"
#include "client/gui/hud.h"
#include <cstdio>
#include <cmath>
#include <cstring>

#include "client/gui/screens/screen.h"
#include "client/gui/screens/control_scheme.h"
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "gpu/sprite.h"
#include "gpu/button_icons.h"
#include "platform/path.h"

#define CONTROLS_ANCHOR_EDITOR 0

extern int g_invertY;
extern int g_pspIsGo;
extern int g_onEmulator;
extern int g_southpaw;
extern int g_fineAim;

int g_controlScheme = 0;
PLAYER_STATE(g_controlScheme)

static bool s_open = false;
bool controlsPageIsOpen() { return s_open; }

namespace {

enum {
    CA_USE, CA_ATTACK, CA_JUMP, CA_SNEAK, CA_HOTBAR_UP,
    CA_PREV, CA_NEXT,
    CA_LOOK_L, CA_LOOK_R, CA_LOOK_U, CA_LOOK_D,

    CA_DROP, CA_INVENTORY, CA_CRAFT, CA_THIRD,
    CA_COUNT
};

const unsigned int kLogical[CA_COUNT] = {
    BTN_LTRIGGER, BTN_RTRIGGER, BTN_START, BTN_DOWN, BTN_UP,
    BTN_LEFT, BTN_RIGHT,
    BTN_SQUARE, BTN_CIRCLE, BTN_TRIANGLE, BTN_CROSS,
    ACT_DROP, ACT_INVENTORY, ACT_CRAFT, ACT_THIRDPERSON,
};

#if defined(PLATFORM_3DS)

const unsigned int LOOK_RIGHT = BTN_CROSS, LOOK_DOWN = BTN_CIRCLE;
#else
const unsigned int LOOK_RIGHT = BTN_CIRCLE, LOOK_DOWN = BTN_CROSS;
#endif
const unsigned int kPhys[CONTROL_SCHEMES][CA_COUNT] = {

    { BTN_LTRIGGER, BTN_RTRIGGER, BTN_START, BTN_DOWN, BTN_UP,
      BTN_LEFT, BTN_RIGHT,
      BTN_SQUARE, LOOK_RIGHT, BTN_TRIANGLE, LOOK_DOWN,
      0, 0, 0, 0 },

#if defined(PLATFORM_3DS)

    { BTN_LTRIGGER, BTN_RTRIGGER, BTN_CROSS, BTN_DOWN, 0,
      BTN_LEFT, BTN_RIGHT,
      0, 0, 0, 0,
      BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE, BTN_UP },

    { BTN_RTRIGGER, BTN_LTRIGGER, BTN_UP, BTN_DOWN, 0,
      BTN_LEFT, BTN_RIGHT,
      0, 0, 0, 0,
      BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE, BTN_CROSS },
#else
    { BTN_LTRIGGER, BTN_RTRIGGER, BTN_UP, BTN_DOWN, BTN_START,
      BTN_LEFT, BTN_RIGHT,
      BTN_SQUARE, LOOK_RIGHT, BTN_TRIANGLE, LOOK_DOWN,
      0, 0, 0, 0 },

    { BTN_TRIANGLE, BTN_SQUARE, BTN_CROSS, BTN_CIRCLE, BTN_START,
      BTN_LTRIGGER, BTN_RTRIGGER,
      BTN_LEFT, BTN_RIGHT, BTN_UP, BTN_DOWN,
      0, 0, 0, 0 },
#endif

    { BTN_LTRIGGER, BTN_RTRIGGER, BTN_CROSS, BTN_R3, 0,
      BTN_L1, BTN_R1,
      0, 0, 0, 0,
      BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE, BTN_L3 },

    { BTN_LTRIGGER, BTN_RTRIGGER, BTN_CROSS, BTN_DOWN, 0,
      BTN_LEFT, BTN_RIGHT,
      0, 0, 0, 0,
      BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE, BTN_UP },

    { BTN_R1, BTN_L1, BTN_RTRIGGER, BTN_L3, 0,
      BTN_LEFT, BTN_RIGHT,
      0, 0, 0, 0,
      BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE, BTN_R3 },

    { BTN_R1, BTN_CROSS, BTN_L1, BTN_LTRIGGER, 0,
      BTN_LEFT, BTN_RIGHT,
      0, 0, 0, 0,
      BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE, BTN_L3 },
#if defined(PLATFORM_3DS)

    { BTN_LTRIGGER, BTN_RTRIGGER, BTN_UP, BTN_DOWN, BTN_START,
      BTN_LEFT, BTN_RIGHT,
      BTN_SQUARE, LOOK_RIGHT, BTN_TRIANGLE, LOOK_DOWN,
      0, 0, 0, 0 },
#endif
};

#if defined(PLATFORM_3DS)
}
extern bool g_new3ds;
namespace {

bool zHotbar(int scheme) { return kPhys[scheme][CA_PREV] == BTN_LEFT; }
#endif
#if defined(PLATFORM_3DS)
const bool kComboInv[CONTROL_SCHEMES] = { true, false, false, false, false, false, false, true };
#else
const bool kComboInv[CONTROL_SCHEMES] = { true, true, true, false, false, false, false };
#endif

bool s_haveController = false;

const float CTL_TEXT      = 1.0f;

#if defined(PLATFORM_3DS)
const float CTL_PANEL_W   = 158.0f;
#else
const float CTL_PANEL_W   = 172.0f;
#endif
const float CTL_PANEL_X   = (VW - CTL_PANEL_W) * 0.5f;

const float CTL_PANEL_Y   =  6.0f;
const float CTL_PANEL_H   = 32.0f;

const float CTL_CAPTION_Y = CTL_PANEL_Y +  3.0f;
const float CTL_BTN_W     = 16.0f;
const float CTL_BTN_H     = 10.0f;
const float CTL_BTN_PITCH = 19.0f;
const float CTL_BTN_Y     = CTL_PANEL_Y +  9.0f;

const float CTL_SW_W      = LA_TICKBOX_W * 0.5f;
const float CTL_SW_H      = LA_TICKBOX_H * 0.5f;
const float CTL_CHECK_Y   = CTL_PANEL_Y + 22.0f;
const float CTL_CHECK_GAP = 3.0f;

Texture s_art;
bool    s_artHave = false;
int     s_artKey  = -1;

#define ART_KEY_PSP 0
#define ART_KEY_GO  1
#define ART_KEY_DS3 2
#define ART_KEY_VITA 3
#define ART_KEY_WII 4

int artKey(int layout) {
#if defined(PLATFORM_WII)
    (void)layout;
    return ART_KEY_WII + (g_wiiPad > 2 ? 2 : g_wiiPad);
#endif
    if (controlSchemeIsStylus(layout)) return ART_KEY_VITA;
    if (controlSchemeIsPad(layout)) return ART_KEY_DS3;
    return g_pspIsGo ? ART_KEY_GO : ART_KEY_PSP;
}

void artFree() {
    if (s_artHave) { textureFree(&s_art); s_artHave = false; }
    s_artKey = -1;
}

void artEnsure(int layout) {
    const int key = artKey(layout);
    if (s_artKey == key) return;
    artFree();
#if defined(PLATFORM_XBOX)
    const char* pad = "xbox";
#elif defined(PLATFORM_TV)

    const char* pad = "ds2";
#else
    const char* pad = "ds3";
#endif
    const char* name = (key == ART_KEY_VITA) ? "vita" : (key == ART_KEY_DS3) ? pad
                     : (key == ART_KEY_GO) ? "go" : "psp";
#if defined(PLATFORM_3DS)
    name = g_new3ds ? "3ds_new" : "3ds";
#endif
#if defined(PLATFORM_WII)
    static const char* const kPads[3] = { "wii_gamecube", "wii_classic", "wii_remote" };
    name = kPads[key - ART_KEY_WII];
#endif
    char rel[64];
    snprintf(rel, sizeof(rel), "data/images/gui/controls/%s.png", name);

    s_artHave = textureLoad16Optional(assetPath(rel), &s_art, TEX_FMT_5551);

    if (!s_artHave && key == ART_KEY_GO) {
        s_artHave = textureLoad16Optional(assetPath("data/images/gui/controls/psp.png"),
                                          &s_art, TEX_FMT_5551);
        if (s_artHave) { s_artKey = ART_KEY_PSP; return; }
    }
    s_artKey  = key;
}

const unsigned int LCE_LINE_COL = 0xFF0FCCEBu;

struct Pseudo { const char* name; float x, y; float box; };

struct Anchor { unsigned int phys; float x, y; };

#if defined(PLATFORM_XBOX)

Anchor kAnchorsDs3[] = {
    { BTN_LTRIGGER, 23.0f,  4.0f },
    { BTN_RTRIGGER, 66.0f,  4.0f },
    { BTN_L1,       77.5f, 34.5f },
    { BTN_R1,       71.5f, 38.5f },
    { BTN_TRIANGLE, 69.5f, 14.5f },
    { BTN_SQUARE,   61.5f, 21.5f },
    { BTN_CIRCLE,   77.5f, 21.5f },
    { BTN_CROSS,    69.5f, 28.5f },
    { BTN_L3,       20.5f, 24.5f },
    { BTN_R3,       56.5f, 44.5f },
    { BTN_UP,       32.5f, 36.5f },
};
Pseudo kPseudoDs3[] = {
    { "Move", 20.5f, 20.5f, 0.0f },
    { "Look", 56.5f, 40.5f, 0.0f },
    { "Game Info", 13.5f, 34.5f, 0.0f },
    { "Pause",     19.5f, 38.5f, 0.0f },
};
#else
Anchor kAnchorsDs3[] = {
    { BTN_LTRIGGER, 20.5f,  4.0f },
    { BTN_RTRIGGER, 68.5f,  4.0f },
    { BTN_L1,       19.0f,  8.5f },
    { BTN_R1,       70.0f,  8.5f },
    { BTN_TRIANGLE, 70.5f, 23.5f },
    { BTN_SQUARE,   63.5f, 30.5f },
    { BTN_CIRCLE,   77.5f, 30.5f },
    { BTN_CROSS,    70.5f, 37.5f },

    { BTN_L3,       32.5f, 48.5f },
    { BTN_R3,       56.5f, 48.5f },
    { BTN_UP,       18.5f, 30.5f },
};Pseudo kPseudoDs3[] = {
    { "Move", 32.5f, 44.5f, 0.0f },
    { "Look", 56.5f, 44.5f, 0.0f },

    { "Game Info", 38.0f, 28.5f, 0.0f },
    { "Pause",     51.0f, 28.5f, 0.0f },
};
#endif

Anchor kAnchorsPsp[] = {
    { BTN_LTRIGGER, 11.0f,  6.0f },
    { BTN_RTRIGGER, 70.0f,  6.0f },
    { BTN_UP,       11.5f, 13.5f },
    { BTN_LEFT,      7.5f, 17.5f },
    { BTN_RIGHT,    15.5f, 17.5f },
    { BTN_DOWN,     11.5f, 21.5f },

    { BTN_TRIANGLE, 69.5f, 13.5f },
    { BTN_SQUARE,   65.5f, 17.5f },
    { BTN_CIRCLE,   73.5f, 17.5f },
    { BTN_CROSS,    69.5f, 21.5f },
    { BTN_START,    61.0f, 34.0f },
};Pseudo kPseudoPsp[] = {
    { "Move", 12.0f, 28.5f, 0.0f },

    { "Pause/Info",      56.0f, 34.0f, 0.0f },
};

Anchor kAnchorsGo[] = {
    { BTN_LTRIGGER,  0.5f, 38.0f },
    { BTN_RTRIGGER, 78.0f, 38.0f },
    { BTN_UP,       16.0f, 47.0f },
    { BTN_LEFT,     12.0f, 51.5f },
    { BTN_RIGHT,    20.5f, 51.5f },
    { BTN_DOWN,     16.5f, 55.5f },
    { BTN_TRIANGLE, 62.0f, 47.5f },
    { BTN_SQUARE,   58.0f, 51.5f },
    { BTN_CIRCLE,   66.5f, 51.5f },
    { BTN_CROSS,    62.5f, 55.5f },

    { BTN_START,    47.5f, 57.5f },
};

Anchor kAnchorsVita[] = {
    { BTN_LTRIGGER,  17.0f,  11.0f },
    { BTN_RTRIGGER, 143.0f,  11.0f },
    { BTN_UP,        21.5f,  22.0f },
    { BTN_LEFT,      13.5f,  30.0f },
    { BTN_RIGHT,     28.5f,  30.0f },
    { BTN_DOWN,      21.5f,  37.0f },
    { BTN_TRIANGLE, 138.5f,  22.0f },
    { BTN_SQUARE,   131.0f,  30.0f },
    { BTN_CIRCLE,   146.5f,  30.0f },
    { BTN_CROSS,    138.5f,  37.0f },
    { BTN_START,    143.0f,  60.0f },
};
Pseudo kPseudoVita[] = {
    { "Move",  26.5f,  50.0f, 0.0f },
    { "Look", 133.5f,  50.0f, 0.0f },

    { "Pause",     143.0f,  60.0f, 0.0f },
    { "Game Info", 131.0f,  60.0f, 0.0f },
};

Pseudo kPseudoGo[] = {
    { "Move", 31.0f, 55.5f, 0.0f },
    { "Pause/Info",      47.5f, 53.5f, 0.0f },
};

const char* const kActionName[CA_COUNT] = {
    "Place", "Break", "Jump", "Sneak", "Drop",
    "Prev Item", "Next Item",
    "Look", "Look", "Look", "Look",
#if defined(PLATFORM_3DS)
    "Drop", "Inventory", "Crafting", "Camera",
#else
    "Drop", "Inventory", "Crafting", "Camera Mode",
#endif
};

#if defined(PLATFORM_3DS)
Anchor kAnchors3ds[] = {
    { BTN_LTRIGGER, 4.5f, 20.5f }, { BTN_RTRIGGER, 85.5f, 20.5f },
    { BTN_UP,       11.5f, 44.5f }, { BTN_LEFT,      7.5f, 48.5f },
    { BTN_RIGHT,    15.5f, 48.5f }, { BTN_DOWN,     11.5f, 52.5f },
    { BTN_TRIANGLE, 79.5f, 30.5f }, { BTN_SQUARE,   73.5f, 36.5f },
    { BTN_CIRCLE,   79.5f, 42.5f }, { BTN_CROSS,    85.5f, 36.5f },
    { BTN_START,    58.5f, 60.5f },
    { BTN_L1,       17.5f, 20.5f }, { BTN_R1,       72.5f, 20.5f },
};
Anchor kAnchors3dsNew[] = {
    { BTN_LTRIGGER, 4.5f, 20.5f }, { BTN_RTRIGGER, 85.5f, 20.5f },
    { BTN_UP,       11.5f, 44.5f }, { BTN_LEFT,      7.5f, 48.5f },
    { BTN_RIGHT,    15.5f, 48.5f }, { BTN_DOWN,     11.5f, 52.5f },
    { BTN_TRIANGLE, 78.5f, 32.5f }, { BTN_SQUARE,   72.5f, 38.5f },
    { BTN_CIRCLE,   78.5f, 44.5f }, { BTN_CROSS,    84.5f, 38.5f },
    { BTN_START,    72.5f, 53.5f },
    { BTN_L1,       17.5f, 20.5f }, { BTN_R1,       72.5f, 20.5f },
};
Pseudo kPseudo3dsNew[] = {
    { "Move", 11.5f, 32.5f, 0.0f },
    { "Pause/Info", 72.5f, 59.5f, 0.0f },
};
Pseudo kPseudoTouch3dsNew[] = {
    { "Move", 11.5f, 32.5f, 0.0f },
    { "Look", 71.5f, 28.5f, 0.0f },
    { "Pause",     72.5f, 53.5f, 0.0f },
    { "Game Info", 72.5f, 59.5f, 0.0f },
};
Pseudo kPseudo3ds[] = {
    { "Move", 11.5f, 32.5f, 0.0f },
    { "Pause/Info", 30.5f, 60.5f, 0.0f },
};
Pseudo kPseudoTouch3ds[] = {
    { "Move", 11.5f, 32.5f, 0.0f },
    { "Look", 45.5f, 42.5f, 0.0f },
    { "Pause",     58.5f, 60.5f, 0.0f },
    { "Game Info", 30.5f, 60.5f, 0.0f },
};
#endif

#if defined(PLATFORM_WII)
Anchor kAnchorsCube[] = {
    { BTN_LTRIGGER, 11.5f, 3.5f }, { BTN_RTRIGGER, 68.5f, 3.5f },
    { BTN_L1,       24.5f, 41.5f }, { BTN_R1,       32.5f, 41.5f },
    { BTN_L3,       28.5f, 37.5f }, { BTN_R3,       28.5f, 45.5f },
    { BTN_TRIANGLE, 66.5f, 13.5f }, { BTN_SQUARE,   57.5f, 28.5f },
    { BTN_CIRCLE,   78.5f, 21.5f }, { BTN_CROSS,    68.5f, 22.5f },
};
Pseudo kPseudoCube[] = {
    { "Move", 15.5f, 21.5f, 0.0f }, { "Look", 55.5f, 41.5f, 0.0f },
    { "Pause", 42.5f, 23.5f, 0.0f }, { "Info (+Start)", 80.5f, 8.5f, 0.0f },
};
Anchor kAnchorsClassic[] = {
    { BTN_L1,       20.5f, 3.5f }, { BTN_R1,       77.5f, 3.5f },
    { BTN_LTRIGGER, 39.5f, 3.5f }, { BTN_RTRIGGER, 59.5f, 3.5f },
    { BTN_L3,       18.5f, 19.5f }, { BTN_R3,       18.5f, 29.5f },
    { BTN_TRIANGLE, 79.5f, 16.5f }, { BTN_SQUARE,   70.5f, 24.5f },
    { BTN_CIRCLE,   88.5f, 24.5f }, { BTN_CROSS,    79.5f, 32.5f },
};
Pseudo kPseudoClassic[] = {
    { "Move", 36.5f, 39.5f, 0.0f }, { "Look", 62.5f, 39.5f, 0.0f },
    { "Pause", 57.5f, 23.5f, 0.0f }, { "Game Info", 41.5f, 23.5f, 0.0f },
};
Anchor kAnchorsRemote[] = {
    { BTN_LTRIGGER, 47.5f, 21.5f }, { BTN_R3,       50.5f, 15.5f },
    { BTN_RTRIGGER, 100.5f, 17.5f }, { BTN_CROSS,   90.5f, 19.5f },
    { BTN_L3,       90.5f, 6.5f }, { BTN_CIRCLE,  90.5f, 13.5f },
    { BTN_L1,       87.5f, 9.5f }, { BTN_R1,      93.5f, 9.5f },
    { BTN_TRIANGLE, 83.5f, 30.5f }, { BTN_SQUARE,  97.5f, 30.5f },
};
Pseudo kPseudoRemote[] = {
    { "Move", 37.5f, 3.5f, 0.0f }, { "Look", 90.5f, 1.5f, 0.0f },
    { "Pause", 90.5f, 30.5f, 0.0f }, { "Game Info", 90.5f, 49.5f, 0.0f },
};

Anchor kAnchorsStickR[] = {
    { BTN_LTRIGGER, 47.5f, 21.5f }, { BTN_RTRIGGER, 100.5f, 17.5f },
    { BTN_CROSS,    50.5f, 15.5f }, { BTN_R3,      90.5f, 19.5f },
    { BTN_L1,       83.5f, 30.5f }, { BTN_R1,      97.5f, 30.5f },
    { BTN_TRIANGLE, 90.5f, 49.5f }, { BTN_SQUARE,  90.5f, 55.5f },
};
Anchor kAnchorsStickL[] = {
    { BTN_RTRIGGER, 47.5f, 21.5f }, { BTN_LTRIGGER, 100.5f, 17.5f },
    { BTN_CROSS,    50.5f, 15.5f }, { BTN_R3,      90.5f, 19.5f },
    { BTN_L1,       83.5f, 30.5f }, { BTN_R1,      97.5f, 30.5f },
    { BTN_TRIANGLE, 90.5f, 49.5f }, { BTN_SQUARE,  90.5f, 55.5f },
};
Pseudo kPseudoStick[] = {
    { "Look", 37.5f, 3.5f, 0.0f }, { "Move", 90.5f, 9.5f, 0.0f }, { "Pause", 90.5f, 30.5f, 0.0f },
};
#endif

#if defined(SCHEME_STICK)
extern int s_nav;
#endif
struct ArtAnchors {
    Anchor* an; int anCount;
    Pseudo* ps; int psCount;
};
ArtAnchors anchorsForArt(int artKey) {
    ArtAnchors a = { 0, 0, 0, 0 };
#if defined(PLATFORM_WII)
    static const ArtAnchors kWii[3] = { { kAnchorsCube, 10, kPseudoCube, 4 }, { kAnchorsClassic, 10, kPseudoClassic, 4 },
                                        { kAnchorsRemote, 10, kPseudoRemote, 4 } };
    static_assert(sizeof kAnchorsCube == 10 * sizeof(Anchor) && sizeof kAnchorsClassic == sizeof kAnchorsCube &&
                  sizeof kAnchorsRemote == sizeof kAnchorsCube, "the counts above");
    static const ArtAnchors kRemote[2] = { { kAnchorsStickR, 8, kPseudoStick, 3 }, { kAnchorsStickL, 8, kPseudoStick, 3 } };
#if defined(SCHEME_STICK)
    if (artKey == ART_KEY_WII + 2 && s_nav >= SCHEME_STICK) return kRemote[s_nav - SCHEME_STICK];
#endif
    if (artKey >= ART_KEY_WII) return kWii[artKey - ART_KEY_WII];
#endif
#if defined(PLATFORM_3DS)
    a.an = kAnchors3ds; a.anCount = (int)(sizeof(kAnchors3ds) / sizeof(kAnchors3ds[0]));
    if (artKey == ART_KEY_VITA) { a.ps = kPseudoTouch3ds; a.psCount = 4; }
    else                        { a.ps = kPseudo3ds;    a.psCount = 2; }
    if (g_new3ds) {
        a.an = kAnchors3dsNew;
        a.ps = artKey == ART_KEY_VITA ? kPseudoTouch3dsNew : kPseudo3dsNew;
    }
    return a;
#endif
    if (artKey == ART_KEY_DS3) {
        a.an = kAnchorsDs3; a.anCount = (int)(sizeof(kAnchorsDs3) / sizeof(kAnchorsDs3[0]));
        a.ps = kPseudoDs3;  a.psCount = (int)(sizeof(kPseudoDs3) / sizeof(kPseudoDs3[0]));
    } else if (artKey == ART_KEY_VITA) {
        a.an = kAnchorsVita; a.anCount = (int)(sizeof(kAnchorsVita) / sizeof(kAnchorsVita[0]));
        a.ps = kPseudoVita;  a.psCount = (int)(sizeof(kPseudoVita) / sizeof(kPseudoVita[0]));
    } else if (artKey == ART_KEY_GO) {
        a.an = kAnchorsGo;  a.anCount = (int)(sizeof(kAnchorsGo) / sizeof(kAnchorsGo[0]));
        a.ps = kPseudoGo;   a.psCount = (int)(sizeof(kPseudoGo) / sizeof(kPseudoGo[0]));
    } else if (artKey == ART_KEY_PSP) {
        a.an = kAnchorsPsp; a.anCount = (int)(sizeof(kAnchorsPsp) / sizeof(kAnchorsPsp[0]));
        a.ps = kPseudoPsp;  a.psCount = (int)(sizeof(kPseudoPsp) / sizeof(kPseudoPsp[0]));
    }
    return a;
}

struct Lead { const char* text; float ax, ay; float box; float bx, by; };

#if CONTROLS_ANCHOR_EDITOR

bool  s_editing  = false;
int   s_editIdx  = 0;
float s_editStep = 0.5f;

struct ButtonName { unsigned int mask; const char* token; const char* label; };
const ButtonName kButtonNames[] = {
    { BTN_LTRIGGER, "BTN_LTRIGGER", "L / L2" },
    { BTN_RTRIGGER, "BTN_RTRIGGER", "R / R2" },
    { BTN_L1,       "BTN_L1",       "L1" },
    { BTN_R1,       "BTN_R1",       "R1" },
    { BTN_L3,       "BTN_L3",       "L3" },
    { BTN_R3,       "BTN_R3",       "R3" },
    { BTN_UP,       "BTN_UP",       "D-pad Up" },
    { BTN_DOWN,     "BTN_DOWN",     "D-pad Down" },
    { BTN_LEFT,     "BTN_LEFT",     "D-pad Left" },
    { BTN_RIGHT,    "BTN_RIGHT",    "D-pad Right" },
    { BTN_TRIANGLE, "BTN_TRIANGLE", "Triangle" },
    { BTN_SQUARE,   "BTN_SQUARE",   "Square" },
    { BTN_CIRCLE,   "BTN_CIRCLE",   "Circle" },
    { BTN_CROSS,    "BTN_CROSS",    "Cross" },
    { BTN_START,    "BTN_START",    "Start" },
};
const ButtonName* buttonName(unsigned int mask) {
    for (unsigned i = 0; i < sizeof(kButtonNames) / sizeof(kButtonNames[0]); i++)
        if (kButtonNames[i].mask == mask) return &kButtonNames[i];
    return 0;
}
#endif

const float CTL_ART_X = 20.0f;

const float CTL_ART_Y = 60.0f;
const float CTL_ART_W = 200.0f;
const float CTL_ART_H = 66.0f;

int collectLeads(int scheme, const ArtAnchors& a, Lead* out, int max) {
#if defined(SCHEME_STICK)
    if (scheme >= CONTROL_SCHEMES || g_wiiPad >= 2) scheme = SCHEME_DS3;
#endif
    int n = 0;
    int count[CA_COUNT + 4];
    for (int act = 0; act < CA_COUNT && n < max; act++) {
        unsigned int phys = kPhys[scheme][act];
        if (!phys) continue;
#if defined(PLATFORM_3DS)
        if (g_new3ds && zHotbar(scheme)) phys = act == CA_PREV ? BTN_L1 : act == CA_NEXT ? BTN_R1 : phys;
#endif
        const Anchor* hit = 0;
        for (int i = 0; i < a.anCount; i++)
            if (a.an[i].phys == phys) { hit = &a.an[i]; break; }
        if (!hit) continue;
        int at = -1;
        for (int i = 0; i < n; i++)
            if (out[i].text == kActionName[act]) { at = i; break; }
        if (at < 0) {
            out[n].text = kActionName[act]; out[n].ax = hit->x; out[n].ay = hit->y;
            out[n].box = 0.0f; out[n].bx = out[n].by = -1.0f; count[n] = 1; n++;
        } else {
            count[at]++;
            out[at].ax += (hit->x - out[at].ax) / (float)count[at];
            out[at].ay += (hit->y - out[at].ay) / (float)count[at];
        }
    }

    if (kComboInv[scheme] && n < max) {
        const Anchor* l = 0; const Anchor* r = 0;
        for (int i = 0; i < a.anCount; i++) {
            if (a.an[i].phys == BTN_LTRIGGER) l = &a.an[i];
            if (a.an[i].phys == BTN_RTRIGGER) r = &a.an[i];
        }
        if (l && r) {
            out[n].text = "Inventory"; out[n].box = 0.0f;
            out[n].ax = l->x; out[n].ay = l->y;
            out[n].bx = r->x; out[n].by = r->y;
            n++;
        }
    }

    for (int i = 0; i < a.psCount && n < max; i++) {
        bool taken = false;
        for (int j = 0; j < n && !taken; j++)
            if (strcmp(out[j].text, a.ps[i].name) == 0) taken = true;
        if (taken) continue;
        out[n].text = a.ps[i].name; out[n].ax = a.ps[i].x; out[n].ay = a.ps[i].y;
        out[n].box = a.ps[i].box; out[n].bx = out[n].by = -1.0f; n++;
    }

    if (controlSchemeSwapped(scheme)) {
        Lead* look = 0; Lead* move = 0;
        for (int i = 0; i < n; i++) {
            if (!strcmp(out[i].text, "Look")) look = &out[i];
            if (!strcmp(out[i].text, "Move")) move = &out[i];
        }
        if (look && move) {
            const float x = look->ax, y = look->ay;
            look->ax = move->ax; look->ay = move->ay;
            move->ax = x;        move->ay = y;
        }
    }
    return n;
}

#if CONTROLS_ANCHOR_EDITOR

struct EditTarget { float* x; float* y; const char* label; };
int editCount(const ArtAnchors& a) { return a.anCount + a.psCount; }
EditTarget editTarget(const ArtAnchors& a, int idx) {
    EditTarget t = { 0, 0, "?" };
    if (idx >= 0 && idx < a.anCount) {
        t.x = &a.an[idx].x; t.y = &a.an[idx].y;
        const ButtonName* bn = buttonName(a.an[idx].phys);
        t.label = bn ? bn->label : "?";
    } else if (idx >= a.anCount && idx - a.anCount < a.psCount) {
        Pseudo& p = a.ps[idx - a.anCount];
        t.x = &p.x; t.y = &p.y; t.label = p.name;
    }
    return t;
}

int collectEditing(const ArtAnchors& a, Lead* out, int max) {
    int n = 0;
    for (int i = 0; i < a.anCount && n < max; i++) {
        const ButtonName* bn = buttonName(a.an[i].phys);
        out[n].text = bn ? bn->label : "?";
        out[n].ax = a.an[i].x; out[n].ay = a.an[i].y; out[n].box = 0.0f;
        out[n].bx = out[n].by = -1.0f; n++;
    }
    for (int i = 0; i < a.psCount && n < max; i++) {
        out[n].text = a.ps[i].name; out[n].ax = a.ps[i].x;
        out[n].ay = a.ps[i].y; out[n].box = a.ps[i].box;
        out[n].bx = out[n].by = -1.0f; n++;
    }
    return n;
}

void anchorsSave(int artKey) {
    const ArtAnchors a = anchorsForArt(artKey);
    if (!a.anCount) return;
    FILE* f = fopen(assetPath("controls_anchors.txt"), "w");
    if (!f) return;
    const char* which = (artKey == ART_KEY_VITA) ? "Vita" : (artKey == ART_KEY_DS3) ? "Ds3"
                      : (artKey == ART_KEY_GO)  ? "Go" : "Psp";
    fprintf(f, "// Written by the in-game anchor editor: Options > Controls > Open,\n"
               "// then START. Paste these over the tables in screen_controls.cpp.\n\n");
    fprintf(f, "Anchor kAnchors%s[] = {\n", which);
    for (int i = 0; i < a.anCount; i++) {
        const ButtonName* bn = buttonName(a.an[i].phys);
        char tok[32];
        snprintf(tok, sizeof(tok), "%s,", bn ? bn->token : "0");
        fprintf(f, "    { %-20s %5.1ff, %5.1ff },\n", tok, a.an[i].x, a.an[i].y);
    }
    fprintf(f, "};\n\nPseudo kPseudo%s[] = {\n", which);
    for (int i = 0; i < a.psCount; i++) {
        char tok[32];
        snprintf(tok, sizeof(tok), "\"%s\",", a.ps[i].name);
        fprintf(f, "    { %-14s %5.1ff, %5.1ff, %4.1ff },\n",
                tok, a.ps[i].x, a.ps[i].y, a.ps[i].box);
    }
    fprintf(f, "};\n");
    fclose(f);
}

void drawEditor(MenuState& s, float artX, float artY, float k) {
    if (!s_editing) return;
    const ArtAnchors a = anchorsForArt(s_artKey);
    EditTarget t = editTarget(a, s_editIdx);
    if (!t.x) return;
    const unsigned int CYAN = 0xFFFFFF00u;
    const float cx = floorf(artX + *t.x * k);
    const float cy = floorf(artY + *t.y * k);
    drawRect(cx - 5.0f, cy, 11.0f, 1.0f, CYAN);
    drawRect(cx, cy - 5.0f, 1.0f, 11.0f, CYAN);

    const char* art = (s_artKey == ART_KEY_VITA) ? "vita" : (s_artKey == ART_KEY_DS3) ? "ds3"
                    : (s_artKey == ART_KEY_GO)  ? "go" : "psp";
    char line[80];
    snprintf(line, sizeof(line), "%s  %d/%d  %s  %.1f, %.1f  step %.1f",
             art, s_editIdx + 1, editCount(a), t.label, *t.x, *t.y, s_editStep);
    fontDrawTextShadow(&s.font, CTL_ART_X * UI_SCALE,
                       (CTL_ART_Y - 5.0f) * UI_SCALE, line, CYAN, CTL_TEXT);
}

#endif

void drawCombLead(MenuState& s, const Lead& L, float artX, float artY, float k) {
    const float ax = floorf(artX + L.ax * k), ay = floorf(artY + L.ay * k);
    const float bx = floorf(artX + L.bx * k), by = floorf(artY + L.by * k);
    const float ly = floorf(artY) - 4.0f;
    const float x0 = ax < bx ? ax : bx, x1 = ax < bx ? bx : ax;
    drawRect(x0, ly, x1 - x0 + 1.0f, 1.0f, LCE_LINE_COL);
    drawRect(ax, ly, 1.0f, ay - ly + 1.0f, LCE_LINE_COL);
    drawRect(bx, ly, 1.0f, by - ly + 1.0f, LCE_LINE_COL);

    drawRect(floorf((x0 + x1) * 0.5f), ly - 4.0f, 1.0f, 5.0f, LCE_LINE_COL);

    const float tw = fontTextWidth(&s.font, L.text) * CTL_TEXT;
    fontDrawTextShadow(&s.font, floorf((x0 + x1) * 0.5f - tw * 0.5f),
                       ly - 12.0f * CTL_TEXT, L.text, 0xFFFFFFFFu, CTL_TEXT);
}

void drawLeaders(MenuState& s, int scheme, int artKey,
                 float artX, float artY, float artW, float artH, float k) {
    const ArtAnchors a = anchorsForArt(artKey);
    if (!a.anCount) return;

    Lead all[CA_COUNT + 8];
    const int cap = CA_COUNT + 8;
#if CONTROLS_ANCHOR_EDITOR
    int n = s_editing ? collectEditing(a, all, cap)
                      : collectLeads(scheme, a, all, cap);
#else
    int n = collectLeads(scheme, a, all, cap);
#endif

    Lead col[2][CA_COUNT + 8];
    int cn[2] = { 0, 0 };
    for (int i = 0; i < n; i++) {

        if (all[i].bx >= 0.0f) { drawCombLead(s, all[i], artX, artY, k); continue; }
        int c = (all[i].ax * k < artW * 0.5f) ? 0 : 1;
        col[c][cn[c]++] = all[i];
    }

    const float boxY0 = CTL_ART_Y * UI_SCALE;
    const float boxH  = CTL_ART_H * UI_SCALE;
    const float lineX[2] = { artX - 3.0f, artX + artW + 3.0f };

    for (int c = 0; c < 2; c++) {

        for (int i = 1; i < cn[c]; i++)
            for (int j = i; j > 0 && col[c][j].ay < col[c][j - 1].ay; j--) {
                Lead t = col[c][j]; col[c][j] = col[c][j - 1]; col[c][j - 1] = t;
            }
        if (!cn[c]) continue;

        const float GAP  = 9.0f;
        const float minY = boxY0 + 4.0f;
        const float maxY = boxY0 + boxH - 4.0f;
        float rowY[CA_COUNT + 8];
        for (int i = 0; i < cn[c]; i++) rowY[i] = artY + col[c][i].ay * k;
        for (int i = 1; i < cn[c]; i++)
            if (rowY[i] < rowY[i - 1] + GAP) rowY[i] = rowY[i - 1] + GAP;
        const float over = rowY[cn[c] - 1] - maxY;
        if (over > 0.0f) for (int i = 0; i < cn[c]; i++) rowY[i] -= over;
        for (int i = cn[c] - 2; i >= 0; i--)
            if (rowY[i] > rowY[i + 1] - GAP) rowY[i] = rowY[i + 1] - GAP;
        if (rowY[0] < minY) {
            rowY[0] = minY;
            for (int i = 1; i < cn[c]; i++)
                if (rowY[i] < rowY[i - 1] + GAP) rowY[i] = rowY[i - 1] + GAP;
        }

        for (int i = 0; i < cn[c]; i++) {
            const float ly = floorf(rowY[i]);
            const float ax = floorf(artX + col[c][i].ax * k);
            const float ay = floorf(artY + col[c][i].ay * k);

            const float half = floorf(col[c][i].box * k * 0.5f);
            float endX = ax, endY = ay;
            bool level = half > 0.0f && ly >= ay - half && ly <= ay + half;
            if (level)          endX = (lineX[c] < ax) ? ax - half : ax + half;
            else if (half > 0)  endY = (ly < ay) ? ay - half : ay + half;

            const float x0 = lineX[c] < endX ? lineX[c] : endX;
            const float x1 = lineX[c] < endX ? endX : lineX[c];
            drawRect(x0, ly, x1 - x0 + 1.0f, 1.0f, LCE_LINE_COL);
            if (!level) {
                const float y0 = ly < endY ? ly : endY;
                drawRect(ax, y0, 1.0f, (ly < endY ? endY - ly : ly - endY) + 1.0f,
                         LCE_LINE_COL);
            }
            if (half > 0.0f) {
                const float bx = ax - half, by = ay - half, bs = half * 2.0f + 1.0f;
                drawRect(bx, by, bs, 1.0f, LCE_LINE_COL);
                drawRect(bx, by + bs - 1.0f, bs, 1.0f, LCE_LINE_COL);
                drawRect(bx, by, 1.0f, bs, LCE_LINE_COL);
                drawRect(bx + bs - 1.0f, by, 1.0f, bs, LCE_LINE_COL);
            }

            const float tw = fontTextWidth(&s.font, col[c][i].text) * CTL_TEXT;
            const float tx = (c == 0) ? lineX[0] - 3.0f - tw : lineX[1] + 3.0f;
            fontDrawTextShadow(&s.font, tx, ly - 4.0f * CTL_TEXT, col[c][i].text,
                               0xFFFFFFFFu, CTL_TEXT);
        }
    }
}

enum { SEL_LAYOUT = 0, SEL_INVERT, SEL_SOUTHPAW, SEL_FINEAIM, SEL_COUNT };

#if defined(PLATFORM_TV)
const int CHECKS = 2;
#else
const int CHECKS = 3;
#endif
const int SEL_LAST = SEL_INVERT + CHECKS - 1;
int s_sel = SEL_LAYOUT;

int s_nav = 0;

}

void controlsPageOpen() {
    s_open = true;
#if defined(PLATFORM_ANDROID)

    g_touchEdit = inputTouchActive();
    if (g_touchEdit) return;
#endif
    s_nav = g_controlScheme;
    s_sel = SEL_LAYOUT;
    artEnsure(s_nav);
}

void controlSchemeNotePad(unsigned int buttons, unsigned char rx, unsigned char ry) {
    if (s_haveController) return;

    if (buttons & (BTN_L1 | BTN_R1 | BTN_L3 | BTN_R3)) {
        s_haveController = true;
        return;
    }

    if ((rx || ry) && rx > 88 && rx < 168 && ry > 88 && ry < 168) s_haveController = true;
}

int controlSchemeListed(const int** list) {
#if defined(PLATFORM_PC) || defined(PLATFORM_TV)
#if defined(PLATFORM_ANDROID)
    static const int kList[] = { SCHEME_DS3, SCHEME_PAD2, SCHEME_PAD3, SCHEME_VITA };
#else
#if defined(SCHEME_STICK)
    static const int kList[] = { SCHEME_DS3, SCHEME_STICK, SCHEME_STICK_L, SCHEME_PAD2, SCHEME_PAD3 };
#else
    static const int kList[] = { SCHEME_DS3, SCHEME_PAD2, SCHEME_PAD3 };
#endif
#endif
#elif defined(PLATFORM_3DS)
    static const int kList[] = { SCHEME_VITA, 0, 1, 2, SCHEME_JUMP_UP };
#else
    static const int kList[] = { 0, 1, 2, SCHEME_DS3, SCHEME_VITA };
#endif
    *list = kList;
    return (int)(sizeof(kList) / sizeof(kList[0]));
}

bool controlSchemeHasCraftButton() {
    return controlSchemeActive() > 0 && controlSchemeButtonFor(ACT_CRAFT) != 0;
}

int controlSchemeActive() {
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) return SCHEME_DS3;
    if (g_controlScheme == SCHEME_VITA) return SCHEME_VITA;
#endif
#if defined(PLATFORM_PC) || defined(PLATFORM_TV)

#if defined(SCHEME_STICK)
    if (g_wiiPad >= 2) return SCHEME_DS3;
#endif
    return controlSchemeIsPad(g_controlScheme) ? g_controlScheme : SCHEME_DS3;
#else
    return controlSchemeAvailable(g_controlScheme) ? g_controlScheme : 0;
#endif
}

#if CONTROLS_ANCHOR_EDITOR
bool controlsPageEditing() { return s_editing; }
#else
bool controlsPageEditing() { return false; }
#endif

bool fineAimApplies(int scheme) {
    return scheme < CONTROL_SCHEMES && kPhys[scheme][CA_LOOK_L] != 0 && !g_southpaw;
}

bool southpawApplies(int scheme) {
#if defined(PLATFORM_3DS)
    return scheme == 0 || scheme == SCHEME_JUMP_UP;
#elif defined(PLATFORM_WII)
    (void)scheme;
    return g_wiiPad < 2;
#else
    (void)scheme;
    return true;
#endif
}

bool controlSchemeSwapped(int scheme) {
#if defined(PLATFORM_3DS)
    if (scheme == SCHEME_LEFTY) return true;
#endif
    return g_southpaw && southpawApplies(scheme);
}

bool controlSchemeIsPadLayout() {
    return controlSchemeIsPad(controlSchemeActive());
}

unsigned int controlSchemeMenuAlias(unsigned int buttons) {
    if (!controlSchemeIsPadLayout()) return buttons;
    if (buttons & BTN_L1) buttons |= BTN_LTRIGGER;
    if (buttons & BTN_R1) buttons |= BTN_RTRIGGER;
    return buttons;
}

bool controlSchemeSelectable(int scheme) {
#if defined(SCHEME_STICK)
    if (scheme >= SCHEME_STICK) return true;
#endif
#if defined(PLATFORM_PC) || defined(PLATFORM_TV)
    return controlSchemeIsPad(scheme)
#if defined(PLATFORM_ANDROID)
        || scheme == SCHEME_VITA
#endif
        ;
#else
    if (scheme == SCHEME_PAD2 || scheme == SCHEME_PAD3) return false;
#if defined(PLATFORM_3DS)
    return controlSchemeIsStylus(scheme) || scheme == 0 || scheme == SCHEME_JUMP_UP;
#endif
    return scheme < SCHEME_DS3 || g_pspIsGo || g_onEmulator || (scheme == SCHEME_VITA && s_haveController);
#endif
}

bool controlSchemeAvailable(int scheme) {
    if (!controlSchemeSelectable(scheme)) return false;
    return scheme != SCHEME_DS3 || s_haveController;
}

int g_japaneseLayout = 0;

unsigned int menuFaceSwap(unsigned int buttons) {
    if (!g_japaneseLayout) return buttons;
    const unsigned int x = buttons & BTN_CROSS, o = buttons & BTN_CIRCLE;
    buttons &= ~(BTN_CROSS | BTN_CIRCLE);
    if (x) buttons |= BTN_CIRCLE;
    if (o) buttons |= BTN_CROSS;
    return buttons;
}

static bool checkShown(int sel) {
#if defined(PLATFORM_3DS)
    return sel == SEL_INVERT || (sel == SEL_SOUTHPAW ? southpawApplies(s_nav) : fineAimApplies(s_nav));
#else
    (void)sel;
    return true;
#endif
}

void controlsPageRender(MenuState& s) {
#if defined(PLATFORM_ANDROID)
    if (g_touchEdit) { touchEditorRender(s); return; }
#endif
    if (!s.haveFont || !s.haveGui) return;
    g_renderer.StateSetDepthTestEnable(false);

    lcePanel(CTL_PANEL_X * UI_SCALE, CTL_PANEL_Y * UI_SCALE,
             CTL_PANEL_W * UI_SCALE, CTL_PANEL_H * UI_SCALE);

    const float panelCx = CTL_PANEL_X + CTL_PANEL_W * 0.5f;

    char caption[48];
    const int* listed;
    const int shown = controlSchemeListed(&listed);
    int curPos = 0;
    for (int i = 0; i < shown; i++) if (listed[i] == g_controlScheme) curPos = i;
#if defined(SCHEME_STICK)
    for (int i = 0; i < shown; i++) if (listed[i] == s_nav) curPos = i;
#endif
#if defined(PLATFORM_3DS)
    static const char* const kOld[] = { "Stylus", "Buttons", "Left-Handed", "Stylus, Buttons on the Left", "Buttons, Up Jumps" };
    static const char* const kNew[] = { "C-Stick", "Buttons", "Left-Handed", "C-Stick, Buttons on the Left", "Buttons, Up Jumps" };
    const char* const* const kWho = g_new3ds ? kNew : kOld;
    for (int i = 0; i < shown; i++) if (listed[i] == s_nav) curPos = i;
    snprintf(caption, sizeof(caption), "Layout %d : %s", curPos + 1, kWho[curPos]);
#else
    snprintf(caption, sizeof(caption), "Current Controls : Layout %d", curPos + 1);
#if defined(SCHEME_STICK)
    if (s_nav >= SCHEME_STICK)
        snprintf(caption, sizeof(caption), s_nav == SCHEME_STICK_L ? "Layout 3 : Stick Looks, Z Breaks" : "Layout 2 : Stick Looks, B Breaks");
    else if (s_nav != SCHEME_DS3)
        snprintf(caption, sizeof(caption), "Layout %d : Classic or GameCube Controller", curPos + 1);
#endif
#endif
#if MAX_LOCAL_PLAYERS > 1
    if (g_level.localCount() > 1) snprintf(caption, sizeof(caption), "Player %d : Layout %d", currentPlayerSlot() + 1, curPos + 1);
#endif
    lceTextFlatCentered(panelCx * UI_SCALE, CTL_CAPTION_Y * UI_SCALE, caption,
                        LCE_PANEL_TEXT, CTL_TEXT);

    const bool onLayout = (s_sel == SEL_LAYOUT);
    float span = CTL_BTN_W * shown + (CTL_BTN_PITCH - CTL_BTN_W) * (shown - 1);
    float bx0  = panelCx - span * 0.5f;
    for (int i = 0; i < shown; i++) {
        char num[4]; snprintf(num, sizeof(num), "%d", i + 1);

        const int scheme = listed[i];
        bool live = onLayout && (s_nav == scheme);

        bool usable = controlSchemeSelectable(scheme);
        float bx = bx0 + i * CTL_BTN_PITCH;
#if defined(MENU_POINTER)

        inputPcWidget(bx * UI_SCALE, CTL_BTN_Y * UI_SCALE, CTL_BTN_W * UI_SCALE, CTL_BTN_H * UI_SCALE,
                      live, PC_WIDGET_BUTTON);
#endif

        const unsigned int tint = usable ? LCE_WHITE : 0xFF787878u;

        if (g_controlScheme == scheme) {
            const float x = bx * UI_SCALE, y = CTL_BTN_Y * UI_SCALE;
            const float w = CTL_BTN_W * UI_SCALE, h = CTL_BTN_H * UI_SCALE;
            drawRect(x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, 0xFF800F0Fu);
            drawRect(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, 0xFF0FEBEBu);
        }
        live = menuFocusShown(live);
        if (live) lceBlitTiledX(LA_BTN_OVER, bx * UI_SCALE, CTL_BTN_Y * UI_SCALE,
                                CTL_BTN_W * UI_SCALE, 4.0f, tint);
        else      lceBlitTiledX(LA_BTN_NORM, bx * UI_SCALE, CTL_BTN_Y * UI_SCALE,
                                CTL_BTN_W * UI_SCALE, 4.0f, tint);
        lceTextFlatCentered((bx + CTL_BTN_W * 0.5f) * UI_SCALE, CTL_BTN_Y * UI_SCALE + 6.0f, num,
                            !usable ? LCE_DISABLED : (live && onLayout) ? LCE_ACCENT : LCE_TEXT_COL,
                            CTL_TEXT);
    }

    {

        const char* labels[3] = { "Invert Look", "Southpaw", "Fine Aim" };
        const bool  values[3] = { g_invertY != 0, g_southpaw != 0, g_fineAim != 0 };
        const int   sels[3]   = { SEL_INVERT, SEL_SOUTHPAW, SEL_FINEAIM };
        const bool  usable[3] = { true, southpawApplies(s_nav), fineAimApplies(s_nav) };
        const float gap = 6.0f;
        float w[3], total = 0.0f;
        for (int i = 0; i < CHECKS; i++) {
            if (!checkShown(sels[i])) continue;
            w[i] = CTL_SW_W + CTL_CHECK_GAP + fontTextWidth(&s.font, labels[i]) * CTL_TEXT / UI_SCALE;
            total += w[i] + (i ? gap : 0.0f);
        }
        float gx = panelCx - total * 0.5f;
        for (int i = 0; i < CHECKS; i++) {
            if (!checkShown(sels[i])) continue;
            const bool on   = s_sel == sels[i];
            lceTickbox(gx * UI_SCALE, CTL_CHECK_Y * UI_SCALE, values[i], on);
#if defined(MENU_POINTER)

            inputPcWidget(gx * UI_SCALE, CTL_CHECK_Y * UI_SCALE, w[i] * UI_SCALE, CTL_SW_H * UI_SCALE,
                          on, PC_WIDGET_BUTTON);
#endif

            lceTextFlat((gx + CTL_SW_W + CTL_CHECK_GAP) * UI_SCALE,
                        (CTL_CHECK_Y + CTL_SW_H * 0.5f) * UI_SCALE - 4.0f * CTL_TEXT,
                        labels[i],
                        !usable[i] ? LCE_DISABLED : menuFocusShown(on) ? LCE_ACCENT : LCE_PANEL_TEXT,
                        CTL_TEXT);
            gx += w[i] + gap;
        }
    }

#if defined(SCHEME_STICK)
    if (g_wiiPad >= 2 && s_nav >= SCHEME_STICK)
        lceTextFlatCentered(panelCx * UI_SCALE, 258.0f, "Hold C:  1 Drop   2 Camera Mode   HOME Game Info", LCE_TEXT_COL, CTL_TEXT);
#endif

    artEnsure(s_nav);
    if (s_artHave) {
        const int boxW = (int)(CTL_ART_W * UI_SCALE), boxH = (int)(CTL_ART_H * UI_SCALE);
        int k = 1;
        while (s_art.realW * (k + 1) <= boxW && s_art.realH * (k + 1) <= boxH) k++;

#if defined(PLATFORM_3DS)
        k = 2;
#else
        if (s_artKey == ART_KEY_VITA) k = 2;
#endif
        const float dw = (float)(s_art.realW * k), dh = (float)(s_art.realH * k);
        const float artMid = (s_artKey == ART_KEY_VITA)
                           ? (CTL_PANEL_Y + CTL_PANEL_H + VH) * 0.5f : CTL_ART_Y + CTL_ART_H * 0.5f;
        const float artTop = floorf(artMid * UI_SCALE - dh * 0.5f);

        textureBind(&s_art);
        spriteDraw(&s_art,
                   floorf((CTL_ART_X + CTL_ART_W * 0.5f) * UI_SCALE - dw * 0.5f),
                   artTop,
                   dw, dh, 0.0f, 0.0f, (float)s_art.realW, (float)s_art.realH, WHITE);
#if CONTROLS_ANCHOR_EDITOR
        drawEditor(s,
                   floorf((CTL_ART_X + CTL_ART_W * 0.5f) * UI_SCALE - dw * 0.5f),
                   artTop,
                   (float)k);
#endif
        drawLeaders(s, s_nav, s_artKey,
                    floorf((CTL_ART_X + CTL_ART_W * 0.5f) * UI_SCALE - dw * 0.5f),
                    artTop,
                    dw, dh, (float)k);
    }
}

void controlsPageInput(MenuState& s, unsigned int pressed) {
    (void)s;
#if defined(PLATFORM_ANDROID)
    if (g_touchEdit) {
        if (touchEditorInput(pressed)) { g_touchEdit = s_open = false; optionsSave(); }
        return;
    }
#endif

#if CONTROLS_ANCHOR_EDITOR

    const ArtAnchors ed = anchorsForArt(s_artKey);
    if ((pressed & BTN_START) || (s_editing && (pressed & BTN_CIRCLE))) {
        if (s_editing) { anchorsSave(s_artKey); s_editing = false; }
        else if (editCount(ed)) { s_editing = true; s_editIdx = 0; }
        return;
    }
    if (s_editing) {
        const int n = editCount(ed);
        if (!n) { s_editing = false; return; }
        if (pressed & BTN_LTRIGGER) s_editIdx = (s_editIdx + n - 1) % n;
        if (pressed & BTN_RTRIGGER) s_editIdx = (s_editIdx + 1) % n;
        if (s_editIdx >= n) s_editIdx = 0;

        if (pressed & BTN_CROSS) s_editStep = (s_editStep < 0.75f) ? 1.0f : 0.5f;
        EditTarget t = editTarget(ed, s_editIdx);
        if (t.x) {
            if (pressed & BTN_LEFT)  *t.x -= s_editStep;
            if (pressed & BTN_RIGHT) *t.x += s_editStep;
            if (pressed & BTN_UP)    *t.y -= s_editStep;
            if (pressed & BTN_DOWN)  *t.y += s_editStep;
        }
        return;
    }

#endif

    if (pressed & BTN_CIRCLE) {
        s_open = false;
        artFree();
        return;
    }

    if (pressed & (BTN_UP | BTN_DOWN))
        s_sel = (s_sel == SEL_LAYOUT) ? SEL_INVERT : SEL_LAYOUT;

    int dir = (pressed & BTN_RIGHT) ? 1 : (pressed & BTN_LEFT) ? -1 : 0;

    if (s_sel != SEL_LAYOUT) {

        if (dir) {
            int i = s_sel + dir;
            if (i < SEL_INVERT) i = SEL_LAST;
            if (i > SEL_LAST)   i = SEL_INVERT;
            while (!checkShown(i)) i = i + dir > SEL_LAST ? SEL_INVERT : i + dir;
            s_sel = i;
            return;
        }
        if (pressed & BTN_CROSS) {
            if (s_sel == SEL_INVERT)        optionsSetInvertLook(!g_invertY);
            else if (s_sel == SEL_SOUTHPAW) optionsSetSouthpaw(!g_southpaw);
            else if (fineAimApplies(s_nav))      optionsSetFineAim(!g_fineAim);
        }
        return;
    }

    if (dir) {
        const int* listed;
        const int shown = controlSchemeListed(&listed);
        int pos = 0;
        for (int i = 0; i < shown; i++) if (listed[i] == s_nav) pos = i;
        const int n = pos + dir;
        if (n >= 0 && n < shown) s_nav = listed[n];
        return;
    }
    if ((pressed & BTN_CROSS) && controlSchemeSelectable(s_nav))
        optionsSetControlScheme(s_nav);
}

unsigned int controlSchemeButtonFor(unsigned int logical) {
    int scheme = controlSchemeActive();
#if defined(PLATFORM_3DS)
    if (scheme <= 0 && logical == BTN_CIRCLE) return LOOK_RIGHT;
    if (scheme <= 0 && logical == BTN_CROSS) return LOOK_DOWN;
#endif
    if (scheme <= 0) return logical;
    for (int a = 0; a < CA_COUNT; a++)
        if (kLogical[a] == logical) return kPhys[scheme][a];
    return logical;
}

void controlSchemeCombos(unsigned int& pressed, unsigned int& held) {
    static bool was = false;
    int scheme = controlSchemeActive();

    unsigned int both = 0;
    for (int a = 0; a < CA_COUNT; a++)
        if (kPhys[scheme][a] == BTN_LTRIGGER || kPhys[scheme][a] == BTN_RTRIGGER)
            both |= kLogical[a];
    const bool on = kComboInv[scheme] && both && ((held & both) == both);
    if (on) {
        if (!was) pressed |= ACT_INVENTORY;
        pressed &= ~both;
        held    &= ~both;
    }
    was = on;
}

unsigned int controlSchemeRemap(unsigned int buttons) {
#if defined(PLATFORM_3DS)
    if (zHotbar(controlSchemeActive())) {
        if (buttons & BTN_L1) buttons |= BTN_LEFT;
        if (buttons & BTN_R1) buttons |= BTN_RIGHT;
    }
#endif

    int scheme = controlSchemeActive();
#if !defined(PLATFORM_3DS)
    if (scheme <= 0) return buttons;
#endif

    unsigned int owned = 0;
    for (int a = 0; a < CA_COUNT; a++) owned |= kLogical[a] | kPhys[scheme][a];
    unsigned int out = buttons & ~owned;
    for (int a = 0; a < CA_COUNT; a++)
        if (buttons & kPhys[scheme][a]) out |= kLogical[a];
    return out;
}

unsigned int controlSchemeStickFilter(unsigned int buttons, unsigned char rx, unsigned char ry) {
#if defined(PLATFORM_3DS)
    return buttons;
#endif
    static unsigned int s_eaten = 0;

    s_eaten &= buttons;
    if (controlSchemeActive() != SCHEME_VITA || !(rx || ry)) return buttons & ~s_eaten;
    const int DZ = 32;
    unsigned int eat = 0;
    if ((int)ry < 128 - DZ) eat |= BTN_TRIANGLE;
    if ((int)ry > 128 + DZ) eat |= BTN_CROSS;
    if ((int)rx < 128 - DZ) eat |= BTN_SQUARE;
    if ((int)rx > 128 + DZ) eat |= BTN_CIRCLE;
    s_eaten |= eat & buttons;
    return buttons & ~s_eaten;
}
