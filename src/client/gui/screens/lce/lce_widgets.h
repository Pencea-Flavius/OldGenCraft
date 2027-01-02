
#ifndef LCE_WIDGETS_H
#define LCE_WIDGETS_H
#include "platform/input.h"
#include "client/gui/screens/lce/lce_theme.h"

struct Font;

float lceSnap(float v);

void lceFill(float x, float y, float w, float h, unsigned int color);

void lceBlit(float x, float y, float sx, float sy, float sw, float sh,
             unsigned int tint = 0xFFFFFFFFu);
#if defined(REMOTE_POINTER)
void lcePointerDraw();
#endif

void lceBlitStretchX(float sx, float sy, float sw, float sh,
                     float x, float y, float w, float cap,
                     unsigned int tint = 0xFFFFFFFFu);

void lceBlitStretchXY(float sx, float sy, float sw, float sh,
                      float x, float y, float w, float h,
                      float capX, float capY);

void lceBlitTiledX(float sx, float sy, float sw, float sh,
                   float x, float y, float w, float cap, unsigned int tint);

void lceLogo(void);

void lceLogoRect(float* x, float* y, float* w, float* h);
const int LCE_LOGO_TV_SPARE = 60;
void lceNinePatch(float sx, float sy, float cell,
                  float x, float y, float w, float h,
                  unsigned int tint = 0xFFFFFFFFu);

void lceText(float x, float y, const char* s, unsigned int color, float scale);
void lceTextCentered(float cx, float y, const char* s, unsigned int color, float scale);

void lceTextFlat(float x, float y, const char* s, unsigned int color, float scale);
void lceTextFlatCentered(float cx, float y, const char* s, unsigned int color, float scale);

void lceSplash(float cx, float cy, const char* text, float timeSec, float box = LCE_SPLASH_BOX);

void lceSplashSpot(float* cx, float* cy, float* box);
void lceTextRight(float rx, float y, const char* s, unsigned int color, float scale);
int  lceTextWidth(const char* s, float scale);

void lceTextClipped(float x, float y, const char* s, unsigned int color,
                    float scale, float maxW, bool shadow = false);

int  lceWrapCount(const char* s, float maxW);
void lceTextWrapped(float x, float y, float maxW, float lineH, const char* s,
                    unsigned int color, bool centred = false,
                    bool shadow = true);

struct LceTextLine {
    const char* p;
    short n;
};
int  lceWrapLines(const char* s, float maxW, LceTextLine* out, int maxLines);

float lceDrawLine(float x, float y, const LceTextLine& line, unsigned int color,
                  bool shadow);

void lceButton(float x, float y, const char* label, bool focused, bool enabled);

void lceRow(float x, float y, const char* label, bool focused, bool enabled,
            bool icon = false);

void lcePanel(float x, float y, float w, float h);
void lcePanelRecess(float x, float y, float w, float h,
                    unsigned int tint = 0xFFFFFFFFu);
void lceTextPanel(float x, float y, float w, float h);

void lceEditBox(float x, float y, float w, float boxH, const char* label,
                const char* value, const char* placeholder, bool focused);

void lceLabelRow(float x, float y, float w, const char* label, const char* value,
                 bool focused);

void lceSlider(float x, float y, float w, float value, bool focused);

void lceSliderButton(float x, float y, float w, const char* label,
                     float value, bool focused, bool enabled);

void lceTickbox(float x, float y, bool on, bool focused, bool enabled = true);

void lceCheckRow(float x, float y, const char* label, bool on, bool focused, bool enabled = true);

struct LceScrollFlash {
    float upAt;
    float downAt;
};
void lceScrollFlashInit(LceScrollFlash& f);

void lceScrollFlashBump(LceScrollFlash& f, bool down, float timeSec);

void lceTabPanel(int page, const char* left, const char* right, float h);

void lceListCursor(unsigned int pressed, int count, int rows, int* sel,
                   int* scroll, LceScrollFlash* flash, float timeSec);

#if defined(MENU_SLIDE)

bool lceTouchList(float x, float y, float w, float step, int rows, int count,
                  int* scroll, int* sel, bool live = true,
                  float boxX = -1e4f, float boxW = 2e4f);
#endif

void lceScrollArrows(float rx, float y, bool up, bool down,
                     const LceScrollFlash* flash = 0, float timeSec = 0.0f);

void lceSpinner(float cx, float cy, float timeSec);

enum LceTipSlot {
    LCE_TIP_A = 0,
    LCE_TIP_B,
    LCE_TIP_SQ,
    LCE_TIP_TRI,
    LCE_TIP_L,
    LCE_TIP_R,
    LCE_TIP_START,
    LCE_TIP_SELECT,
    LCE_TIP_DPAD,
    LCE_TIP_SLOTS
};

void lceTooltips(const char* a, const char* b = 0, const char* sq = 0,
                 const char* tri = 0, const char* l = 0, const char* r = 0,
                 const char* start = 0, const char* select = 0,
                 const char* dpad = 0, unsigned int held = 0);

void lceRenameBox(const char* name, int world, int sel);
void lceMessageBox(const char* title, const char* text, const char* const* buttons,
                   int n, int sel);

#endif
