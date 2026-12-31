#include "world/level/local_players.h"
#include "util/prof.h"
#include "render/render_manager.h"
#include "platform/input.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/hud.h"
#include "client/gamemode/gamemode.h"
#include "world/item/potion_item.h"
#include "client/renderer/glint.h"
#include "world/item/armor_item.h"
#include "client/gui/screens/screen.h"
#include "world/item/bucket_item.h"
#include "world/item/item.h"
#include "world/item/spawn_egg_item.h"
#include "world/item/record_item.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "client/player/player.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "gpu/sprite.h"
#include "gpu/button_icons.h"
#include "client/gui/screens/control_scheme.h"
#include "platform/time.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include "gpu/item_icons.h"
#include "gpu/gui_block_icons.h"
#include "world/inventory/inventory.h"
#include "gpu/gui_atlas.h"
#include "client/renderer/item_anim_icon.h"
#include "client/renderer/entity/player_model.h"
#include "gpu/spawn_egg_colors.h"
#if defined(PLATFORM_ANDROID)
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "platform/path.h"
#endif
#include "client/gui/strings.h"
#include "world/level/tile/tile.h"
#include "world/entity/boss/ender_dragon.h"
#include "world/entity/boss/wither_boss.h"
#include "world/level/dimension.h"

#define CHAT_LINES  10
#define CHAT_S      1.0f
#define CHAT_STEP   9.0f
#define CHAT_SHOW_S 10.0f
static char  s_chat[CHAT_LINES][64];

static float s_lastBoss = -10.0f;
static float s_bossHealth = 0.0f;
static bool bossShown(bool screenUp) { return !screenUp && gameSeconds() - s_lastBoss <= 1.0f; }

float g_hudBossShift = 0.0f;
static float s_bossSlide = 0.0f;
static int s_bossLabel = IDS_BOSS_ENDERDRAGON_HEALTH;
#if defined(PLATFORM_ANDROID)

static void touchWordDraw(MenuState& s, const char* word, unsigned int btn, float bottom) {
    extern int g_touchOpacity;
    static Texture art;
    static bool tried = false, have = false;
    if (!tried) { tried = true; have = textureLoad16(assetPath("data/images/gui/touch.png"), &art, TEX_FMT_8888); }
    if (!have) return;
    const float k = fmaxf(glesUiScale(), 1.0f), t = ceilf(k * 1.5f) / k;
    const float w = fminf(fmaxf((float)fontTextWidth(&s.font, word) + 20.0f, 70.0f), 118.0f), h = 20.0f;
    const float x = floorf(240.0f - w * t / 2), y = floorf(bottom - h * t);
    const unsigned int col = (unsigned int)(g_touchOpacity * 255 / 100) << 24 | 0xFFFFFFu;
    const unsigned char hudAlpha = g_uiAlpha;
    g_uiAlpha = 255;
    textureBind(&art);
    spriteDraw(&art, x, y, (w - 4) * t, h * t, 0, 104, w - 4, h, col);
    spriteDraw(&art, x + (w - 4) * t, y, 4 * t, h * t, 114, 104, 4, h, col);
    fontDrawTextShadow(&s.font, floorf(240.0f - fontTextWidth(&s.font, word) * t / 2), floorf(y + 6 * t), word, 0xCCFFFFFFu, t);
    g_uiAlpha = hudAlpha;
    inputTouchHint(x, y, w * t, h * t, btn);
}
#endif

static void bossTick(bool screenUp) {
    if (dimIsEnd() || WitherBoss::live > 0) {
        for (size_t i = 0; i < g_level.entities.size(); i++) {
            Entity* e = g_level.entities[i];
            const int type = e->getEntityTypeId();
            if (e->removed || (type != EntityTypes::IdEnderDragon && type != EntityTypes::IdWitherBoss) || dimAtX((int)e->x) != g_dimension) continue;
            s_bossLabel = type == EntityTypes::IdWitherBoss ? IDS_BOSS_WITHER_HEALTH : IDS_BOSS_ENDERDRAGON_HEALTH;
            Mob* d = (Mob*)e;
            s_bossHealth = (float)d->health / d->getMaxHealth();
            s_lastBoss = gameSeconds();
            break;
        }
    } else if (s_bossLabel == IDS_BOSS_ENDERDRAGON_HEALTH) {
        s_lastBoss = -10.0f;
    }
    float& s_x = s_bossSlide;
    static float s_t = -1.0f;
    const float now = gameSeconds();
    float dt = s_t < 0.0f ? 0.0f : now - s_t;
    s_t = now;
    if (dt < 0.0f || dt > 0.1f) dt = 0.1f;
    const float target = (hudPocket() && bossShown(screenUp)) ? 1.0f : 0.0f;
    const float step = dt / 0.25f;
#if defined(PLATFORM_3DS)
    if (screenUp) return;
#endif
    if (s_x < target) { s_x += step; if (s_x > target) s_x = target; }
    else              { s_x -= step; if (s_x < target) s_x = target; }
    g_hudBossShift = HUD_POCKET_BOSS_SHIFT * s_x * s_x * (3.0f - 2.0f * s_x);
}

static float s_chatTime[CHAT_LINES];

static const Font* s_chatFont = 0;

static float s_nowPlayingStart = -1.0f;
static char  s_nowPlaying[64];

void hudChatClear(void) {

    s_lastBoss = -10.0f;
    s_bossSlide = g_hudBossShift = 0.0f;
    for (int i = 0; i < CHAT_LINES; i++) { s_chat[i][0] = '\0'; s_chatTime[i] = 0.0f; }
    s_nowPlayingStart = -1.0f;
}

void hudChatForget(const char* start) {
    for (int i = 0; i < CHAT_LINES; i++)
        if (!strncmp(s_chat[i], start, strlen(start))) { s_chat[i][0] = '\0'; s_chatTime[i] = 0.0f; }
}

void hudSetNowPlaying(const char* recording) {

    snprintf(s_nowPlaying, sizeof(s_nowPlaying), "Now playing: C418 - %s", recording);
    s_nowPlayingStart = gameSeconds();
}

static void chatPush(const char* line) {
    for (int i = 0; i < CHAT_LINES - 1; i++) {
        strcpy(s_chat[i], s_chat[i + 1]);
        s_chatTime[i] = s_chatTime[i + 1];
    }
    strncpy(s_chat[CHAT_LINES - 1], line, sizeof(s_chat[0]) - 1);
    s_chat[CHAT_LINES - 1][sizeof(s_chat[0]) - 1] = '\0';
    s_chatTime[CHAT_LINES - 1] = gameSeconds();
}

extern Texture g_terrain;
extern bool    g_haveTerrain;
extern Texture g_guiBlocks;
extern bool    g_haveGuiBlocks;

#define HUD_S   2.0f
#if defined(PLATFORM_3DS)
#define HUD_NAME_S 1.0f
#else
#define HUD_NAME_S 2.0f
#endif
#define HUD_N   HOTBAR_SLOTS

void hudChatMessage(const char* msg) {
    if (!msg || !*msg) return;

    const float MAX_W = (480.0f - 4.0f - 4.0f * CHAT_S) / CHAT_S;
    const Font* font  = s_chatFont;

    const int LCE_MAX_CHARS = 55;
    int maxC = LCE_MAX_CHARS;
    if (!font) {

        int byWidth = (int)(MAX_W / 6.0f);
        if (byWidth < maxC) maxC = byWidth;
    }
    if (maxC > (int)sizeof(s_chat[0]) - 1) maxC = (int)sizeof(s_chat[0]) - 1;
    const int MAX_C = maxC;

    char line[sizeof(s_chat[0])];
    int  n = 0;
    int  lastSpace = -1;

    for (const char* p = msg; ; p++) {
        if (*p && *p != '\n') {
            if (*p == ' ') lastSpace = n;
            if (n < MAX_C) line[n++] = *p;
            line[n] = '\0';

            if (!font || fontTextWidth(font, line) <= MAX_W) {
                if (n < MAX_C) continue;
            }

            int cut = (lastSpace > 0) ? lastSpace : n - 1;
            char keep[sizeof(s_chat[0])];
            int  k = 0;
            for (int i = (lastSpace > 0) ? cut + 1 : cut; i < n; i++) keep[k++] = line[i];
            keep[k] = '\0';
            line[cut] = '\0';
            chatPush(line);
            strcpy(line, keep);
            n = k; lastSpace = -1;
            continue;
        }
        if (n > 0) chatPush(line);
        if (!*p) break;
        n = 0; line[0] = '\0'; lastSpace = -1;
    }
}

#if defined(PLATFORM_ANDROID)
#define HB_S       hudLceScale()
#else
#define HB_S       2.0f
#endif
#define HB_BOTTOM  24.0f
#define HUD_HOTBAR_TOP (272.0f - 22.0f * HB_S - HB_BOTTOM)

#if defined(PLATFORM_3DS)
#define HUD_X0 40.0f
#define HUD_X1 440.0f
#define HUD_Y0 16.0f
#define HUD_Y1 256.0f
#else
#define HUD_X0 0.0f
#define HUD_X1 480.0f
#define HUD_Y0 0.0f
#endif
#define HUD_HINT_S  UI_HINT_S
#define HUD_ST_S     2.0f
#define HUD_HINTS_Y UI_HINTS_Y

#define LCE_BAR_W   182.0f

int g_hudStyle = HUD_SIZE_1;
#if defined(PLATFORM_ANDROID)
int g_pocketHud = 0;
#endif
static const unsigned int HUD_WHITE = 0xFFFFFFFFu;

static inline void cellDraw(const Texture* t, float x, float y, float w, float h, const float* c) {
    spriteDraw(t, x, y, w, h, c[0], c[1], c[2], c[3], HUD_WHITE);
}
static const float k_H_FOOD_BACKGROUND[4] = { LA_H_FOOD_BACKGROUND };
static const float k_H_FOOD_BACKGROUND_POISON[4] = { LA_H_FOOD_BACKGROUND_POISON };
static const float k_H_FOOD_FULL[4] = { LA_H_FOOD_FULL };
static const float k_H_FOOD_FULL_POISON[4] = { LA_H_FOOD_FULL_POISON };
static const float k_H_FOOD_HALF[4] = { LA_H_FOOD_HALF };
static const float k_H_FOOD_HALF_POISON[4] = { LA_H_FOOD_HALF_POISON };
static const float k_H_HEALTH_FULL[4] = { LA_H_HEALTH_FULL };
static const float k_H_HEALTH_FULL_FLASH[4] = { LA_H_HEALTH_FULL_FLASH };
static const float k_H_HEALTH_FULL_POISON[4] = { LA_H_HEALTH_FULL_POISON };
static const float k_H_HEALTH_FULL_POISON_FLASH[4] = { LA_H_HEALTH_FULL_POISON_FLASH };
static const float k_H_HEALTH_HALF[4] = { LA_H_HEALTH_HALF };
static const float k_H_HEALTH_HALF_FLASH[4] = { LA_H_HEALTH_HALF_FLASH };
static const float k_H_HEALTH_HALF_POISON[4] = { LA_H_HEALTH_HALF_POISON };
static const float k_H_HEALTH_HALF_POISON_FLASH[4] = { LA_H_HEALTH_HALF_POISON_FLASH };
static const float k_H_HEALTH_FULL_WITHER[4] = { LA_H_HEALTH_FULL_WITHER };
static const float k_H_HEALTH_FULL_WITHER_FLASH[4] = { LA_H_HEALTH_FULL_WITHER_FLASH };
static const float k_H_HEALTH_HALF_WITHER[4] = { LA_H_HEALTH_HALF_WITHER };
static const float k_H_HEALTH_HALF_WITHER_FLASH[4] = { LA_H_HEALTH_HALF_WITHER_FLASH };

int g_gameTooltips = 1;
float g_hudOpacity = 0.8f;
static float s_lastSlotChange = -1.0e9f;
PLAYER_STATE(s_lastSlotChange)

static unsigned char hudAlphaFor(float base) {
    float o = hudOpacityCurve(base, gameSeconds() - s_lastSlotChange);
    return (unsigned char)(o * 255.0f + 0.5f);
}
static unsigned char hudAlpha255(void) { return hudAlphaFor(g_hudOpacity); }

static const float HINT_MENU_FLOOR = 0.15f;

struct HudAlpha {
    HudAlpha(unsigned char a) { g_uiAlpha = a; }
    ~HudAlpha() { g_uiAlpha = 255; }
};

static int   s_lastSelSlot = -1;
PLAYER_STATE(s_lastSelSlot)
static short s_lastId      = 255;
PLAYER_STATE(s_lastId)
static unsigned char s_lastData = 255;
PLAYER_STATE(s_lastData)
static float s_nameDisplayStartTime = -1.0f;
PLAYER_STATE(s_nameDisplayStartTime)

static const unsigned int kWoolTint[16] = {
    0xFFFFFFFFu,
    0xFF4890FCu,
    0xFFD95DCFu,
    0xFFE79F7Bu,
    0xFF2DBFCCu,
    0xFF41C84Cu,
    0xFFB098EFu,
    0xFF4A4A4Au,
    0xFFB9B9B2u,
    0xFF9E7F36u,
    0xFFD14792u,
    0xFFA34135u,
    0xFF243A5Bu,
    0xFF20513Du,
    0xFF383CADu,
    0xFF1A1A1Eu,
};

int getGuiBlockIcon(short id, unsigned char data) {
    if (id >= 256) return -2;
    for (unsigned i = 0; i < sizeof(kGuiBlockIcons) / sizeof(kGuiBlockIcons[0]); i++) {
        const GuiBlockIcon& g = kGuiBlockIcons[i];
        if (g.id == id && (data & g.mask) == g.value) return g.cell;
    }
    return -1;
}

int itemFlatIcon(short id, short data) {
    if (isRecord(id)) return kItemIconRecord[id - ITEM_RECORD_13];
    if (id < 256 || id >= 512) return -1;
    if (id == ITEM_COAL)      return kItemIconCoal[data & 0xF];
    if (id == ITEM_DYE_POWDER)  return kItemIconDye[data & 0xF];

    if (id == ITEM_BUCKET)
        return isWaterId((unsigned char)data) ? II_BUCKET_WATER
             : isLavaId((unsigned char)data)  ? II_BUCKET_LAVA
             : (data == BUCKET_MILK)          ? II_BUCKET_MILK
                                              : II_BUCKET_EMPTY;
    if (id == ITEM_SPAWN_EGG) return II_SPAWN_EGG_BASE;

    if (id == ITEM_POTION) return PotionItem::isThrowable(data) ? II_POTION_SPLASH : II_POTION_BOTTLE;

    if (id == ITEM_SKULL) return kItemIconSkull[(data < SKULL_TYPE_COUNT) ? data : SKULL_SKELETON];

    if (id == ITEM_FIRE_CHARGE && data > 0) return II_DRAGON_FIREBALL;
    return kItemIcon[id - 256];
}

bool itemLayers(short id, short data, ItemLayers* out, int color) {
    if (id == ITEM_SPAWN_EGG) {
        out->icon[0] = II_SPAWN_EGG_BASE; out->icon[1] = II_SPAWN_EGG_OVERLAY;
        spawnEggColors(data, &out->abgr[0], &out->abgr[1]);
        return true;
    }
    if (id == ITEM_POTION) {

        out->icon[0] = II_POTION_CONTENTS;
        out->abgr[0] = eggAbgr((unsigned int)PotionItem::getColor(data));
        out->icon[1] = itemFlatIcon(id, data);
        out->abgr[1] = 0xFFFFFFFFu;
        return true;
    }
    if (id == ITEM_FIREWORKS_CHARGE) {
        out->icon[0] = itemFlatIcon(id, data);
        out->abgr[0] = 0xFFFFFFFFu;
        out->icon[1] = II_FIREWORK_STAR_OVERLAY;
        out->abgr[1] = eggAbgr(color >= 0 ? (unsigned int)color : 0x8A8A8Au);
        return true;
    }
    if (id >= ITEM_HELMET_CLOTH && id <= ITEM_BOOTS_CLOTH) {

        static const int kOverlay[4] = { II_LEATHER_HELMET_OVERLAY, -1,
                                         II_LEATHER_LEGGINGS_OVERLAY, II_LEATHER_BOOTS_OVERLAY };
        ItemInstance probe(id, 1, data);
        probe.customColor = color;
        out->icon[0] = itemFlatIcon(id, data);
        out->abgr[0] = eggAbgr((unsigned int)ArmorItem::getColor(probe));
        const int ov = kOverlay[id - ITEM_HELMET_CLOTH];
        out->icon[1] = ov >= 0 ? ov : out->icon[0];
        out->abgr[1] = ov >= 0 ? 0xFFFFFFFFu : out->abgr[0];
        return true;
    }
    return false;
}

void drawFlatIcon(int icon, float x, float y, float sizePx, unsigned int tint, float sizeH) {
    if (sizeH < 0.0f) sizeH = sizePx;
    if (icon < 0 || !g_haveGuiBlocks) return;
    textureBind(&g_guiBlocks);
    float sx, sy; flatIconCell(icon, &sx, &sy);
    glintGuiCapture(&g_guiBlocks, (int)sx, (int)sy);
    spriteDraw(&g_guiBlocks, x, y, sizePx, sizeH, sx, sy, 16.0f, 16.0f, tint);
}

void drawBlockIcon(short id, short data, float x, float y, float sizePx, unsigned int colorTint, float sizeH, int color) {
    if (sizeH < 0.0f) sizeH = sizePx;
    if (id >= 256) {
        ItemLayers L;
        if (itemLayers(id, data, &L, color)) {

            drawFlatIcon(L.icon[0], x, y, sizePx, eggMul(L.abgr[0], colorTint), sizeH);
            drawFlatIcon(L.icon[1], x, y, sizePx, eggMul(L.abgr[1], colorTint), sizeH);
            return;
        }

        {
            int sx, sy;
            const Texture* anim = itemAnimIcon(id, itemAnimFrame(id, g_level.player), &sx, &sy);
            if (anim) {
                textureBind(anim);
                spriteDraw(anim, x, y, sizePx, sizeH, (float)sx, (float)sy, 16.0f, 16.0f, colorTint);
                return;
            }
        }
        drawFlatIcon(itemFlatIcon(id, data), x, y, sizePx, colorTint, sizeH);
        return;
    }
    int i = getGuiBlockIcon(id, data);

    if (i < 0) {
        short item = -1, aux = 0;
        switch (id) {
            case BLOCK_CAKE:          item = ITEM_CAKE;          break;
            case BLOCK_REPEATER_OFF:
            case BLOCK_REPEATER_ON:   item = ITEM_REPEATER;      break;
            case BLOCK_COMPARATOR:    item = ITEM_COMPARATOR;    break;
            case BLOCK_BREWING_STAND: item = ITEM_BREWING_STAND; break;
            case BLOCK_CAULDRON:      item = ITEM_CAULDRON;      break;
            case BLOCK_FLOWER_POT:    item = ITEM_FLOWER_POT;    break;
            case BLOCK_SKULL:         item = ITEM_SKULL;         break;
            case BLOCK_REDSTONE_WIRE: item = ITEM_REDSTONE;      break;
            case BLOCK_SIGN:
            case BLOCK_WALL_SIGN:     item = ITEM_SIGN;          break;
            case BLOCK_TRIPWIRE:      item = ITEM_STRING;        break;
            case BLOCK_NETHER_WART:   item = ITEM_NETHER_WART;   break;
            case BLOCK_COCOA:         item = ITEM_DYE_POWDER; aux = 3; break;
        }
        if (item >= 0) { drawBlockIcon(item, aux, x, y, sizePx, colorTint, sizeH, color); return; }
    }
    if (i >= 0 && g_haveGuiBlocks) {

        float sx, sy, ss;
        if (i < 128) { ss = 32.0f; sx = (i % 16) * 32.0f;         sy = (i / 16) * 32.0f; }
        else { ss = 16.0f; flatIconCell(i - 128, &sx, &sy); }

        if (isWool(id) || isCarpet(id)) colorTint = eggMul(kWoolTint[data & 0xF], colorTint);

        if (id == BLOCK_ICE) colorTint = eggMul(0x9FFFFFFFu, colorTint);
        textureBind(&g_guiBlocks);
        if (ss == 16.0f) glintGuiCapture(&g_guiBlocks, (int)sx, (int)sy);
        spriteDraw(&g_guiBlocks, x, y, sizePx, sizeH, sx, sy, ss, ss, colorTint);
    } else if (g_haveTerrain) {
        int col, row; unsigned int tint;
        tileForBlock(id, data, F_TOP, &col, &row, &tint);

        if (colorTint != HUD_WHITE) {
            int b1 = (tint >> 16) & 0xFF, g1 = (tint >> 8) & 0xFF, r1 = tint & 0xFF, a1 = (tint >> 24) & 0xFF;
            int b2 = (colorTint >> 16) & 0xFF, g2 = (colorTint >> 8) & 0xFF, r2 = colorTint & 0xFF, a2 = (colorTint >> 24) & 0xFF;
            tint = ((a1 * a2 / 255) << 24) | ((b1 * b2 / 255) << 16) | ((g1 * g2 / 255) << 8) | (r1 * r2 / 255);
        }

        textureBind(&g_terrain);
        spriteDraw(&g_terrain, x, y, sizePx, sizeH, col * 16.0f, row * 16.0f, 16.0f, 16.0f, tint);
    }
}

extern const unsigned short g_itemDescriptionIds[256];

const char* getHoverName(const ItemInstance& item) {
    if (item.hasCustomHoverName()) {
        static char buf[ItemInstance::MAX_NAME * 3 + 1];
        item.getCustomNameUtf8(buf, sizeof(buf));
        return buf;
    }
    if (item.id == ITEM_WRITTEN_BOOK && bookTitle(item)[0]) return bookTitle(item);
    return getBlockName(item.id, item.data);
}

const char* getBlockName(short id, short data) {

    if (id >= 256) {

        if (isRecord(id)) {
            static char disc[48];
            snprintf(disc, sizeof(disc), "Music Disc - \"%s\"", recordName(id));
            return disc;
        }
        switch (id) {

            case ITEM_SKULL: {
                static const unsigned short k[SKULL_TYPE_COUNT] = { IDS_ITEM_SKULL_SKELETON, IDS_ITEM_SKULL_WITHER,
                    IDS_ITEM_SKULL_ZOMBIE, IDS_ITEM_SKULL_CHARACTER, IDS_ITEM_SKULL_CREEPER };
                return getString(k[(data >= 0 && data < SKULL_TYPE_COUNT) ? data : 0]);
            }
            case ITEM_POTION: return PotionItem::hoverName(data);
            case ITEM_COAL: return getString(data == 1 ? IDS_ITEM_CHARCOAL : IDS_ITEM_COAL);

            case ITEM_BUCKET:
                return getString(isWaterId((unsigned char)data) ? IDS_ITEM_BUCKET_WATER
                               : isLavaId((unsigned char)data)  ? IDS_ITEM_BUCKET_LAVA
                               : (data == BUCKET_MILK)          ? IDS_ITEM_BUCKET_MILK
                                                                : IDS_ITEM_BUCKET);
            case ITEM_DYE_POWDER: {
                static const unsigned short k[16] = {
                    IDS_ITEM_DYE_POWDER_BLACK, IDS_ITEM_DYE_POWDER_RED, IDS_ITEM_DYE_POWDER_GREEN,
                    IDS_ITEM_DYE_POWDER_BROWN, IDS_ITEM_DYE_POWDER_BLUE, IDS_ITEM_DYE_POWDER_PURPLE,
                    IDS_ITEM_DYE_POWDER_CYAN, IDS_ITEM_DYE_POWDER_SILVER, IDS_ITEM_DYE_POWDER_GRAY,
                    IDS_ITEM_DYE_POWDER_PINK, IDS_ITEM_DYE_POWDER_LIME, IDS_ITEM_DYE_POWDER_YELLOW,
                    IDS_ITEM_DYE_POWDER_LIGHT_BLUE, IDS_ITEM_DYE_POWDER_MAGENTA, IDS_ITEM_DYE_POWDER_ORANGE,
                    IDS_ITEM_DYE_POWDER_WHITE };
                return getString(k[data & 0xF]);
            }

            case ITEM_SPAWN_EGG:
                switch (data) {
                    case 12: return "Spawn Pig";
                    case 11: return "Spawn Cow";
                    case 10: return "Spawn Chicken";
                    case 13: return "Spawn Sheep";
                    case 16: return "Spawn Mooshroom";
                    case 17: return "Spawn Squid";
                    case 14: return "Spawn Wolf";
                    case 22: return "Spawn Ocelot";
                    case 15: return "Spawn Villager";
                    case 32: return "Spawn Zombie";
                    case 33: return "Spawn Creeper";
                    case 34: return "Spawn Skeleton";
                    case 35: return "Spawn Spider";
                    case 36: return "Spawn Zombie Pigman";
                    case 37: return "Spawn Slime";
                    case 38: return "Spawn Enderman";
                    case 39: return "Spawn Silverfish";
                    case 40: return "Spawn Cave Spider";
                    case 41: return "Spawn Ghast";
                    case 42: return "Spawn Magma Cube";
                    case 43: return "Spawn Blaze";
                    case 19: return "Spawn Bat";
                    case 45: return "Spawn Witch";
                    case 48: return "Spawn Wither Skeleton";
                    default: return "Spawn Egg";
                }

            case ITEM_CAMERA: return "Camera";
            case ITEM_BEETROOT: return "Beetroot";
            case ITEM_BEETROOT_SOUP: return "Beetroot Soup";
            case ITEM_SEEDS_BEETROOT: return "Beetroot Seeds";
            default:

                if (id < 512)
                    if (const char* n = getString(g_itemDescriptionIds[id - 256])) return n;
                return "Item";
        }
    }

    if (const char* n = getString(Tile::tiles[(unsigned char)id]->getDescriptionId(data))) return n;
    switch ((unsigned char)id) {
        case BLOCK_COAL_BLOCK: return "Block of Coal";
        case BLOCK_HAY_BLOCK:  return "Hay Bale";
        case BLOCK_BEETROOT:   return "Beetroot";
        default:               return "Block";
    }
}

const char* getBlockDescription(short id, unsigned char data) {
    if (id >= 256) {
        if (isRecord(id)) return getString(IDS_DESC_RECORD);
        switch (id) {

            case ITEM_SWORD_WOOD: case ITEM_SWORD_STONE: case ITEM_SWORD_IRON:
            case ITEM_SWORD_DIAMOND: case ITEM_SWORD_GOLD:
                return "Deals more damage than by hand.";
            case ITEM_SHOVEL_WOOD: case ITEM_SHOVEL_STONE: case ITEM_SHOVEL_IRON:
            case ITEM_SHOVEL_DIAMOND: case ITEM_SHOVEL_GOLD:
                return "Used to dig dirt, grass, sand, gravel and snow faster than by hand.";
            case ITEM_PICKAXE_WOOD: case ITEM_PICKAXE_STONE: case ITEM_PICKAXE_IRON:
            case ITEM_PICKAXE_DIAMOND: case ITEM_PICKAXE_GOLD:
                return "Required to mine stone-related blocks and ore.";
            case ITEM_HATCHET_WOOD: case ITEM_HATCHET_STONE: case ITEM_HATCHET_IRON:
            case ITEM_HATCHET_DIAMOND: case ITEM_HATCHET_GOLD:
                return "Used to chop wood-related blocks faster than by hand.";
            case ITEM_HOE_WOOD: case ITEM_HOE_STONE: case ITEM_HOE_IRON:
            case ITEM_HOE_DIAMOND: case ITEM_HOE_GOLD:
                return "Used to till dirt and grass blocks to prepare for crops.";
            case ITEM_FLINT_AND_STEEL: return "Used to detonate TNT.";
            case ITEM_SHEARS: return "Used to obtain wool from sheep and to harvest placeable Leaf blocks.";
            case ITEM_COMPASS: return "Points to your start point.";
            case ITEM_MAP: return "Will create an image of an area explored while held. This can be used for path-finding.";
            case ITEM_CLOCK: return "Displays positions of the Sun and Moon.";
            case ITEM_REDSTONE: return "Mined from Redstone Ore. Used to craft Compasses and Clocks.";
            case ITEM_MINECART: return "Place it on a Rail and ride it.";
            case ITEM_MINECART_CHEST: return "Used to transport goods along rails.";
            case ITEM_MINECART_FURNACE: return "Will move along rails and can push other minecarts when coal is put in it.";
            case ITEM_BOAT: return "Used to travel in water more quickly than swimming.";
            case ITEM_BOW: return "Allows for ranged attacks by using arrows.";
            case ITEM_SIGN: return "Shows text entered by you or other players.";
            case ITEM_PAINTING: return "Used as decoration.";
            case ITEM_SKULL: return "Mob Heads can be placed as a decoration, or worn as a mask in the helmet slot.";
            case ITEM_ITEM_FRAME: return "These are similar to a display case, and will display the item or block placed in it.";
            case ITEM_CAMERA: return "Place it and use Paper on it to take a picture.";

            case ITEM_HELMET_CLOTH: case ITEM_HELMET_CHAIN: case ITEM_HELMET_IRON:
            case ITEM_HELMET_DIAMOND: case ITEM_HELMET_GOLD:
                return "Gives the user 1.5 Armor when worn.";
            case ITEM_CHESTPLATE_CLOTH: case ITEM_CHESTPLATE_CHAIN: case ITEM_CHESTPLATE_IRON:
            case ITEM_CHESTPLATE_DIAMOND: case ITEM_CHESTPLATE_GOLD:
                return "Gives the user 4 Armor when worn.";
            case ITEM_LEGGINGS_CLOTH: case ITEM_LEGGINGS_CHAIN: case ITEM_LEGGINGS_IRON:
            case ITEM_LEGGINGS_DIAMOND: case ITEM_LEGGINGS_GOLD:
                return "Gives the user 3 Armor when worn.";
            case ITEM_BOOTS_CLOTH: case ITEM_BOOTS_CHAIN: case ITEM_BOOTS_IRON:
            case ITEM_BOOTS_DIAMOND: case ITEM_BOOTS_GOLD:
                return "Gives the user 1.5 Armor when worn.";

            case ITEM_APPLE: return "Restores health, and can be crafted into a golden apple.";
            case ITEM_BREAD: return "Restores 2.5 Hearts.";
            case ITEM_MUSHROOM_STEW: return "Restores 5 hearts.";
            case ITEM_PORKCHOP_RAW: return "Collected by killing a pig, and can be cooked in a furnace. Restores health.";
            case ITEM_PORKCHOP_COOKED: return "Created by cooking a porkchop in a furnace. Restores health.";
            case ITEM_MELON: return "Can be cut up and eaten.";
            case ITEM_BEEF_RAW: return "Collected by killing a cow, and can be cooked in a furnace. Restores health.";
            case ITEM_BEEF_COOKED: return "Created by cooking a beef in a furnace. Restores health.";
            case ITEM_CHICKEN_RAW: return "Collected by killing a chicken, and can be cooked in a furnace. Restores health.";
            case ITEM_CHICKEN_COOKED: return "Created by cooking a chicken in a furnace. Restores health.";
            case ITEM_CARROT: return "Can be eaten, or planted on farmland to grow more.";
            case ITEM_POTATO: return "Can be planted on farmland. Bake it in a furnace before eating it.";
            case ITEM_POTATO_BAKED: return "Created by cooking a potato in a furnace. Restores 3 hearts.";
            case ITEM_PUMPKIN_PIE: return "Crafted from a pumpkin, sugar and an egg. Restores 4 hearts.";

            case ITEM_BEETROOT: return "Restores 0.5\x01"", and can be crafted into Beetroot Soup or a red dye.";
            case ITEM_BEETROOT_SOUP: return "Restores 4\x01"".";
            case ITEM_SEEDS_PUMPKIN: return "Can be planted on farmland to grow a pumpkin.";
            case ITEM_SEEDS_BEETROOT: return "Can be planted to grow beetroot.";
            case ITEM_NETHER_WART: return "Used in potion brewing. This can be found naturally growing in Nether Fortresses. It can also be planted on Soul Sand.";

            case ITEM_COAL: return data == 1 ? "Used as a renewable fuel in a furnace, or crafted to make a torch."
                                             : "Used as a fuel in a furnace, or crafted to make a torch.";
            case ITEM_DIAMOND: return "Use these to create very strong tools, weapons or armor";
            case ITEM_EMERALD: return "Can be traded with villagers.";
            case ITEM_IRON_INGOT: case ITEM_GOLD_INGOT:
                return "A shiny ingot which can be used to craft tools made from this material.";
            case ITEM_STICK: return "Used to craft torches, arrows, signs, ladders, fences and as handles for tools and weapons.";
            case ITEM_BOWL: return "Used to hold mushroom stew. You keep the bowl when the stew has been eaten.";
            case ITEM_STRING: return "Collected by killing a spider, and can be crafted into a bow.";
            case ITEM_FEATHER: return "Collected by killing a chicken, and can be crafted into an arrow.";
            case ITEM_GUNPOWDER: return "Collected by killing a creeper, and can be crafted into TNT.";
            case ITEM_WHEAT: return "Harvested from crops, and can be used to craft food items.";
            case ITEM_FLINT: return "Collected by digging gravel, and can be used to craft a flint and steel.";
            case ITEM_LEATHER: return "Collected by killing a cow, and can be crafted into armor.";
            case ITEM_BRICK: return "Baked from clay in a furnace.";
            case ITEM_CLAY: return "Can be baked into bricks in a furnace.";
            case ITEM_PAPER: return "Used to create books and maps.";
            case ITEM_BOOK: return "Used to create a bookshelf.";
            case ITEM_SLIMEBALL: return "Collected by killing a slime.";
            case ITEM_GLOWSTONE_DUST: return "Collected by mining Glowstone, and can be crafted to make Glowstone blocks again.";
            case ITEM_BONE: return "Collected by killing a skeleton. Can be crafted into bone meal.";
            case ITEM_SUGAR: return "Used in the cake recipe.";
            case ITEM_BUCKET: return "Used to hold and transport water, lava and milk.";
            case ITEM_CAKE: return "Restores 1.5 Hearts. Can be used 6 times.";
            case ITEM_NETHER_BRICK: return "Used to form blocks of Nether bricks.";
            case ITEM_NETHER_QUARTZ: return "Quartz from the Nether, used to create Blocks of Quartz.";
            case ITEM_ARROW: return "Used as ammunition for bows.";
            case ITEM_EGG: return "Dropped randomly by chickens, and can be crafted into food items.";
            case ITEM_SNOWBALL: return "Collected by digging snow, and can be thrown.";
            case ITEM_ENDER_PEARL: return "Dropped by Enderman when they die. When thrown, the player will be teleported to the position the Ender Pearl lands at, and will lose some health.";
            case ITEM_DYE_POWDER: {
                static const char* dye[16] = {
                    "Used as a dye to create black wool.", "Used as a dye to create red wool.",
                    "Used as a dye to create green wool.", "Used as a dye to create brown wool.",
                    "Used as dye to create Blue Wool.", "Used as a dye to create purple wool.",
                    "Used as a dye to create cyan wool.", "Used as a dye to create light gray wool.",
                    "Used as a dye to create gray wool.", "Used as a dye to create pink wool.",
                    "Used as a dye to create lime wool.", "Used as a dye to create yellow wool.",
                    "Used as a dye to create light blue wool.", "Used as a dye to create magenta wool.",
                    "Used as a dye to create orange wool.",
                    "Used to instantly grow crops and flowers. Can be used in dye recipes."
                };
                return dye[data & 0xF];
            }
            case ITEM_DOOR_WOOD_ITEM: return "Wooden doors are activated by using, hitting them or with Redstone.";
            case ITEM_DOOR_IRON_ITEM: return "Iron doors can only be opened by Redstone, buttons or switches.";
            default: return getBlockName(id, data);
        }
    }
    switch ((unsigned char)id) {
        case BLOCK_STONE: return "Can be mined with a pickaxe to collect cobblestone.";
        case BLOCK_MOSSY_COBBLE: return "Can be used for construction and decoration.";
        case BLOCK_PLANKS: return "Used as a building material and can be crafted into many things. Can be crafted from any wood.";
        case BLOCK_STONE_BRICKS: return "Used as building material.";
        case BLOCK_DIRT: return "Collected using a shovel. Can be used for construction.";
        case BLOCK_FARMLAND: return "Ground that has been prepared ready to plant seeds.";
        case BLOCK_LADDER: return "Used to climb vertically.";

        case BLOCK_VINE: return "Grows over time when placed. Can be collected using shears. Can be climbed like a ladder.";
        case BLOCK_COCOA: return "Can be farmed to collect Cocoa Beans.";
        case BLOCK_TORCH: return "Used to create light. Torches also melt snow and ice.";
        case BLOCK_BED: return "Used to sleep until dawn. Changes your spawn point to the bed's position.";
        case BLOCK_CAKE: return "Restores 1.5 Hearts. Can be used 6 times.";
        case BLOCK_CLAY: return "Can be baked into bricks in a furnace.";
        case BLOCK_SANDSTONE: return "Used as a building material.";
        case BLOCK_SAND: return "Collected using a shovel. Can be smelted into glass using the furnace. Is affected by gravity if there is no other tile underneath it.";
        case BLOCK_GRAVEL: return "Collected using a shovel. Sometimes produces flint when dug up. Is affected by gravity if there is no other tile underneath it.";
        case BLOCK_LOG: return "Chopped using an axe, and can be crafted into planks or used as a fuel.";
        case BLOCK_NETHER_BRICK: return "Construction block made from Nether bricks.";
        case BLOCK_NETHERRACK: return "Is a stone material from the Nether.";
        case BLOCK_SOUL_SAND: return "Slows the movement of anything walking over it.";
        case BLOCK_ORE_QUARTZ: return "Smelted in a furnace to produce Nether Quartz.";
        case BLOCK_NETHER_FENCE: return "Used in Nether Fortresses.";
        case BLOCK_STAIRS_COBBLESTONE: case BLOCK_STAIRS_PLANKS: case BLOCK_STAIRS_BRICK:
        case BLOCK_STAIRS_SANDSTONE: case BLOCK_STAIRS_STONE_BRICK: case BLOCK_STAIRS_NETHER_BRICK:
        case BLOCK_STAIRS_QUARTZ:
        case BLOCK_STAIRS_SPRUCE: case BLOCK_STAIRS_BIRCH: case BLOCK_STAIRS_JUNGLE:
            return "Used for compact staircases.";
        case BLOCK_SLAB: return "Used for making long staircases.";
        case BLOCK_QUARTZ_BLOCK: return "Decorative block, used to create other kinds of Quartz blocks.";
        case BLOCK_ORE_COAL: return "Can be mined with a pickaxe to collect coal.";
        case BLOCK_ORE_IRON: return "Can be mined with a stone pickaxe or better, then smelted in a furnace to produce iron ingots.";
        case BLOCK_ORE_GOLD: return "Can be mined with an iron pickaxe or better, then smelted in a furnace to produce gold ingots.";
        case BLOCK_ORE_DIAMOND: return "Can be mined with an iron pickaxe or better to collect diamonds.";
        case BLOCK_ORE_LAPIS: return "Can be mined with a stone pickaxe or better to collect lapis lazuli.";
        case BLOCK_ORE_REDSTONE: return "Can be mined with an iron pickaxe or better to collect redstone dust.";
        case BLOCK_GOLD_BLOCK: case BLOCK_IRON_BLOCK: case BLOCK_DIAMOND_BLOCK: case BLOCK_LAPIS_BLOCK:

        case BLOCK_COAL_BLOCK: return "A compact way of storing Coal. Can be used as a fuel in a furnace.";
        case BLOCK_EMERALD_BLOCK:
            return "Used as an expensive building block or compact storage of the ore.";
        case BLOCK_OBSIDIAN: return "Can only be mined with a diamond pickaxe. Is produced by the meeting of water and still lava, and is used to build a portal.";
        case BLOCK_MOB_SPAWNER: return "Spawns monsters into the world.";
        case BLOCK_TALLGRASS: return "Sometimes produces seeds when broken.";
        case BLOCK_SNOW_BLOCK: return "A compact way to store snowballs.";
        case BLOCK_TOPSNOW: return "A thin layer of snow. Drops nothing when broken.";
        case BLOCK_ICE: return "Slippery. Melts into water near a light source, and cannot be collected without Silk Touch.";
        case BLOCK_GLASS: return "Created in a furnace by smelting sand. Will break if you try to mine it.";
        case BLOCK_GLASS_PANE: return "Will break if you try to mine it.";

        case BLOCK_IRON_BARS: return "Used as a barrier, similar to fences.";
        case BLOCK_FENCE: case BLOCK_FENCE_GATE: return "Used as a barrier that cannot be jumped over.";
        case BLOCK_DOOR_WOOD: return "Wooden doors are activated by using, hitting them or with Redstone.";
        case BLOCK_DOOR_IRON: return "Iron doors can only be opened by Redstone, buttons or switches.";
        case BLOCK_TRAPDOOR: return "Work like normal doors, but are a one by one block and lay flat on the ground.";
        case BLOCK_GLOWSTONE: return "Used to create brighter light than torches. Melts snow/ice and can be used underwater.";
        case BLOCK_WOOL: return "Collected from sheep, and can be colored with dyes.";
        case BLOCK_CARPET: return "A thin layer of wool. Place it on top of a block.";

        case BLOCK_SPONGE: return "Used as decoration.";

        case BLOCK_HAY_BLOCK: return "A compact way of storing Wheat.";
        case BLOCK_BOOKSHELF: return "Used as decoration.";
        case BLOCK_CRAFTING_TABLE: return "Allows you to craft a more varied selection of items than the normal crafting.";
        case BLOCK_CHEST: return "Stores blocks and items inside.";
        case BLOCK_FURNACE: return "Allows you to smelt ore, create charcoal and glass, and cook fish and porkchops.";
        case BLOCK_TNT: return "Used to cause explosions. Activated after placing by hitting, or with an electrical charge.";
        case BLOCK_CACTUS: return "Can be crafted to create a dye.";
        case BLOCK_MELON: return "Can be broken into melon slices.";
        case BLOCK_MYCELIUM: return "Similar to Grass Blocks, but very good for growing mushrooms on.";
        case BLOCK_WATERLILY: return "Floats on water, and can be walked on.";
        case BLOCK_ORE_EMERALD: return "Can be mined with an Iron pickaxe or better to collect Emeralds.";
        case BLOCK_HUGE_MUSHROOM_BROWN: case BLOCK_HUGE_MUSHROOM_RED: return "Can be crafted with a bowl to make stew.";
        case BLOCK_PUMPKIN: return "Can be crafted with a torch to make a Jack o'Lantern, or with sugar and an egg to make a pie.";
        case BLOCK_PUMPKIN_LIT: return "Gives off light, and faces whoever placed it.";
        case BLOCK_LEAVES: return "When broken sometimes drops a sapling which can then be replanted to grow into a tree.";
        case BLOCK_FLOWER: case BLOCK_ROSE: return "Can be crafted into a dye.";
        case BLOCK_MUSHROOM_BROWN: case BLOCK_MUSHROOM_RED: return "Can be crafted with a bowl to make stew.";
        case BLOCK_SAPLING: return "Can be planted and it will eventually grow into a tree.";
        case BLOCK_REEDS: return "Can be crafted to create sugar.";
        default: return getBlockName(id, data);
    }
}

void drawStackCount(Font& font, int count, float slotX, float slotY, float size) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", count);

    float scale = (size >= 32.0f) ? 2.0f : 1.0f;
    int tw = fontTextWidth(&font, buf);
    fontDrawTextShadow(&font, slotX + size - tw * scale, slotY + size - 8.0f * scale,
                       buf, 0xFFFFFFFFu, scale);
}

void drawDurabilityBar(short id, short data, float x, float y, float sizePx) {
    if (data <= 0) return;
    Item* itm = (id > 0 && id < 4096) ? Item::items[id] : nullptr;
    if (!itm || itm->maxDamage <= 0) return;
    float sc = sizePx / 16.0f;
    float p  = std::floor(13.5f  - (float)data * 13.0f  / (float)itm->maxDamage);
    int   cc = (int)std::floor(255.5f - (float)data * 255.0f / (float)itm->maxDamage);
    if (p < 0.0f) p = 0.0f;
    if (cc < 0) cc = 0;
    if (cc > 255) cc = 255;

    unsigned int ca = 0xFF000000u | ((unsigned)cc << 8)         | (unsigned)(255 - cc);
    unsigned int cb = 0xFF000000u | ((unsigned)(255 / 4) << 8)  | (unsigned)((255 - cc) / 4);
    float bx = x + 2.0f * sc, by = y + 13.0f * sc, bh = 1.0f * sc;
    guiFill(bx, by, 13.0f * sc, bh, 0xFF000000u);
    guiFill(bx, by, 12.0f * sc, bh, cb);
    guiFill(bx, by, p * sc,     bh, ca);
}

void drawGuiItem(Font& font, const ItemInstance& item, float x, float y, float sizePx,
                 unsigned int tint , bool showCount ) {
    if (item.isNull()) return;

    extern float g_timerAlpha;

    const bool foil = item.getItem() && item.getItem()->isFoil(&item);
    if (foil) glintGuiBegin();
    float pop = item.popTime - g_timerAlpha;
    if (pop > 0.0f) {
        float sq = 1.0f + pop / (float)Inventory::POP_TIME_DURATION;
        float u = sizePx / 16.0f, sy = (sq + 1.0f) * 0.5f;
        drawBlockIcon(item.id, (short)(item.data < 0 ? 0 : item.data),
                      x + 8.0f * u * (1.0f - 1.0f / sq), y + 12.0f * u * (1.0f - sy),
                      sizePx / sq, tint, sizePx * sy, item.customColor);
    } else
    drawBlockIcon(item.id, (short)(item.data < 0 ? 0 : item.data), x, y, sizePx, tint, -1.0f, item.customColor);
    if (foil) glintGuiEnd(x, y, sizePx, sizePx);
    if (showCount && item.count > 1) drawStackCount(font, item.count, x, y, sizePx);
    drawDurabilityBar(item.id, item.data, x, y, sizePx);
}

#if defined(PLATFORM_ANDROID)

static int s_editSel = 0;
static const char* const EDIT_ROWS[2] = { "Button Size", "Button Opacity" };
void touchEditorRender(MenuState& s) {
    if (!s.haveFont || !s.haveGui) return;
    g_renderer.StateSetDepthTestEnable(false);
    drawRect(-400.0f, -400.0f, 1280.0f, 1072.0f, 0x60000000u);
    const float k = hudLceScale(), w = LCE_BAR_W * k;
    const float x = floorf((480.0f - w) * 0.5f), y = floorf(272.0f - 22.0f * k - HB_BOTTOM);
    textureBind(&s.guiAtlas);
    spriteDraw(&s.guiAtlas, x, y, w, 22.0f * k, LA_H_HOTBAR_ITEM_BACK, HUD_WHITE);
    inputTouchHotbar(x, y, w, 22.0f * k);
    const float py = 56.0f;
    lcePanel(LCE_SETP_X, py, LCE_SETP_W, 116.0f);
    lceTextFlatCentered(240.0f, py + 9.0f, "Drag a button to move it", LCE_PANEL_TEXT, 1.0f);
    for (int i = 0; i < 2; i++) {
        char val[24], text[48];
        int cat, row;
        if (!optionFind(EDIT_ROWS[i], &cat, &row)) continue;
        optionValueText(cat, row, val, sizeof val);
        snprintf(text, sizeof text, "%s: %s", EDIT_ROWS[i], val);
        lceSliderButton(LCE_BTN_X, py + 22.0f + i * 21.0f, LCE_BTN_W, text,
                        (float)optionIndex(cat, row) / (optionSteps(cat, row) - 1), s_editSel == i, true);
    }
    lceButton(LCE_BTN_X, py + 65.0f, "Reset", s_editSel == 2, true);
    lceButton(LCE_BTN_X, py + 65.0f + LCE_BTN_STEP, "Done", s_editSel == 3, true);
}
bool touchEditorInput(unsigned int pressed) {
    if (pressed & BTN_UP)   s_editSel = (s_editSel + 3) % 4;
    if (pressed & BTN_DOWN) s_editSel = (s_editSel + 1) % 4;
    const int dir = (pressed & BTN_RIGHT) ? 1 : (pressed & BTN_LEFT) ? -1 : 0;
    int cat, row;
    if (dir && s_editSel < 2 && optionFind(EDIT_ROWS[s_editSel], &cat, &row)) optionSetIndex(cat, row, optionIndex(cat, row) + dir);
    if ((pressed & BTN_CROSS) && s_editSel == 2) touchLayoutReset();
    return (pressed & BTN_CIRCLE) || ((pressed & BTN_CROSS) && s_editSel == 3);
}
#endif

void hotbarDraw(MenuState& s) {
    if (!s.haveGui) return;

    const bool sleeping = g_level.player && g_level.player->isSleeping();
    const bool screenUp = overlayScreen() != 0;
    const bool hideBar  = sleeping || screenUp;

    short curId = 0;
    unsigned char curData = 0;
    if (g_level.player && g_level.player->inventory) {
        ItemInstance* selIt = g_level.player->inventory->getSelected();
        curId = selIt ? selIt->id : 0;
        curData = selIt ? (unsigned char)selIt->data : 0;

        if (curId > 0 && curId < 4096 && Item::items[curId] && Item::items[curId]->maxDamage > 0)
            curData = 0;
        const int sel = g_level.player->inventory->selected;

        if (s_lastSelSlot >= 0 && sel != s_lastSelSlot) s_lastSlotChange = gameSeconds();
        if (sel != s_lastSelSlot || curId != s_lastId || curData != s_lastData) {
            s_lastSelSlot = sel;
            s_lastId = curId;
            s_lastData = curData;

            s_nameDisplayStartTime = (curId > 0) ? gameSeconds() : -1.0f;
        }
    }

    if (screenUp) s_lastSlotChange = gameSeconds();

    extern float g_timerAlpha;
    bossTick(screenUp);
    profBegin(PROF_XHDOLL);
    playerModelRenderPaperDoll(g_timerAlpha, !screenUp && g_animatedCharacter);
    profEnd(PROF_XHDOLL);

    HudAlpha hudAlpha(screenUp ? (unsigned char)255 : hudAlpha255());

    struct UiBottom {
        UiBottom() { apply(); }
        void apply() {
            int sx, sy;
            g_renderer.UiSpare(&sx, &sy);
            int up = 0;
#if MAX_LOCAL_PLAYERS > 1
            if (sx < 0) up = 10;
#endif
            g_renderer.UiShift(0, g_renderer.UiEdge(sy, 16) - up);
        }
        ~UiBottom() { g_renderer.UiShift(0, 0); }
    } uiBottom;
    if (!g_level.player || !g_level.player->inventory) return;
    Inventory* inv = g_level.player->inventory;

    const bool lce = !hudPocket() && s.haveGui;
    const float k = hudLceScale();
    const float lceBarW = LCE_BAR_W * k;
    const float lceBarX = floorf((480.0f - lceBarW) * 0.5f);
    const float lceBarY = floorf(272.0f - 22.0f * k - HB_BOTTOM);

    const float lceXpY   = lceBarY - 7.0f * k;
    const float lceRow1 = lceXpY - 10.0f * k;
    const float lceRow2 = lceRow1 - 11.0f * k;

    const float lceNameY = (g_level.player && g_level.player->inventory && g_level.player->inventory->isCreative())
                         ? floorf(lceBarY - 23.0f * k) : floorf(lceRow2 - 10.0f * k);
#if defined(PLATFORM_ANDROID)
    const float lceNameS = k, lceNameTop = lceNameY - (k >= 2.0f ? 0.0f : floorf(8.0f * (k - 1.0f)));
#else
    const float lceNameS = k >= 2.0f && HUD_NAME_S > 1.0f ? 2.0f : 1.0f, lceNameTop = lceNameY;
#endif
    extern float g_dropCharge;
    extern int g_cloudTicks;

    const float barX  = lce ? lceBarX : (480.0f - 20.0f * HUD_N * HB_S) * 0.5f;
    const float barY  = lce ? lceBarY : HUD_HOTBAR_TOP;
    const float unit  = lce ? k : HB_S;
    const float cell  = 16.0f * unit;
    profBegin(PROF_XHBAR);
#if defined(PLATFORM_ANDROID)
    inputTouchHotbar(barX, barY, 20.0f * HUD_N * unit, 22.0f * unit);
#endif
#if defined(PLATFORM_3DS)
    if (false) {
#else
    if (!hideBar) {
#endif

        const unsigned int selTint = (g_dropCharge >= 0.0f) ? 0xFF40FF40u : HUD_WHITE;
        const float selX = barX + (20.0f * inv->selected - 1.0f) * unit;
        if (lce) {

            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, barX, barY, lceBarW, 22.0f * k, LA_H_HOTBAR_ITEM_BACK, HUD_WHITE);
            spriteDraw(&s.guiAtlas, floorf(selX), floorf(barY - k), 24.0f * k, 24.0f * k,
                       LA_H_HOTBAR_ITEM_SELECTED, selTint);
        } else {

            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, barX, barY, LCE_BAR_W * HB_S, 22.0f * HB_S,
                       LA_H_HOTBAR_ITEM_BACK, HUD_WHITE);
            spriteDraw(&s.guiAtlas, selX, barY - 1.0f * HB_S, 24.0f * HB_S, 24.0f * HB_S,
                       LA_H_HOTBAR_ITEM_SELECTED, selTint);
        }

        if (g_dropCharge >= 0.0f) {
            float frac = g_dropCharge; if (frac > 1.0f) frac = 1.0f;
            float slotX = barX + (3.0f + 20.0f * inv->selected) * unit;
            float slotY = barY + 3.0f * unit;
            float h = floorf(cell * frac);
            g_renderer.StateSetBlendEnable(true);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
            guiFill(slotX, slotY + cell - h, cell, h, 0x8000FF00u);
        }

        for (int i = 0; i < HOTBAR_SLOTS; i++) {
            float slotX = barX + (3.0f + 20.0f * i) * unit;
            float slotY = barY + 3.0f * unit;
            ItemInstance* it = inv->getLinked(i);
            if (it) drawGuiItem(s.font, *it, slotX, slotY, cell, 0xFFFFFFFFu, true);
        }
    }
    profEnd(PROF_XHBAR);
    profBegin(PROF_XHROWS);

    if (!hideBar && !inv->isCreative()) {
        int hp = g_level.player->health; if (hp < 0) hp = 0;
        int hearts = g_level.player->getMaxHealth() / 2;

        int invT = g_level.player->invulnerableTime;
        bool flash = (invT >= 10) && ((invT / 3) % 2 == 1);
        int oldHp = g_level.player->lastHealth;
        int armorVal = g_level.player->getArmorValue();
        int air = g_level.player->airSupply; if (air < 0) air = 0;
        const bool underwater = g_level.player->airSupply < 300;

        const bool poisoned = g_level.player->hasEffect(MobEffect::POISON);
        const bool withered = !poisoned && g_level.player->hasEffect(MobEffect::WITHER);
        const bool hungry   = g_level.player->hasEffect(MobEffect::HUNGER);
        const int  regenHeart = g_level.player->hasEffect(MobEffect::REGENERATION)
                              ? (int)(gameSeconds() * 20.0f) % 25 : -1;

        int full    = (int)ceilf((air - 2) * 10.0f / 300.0f); if (full < 0) full = 0;
        int partial = (int)ceilf(air * 10.0f / 300.0f) - full;

        if (lce) {

            {
                Player* pl = g_level.player;
                const int need = pl->getXpNeededForNextLevel();
                const float frac = (float)(int)(pl->experienceProgress * need) / need;
                int fill = (int)(frac * (LCE_BAR_W + 1));
                if (fill > (int)LCE_BAR_W) fill = (int)LCE_BAR_W;
                textureBind(&s.guiAtlas);
                spriteDraw(&s.guiAtlas, barX, lceXpY, LCE_BAR_W * k, 5.0f * k, LA_H_EXPERIENCE_BAR_EMPTY, HUD_WHITE);
                if (fill > 0) {
                    const float f[4] = { LA_H_EXPERIENCE_BAR_FULL };
                    spriteDraw(&s.guiAtlas, barX, lceXpY, fill * k, 5.0f * k, f[0], f[1], (float)fill, f[3], HUD_WHITE);
                }

                if (pl->experienceLevel > 0) {
                    char lv[12];
                    snprintf(lv, sizeof lv, "%d", pl->experienceLevel);

                    const float ts = floorf(k) < 1.0f ? 1.0f : floorf(k);
                    const float tx = floorf(barX + (lceBarW - fontTextWidth(&s.font, lv) * ts) * 0.5f);
                    const float ty = lceRow1 + floorf((9.0f * k - 8.0f * ts) * 0.5f);
                    fontDrawText(&s.font, tx + ts, ty, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx - ts, ty, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx, ty + ts, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx, ty - ts, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx, ty, lv, 0xFF20FF80u, ts);
                }
            }
            const int shown = flash && oldHp > hp ? oldHp : hp;
            const int hop = (int)(gameSeconds() * 30.0f);
            textureBind(&s.guiAtlas);
            const float d = 9.0f * k, step = 8.0f * k;
            for (int i = 0; i < hearts; i++) {
                float hx = floorf(barX + step * i), hy = lceRow1;
                if (hp <= 4) hy += floorf(k * (float)((((unsigned)(i * 7 + hop) * 1103515245u) >> 16) & 1u));
                if (i == regenHeart) hy -= floorf(2.0f * k);
                if (flash) spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_BACKGROUND_FLASH, HUD_WHITE);
                else       spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_BACKGROUND, HUD_WHITE);
                if (shown >= (i + 1) * 2) {
                    if (poisoned) {
                        if (flash) spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_FULL_POISON_FLASH, HUD_WHITE);
                        else       spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_FULL_POISON, HUD_WHITE);
                    } else if (withered) {
                        if (flash) spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_FULL_WITHER_FLASH, HUD_WHITE);
                        else       spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_FULL_WITHER, HUD_WHITE);
                    } else if (flash) spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_FULL_FLASH, HUD_WHITE);
                    else              spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_FULL, HUD_WHITE);
                } else if (shown == i * 2 + 1) {
                    if (poisoned) {
                        if (flash) spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_HALF_POISON_FLASH, HUD_WHITE);
                        else       spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_HALF_POISON, HUD_WHITE);
                    } else if (withered) {
                        if (flash) spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_HALF_WITHER_FLASH, HUD_WHITE);
                        else       spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_HALF_WITHER, HUD_WHITE);
                    } else if (flash) spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_HALF_FLASH, HUD_WHITE);
                    else              spriteDraw(&s.guiAtlas, hx, hy, d, d, LA_H_HEALTH_HALF, HUD_WHITE);
                }
            }
            const float rightX = barX + lceBarW - (9.0f * step + d);

            {
                const FoodData* fd = g_level.player->getFoodData();
                const int food = fd->getFoodLevel();
                const int tick = (int)(gameSeconds() * 20.0f);
                const float rightEnd = barX + lceBarW - d;
                for (int i = 0; i < 10; i++) {
                    float fy = lceRow1;
                    if (fd->getSaturationLevel() <= 0.0f && tick % (food * 3 + 1) == 0)
                        fy += floorf(k * (float)((int)((((unsigned)(i * 7 + tick) * 1103515245u) >> 16) % 3u) - 1));
                    float fx = floorf(rightEnd - step * i);
                    if (hungry) {
                        spriteDraw(&s.guiAtlas, fx, fy, d, d, LA_H_FOOD_BACKGROUND_POISON, HUD_WHITE);
                        if (i * 2 + 1 < food)       spriteDraw(&s.guiAtlas, fx, fy, d, d, LA_H_FOOD_FULL_POISON, HUD_WHITE);
                        else if (i * 2 + 1 == food) spriteDraw(&s.guiAtlas, fx, fy, d, d, LA_H_FOOD_HALF_POISON, HUD_WHITE);
                        continue;
                    }
                    spriteDraw(&s.guiAtlas, fx, fy, d, d, LA_H_FOOD_BACKGROUND, HUD_WHITE);
                    if (i * 2 + 1 < food)       spriteDraw(&s.guiAtlas, fx, fy, d, d, LA_H_FOOD_FULL, HUD_WHITE);
                    else if (i * 2 + 1 == food) spriteDraw(&s.guiAtlas, fx, fy, d, d, LA_H_FOOD_HALF, HUD_WHITE);
                }
            }

            if (armorVal > 0) {
                for (int i = 0; i < 10; i++) {
                    int ip2 = i * 2 + 1;
                    float ax = floorf(barX + step * i);
                    if (ip2 < armorVal)       spriteDraw(&s.guiAtlas, ax, lceRow2, d, d, LA_H_ARMOUR_FULL, HUD_WHITE);
                    else if (ip2 == armorVal) spriteDraw(&s.guiAtlas, ax, lceRow2, d, d, LA_H_ARMOUR_HALF, HUD_WHITE);
                    else                      spriteDraw(&s.guiAtlas, ax, lceRow2, d, d, LA_H_ARMOUR_EMPTY, HUD_WHITE);
                }
            }

            if (underwater) {
                const float rightEnd = barX + lceBarW - d;
                for (int b = 0; b < 10; b++) {
                    float bx = floorf(rightEnd - step * b);
                    if (b < full)                      spriteDraw(&s.guiAtlas, bx, lceRow2, d, d, LA_H_AIR_BUBBLE, HUD_WHITE);
                    else if (b == full && partial > 0) spriteDraw(&s.guiAtlas, bx, lceRow2, d, d, LA_H_AIR_POP, HUD_WHITE);
                }
            }
            (void)rightX;
        } else if (s.haveGui) {

            const float sts = HUD_ST_S;
            const float hs = 9.0f * sts, step = 8.0f * sts;
            const float armorW = 9.0f * step + hs;

            const float hx0 = HUD_X0 + 2.0f * sts, hy = HUD_Y0 + 2.0f * sts + HUD_POCKET_XP_SHIFT + floorf(g_hudBossShift);

            const float foodX = HUD_X1 - 2.0f * sts - armorW, foodY = hy;
            #if defined(PLATFORM_3DS)
            const float armorX = hx0, armorY = HUD_Y1 - 20.0f * sts;
#else
            const float armorX = hx0, armorY = hy + 10.0f * sts;
#endif
            const float airX = foodX, airY = hy + 10.0f * sts;
#if defined(PLATFORM_ANDROID)
            struct UiTop {
                UiBottom& b;
                UiTop(UiBottom& u) : b(u) { int sx, sy; g_renderer.UiSpare(&sx, &sy); g_renderer.UiShift(0, -g_renderer.UiEdge(sy, 16)); }
                ~UiTop() { b.apply(); }
            } uiTop(uiBottom);
#endif
            textureBind(&s.guiAtlas);

            {
                Player* pl = g_level.player;
                const float xbx = hx0, xby = HUD_Y0 + 2.0f * sts + floorf(g_hudBossShift);
                const float xbw = HUD_X1 + HUD_X0 - 2.0f * hx0, xbh = 5.0f * sts;
                const int need = pl->getXpNeededForNextLevel();
                const float frac = (float)(int)(pl->experienceProgress * need) / need;
                int fill = (int)(frac * (LCE_BAR_W + 1));
                if (fill > (int)LCE_BAR_W) fill = (int)LCE_BAR_W;
                spriteDraw(&s.guiAtlas, xbx, xby, xbw, xbh, LA_H_EXPERIENCE_BAR_EMPTY, HUD_WHITE);
                if (fill > 0) {
                    const float f[4] = { LA_H_EXPERIENCE_BAR_FULL };
                    spriteDraw(&s.guiAtlas, xbx, xby, floorf(xbw * fill / LCE_BAR_W), xbh,
                               f[0], f[1], (float)fill, f[3], HUD_WHITE);
                }
                if (pl->experienceLevel > 0) {
                    char lv[12];
                    snprintf(lv, sizeof lv, "%d", pl->experienceLevel);
                    const float ts = fontSnapScale(sts);
                    const float tx = floorf(240.0f - fontTextWidth(&s.font, lv) * ts * 0.5f);
                    const float ty = hy + 1.0f;
                    fontDrawText(&s.font, tx + ts, ty, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx - ts, ty, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx, ty + ts, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx, ty - ts, lv, 0xFF000000u, ts);
                    fontDrawText(&s.font, tx, ty, lv, 0xFF20FF80u, ts);
                }
                textureBind(&s.guiAtlas);
            }
            for (int i = 0; i < hearts; i++) {
                float hx = hx0 + i * step;

                float jit = 0.0f;
                if (hp <= 4) jit = (float)((((i * 3 + g_cloudTicks) * 1103515245) >> 16 & 1) - 1) * sts;
                float hyj = hy + jit;
                if (i == regenHeart) hyj -= 2.0f * sts;
                int ip2 = i + i + 1;

                if (flash) spriteDraw(&s.guiAtlas, hx, hyj, hs, hs, LA_H_HEALTH_BACKGROUND_FLASH, HUD_WHITE);
                else       spriteDraw(&s.guiAtlas, hx, hyj, hs, hs, LA_H_HEALTH_BACKGROUND, HUD_WHITE);
                if (flash) {
                    if (ip2 < oldHp)       cellDraw(&s.guiAtlas, hx, hyj, hs, hs, poisoned ? k_H_HEALTH_FULL_POISON_FLASH : withered ? k_H_HEALTH_FULL_WITHER_FLASH : k_H_HEALTH_FULL_FLASH);
                    else if (ip2 == oldHp) cellDraw(&s.guiAtlas, hx, hyj, hs, hs, poisoned ? k_H_HEALTH_HALF_POISON_FLASH : withered ? k_H_HEALTH_HALF_WITHER_FLASH : k_H_HEALTH_HALF_FLASH);
                }
                if (hp >= (i + 1) * 2)    cellDraw(&s.guiAtlas, hx, hyj, hs, hs, poisoned ? k_H_HEALTH_FULL_POISON : withered ? k_H_HEALTH_FULL_WITHER : k_H_HEALTH_FULL);
                else if (hp == i * 2 + 1) cellDraw(&s.guiAtlas, hx, hyj, hs, hs, poisoned ? k_H_HEALTH_HALF_POISON : withered ? k_H_HEALTH_HALF_WITHER : k_H_HEALTH_HALF);
            }

            if (armorVal > 0) {
                for (int i = 0; i < 10; i++) {
                    int ip2 = i * 2 + 1;
                    const float ax = armorX + i * step;
                    if (ip2 < armorVal)       spriteDraw(&s.guiAtlas, ax, armorY, hs, hs, LA_H_ARMOUR_FULL, HUD_WHITE);
                    else if (ip2 == armorVal) spriteDraw(&s.guiAtlas, ax, armorY, hs, hs, LA_H_ARMOUR_HALF, HUD_WHITE);
                    else                      spriteDraw(&s.guiAtlas, ax, armorY, hs, hs, LA_H_ARMOUR_EMPTY, HUD_WHITE);
                }
            }

            {
                const FoodData* fd = g_level.player->getFoodData();
                const int food = fd->getFoodLevel();
                const int tick = (int)(gameSeconds() * 20.0f);
                for (int i = 0; i < 10; i++) {
                    float fy = foodY;
                    if (fd->getSaturationLevel() <= 0.0f && tick % (food * 3 + 1) == 0)
                        fy += sts * (float)((int)((((unsigned)(i * 7 + tick) * 1103515245u) >> 16) % 3u) - 1);
                    const float fx = foodX + (9 - i) * step;
                    cellDraw(&s.guiAtlas, fx, fy, hs, hs, hungry ? k_H_FOOD_BACKGROUND_POISON : k_H_FOOD_BACKGROUND);
                    if (i * 2 + 1 < food)       cellDraw(&s.guiAtlas, fx, fy, hs, hs, hungry ? k_H_FOOD_FULL_POISON : k_H_FOOD_FULL);
                    else if (i * 2 + 1 == food) cellDraw(&s.guiAtlas, fx, fy, hs, hs, hungry ? k_H_FOOD_HALF_POISON : k_H_FOOD_HALF);
                }
            }

            if (underwater) {
                for (int i = 0; i < 10; i++) {
                    float ax = airX + i * step;
                    if (i < full)                      spriteDraw(&s.guiAtlas, ax, airY, hs, hs, LA_H_AIR_BUBBLE, HUD_WHITE);
                    else if (i == full && partial > 0) spriteDraw(&s.guiAtlas, ax, airY, hs, hs, LA_H_AIR_POP, HUD_WHITE);
                }
            }
        }
    }

    profEnd(PROF_XHROWS);

    profBegin(PROF_XHCHAT);
    if (s.haveFont) s_chatFont = &s.font;
    if (!screenUp && s.haveFont) {
        float now = gameSeconds();
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)
#if defined(PLATFORM_3DS)
        extern int g_showFps;
        const float top = HUD_Y0 + (g_showFps ? 54.0f : 38.0f);
#else
        const float top = hudPocket() ? 58.0f : 38.0f;
#endif
        float ly = top + (hudPocket() ? floorf(g_hudBossShift) : 0.0f) - CHAT_STEP * CHAT_S;
        for (int i = 0; i < CHAT_LINES; i++)
            if (s_chatTime[i] > 0.0f && now - s_chatTime[i] <= CHAT_SHOW_S) ly += CHAT_STEP * CHAT_S;
        int sx, sy;
        g_renderer.UiSpare(&sx, &sy);
        g_renderer.UiShift(-g_renderer.UiEdge(sx, 16), -g_renderer.UiEdge(sy, 16));
#else
        float ly = (lce ? lceNameTop : barY - 18.0f * HUD_NAME_S) - 10.0f;
#if defined(PLATFORM_TV) || defined(PLATFORM_PC)
        int sx, sy;
        g_renderer.UiSpare(&sx, &sy);
        g_renderer.UiShift(-sx, g_renderer.UiEdge(sy, 16));
#endif
        if (s_nowPlayingStart >= 0.0f) ly -= 10.0f * (lce ? lceNameS : HUD_NAME_S);
#endif
#if defined(PLATFORM_TV)
        const float backX = 8.0f, textX = 10.0f;
#else
        const float backX = HUD_X0 + 2.0f, textX = HUD_X0 + 4.0f;
#endif
        for (int i = CHAT_LINES - 1; i >= 0; i--) {
            if (s_chatTime[i] <= 0.0f) continue;
            float age = now - s_chatTime[i];
            if (age > CHAT_SHOW_S) { s_chatTime[i] = 0.0f; continue; }
            int alpha = 255;
            if (age > CHAT_SHOW_S - 1.0f) alpha = (int)(255.0f * (CHAT_SHOW_S - age));
            if (alpha < 0) alpha = 0;

            float tw = fontTextWidth(&s.font, s_chat[i]) * CHAT_S;
            guiFill(backX, ly - 1.0f * CHAT_S, textX - backX + tw + 2.0f * CHAT_S, CHAT_STEP * CHAT_S,
                    (unsigned int)((alpha / 2) << 24));
            fontDrawTextShadow(&s.font, textX, ly, s_chat[i],
                               0x00FFFFFFu | ((unsigned int)alpha << 24), CHAT_S);
            ly -= CHAT_STEP * CHAT_S;
        }
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS) || defined(PLATFORM_TV) || defined(PLATFORM_PC)
        uiBottom.apply();
#endif
    }

    profEnd(PROF_XHCHAT);

#if defined(PLATFORM_ANDROID)
    const ItemInstance* inHand = g_level.player ? g_level.player->inventory->getSelected() : 0;
    const bool crosshair = !inputTouchActive() || inputTouchCrosshair() ||
                           (inHand && inHand->id == ITEM_BOW);
#else
    const bool crosshair = true;
#endif
    if (crosshair && !hideBar && !g_thirdPerson && (lce || s.haveGui)) {
        g_renderer.StateSetBlendFunc(Renderer::BLEND_ONE_MINUS_OTHER_COLOUR, Renderer::BLEND_ONE_MINUS_OTHER_COLOUR);

        const unsigned char passAlpha = g_uiAlpha;
        const unsigned int  cg = passAlpha;
        const unsigned int  chTint = 0xFF000000u | (cg << 16) | (cg << 8) | cg;
        g_uiAlpha = 255;

        g_renderer.UiShift(0, 0);
        if (lce) {
            textureBind(&s.guiAtlas);

#if MAX_LOCAL_PLAYERS > 1
            extern int g_largeCrosshair[2];
            const bool big = g_largeCrosshair[g_level.playerCount > 1] != 0;
#else
            const bool big = false;
#endif
            if (big) spriteDraw(&s.guiAtlas, 225.0f, 121.0f, 30.0f, 30.0f, LA_H_CROSSHAIR, chTint);
            else spriteDraw(&s.guiAtlas, 232.0f, 128.0f, 15.0f, 15.0f, LA_H_CROSSHAIR, chTint);
        } else {
            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, 240.0f - 7.5f * HUD_S, 136.0f - 7.5f * HUD_S, 15.0f * HUD_S, 15.0f * HUD_S,
                       LA_H_CROSSHAIR, chTint);
        }
        uiBottom.apply();
        g_uiAlpha = passAlpha;
        g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    }

#if defined(PLATFORM_ANDROID)
    if (inputTouchActive() && !hideBar) {
        unsigned int btn;
        if (const char* word = gameModeTouchAction(&btn)) touchWordDraw(s, word, btn, (lce ? lceNameTop : barY - 18.0f * HUD_NAME_S) - 4.0f);
    }
#endif

    if (s_nameDisplayStartTime >= 0.0f && !hideBar) {
        float since = gameSeconds() - s_nameDisplayStartTime;
        if (since > 2.0f) {
            s_nameDisplayStartTime = -1.0f;
        } else {

            ItemInstance* selNow = g_level.player && g_level.player->inventory ? g_level.player->inventory->getSelected() : 0;
            const char* name = (selNow && !selNow->isNull()) ? getHoverName(*selNow) : getBlockName(curId, curData);

            float scale = lce ? lceNameS : HUD_NAME_S;
            int tw = fontTextWidth(&s.font, name);
            float textX = floorf(240.0f - (tw * scale) * 0.5f);
            float textY = lce ? lceNameTop : barY - 18.0f * scale;
            int alpha = 255;
            if (since > 1.5f) {
                alpha = (int)(255.0f * (2.0f - since) / 0.5f);
                if (alpha < 0) alpha = 0;
                if (alpha > 255) alpha = 255;
            }
            fontDrawTextShadow(&s.font, textX, textY, name, 0x00FFFFFF | (alpha << 24), scale);
        }
    }

    {
        static Texture s_bossEmpty, s_bossFull;
        static int s_bossTex = 0;

        if (bossShown(screenUp) || (hudPocket() && !screenUp && g_hudBossShift > 0.0f)) {
            if (s_bossTex == 0)
                s_bossTex = (textureLoad16("data/images/gui/dragon_health_empty.png", &s_bossEmpty, TEX_FMT_8888) &&
                             textureLoad16("data/images/gui/dragon_health_full.png", &s_bossFull, TEX_FMT_8888)) ? 1 : -1;

            const bool pocket = hudPocket();
            const float bk = k;
            const float bx = floorf(240.0f - 169.0f * bk * 0.5f);

            const float by = pocket ? floorf(HUD_Y0 + 12.0f - (HUD_POCKET_BOSS_SHIFT - g_hudBossShift)) : 12.0f;
            {
                int sx, sy;
                g_renderer.UiSpare(&sx, &sy);
                g_renderer.UiShift(0, -g_renderer.UiEdge(sy, 16));
            }
            const unsigned int ba = 255u;
            const unsigned int btint = (ba << 24) | 0x00FFFFFFu;
            if (s_bossTex > 0) {
                float h = s_bossHealth;
                if (h < 0) h = 0;
                if (h > 1) h = 1;
                const float fw = floorf(167.0f * h);

                textureBindNoMip(&s_bossEmpty);
                spriteDraw(&s_bossEmpty, bx, by, 169.0f * bk, 5.0f * bk, 0, 0, 169, 5, btint);
                if (fw > 0) {
                    textureBindNoMip(&s_bossFull);
                    spriteDraw(&s_bossFull, bx + bk, by, fw * bk, 5.0f * bk, 0, 0, fw, 5, btint);
                }
            }
            if (s.haveFont) {
                const char* label = getString(s_bossLabel);
                if (label) {
                    const float tx = floorf(240.0f - fontTextWidth(&s.font, label) * 0.5f);
                    fontDrawTextShadow(&s.font, tx, by - 10.0f, label, btint, 1.0f);
                }
            }
            uiBottom.apply();
        }
    }

    if (s_nowPlayingStart >= 0.0f && !hideBar && s.haveFont) {
        if (gameSeconds() - s_nowPlayingStart >= 2.0f) {
            s_nowPlayingStart = -1.0f;
        } else {
            float scale = lce ? lceNameS : HUD_NAME_S;
            int tw = fontTextWidth(&s.font, s_nowPlaying);
            float textX = floorf(240.0f - (tw * scale) * 0.5f);
            float textY = (lce ? lceNameTop : barY - 18.0f * scale) - 10.0f * scale;
            fontDrawTextShadow(&s.font, textX, textY, s_nowPlaying, 0xFFFFFFFFu, scale);
        }
    }
}

void guiFill(float x, float y, float w, float h, unsigned int color) {
    struct CV { unsigned int color; float x, y, z; };
    CV* v = (CV*)g_renderer.FrameAllocPriority(2 * sizeof(CV));
    if (!v) return;
    const unsigned int c = uiAlphaApply(color);
    v[0].color = c; v[0].x = x;     v[0].y = y;     v[0].z = 0.0f;
    v[1].color = c; v[1].x = x + w; v[1].y = y + h; v[1].z = 0.0f;
    g_renderer.StateSetTextureEnable(false);
    g_renderer.DrawVerticesScreen(Renderer::PRIMITIVE_TYPE_SPRITES, 2, v, Renderer::VERTEX_TYPE_PC_2D);
    g_renderer.StateSetTextureEnable(true);
}

void guiScrollbar(float x, float y, float w, float h, float contentH, float scroll,
                  unsigned int alpha ) {

    if (contentH - h < GUI_SCROLL_MIN_OVERFLOW || alpha == 0) return;
    float thumbH = h * (h / contentH);
    if (thumbH < 8.0f) thumbH = 8.0f;
    float overflow = contentH - h;
    float frac = overflow > 0.0f ? scroll / overflow : 0.0f;
    if (frac < 0.0f) frac = 0.0f; else if (frac > 1.0f) frac = 1.0f;
    if (alpha > 255) alpha = 255;
    guiFill(x, y, w, h, ((alpha * 0x66 / 255) << 24) | 0x00000000u);
    guiFill(x, y + frac * (h - thumbH), w, thumbH, (alpha << 24) | 0x00C0C0C0u);
}

void guiFillGradient(float x, float y, float w, float h,
                            unsigned int topColor, unsigned int botColor) {
    struct CV { unsigned int color; float x, y, z; };
    CV* v = (CV*)g_renderer.FrameAllocPriority(4 * sizeof(CV));
    if (!v) return;
    const unsigned int ct = uiAlphaApply(topColor), cb = uiAlphaApply(botColor);
    v[0].color = ct; v[0].x = x;     v[0].y = y;     v[0].z = 0.0f;
    v[1].color = ct; v[1].x = x + w; v[1].y = y;     v[1].z = 0.0f;
    v[2].color = cb; v[2].x = x;     v[2].y = y + h; v[2].z = 0.0f;
    v[3].color = cb; v[3].x = x + w; v[3].y = y + h; v[3].z = 0.0f;
    g_renderer.StateSetTextureEnable(false);

    g_renderer.DrawVerticesScreen(Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP, 4, v, Renderer::VERTEX_TYPE_PC_2D);
    g_renderer.StateSetTextureEnable(true);
}

int hudHint(ButtonHint* out, unsigned int logical, const char* label) {
    static const struct { unsigned int m; ButtonIcon i; } kIcons[] = {
        { BTN_LTRIGGER, BTN_ICON_L },        { BTN_RTRIGGER, BTN_ICON_R },
        { BTN_UP,       BTN_ICON_UP },       { BTN_DOWN,     BTN_ICON_DOWN },
        { BTN_LEFT,     BTN_ICON_LEFT },     { BTN_RIGHT,    BTN_ICON_RIGHT },
        { BTN_TRIANGLE, BTN_ICON_TRIANGLE }, { BTN_CIRCLE,   BTN_ICON_CIRCLE },
        { BTN_SQUARE,   BTN_ICON_SQUARE },   { BTN_CROSS,    BTN_ICON_CROSS },
        { BTN_START,    BTN_ICON_START },     { BTN_SELECT,   BTN_ICON_SELECT },
        { BTN_L1,       BTN_ICON_L1 },        { BTN_R1,       BTN_ICON_R1 },
        { BTN_L3,       BTN_ICON_L3 },        { BTN_R3,       BTN_ICON_R3 },
    };

    const unsigned int phys = controlSchemeButtonFor(logical);

    if (controlSchemeIsPadLayout()) {
        static const struct { unsigned int m; ButtonIcon i; } kPad[] = {
            { BTN_LTRIGGER, BTN_ICON_L2 },      { BTN_RTRIGGER, BTN_ICON_R2 },
            { BTN_START,    BTN_ICON_PS_START },{ BTN_SELECT,   BTN_ICON_PS_SELECT },
        };
        for (unsigned i = 0; i < sizeof(kPad) / sizeof(kPad[0]); i++)
            if (kPad[i].m == phys) {
                out->icon = kPad[i].i; out->btn = phys; out->label = label;
                return 1;
            }
    }
    for (unsigned i = 0; i < sizeof(kIcons) / sizeof(kIcons[0]); i++)
        if (kIcons[i].m == phys) {
            out->icon = kIcons[i].i; out->btn = phys; out->label = label;
            return 1;
        }
    return 0;
}

#include "world/level/tile/entity/furnace_tile_entity.h"

struct HintDepthOff {
    HintDepthOff()  { g_renderer.StateSetDepthTestEnable(false); }
    ~HintDepthOff() { g_renderer.StateSetDepthTestEnable(true); }
};

void gameHintsDraw(MenuState& s) {
    HintDepthOff depthOff;

    extern bool g_photoPending;
    if (g_photoPending || menuOskPlayer() >= 0) return;
    extern bool g_paused, g_deadScreen, g_optionsOpen, g_endPoemOpen, g_gameInfoOpen;
    if (g_paused || g_deadScreen || g_endPoemOpen || g_signEditing || g_gameInfoOpen) return;

    if (g_optionsOpen) { menuHintsDraw(s); return; }

    ButtonHint h[8];
    int n = 0;

    float hintsY = HUD_HINTS_Y;

    float hintBase = g_hudOpacity;
    if ((g_furnaceOpen || LceContainerScreen::s_open || g_chestOpen || g_craftOpen || g_tradingOpen || g_invOpen || g_creativeOpen) &&
        hintBase < HINT_MENU_FLOOR)
        hintBase = HINT_MENU_FLOOR;
    HudAlpha hintAlpha(hudAlphaFor(hintBase));

    if (g_level.player && g_level.player->isSleeping()) {
#if defined(PLATFORM_ANDROID)
        if (inputTouchActive()) { touchWordDraw(s, "Leave Bed", BTN_LTRIGGER, 236.0f); return; }
#endif
        n += hudHint(&h[n], BTN_LTRIGGER, "Wake Up");
        buttonHintsDraw(s, h, n, hintsY, HUD_HINT_S);
        return;
    }

    extern int g_hideGui;
    if (g_hideGui && !g_furnaceOpen && !LceContainerScreen::s_open && !g_chestOpen && !g_craftOpen && !g_tradingOpen && !g_invOpen && !g_creativeOpen)
        return;

    extern int g_gameTooltips;
    if (!g_gameTooltips && !g_furnaceOpen && !LceContainerScreen::s_open && !g_chestOpen && !g_craftOpen && !g_tradingOpen && !g_invOpen && !g_creativeOpen)
        return;

    if (g_furnaceOpen) {
        n += lceFurnaceHints(&h[n]);
    } else if (LceContainerScreen::s_open) {
        n += LceContainerScreen::s_open->hints(&h[n]);
    } else if (g_chestOpen) {
        n += lceChestHints(&h[n]);
    } else if (g_craftOpen) {
        n += lceCraftHints(&h[n]);
    } else if (g_tradingOpen) {
        n += lceTradingHints(&h[n]);
    } else if (g_creativeOpen) {
        n += lceCreativeHints(&h[n]);
    } else if (g_invOpen) {
        n += lceInventoryHints(&h[n]);
    } else {

#if defined(PLATFORM_ANDROID)
        if (inputTouchActive()) return;
#endif
#if defined(PLATFORM_3DS)
        static CrosshairTarget t;
        PLAYER_STATE(t)
        static unsigned int asked = 0;
        PLAYER_STATE(asked)
        if (g_renderer.FrameId() - asked >= 4) { asked = g_renderer.FrameId(); t = gameModeCrosshairTarget(); }
#else
        CrosshairTarget t = gameModeCrosshairTarget();
#endif

        if (g_level.player->riding) n += hudHint(&h[n], BTN_START, "Exit");
        if (g_level.player->isInWaterQuiet()) n += hudHint(&h[n], BTN_START, "Swim Up");

        n += hudHint(&h[n], ACT_CRAFT, g_level.player->inventory->isCreative() ? "Creative" : "Crafting");
        n += hudHint(&h[n], ACT_INVENTORY, "Inventory");

        if (t.useLabel)      n += hudHint(&h[n], BTN_LTRIGGER, t.useLabel);
        if (t.breakLabel)    n += hudHint(&h[n], BTN_RTRIGGER, t.breakLabel);
    }

    if (n) buttonHintsDraw(s, h, n, hintsY, HUD_HINT_S);
}
