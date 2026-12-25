
#pragma once

enum {
    KEYBOARD_CLOSED  = 0,
    KEYBOARD_VISIBLE = 1,
    KEYBOARD_QUIT    = 2,
    KEYBOARD_BUSY    = 3,
};

enum { KEYBOARD_MAX = 255 };

int  keyboardTop();
bool keyboardOpen(const unsigned short* title, const unsigned short* text, int maxLen, bool inPlace = false, int caret = -1);
const unsigned short* keyboardLive();
int  keyboardCaret();
bool keyboardCaretShown();

extern bool (*keyboardFits)(const unsigned short* text);
#if defined(PLATFORM_PC)

enum { KEYBOARD_FIELD, KEYBOARD_LINES, KEYBOARD_PAGE };
extern int g_pcKeyboardKind;
enum { KEYBOARD_END_ENTER, KEYBOARD_END_ESC, KEYBOARD_END_UP, KEYBOARD_END_DOWN,
       KEYBOARD_END_PAGEUP, KEYBOARD_END_PAGEDOWN, KEYBOARD_END_CLICK,
       KEYBOARD_END_LINE0 };
int keyboardEndedBy();
#endif
#if defined(PLATFORM_3DS)
extern bool g_keyboardMore;
#endif
int  keyboardStatus();
void keyboardStep(int status);
const unsigned short* keyboardResult();

void systemNickname(char* out, int cap);

enum { PLAYER_NAME_MAX = 16 };
extern char g_playerName[PLAYER_NAME_MAX + 1];
void playerNameSet(const char* name);
