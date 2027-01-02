#pragma once
#include "platform/platform.h"
#include "client/gui/screens/menu.h"
#include "world/item/item_instance.h"

void hotbarDraw(MenuState& s);

enum { HUD_SIZE_1 = 0, HUD_SIZE_2 = 1, HUD_SIZE_3 = 2 };
extern int g_hudStyle;

#if defined(PLATFORM_3DS)
static inline bool hudPocket() { return true; }
#elif defined(PLATFORM_PSP)
static inline bool hudPocket() { return g_hudStyle == HUD_SIZE_3; }
#elif defined(PLATFORM_ANDROID)
extern int g_pocketHud;
static inline bool hudPocket() { return g_pocketHud != 0; }
#else
static inline bool hudPocket() { return false; }
#endif
#if defined(PLATFORM_ANDROID)

float glesUiScale();
static inline float hudLceScale() {
    if (g_hudStyle == HUD_SIZE_3) return 2.0f;
    const float k = glesUiScale();
    return g_hudStyle == HUD_SIZE_2 && k >= 1.0f ? (float)(int)(1.5f * k + 0.5f) / k : 1.0f;
}
#else
#if defined(PLATFORM_TV)
#include "world/level/level.h"
#endif
static inline float hudLceScale() {
#if defined(PLATFORM_TV)
    if (g_level.localCount() > 1) return 1.0f;
#endif
    return g_hudStyle == HUD_SIZE_3 ? 2.0f : g_hudStyle == HUD_SIZE_2 ? 1.5f : 1.0f;
}
#endif

#define HUD_POCKET_XP_SHIFT 14.0f

#define HUD_POCKET_BOSS_SHIFT 22.0f
#if defined(PLATFORM_ANDROID)
struct MenuState;
void touchEditorRender(MenuState& s);
bool touchEditorInput(unsigned int pressed);
#endif
extern float g_hudBossShift;
void guiFill(float x, float y, float w, float h, unsigned int color);
void guiFillGradient(float x, float y, float w, float h, unsigned int topColor, unsigned int botColor);

#define GUI_SCROLL_MIN_OVERFLOW 3.0f

void guiScrollbar(float x, float y, float w, float h, float contentH, float scroll,
                  unsigned int alpha = 255);

void drawBlockIcon(short id, short data, float x, float y, float sizePx, unsigned int colorTint = 0xFFFFFFFFu,
                   float sizeH = -1.0f, int color = -1);
void drawStackCount(Font& font, int count, float slotX, float slotY, float size);

void drawDurabilityBar(short id, short data, float x, float y, float sizePx);

void drawGuiItem(Font& font, const ItemInstance& item, float x, float y, float sizePx,
                 unsigned int tint = 0xFFFFFFFFu, bool showCount = true);
int getGuiBlockIcon(short id, unsigned char data);
const char* getBlockName(short id, short data);
const char* getHoverName(const ItemInstance& item);
const char* getBlockDescription(short id, unsigned char data);

int  itemFlatIcon(short id, short data);

struct ItemLayers { int icon[2]; unsigned int abgr[2]; };

bool itemLayers(short id, short data, ItemLayers* out, int color = -1);
void drawFlatIcon(int icon, float x, float y, float sizePx, unsigned int tint, float sizeH = -1.0f);

void hudChatMessage(const char* msg);

struct ButtonHint;
int hudHint(ButtonHint* out, unsigned int logical, const char* label);
void hudSetNowPlaying(const char* recording);
void hudChatClear(void);
