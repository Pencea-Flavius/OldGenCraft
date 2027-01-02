
#ifndef MCPSP_CLIENT_GUI_SCREENS_CONTROL_SCHEME_H
#define MCPSP_CLIENT_GUI_SCREENS_CONTROL_SCHEME_H

#include "platform/input.h"
#include "client/gui/screens/menu.h"

#if defined(PLATFORM_3DS)
#define CONTROL_SCHEMES 8
#define SCHEME_JUMP_UP  7
#else
#define CONTROL_SCHEMES 7
#endif
#define SCHEME_DS3      3

#define SCHEME_VITA     4

#define SCHEME_PAD2     5
#define SCHEME_PAD3     6
#if defined(PLATFORM_3DS)
#define SCHEME_LEFTY    1

static inline bool controlSchemeIsStylus(int s) { return s == SCHEME_VITA || s == 1 || s == 2; }
#else
static inline bool controlSchemeIsStylus(int s) { return s == SCHEME_VITA; }
#endif
#if defined(PLATFORM_WII) && !defined(PLATFORM_GC)

#define SCHEME_STICK    7
#define SCHEME_STICK_L  8
#endif
static inline bool controlSchemeIsPad(int s) { return s == SCHEME_DS3 || s == SCHEME_PAD2 || s == SCHEME_PAD3; }

int controlSchemeListed(const int** list);

extern int g_controlScheme;

int controlSchemeActive();

#define ACT_DROP        0x04000000u
#define ACT_INVENTORY   0x08000000u
#define ACT_CRAFT       0x10000000u
#define ACT_THIRDPERSON 0x20000000u

void controlSchemeNotePad(unsigned int buttons, unsigned char rx, unsigned char ry);
bool controlSchemeAvailable(int scheme);
bool controlSchemeSelectable(int scheme);

bool controlSchemeIsPadLayout();
bool controlSchemeSwapped(int scheme);
bool southpawApplies(int scheme);

unsigned int controlSchemeMenuAlias(unsigned int buttons);

extern int g_japaneseLayout;
unsigned int menuFaceSwap(unsigned int buttons);

bool controlSchemeHasCraftButton();

unsigned int controlSchemeRemap(unsigned int buttons);

unsigned int controlSchemeStickFilter(unsigned int buttons, unsigned char rx, unsigned char ry);

unsigned int controlSchemeButtonFor(unsigned int logical);

void controlSchemeCombos(unsigned int& pressed, unsigned int& held);

bool controlsPageIsOpen();

bool controlsPageEditing();
void controlsPageOpen();
void controlsPageRender(MenuState& s);
void controlsPageInput(MenuState& s, unsigned int pressed);

#endif
