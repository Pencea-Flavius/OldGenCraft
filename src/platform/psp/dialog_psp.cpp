
#include "platform/dialog.h"
#include <psputility.h>
#include <cstring>

static unsigned short oskDesc[128];
static unsigned short oskInText[KEYBOARD_MAX + 1];
static unsigned short oskOutText[KEYBOARD_MAX + 1];
static SceUtilityOskData oskData;
static SceUtilityOskParams oskParams;

bool keyboardOpen(const unsigned short* title, const unsigned short* text, int maxLen, bool, int) {
    memset(&oskData, 0, sizeof(oskData));
    memset(&oskParams, 0, sizeof(oskParams));
    memset(oskDesc, 0, sizeof(oskDesc));
    memset(oskInText, 0, sizeof(oskInText));
    memset(oskOutText, 0, sizeof(oskOutText));
    for (int i = 0; i < 127 && title[i]; i++) oskDesc[i] = title[i];
    for (int i = 0; i < KEYBOARD_MAX && text[i]; i++) oskInText[i] = text[i];

    oskData.language = PSP_UTILITY_OSK_LANGUAGE_DEFAULT;
    oskData.lines = maxLen > 64 ? 8 : 1;
    oskData.unk_24 = 1;

    oskData.inputtype = PSP_UTILITY_OSK_INPUTTYPE_ALL;
    oskData.desc = oskDesc;
    oskData.intext = oskInText;
    if (maxLen > KEYBOARD_MAX) maxLen = KEYBOARD_MAX;

    oskData.outtextlength = (int)(sizeof(oskOutText) / sizeof(oskOutText[0]));
    oskData.outtextlimit  = maxLen;
    oskData.outtext = oskOutText;

    oskParams.base.size = sizeof(oskParams);
    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &oskParams.base.language);
    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_UNKNOWN, &oskParams.base.buttonSwap);
    oskParams.base.graphicsThread = 17;
    oskParams.base.accessThread = 19;
    oskParams.base.fontThread = 18;
    oskParams.base.soundThread = 16;
    oskParams.datacount = 1;
    oskParams.data = &oskData;
    return sceUtilityOskInitStart(&oskParams) >= 0;
}

int keyboardStatus() {
    switch (sceUtilityOskGetStatus()) {
        case PSP_UTILITY_DIALOG_NONE:    return KEYBOARD_CLOSED;
        case PSP_UTILITY_DIALOG_VISIBLE: return KEYBOARD_VISIBLE;
        case PSP_UTILITY_DIALOG_QUIT:    return KEYBOARD_QUIT;
        default:                         return KEYBOARD_BUSY;
    }
}

void keyboardStep(int status) {
    switch (status) {
        case KEYBOARD_VISIBLE: sceUtilityOskUpdate(1); break;
        case KEYBOARD_QUIT:    sceUtilityOskShutdownStart(); break;
        default: break;
    }
}

const unsigned short* keyboardResult() { return oskOutText; }
const unsigned short* keyboardLive() { return 0; }
int  keyboardCaret() { return 0; }
bool keyboardCaretShown() { return false; }
int  keyboardTop() { return 272; }

void systemNickname(char* out, int cap) {
    out[0] = '\0';
    sceUtilityGetSystemParamString(PSP_SYSTEMPARAM_ID_STRING_NICKNAME, out, cap);
}
