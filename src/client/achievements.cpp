
#include "render/render_manager.h"
#include "platform/sys.h"
#include "client/achievements.h"

#include "client/gui/hud.h"
#include "client/gui/screens/lce/lce_assets.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/menu.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "gpu/ui_alpha.h"
#include "platform/audio/sound.h"
#include "platform/path.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/entity/mob.h"
#include "world/entity/item_frame.h"
#include "world/item/item.h"
#include "world/item/map_item.h"
#include "world/Container.h"
#include "world/level/dimension.h"
#include "world/level/levelgen/gen_biome.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/game_options.h"
#include "world/level/level.h"
#include "net/net_game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern Level g_level;

namespace {

unsigned long long s_unlocked = 0;
unsigned long long s_unlocked2 = 0;

int s_wolves = 0;
int s_tools = 0;

unsigned int s_biomes = 0;
int s_wool = 0;
int s_emeralds = 0;
int s_underwater = 0;
unsigned int s_ticks = 0;

bool s_railing = false;
int s_railX, s_railY, s_railZ;

const unsigned int LCE_TICKS_PER_DAY = 24000;

}

bool achievementUnlocked(int id) {
    return id >= 0 && id < ACH_ID_LIMIT && ((id < 64 ? s_unlocked : s_unlocked2) >> (id & 63)) & 1ull;
}

int achievementUnlockedCount() {
    int n = 0;
    for (int i = 0; i < ACH_COUNT; i++) n += achievementUnlocked(kAchievements[i].id);
    return n;
}

bool achievementsCanRecord() {
#ifdef ACH_TEST_CAN_RECORD
    return ACH_TEST_CAN_RECORD;
#endif
    return g_level.player && !gameOption(HOST_PRIVILEGES) && !gameOption(HOST_BEEN_IN_CREATIVE);
}

namespace {

int s_queue[8];
int s_queueN = 0;
unsigned int s_toastAt = 0;
bool s_toastArt = false;

unsigned int nowMs() { return (unsigned int)(sysTimeUs64() / 1000); }

void toastPush(int id) {
    if (s_queueN == (int)(sizeof(s_queue) / sizeof(s_queue[0]))) return;
    if (s_queueN == 0) s_toastAt = nowMs();
    s_queue[s_queueN++] = id;
    if (!s_toastArt) { achievementsArtAcquire(); s_toastArt = true; }
}

}

void achievementAwardTo(Entity* who, int id) {
    if (who && !netAward(who, NET_AWARD, id) && g_level.isLocalPlayer(who)) achievementAward(id);
}
void achievementAward(int id) {
    if (netAward(0, NET_AWARD, id)) return;
    if (id < 0 || id >= ACH_ID_LIMIT || achievementUnlocked(id) || !achievementsCanRecord()) return;
    (id < 64 ? s_unlocked : s_unlocked2) |= 1ull << (id & 63);
    optionsSaveLater();
    uiSound(UI_SFX_PRESS);
    toastPush(id);
}

void achievementsOptionGet(char* out, int outSize) {
    snprintf(out, outSize, "%llx,%d,%d,%u,%llx,%x,%x,%d", s_unlocked, s_wolves, s_tools, s_ticks,
             s_unlocked2, s_biomes, s_wool, s_emeralds);
}

void achievementsOptionSet(const char* value) {

    unsigned long long mask = 0, mask2 = 0;
    int wolves = 0, tools = 0, emeralds = 0;
    unsigned int ticks = 0, biomes = 0, wool = 0;
    if (sscanf(value, "%llx,%d,%d,%u,%llx,%x,%x,%d", &mask, &wolves, &tools, &ticks,
               &mask2, &biomes, &wool, &emeralds) < 1) return;
    s_unlocked = mask; s_wolves = wolves; s_tools = tools; s_ticks = ticks;
    s_unlocked2 = mask2; s_biomes = biomes; s_wool = (int)wool; s_emeralds = emeralds;
}

void achievementsOnCrafted(int id) {
    switch (id) {
        case BLOCK_CRAFTING_TABLE:    achievementAward(ACH_BUILD_WORKBENCH); break;
        case ITEM_PICKAXE_WOOD:       achievementAward(ACH_BUILD_PICKAXE); break;
        case BLOCK_FURNACE:           achievementAward(ACH_BUILD_FURNACE); break;
        case ITEM_HOE_WOOD:           achievementAward(ACH_BUILD_HOE); break;
        case ITEM_BREAD:              achievementAward(ACH_MAKE_BREAD); break;
        case ITEM_CAKE:               achievementAward(ACH_BAKE_CAKE); break;
        case ITEM_PICKAXE_STONE:      achievementAward(ACH_BUILD_BETTER_PICKAXE); break;
        case ITEM_SWORD_WOOD:         achievementAward(ACH_BUILD_SWORD); break;
        case BLOCK_DISPENSER:         achievementAward(ACH_DISPENSE_WITH_THIS); break;
        case BLOCK_ENCHANTMENT_TABLE: achievementAward(ACH_ENCHANTMENTS); break;
        case BLOCK_BOOKSHELF:         achievementAward(ACH_LIBRARIAN); break;
        case ITEM_FLOWER_POT:         if (achievementsCanRecord()) s_tools |= 1 << 4; break;
        case ITEM_SIGN:               if (achievementsCanRecord()) s_tools |= 1 << 5; break;
        default: break;
    }
    int kind = -1;
    switch (id) {
        case ITEM_SHOVEL_WOOD: case ITEM_SHOVEL_STONE: case ITEM_SHOVEL_IRON:
        case ITEM_SHOVEL_DIAMOND: case ITEM_SHOVEL_GOLD: kind = 0; break;
        case ITEM_PICKAXE_WOOD: case ITEM_PICKAXE_STONE: case ITEM_PICKAXE_IRON:
        case ITEM_PICKAXE_DIAMOND: case ITEM_PICKAXE_GOLD: kind = 1; break;
        case ITEM_HATCHET_WOOD: case ITEM_HATCHET_STONE: case ITEM_HATCHET_IRON:
        case ITEM_HATCHET_DIAMOND: case ITEM_HATCHET_GOLD: kind = 2; break;
        case ITEM_HOE_WOOD: case ITEM_HOE_STONE: case ITEM_HOE_IRON:
        case ITEM_HOE_DIAMOND: case ITEM_HOE_GOLD: kind = 3; break;
        default: break;
    }
    if (kind >= 0 && achievementsCanRecord()) {
        s_tools |= 1 << kind;
        if ((s_tools & 15) == 15) achievementAward(ACH_MOAR_TOOLS);
    }
}

void achievementsOnSmelted(int id, int data, int fuel) {
    if (fuel == ITEM_BUCKET * 16 + BLOCK_LAVA) achievementAward(ACH_SUPER_FUEL);
    if (id == ITEM_COAL && data == 1 && fuel == ITEM_COAL * 16 + 1) achievementAward(ACH_RENEWABLE_ENERGY);
    if (id == ITEM_IRON_INGOT) achievementAward(ACH_ACQUIRE_IRON);
    if (id == ITEM_FISH_COOKED) achievementAward(ACH_COOK_FISH);
}

void achievementsOnPickup(int id, int data) {
    if (id == BLOCK_WOOL && achievementsCanRecord()) {
        s_wool |= 1 << (data & 15);
        if (s_wool == 0xFFFF) achievementAward(ACH_RAINBOW_COLLECTION);
    }
    if (id == ITEM_DIAMOND) achievementAward(ACH_DIAMONDS);
    if (id == ITEM_BLAZE_ROD) achievementAward(ACH_BLAZE_ROD);
}

void achievementsOnKilled(Mob* victim, Entity* killer, Entity* direct) {
    using namespace EntityTypes;
    if (!victim || !killer) return;
    const int t = victim->getEntityTypeId();
    const bool enemy = victim->isMonsterClass() || t == IdGhast || t == IdSlime || t == IdLavaSlime || t == IdEnderDragon;
    const bool byArrow = direct && direct->getEntityTypeId() == IdArrow;
    if (netAward(killer, NET_AWARD_KILL, t, enemy | byArrow << 1, victim->x, victim->y, victim->z)) return;
    if (g_level.isLocalPlayer(killer)) achievementsOnKill(t, enemy, byArrow, victim->x, victim->z);
}
void achievementsOnKill(int t, bool enemy, bool byArrow, float vx, float vz) {
    using namespace EntityTypes;
    LocalPlayer* p = g_level.player;
    if (!p) return;
    if (enemy) achievementAward(ACH_KILL_ENEMY);
    if (t == IdCow) achievementAward(ACH_KILL_COW);
    if (t == IdWitherBoss && fabsf(p->x - vx) <= 50.45f && fabsf(p->z - vz) <= 50.45f)
        achievementAward(ACH_THE_BEGINNING_KILL);
    if (const ItemInstance* head = p->getArmor(0))
        if (head->id == ITEM_SKULL &&
            ((head->data == SKULL_SKELETON && t == IdSkeleton) || (head->data == SKULL_WITHER && t == IdWitherSkeleton) ||
             (head->data == SKULL_ZOMBIE && t == IdZombie) || (head->data == SKULL_CREEPER && t == IdCreeper)))
            achievementAward(ACH_CAMOUFLAGE);
    if (byArrow && t == IdSkeleton) {
        const float xd = p->x - vx, zd = p->z - vz;
        if (xd * xd + zd * zd >= 50.0f * 50.0f) achievementAward(ACH_SNIPE_SKELETON);
    }
    if (byArrow && t == IdCreeper) achievementAward(ACH_ARROW_KILL_CREEPER);
}

void achievementsOnTamedWolf() {
    if (netAward(0, NET_AWARD_WOLF)) return;
    if (!achievementsCanRecord()) return;
    if (s_wolves < 1000) s_wolves++;
    if (s_wolves >= 5) achievementAward(ACH_LEADER_OF_THE_PACK);
}

void achievementsOnFoodEaten(int id, int data, int hunger) {
    if (id == ITEM_ROTTEN_FLESH && hunger == 0) achievementAward(ACH_IRON_BELLY);
    if (id == ITEM_GOLDEN_APPLE && data > 0) achievementAward(ACH_OVERPOWERED);
    if (id == ITEM_PORKCHOP_COOKED) achievementAward(ACH_EAT_PORK_CHOP);
}

void achievementsOnPlaced(int id) {
    if (id == ITEM_FLOWER_POT && (s_tools >> 4) & 1) achievementAward(ACH_POT_PLANTER);
    if (id == ITEM_SIGN && (s_tools >> 5) & 1) achievementAward(ACH_ITS_A_SIGN);
}

void achievementsOnEmeralds(int n) {
    if (!achievementsCanRecord() || n <= 0) return;
    if (s_emeralds < 1000) s_emeralds += n;
    if (s_emeralds >= 30) achievementAward(ACH_THE_HAGGLER);
}

void achievementsOnDyed(int id) {
    if (id < ITEM_HELMET_CLOTH || id > ITEM_BOOTS_CLOTH || !achievementsCanRecord()) return;
    s_tools |= 1 << (6 + id - ITEM_HELMET_CLOTH);
    if ((s_tools >> 6 & 15) == 15) achievementAward(ACH_TIE_DYE_OUTFIT);
}

void achievementsOnContainerClosed(Container* c) {
    int n = 0;
    for (int i = 0; c && i < c->getContainerSize(); i++)
        if (const ItemInstance* it = c->getItem(i))
            if (!it->isNull() && it->id == BLOCK_COBBLESTONE) n += it->count;
    if (n >= 27 * 64) achievementAward(ACH_CHESTFUL_OF_COBBLESTONE);
}

void achievementsOnFramedMap(ItemFrame* placed) {
    if (achievementUnlocked(ACH_MAP_ROOM) || !achievementsCanRecord()) return;
    const MapItemSavedData* d = MapItem::getSavedData(placed->getItem().data, &g_level);
    if (!d) return;
    int drawn = 0;
    for (int k = 0; k < 128 * 128; k++) drawn += d->colors[k] != 0;
    if (drawn * 10 >= 128 * 128 * 9) achievementAward(ACH_MAP_ROOM);
}

static void checkSurroundings(LocalPlayer* p) {
    const int dim = g_dimension;
    const int biome = dim == DIM_NETHER ? gen::BIOME_HELL : dim == DIM_END ? gen::BIOME_SKY
                    : worldBiomeAt(p->level->w, (int)floorf(p->x), (int)floorf(p->z));
    if (biome < gen::BIOME_COUNT) s_biomes |= 1u << biome;
    int n = 0;
    for (unsigned int b = s_biomes; b; b &= b - 1) n++;
    if (n >= 17) achievementAward(ACH_ADVENTURING_TIME);

    bool iron = true;
    for (int i = 0; i < 4; i++) {
        const ItemInstance* a = p->getArmor(i);
        iron = iron && a && a->id == ITEM_HELMET_IRON + i;
    }
    if (iron) achievementAward(ACH_IRON_MAN);
    if (p->isInLava() && p->hasEffect(MobEffect::FIRE_RESISTANCE)) achievementAward(ACH_STAYIN_FROSTY);
}

void achievementsAddPlayTicks(unsigned int n) {
    if (!achievementsCanRecord()) return;
    s_ticks = s_ticks + n < s_ticks ? 0xFFFFFFFFu : s_ticks + n;
    if (s_ticks >= LCE_TICKS_PER_DAY * 100) achievementAward(ACH_PLAY_100_DAYS);
}

void achievementsTick() {
    LocalPlayer* p = g_level.player;
    if (!p || !achievementsCanRecord()) return;
    achievementsAddPlayTicks(1);
    s_underwater = p->isUnderWater() ? s_underwater + 1 : 0;
    if (s_underwater >= 2 * 60 * 20) achievementAward(ACH_FREE_DIVER);
    if (s_ticks % 20 == 0) checkSurroundings(p);

    if (p->riding && p->riding->getEntityTypeId() == EntityTypes::IdMinecart) {
        const int x = (int)floorf(p->x), y = (int)floorf(p->y), z = (int)floorf(p->z);
        if (!s_railing) { s_railing = true; s_railX = x; s_railY = y; s_railZ = z; }
        const float dx = (float)(s_railX - x), dy = (float)(s_railY - y), dz = (float)(s_railZ - z);
        if (dx * dx + dy * dy + dz * dz >= 500.0f * 500.0f) achievementAward(ACH_ON_A_RAIL);
    } else if (!p->riding) {
        s_railing = false;
    }
}

namespace {
Texture s_art;
int s_artRefs = 0;
bool s_haveArt = false;
}

const Texture* achievementsArtAcquire() {
    if (s_artRefs++ == 0)
        s_haveArt = textureLoad16(assetPath("data/images/gui/achievements.png"), &s_art, TEX_FMT_8888);
    return s_haveArt ? &s_art : 0;
}

const Texture* achievementsArt() { return s_haveArt ? &s_art : 0; }

void achievementsNine(float sx, float sy, float c, float x, float y, float w, float h) {
    if (!s_haveArt) return;
    textureBind(&s_art);
    const float xs[3] = { x, x + c, x + w - c }, ws[3] = { c, w - 2 * c, c };
    const float ys[3] = { y, y + c, y + h - c }, hs[3] = { c, h - 2 * c, c };
    const float us[3] = { sx, sx + c, sx + c + 1 }, uw[3] = { c, 1, c };
    const float vs[3] = { sy, sy + c, sy + c + 1 };
    for (int r = 0; r < 3; r++)
        for (int q = 0; q < 3; q++)
            spriteDraw(&s_art, xs[q], ys[r], ws[q], hs[r], us[q], vs[r], uw[q], uw[r], LCE_WHITE);
}

void achievementsDrawIcon(const AchievementInfo& a, float x, float y) {
    if (a.item) { drawBlockIcon(a.item, a.aux, x, y, (float)ACH_ICON_SIZE, 0xFFFFFFFFu, -1.0f, a.color); return; }
    if (!s_haveArt) return;
    textureBind(&s_art);

    const float sz = (float)a.iconSize, o = floorf((ACH_ICON_SIZE - sz) * 0.5f);
    spriteDraw(&s_art, x + o, y + o, sz, sz, a.iconX, a.iconY, sz, sz, LCE_WHITE);
}

void achievementsArtRelease() {
    if (s_artRefs <= 0) return;
    if (--s_artRefs == 0 && s_haveArt) { textureFree(&s_art); s_haveArt = false; }
}

namespace {
const unsigned int IN_MS = 460, HOLD_MS = 4000, OUT_MS = 500;
const float PAD = 4.0f, GAP = 6.0f, PIC = 16.0f, TOP = 6.0f;
}

void achievementsToastDraw(MenuState& s) {
    (void)s;
    if (s_queueN == 0) return;
    const unsigned int age = nowMs() - s_toastAt;
    if (age >= HOLD_MS + OUT_MS) {

        for (int i = 1; i < s_queueN; i++) s_queue[i - 1] = s_queue[i];
        s_queueN--;
        s_toastAt = nowMs();
        if (s_queueN == 0) { if (s_toastArt) { achievementsArtRelease(); s_toastArt = false; } return; }
        return;
    }
    extern bool g_photoPending;
    if (g_photoPending) return;
    const AchievementInfo* info = 0;
    for (int i = 0; i < ACH_COUNT; i++) if (kAchievements[i].id == s_queue[0]) info = &kAchievements[i];
    if (!info) return;

    const float slot = ACH_SLOT_SIZE;
    const float textW = (float)std::max(lceTextWidth(info->name, LCE_TEXT_1), lceTextWidth(ACH_TOAST_LINE, LCE_TEXT_1));
    const float h = PAD + slot + PAD;
    const float w = PAD + PIC + GAP + textW + GAP + slot + PAD;
    const float x = floorf((480.0f - w) * 0.5f);
    const float hidden = -h - 2.0f;
    float y;
    if (age < IN_MS)            y = hidden + (TOP - hidden) * (float)age / IN_MS;
    else if (age < HOLD_MS)     y = TOP;
    else                        y = TOP + (hidden - TOP) * (float)(age - HOLD_MS) / OUT_MS;
    y = floorf(y);

    g_renderer.StateSetDepthTestEnable(false);
    g_uiAlpha = 255;

    struct UiTop {
        UiTop() { int sx, sy; g_renderer.UiSpare(&sx, &sy); g_renderer.UiShift(0, -g_renderer.UiEdge(sy, 16)); }
        ~UiTop() { g_renderer.UiShift(0, 0); }
    } uiTop;
    lceTextPanel(x, y, w, h);
    if (const Texture* pic = lcePlayerIcon()) {
        textureBind(pic);
        spriteDraw(pic, x + PAD, floorf(y + (h - PIC) * 0.5f), PIC, PIC, 0.0f, 0.0f,
                   (float)pic->realW, (float)pic->realH, LCE_WHITE);
    }
    const float tx = x + PAD + PIC + GAP;
    const float ty = floorf(y + h * 0.5f - LCE_LINE_H);
    lceText(tx + floorf((textW - lceTextWidth(info->name, LCE_TEXT_1)) * 0.5f), ty, info->name, LCE_WHITE, LCE_TEXT_1);
    lceText(tx + floorf((textW - lceTextWidth(ACH_TOAST_LINE, LCE_TEXT_1)) * 0.5f), ty + LCE_LINE_H,
            ACH_TOAST_LINE, LCE_WHITE, LCE_TEXT_1);
    if (s_haveArt) {
        const float sx = x + w - PAD - slot, sy = y + PAD;
        textureBind(&s_art);
        achievementsNine(ACH_SLOT_NINE, sx, sy, slot, slot);
        achievementsDrawIcon(*info, sx + 3.0f, sy + 3.0f);
    }
    g_renderer.StateSetDepthTestEnable(true);
}
