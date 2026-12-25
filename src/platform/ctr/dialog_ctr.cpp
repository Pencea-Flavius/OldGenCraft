
#include "platform/dialog.h"
#include <3ds.h>
#include <cstdio>
#include <cstring>

char g_playerName[PLAYER_NAME_MAX + 1] = "Steve";
void playerNameSet(const char* name) { if (name && name[0]) snprintf(g_playerName, sizeof g_playerName, "%s", name); }

namespace {
unsigned short s_text[KEYBOARD_MAX + 1];
char s_title[384];
int s_max = 0, s_status = KEYBOARD_CLOSED, s_wait = 0;
bool s_inPlace = false;

void toUtf8(const unsigned short* in, char* out, int cap) {
    const ssize_t n = utf16_to_utf8((uint8_t*)out, in, cap - 1);
    out[n < 0 ? 0 : n < cap ? n : cap - 1] = 0;
}
}

bool g_keyboardMore = false;
bool g_ctrApplet = false;

bool keyboardOpen(const unsigned short* title, const unsigned short* text, int maxLen, bool inPlace, int) {
    toUtf8(title, s_title, sizeof s_title);
    s_max = maxLen < 1 ? 1 : maxLen > KEYBOARD_MAX ? KEYBOARD_MAX : maxLen;
    int n = 0;
    for (; n < s_max && text[n]; n++) s_text[n] = text[n];
    s_text[n] = 0;
    s_status = KEYBOARD_VISIBLE;
    s_inPlace = inPlace;
    s_wait = 2;
    return true;
}
int  keyboardStatus() { return s_status; }
const unsigned short* keyboardResult() { return s_text; }
const unsigned short* keyboardLive() { return 0; }
int  keyboardTop() { return 272; }
int  keyboardCaret() { return -1; }
bool keyboardCaretShown() { return false; }

void keyboardStep(int) {
    if (s_status != KEYBOARD_VISIBLE || s_wait-- > 0) return;
    static char was[KEYBOARD_MAX * 3 + 1], now[KEYBOARD_MAX * 3 + 1];
    toUtf8(s_text, was, sizeof was);
    static SwkbdState kb;
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, s_max);
    if (s_inPlace) swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, g_keyboardMore ? "Next Line" : "Done", true);
    swkbdSetInitialText(&kb, was);
    swkbdSetHintText(&kb, s_title);
    swkbdSetFeatures(&kb, SWKBD_DEFAULT_QWERTY | (s_inPlace ? 0 : SWKBD_DARKEN_TOP_SCREEN) | (s_max > 64 ? SWKBD_MULTILINE : 0));
    g_ctrApplet = true;
    const SwkbdButton by = swkbdInputText(&kb, now, sizeof now);
    g_ctrApplet = false;
    if (by != SWKBD_BUTTON_CONFIRM) g_keyboardMore = false;
    else {
        unsigned short got[KEYBOARD_MAX + 1];
        ssize_t n = utf8_to_utf16(got, (const uint8_t*)now, KEYBOARD_MAX);
        if (n < 0) n = 0;
        if (n > s_max) n = s_max;
        got[n] = 0;
        while (n > 0 && keyboardFits && !keyboardFits(got)) got[--n] = 0;
        memcpy(s_text, got, sizeof s_text);
    }
    s_status = KEYBOARD_CLOSED;
}

void systemNickname(char* out, int cap) {
    u16 name[0x1C / 2 + 1] = {};
    out[0] = 0;
    if (R_FAILED(cfguInit())) return;
    if (R_SUCCEEDED(CFGU_GetConfigInfoBlk2(0x1C, 0x000A0000, name))) toUtf8(name, out, cap);
    cfguExit();
}
