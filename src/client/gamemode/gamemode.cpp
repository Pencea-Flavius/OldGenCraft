#include "net/net_game.h"
#include "world/level/local_players.h"
#include "platform/sys.h"
#include "client/gamemode/gamemode.h"
#include "world/food/food_constants.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "client/player/player.h"
#include "client/gui/hud.h"
#include "platform/audio/sound.h"
#include "client/renderer/item_hand.h"
#include "world/entity/tripod_camera.h"
#include "client/player/player_state.h"
#include "world/level/world.h"
#include "world/level/storage/level_storage.h"
#include "world/level/dimension.h"
#include "world/level/game_options.h"
#include "client/achievements.h"
#include "world/level/tile/material.h"
#include "world/level/level.h"
#include "world/entity/entity.h"
#include "world/entity/arrow.h"
#include "world/item/armor_item.h"
#include "world/entity/throwable.h"
#include "world/entity/animal/pig.h"
#include "world/entity/animal/sheep.h"
#include "world/entity/animal/cow.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/animal/ozelot.h"
#include "world/entity/animal/mushroom_cow.h"
#include "world/item/bucket_item.h"
#include "world/item/potion_item.h"
#include "world/entity/entity_types.h"
#include "world/entity/minecart.h"
#include "world/entity/animal/animal.h"
#include "world/item/item.h"
#include "world/item/record_item.h"
#include "world/item/crafting/recipes.h"
#include "world/item/tile_item.h"
#include "world/item/food_item.h"
#include "world/item/bow_item.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/item/crafting/recipe.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/fire.h"
#include "world/entity/item_entity.h"
#include "platform/time.h"
#include <cstring>
#include "client/gamemode/click_repeat.h"
#include "client/gui/game_hints.h"
#include "world/level/levelgen/tutorial_rules.h"

static Mob* nearbyTripodCamera() {
    if (!g_level.player) return 0;

    static EntityList nearby;
    g_level.getEntitiesOfType(EntityTypes::IdTripodCamera,
                              g_level.player->bb.grow(2.5f, 2.5f, 2.5f), nearby);
    Mob* busy = 0;
    for (size_t i = 0; i < nearby.size(); i++) {
        Entity* e = nearby[i];
        float dx = e->x - g_level.player->x;
        float dy = e->y - g_level.player->y;
        float dz = e->z - g_level.player->z;
        if (dx * dx + dy * dy + dz * dz >= 2.5f * 2.5f) continue;
        if (!((TripodCamera*)e)->activated) return (Mob*)e;
        busy = (Mob*)e;
    }
    return busy;
}

static const int MAX_TRIPOD_CAMERAS = 4;

static int countTripodCameras() {
    int n = 0;
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (e && !e->removed && e->getEntityTypeId() == EntityTypes::IdTripodCamera) n++;
    }
    return n;
}

MiningState g_mining = { false, 0, 0, 0, 0.0f };
PLAYER_STATE(g_mining)
#if MAX_LOCAL_PLAYERS > 1
const MiningState& miningOfOther() { return g_mining_theirs.other; }
#endif
int g_useItemDelay = 0;
PLAYER_STATE(g_useItemDelay)

void playerDropSelected(bool all) {
    if (!g_level.player) return;
    ItemInstance* held = g_level.player->inventory->getSelected();
    if (!held || held->isNull()) return;

    ItemInstance piece = g_level.player->inventory->removeSelected(all ? held->count : 1);
    if (piece.isNull()) return;

    g_level.player->drop(new ItemInstance(piece));
    soundPlay("random.pop", 0.3f, 1.0f);

    itemHandItemUsed();
}

#include "client/renderer/particle.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "platform/input.h"
#include "util/prof.h"

extern World g_world;
extern Level g_level;
extern bool  g_worldBuilt;

void signStartEdit(SignTileEntity* ste);

static void playTileSoundAt(const char* name, const SoundType& s, int x, int y, int z) {
    if (!name) return;
    g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, name,
                      (s.volume + 1.0f) / 2.0f, s.pitch * 0.8f);
}

void playTileBreakSound(int tileId, int x, int y, int z) {
    const SoundType& s = g_tileSounds[Tile::tiles[tileId & 0xFF]->soundType];
    playTileSoundAt(s.breakSound, s, x, y, z);
}

struct PickAim { float yRot, xRot; };
static inline PickAim playerPickAim() {
    PickAim a = { g_level.player->yRot, g_level.player->xRot };
#if defined(PLATFORM_ANDROID)
    inputTouchPick(&a.yRot, &a.xRot);
#endif
    return a;
}

static Entity* pickEntityOnViewRay(float range, float maxT, bool mobsOnly) {
    if (!g_level.player) return 0;
    const float DEG2RAD = 3.14159265f / 180.0f;
    const PickAim aim = playerPickAim();
    float cy = cosf(aim.yRot * DEG2RAD), sy = sinf(aim.yRot * DEG2RAD);
    float cp = cosf(aim.xRot * DEG2RAD), sp = sinf(aim.xRot * DEG2RAD);
    float dx = -cp * sy, dy = sp, dz = cp * cy;

    float px = g_level.player->x, py = g_level.player->y, pz = g_level.player->z;

    static EntityList candidates;
    g_level.getEntities(0, AABB(px - range, py - range, pz - range,
                                px + range, py + range, pz + range), candidates);

    for (int i = 0; i < g_level.playerCount && !mobsOnly; i++)
        if (g_level.players[i] != g_level.player && g_level.players[i]->health > 0) candidates.push_back(g_level.players[i]);

    for (int i = 0; i < NET_BODIES && g_netClient && !mobsOnly; i++) if (LocalPlayer* o = netBody(i)) if (!i || o->health > 0) candidates.push_back(o);

    Entity* best = 0;
    float bestT = maxT;
    for (size_t i = 0; i < candidates.size(); i++) {
        Entity* e = candidates[i];
        if (mobsOnly ? !e->isMob() : !e->isPickable()) continue;
        float t;

        const float rr = e->getPickRadius();
        if (e->bb.grow(rr, rr, rr).clip(px, py, pz, dx, dy, dz, range, t) && t < bestT) {
            bestT = t; best = e;
        }
    }
    return best;
}

static float blockDistOnViewRay(float range) {
    Player* p = g_level.player;
    BlockHit bh = worldPick(&g_world, p->x, p->y, p->z, playerPickAim().yRot, playerPickAim().xRot, range);
    if (!bh.hit) return range;
    float dx = bh.x + bh.clickX - p->x, dy = bh.y + bh.clickY - p->y, dz = bh.z + bh.clickZ - p->z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static void hintStartDestroy(int tileId) {
    ItemInstance* sel = g_level.player->inventory->getSelected();
    const bool item = sel && !sel->isNull() && sel->getItem();
    hintsStartDestroyBlock(item ? sel->id : 0, tileId, item ? sel->getItem()->getDestroySpeed(tileId) : 1.0f);
}

static bool breakHangingEntityUnderCrosshair() {
    const float range = 5.0f;

    float blockT = range;
    BlockHit bh = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z, playerPickAim().yRot, playerPickAim().xRot, range);
    if (bh.hit) {
        float hx = bh.x + bh.clickX, hy = bh.y + bh.clickY, hz = bh.z + bh.clickZ;
        float ddx = hx - g_level.player->x, ddy = hy - g_level.player->y, ddz = hz - g_level.player->z;
        blockT = sqrtf(ddx*ddx + ddy*ddy + ddz*ddz);
    }

    Entity* best = pickEntityOnViewRay(range, blockT, false);
    if (best) {

        {
            ItemInstance* sel = g_level.player->inventory->getSelected();
            hintsAttack(sel && !sel->isNull() ? sel->id : 0, best->isMob());
        }
        g_level.player->attack(best);
        playerSwing();
        return true;
    }
    return false;
}

static bool interactMobUnderCrosshair() {
    const float range = 3.0f;
    Entity* best = pickEntityOnViewRay(range, blockDistOnViewRay(range), true);
    if (!best || !g_level.player->isAllowedToInteract(best)) return false;
    Mob* mob = (Mob*)best;

    if (g_netClient) return netUse(mob, false);
    if (mob->playerInteract()) return true;
    Inventory* inv = g_level.player->inventory;
    ItemInstance* sel = inv->getSelected();
    if (!sel || sel->isNull() || !sel->getItem()) return false;
    const bool instabuild = g_gameMode && g_gameMode->isCreative();
    ItemInstance copy = *sel;
    ItemInstance* item = instabuild ? &copy : sel;
    if (!item->getItem()->interactEnemy(item, mob)) return false;
    if (item->count <= 0 && !instabuild) inv->clearSlot(inv->selected);
    return true;
}

static bool interactEntityUnderCrosshair() {
    const float range = 3.0f;
    Entity* best = pickEntityOnViewRay(range, blockDistOnViewRay(range), false);
    return best && g_level.player->isAllowedToInteract(best) && (g_netClient ? netUseHere(best) : best->interact());
}

unsigned int g_breakRefuse = 0;
const char*  g_breakRefuseWhy = "";
const char*  g_breakRefuseFirst = "";
unsigned int g_breakRefuseFirstMin = 0;

void breakRefuse(const char* why) {
    g_breakRefuse++;
    g_breakRefuseWhy = why;
    if (!g_breakRefuseFirst[0] && std::strcmp(why, "nohit") != 0) {
        g_breakRefuseFirst = why;
        g_breakRefuseFirstMin = (unsigned int)(nowSeconds() / 60.0f);
    }
}
#define BREAK_REFUSE(w) breakRefuse(w)

static void breakTargetedBlock(const BlockHit& hit) {

    unsigned char brokenId = worldBlock(&g_world, hit.x, hit.y, hit.z);
    unsigned char brokenData = worldData(&g_world, hit.x, hit.y, hit.z);

    const bool netherRoof = dimIsNether() && brokenId == BLOCK_BEDROCK && hit.y >= WORLD_H - 1;
#if WORLD_SIZE_CHUNKS
    const bool netherRim = dimIsNether() && brokenId == BLOCK_BEDROCK &&
                           worldAtEdge(hit.x, hit.z);
#else
    const bool netherRim = false;
#endif
    if ((brokenId == BLOCK_BEDROCK && hit.y <= 0) || netherRoof || netherRim ||
        brokenId == BLOCK_INVISIBLE_BEDROCK ||
        !worldReady(&g_world, hit.x, hit.z) ||
        hit.y < 0 || hit.y >= WORLD_H) {
        BREAK_REFUSE(brokenId == BLOCK_INVISIBLE_BEDROCK ? "unloaded" :
                     !worldReady(&g_world, hit.x, hit.z) ? "notready" : "bedrock");
        return;
    }
#ifdef PLATFORM_ANDROID
    extern void androidVibrate(int ms);
    androidVibrate(24);
#endif

    {

        ItemInstance* sel = g_level.player->inventory->getSelected();

        bool couldDestroy = g_gameMode->isCreative() || g_level.player->canDestroy(brokenId);

        particlesDestroyBlock(&g_world, hit.x, hit.y, hit.z, brokenId, brokenData);

        if (brokenId == BLOCK_TRIPWIRE && sel && !sel->isNull() && sel->id == ITEM_SHEARS)
            worldSetData(&g_world, hit.x, hit.y, hit.z, (unsigned char)(brokenData | 8));
        extern bool g_creativePlayerBreak;
        g_creativePlayerBreak = g_gameMode->isCreative();
        const bool cleared = worldSetBlockAndData(&g_world, hit.x, hit.y, hit.z, BLOCK_AIR, 0);
        g_creativePlayerBreak = false;
        if (!cleared)
            BREAK_REFUSE("storage");

        if (cleared) Tile::tiles[brokenId]->destroy(&g_world, hit.x, hit.y, hit.z, brokenData);
        playTileBreakSound(brokenId, hit.x, hit.y, hit.z);

        hintsDestroyBlock(brokenId);

        if (brokenId == BLOCK_LOG) achievementAward(ACH_MINE_WOOD);
        const int damageBefore = sel && !sel->isNull() ? sel->data : 0;
        if (!g_gameMode->isCreative() && sel && !sel->isNull() && sel->getItem())
            sel->getItem()->mineBlock(sel, &g_world, brokenId, hit.x, hit.y, hit.z,
                                      g_level.player);
        if (sel && !sel->isNull() && sel->isDamageableItem() &&
            sel->data > damageBefore && sel->data > sel->getMaxDamage() / 2)
            hintsItemDamaged();

        if (couldDestroy && !g_gameMode->isCreative())
            Tile::tiles[brokenId]->playerDestroy(&g_world, g_level.player, hit.x, hit.y, hit.z, brokenData);
        worldNotifyNeighborsChanged(&g_world, hit.x, hit.y, hit.z);

        worldUpdateLights(&g_world);
        worldRebuildAroundNow(&g_world, hit.x, hit.y, hit.z);
    }
}

static unsigned int s_breakCooldownUs = 0;
PLAYER_STATE(s_breakCooldownUs)

static bool continueMining(const BlockHit& hit) {
    static unsigned int s_lastUs = 0;
    PLAYER_STATE(s_lastUs)
    static float s_digTicks = 0.0f;
    PLAYER_STATE(s_digTicks)
    unsigned int now = sysTimeUs();

    unsigned char id   = worldBlock(&g_world, hit.x, hit.y, hit.z);
    unsigned char data = worldData(&g_world, hit.x, hit.y, hit.z);

    if (!g_mining.active || hit.x != g_mining.x || hit.y != g_mining.y || hit.z != g_mining.z) {
        g_mining.active = true;
        g_mining.x = hit.x; g_mining.y = hit.y; g_mining.z = hit.z;
        g_mining.progress = 0.0f;
        s_lastUs = now; s_digTicks = 0.0f;
        playerSwing();
        Tile::tiles[id]->attack(&g_world, hit.x, hit.y, hit.z, g_level.player);
        hintStartDestroy(id);
    }

    float dt = Tile::tiles[id]->destroySpeed;
    if (id == BLOCK_AIR || dt < 0.0f) {
        BREAK_REFUSE(id == BLOCK_AIR ? "air" :
                     id == BLOCK_INVISIBLE_BEDROCK ? "unloaded" : "unbreakable");
        g_mining.progress = 0.0f; return false;
    }
    if (dt == 0.0f) return true;

    playerSwing();

    float perTick = g_level.player->canDestroy(id) ? (g_level.player->getDestroySpeed(id) / dt) / 30.0f
                                                   : 1.0f / dt / 100.0f;

    float ticks = (now - s_lastUs) / 50000.0f;
    s_lastUs = now;

    if (s_breakCooldownUs) {
        unsigned int left = s_breakCooldownUs - now;
        if (left == 0 || left > 250000) s_breakCooldownUs = 0;
        else { BREAK_REFUSE("cooldown"); return false; }
    }
    g_mining.progress += perTick * ticks;

    s_digTicks += ticks;
    if (s_digTicks >= 4.0f) {
        s_digTicks -= 4.0f;
        particlesCrackHit(&g_world, hit.x, hit.y, hit.z, id, data, hit.face);
        const SoundType& s = g_tileSounds[Tile::tiles[id]->soundType];
        if (s.stepSound)
            g_level.playSound(hit.x + 0.5f, hit.y + 0.5f, hit.z + 0.5f, s.stepSound,
                              (s.volume + 1.0f) / 8.0f, s.pitch * 0.5f);
    }

    bool done = g_mining.progress >= 1.0f;
    if (done) {
        s_breakCooldownUs = now + 250000;
        if (!s_breakCooldownUs) s_breakCooldownUs = 1;
    }
    return done;
}

static bool sneakBlocksUse(ItemInstance* sel) {
    return g_level.player && g_level.player->isSneaking() && sel && !sel->isNull();
}

static bool placementWouldWork(const ItemInstance* sel, const BlockHit& hit);

bool GameMode::useItemOn(ItemInstance* item, const BlockHit& hit, bool* usedItem) {
    if (usedItem) *usedItem = false;
    unsigned char t = worldBlock(&g_world, hit.x, hit.y, hit.z);

    if (t == BLOCK_INVISIBLE_BEDROCK) return true;

    if (t > 0 && !sneakBlocksUse(item) && g_level.player->isAllowedToUse(Tile::tiles[t]) &&
        Tile::tiles[t]->use(&g_world, hit.x, hit.y, hit.z, g_level.player)) return true;
    if (!item || item->isNull()) return false;
    if (!item->getItem() || !g_level.player->isAllowedToUse(item)) return false;

    if (isCreative()) {

        short aux = item->data, count = item->count;
        bool ok = item->useOn(g_level.player, &g_world, hit.x, hit.y, hit.z, hit.face,
                              hit.clickX, hit.clickY, hit.clickZ);
        item->data = aux; item->count = count;
        if (usedItem) *usedItem = ok;
        return ok;
    }
    bool ok = item->useOn(g_level.player, &g_world, hit.x, hit.y, hit.z, hit.face,
                          hit.clickX, hit.clickY, hit.clickZ);
    if (usedItem) *usedItem = ok;
    return ok;
}

static ClickRepeat s_click[2];
PLAYER_STATE(s_click)

static void clickPlacedBlock(bool placed) {
    s_click[1].placed(placed, g_level.player ? g_level.player->x : 0.0f,
                              g_level.player ? g_level.player->y : 0.0f,
                              g_level.player ? g_level.player->z : 0.0f);
}

static unsigned int autoRepeatClicks(unsigned int pressed, unsigned int held) {
    const unsigned int kMask[2] = { BTN_RTRIGGER, BTN_LTRIGGER };
    unsigned int now = sysTimeUs();
    LocalPlayer* p = g_level.player;
    unsigned int out = 0;
    for (int b = 0; b < 2; b++) {
        if (!(held & kMask[b]))  { s_click[b].release(); continue; }
        if (pressed & kMask[b])  { s_click[b].pressed(now); continue; }
        if (p && p->isSleeping()) continue;

        if (b == 1 && p && (p->riding || p->isSprinting())) continue;
        if (p && s_click[b].repeatDue(now, p->x, p->y, p->z)) out |= kMask[b];
    }
    return out;
}

static bool s_hitPress = false, s_hitNow = false;
PLAYER_STATE(s_hitPress) PLAYER_STATE(s_hitNow)
static void trackHit(unsigned int real, unsigned int pressed, unsigned int held) {
    static bool s_down = false;
    PLAYER_STATE(s_down)
    const bool down = (held & BTN_RTRIGGER) != 0;
    if (s_down && !down) s_hitPress = s_hitNow = false;
    s_down = down;
    if (!(pressed & BTN_RTRIGGER)) return;
    s_hitNow = pickEntityOnViewRay(5.0f, blockDistOnViewRay(5.0f), false) != 0;
    if (s_hitNow && (real & BTN_RTRIGGER)) s_hitPress = true;
}

#if defined(PLATFORM_ANDROID)

static bool isThrown(const ItemInstance* s) {
    return s && (s->id == ITEM_SNOWBALL || s->id == ITEM_EGG || s->id == ITEM_ENDER_PEARL || s->id == ITEM_EXP_BOTTLE ||
                 (s->id == ITEM_POTION && PotionItem::isThrowable(s->data)));
}
static bool s_tapped = false;
#endif

void GameMode::handleInput(unsigned int pressed, unsigned int held) {

    if (!g_level.player) return;
#if defined(PLATFORM_ANDROID)
    const bool tapped = s_tapped && (pressed & BTN_LTRIGGER);
    if (tapped) s_tapped = false;
    const bool throwing = !tapped && isThrown(g_level.player->inventory->getSelected());
#else
    const bool tapped = false, throwing = false;
#endif

    const bool mayMine = g_level.player->isAllowedToMine();
    const auto inHand = [] {
        ItemInstance* i = g_level.player->inventory->getSelected();
        return g_level.player->isAllowedToUse(i) ? i : 0;
    };

    if (g_worldBuilt) {
        const unsigned int real = pressed;
        pressed |= autoRepeatClicks(pressed, held);
        trackHit(real, pressed, held);
#if defined(PLATFORM_ANDROID)
        if (throwing && (held & BTN_LTRIGGER))
            pressed = g_useItemDelay ? pressed & ~BTN_LTRIGGER : pressed | BTN_LTRIGGER;
#endif
    }

    if (g_worldBuilt && g_level.player->isUsingItem()) {
        if (!(held & BTN_LTRIGGER)) g_level.player->releaseUsingItem();
        pressed &= ~(BTN_LTRIGGER | BTN_RTRIGGER);
        held    &= ~(BTN_LTRIGGER | BTN_RTRIGGER);
    }

    if (g_worldBuilt) {
        ItemInstance* sel = inHand();

        if (!tapped && sel && (sel->id == ITEM_SNOWBALL || sel->id == ITEM_EGG || sel->id == ITEM_ENDER_PEARL ||
                    sel->id == ITEM_EXP_BOTTLE)) {

            const bool canThrow = !(sel->id == ITEM_ENDER_PEARL && g_level.player->riding);

            if ((pressed & BTN_LTRIGGER) &&
                (interactMobUnderCrosshair() || interactEntityUnderCrosshair())) {
                playerSwing();
            }
            else if ((pressed & BTN_LTRIGGER) && !g_useItemDelay && canThrow) {
                g_useItemDelay = USE_ITEM_DELAY_TICKS;
                int type = (sel->id == ITEM_EGG)         ? EntityTypes::IdThrownEgg
                         : (sel->id == ITEM_ENDER_PEARL) ? EntityTypes::IdThrownEnderpearl
                         : (sel->id == ITEM_EXP_BOTTLE)  ? EntityTypes::IdThrownExpBottle
                                                         : EntityTypes::IdSnowball;
                g_level.addEntity(new Throwable(&g_level,
                    g_level.player->x, g_level.player->y, g_level.player->z,
                    g_level.player->yRot, g_level.player->xRot, type));
                playerSwing();

                g_level.playSound(g_level.player, "random.bow", 0.5f,
                                  (sel->id == ITEM_EGG ? 0.5f : 0.4f) /
                                  ((rand() / (float)RAND_MAX) * 0.4f + 0.8f));

                if (!isCreative()) g_level.player->inventory->consumeSelected();
            }
            pressed &= ~BTN_LTRIGGER;
        }

        else if (sel && sel->id == ITEM_CAMERA) {
            if ((pressed & BTN_LTRIGGER) && !g_useItemDelay) {
                g_useItemDelay = USE_ITEM_DELAY_TICKS;

                Mob* near = nearbyTripodCamera();
                if (near) {

                    if (!near->playerInteract())
                        hudChatMessage("There's already a camera here. Hold paper to take a picture.");
                } else if (countTripodCameras() >= MAX_TRIPOD_CAMERAS) {

                    hudChatMessage("Can't place the camera. The maximum number of "
                                   "cameras in a world has been reached.");
                } else {
                    g_level.addEntity(new TripodCamera(&g_level,
                        g_level.player->x, g_level.player->y, g_level.player->z,
                        g_level.player->yRot, g_level.player->xRot));

                    g_level.player->inventory->consumeSelected();
                }
                playerSwing();
            }
            pressed &= ~BTN_LTRIGGER;
        }

        else if (sel && sel->id == ITEM_PAPER) {
            if ((pressed & BTN_LTRIGGER) && !g_useItemDelay) {
                g_useItemDelay = USE_ITEM_DELAY_TICKS;
                bool handled = interactMobUnderCrosshair();
                if (!handled) {
                    Mob* near = nearbyTripodCamera();
                    if (near) handled = near->playerInteract();
                }
                if (handled) playerSwing();
            }
            pressed &= ~BTN_LTRIGGER;
        }
    }

    if ((held & BTN_RTRIGGER) && (!g_worldBuilt || !g_gameMode))
        BREAK_REFUSE(!g_worldBuilt ? "notbuilt" : "nomode");
    if (g_worldBuilt && g_gameMode && !g_gameMode->isCreative()) {
        ItemInstance* mineSel = g_level.player->inventory->getSelected();
        bool bow = mineSel && mineSel->id == ITEM_BOW;
        if ((held & BTN_RTRIGGER) && bow) BREAK_REFUSE("bow");
        if ((held & BTN_RTRIGGER) && !mayMine) BREAK_REFUSE("trust");
        if ((held & BTN_RTRIGGER) && mayMine && !bow && !s_hitPress && !s_hitNow) {
            BlockHit hit = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z,
                                     playerPickAim().yRot, playerPickAim().xRot, 5.0f);
            if (hit.hit && continueMining(hit)) {
                breakTargetedBlock(hit);
                g_mining.active = false;
                g_mining.progress = 0.0f;
            } else if (!hit.hit) {
                BREAK_REFUSE("nohit");
                g_mining.active = false;
                g_mining.progress = 0.0f;
            }
        } else {
            g_mining.active = false;
            g_mining.progress = 0.0f;
        }
    }

    if (g_worldBuilt && (pressed & (BTN_RTRIGGER | BTN_LTRIGGER))) {

        if ((pressed & BTN_RTRIGGER) && breakHangingEntityUnderCrosshair()) {
            BREAK_REFUSE("painting");
            return;
        }

        if ((pressed & BTN_LTRIGGER) && interactMobUnderCrosshair()) {
            playerSwing();
            return;
        }

        if ((pressed & BTN_LTRIGGER) && interactEntityUnderCrosshair()) {
            playerSwing();
            return;
        }
        if (pressed & BTN_RTRIGGER) {
            playerSwing();
        }

        ItemInstance* held = g_level.player->inventory->getSelected();
        bool clipLiquids = (pressed & BTN_LTRIGGER) && held && held->getItem() &&
                           held->getItem()->isLiquidClipItem(held->data);
        BlockHit hit = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z, playerPickAim().yRot, playerPickAim().xRot, 5.0f, clipLiquids);
        if (!hit.hit && (pressed & BTN_RTRIGGER)) BREAK_REFUSE("nohit");
        if (hit.hit) {
            if ((pressed & BTN_RTRIGGER) && (s_hitPress || !mayMine)) BREAK_REFUSE(mayMine ? "entity" : "trust");
            else if (pressed & BTN_RTRIGGER) {

                bool putOut = fireExtinguishAt(&g_world, hit.x, hit.y, hit.z, hit.face);

                if (putOut) BREAK_REFUSE("fire");
                if (g_gameMode->isCreative() && !putOut) {
                    hintStartDestroy(worldBlock(&g_world, hit.x, hit.y, hit.z));
                    breakTargetedBlock(hit);
                }
            } else {

                bool placedBlock = false;

                ItemInstance* usedSel = g_level.player->inventory->getSelected();
                const int usedId = usedSel && !usedSel->isNull() ? usedSel->id : 0;
                hintsUseItemOn(worldBlock(&g_world, hit.x, hit.y, hit.z));
                bool consumed = !throwing && g_gameMode->useItemOn(g_level.player->inventory->getSelected(),
                                                      hit, &placedBlock);
                if (placedBlock && usedId) hintsUseItem(usedId);

                clickPlacedBlock(g_gameMode->isCreative() && placedBlock);
                if (consumed) {
                    playerSwing();
                    return;
                }
            }
        }

        if (pressed & BTN_LTRIGGER) {
            ItemInstance* sel = inHand();
#if defined(PLATFORM_ANDROID)
            if (tapped || (gameModeTouchBlocks() && !inputTouchMayBlock())) return;
            if (throwing) g_useItemDelay = USE_ITEM_DELAY_TICKS;
#endif
            if (sel && !sel->isNull() && sel->getItem()) {

                const int count = sel->count, id = sel->id, aux = sel->data;

                ArmorItem* armor = ArmorItem::asArmor(*sel);
                const bool bare = armor && !g_level.player->getArmor(armor->getSlot());
                sel->getItem()->use(sel, g_level.player, &g_world);
                const bool worn = bare && g_level.player->getArmor(armor->getSlot());
                if (worn || sel->count != count || sel->id != id || sel->data != aux) {
                    itemHandItemUsed();
                    return;
                }
            }

            const char* label = isCreative() ? gameModeCrosshairTarget().useLabel : 0;
            if (label && !strcmp(label, "Take Picture")) {
                Mob* near = nearbyTripodCamera();
                if (near && near->playerInteract()) playerSwing();
            }
        }
    }
}

GameMode* g_gameMode = 0;

void activeWorldSetGameMode(int gameType);

static void gameModeMake(bool creative) {
    delete g_gameMode;
    g_gameMode = creative ? (GameMode*)new CreativeMode()
                          : (GameMode*)new SurvivalMode();
}

void gameModeInit(int gameType) {
    bool creative = (gameType == 1);
    gameModeMake(creative);

    g_level.player->inventory->reinit(creative);
    if (creative) gameOptionSet(HOST_BEEN_IN_CREATIVE, true);
    hintsInit(tutorial::tutorialMode());
}
void gameModeSwitch(int gameType) {
    const bool creative = gameType == 1;
    if (!g_gameMode || g_gameMode->isCreative() == creative) return;
    gameModeMake(creative);
    for (int i = 0; i < g_level.playerCount; i++) g_level.players[i]->inventory->setCreative(creative);
    if (creative) gameOptionSet(HOST_BEEN_IN_CREATIVE, true);
    LevelStorage::setActiveGameType(gameType);
    activeWorldSetGameMode(gameType);
}
void gameModeShutdown() {
    delete g_gameMode; g_gameMode = 0;

    s_breakCooldownUs = 0;
    s_click[0].release();
    s_click[1].release();
}

static void hintsFrame() {
    LocalPlayer* p = g_level.player;
    if (!p || g_level.currentPlayerIdx() || !(g_hints || tutorial::tutorialMode())) return;
    {
        HintsPlayer hp;
        hp.x = p->x; hp.y = p->y; hp.z = p->z;
        hp.yRot = p->yRot; hp.xRot = p->xRot;
        hp.xxa = p->xxa; hp.yya = p->yya;
        hp.underWater = p->isUnderWater();
        hp.creative = p->inventory->isCreative();
        hp.food = p->getFoodData()->getFoodLevel();
        const ItemInstance* held = p->inventory->getSelected();
        hp.heldItem = held && !held->isNull() ? held->id : 0;
        hp.riding = !p->riding ? 0 : p->riding->isEntityType(EntityTypes::IdMinecart) ? 1
                  : p->riding->isEntityType(EntityTypes::IdBoat) ? 2 : 0;
        hp.slot = p->inventory->selected;
        hintsTick(hp);
    }

    if (hintsFreezeTime())
        g_world.dayTime = g_world.dayTime - g_world.dayTime % TICKS_PER_DAY + 8000L;

    static unsigned int s_frame = 0;
    PLAYER_STATE(s_frame)
    if (++s_frame & 3) return;
    const float range = 5.0f;
    BlockHit bh = worldPick(&g_world, p->x, p->y, p->z, playerPickAim().yRot, playerPickAim().xRot, range);
    float blockT = range;
    if (bh.hit) {
        float dx = bh.x + bh.clickX - p->x, dy = bh.y + bh.clickY - p->y, dz = bh.z + bh.clickZ - p->z;
        blockT = sqrtf(dx * dx + dy * dy + dz * dz);
    }
    if (Entity* e = pickEntityOnViewRay(range, blockT, false)) hintsOnLookAtEntity(e->getEntityTypeId());
    else if (bh.hit) hintsOnLookAt(worldBlock(&g_world, bh.x, bh.y, bh.z), worldData(&g_world, bh.x, bh.y, bh.z));
}

void gameModeHandleInput(unsigned int pressed, unsigned int held) {
    profBegin(PROF_XHINTS);
    hintsFrame();
    profEnd(PROF_XHINTS);
    profBegin(PROF_XINPUT);
    if (g_gameMode) g_gameMode->handleInput(pressed, held);
    profEnd(PROF_XINPUT);
}

static bool isUsableBlockId(unsigned char id) {
    if (isDoor(id) || isTrapdoor(id) || isFenceGate(id) || isSign(id)) return true;
    switch (id) {
        case BLOCK_CRAFTING_TABLE: case BLOCK_BEACON:
        case BLOCK_FURNACE:        case BLOCK_FURNACE_LIT:
            return true;
        default:
            return false;
    }
}

static bool placementWouldWork(const ItemInstance* sel, const BlockHit& hit) {
    if (!sel) return false;
    Item* it = sel->getItem();
    if (!it) return false;

    if (it->plantedTileId())
        return hit.face == F_TOP &&
               worldBlock(&g_world, hit.x, hit.y, hit.z) == BLOCK_FARMLAND &&
               worldBlock(&g_world, hit.x, hit.y + 1, hit.z) == BLOCK_AIR;
    const short tile = it->placedTileId();
    if (!tile) return true;
    int nx = hit.x, ny = hit.y, nz = hit.z;
    if (!isReplaceable(worldBlock(&g_world, nx, ny, nz))) {
        nx += kFaceNeighbor[hit.face][0];
        ny += kFaceNeighbor[hit.face][1];
        nz += kFaceNeighbor[hit.face][2];
    }

    return tileMayPlace(&g_world, (unsigned char)tile, nx, ny, nz, hit.face, sel->data);
}

static const char* shutterLabel(const ItemInstance* sel) {
    if (sel && (sel->id == ITEM_FISHING_ROD || sel->id == ITEM_CARROT_ON_A_STICK ||
                sel->id == ITEM_BOAT || sel->id == ITEM_EYE_OF_ENDER)) return 0;
    TripodCamera* near = (TripodCamera*)nearbyTripodCamera();
    return near && !near->activated ? "Take Picture" : 0;
}

static CrosshairTarget crosshairTarget() {
    CrosshairTarget t = { 0, 0 };
    if (!g_worldBuilt || !g_level.player) return t;

    ItemInstance* sel = g_level.player->inventory->getSelected();

    if (g_level.player->isBlocking()) { t.useLabel = "Block"; return t; }
    if (g_level.player->isUsingItem()) { t.useLabel = "Release"; return t; }

    const bool creative = g_gameMode && g_gameMode->isCreative();
    if (creative && !(sel && sel->id == ITEM_CAMERA)) {
        Entity* m = pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), true);
        if (m && m->getEntityTypeId() == EntityTypes::IdTripodCamera && !((TripodCamera*)m)->activated) {
            t.useLabel = "Take Picture";
            return t;
        }
    }
    if (sel && sel->id == ITEM_BOW && BowItem::hasArrow(g_level.player)) {
        t.useLabel = "Draw";
    }
    if (sel && sel->getItem() && sel->getItem()->getUseAnimation() == 3) t.useLabel = "Block";

    if (sel && sel->getItem() && sel->getItem()->isFood() &&
        g_level.player->canEat(false)) {
        t.useLabel = "Eat";
        return t;
    }

    if (sel && sel->id == ITEM_POTION) {
        t.useLabel = PotionItem::isThrowable(sel->data) ? "Throw" : "Drink";
        return t;
    }
    if (sel && sel->id == ITEM_BUCKET && sel->data == BUCKET_MILK) { t.useLabel = "Drink"; return t; }
    if (sel && (sel->id == ITEM_WRITABLE_BOOK || sel->id == ITEM_WRITTEN_BOOK)) t.useLabel = "Open";

    if (sel && (sel->id == ITEM_EGG || sel->id == ITEM_SNOWBALL || sel->id == ITEM_ENDER_PEARL ||
                sel->id == ITEM_EXP_BOTTLE)) {
        t.useLabel = "Throw";
        return t;
    }

    if (sel && sel->id == ITEM_CAMERA) {

        t.useLabel = !nearbyTripodCamera() ? "Place"
                   : (g_gameMode && g_gameMode->isCreative()) ? "Take Picture" : 0;
        return t;
    }

    if (sel && sel->id == ITEM_PAPER) {
        t.useLabel = nearbyTripodCamera() ? "Take Picture" : 0;
        return t;
    }

    {
        Entity* m = pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), true);
        if (m && m->getEntityTypeId() == EntityTypes::IdPig) {
            Pig* pig = (Pig*)m;
            if (g_level.player->riding && g_level.player->riding->getEntityTypeId() == EntityTypes::IdPig)
                t.useLabel = "Exit";
            else if (pig->hasSaddle())
                t.useLabel = "Ride";
            else if (!pig->isBaby() && sel && sel->id == ITEM_SADDLE)
                t.useLabel = "Saddle";
            if (t.useLabel) return t;
        }
    }

    if (sel) {
        Entity* m = pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), true);
        switch (m ? m->getEntityTypeId() : 0) {
            case EntityTypes::IdCreeper:
                if (sel->id == ITEM_FLINT_AND_STEEL) t.useLabel = "Ignite";
                break;
            case EntityTypes::IdSheep: {
                Sheep* s = (Sheep*)m;
                if (s->isBaby()) break;
                if (sel->id == ITEM_DYE_POWDER)              t.useLabel = "Dye";
                else if (sel->id == ITEM_SHEARS && !s->isSheared()) t.useLabel = "Shear";
                break;
            }
            case EntityTypes::IdCow:
                if (sel->id == ITEM_BUCKET && sel->data == BUCKET_EMPTY) t.useLabel = "Milk";
                break;

            case EntityTypes::IdMushroomCow: {
                MushroomCow* mc = (MushroomCow*)m;
                if (sel->id == ITEM_BOWL && mc->getAge() >= 0)        t.useLabel = "Milk";
                else if (sel->id == ITEM_BUCKET && sel->data == BUCKET_EMPTY) t.useLabel = "Milk";
                else if (sel->id == ITEM_SHEARS && mc->getAge() >= 0) t.useLabel = "Shear";
                break;
            }
        }
        if (t.useLabel) return t;
    }

    {
        Entity* e = pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), false);
        Entity* riding = g_level.player->riding;
        if (e && e->getEntityTypeId() == EntityTypes::IdBoat) {

            t.useLabel = (riding && riding->getEntityTypeId() == EntityTypes::IdBoat)
                       ? "Exit" : "Sail";
            return t;
        }
        if (e && e->getEntityTypeId() == EntityTypes::IdMinecart) {

            if (riding && riding->getEntityTypeId() == EntityTypes::IdMinecart) {
                t.useLabel = "Exit";
                return t;
            }
            switch (((Minecart*)e)->type) {
                case Minecart::RIDEABLE: t.useLabel = "Ride"; break;
                case Minecart::CHEST: case Minecart::HOPPER: t.useLabel = "Open"; break;
                case Minecart::FURNACE:

                    if (sel && !sel->isNull())
                        t.useLabel = (sel->id == ITEM_COAL) ? "Use" : "Hit";
                    break;
            }
            if (t.useLabel) return t;
        }
    }

    if (sel && sel->id == ITEM_BUCKET && sel->data == BUCKET_EMPTY) {
        BlockHit lh = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z,
                                playerPickAim().yRot, playerPickAim().xRot, 5.0f, true);
        if (lh.hit) {
            unsigned char lid = worldBlock(&g_world, lh.x, lh.y, lh.z);

            bool room = g_level.player->inventory->getFreeSlot() >= 0 ||
                        sel->count == 1 || g_level.player->inventory->isCreative();
            if (isLiquidId(lid) && worldData(&g_world, lh.x, lh.y, lh.z) == 0 && room)
                t.useLabel = "Collect";
        }
    }

    BlockHit hit = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z,
                             playerPickAim().yRot, playerPickAim().xRot, 5.0f);

    if (!hit.hit) {
        if (!t.useLabel && sel && sel->id == ITEM_FISHING_ROD) t.useLabel = "Use";
        if (creative && !t.useLabel) t.useLabel = shutterLabel(sel);
        return t;
    }
    unsigned char id = worldBlock(&g_world, hit.x, hit.y, hit.z);

    if (id == BLOCK_INVISIBLE_BEDROCK) return t;

    t.breakLabel = Tile::tiles[id]->isShearable(sel) ? "Shear" : "Mine";

    if (!t.useLabel) {

        if (sel && sel->id == ITEM_DYE_POWDER && sel->data == DyePowderItem::WHITE &&
            (id == BLOCK_SAPLING || isCropTile(id) || isStemTile(id) ||
             id == BLOCK_GRASS   || id == BLOCK_REEDS || id == BLOCK_COCOA)) t.useLabel = "Grow";

        else if (sel && sel->id == ITEM_DYE_POWDER && sel->data == DyePowderItem::BROWN &&
                 id == BLOCK_LOG && (worldData(&g_world, hit.x, hit.y, hit.z) & LOG_TYPE_MASK) == LOG_JUNGLE &&
                 hit.face != F_TOP && hit.face != F_DOWN &&
                 worldBlock(&g_world, hit.x + kFaceNeighbor[hit.face][0], hit.y,
                                      hit.z + kFaceNeighbor[hit.face][2]) == BLOCK_AIR)
                                                                       t.useLabel = "Plant";
        else if (id == BLOCK_TNT && sel && sel->id == ITEM_FLINT_AND_STEEL) t.useLabel = "Ignite";

        else if (sel && sel->id == ITEM_FLINT_AND_STEEL &&
                 worldBlock(&g_world, hit.x + kFaceNeighbor[hit.face][0],
                                      hit.y + kFaceNeighbor[hit.face][1],
                                      hit.z + kFaceNeighbor[hit.face][2]) == BLOCK_AIR &&
                 fireMayPlace(&g_world, hit.x + kFaceNeighbor[hit.face][0],
                                        hit.y + kFaceNeighbor[hit.face][1],
                                        hit.z + kFaceNeighbor[hit.face][2]))
                                                                       t.useLabel = "Ignite";

        else if (id == BLOCK_JUKEBOX && worldData(&g_world, hit.x, hit.y, hit.z) != 0 &&
                 !sneakBlocksUse(sel))                                  t.useLabel = "Eject";
        else if (id == BLOCK_JUKEBOX && sel && isRecord(sel->id))       t.useLabel = "Play";
        else if (id == BLOCK_BED && !sneakBlocksUse(sel))               t.useLabel = "Sleep";

        else if ((id == BLOCK_CHEST || id == BLOCK_TRAPPED_CHEST || id == BLOCK_ENDER_CHEST) && !sneakBlocksUse(sel)) t.useLabel = "Open";
        else if (isUsableBlockId(id) && !sneakBlocksUse(sel))           t.useLabel = "Use";

        else if (sel && sel->id == ITEM_BUCKET && sel->data != BUCKET_MILK) {
            const int px = hit.x + kFaceNeighbor[hit.face][0];
            const int py = hit.y + kFaceNeighbor[hit.face][1];
            const int pz = hit.z + kFaceNeighbor[hit.face][2];
            const unsigned char at = worldBlock(&g_world, px, py, pz);
            if ((at == BLOCK_AIR || !materialOf(at).isSolid()) && !liquidStopsWater(at))
                t.useLabel = "Empty";
        }

        else if (sel && (sel->id == ITEM_PAINTING || sel->id == ITEM_ITEM_FRAME)) t.useLabel = "Hang";

        else if (sel && sel->getItem() && sel->getItem()->isHoe() && hit.face != F_DOWN &&
                 (id == BLOCK_GRASS || id == BLOCK_DIRT) &&
                 worldBlock(&g_world, hit.x, hit.y + 1, hit.z) == BLOCK_AIR)
                                                                       t.useLabel = "Till";
        else if (sel && (sel->id == BLOCK_SAPLING || sel->id == BLOCK_FLOWER ||
                         sel->id == BLOCK_ROSE || sel->id == BLOCK_MUSHROOM_BROWN ||
                         sel->id == BLOCK_MUSHROOM_RED || sel->id == BLOCK_TALLGRASS ||
                         sel->id == BLOCK_CACTUS || sel->id == ITEM_REEDS ||
                         (sel->getItem() && sel->getItem()->plantedTileId())) &&
                 placementWouldWork(sel, hit))                         t.useLabel = "Plant";

        else if (sel && ((sel->getItem() && sel->getItem()->placesTile()) ||
                         sel->id == ITEM_SPAWN_EGG) &&
                 placementWouldWork(sel, hit))                         t.useLabel = "Place";
    }
    if (creative && !t.useLabel) t.useLabel = shutterLabel(sel);
    return t;
}
CrosshairTarget gameModeCrosshairTarget() {
    CrosshairTarget t = crosshairTarget();
    const LocalPlayer* p = g_level.player;
    if (!p || !gameOption(HOST_NO_TRUST)) return t;

    if (t.breakLabel && strcmp(t.breakLabel, "Hit") && !p->isAllowedToMine()) t.breakLabel = 0;
    if (t.useLabel && !strcmp(t.useLabel, "Place") && !p->isAllowedToUse(p->inventory->getSelected())) t.useLabel = 0;
    return t;
}

#if defined(PLATFORM_ANDROID)
bool gameModeTouchBlocks() {
    ItemInstance* sel = g_worldBuilt && g_level.player ? g_level.player->inventory->getSelected() : 0;
    return sel && sel->getItem() && sel->getItem()->getUseAnimation() == 3;
}
static const char* touchVerb();
unsigned int gameModeTouchButton(bool hold, bool* once) {
    if (!g_worldBuilt || !g_level.player) return BTN_LTRIGGER;
    s_hitPress = false;
    ItemInstance* sel = g_level.player->inventory->getSelected();
    Item* it = sel ? sel->getItem() : 0;
    const bool thrown = isThrown(sel);

    Entity* e = pickEntityOnViewRay(5.0f, blockDistOnViewRay(5.0f), false);
    if (e && e->getEntityTypeId() == EntityTypes::IdItemFrame) {
        if (once) *once = true;
        return hold ? BTN_RTRIGGER : pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), false) == e ? BTN_LTRIGGER : 0;
    }

    if (hold && e && pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), false) == e && touchVerb()) {
        if (once) *once = true;
        return BTN_LTRIGGER;
    }
    if (hold) {
        const bool use = thrown || (sel && (sel->id == ITEM_POTION || (sel->id == ITEM_BUCKET && sel->data == BUCKET_MILK))) ||
                         (it && it->getUseAnimation() == 4) || (it && it->isFood() && g_level.player->canEat(false));
        if (use) return BTN_LTRIGGER;

        if (sel && sel->id == ITEM_EYE_OF_ENDER && !e &&
            !worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z, playerPickAim().yRot, playerPickAim().xRot, 5.0f).hit) {
            if (once) *once = true;
            return BTN_LTRIGGER;
        }
        ArmorItem* armor = !e && sel ? ArmorItem::asArmor(*sel) : 0;
        if (armor && !g_level.player->getArmor(armor->getSlot())) { if (once) *once = true; return BTN_LTRIGGER; }
        if (!e) return BTN_RTRIGGER;
        if (!pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), false)) return 0;
        if (once) *once = true;
        return BTN_LTRIGGER;
    }
    if (e) { s_hitPress = true; return BTN_RTRIGGER; }
    s_tapped = thrown;
    return BTN_LTRIGGER;
}
int gameModeTouchRide() {
    Entity* e = g_worldBuilt && g_level.player ? g_level.player->riding : 0;
    return !e ? 0 : e->getEntityTypeId() == EntityTypes::IdBoat ? 1 : e->getEntityTypeId() == EntityTypes::IdMinecart ? 2 : 3;
}

const char* gameModeTouchAction(unsigned int* btn) {
    static const char* const kLeave[] = { "Leave Boat", "Leave Minecart", "Dismount" };
    *btn = TOUCH_LEAVE;
    if (const int r = gameModeTouchRide()) return kLeave[r - 1];
    if (!g_worldBuilt || !g_level.player || inputTouchAiming()) return 0;
    *btn = BTN_LTRIGGER;
    if (const char* verb = touchVerb()) return verb;
    const char* l = gameModeCrosshairTarget().useLabel;
    return l && !strcmp(l, "Take Picture") ? l : 0;
}

static const char* touchVerb() {
    ItemInstance* sel = g_level.player->inventory->getSelected();
    if (sel && sel->isNull()) sel = 0;
    const char* l = gameModeCrosshairTarget().useLabel;
    if (sel && sel->id == ITEM_CAMERA) return l && !strcmp(l, "Take Picture") ? l : 0;
    Entity* e = pickEntityOnViewRay(3.0f, blockDistOnViewRay(3.0f), false);
    if (!e) return sel && sel->id == ITEM_FISHING_ROD ? "Fish" : 0;
    const int type = e->getEntityTypeId();
    switch (type) {
        case EntityTypes::IdTripodCamera: return l && !strcmp(l, "Take Picture") ? l : 0;
        case EntityTypes::IdVillager: return "Trade";
        case EntityTypes::IdBoat: return sel && sel->id == ITEM_PAPER ? l : "Board";
        case EntityTypes::IdMinecart: return l;
        case EntityTypes::IdMushroomCow: if (l && sel && sel->id == ITEM_BOWL) return "Milk Stew"; break;
        case EntityTypes::IdWolf: case EntityTypes::IdOcelot: {
            TamableAnimal* t = (TamableAnimal*)e;
            if (!t->isTame()) {
                if (type == EntityTypes::IdWolf) return sel && sel->id == ITEM_BONE && !((Wolf*)t)->isAngry() ? "Tame" : 0;
                return sel && sel->id == ITEM_FISH_RAW ? "Tame" : 0;
            }
            if (type == EntityTypes::IdWolf && sel && sel->id == ITEM_DYE_POWDER) return "Dye";
            if (!t->isFood(sel)) return t->isSitting() ? "Stand" : "Sit";
        }
        case EntityTypes::IdPig: case EntityTypes::IdSheep: case EntityTypes::IdCow: case EntityTypes::IdChicken: break;
        default: return l && !strcmp(l, "Ignite") ? l : 0;
    }
    Animal* a = (Animal*)e;
    if (sel && a->isFood(sel) && !a->isBaby() && a->getAge() == 0) return "Feed";
    static const char* const kVerb[] = { "Exit", "Ride", "Saddle", "Dye", "Shear", "Milk" };
    for (const char* k : kVerb) if (l && !strcmp(l, k)) return l;
    return 0;
}
#endif
