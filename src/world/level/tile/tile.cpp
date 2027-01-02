
#include "client/achievements.h"
#include "world/level/dimension.h"
#include "world/level/tile/huge_mushroom_tile.h"
#include "world/level/tile/mycel_tile.h"
#include "world/level/tile/waterlily_tile.h"
#include "world/level/tile/tile.h"
#include "world/item/armor_item.h"
#include "gpu/terrain_names.h"
#include "client/gui/strings.h"
#include "world/level/tile/material.h"
#include "world/level/tile/tiles.h"
#include "world/level/tile/tile_behavior.h"
#include "world/level/chunk/chunk.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/item/item.h"
#include "world/item/crafting/recipes.h"
#include "world/level/levelgen/Random.h"
#include "world/entity/player.h"
#include "world/entity/local_player.h"
#include "world/food/food_constants.h"
#include "world/entity/entity.h"
#include "world/entity/mob_factory.h"
#include "world/entity/arrow.h"
#include "world/entity/throwable.h"
#include "world/item/potion_item.h"
#include "world/entity/fireball.h"
#include "world/entity/boat.h"
#include "world/entity/minecart.h"
#include "world/entity/firework_rocket.h"
#include "world/entity/item_entity.h"
#include "world/item/bucket_item.h"
#include "world/level/tile/entity/hopper_tile_entity.h"
#include "world/level/tile/entity/comparator_tile_entity.h"
#include "world/level/tile/entity/piston_piece_entity.h"
#include "world/entity/mob_category.h"
#include "world/entity/entity_types.h"
#include "client/renderer/particle.h"
#include "world/level/weather.h"
#include "world/inventory/inventory.h"
#include "world/level/tile/heavy_tile.h"
#include "world/entity/falling_tile.h"

static inline float animRand() { return (float)rand() / (float)RAND_MAX; }

#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "world/level/tile/entity/brewing_stand_tile_entity.h"
#include "world/level/tile/entity/tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "world/level/tile/entity/music_tile_entity.h"
#include "world/level/tile/entity/record_player_tile_entity.h"
#include "net/net_game.h"
#include "world/level/tile/entity/tile_entity_factory.h"
#include "world/level/tile/portal_tile.h"
#include "world/level/tile/redstone_ore.h"
#include "world/level/tile/rail_tile.h"
#include "world/level/game_options.h"
#include "world/level/tile/fire.h"
#include "world/direction.h"
#include "client/gamemode/gamemode.h"
#include "world/entity/animal/golem.h"
#include <stdlib.h>
#include <math.h>

static void playDoorSound(int x, int y, int z, bool opened) {
    g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f,
                      opened ? "random.door_open" : "random.door_close",
                      1.0f, (rand() / (float)RAND_MAX) * 0.1f + 0.9f);
}

static int facingQuadrant(Player* p) {
    if (!p) return 0;
    float yaw = p->yRot;
    while (yaw < 0.0f)    yaw += 360.0f;
    while (yaw >= 360.0f) yaw -= 360.0f;
    return ((int)floorf(yaw * 4.0f / 360.0f + 0.5f)) & 3;
}

static int facingFromYaw(float yawDeg) {
    static const int kQuadrantFace[4] = { 2 , 5 , 3 , 4  };
    int q = ((int)floorf(yawDeg / 90.0f + 0.5f)) & 3;
    return kQuadrantFace[q];
}

Tile* Tile::tiles[256] = { 0 };
bool  Tile::callsOnPlace[256] = { false };
bool  Tile::isEntityTile[256] = { false };

const SoundType g_tileSounds[SOUND_TYPE_COUNT] = {
     { 0.0f,  0.0f, 0,              0,             0            },
     { 1.0f,  1.0f, "dig.stone",    "step.stone",  "dig.stone"  },
     { 1.0f,  1.0f, "dig.wood",     "step.wood",   "dig.wood"   },
     { 1.0f,  1.0f, "dig.gravel",   "step.gravel", "dig.gravel" },
     { 1.0f,  1.0f, "dig.grass",    "step.grass",  "dig.grass"  },
     { 1.0f,  1.5f, "dig.stone",    "step.stone",  "dig.stone"  },
     { 1.0f,  1.0f, "random.glass", "step.stone",  "step.stone" },
     { 1.0f,  1.0f, "dig.cloth",    "step.cloth",  "dig.cloth"  },
     { 1.0f,  1.0f, "dig.sand",     "step.sand",   "dig.sand"   },

     { 0.3f,  1.0f, "dig.stone",    0,             "random.anvil_land" },

     { 1.0f,  1.0f, "dig.snow",     "step.snow",   "dig.snow"   },
     { 1.0f,  1.0f, "dig.wood",     "step.ladder", "dig.wood"   },
};

int Tile::getTileAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
    float b[TILE_MAX_BOXES][6];
    int n = tileShapeBoxes(w, x, y, z, id, worldData(w, x, y, z), b);
    for (int i = 0; i < n; i++) {
        out[i].x0 = b[i][0]; out[i].y0 = b[i][1]; out[i].z0 = b[i][2];
        out[i].x1 = b[i][3]; out[i].y1 = b[i][4]; out[i].z1 = b[i][5];
    }
    return n;
}

int Tile::getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
    if (!solidPhys) return 0;
    return getTileAABB(w, x, y, z, out);
}

bool Tile::mayPlace(World* w, int x, int y, int z, int ) { return mayPlace(w, x, y, z); }
bool Tile::mayPlace(World* w, int x, int y, int z) {

    return isReplaceable(worldBlock(w, x, y, z));
}
bool Tile::canSurvive(World*, int, int, int) { return true; }
void Tile::entityInside(World*, int, int, int, Entity*) {}
void Tile::neighborChanged(World* w, int x, int y, int z) {
    if (canSurvive(w, x, y, z)) return;
    worldSpawnResources(w, x, y, z, id, worldData(w, x, y, z));
    worldSetBlockAndData(w, x, y, z, BLOCK_AIR, 0);
    worldNotifyNeighborsChanged(w, x, y, z);
}
void Tile::randomTick(World*, int, int, int) {}

int Tile::getPistonPushReaction() {
    const Material* m = material;
    if (m == &Material::portal || m == &Material::piston || m == &Material::heavyMetal) return PUSH_BLOCK;
    if (m == &Material::water || m == &Material::lava || m == &Material::leaves ||
        m == &Material::plant || m == &Material::replaceablePlant || m == &Material::fire ||
        m == &Material::decoration || m == &Material::topSnow || m == &Material::cactus ||
        m == &Material::vegetable || m == &Material::cake || m == &Material::web ||
        m == &Material::egg) return PUSH_DESTROY;
    if (id == BLOCK_BED || isDoor(id)) return PUSH_DESTROY;
    return PUSH_NORMAL;
}

Drop Tile::getResource(int) { return { (short)id, 1, 0 }; }

void Tile::playerDestroy(World* w, Player* player, int x, int y, int z, int data) {
    player->causeFoodExhaustion(FoodConstants::EXHAUSTION_MINE);
    const ItemInstance* held = player->inventory->getSelected();
    if (isSilkTouchable() && EnchantmentHelper::getEnchantmentLevel(Enchantment::UNTOUCHING, held) > 0) {
        ItemInstance item = getSilkTouchItemInstance(data);
        if (!item.isNull()) popResource(x, y, z, item);
    } else {
        int playerBonusLevel = EnchantmentHelper::getEnchantmentLevel(Enchantment::RESOURCE_BONUS, held);
        worldSpawnResources(w, x, y, z, (unsigned char)id, data, 1.0f, playerBonusLevel);

        if (id == BLOCK_ORE_EMERALD) achievementsOnEmeralds(1);
    }
}

bool Tile::isSilkTouchable() const { return cube && !isEntityTile[id]; }

ItemInstance Tile::getSilkTouchItemInstance(int data) {
    Item* item = Item::items[id];
    return ItemInstance((short)id, 1, (short)((item && item->isStackedByData()) ? data : 0));
}
bool Tile::isShearable(const ItemInstance*) const { return false; }

int Tile::getResourceCount(int data, Random&) { return getResource(data).count; }

static void dropItem(int x, int y, int z, short id, short aux, Random&) {
    Tile::popResource(x, y, z, ItemInstance(id, 1, aux));
}

void Tile::spawnResources(World* , int x, int y, int z, int data, Random& rng, float odds,
                          int playerBonusLevel) {
    Drop d = getResource(data);
    int count = (d.count <= 0) ? 0 : getResourceCountForLootBonus(playerBonusLevel, data, rng);
    for (int i = 0; i < count; i++) {
        if (odds < 1.0f && rng.nextFloat() > odds) continue;
        Drop di = getResourceWithBonus(data, rng, playerBonusLevel);
        if (di.id > 0) dropItem(x, y, z, di.id, di.aux, rng);
    }
}

void Tile::getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
    *tint = 0xFFFFFFFFu;
    *col = texCol(icon); *row = texRow(icon);
}

static inline void setTex(int tex, int* col, int* row) { *col = texCol(tex); *row = texRow(tex); }

struct BedTile : Tile { BedTile(unsigned char i) : Tile(i, Material::cloth, false) { shape = SHAPE_BED; cube = false; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        bool isHead = (data & 0x8) != 0;
        int dir = data & 3;
        if (f == F_DOWN) { setTex(TEX_wood, col, row); return; }
        if (f == F_TOP)  { setTex(isHead ? TEX_bed_head_top : TEX_bed_feet_top, col, row); return; }
        bool isOuterFace = false, isInnerFace = false;
        if (dir == 0) {
            if (f == F_FORWARD) { if (isHead) isOuterFace = true; else isInnerFace = true; }
            else if (f == F_BACK) { if (isHead) isInnerFace = true; else isOuterFace = true; }
        } else if (dir == 1) {
            if (f == F_LEFT) { if (isHead) isOuterFace = true; else isInnerFace = true; }
            else if (f == F_RIGHT) { if (isHead) isInnerFace = true; else isOuterFace = true; }
        } else if (dir == 2) {
            if (f == F_BACK) { if (isHead) isOuterFace = true; else isInnerFace = true; }
            else if (f == F_FORWARD) { if (isHead) isInnerFace = true; else isOuterFace = true; }
        } else {
            if (f == F_RIGHT) { if (isHead) isOuterFace = true; else isInnerFace = true; }
            else if (f == F_LEFT) { if (isHead) isInnerFace = true; else isOuterFace = true; }
        }
        if (isOuterFace)      setTex(isHead ? TEX_bed_head_end : TEX_bed_feet_end, col, row);
        else if (isInnerFace) setTex(TEX_bed_feet_end, col, row);
        else                  setTex(isHead ? TEX_bed_head_side : TEX_bed_feet_side, col, row);
    }

    Drop getResource(int data) { return (data & 8) ? Drop{ 0, 0, 0 } : Drop{ ITEM_BED_ITEM, 1, 0 }; }

    bool use(World* w, int x, int y, int z, Player* p) {
        if (!p) return true;
        int bx = x, by = y, bz = z;
        unsigned char bdata = worldData(w, bx, by, bz);
        if (!(bdata & 8)) {
            int dir = bdata & 3;
            bx += BED_HEAD_OFF[dir][0];
            bz += BED_HEAD_OFF[dir][1];
            if (worldBlock(w, bx, by, bz) != BLOCK_BED) return true;
            bdata = worldData(w, bx, by, bz);
        }

        if (!dimIsNatural()) {
            worldSetBlockAndData(w, bx, by, bz, BLOCK_AIR, 0);
            worldNotifyNeighborsChanged(w, bx, by, bz);
            const int dir = bdata & 3;
            bx += BED_HEAD_OFF[dir][0];
            bz += BED_HEAD_OFF[dir][1];
            if (worldBlock(w, bx, by, bz) == BLOCK_BED) {
                worldSetBlockAndData(w, bx, by, bz, BLOCK_AIR, 0);
                worldNotifyNeighborsChanged(w, bx, by, bz);
            }
            worldExplode(w, bx + 0.5f, by + 0.5f, bz + 0.5f, 5.0f, false, true);
            return true;
        }

        for (int i = 0; i < g_level.playerCount && (bdata & 4); i++) {
            const Player* q = (Player*)g_level.players[i];
            if (q != p && q->isSleeping() && q->bedX == bx && q->bedY == by && q->bedZ == bz) {
                guiChatMessage("This bed is occupied");
                return true;
            }
        }

        if ((bdata & 4) && !p->isSleeping())
            worldSetData(w, bx, by, bz, (unsigned char)(bdata & ~4));
        int r = p->startSleepInBed(bx, by, bz);
        if (r == Player::BED_OK)
            worldSetData(w, bx, by, bz, (unsigned char)(worldData(w, bx, by, bz) | 4));
        else if (r == Player::BED_NOT_POSSIBLE_NOW)
            guiChatMessage("You can only sleep at night");
        else if (r == Player::BED_NOT_SAFE)
            guiChatMessage("You may not rest now, there are monsters nearby");
        return true;
    }
    bool canSurvive(World* w, int x, int y, int z) { return supportCanSurvive(w, id, x, y, z, -1); }

};

struct CakeTile : Tile { CakeTile(unsigned char i) : Tile(i, Material::cake, false) { shape = SHAPE_CAKE; cube = false; }

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (f == F_TOP)                       setTex(TEX_cake_top, col, row);
        else if (f == F_DOWN)                 setTex(TEX_cake_bottom, col, row);
        else if (f == F_LEFT && (data & 7))   setTex(TEX_cake_inner, col, row);
        else                                  setTex(TEX_cake_side, col, row);
    }

    bool mayPlace(World* w, int x, int y, int z, int face) {
        return Tile::mayPlace(w, x, y, z) && face == F_TOP; }
    bool canSurvive(World* w, int x, int y, int z) { return supportCanSurvive(w, id, x, y, z, -1); }

    Drop getResource(int) { return { 0, 0, 0 }; }

    bool use(World* w, int x, int y, int z, Player* p) {
        if (!p) return true;
        if (!p->canEat(false)) return true;
        p->getFoodData()->eat(2, FoodConstants::FOOD_SATURATION_POOR);

        g_level.playSound(p, "random.burp", 0.5f,
                          (rand() / (float)RAND_MAX) * 0.1f + 0.9f);
        int d = (worldData(w, x, y, z) & 7) + 1;
        if (d <= 5) worldSetData(w, x, y, z, (unsigned char)d);
        else        worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
        worldRebuildAroundNow(w, x, y, z);
        return true;
    } };

struct FarmTile : Tile { FarmTile(unsigned char i) : Tile(i, Material::dirt, false) { randomTicks = true; cube = false; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (f == F_TOP) setTex(data > 0 ? TEX_farmland_wet : TEX_farmland_dry, col, row);
        else            setTex(TEX_dirt, col, row);
    }
    Drop getResource(int) { return { BLOCK_DIRT, 1, 0 }; }

    int getAABB(const World*, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        out[0] = { (float)x, (float)y, (float)z, x + 1.0f, y + 1.0f, z + 1.0f }; return 1; }
    void randomTick(World* w, int x, int y, int z) { tickFarmland(w, x, y, z); }

    void neighborChanged(World* w, int x, int y, int z) {
        Tile::neighborChanged(w, x, y, z);
        if (worldBlock(w, x, y, z) != BLOCK_FARMLAND) return;

        if (!materialOf(worldBlock(w, x, y + 1, z)).isSolid()) return;
        worldSetBlockAndData(w, x, y, z, BLOCK_DIRT, 0);
    }

    void fallOn(World* w, int x, int y, int z, Entity* e, float dist) {

        if ((rand() / (float)RAND_MAX) < (dist - 0.5f)) {

            if (!(e && e->isPlayer()) && !gameRule(RULE_MOB_GRIEFING)) return;
            worldSetBlockAndData(w, x, y, z, BLOCK_DIRT, 0);
            worldNotifyNeighborsChanged(w, x, y, z);
            worldRebuildAroundNow(w, x, y, z);
        }
    } };

struct TreeTile : Tile { TreeTile(unsigned char i) : Tile(i, Material::wood) {}
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[4] = { IDS_TILE_LOG_OAK, IDS_TILE_LOG_SPRUCE, IDS_TILE_LOG_BIRCH, IDS_TILE_LOG_JUNGLE };
        return k[data & LOG_TYPE_MASK]; }

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        bool rings;
        switch (data & LOG_AXIS_MASK) {
            case LOG_AXIS_X:    rings = (f == F_LEFT || f == F_RIGHT);   break;
            case LOG_AXIS_Z:    rings = (f == F_BACK || f == F_FORWARD); break;
            case LOG_AXIS_MASK: rings = false;                           break;
            default:            rings = (f == F_TOP  || f == F_DOWN);    break;
        }
        if (rings) { setTex(TEX_tree_top, col, row); return; }
        switch (data & LOG_TYPE_MASK) {
            case LOG_SPRUCE: setTex(TEX_tree_spruce, col, row); break;
            case LOG_BIRCH:  setTex(TEX_tree_birch,  col, row); break;
            case LOG_JUNGLE: setTex(TEX_tree_jungle, col, row); break;
            default:         setTex(TEX_tree_side,   col, row); break;
        }
    }
    Drop getResource(int data) { return { BLOCK_LOG, 1, (short)(data & LOG_TYPE_MASK) }; }

    ItemInstance getSilkTouchItemInstance(int data) { return ItemInstance(BLOCK_LOG, 1, (short)(data & LOG_TYPE_MASK)); }
    int getPlacedOnFaceDataValue(World*, int, int, int, int face,
                                 float, float, float, int itemValue) {
        int axis;
        switch (face) {
            case F_BACK: case F_FORWARD: axis = LOG_AXIS_Z; break;
            case F_LEFT: case F_RIGHT:   axis = LOG_AXIS_X; break;
            default:                     axis = LOG_AXIS_Y; break;
        }
        return (itemValue & LOG_TYPE_MASK) | axis;
    } };

struct HayBlockTile : Tile { HayBlockTile(unsigned char i) : Tile(i, Material::dirt) {}

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        bool ends;
        switch (data & LOG_AXIS_MASK) {
            case LOG_AXIS_X:    ends = (f == F_LEFT || f == F_RIGHT);   break;
            case LOG_AXIS_Z:    ends = (f == F_BACK || f == F_FORWARD); break;
            case LOG_AXIS_MASK: ends = false;                           break;
            default:            ends = (f == F_TOP  || f == F_DOWN);    break;
        }
        *col = ends ? 13 : 10; *row = 15;
    }
    int getPlacedOnFaceDataValue(World*, int, int, int, int face,
                                 float, float, float, int) {
        switch (face) {
            case F_BACK: case F_FORWARD: return LOG_AXIS_Z;
            case F_LEFT: case F_RIGHT:   return LOG_AXIS_X;
            default:                     return LOG_AXIS_Y;
        }
    } };

struct HalfSlabTile : Tile {
    bool fullSize;
    HalfSlabTile(unsigned char i, bool full, const Material& m) : Tile(i, m, full), fullSize(full) {
        if (!full) { shape = SHAPE_SLAB; cube = false; }
    }

    int getResourceCount(int, Random&) { return fullSize ? 2 : 1; }

    int getPlacedOnFaceDataValue(World*, int, int, int, int face,
                                 float, float clickY, float, int itemValue) {
        if (fullSize) return itemValue;
        bool upperHalf = (face == F_DOWN) || (face != F_TOP && clickY > 0.5f);
        return (itemValue & DSLAB_MAT_MASK) | (upperHalf ? SLAB_TOP_SLOT_BIT : 0);
    } };

struct StairTile : Tile {
    Tile* base; int basedata;
    StairTile(unsigned char i, Tile* b, int bd) : Tile(i, *b->material, false), base(b), basedata(bd) {
        shape = SHAPE_STAIRS; cube = false;
        setDestroyTime(b->destroySpeed);
        explosionResistance = b->explosionResistance;
        setSoundType(b->soundType);
    }

    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        base->getTexture((unsigned char)basedata, f, col, row, tint);
    }

    int getPlacedOnFaceDataValue(World*, int, int, int, int face, float, float clickY, float, int) {
        bool upperHalf = (face == F_DOWN) || (face != F_TOP && clickY > 0.5f);
        return upperHalf ? STAIR_UPSIDEDOWN_BIT : 0;
    }
    void setPlacedBy(World* w, int x, int y, int z, Player* p) {
        if (!p) return;
        static const int kQuadrantDir[4] = { 2, 1, 3, 0 };
        int q = ((int)floorf(p->yRot / 90.0f + 0.5f)) & 3;
        unsigned char d = worldData(w, x, y, z);
        worldSetData(w, x, y, z, (unsigned char)((d & ~STAIR_DIR_MASK) | kQuadrantDir[q]));
    } };

struct ThinFenceTile : Tile { ThinFenceTile(unsigned char i, const Material& m) : Tile(i, m, false) { shape = SHAPE_PANE; cube = false; }
    bool isSilkTouchable() const { return true; }

    Drop getResource(int) { return (id == BLOCK_IRON_BARS) ? Drop{ (short)id, 1, 0 } : Drop{ 0, 0, 0 }; }

    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        bool north = paneAttachsTo(id, worldBlock(w, x, y, z - 1));
        bool south = paneAttachsTo(id, worldBlock(w, x, y, z + 1));
        bool west  = paneAttachsTo(id, worldBlock(w, x - 1, y, z));
        bool east  = paneAttachsTo(id, worldBlock(w, x + 1, y, z));
        bool isolated = !north && !south && !west && !east;
        int num = 0;
        bool hasX = isolated || west || east || (!north && !south);
        if (hasX && num < 2) {
            float ax0 = (west && !east) ? (float)x : ((!west && east) ? x + 0.5f : (float)x);
            float ax1 = (west && !east) ? x + 0.5f : x + 1.0f;
            out[num].x0 = ax0; out[num].x1 = ax1;
            out[num].y0 = (float)y; out[num].y1 = y + 1.0f;
            out[num].z0 = z + 7.0f/16.0f; out[num].z1 = z + 9.0f/16.0f;
            num++;
        }
        bool hasZ = isolated || north || south || (!west && !east);
        if (hasZ && num < 2) {
            float az0 = (north && !south) ? (float)z : ((!north && south) ? z + 0.5f : (float)z);
            float az1 = (north && !south) ? z + 0.5f : z + 1.0f;
            out[num].x0 = x + 7.0f/16.0f; out[num].x1 = x + 9.0f/16.0f;
            out[num].y0 = (float)y; out[num].y1 = y + 1.0f;
            out[num].z0 = az0; out[num].z1 = az1;
            num++;
        }
        return num; } };

struct FenceTile : Tile { FenceTile(unsigned char i, const Material& m) : Tile(i, m, false) { shape = SHAPE_FENCE; cube = false; }

    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        bool fn = connectsFence(id, worldBlock(w, x, y, z - 1));
        bool fs = connectsFence(id, worldBlock(w, x, y, z + 1));
        bool fw = connectsFence(id, worldBlock(w, x - 1, y, z));
        bool fe = connectsFence(id, worldBlock(w, x + 1, y, z));
        out[0].x0 = fw ? (float)x : x + 6.0f/16.0f;
        out[0].x1 = fe ? x + 1.0f : x + 10.0f/16.0f;
        out[0].z0 = fn ? (float)z : z + 6.0f/16.0f;
        out[0].z1 = fs ? z + 1.0f : z + 10.0f/16.0f;
        out[0].y0 = (float)y; out[0].y1 = y + 1.5f;
        return 1; } };

struct WallTile : Tile {
    WallTile(unsigned char i, Tile* b) : Tile(i, *b->material, false) {
        shape = SHAPE_WALL; cube = false;
        setDestroyTime(b->destroySpeed);
        explosionResistance = b->explosionResistance / 3.0f;
        setSoundType(b->soundType);
    }
    unsigned short getDescriptionId(int data) const {
        return data == WALL_MOSSY ? IDS_TILE_COBBLESTONE_WALL_MOSSY : IDS_TILE_COBBLESTONE_WALL; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;

        setTex(data == WALL_MOSSY ? TEX_stoneMoss : TEX_stonebrick, col, row);
    }

    Drop getResource(int data) { return { (short)id, 1, (short)data }; }
    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        int n = getTileAABB(w, x, y, z, out);
        if (n > 0) out[0].y1 = y + 1.5f;
        return n; } };

struct DoorTile : Tile { DoorTile(unsigned char i, const Material& m) : Tile(i, m, false) { shape = SHAPE_DOOR; cube = false; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        bool upper = (data & 8) != 0 && f != F_TOP && f != F_DOWN;
        if (id == BLOCK_DOOR_IRON) setTex(upper ? TEX_doorIron_upper : TEX_doorIron_lower, col, row);
        else                       setTex(upper ? TEX_doorWood_upper : TEX_doorWood_lower, col, row);
    }

    Drop getResource(int data) {
        if (data & 8) return { 0, 0, 0 };
        return { (short)(id == BLOCK_DOOR_IRON ? ITEM_DOOR_IRON_ITEM : ITEM_DOOR_WOOD_ITEM), 1, 0 };
    }
    bool canSurvive(World* w, int x, int y, int z) { return supportCanSurvive(w, id, x, y, z, -1); }

    bool mayPlace(World* w, int x, int y, int z) {
        if (y >= WORLD_H - 1) return false;
        return isSolidPhys(worldBlock(w, x, y - 1, z))
            && Tile::mayPlace(w, x, y, z)
            && Tile::mayPlace(w, x, y + 1, z);
    }
    bool mayPlace(World* w, int x, int y, int z, int ) { return mayPlace(w, x, y, z); }

    bool use(World* w, int x, int y, int z, Player*) {

        if (id == BLOCK_DOOR_IRON) return true;
        unsigned char data = worldData(w, x, y, z);
        int lowerY = (data & 8) ? y - 1 : y;
        int upperY = (data & 8) ? y : y + 1;
        unsigned char lowerData = worldData(w, x, lowerY, z);
        worldSetBlockAndData(w, x, lowerY, z, worldBlock(w, x, lowerY, z), lowerData ^ 4);
        worldRebuildAroundNow(w, x, lowerY, z);
        worldRebuildAroundNow(w, x, upperY, z);
        playDoorSound(x, y, z, ((lowerData ^ 4) & 4) != 0);
        return true;
    }

    void setOpen(World* w, int x, int y, int z, bool shouldOpen) {
        unsigned char data = worldData(w, x, y, z);
        int lowerY = (data & 8) ? y - 1 : y;
        unsigned char lowerData = worldData(w, x, lowerY, z);
        if (((lowerData & 4) != 0) == shouldOpen) return;
        worldSetData(w, x, lowerY, z, lowerData ^ 4);
        worldRebuildAroundNow(w, x, lowerY, z);
        worldRebuildAroundNow(w, x, lowerY + 1, z);
        playDoorSound(x, y, z, shouldOpen);
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        Tile::neighborChanged(w, x, y, z);
        if (worldBlock(w, x, y, z) != id) return;
        unsigned char data = worldData(w, x, y, z);
        if ((data & 8) == 0) {
            bool signal = worldHasNeighborSignal(w, x, y, z) || worldHasNeighborSignal(w, x, y + 1, z);
            if ((signal || (type > 0 && Tile::tiles[type]->isSignalSource())) && type != id)
                setOpen(w, x, y, z, signal);
        } else if (type > 0 && type != id) {
            neighborChanged(w, x, y - 1, z, type);
        }
    } };

static unsigned char doorLowerData(World* w, int x, int y, int z) {
    unsigned char d = worldData(w, x, y, z);
    return (d & 8) ? worldData(w, x, y - 1, z) : d;
}
int  doorGetDir(World* w, int x, int y, int z) { return doorLowerData(w, x, y, z) & 3; }
bool doorIsOpen(World* w, int x, int y, int z) { return (doorLowerData(w, x, y, z) & 4) != 0; }
void doorSetOpen(World* w, int x, int y, int z, bool open) {
    unsigned char id = worldBlock(w, x, y, z);
    if (id != BLOCK_DOOR_WOOD && id != BLOCK_DOOR_IRON) return;
    ((DoorTile*)Tile::tiles[id])->setOpen(w, x, y, z, open);
}

struct TrapDoorTile : Tile { TrapDoorTile(unsigned char i, const Material& m) : Tile(i, m, false) { shape = SHAPE_TRAPDOOR; cube = false; }
    bool canSurvive(World* w, int x, int y, int z) { return supportCanSurvive(w, id, x, y, z, -1); }
    bool mayPlace(World* w, int x, int y, int z, int face) {

        if (face == F_TOP || face == F_DOWN) return false;
        if (!Tile::mayPlace(w, x, y, z)) return false;

        return supportCanSurvive(w, id, x, y, z,
                                 getPlacedOnFaceDataValue(w, x, y, z, face, 0.0f, 0.0f, 0.0f, 0));
    }

    bool use(World* w, int x, int y, int z, Player*) {
        unsigned char data = worldData(w, x, y, z);
        worldSetBlockAndData(w, x, y, z, id, data ^ 4);
        worldRebuildAroundNow(w, x, y, z);
        playDoorSound(x, y, z, ((data ^ 4) & 4) != 0);
        return true;
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        Tile::neighborChanged(w, x, y, z);
        if (worldBlock(w, x, y, z) != id) return;
        bool signal = worldHasNeighborSignal(w, x, y, z);
        if (signal || (type > 0 && Tile::tiles[type]->isSignalSource())) {
            unsigned char data = worldData(w, x, y, z);
            if (((data & 4) > 0) == signal) return;
            worldSetData(w, x, y, z, data ^ 4);
            worldRebuildAroundNow(w, x, y, z);
            playDoorSound(x, y, z, signal);
        }
    }

    int getPlacedOnFaceDataValue(World*, int, int, int, int face, float, float clickY, float, int) {
        const int upper = clickY > 0.5f ? 8 : 0;
        switch (face) { case F_BACK: return upper; case F_FORWARD: return 1 | upper;
                        case F_LEFT: return 2 | upper; case F_RIGHT: return 3 | upper; default: return 0; }
    } };

static inline bool isPoweredRail(unsigned char id) { return id == BLOCK_GOLDEN_RAIL || id == BLOCK_ACTIVATOR_RAIL; }
struct BaseRailTile : Tile { BaseRailTile(unsigned char i) : Tile(i, Material::decoration, false) { shape = SHAPE_RAIL; cube = false; solidPhys = false; }
    int getPistonPushReaction() { return PUSH_NORMAL; }

    int getAABB(const World*, int, int, int, BlockAABB[TILE_MAX_BOXES]) { return 0; }

    bool mayPlace(World* w, int x, int y, int z) {
        if (!Tile::mayPlace(w, x, y, z)) return false;
        return isTopSolidBlocking(w, x, y - 1, z);
    }
    bool canSurvive(World* w, int x, int y, int z) {
        if (!isTopSolidBlocking(w, x, y - 1, z)) return false;

        int dir = railDir(id, worldData(w, x, y, z));
        if (dir == 2) return isTopSolidBlocking(w, x + 1, y, z);
        if (dir == 3) return isTopSolidBlocking(w, x - 1, y, z);
        if (dir == 4) return isTopSolidBlocking(w, x, y, z - 1);
        if (dir == 5) return isTopSolidBlocking(w, x, y, z + 1);
        return true;
    }

    void onPlace(World* w, int x, int y, int z) {
        railUpdateDir(w, x, y, z, true);

        if (isPoweredRail(id) && worldBlock(w, x, y, z) == id) neighborChanged(w, x, y, z, id);
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        Tile::neighborChanged(w, x, y, z);
        if (worldBlock(w, x, y, z) != id) return;
        const int data = worldData(w, x, y, z);
        if (isPoweredRail(id)) {
            const int dir = data & 7;
            bool signal = worldHasNeighborSignal(w, x, y, z);
            signal = signal || findGoldenRailSignal(w, x, y, z, data, true, 0) ||
                     findGoldenRailSignal(w, x, y, z, data, false, 0);
            bool changed = false;
            if (signal && (data & 8) == 0)       { worldSetData(w, x, y, z, (unsigned char)(dir | 8)); changed = true; }
            else if (!signal && (data & 8) != 0) { worldSetData(w, x, y, z, (unsigned char)dir); changed = true; }
            if (changed) {
                worldRebuildAroundNow(w, x, y, z);

                worldUpdateNeighborsAt(w, x, y, z, id);
                worldUpdateNeighborsAt(w, x, y - 1, z, id);
                if (dir == 2 || dir == 3 || dir == 4 || dir == 5) worldUpdateNeighborsAt(w, x, y + 1, z, id);
            }
        } else if (type > 0 && Tile::tiles[type]->isSignalSource() && !railUsesDataBit(id)) {
            if (railCountPotentialConnections(w, x, y, z) == 3) railUpdateDir(w, x, y, z, false);
        }
    }

    bool findGoldenRailSignal(World* w, int x, int y, int z, int data, bool forward, int searchDepth) {
        if (searchDepth >= 8) return false;
        int dir = data & 7;
        bool checkBelow = true;
        switch (dir) {
            case 0: if (forward) z++; else z--; break;
            case 1: if (forward) x--; else x++; break;
            case 2: if (forward) x--; else { x++; y++; checkBelow = false; } dir = 1; break;
            case 3: if (forward) { x--; y++; checkBelow = false; } else x++; dir = 1; break;
            case 4: if (forward) z++; else { z--; y++; checkBelow = false; } dir = 0; break;
            case 5: if (forward) { z++; y++; checkBelow = false; } else z--; dir = 0; break;
        }
        if (isGoldenRailWithPower(w, x, y, z, forward, searchDepth, dir)) return true;
        if (checkBelow && isGoldenRailWithPower(w, x, y - 1, z, forward, searchDepth, dir)) return true;
        return false;
    }
    bool isGoldenRailWithPower(World* w, int x, int y, int z, bool forward, int searchDepth, int dir) {
        if (worldBlock(w, x, y, z) != id) return false;
        const int tileData = worldData(w, x, y, z);
        const int myDir = tileData & 7;
        if (dir == 1 && (myDir == 0 || myDir == 4 || myDir == 5)) return false;
        if (dir == 0 && (myDir == 1 || myDir == 2 || myDir == 3)) return false;
        if ((tileData & 8) != 0) {
            if (worldHasNeighborSignal(w, x, y, z)) return true;
            return findGoldenRailSignal(w, x, y, z, tileData, forward, searchDepth + 1);
        }
        return false;
    }
    Drop getResource(int) { return { (short)id, 1, 0 }; }
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (id == BLOCK_GOLDEN_RAIL) {

            setTex((data & 8) ? TEX_goldenRail_powered : TEX_goldenRail, col, row);
            return;
        }
        if (id == BLOCK_ACTIVATOR_RAIL) {
            setTex((data & 8) ? TEX_activatorRail_powered : TEX_activatorRail, col, row);
            return;
        }

        int dir = railDir(id, data);
        setTex(dir >= 6 ? TEX_rail_turn : TEX_rail, col, row);
    } };

struct LadderTile : Tile { LadderTile(unsigned char i) : Tile(i, Material::decoration, false) { shape = SHAPE_LADDER; cube = false; solidPhys = false; }

    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        unsigned char data = worldData(w, x, y, z);
        const float r = 2.0f / 16.0f;
        if (data == 2)      out[0] = { x + 0.0f,     y + 0.0f, z + 1.0f - r, x + 1.0f, y + 1.0f, z + 1.0f };
        else if (data == 3) out[0] = { x + 0.0f,     y + 0.0f, z + 0.0f,     x + 1.0f, y + 1.0f, z + r    };
        else if (data == 4) out[0] = { x + 1.0f - r, y + 0.0f, z + 0.0f,     x + 1.0f, y + 1.0f, z + 1.0f };
        else if (data == 5) out[0] = { x + 0.0f,     y + 0.0f, z + 0.0f,     x + r,    y + 1.0f, z + 1.0f };
        else return 0;
        return 1; }
    bool canSurvive(World* w, int x, int y, int z) { return supportCanSurvive(w, id, x, y, z, -1); }
    bool mayPlace(World* w, int x, int y, int z, int face) {

        if (face == F_TOP || face == F_DOWN) return false;
        if (!Tile::mayPlace(w, x, y, z)) return false;

        return supportCanSurvive(w, id, x, y, z,
                                 getPlacedOnFaceDataValue(w, x, y, z, face, 0.0f, 0.0f, 0.0f, 0));
    }

    int getPlacedOnFaceDataValue(World*, int, int, int, int face, float, float, float, int) {
        switch (face) { case F_BACK: return 2; case F_FORWARD: return 3;
                        case F_LEFT: return 4; case F_RIGHT: return 5; default: return 2; }
    } };

static void setDataUpdate(World* w, int x, int y, int z, unsigned char data) {
    worldSetData(w, x, y, z, data);
    worldNotifyNeighborsChanged(w, x, y, z);
}

static int lceFacing(int face) {
    switch (face) {
        case F_DOWN: return Facing::DOWN;   case F_TOP: return Facing::UP;
        case F_BACK: return Facing::NORTH;  case F_FORWARD: return Facing::SOUTH;
        case F_LEFT: return Facing::WEST;   default: return Facing::EAST;
    }
}

struct VineTile : Tile { VineTile(unsigned char i) : Tile(i, Material::replaceablePlant, false) { randomTicks = true; shape = SHAPE_VINE; cube = false; solidPhys = false; }

    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        setTex(TEX_vine, col, row); *tint = 0xFF18B548u;
    }

    bool mayPlace(World* w, int x, int y, int z, int face) {
        if (!Tile::mayPlace(w, x, y, z)) return false;
        switch (lceFacing(face)) {
            case Facing::UP:    return vineAcceptableNeighbor(worldBlock(w, x, y + 1, z));
            case Facing::NORTH: return vineAcceptableNeighbor(worldBlock(w, x, y, z + 1));
            case Facing::SOUTH: return vineAcceptableNeighbor(worldBlock(w, x, y, z - 1));
            case Facing::EAST:  return vineAcceptableNeighbor(worldBlock(w, x - 1, y, z));
            case Facing::WEST:  return vineAcceptableNeighbor(worldBlock(w, x + 1, y, z));
            default:            return false;
        }
    }

    int getPlacedOnFaceDataValue(World*, int, int, int, int face, float, float, float, int itemValue) {
        switch (lceFacing(face)) {
            case Facing::NORTH: return VINE_SOUTH;
            case Facing::SOUTH: return VINE_NORTH;
            case Facing::WEST:  return VINE_EAST;
            case Facing::EAST:  return VINE_WEST;
            default:            return itemValue;
        }
    }

    static bool updateSurvival(World* w, int x, int y, int z, unsigned char id) {
        int facings = worldData(w, x, y, z);
        int newFacings = facings;
        if (newFacings > 0) {
            for (int d = 0; d <= 3; d++) {
                int facing = 1 << d;
                if ((facings & facing) != 0 &&
                    !vineAcceptableNeighbor(worldBlock(w, x + Direction::STEP_X[d], y, z + Direction::STEP_Z[d]))) {

                    if (worldBlock(w, x, y + 1, z) != id || (worldData(w, x, y + 1, z) & facing) == 0)
                        newFacings &= ~facing;
                }
            }
        }
        if (newFacings == 0) {

            if (!vineAcceptableNeighbor(worldBlock(w, x, y + 1, z))) return false;
        }
        if (newFacings != facings) setDataUpdate(w, x, y, z, (unsigned char)newFacings);
        return true;
    }

    void neighborChanged(World* w, int x, int y, int z) {
        if (updateSurvival(w, x, y, z, id)) return;
        worldSpawnResources(w, x, y, z, id, worldData(w, x, y, z));
        worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
    }

    void randomTick(World* w, int x, int y, int z) {
        if (rand() % 4 != 0) return;

        int r = 4;
        int max = 5;
        bool noSideSpread = false;
        for (int xx = x - r; xx <= x + r && !noSideSpread; xx++)
            for (int zz = z - r; zz <= z + r && !noSideSpread; zz++)
                for (int yy = y - 1; yy <= y + 1; yy++)
                    if (worldBlock(w, xx, yy, zz) == id && --max <= 0) { noSideSpread = true; break; }

        int currentFacings = worldData(w, x, y, z);
        int testFacing = rand() % 6;
        int testDirection = Direction::FACING_DIRECTION[testFacing];

        if (testFacing == Facing::UP && y < (WORLD_H - 1) && worldBlock(w, x, y + 1, z) == BLOCK_AIR) {
            if (noSideSpread) return;

            int spawnFacings = (rand() % 16) & currentFacings;
            if (spawnFacings > 0) {
                for (int d = 0; d <= 3; d++)
                    if (!vineAcceptableNeighbor(worldBlock(w, x + Direction::STEP_X[d], y + 1, z + Direction::STEP_Z[d])))
                        spawnFacings &= ~(1 << d);
                if (spawnFacings > 0) worldSetTileUpdate(w, x, y + 1, z, id, (unsigned char)spawnFacings);
            }
        } else if (testFacing >= Facing::NORTH && testFacing <= Facing::EAST &&
                   (currentFacings & (1 << testDirection)) == 0) {
            if (noSideSpread) return;
            const int ex = x + Direction::STEP_X[testDirection], ez = z + Direction::STEP_Z[testDirection];
            unsigned char edgeTile = worldBlock(w, ex, y, ez);
            if (edgeTile == BLOCK_AIR) {

                int left = (testDirection + 1) & 3;
                int right = (testDirection + 3) & 3;

                if ((currentFacings & (1 << left)) != 0 &&
                    vineAcceptableNeighbor(worldBlock(w, ex + Direction::STEP_X[left], y, ez + Direction::STEP_Z[left]))) {
                    worldSetTileUpdate(w, ex, y, ez, id, (unsigned char)(1 << left));
                } else if ((currentFacings & (1 << right)) != 0 &&
                           vineAcceptableNeighbor(worldBlock(w, ex + Direction::STEP_X[right], y, ez + Direction::STEP_Z[right]))) {
                    worldSetTileUpdate(w, ex, y, ez, id, (unsigned char)(1 << right));
                }

                else if ((currentFacings & (1 << left)) != 0 &&
                         worldBlock(w, ex + Direction::STEP_X[left], y, ez + Direction::STEP_Z[left]) == BLOCK_AIR &&
                         vineAcceptableNeighbor(worldBlock(w, x + Direction::STEP_X[left], y, z + Direction::STEP_Z[left]))) {
                    worldSetTileUpdate(w, ex + Direction::STEP_X[left], y, ez + Direction::STEP_Z[left], id,
                                       (unsigned char)(1 << ((testDirection + 2) & 3)));
                } else if ((currentFacings & (1 << right)) != 0 &&
                           worldBlock(w, ex + Direction::STEP_X[right], y, ez + Direction::STEP_Z[right]) == BLOCK_AIR &&
                           vineAcceptableNeighbor(worldBlock(w, x + Direction::STEP_X[right], y, z + Direction::STEP_Z[right]))) {
                    worldSetTileUpdate(w, ex + Direction::STEP_X[right], y, ez + Direction::STEP_Z[right], id,
                                       (unsigned char)(1 << ((testDirection + 2) & 3)));
                }

                else if (vineAcceptableNeighbor(worldBlock(w, ex, y + 1, ez))) {
                    worldSetTileUpdate(w, ex, y, ez, id, 0);
                }
            } else if (isSolidPhys(edgeTile) && isCubeShaped(edgeTile)) {

                setDataUpdate(w, x, y, z, (unsigned char)(currentFacings | (1 << testDirection)));
            }
        }

        else if (y > 1) {
            unsigned char belowTile = worldBlock(w, x, y - 1, z);
            if (belowTile == BLOCK_AIR) {

                int spawnFacings = (rand() % 16) & currentFacings;
                if (spawnFacings > 0) worldSetTileUpdate(w, x, y - 1, z, id, (unsigned char)spawnFacings);
            } else if (belowTile == id) {
                int spawnFacings = (rand() % 16) & currentFacings;
                int belowData = worldData(w, x, y - 1, z);
                if (belowData != (belowData | spawnFacings))
                    setDataUpdate(w, x, y - 1, z, (unsigned char)(belowData | spawnFacings));
            }
        }
    }

    Drop getResource(int) { return { 0, 0, 0 }; }
    bool isShearable(const ItemInstance* held) const;
    void playerDestroy(World* w, Player* player, int x, int y, int z, int data);
};

struct CocoaTile : Tile { CocoaTile(unsigned char i) : Tile(i, Material::plant, false) { randomTicks = true; shape = SHAPE_COCOA; cube = false; }

    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        static const int kAge[3] = { TEX_cocoa_0, TEX_cocoa_1, TEX_cocoa_2 };
        int age = cocoaAge(data); if (age > 2) age = 2;
        setTex(kAge[age], col, row);
    }

    bool canSurvive(World* w, int x, int y, int z) {
        int dir = cocoaDir(worldData(w, x, y, z));
        x += Direction::STEP_X[dir];
        z += Direction::STEP_Z[dir];
        return worldBlock(w, x, y, z) == BLOCK_LOG && (worldData(w, x, y, z) & LOG_TYPE_MASK) == LOG_JUNGLE;
    }

    void randomTick(World* w, int x, int y, int z) {
        if (!canSurvive(w, x, y, z)) {
            worldSpawnResources(w, x, y, z, id, worldData(w, x, y, z));
            worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
        } else if (rand() % 5 == 0) {
            int data = worldData(w, x, y, z);
            int age = cocoaAge((unsigned char)data);
            if (age < 2) {
                age++;
                setDataUpdate(w, x, y, z, (unsigned char)((age << 2) | cocoaDir((unsigned char)data)));
            }
        }
    }

    bool onFertilized(World* w, int x, int y, int z) {
        setDataUpdate(w, x, y, z, (unsigned char)((2 << 2) | cocoaDir(worldData(w, x, y, z))));
        return true;
    }

    int getPlacedOnFaceDataValue(World*, int, int, int, int face, float, float, float, int) {
        int f = lceFacing(face);
        if (f == Facing::UP || f == Facing::DOWN) f = Facing::NORTH;
        return Direction::DIRECTION_OPPOSITE[Direction::FACING_DIRECTION[f]];
    }

    Drop getResource(int) { return { ITEM_DYE_POWDER, 1, DyePowderItem::BROWN }; }
    int getResourceCount(int data, Random&) { return cocoaAge((unsigned char)data) >= 2 ? 3 : 1; }
};

static ItemInstance flowerPotItemFromType(int type) {
    switch (type) {
        case POT_FLOWER_RED:        return ItemInstance(BLOCK_ROSE, 1, 0);
        case POT_FLOWER_YELLOW:     return ItemInstance(BLOCK_FLOWER, 1, 0);
        case POT_CACTUS:            return ItemInstance(BLOCK_CACTUS, 1, 0);
        case POT_MUSHROOM_BROWN:    return ItemInstance(BLOCK_MUSHROOM_BROWN, 1, 0);
        case POT_MUSHROOM_RED:      return ItemInstance(BLOCK_MUSHROOM_RED, 1, 0);
        case POT_DEAD_BUSH:         return ItemInstance(BLOCK_TALLGRASS, 1, TG_DEAD_SHRUB);
        case POT_SAPLING_DEFAULT:   return ItemInstance(BLOCK_SAPLING, 1, LEAF_OAK);
        case POT_SAPLING_BIRCH:     return ItemInstance(BLOCK_SAPLING, 1, LEAF_BIRCH);
        case POT_SAPLING_EVERGREEN: return ItemInstance(BLOCK_SAPLING, 1, LEAF_SPRUCE);
        case POT_SAPLING_JUNGLE:    return ItemInstance(BLOCK_SAPLING, 1, LEAF_JUNGLE);
        case POT_FERN:              return ItemInstance(BLOCK_TALLGRASS, 1, TG_FERN);
    }
    return ItemInstance();
}
static int flowerPotTypeFromItem(const ItemInstance* item) {
    const int id = item->id;
    if (id == BLOCK_ROSE) return POT_FLOWER_RED;
    if (id == BLOCK_FLOWER) return POT_FLOWER_YELLOW;
    if (id == BLOCK_CACTUS) return POT_CACTUS;
    if (id == BLOCK_MUSHROOM_BROWN) return POT_MUSHROOM_BROWN;
    if (id == BLOCK_MUSHROOM_RED) return POT_MUSHROOM_RED;
    if (id == BLOCK_TALLGRASS && item->data == TG_DEAD_SHRUB) return POT_DEAD_BUSH;
    if (id == BLOCK_SAPLING) {
        switch (item->data) {
            case LEAF_OAK:    return POT_SAPLING_DEFAULT;
            case LEAF_BIRCH:  return POT_SAPLING_BIRCH;
            case LEAF_SPRUCE: return POT_SAPLING_EVERGREEN;
            case LEAF_JUNGLE: return POT_SAPLING_JUNGLE;
        }
    }
    if (id == BLOCK_TALLGRASS && item->data == TG_FERN) return POT_FERN;
    return 0;
}

struct FlowerPotTile : Tile { FlowerPotTile(unsigned char i) : Tile(i, Material::decoration, false) { shape = SHAPE_FLOWER_POT; cube = false; }

    bool use(World* w, int x, int y, int z, Player* player) {
        if (!player) return false;
        ItemInstance* item = player->inventory->getSelected();
        if (!item || item->isNull()) return false;
        if (worldData(w, x, y, z) != 0) return false;
        int type = flowerPotTypeFromItem(item);
        if (type > 0) {
            setDataUpdate(w, x, y, z, (unsigned char)type);
            worldRebuildAroundNow(w, x, y, z);
            player->inventory->consumeSelected();
            return true;
        }
        return false;
    }

    bool mayPlace(World* w, int x, int y, int z) {
        return Tile::mayPlace(w, x, y, z) && isTopSolidBlocking(w, x, y - 1, z);
    }
    bool canSurvive(World* w, int x, int y, int z) { return isTopSolidBlocking(w, x, y - 1, z); }

    Drop getResource(int) { return { ITEM_FLOWER_POT, 1, 0 }; }
    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        Tile::spawnResources(w, x, y, z, data, rng, odds, playerBonusLevel);
        if (data > 0) {
            ItemInstance item = flowerPotItemFromType(data);
            if (!item.isNull()) popResource(x, y, z, item);
        }
    }
};

struct FenceGateTile : Tile { FenceGateTile(unsigned char i) : Tile(i, Material::wood, false) { shape = SHAPE_FENCEGATE; cube = false; }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        unsigned char data = worldData(w, x, y, z);
        bool signal = worldHasNeighborSignal(w, x, y, z);
        if (signal || (type > 0 && Tile::tiles[type]->isSignalSource()) || type == 0) {
            if (signal && !(data & 4)) {
                worldSetData(w, x, y, z, data | 4);
                worldRebuildAroundNow(w, x, y, z);
                playDoorSound(x, y, z, true);
            } else if (!signal && (data & 4)) {
                worldSetData(w, x, y, z, data & ~4);
                worldRebuildAroundNow(w, x, y, z);
                playDoorSound(x, y, z, false);
            }
        }
    }

    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        unsigned char data = worldData(w, x, y, z);
        bool open = (data & 4) != 0;
        if (open) return 0;
        int dir = data & 3;
        if (dir == 0 || dir == 2) {
            out[0].x0 = (float)x; out[0].x1 = x + 1.0f;
            out[0].y0 = (float)y; out[0].y1 = y + 1.5f;
            out[0].z0 = z + 6.0f/16.0f; out[0].z1 = z + 10.0f/16.0f;
        } else {
            out[0].x0 = x + 6.0f/16.0f; out[0].x1 = x + 10.0f/16.0f;
            out[0].y0 = (float)y; out[0].y1 = y + 1.5f;
            out[0].z0 = (float)z; out[0].z1 = z + 1.0f;
        }
        return 1; }

    bool use(World* w, int x, int y, int z, Player* placer) {
        unsigned char data = worldData(w, x, y, z);
        bool isOpen = (data & 4) != 0;
        if (isOpen) data = data & ~4;
        else {
            int pDir = facingQuadrant(placer);
            if ((data & 3) == ((pDir + 2) % 4)) data = (data & ~3) | pDir;
            data |= 4;
        }
        worldSetBlockAndData(w, x, y, z, id, data);
        worldRebuildAroundNow(w, x, y, z);
        playDoorSound(x, y, z, !isOpen);
        return true;
    }

    void setPlacedBy(World* w, int x, int y, int z, Player* p) {
        worldSetData(w, x, y, z, (unsigned char)facingQuadrant(p));
    } };

void chestShapeBox(const World* w, int gx, int y, int gz, float out[6]) {
    const float A = 1.0f / 16.0f, B = 15.0f / 16.0f, H = 14.0f / 16.0f;
    out[0] = A; out[1] = 0.0f; out[2] = A; out[3] = B; out[4] = H; out[5] = B;
    (void)w;
    TileEntity* te = g_level.getTileEntity(gx, y, gz);
    if (!te || te->type != TE_CHEST) return;
    ChestTileEntity* ce = (ChestTileEntity*)te;
    if (!ce->pair) return;
    int dx = ce->pair->x - gx, dz = ce->pair->z - gz;
    if      (dz < 0) out[2] = 0.0f;
    else if (dz > 0) out[5] = 1.0f;
    else if (dx < 0) out[0] = 0.0f;
    else if (dx > 0) out[3] = 1.0f;
}

static void spillContainer(Container* c, int x, int y, int z) {

    for (int i = 0; i < c->getContainerSize(); i++) {
        ItemInstance* it = c->getItem(i);
        if (it && !it->isNull()) Tile::spawnItemAt(x, y, z, *it);
    }
}

int Tile::getAnalogOutput(World*, int x, int y, int z) {
    if (!isEntityTile[id]) return -1;
    TileEntity* te = g_level.findTileEntity(x, y, z);
    if (!hopper::containerOf(te)) return -1;
    return hopper::openContainerOf(te) ? te->comparatorSignal() : 0;
}

struct EntityTile : Tile {
    EntityTile(unsigned char i, const Material& m, bool isSolidRender = true) : Tile(i, m, isSolidRender) {}

    void onPlace(World*, int x, int y, int z) {
        g_level.setTileEntity(x, y, z, TileEntityFactory::createTileEntity(getTileEntityType()));
    }
    void onRemove(World*, int x, int y, int z) { g_level.removeTileEntity(x, y, z); }
};

bool g_creativePlayerBreak = false;

struct SkullTile : EntityTile {
    explicit SkullTile(unsigned char i) : EntityTile(i, Material::decoration, false) {
        shape = SHAPE_SKULL;
        cube = false;
    }
    int getTileEntityType() { return TE_SKULL; }

    void spawnResources(World*, int, int, int, int, Random&, float, int) {}

    void onRemove(World* w, int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (!g_creativePlayerBreak && te && te->type == TE_SKULL)
            popResource(x, y, z, ItemInstance(ITEM_SKULL, 1, (short)((SkullTileEntity*)te)->getSkullType()));
        EntityTile::onRemove(w, x, y, z);
    }
};

struct RecordPlayerTile : EntityTile {
    explicit RecordPlayerTile(unsigned char i) : EntityTile(i, Material::wood) {}
    int getTileEntityType() { return TE_RECORD_PLAYER; }
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        setTex(f == F_TOP ? TEX_jukebox_top : TEX_musicBlock, col, row);
    }
    RecordPlayerTileEntity* rte(int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        return (te && te->type == TE_RECORD_PLAYER) ? (RecordPlayerTileEntity*)te : 0;
    }

    bool use(World* w, int x, int y, int z, Player*) {
        if (worldData(w, x, y, z) == 0) return false;
        dropRecording(w, x, y, z);
        if (g_netHost || g_netClient) netTileChanged(x, y, z);
        return true;
    }

    int getAnalogOutput(World*, int x, int y, int z) {
        RecordPlayerTileEntity* t = rte(x, y, z);
        return t && t->record ? t->record + 1 - ITEM_RECORD_13 : 0;
    }
    void setRecord(World* w, int x, int y, int z, int record) {
        RecordPlayerTileEntity* t = rte(x, y, z);
        if (!t) return;
        t->record = record;
        worldSetData(w, x, y, z, 1);
        if (ComparatorTileEntity::count) comparatorSourceChanged(w, x, y, z);
    }
    void dropRecording(World* w, int x, int y, int z) {
        RecordPlayerTileEntity* t = rte(x, y, z);
        if (!t) return;
        const int oldRecord = t->record;
        if (oldRecord == 0) return;
        guiPlayRecord(-1, x, y, z);
        t->record = 0;
        worldSetData(w, x, y, z, 0);
        if (ComparatorTileEntity::count) comparatorSourceChanged(w, x, y, z);
        Random& r = Entity::sharedRandom;
        const float s = 0.7f;
        const float xo = r.nextFloat() * s + (1 - s) * 0.5f;
        const float yo = r.nextFloat() * s + (1 - s) * 0.2f + 0.6f;
        const float zo = r.nextFloat() * s + (1 - s) * 0.5f;
        ItemEntity* item = new ItemEntity(&g_level, x + xo, y + yo, z + zo, ItemInstance((short)oldRecord, 1, 0));
        item->throwTime = 10;
        g_level.addEntity(item);
    }

    void onRemove(World* w, int x, int y, int z) {
        dropRecording(w, x, y, z);
        EntityTile::onRemove(w, x, y, z);
    }
};

bool recordPlayerInsert(World* w, int x, int y, int z, int recordId) {
    if (worldBlock(w, x, y, z) != BLOCK_JUKEBOX || worldData(w, x, y, z) != 0) return false;
    ((RecordPlayerTile*)Tile::tiles[BLOCK_JUKEBOX])->setRecord(w, x, y, z, recordId);
    if (g_netHost || g_netClient) netTileChanged(x, y, z);
    guiPlayRecord(recordId - ITEM_RECORD_13, x, y, z);
    achievementAward(ACH_MUSIC_TO_MY_EARS);
    return true;
}

void chestPairWithNeighbours(World* w, int x, int y, int z) {
    TileEntity* self = g_level.getTileEntity(x, y, z);
    if (!self || self->type != TE_CHEST) return;
    ChestTileEntity* ce = (ChestTileEntity*)self;

    static const int D[4][2] = { {-1,0}, {1,0}, {0,-1}, {0,1} };
    for (int k = 0; k < 4; k++) {
        int nx = x + D[k][0], nz = z + D[k][1];
        if (worldBlock(w, nx, y, nz) != worldBlock(w, x, y, z)) continue;
        TileEntity* t = g_level.getTileEntity(nx, y, nz);
        if (!t || t->type != TE_CHEST) continue;
        ChestTileEntity* other = (ChestTileEntity*)t;
        if (other->pair || !other->canPairWith(ce)) continue;
        other->pairWith(ce);
        ce->pairWith(other);
        break;
    }
}

void recalcLockDirAwayFromSolid(World* w, int x, int y, int z) {
    const bool n = isOpaque(worldBlock(w, x, y, z - 1)), s = isOpaque(worldBlock(w, x, y, z + 1));
    const bool we = isOpaque(worldBlock(w, x - 1, y, z)), e = isOpaque(worldBlock(w, x + 1, y, z));
    int lockDir = 3;
    if (n && !s) lockDir = 3;
    if (s && !n) lockDir = 2;
    if (we && !e) lockDir = 5;
    if (e && !we) lockDir = 4;
    worldSetData(w, x, y, z, (unsigned char)lockDir);
}

void chestRecalcLockDir(World* w, int x, int y, int z) {
    const unsigned char id = worldBlock(w, x, y, z);
    int n = worldBlock(w, x, y, z - 1);
    int s = worldBlock(w, x, y, z + 1);
    int we = worldBlock(w, x - 1, y, z);
    int e = worldBlock(w, x + 1, y, z);

    int lockDir = 4;
    if (n == id || s == id) {
        int w2 = worldBlock(w, x - 1, y, n == id ? z - 1 : z + 1);
        int e2 = worldBlock(w, x + 1, y, n == id ? z - 1 : z + 1);
        lockDir = 5;
        int otherDir = -1;
        if (n == id) otherDir = worldData(w, x, y, z - 1);
        else otherDir = worldData(w, x, y, z + 1);
        if (otherDir == 4) lockDir = 4;
        if ((isOpaque(we) || isOpaque(w2)) && !isOpaque(e) && !isOpaque(e2)) lockDir = 5;
        if ((isOpaque(e) || isOpaque(e2)) && !isOpaque(we) && !isOpaque(w2)) lockDir = 4;
    } else if (we == id || e == id) {
        int n2 = worldBlock(w, we == id ? x - 1 : x + 1, y, z - 1);
        int s2 = worldBlock(w, we == id ? x - 1 : x + 1, y, z + 1);
        lockDir = 3;
        int otherDir = -1;
        if (we == id) otherDir = worldData(w, x - 1, y, z);
        else otherDir = worldData(w, x + 1, y, z);
        if (otherDir == 2) lockDir = 2;
        if ((isOpaque(n) || isOpaque(n2)) && !isOpaque(s) && !isOpaque(s2)) lockDir = 3;
        if ((isOpaque(s) || isOpaque(s2)) && !isOpaque(n) && !isOpaque(n2)) lockDir = 2;
    } else {
        lockDir = 3;
        if (isOpaque(n) && !isOpaque(s)) lockDir = 3;
        if (isOpaque(s) && !isOpaque(n)) lockDir = 2;
        if (isOpaque(we) && !isOpaque(e)) lockDir = 5;
        if (isOpaque(e) && !isOpaque(we)) lockDir = 4;
    }
    worldSetData(w, x, y, z, (unsigned char)lockDir);
}

struct ChestTile : EntityTile { ChestTile(unsigned char i) : EntityTile(i, Material::wood, false) { shape = SHAPE_CHEST; cube = false; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; tileChest(data, f, col, row); }
    int getTileEntityType() { return TE_CHEST; }

    void onRemove(World* w, int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_CHEST) spillContainer(&((ChestTileEntity*)te)->container, x, y, z);
        EntityTile::onRemove(w, x, y, z);
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        EntityTile::neighborChanged(w, x, y, z, type);
        if (!HopperTileEntity::count && !ComparatorTileEntity::count) return;
        if (TileEntity* te = g_level.findTileEntity(x, y, z)) te->setChanged();
    }

    void onPlace(World* w, int x, int y, int z) {
        EntityTile::onPlace(w, x, y, z);
        chestRecalcLockDir(w, x, y, z);
        if (worldBlock(w, x, y, z - 1) == id) chestRecalcLockDir(w, x, y, z - 1);
        if (worldBlock(w, x, y, z + 1) == id) chestRecalcLockDir(w, x, y, z + 1);
        if (worldBlock(w, x - 1, y, z) == id) chestRecalcLockDir(w, x - 1, y, z);
        if (worldBlock(w, x + 1, y, z) == id) chestRecalcLockDir(w, x + 1, y, z);
        chestPairWithNeighbours(w, x, y, z);
    }

    void setPlacedBy(World* w, int x, int y, int z, Player* p) {
        if (!p) return;
        const int n = worldBlock(w, x, y, z - 1), s = worldBlock(w, x, y, z + 1);
        const int we = worldBlock(w, x - 1, y, z), e = worldBlock(w, x + 1, y, z);
        const int facing = facingFromYaw(p->yRot);
        if (n != id && s != id && we != id && e != id) {
            worldSetData(w, x, y, z, (unsigned char)facing);
        } else {
            if ((n == id || s == id) && (facing == 4 || facing == 5)) {
                if (n == id) worldSetData(w, x, y, z - 1, (unsigned char)facing);
                else worldSetData(w, x, y, z + 1, (unsigned char)facing);
                worldSetData(w, x, y, z, (unsigned char)facing);
            }
            if ((we == id || e == id) && (facing == 2 || facing == 3)) {
                if (we == id) worldSetData(w, x - 1, y, z, (unsigned char)facing);
                else worldSetData(w, x + 1, y, z, (unsigned char)facing);
                worldSetData(w, x, y, z, (unsigned char)facing);
            }
        }
        chestPairWithNeighbours(w, x, y, z);
    }

    bool use(World*, int x, int y, int z, Player*) {

        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_CHEST) {
            ChestTileEntity* ce = (ChestTileEntity*)te;

            if (ce->canOpen()) guiOpenContainer(ce->openStateOwner());
        }
        return true;
    } };

struct FurnaceTile : EntityTile { FurnaceTile(unsigned char i) : EntityTile(i, Material::stone) {}

    void animateTick(World* w, int x, int y, int z) {
        if (id == BLOCK_FURNACE_LIT) particlesFurnaceFire(x, y, z, worldData(w, x, y, z) & 7);
    }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; tileFurnace(data, f, id == BLOCK_FURNACE_LIT, col, row); }

    Drop getResource(int) { return { BLOCK_FURNACE, 1, 0 }; }
    int getTileEntityType() { return TE_FURNACE; }

    void onRemove(World* w, int x, int y, int z) {
        if (!g_furnaceNoDrop) {
            TileEntity* te = g_level.getTileEntity(x, y, z);
            if (te && te->type == TE_FURNACE) spillContainer((FurnaceTileEntity*)te, x, y, z);
        }
        EntityTile::onRemove(w, x, y, z);
    }

    void onPlace(World* w, int x, int y, int z) {
        EntityTile::onPlace(w, x, y, z);
        recalcLockDirAwayFromSolid(w, x, y, z);
    }

    void setPlacedBy(World* w, int x, int y, int z, Player* p) {
        if (p) worldSetData(w, x, y, z, (unsigned char)facingFromYaw(p->yRot));
    }

    bool use(World*, int x, int y, int z, Player*) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_FURNACE) guiOpenFurnace((FurnaceTileEntity*)te);
        return true;
    } };

struct CauldronTile : Tile {
    CauldronTile(unsigned char i) : Tile(i, Material::metal, false) { shape = SHAPE_CAULDRON; cube = false; }
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        setTex(f == F_TOP ? TEX_cauldron_top : f == F_DOWN ? TEX_cauldron_bottom : TEX_cauldron_side, col, row);
    }
    int getAABB(const World*, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        const float t = 2.0f / 16.0f;
        const float B[5][6] = {
            { 0, 0, 0, 1, 5.0f / 16.0f, 1 },
            { 0, 0, 0, t, 1, 1 }, { 0, 0, 0, 1, 1, t },
            { 1 - t, 0, 0, 1, 1, 1 }, { 0, 0, 1 - t, 1, 1, 1 },
        };
        for (int i = 0; i < 5; i++) {
            out[i].x0 = x + B[i][0]; out[i].y0 = y + B[i][1]; out[i].z0 = z + B[i][2];
            out[i].x1 = x + B[i][3]; out[i].y1 = y + B[i][4]; out[i].z1 = z + B[i][5];
        }
        return 5;
    }
    int getAnalogOutput(World* w, int x, int y, int z) { return worldData(w, x, y, z); }
    static void setLevel(World* w, int x, int y, int z, unsigned char level) {
        worldSetData(w, x, y, z, level);
        if (ComparatorTileEntity::count) comparatorSourceChanged(w, x, y, z);
    }

    bool use(World* w, int x, int y, int z, Player* player) {
        if (!player) return true;
        ItemInstance* item = player->inventory->getSelected();
        if (!item || item->isNull()) return true;
        const int currentData = worldData(w, x, y, z);
        const bool instabuild = player->inventory->isCreative();
        if (item->id == ITEM_BUCKET && isWaterId((unsigned char)item->data)) {
            if (currentData < 3) {
                if (!instabuild) *item = ItemInstance(ITEM_BUCKET, 1, 0);
                setLevel(w, x, y, z, 3);
            }
            return true;
        }
        if (item->id == ITEM_GLASS_BOTTLE) {
            if (currentData > 0) {
                ItemInstance potion(ITEM_POTION, 1, 0);
                if (!player->inventory->add(potion)) Tile::spawnItemAt(x, y + 1, z, potion);

                if (!instabuild) player->inventory->consumeSelected();
                setLevel(w, x, y, z, (unsigned char)(currentData - 1));
            }
        } else if (currentData > 0) {
            ArmorItem* armor = ArmorItem::asArmor(*item);
            if (armor && armor->isCloth()) {
                ArmorItem::clearColor(*item);
                setLevel(w, x, y, z, (unsigned char)(currentData - 1));
                return true;
            }
        }
        return true;
    }

    void handleRain(World* w, int x, int y, int z) {
        if (rand() % 20 != 1) return;
        int data = worldData(w, x, y, z);
        if (data < 3) setLevel(w, x, y, z, (unsigned char)(data + 1));
    }
    Drop getResource(int) { return { ITEM_CAULDRON, 1, 0 }; }
};

struct BrewingStandTile : EntityTile {
    BrewingStandTile(unsigned char i) : EntityTile(i, Material::metal, false) { shape = SHAPE_BREWING_STAND; cube = false; }

    void animateTick(World*, int x, int y, int z) {
        particlesSmoke(x + 0.4f + animRand() * 0.2f, y + 0.7f + animRand() * 0.3f, z + 0.4f + animRand() * 0.2f);
    }
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(TEX_brewingStand, col, row);
    }
    int getTileEntityType() { return TE_BREWING_STAND; }
    int getAABB(const World*, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        out[0].x0 = x + 7.0f / 16; out[0].y0 = (float)y; out[0].z0 = z + 7.0f / 16;
        out[0].x1 = x + 9.0f / 16; out[0].y1 = y + 14.0f / 16; out[0].z1 = z + 9.0f / 16;
        out[1].x0 = (float)x; out[1].y0 = (float)y; out[1].z0 = (float)z;
        out[1].x1 = x + 1.0f; out[1].y1 = y + 2.0f / 16; out[1].z1 = z + 1.0f;
        return 2;
    }

    bool use(World*, int x, int y, int z, Player*) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_BREWING_STAND) guiOpenBrewingStand((BrewingStandTileEntity*)te);
        return true;
    }

    void onRemove(World* w, int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_BREWING_STAND) spillContainer((BrewingStandTileEntity*)te, x, y, z);
        EntityTile::onRemove(w, x, y, z);
    }
    Drop getResource(int) { return { ITEM_BREWING_STAND, 1, 0 }; }
};

struct EnchantmentTableTile : EntityTile {
    EnchantmentTableTile(unsigned char i) : EntityTile(i, Material::stone, false) {
        shape = SHAPE_ENCHANT_TABLE; cube = false; lightBlock = 0;
    }
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        setTex(f == F_DOWN ? TEX_enchantment_bottom : f == F_TOP ? TEX_enchantment_top : TEX_enchantment_side, col, row);
    }
    int getTileEntityType() { return TE_ENCHANTMENT_TABLE; }
    int getAABB(const World*, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        out[0].x0 = (float)x; out[0].y0 = (float)y; out[0].z0 = (float)z;
        out[0].x1 = x + 1.0f; out[0].y1 = y + 12.0f / 16; out[0].z1 = z + 1.0f;
        return 1;
    }

    void animateTick(World* w, int x, int y, int z) {
        for (int xx = x - 2; xx <= x + 2; xx++) {
            for (int zz = z - 2; zz <= z + 2; zz++) {
                if (xx > x - 2 && xx < x + 2 && zz == z - 1) zz = z + 2;
                if (rand() % 16 != 0) continue;
                for (int yy = y; yy <= y + 1; yy++) {
                    if (worldBlock(w, xx, yy, zz) == BLOCK_BOOKSHELF) {
                        if (worldBlock(w, (xx - x) / 2 + x, yy, (zz - z) / 2 + z) != BLOCK_AIR) break;
                        particlesEnchantmentTable(x + 0.5f, y + 2.0f, z + 0.5f,
                                                  xx - x + animRand() - 0.5f, yy - y - animRand() - 1,
                                                  zz - z + animRand() - 0.5f);
                    }
                }
            }
        }
    }

    bool use(World*, int x, int y, int z, Player*) { guiOpenEnchanting(x, y, z); return true; }
};

struct AnvilTile : HeavyTile {
    AnvilTile(unsigned char i) : HeavyTile(i, Material::heavyMetal, false) {
        shape = SHAPE_ANVIL; cube = false; lightBlock = 0;
    }

    unsigned short getDescriptionId(int aux) const {
        static const unsigned short k[3] = { IDS_TILE_ANVIL_INTACT, IDS_TILE_ANVIL_SLIGHTLYDAMAGED, IDS_TILE_ANVIL_VERYDAMAGED };
        return k[(aux < 0 ? 0 : aux) % 3];
    }

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (f == F_TOP) {
            static const int top[3] = { TEX_anvil_top, TEX_anvil_top_damaged_1, TEX_anvil_top_damaged_2 };
            setTex(top[((data >> 2) & 3) % 3], col, row);
        } else {
            setTex(TEX_anvil_base, col, row);
        }
    }

    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        const int dir = worldData((World*)w, x, y, z) & 3;
        const float e = 2 / 16.0f;
        if (dir == 3 || dir == 1) {
            out[0].x0 = (float)x; out[0].z0 = z + e; out[0].x1 = x + 1.0f; out[0].z1 = z + 1 - e;
        } else {
            out[0].x0 = x + e; out[0].z0 = (float)z; out[0].x1 = x + 1 - e; out[0].z1 = z + 1.0f;
        }
        out[0].y0 = (float)y; out[0].y1 = y + 1.0f;
        return 1;
    }

    int getPlacedOnFaceDataValue(World*, int, int, int, int, float, float, float, int itemValue) {
        return itemValue << 2;
    }

    void setPlacedBy(World* w, int x, int y, int z, Player* by) {
        if (!by) return;
        int dir = (Mth::floor(by->yRot * 4 / 360 + 0.5f)) & 3;
        int dmg = worldData(w, x, y, z) >> 2;
        dir = (dir + 1) % 4;
        static const int face[4] = { 2, 3, 0, 1 };
        worldSetData(w, x, y, z, (unsigned char)(face[dir] | (dmg << 2)));
    }

    bool use(World*, int x, int y, int z, Player*) { guiOpenRepairing(x, y, z); return true; }

    Drop getResource(int data) { return { (short)id, 1, (short)(data >> 2) }; }

    void falling(FallingTile* entity);
    void onLand(World* w, int x, int y, int z, int data);
};

struct WorkbenchTile : Tile { WorkbenchTile(unsigned char i) : Tile(i, Material::wood) {}
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; tileCraftingTable(data, f, col, row); }
    bool use(World*, int x, int y, int z, Player*) {
        guiOpenCrafting(x, y, z);
        return true;
    } };

struct MobSpawnerTile : EntityTile { MobSpawnerTile(unsigned char i) : EntityTile(i, Material::stone, false) {}
    Drop getResource(int) { return { 0, 0, 0 }; }

    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        Tile::spawnResources(w, x, y, z, data, rng, odds, playerBonusLevel);
        popExperience(x, y, z, 15 + rng.nextInt(15) + rng.nextInt(15));
    }
    int getTileEntityType() { return TE_MOB_SPAWNER; } };

struct RedStoneOreTile : Tile { RedStoneOreTile(unsigned char i) : Tile(i, Material::stone) {}

    void animateTick(World* w, int x, int y, int z) { if (id == BLOCK_ORE_REDSTONE_LIT) particlesRedstonePoof(w, x, y, z); }

    Drop getResource(int) { return { ITEM_REDSTONE, 1, 0 }; }
    int  getResourceCount(int, Random& rng) { return 4 + rng.nextInt(2); }

    int  getResourceCountForLootBonus(int bonusLevel, int data, Random& rng) {
        return getResourceCount(data, rng) + rng.nextInt(bonusLevel + 1);
    }

    ItemInstance getSilkTouchItemInstance(int) { return ItemInstance(BLOCK_ORE_REDSTONE, 1, 0); }

    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        Tile::spawnResources(w, x, y, z, data, rng, odds, playerBonusLevel);
        popExperience(x, y, z, 1 + rng.nextInt(5));
    }
    bool use(World* w, int x, int y, int z, Player*) { redstoneOreInteract(w, x, y, z); return false; }
    void attack(World* w, int x, int y, int z, Player*) { redstoneOreInteract(w, x, y, z); } };

struct FireTile : Tile { FireTile(unsigned char i) : Tile(i, Material::fire, false) { shape = SHAPE_FIRE; cube = false; solidPhys = false; }
    bool mayPlace(World* w, int x, int y, int z, int) { return fireMayPlace(w, x, y, z); }
    bool mayPlace(World* w, int x, int y, int z)      { return fireMayPlace(w, x, y, z); }
    void neighborChanged(World* w, int x, int y, int z) { fireNeighborChanged(w, x, y, z); }
    Drop getResource(int) { Drop d = { 0, 0, 0 }; return d; } };

struct HellSandTile : Tile { HellSandTile(unsigned char i) : Tile(i, Material::sand) {}
    int getAABB(const World*, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        const float r = 2.0f / 16.0f;
        out[0].x0 = (float)x; out[0].x1 = x + 1.0f;
        out[0].y0 = (float)y; out[0].y1 = y + 1.0f - r;
        out[0].z0 = (float)z; out[0].z1 = z + 1.0f;
        return 1; }
    void entityInside(World*, int, int, int, Entity* e) {
        if (e) { e->xd *= 0.4f; e->zd *= 0.4f; } } };

struct WebTile : Tile { WebTile(unsigned char i) : Tile(i, Material::web, false) { shape = SHAPE_CROSS; cube = false; solidPhys = false; }
    bool isSilkTouchable() const { return true; }

    Drop getResource(int) { return Drop{ ITEM_STRING, 1, 0 }; }
    void entityInside(World*, int, int, int, Entity* e) { if (e) e->makeStuckInWeb(); } };

struct SupportTile : Tile { SupportTile(unsigned char i, const Material& m, bool isSolidRender = true) : Tile(i, m, isSolidRender) {}
    bool canSurvive(World* w, int x, int y, int z) { return supportCanSurvive(w, id, x, y, z, -1); }
    bool mayPlace(World* w, int x, int y, int z, int face) {

        if (!Tile::mayPlace(w, x, y, z)) return false;

        return supportCanSurvive(w, id, x, y, z,
                                 getPlacedOnFaceDataValue(w, x, y, z, face, 0.0f, 0.0f, 0.0f, 0));
    } };

struct SignTile : SupportTile { SignTile(unsigned char i) : SupportTile(i, Material::wood, false) { shape = SHAPE_SIGN; cube = false; solidPhys = false; }
    Drop getResource(int) { return { ITEM_SIGN, 1, 0 }; }
    int getTileEntityType() { return TE_SIGN; }
    void onPlace(World*, int x, int y, int z) {
        g_level.setTileEntity(x, y, z, TileEntityFactory::createTileEntity(TE_SIGN));
    }
    void onRemove(World*, int x, int y, int z) { g_level.removeTileEntity(x, y, z); }
    bool use(World* w, int x, int y, int z, Player* p) {
        if (p && p->inventory->getSelected() && !p->inventory->getSelected()->isNull())
            return false;
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_SIGN) { guiOpenSignEditor((SignTileEntity*)te); return true; }
        return false;
    } };

struct TorchTile : SupportTile { TorchTile(unsigned char i) : SupportTile(i, Material::decoration, false) { shape = SHAPE_TORCH; cube = false; solidPhys = false; }

    void animateTick(World* w, int x, int y, int z) { particlesTorchAnimate(w, x, y, z, worldData(w, x, y, z)); }
    int getPlacedOnFaceDataValue(World*, int, int, int, int face, float, float, float, int) {
        switch (face) { case F_TOP: return 5; case F_LEFT: return 2; case F_RIGHT: return 1;
                        case F_BACK: return 4; case F_FORWARD: return 3; default: return 5; }
    }

    static bool anySupport(World* w, unsigned char id, int x, int y, int z, int* first) {
        for (int d = 1; d <= 5; d++)
            if (supportCanSurvive(w, id, x, y, z, d)) { if (first) *first = d; return true; }
        return false;
    }
    void onPlace(World* w, int x, int y, int z) {
        int d;
        if (worldData(w, x, y, z) == 0 && anySupport(w, id, x, y, z, &d)) worldSetData(w, x, y, z, (unsigned char)d);

        if (!anySupport(w, id, x, y, z, 0)) {
            worldSpawnResources(w, x, y, z, id, worldData(w, x, y, z));
            worldSetBlockAndData(w, x, y, z, BLOCK_AIR, 0);
        }
    } };

struct GrassTile : Tile { GrassTile(unsigned char i) : Tile(i, Material::grass) { randomTicks = true; }

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (f == F_TOP)       { setTex(TEX_grass_top, col, row); *tint = 0xFF6BBD7Cu; }
        else if (f == F_DOWN)   setTex(TEX_dirt, col, row);
        else                    setTex(TEX_grass_side, col, row);
    }
    Drop getResource(int) { return { BLOCK_DIRT, 1, 0 }; }

    bool shouldTileTick(World* w, int x, int y, int z) {
        const int l = lightRawAt(w, x, y + 1, z);
        return (l < 4 && lightOpacity(worldBlock(w, x, y + 1, z)) > 2) || l >= 9;
    }

    void randomTick(World* w, int x, int y, int z) {
        const int lightAbove = lightRawAt(w, x, y + 1, z);
        if (lightAbove < 4 && lightOpacity(worldBlock(w, x, y + 1, z)) > 2) {
            worldSetBlockAndData(w, x, y, z, BLOCK_DIRT, 0);
            worldNotifyNeighborsChanged(w, x, y, z);
        } else if (lightAbove >= 9) {
            for (int i = 0; i < 4; i++) {
                const int xt = x + (rand() % 3) - 1, yt = y + (rand() % 5) - 3, zt = z + (rand() % 3) - 1;
                if (worldBlock(w, xt, yt, zt) == BLOCK_DIRT &&
                    lightRawAt(w, xt, yt + 1, zt) >= 4 && lightOpacity(worldBlock(w, xt, yt + 1, zt)) <= 2) {
                    worldSetBlockAndData(w, xt, yt, zt, BLOCK_GRASS, 0);
                    worldNotifyNeighborsChanged(w, xt, yt, zt);
                }
            }
        } }

    bool onFertilized(World* w, int x, int y, int z) {
        bonemealGrass(w, x, y, z); return true; } };

static bool shearsHeld(const ItemInstance* held) {
    return held && !held->isNull() && held->id == ITEM_SHEARS;
}

static bool shearPopSelf(unsigned char id, short aux, Player* player, int x, int y, int z) {
    if (!shearsHeld(player->inventory->getSelected())) return false;

    Tile::popResource(x, y, z, ItemInstance(id, 1, aux));
    return true;
}

bool VineTile::isShearable(const ItemInstance* held) const { return shearsHeld(held); }
void VineTile::playerDestroy(World* w, Player* player, int x, int y, int z, int data) {
    if (shearPopSelf(id, 0, player, x, y, z)) return;
    Tile::playerDestroy(w, player, x, y, z, data);
}

struct LeafTile : Tile { LeafTile(unsigned char i) : Tile(i, Material::leaves, false) { randomTicks = true; }

    bool shouldTileTick(World* w, int x, int y, int z) { return (worldData(w, x, y, z) & LEAF_UPDATE_BIT) != 0; }

    void animateTick(World* w, int x, int y, int z) {
        if (weatherIsRainingAt(w, x, y + 1, z) && !isTopSolidBlocking(w, x, y - 1, z) && rand() % 15 == 1)
            particlesDripWater(x + (float)rand() / RAND_MAX, y - 0.05f, z + (float)rand() / RAND_MAX);
    }
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[4] = { IDS_TILE_LEAVES_OAK, IDS_TILE_LEAVES_SPRUCE, IDS_TILE_LEAVES_BIRCH, IDS_TILE_LEAVES_JUNGLE };
        return k[data & LEAF_TYPE_MASK]; }

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        switch (data & LEAF_TYPE_MASK) {
            case LEAF_SPRUCE: setTex(TEX_leaves_spruce, col, row); *tint = 0xFF619961u; break;
            case LEAF_BIRCH:  setTex(TEX_leaves,        col, row); *tint = 0xFF55A780u; break;
            case LEAF_JUNGLE: setTex(TEX_leaves_jungle, col, row); *tint = 0xFF05BC29u; break;
            default:          setTex(TEX_leaves,        col, row); *tint = 0xFF18B548u; break;
        }
    }

    Drop getResource(int data) { return { BLOCK_SAPLING, 1, (short)(data & 3) }; }
    int  getResourceCount(int data, Random& rng) {
        return (rng.nextInt((data & LEAF_TYPE_MASK) == LEAF_JUNGLE ? 40 : 20) == 0) ? 1 : 0;
    }

    void spawnResources(World*, int x, int y, int z, int data, Random& rng, float, int) {
        Drop ld = getResource(data);
        if (getResourceCount(data, rng) > 0) popResource(x, y, z, ItemInstance(ld.id, 1, ld.aux));
        if ((data & 3) == 0 && rng.nextInt(200) == 0) popResource(x, y, z, ItemInstance(ITEM_APPLE, 1, 0));
    }

    bool isShearable(const ItemInstance* held) const { return shearsHeld(held); }
    void playerDestroy(World* w, Player* player, int x, int y, int z, int data) {
        if (shearPopSelf(id, (short)(data & LEAF_TYPE_MASK), player, x, y, z)) return;
        Tile::playerDestroy(w, player, x, y, z, data);
    }

    ItemInstance getSilkTouchItemInstance(int data) { return ItemInstance((short)id, 1, (short)(data & LEAF_TYPE_MASK)); }

    void setPlacedBy(World* w, int x, int y, int z, Player* p) {
        if (p) worldSetData(w, x, y, z, (unsigned char)(worldData(w, x, y, z) | LEAF_PERSISTENT_BIT));
    }
    void randomTick(World* w, int x, int y, int z) { leafDecayTick(w, x, y, z); } };

struct GrowerTile : Tile { GrowerTile(unsigned char i, const Material& m) : Tile(i, m, false) { randomTicks = true; cube = false; solidPhys = false; }
    virtual void grow(World* w, int x, int y, int z) = 0;
    void randomTick(World* w, int x, int y, int z) {

        if (!canSurvive(w, x, y, z)) {
            worldSpawnResources(w, x, y, z, id, worldData(w, x, y, z));
            worldSetBlockAndData(w, x, y, z, BLOCK_AIR, 0);
            worldNotifyNeighborsChanged(w, x, y, z);
            return;
        }
        grow(w, x, y, z); } };

struct BushTile : GrowerTile { BushTile(unsigned char i, const Material& m = Material::plant) : GrowerTile(i, m) { shape = SHAPE_CROSS; }

    virtual bool mayPlaceOn(unsigned char below, int ) const {
        return below == BLOCK_GRASS || below == BLOCK_DIRT || below == BLOCK_FARMLAND;
    }

    bool isShearable(const ItemInstance* held) const {
        return id == BLOCK_TALLGRASS && shearsHeld(held);
    }
    void playerDestroy(World* w, Player* player, int x, int y, int z, int data) {
        if (id == BLOCK_TALLGRASS && shearPopSelf(id, (short)data, player, x, y, z)) return;
        Tile::playerDestroy(w, player, x, y, z, data);
    }
    bool canSurvive(World* w, int x, int y, int z) { return bushFamilyCanSurvive(w, id, x, y, z); }

    bool mayPlace(World* w, int x, int y, int z) {
        if (!Tile::mayPlace(w, x, y, z)) return false;

        return bushMayPlaceOn(w, id, -1, x, y, z);
    }
    void grow(World* w, int x, int y, int z) {
        if (isCropTile(id))                 cropTick(w, x, y, z);
        else if (isStemTile(id))            stemTick(w, x, y, z, id);
        else if (id == BLOCK_SAPLING)       saplingTick(w, x, y, z);
         }

    bool onFertilized(World* w, int x, int y, int z) {
        if (id == BLOCK_SAPLING) {
            saplingGrow(w, x, y, z);
            worldUpdateLights(w);

            worldRebuildAroundNow(w, x, y, z);
            return true;
        }
        if (isCropTile(id) || isStemTile(id)) {
            int age = worldData(w, x, y, z) + 2 + rand() % 3;
            if (age >= 7) age = 7;
            worldSetData(w, x, y, z, (unsigned char)age);
            return true;
        }
        return false; }

    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        const bool stem = (id == BLOCK_MELON_STEM || id == BLOCK_PUMPKIN_STEM);
        Tile::spawnResources(w, x, y, z, data, rng, odds, stem ? playerBonusLevel : 0);
        short seed = (id == BLOCK_WHEAT)        ? ITEM_SEEDS_WHEAT
                   : (id == BLOCK_MELON_STEM)   ? ITEM_SEEDS_MELON
                   : (id == BLOCK_PUMPKIN_STEM) ? ITEM_SEEDS_PUMPKIN
                   : (id == BLOCK_CARROTS)      ? ITEM_CARROT
                   : (id == BLOCK_POTATOES)     ? ITEM_POTATO : 0;
        if (!seed || (!stem && data < 7)) return;
        const int tries = stem ? 3 : 3 + playerBonusLevel;
        for (int i = 0; i < tries; i++)
            if (rng.nextInt(5 * 3) <= data)
                dropItem(x, y, z, seed, 0, rng);
    } };

struct Sapling : BushTile { Sapling(unsigned char i) : BushTile(i) {}
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[4] = { IDS_TILE_SAPLING_OAK, IDS_TILE_SAPLING_SPRUCE, IDS_TILE_SAPLING_BIRCH, IDS_TILE_SAPLING_JUNGLE };
        return k[data & 3]; }

    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        static const int kTex[4] = { TEX_sapling, TEX_sapling_spruce, TEX_sapling_birch, TEX_sapling_jungle };
        setTex(kTex[data & 3], col, row);
    }
    Drop getResource(int data) { return { BLOCK_SAPLING, 1, (short)(data & 3) }; }
};

struct Mushroom : BushTile { Mushroom(unsigned char i) : BushTile(i) {}
    bool mayPlaceOn(unsigned char below, int) const { return isOpaque(below); }
    bool mayPlace(World* w, int x, int y, int z) { return Tile::mayPlace(w, x, y, z) && canSurvive(w, x, y, z); }
    void randomTick(World* w, int x, int y, int z) { mushroomTick(w, x, y, z); }

    bool onFertilized(World* w, int x, int y, int z) {
        if (!mushroomGrowTree(w, x, y, z)) return false;
        worldUpdateLights(w);
        worldRebuildAroundNow(w, x, y, z);
        return true;
    }
};

bool bushMayPlaceOn(World* w, unsigned char id, int data, int x, int y, int z) {
    return static_cast<BushTile*>(Tile::tiles[id])->mayPlaceOn(worldBlock(w, x, y - 1, z), data);
}

struct TallGrass : BushTile { TallGrass(unsigned char i) : BushTile(i, Material::replaceablePlant) {}

    bool mayPlaceOn(unsigned char below, int data) const {
        const bool soil = BushTile::mayPlaceOn(below, data);
        if (data < 0) return soil || below == BLOCK_SAND;
        return data == TG_DEAD_SHRUB ? below == BLOCK_SAND : soil;
    }

    unsigned short getDescriptionId(int data) const {
        return data == TG_DEAD_SHRUB ? IDS_TILE_SHRUB : data == TG_TALL_GRASS ? IDS_TILE_TALL_GRASS : IDS_TILE_FERN; }

    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        switch (data) {
            case TG_DEAD_SHRUB: setTex(TEX_deadbush, col, row);  *tint = 0xFFFFFFFFu; break;
            case TG_TALL_GRASS: setTex(TEX_tallgrass, col, row); *tint = 0xFF6BBD7Cu; break;
            default:            setTex(TEX_fern, col, row);      *tint = 0xFF6BBD7Cu; break;
        }
    }

    Drop getResource(int data) {
        return (data == TG_DEAD_SHRUB) ? Drop{ ITEM_STICK, 1, 0 } : Drop{ ITEM_SEEDS_WHEAT, 1, 0 };
    }

    int getResourceCountForLootBonus(int bonusLevel, int data, Random& rng) {
        if (data == TG_DEAD_SHRUB) return rng.nextInt(3);
        return 1 + rng.nextInt(bonusLevel * 2 + 1);
    }
    Drop getResourceWithBonus(int data, Random& rng, int) {
        if (data == TG_DEAD_SHRUB) return getResource(data);
        if (rng.nextInt(8) == 0) return { ITEM_SEEDS_WHEAT, 1, 0 };
        return { 0, 0, 0 };
    }
};

static int cropStage4(unsigned char data) {
    int d = data & 7;
    if (d > 6) return 3;
    if (d == 6) d = 5;
    return d >> 1;
}

struct CropTile : BushTile { CropTile(unsigned char i) : BushTile(i) { shape = SHAPE_WHEAT; }
    bool mayPlaceOn(unsigned char below, int) const { return below == BLOCK_FARMLAND; }
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(TEX_crops_0 + (data & 7), col, row);
    }

    Drop getResource(int data) { return (data == 7) ? Drop{ ITEM_WHEAT, 1, 0 } : Drop{ ITEM_SEEDS_WHEAT, 1, 0 }; }
};
struct CarrotTile : CropTile { CarrotTile(unsigned char i) : CropTile(i) {}
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        static const int kTex[4] = { TEX_carrots_0, TEX_carrots_1, TEX_carrots_2, TEX_carrots_3 };
        *tint = 0xFFFFFFFFu; setTex(kTex[cropStage4(data)], col, row);
    }
    Drop getResource(int) { return { ITEM_CARROT, 1, 0 }; }
};
struct PotatoTile : CropTile { PotatoTile(unsigned char i) : CropTile(i) {}
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        static const int kTex[4] = { TEX_potatoes_0, TEX_potatoes_1, TEX_potatoes_2, TEX_potatoes_3 };
        *tint = 0xFFFFFFFFu; setTex(kTex[cropStage4(data)], col, row);
    }
    Drop getResource(int) { return { ITEM_POTATO, 1, 0 }; }

    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        BushTile::spawnResources(w, x, y, z, data, rng, odds, playerBonusLevel);
        if (data >= 7 && rng.nextInt(50) == 0) dropItem(x, y, z, ITEM_POTATO_POISONOUS, 0, rng);
    }
};

struct StemTile : BushTile { StemTile(unsigned char i) : BushTile(i) { shape = SHAPE_MELON_STEM; }
    bool mayPlaceOn(unsigned char below, int) const { return below == BLOCK_FARMLAND; }
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        setTex(TEX_stem_straight, col, row);
        unsigned int r = data * 32u, g = 255u - data * 8u, b = data * 4u;
        *tint = 0xFF000000u | (b << 16) | (g << 8) | r;
    }
    Drop getResource(int) { return { 0, 0, 0 }; }
};

struct BeetrootTile : CropTile { BeetrootTile(unsigned char i) : CropTile(i) {}
    Drop getResource(int data) { return (data == 7) ? Drop{ ITEM_BEETROOT, 1, 0 } : Drop{ 0, 0, 0 }; }

    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        static const int kTex[3] = { TEX_carrots_0, TEX_carrots_1, TEX_carrots_2 };
        *tint = 0xFFFFFFFFu;
        int st = cropStage4(data);
        if (st < 3) setTex(kTex[st], col, row); else { *col = 8; *row = 11; }
    }

    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        (void)w; (void)odds; (void)playerBonusLevel;
        if (data <= 1) return;
        if (data <= 6) { dropItem(x, y, z, ITEM_SEEDS_BEETROOT, 0, rng); return; }
        int seeds = rng.nextInt(3);
        for (int i = 0; i < seeds; i++)  dropItem(x, y, z, ITEM_SEEDS_BEETROOT, 0, rng);
        int roots = 1 + rng.nextInt(2);
        for (int i = 0; i < roots; i++)  dropItem(x, y, z, ITEM_BEETROOT, 0, rng);
    } };

struct NetherStalkTile : GrowerTile { NetherStalkTile(unsigned char i) : GrowerTile(i, Material::plant) { shape = SHAPE_WHEAT; }

    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        setTex(data >= 3 ? TEX_netherStalk_2 : data > 0 ? TEX_netherStalk_1 : TEX_netherStalk_0, col, row);
    }
    bool canSurvive(World* w, int x, int y, int z) { return worldBlock(w, x, y - 1, z) == BLOCK_SOUL_SAND; }
    bool mayPlace(World* w, int x, int y, int z) { return Tile::mayPlace(w, x, y, z) && canSurvive(w, x, y, z); }
    void grow(World* w, int x, int y, int z) {
        int age = worldData(w, x, y, z);
        if (age < 3 && rand() % 10 == 0) worldSetData(w, x, y, z, (unsigned char)(age + 1));
    }
    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        (void)w; (void)odds;
        int count = 1;
        if (data >= 3) {
            count = 2 + rng.nextInt(3);
            if (playerBonusLevel > 0) count += rng.nextInt(playerBonusLevel + 1);
        }
        for (int i = 0; i < count; i++) dropItem(x, y, z, ITEM_NETHER_WART, 0, rng);
    } };

struct PumpkinTile : Tile { PumpkinTile(unsigned char i) : Tile(i, Material::vegetable) {}

    void onPlace(World* w, int x, int y, int z) { golemTryBuild(w, x, y, z); }

    bool mayPlace(World* w, int x, int y, int z) {
        return Tile::mayPlace(w, x, y, z) && isTopSolidBlocking(w, x, y - 1, z);
    }

    void setPlacedBy(World* w, int x, int y, int z, Player* p) {
        if (!p) return;
        worldSetData(w, x, y, z, (unsigned char)(((int)floorf(p->yRot * 4.0f / 360.0f + 2.5f)) & 3));
    }

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (f == F_TOP || f == F_DOWN) { setTex(TEX_pumpkin_top, col, row); return; }
        static const int kMcpeFace[4] = { 3, 4, 2, 5 };
        if (f == faceFromMcpe(kMcpeFace[data & 3])) {
            setTex(id == BLOCK_PUMPKIN_LIT ? TEX_pumpkin_jack : TEX_pumpkin_face, col, row);
        } else {
            setTex(TEX_pumpkin_side, col, row);
        }
    } };

struct ReedTile : GrowerTile { ReedTile(unsigned char i) : GrowerTile(i, Material::plant) { shape = SHAPE_REEDS; }
    Drop getResource(int) { return { ITEM_REEDS, 1, 0 }; }
    bool canSurvive(World* w, int x, int y, int z) { return reedCanSurvive(w, x, y, z); }
    bool mayPlace(World* w, int x, int y, int z) { return Tile::mayPlace(w, x, y, z) && canSurvive(w, x, y, z); }
    void grow(World* w, int x, int y, int z) { reedCactusGrow(w, x, y, z, id, 15); }

    void randomTick(World* w, int x, int y, int z) { grow(w, x, y, z); }

    bool shouldTileTick(World* w, int x, int y, int z) { return worldBlock(w, x, y + 1, z) == BLOCK_AIR; }

    bool onFertilized(World* w, int x, int y, int z) { return bonemealReed(w, x, y, z); } };

struct CactusTile : GrowerTile { CactusTile(unsigned char i) : GrowerTile(i, Material::cactus) { shape = SHAPE_CACTUS; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        setTex(f == F_TOP ? TEX_cactus_top : f == F_DOWN ? TEX_cactus_bottom : TEX_cactus_side, col, row);
    }

    int getAABB(const World*, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        const float r = 1.0f / 16.0f;
        out[0].x0 = x + r;       out[0].x1 = x + 1.0f - r;
        out[0].y0 = (float)y;    out[0].y1 = y + 1.0f - r;
        out[0].z0 = z + r;       out[0].z1 = z + 1.0f - r;
        return 1;
    }
    bool canSurvive(World* w, int x, int y, int z) { return cactusCanSurvive(w, x, y, z); }
    bool mayPlace(World* w, int x, int y, int z) { return Tile::mayPlace(w, x, y, z) && canSurvive(w, x, y, z); }

    void grow(World* w, int x, int y, int z) { reedCactusGrow(w, x, y, z, id, 15); }
    void randomTick(World* w, int x, int y, int z) { grow(w, x, y, z); }

    bool shouldTileTick(World* w, int x, int y, int z) { return worldBlock(w, x, y + 1, z) == BLOCK_AIR; }

    void entityInside(World*, int, int, int, Entity* e) { if (e) e->hurt(DamageSource::cactus, 1); } };

static void meltTick(World* w, int x, int y, int z, unsigned char id, int lightBlock,
                     unsigned char becomes) {

    if (lightBlockGet(w, x, y, z) <= 11 - lightBlock) return;
    worldSpawnResources(w, x, y, z, id, worldData(w, x, y, z));
    worldSetBlockAndData(w, x, y, z, becomes, 0);

    if (isLiquidId(becomes)) worldScheduleTick(w, x, y, z, becomes, 5);
    worldNotifyNeighborsChanged(w, x, y, z);
}

struct IceTile : Tile { IceTile(unsigned char i) : Tile(i, Material::ice, false) { randomTicks = true; slipperiness = 0.98f; }
    Drop getResource(int) { return { 0, 0, 0 }; }

    bool shouldTileTick(World* w, int x, int y, int z) { return lightBlockGet(w, x, y, z) > 11 - lightBlock; }
    void randomTick(World* w, int x, int y, int z) {

        meltTick(w, x, y, z, id, lightBlock, dimUltraWarm() ? (unsigned char)BLOCK_AIR : (unsigned char)BLOCK_WATER); }

    void playerDestroy(World* w, Player* player, int x, int y, int z, int data) {
        player->causeFoodExhaustion(FoodConstants::EXHAUSTION_MINE);
        if (isSilkTouchable() && EnchantmentHelper::hasSilkTouch(player)) {
            ItemInstance item = getSilkTouchItemInstance(data);
            if (!item.isNull()) popResource(x, y, z, item);
            return;
        }
        if (dimUltraWarm()) return;
        worldSpawnResources(w, x, y, z, (unsigned char)id, data, 1.0f,
                            EnchantmentHelper::getDiggingLootBonus(player));
        unsigned char below = worldBlock(w, x, y - 1, z);
        if (isSolidPhys(below) || isLiquidId(below)) {
            worldSetBlockAndData(w, x, y, z, BLOCK_WATER, 0);

            worldScheduleTick(w, x, y, z, BLOCK_WATER, 5);
        }
    } };

struct TopSnowTile : SupportTile { TopSnowTile(unsigned char i) : SupportTile(i, Material::topSnow, false) { randomTicks = true; shape = SHAPE_TOPSNOW; cube = false; solidPhys = false; }

    Drop getResource(int) { return { ITEM_SNOWBALL, 1, 0 }; }
    int  getResourceCount(int, Random&) { return 0; }

    void playerDestroy(World*, Player*, int x, int y, int z, int data) {
        popResource(x, y, z, ItemInstance(ITEM_SNOWBALL, 1 + (data & 7), 0));
    }

    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        const int layers = worldData(w, x, y, z) & 7;
        if (!layers) return 0;
        getTileAABB(w, x, y, z, out);
        out[0].y1 = y + layers * 0.125f;
        return 1;
    }

    bool shouldTileTick(World* w, int x, int y, int z) { return lightBlockGet(w, x, y, z) > 11; }
    void randomTick(World* w, int x, int y, int z) {
        meltTick(w, x, y, z, id, 0, BLOCK_AIR); } };

struct SnowTile : Tile { SnowTile(unsigned char i) : Tile(i, Material::snow) { randomTicks = true; }
    Drop getResource(int) { return { ITEM_SNOWBALL, 4, 0 }; }

    bool shouldTileTick(World* w, int x, int y, int z) { return lightBlockGet(w, x, y, z) > 11; }
    void randomTick(World* w, int x, int y, int z) {
        meltTick(w, x, y, z, id, 0, BLOCK_AIR); } };

struct LiquidTile : Tile { LiquidTile(unsigned char i, const Material& m) : Tile(i, m, false) { shape = SHAPE_LIQUID; cube = false; solidPhys = false; }

    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        bool still = (f == F_TOP || f == F_DOWN);
        if (material == &Material::lava) setTex(still ? TEX_lava : TEX_lava_flow, col, row);
        else                             setTex(still ? TEX_water : TEX_water_flow, col, row);
    }
    Drop getResource(int) { return { 0, 0, 0 }; }

    void animateTick(World* w, int x, int y, int z) {
        if (material == &Material::water) {

            unsigned char d = worldData(w, x, y, z);
            if (d > 0 && d < 8 && rand() % 64 == 0)
                g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "liquid.water",
                                  animRand() * 0.25f + 0.75f, animRand() * 1.0f + 0.5f);
            return;
        }

        if ((isWaterId(worldBlock(w, x - 1, y, z)) || isWaterId(worldBlock(w, x + 1, y, z)) ||
             isWaterId(worldBlock(w, x, y, z - 1)) || isWaterId(worldBlock(w, x, y, z + 1)) ||
             isWaterId(worldBlock(w, x, y + 1, z))) && rand() % 4 == 0) {
            particlesLargeSmoke(x + animRand(), y + 1.2f, z + animRand());
        } else if (worldBlock(w, x, y + 1, z) == BLOCK_AIR) {

            if (rand() % 100 == 0) {
                float xx = x + animRand(), yy = y + 1.0f, zz = z + animRand();
                particlesLava(xx, yy, zz);
                g_level.playSound(xx, yy, zz, "liquid.lavapop", 0.2f + animRand() * 0.2f, 0.9f + animRand() * 0.15f);
            }
            if (rand() % 200 == 0)
                g_level.playSound((float)x, (float)y, (float)z, "liquid.lava",
                                  0.2f + animRand() * 0.2f, 0.9f + animRand() * 0.15f);
        }
    } };

struct LavaTile : LiquidTile { LavaTile(unsigned char i) : LiquidTile(i, Material::lava) { randomTicks = (i == BLOCK_CALM_LAVA); }
    static bool flammable(World* w, int x, int y, int z) { return materialOf(worldBlock(w, x, y, z)).isFlammable(); }
    void randomTick(World* w, int x, int y, int z) {
        int h = rand() % 3;
        for (int i = 0; i < h; i++) {
            x += (rand() % 3) - 1;
            y++;
            z += (rand() % 3) - 1;
            unsigned char t = worldBlock(w, x, y, z);
            if (t == BLOCK_AIR) {
                if (flammable(w, x - 1, y, z) || flammable(w, x + 1, y, z) ||
                    flammable(w, x, y, z - 1) || flammable(w, x, y, z + 1) ||
                    flammable(w, x, y - 1, z) || flammable(w, x, y + 1, z)) {
                    firePlace(w, x, y, z);
                    return;
                }
            } else if (Tile::tiles[t]->material->blocksMotion()) {
                return;
            }
        }
        if (h == 0) {
            int ox = x, oz = z;
            for (int i = 0; i < 3; i++) {
                x = ox + (rand() % 3) - 1;
                z = oz + (rand() % 3) - 1;
                if (worldBlock(w, x, y + 1, z) == BLOCK_AIR && flammable(w, x, y, z))
                    firePlace(w, x, y + 1, z);
            }
        }
    } };

Tile::Tile(unsigned char id_, const Material& m, bool isSolidRender)
    : id(id_), shape(SHAPE_CUBE), solidPhys(true), cube(true), opaque(isSolidRender),
      replaceable(m.isReplaceable()), blocksLight(m.blocksLight()), wallConnect(false),
      randomTicks(false), scheduledTick(false), lightBlock(isSolidRender ? 15 : 0), lightEmission(0),
      soundType(SOUND_STONE), rotFaceMask(0), destroySpeed(0.0f), explosionResistance(0.0f),
      slipperiness(0.6f), material(&m), useDescriptionId(0), descriptionId(0), icon(TEX_stone) {}

const Material& materialOf(unsigned char id) { return *Tile::tiles[id]->material; }

struct AirTile : Tile { AirTile(unsigned char i) : Tile(i, Material::air, false) {
    shape = SHAPE_AIR; cube = false; solidPhys = false; soundType = SOUND_SILENT; } };
struct InvisibleBedrockTile : Tile { InvisibleBedrockTile(unsigned char i) : Tile(i, Material::stone) {
    shape = SHAPE_AIR; cube = false; lightBlock = 0; soundType = SOUND_SILENT; } };

struct GlassTile : Tile { GlassTile(unsigned char i) : Tile(i, Material::glass, false) { cube = false; }
    bool isSilkTouchable() const { return true; }
    Drop getResource(int) { return { 0, 0, 0 }; } };

struct WoolCarpetTile : SupportTile { WoolCarpetTile(unsigned char i) : SupportTile(i, Material::clothDecoration, false) {
    shape = SHAPE_CARPET; cube = false; }
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[16] = { IDS_TILE_CARPET_BLACK, IDS_TILE_CARPET_RED, IDS_TILE_CARPET_GREEN,
            IDS_TILE_CARPET_BROWN, IDS_TILE_CARPET_BLUE, IDS_TILE_CARPET_PURPLE, IDS_TILE_CARPET_CYAN,
            IDS_TILE_CARPET_SILVER, IDS_TILE_CARPET_GRAY, IDS_TILE_CARPET_PINK, IDS_TILE_CARPET_LIME,
            IDS_TILE_CARPET_YELLOW, IDS_TILE_CARPET_LIGHT_BLUE, IDS_TILE_CARPET_MAGENTA, IDS_TILE_CARPET_ORANGE,
            IDS_TILE_CARPET_WHITE };
        return k[~data & 15]; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; tileWool(data, f, col, row); }
    Drop getResource(int data) { return { (short)id, 1, (short)(data & 0xF) }; } };

struct StoneSlabTile : HalfSlabTile { StoneSlabTile(unsigned char i, bool full) : HalfSlabTile(i, full, Material::stone) {}

    ItemInstance getSilkTouchItemInstance(int data) { return ItemInstance(BLOCK_SLAB, 2, (short)(data & DSLAB_MAT_MASK)); }
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[8] = { IDS_TILE_STONESLAB_STONE, IDS_TILE_STONESLAB_SAND, IDS_TILE_STONESLAB_WOOD,
            IDS_TILE_STONESLAB_COBBLE, IDS_TILE_STONESLAB_BRICK, IDS_TILE_STONESLAB_SMOOTHBRICK,
            IDS_TILE_STONESLAB_NETHERBRICK, IDS_TILE_STONESLAB_QUARTZ };
        return k[data & DSLAB_MAT_MASK]; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        switch (data & DSLAB_MAT_MASK) {
            case DSLAB_SAND:        Tile::tiles[BLOCK_SANDSTONE]->getTexture(0, f, col, row, tint); return;
            case DSLAB_WOOD:        Tile::tiles[BLOCK_PLANKS]->getTexture(0, f, col, row, tint); return;
            case DSLAB_COBBLE:      Tile::tiles[BLOCK_COBBLESTONE]->getTexture(0, f, col, row, tint); return;
            case DSLAB_BRICK:       Tile::tiles[BLOCK_BRICKS]->getTexture(0, f, col, row, tint); return;
            case DSLAB_SMOOTHBRICK: Tile::tiles[BLOCK_STONE_BRICKS]->getTexture(0, f, col, row, tint); return;
            case DSLAB_NETHERBRICK: Tile::tiles[BLOCK_NETHER_BRICK]->getTexture(0, f, col, row, tint); return;
            case DSLAB_QUARTZ:      Tile::tiles[BLOCK_QUARTZ_BLOCK]->getTexture(0, f, col, row, tint); return;
            default:
                *tint = 0xFFFFFFFFu;
                setTex((f == F_TOP || f == F_DOWN) ? TEX_stoneslab_top : TEX_stoneslab_side, col, row);
        }
    }
    Drop getResource(int data) {
        return ((data & DSLAB_MAT_MASK) == DSLAB_WOOD) ? Drop{ BLOCK_WOOD_SLAB, 1, 0 }
                                                        : Drop{ BLOCK_SLAB, 1, (short)(data & DSLAB_MAT_MASK) };
    }
};

struct WoodSlabTile : HalfSlabTile { WoodSlabTile(unsigned char i, bool full) : HalfSlabTile(i, full, Material::wood) {}
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[4] = { IDS_TILE_STONESLAB_OAK, IDS_TILE_STONESLAB_SPRUCE, IDS_TILE_STONESLAB_BIRCH, IDS_TILE_STONESLAB_JUNGLE };
        return k[data & PLANK_TYPE_MASK]; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        Tile::tiles[BLOCK_PLANKS]->getTexture(data & DSLAB_MAT_MASK, f, col, row, tint);
    }
    Drop getResource(int data) { return { BLOCK_WOOD_SLAB, 1, (short)(data & DSLAB_MAT_MASK) }; }

    ItemInstance getSilkTouchItemInstance(int data) { return ItemInstance(BLOCK_WOOD_SLAB, 2, (short)(data & DSLAB_MAT_MASK)); }
};

struct StoneTile : Tile { StoneTile(unsigned char i) : Tile(i, Material::stone) {}
    Drop getResource(int) { return { BLOCK_COBBLESTONE, 1, 0 }; } };

struct GravelTile : HeavyTile { GravelTile(unsigned char i) : HeavyTile(i) {}
    Drop getResourceWithBonus(int, Random& rng, int playerBonusLevel) {
        if (rng.nextInt(10 - playerBonusLevel * 3) == 0) return { ITEM_FLINT, 1, 0 };
        return { (short)id, 1, 0 };
    } };

struct OreTile : Tile { OreTile(unsigned char i) : Tile(i, Material::stone) {}
    Drop getResource(int) {
        switch (id) {
            case BLOCK_ORE_COAL:    return { ITEM_COAL, 1, 0 };
            case BLOCK_ORE_DIAMOND: return { ITEM_DIAMOND, 1, 0 };
            case BLOCK_ORE_LAPIS:   return { ITEM_DYE_POWDER, 1, 4 };
            case BLOCK_ORE_EMERALD: return { ITEM_EMERALD, 1, 0 };
            case BLOCK_ORE_QUARTZ:  return { ITEM_NETHER_QUARTZ, 1, 0 };
            default:                return { (short)id, 1, 0 };
        }
    }
    int getResourceCount(int data, Random& rng) {
        return (id == BLOCK_ORE_LAPIS) ? 4 + rng.nextInt(5) : getResource(data).count;
    }

    int getResourceCountForLootBonus(int bonusLevel, int data, Random& rng) {
        if (bonusLevel > 0 && id != getResource(0).id) {
            int bonus = rng.nextInt(bonusLevel + 2) - 1;
            if (bonus < 0) bonus = 0;
            return getResourceCount(data, rng) * (bonus + 1);
        }
        return getResourceCount(data, rng);
    }

    void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds, int playerBonusLevel) {
        Tile::spawnResources(w, x, y, z, data, rng, odds, playerBonusLevel);
        if (getResource(data).id == id) return;
        int magicCount = 0;
        if      (id == BLOCK_ORE_COAL)    magicCount = 0 + rng.nextInt(3);
        else if (id == BLOCK_ORE_DIAMOND) magicCount = 3 + rng.nextInt(5);
        else if (id == BLOCK_ORE_EMERALD) magicCount = 3 + rng.nextInt(5);
        else if (id == BLOCK_ORE_LAPIS)   magicCount = 2 + rng.nextInt(4);
        else if (id == BLOCK_ORE_QUARTZ)  magicCount = 2 + rng.nextInt(4);
        popExperience(x, y, z, magicCount);
    } };
struct LightGemTile : Tile { LightGemTile(unsigned char i) : Tile(i, Material::glass) {}
    Drop getResource(int) { return { ITEM_GLOWSTONE_DUST, 1, 0 }; }
    int  getResourceCount(int, Random& rng) { return 2 + rng.nextInt(3); }

    int  getResourceCountForLootBonus(int bonusLevel, int data, Random& rng) {
        int n = getResourceCount(data, rng) + rng.nextInt(bonusLevel + 1);
        return n < 1 ? 1 : n > 4 ? 4 : n;
    } };
struct ClayTile : Tile { ClayTile(unsigned char i) : Tile(i, Material::clay) {}
    Drop getResource(int) { return { ITEM_CLAY, 4, 0 }; } };
struct MelonTile : Tile { MelonTile(unsigned char i) : Tile(i, Material::vegetable) {}
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex((f == F_TOP || f == F_DOWN) ? TEX_melon_top : TEX_melon_side, col, row); }
    Drop getResource(int) { return { ITEM_MELON, 1, 0 }; }
    int  getResourceCount(int, Random& rng) { return 3 + rng.nextInt(5); }

    int  getResourceCountForLootBonus(int bonusLevel, int data, Random& rng) {
        int total = getResourceCount(data, rng) + rng.nextInt(1 + bonusLevel);
        return total > 9 ? 9 : total;
    } };
struct BookshelfTile : Tile { BookshelfTile(unsigned char i) : Tile(i, Material::wood) {}
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex((f == F_TOP || f == F_DOWN) ? TEX_wood : TEX_bookshelf, col, row); }
    Drop getResource(int) { return { ITEM_BOOK, 3, 0 }; } };
struct TntTile : Tile { TntTile(unsigned char i) : Tile(i, Material::explosive) {}
    ItemInstance getSilkTouchItemInstance(int) { return ItemInstance(); }

    void onPlace(World* w, int x, int y, int z) {
        if (worldHasNeighborSignal(w, x, y, z) && gameOption(HOST_TNT)) worldPrimeTnt(w, x, y, z, 80);
    }
    void neighborChanged(World* w, int x, int y, int z, int type) {
        if (type > 0 && Tile::tiles[type]->isSignalSource() && worldHasNeighborSignal(w, x, y, z) &&
            gameOption(HOST_TNT))
            worldPrimeTnt(w, x, y, z, 80);
    }

    void entityInside(World* w, int x, int y, int z, Entity* e) {
        if (e->getEntityTypeId() == EntityTypes::IdArrow && e->isOnFire() && gameOption(HOST_TNT)) worldPrimeTnt(w, x, y, z, 80);
    }
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(f == F_TOP ? TEX_tnt_top : f == F_DOWN ? TEX_tnt_bottom : TEX_tnt_side, col, row); } };

struct WoodTile : Tile { WoodTile(unsigned char i) : Tile(i, Material::wood) {}
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[4] = { IDS_TILE_OAKWOOD_PLANKS, IDS_TILE_SPRUCEWOOD_PLANKS, IDS_TILE_BIRCHWOOD_PLANKS, IDS_TILE_JUNGLE_PLANKS };
        return k[data & PLANK_TYPE_MASK]; }
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        static const int kTex[4] = { TEX_wood, TEX_wood_spruce, TEX_wood_birch, TEX_wood_jungle };
        *tint = 0xFFFFFFFFu; setTex(kTex[data & PLANK_TYPE_MASK], col, row); }
    Drop getResource(int data) { return { (short)id, 1, (short)(data & PLANK_TYPE_MASK) }; } };
struct SandStoneTile : Tile { SandStoneTile(unsigned char i) : Tile(i, Material::stone) {}
    unsigned short getDescriptionId(int data) const {
        return data == SS_CHISELED ? IDS_TILE_SANDSTONE_CHISELED : data == SS_SMOOTH ? IDS_TILE_SANDSTONE_SMOOTH : IDS_TILE_SANDSTONE; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        switch (data) {
            case SS_CHISELED: tileChiseledSandstone(data, f, col, row); break;
            case SS_SMOOTH:   tileSmoothSandstone(data, f, col, row); break;
            default: setTex(f == F_TOP ? TEX_sandstone_top : f == F_DOWN ? TEX_sandstone_bottom : TEX_sandstone_side, col, row);
        } }
    Drop getResource(int data) { return { (short)id, 1, (short)data }; } };
struct QuartzBlockTile : Tile { QuartzBlockTile(unsigned char i) : Tile(i, Material::stone) {}
    unsigned short getDescriptionId(int data) const {
        return data == QZ_DEFAULT ? IDS_TILE_QUARTZ_BLOCK : data == QZ_CHISELED ? IDS_TILE_QUARTZ_BLOCK_CHISELED : IDS_TILE_QUARTZ_BLOCK_LINES; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        switch (data) {
            case QZ_CHISELED: tileChiseledQuartz(data, f, col, row); break;
            case QZ_PILLAR:   tilePillarQuartz(data, f, col, row); break;
            default:          tileQuartzBlock(data, f, col, row); break;
        } }
    Drop getResource(int data) { return { (short)id, 1, (short)data }; } };
struct SmoothStoneBrickTile : Tile { SmoothStoneBrickTile(unsigned char i) : Tile(i, Material::stone) {}
    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[4] = { IDS_TILE_STONE_BRICK_SMOOTH, IDS_TILE_STONE_BRICK_SMOOTH_MOSSY,
            IDS_TILE_STONE_BRICK_SMOOTH_CRACKED, IDS_TILE_STONE_BRICK_SMOOTH_CHISELED };
        return data < 4 ? k[data] : k[0]; }
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        static const int kTex[4] = { TEX_stonebricksmooth, TEX_stonebricksmooth_mossy,
                                     TEX_stonebricksmooth_cracked, TEX_stonebricksmooth_carved };
        *tint = 0xFFFFFFFFu; setTex(data < 4 ? kTex[data] : TEX_stonebricksmooth, col, row); }
    Drop getResource(int data) { return { (short)id, 1, (short)data }; } };

struct ClothTile : Tile { ClothTile(unsigned char i) : Tile(i, Material::cloth) {}

    unsigned short getDescriptionId(int data) const {
        static const unsigned short k[16] = { IDS_TILE_CLOTH_BLACK, IDS_TILE_CLOTH_RED, IDS_TILE_CLOTH_GREEN,
            IDS_TILE_CLOTH_BROWN, IDS_TILE_CLOTH_BLUE, IDS_TILE_CLOTH_PURPLE, IDS_TILE_CLOTH_CYAN,
            IDS_TILE_CLOTH_SILVER, IDS_TILE_CLOTH_GRAY, IDS_TILE_CLOTH_PINK, IDS_TILE_CLOTH_LIME,
            IDS_TILE_CLOTH_YELLOW, IDS_TILE_CLOTH_LIGHT_BLUE, IDS_TILE_CLOTH_MAGENTA, IDS_TILE_CLOTH_ORANGE,
            IDS_TILE_CLOTH_WHITE };
        return k[~data & 15]; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; tileWool(data, f, col, row); }
    Drop getResource(int data) { return { (short)id, 1, (short)data }; } };

struct StoneMonsterTile : Tile { StoneMonsterTile(unsigned char i) : Tile(i, Material::clay) {}
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        const int host = data == MONSTER_HOST_COBBLE ? BLOCK_COBBLESTONE
                       : data == MONSTER_HOST_STONEBRICK ? BLOCK_STONE_BRICKS : BLOCK_STONE;
        Tile::tiles[host]->getTexture(0, f, col, row, tint);
    }
    unsigned short getDescriptionId(int data) const {
        return data == MONSTER_HOST_COBBLE ? IDS_TILE_STONE_SILVERFISH_COBBLESTONE
             : data == MONSTER_HOST_STONEBRICK ? IDS_TILE_STONE_SILVERFISH_STONE_BRICK : IDS_TILE_STONE_SILVERFISH;
    }
    Drop getResource(int data) { return { (short)id, 0, (short)data }; }

    ItemInstance getSilkTouchItemInstance(int data) {
        short host = data == MONSTER_HOST_COBBLE ? BLOCK_COBBLESTONE
                   : data == MONSTER_HOST_STONEBRICK ? BLOCK_STONE_BRICKS : BLOCK_STONE;
        return ItemInstance(host, 1, 0);
    }

    void destroy(World*, int x, int y, int z, int) {
        if (g_level.countInstanceOfBaseType(EntityTypes::BaseEnemy) >= 70) return;
        if (g_level.countInstanceOfType(EntityTypes::IdSilverfish) >= 15) return;
        Mob* m = MobFactory::createMob(EntityTypes::IdSilverfish, &g_level);
        if (!m) return;
        m->moveTo(x + 0.5f, (float)y, z + 0.5f, 0.0f, 0.0f);
        g_level.addEntity(m);
        particlesMobDeath(m->x, m->y - m->heightOffset, m->z, m->bbWidth, m->bbHeight);
    }
};

extern const unsigned short g_tileUseDescriptionIds[256];
extern const unsigned short g_tileDescriptionIds[256];

static Tile* reg(Tile* t) { delete Tile::tiles[t->id]; Tile::tiles[t->id] = t; return t; }

#include "world/level/tile/wire_handler.h"
#include "world/level/tile/redstone_tiles.inc"
#include "world/level/tile/redstone_15_tiles.inc"
#include "world/level/levelgen/world_gen.h"
#include "world/level/tile/entity/ender_chest_tile_entity.h"
#include "world/inventory/player_ender_chest_container.h"
#include "world/level/tile/end_tiles.inc"

void Tile::staticCtor() {

    for (int i = 0; i < 256; i++) reg((new Tile((unsigned char)i, Material::stone))->setDestroyTime(1.0f));
    reg(new AirTile(BLOCK_AIR));
    registerRedstoneTiles();
    registerRedstone15Tiles();

    reg((new BaseRailTile(BLOCK_RAIL))->setDestroyTime(0.7f)->setSoundType(SOUND_METAL));
    reg((new BaseRailTile(BLOCK_GOLDEN_RAIL))->setDestroyTime(0.7f)->setSoundType(SOUND_METAL));
    reg((new Tile(BLOCK_GOLD_BLOCK, Material::metal))->setTextureName(TEX_blockGold)->setDestroyTime(3.0f)->setExplodeable(10)->setSoundType(SOUND_METAL));
    reg((new Tile(BLOCK_IRON_BLOCK, Material::metal))->setTextureName(TEX_blockIron)->setDestroyTime(5.0f)->setExplodeable(10)->setSoundType(SOUND_METAL));
    reg((new Tile(BLOCK_LAPIS_BLOCK, Material::stone))->setTextureName(TEX_blockLapis)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new Tile(BLOCK_DIAMOND_BLOCK, Material::metal))->setTextureName(TEX_blockDiamond)->setDestroyTime(5.0f)->setExplodeable(10)->setSoundType(SOUND_METAL));
    reg((new OreTile(BLOCK_ORE_GOLD))->setTextureName(TEX_oreGold)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new OreTile(BLOCK_ORE_IRON))->setTextureName(TEX_oreIron)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new OreTile(BLOCK_ORE_COAL))->setTextureName(TEX_oreCoal)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new OreTile(BLOCK_ORE_LAPIS))->setTextureName(TEX_oreLapis)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new OreTile(BLOCK_ORE_DIAMOND))->setTextureName(TEX_oreDiamond)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new StoneTile(BLOCK_STONE))->setTextureName(TEX_stone)->setDestroyTime(1.5f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new GrassTile(BLOCK_GRASS))->setDestroyTime(0.6f)->setSoundType(SOUND_GRASS));
    reg((new Tile(BLOCK_DIRT, Material::dirt))->setTextureName(TEX_dirt)->setDestroyTime(0.5f)->setSoundType(SOUND_GRAVEL));
    reg((new Sapling(BLOCK_SAPLING))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new Tile(BLOCK_BEDROCK, Material::stone))->setTextureName(TEX_bedrock)->setIndestructible()->setExplodeable(6000000)->setSoundType(SOUND_STONE));
    reg((new LiquidTile(BLOCK_WATER, Material::water))->setDestroyTime(100.0f)->setLightBlock(3));
    reg((new LiquidTile(BLOCK_CALM_WATER, Material::water))->setDestroyTime(100.0f)->setLightBlock(3));
    reg((new LavaTile(BLOCK_LAVA))->setDestroyTime(0.0f)->setLightEmission(1.0f)->setLightBlock(255));
    reg((new LavaTile(BLOCK_CALM_LAVA))->setDestroyTime(100.0f)->setLightEmission(1.0f)->setLightBlock(255));
    reg((new HeavyTile(BLOCK_SAND))->setTextureName(TEX_sand)->setDestroyTime(0.5f)->setSoundType(SOUND_SAND));
    reg((new GravelTile(BLOCK_GRAVEL))->setTextureName(TEX_gravel)->setDestroyTime(0.6f)->setSoundType(SOUND_GRAVEL));
    reg((new TreeTile(BLOCK_LOG))->setDestroyTime(2.0f)->setSoundType(SOUND_WOOD));
    reg((new LeafTile(BLOCK_LEAVES))->setDestroyTime(0.2f)->setLightBlock(1)->setSoundType(SOUND_GRASS));
    reg((new Tile(BLOCK_SPONGE, Material::sponge))->setTextureName(TEX_sponge)->setDestroyTime(0.6f)->setSoundType(SOUND_GRASS));
    reg((new GlassTile(BLOCK_GLASS))->setTextureName(TEX_glass)->setDestroyTime(0.3f)->setSoundType(SOUND_GLASS));
    Tile* wood = reg((new WoodTile(BLOCK_PLANKS))->setDestroyTime(2.0f)->setExplodeable(5)->setSoundType(SOUND_WOOD));
    Tile* sandStone = reg((new SandStoneTile(BLOCK_SANDSTONE))->setSoundType(SOUND_STONE)->setDestroyTime(0.8f));
    Tile* stoneBrick = reg((new Tile(BLOCK_COBBLESTONE, Material::stone))->setTextureName(TEX_stonebrick)->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    Tile* redBrick = reg((new Tile(BLOCK_BRICKS, Material::stone))->setTextureName(TEX_brick)->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new ClayTile(BLOCK_CLAY))->setTextureName(TEX_clay)->setDestroyTime(0.6f)->setSoundType(SOUND_GRAVEL));
    reg((new SnowTile(BLOCK_SNOW_BLOCK))->setTextureName(TEX_snow)->setDestroyTime(0.2f)->setSoundType(SOUND_SNOW));
    reg((new TorchTile(BLOCK_TORCH))->setTextureName(TEX_torch)->setDestroyTime(0.0f)->setLightEmission(15 / 16.0f)->setSoundType(SOUND_WOOD));
    reg((new PumpkinTile(BLOCK_PUMPKIN_LIT))->setDestroyTime(1.0f)->setSoundType(SOUND_WOOD)->setLightEmission(1.0f));
    reg((new LightGemTile(BLOCK_GLOWSTONE))->setTextureName(TEX_lightgem)->setDestroyTime(0.3f)->setSoundType(SOUND_GLASS)->setLightEmission(1.0f));
    reg((new TrapDoorTile(BLOCK_TRAPDOOR, Material::wood))->setTextureName(TEX_trapdoor)->setDestroyTime(3.0f)->setSoundType(SOUND_WOOD));
    reg((new BedTile(BLOCK_BED))->setDestroyTime(0.2f));
    reg((new WebTile(BLOCK_COBWEB))->setTextureName(TEX_web)->setLightBlock(1)->setDestroyTime(4.0f));
    reg((new TallGrass(BLOCK_TALLGRASS))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new ClothTile(BLOCK_WOOL))->setDestroyTime(0.8f)->setSoundType(SOUND_CLOTH));
    reg((new BushTile(BLOCK_FLOWER))->setTextureName(TEX_flower)->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new BushTile(BLOCK_ROSE))->setTextureName(TEX_rose)->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new Mushroom(BLOCK_MUSHROOM_BROWN))->setTextureName(TEX_mushroom_brown)->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS)->setLightEmission(2 / 16.0f));
    reg((new Mushroom(BLOCK_MUSHROOM_RED))->setTextureName(TEX_mushroom_red)->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new TntTile(BLOCK_TNT))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new BookshelfTile(BLOCK_BOOKSHELF))->setDestroyTime(1.5f)->setSoundType(SOUND_WOOD));
    reg((new Tile(BLOCK_MOSSY_COBBLE, Material::stone))->setTextureName(TEX_stoneMoss)->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new Tile(BLOCK_OBSIDIAN, Material::stone))->setTextureName(TEX_obsidian)->setDestroyTime(50.0f)->setExplodeable(2000)->setSoundType(SOUND_STONE));
    reg((new FireTile(BLOCK_FIRE))->setTextureName(TEX_fire_0)->setDestroyTime(0.0f)->setLightEmission(1.0f)->setSoundType(SOUND_WOOD));
    reg((new MobSpawnerTile(BLOCK_MOB_SPAWNER))->setTextureName(TEX_mobSpawner)->setDestroyTime(5.0f)->setSoundType(SOUND_METAL));
    reg((new ChestTile(BLOCK_CHEST))->setDestroyTime(2.5f)->setSoundType(SOUND_WOOD));
    reg((new WorkbenchTile(BLOCK_CRAFTING_TABLE))->setDestroyTime(2.5f)->setSoundType(SOUND_WOOD));
    reg((new CropTile(BLOCK_WHEAT))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new FarmTile(BLOCK_FARMLAND))->setDestroyTime(0.6f)->setSoundType(SOUND_GRAVEL));
    reg((new FurnaceTile(BLOCK_FURNACE))->setDestroyTime(3.5f)->setSoundType(SOUND_STONE));
    reg((new FurnaceTile(BLOCK_FURNACE_LIT))->setDestroyTime(3.5f)->setSoundType(SOUND_STONE)->setLightEmission(14 / 16.0f));
    reg((new SignTile(BLOCK_SIGN))->setTextureName(TEX_wood)->setDestroyTime(1.0f)->setSoundType(SOUND_WOOD));
    reg((new DoorTile(BLOCK_DOOR_WOOD, Material::wood))->setDestroyTime(3.0f)->setSoundType(SOUND_WOOD));
    reg((new LadderTile(BLOCK_LADDER))->setTextureName(TEX_ladder)->setDestroyTime(0.4f)->setSoundType(SOUND_LADDER));
    reg((new SignTile(BLOCK_WALL_SIGN))->setTextureName(TEX_wood)->setDestroyTime(1.0f)->setSoundType(SOUND_WOOD));
    reg((new DoorTile(BLOCK_DOOR_IRON, Material::metal))->setDestroyTime(5.0f)->setSoundType(SOUND_METAL));
    reg((new RedStoneOreTile(BLOCK_ORE_REDSTONE))->setTextureName(TEX_oreRedstone)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new RedStoneOreTile(BLOCK_ORE_REDSTONE_LIT))->setTextureName(TEX_oreRedstone)->setLightEmission(10 / 16.0f)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new TopSnowTile(BLOCK_TOPSNOW))->setTextureName(TEX_snow)->setDestroyTime(0.1f)->setSoundType(SOUND_SNOW)->setLightBlock(0));
    reg((new IceTile(BLOCK_ICE))->setTextureName(TEX_ice)->setDestroyTime(0.5f)->setLightBlock(3)->setSoundType(SOUND_GLASS));
    reg((new CactusTile(BLOCK_CACTUS))->setDestroyTime(0.4f)->setSoundType(SOUND_CLOTH));
    reg((new ReedTile(BLOCK_REEDS))->setTextureName(TEX_reeds)->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new FenceTile(BLOCK_FENCE, Material::wood))->setTextureName(TEX_wood)->setDestroyTime(2.0f)->setExplodeable(5)->setSoundType(SOUND_WOOD));
    reg((new PumpkinTile(BLOCK_PUMPKIN))->setDestroyTime(1.0f)->setSoundType(SOUND_WOOD));
    reg((new Tile(BLOCK_NETHERRACK, Material::stone))->setTextureName(TEX_hellrock)->setDestroyTime(0.4f)->setSoundType(SOUND_STONE));
    reg((new HellSandTile(BLOCK_SOUL_SAND))->setTextureName(TEX_hellsand)->setDestroyTime(0.5f)->setSoundType(SOUND_SAND));
    reg((new PortalTile(BLOCK_PORTAL))->setDestroyTime(-1)->setSoundType(SOUND_GLASS)->setLightEmission(0.75f));
    reg((new CakeTile(BLOCK_CAKE))->setDestroyTime(0.5f)->setSoundType(SOUND_CLOTH));
    Tile* stoneBrickSmooth = reg((new SmoothStoneBrickTile(BLOCK_STONE_BRICKS))->setDestroyTime(1.5f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new StoneMonsterTile(BLOCK_MONSTER_EGG))->setDestroyTime(0.75f));
    reg((new HugeMushroomTile(BLOCK_HUGE_MUSHROOM_BROWN, Material::wood, 0))->setDestroyTime(0.2f)->setSoundType(SOUND_WOOD));
    reg((new HugeMushroomTile(BLOCK_HUGE_MUSHROOM_RED, Material::wood, 1))->setDestroyTime(0.2f)->setSoundType(SOUND_WOOD));
    reg((new ThinFenceTile(BLOCK_IRON_BARS, Material::metal))->setTextureName(TEX_fenceIron)->setDestroyTime(5.0f)->setExplodeable(10)->setSoundType(SOUND_METAL));
    reg((new ThinFenceTile(BLOCK_GLASS_PANE, Material::glass))->setTextureName(TEX_glass)->setDestroyTime(0.3f)->setSoundType(SOUND_GLASS));
    reg((new MelonTile(BLOCK_MELON))->setDestroyTime(1.0f)->setSoundType(SOUND_WOOD));
    reg((new StemTile(BLOCK_PUMPKIN_STEM))->setDestroyTime(0.0f)->setSoundType(SOUND_WOOD));
    reg((new StemTile(BLOCK_MELON_STEM))->setDestroyTime(0.0f)->setSoundType(SOUND_WOOD));
    reg((new VineTile(BLOCK_VINE))->setDestroyTime(0.2f)->setSoundType(SOUND_GRASS));
    reg((new FenceGateTile(BLOCK_FENCE_GATE))->setTextureName(TEX_wood)->setDestroyTime(2.0f)->setExplodeable(5)->setSoundType(SOUND_WOOD));
    reg(new StairTile(BLOCK_STAIRS_PLANKS, wood, 0));
    reg(new StairTile(BLOCK_STAIRS_COBBLESTONE, stoneBrick, 0));
    reg(new StairTile(BLOCK_STAIRS_BRICK, redBrick, 0));
    reg(new StairTile(BLOCK_STAIRS_STONE_BRICK, stoneBrickSmooth, 0));
    reg((new MycelTile(BLOCK_MYCELIUM))->setDestroyTime(0.6f)->setSoundType(SOUND_GRASS));
    reg((new WaterlilyTile(BLOCK_WATERLILY))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    Tile* netherBrick = reg((new Tile(BLOCK_NETHER_BRICK, Material::stone))->setTextureName(TEX_netherBrick)->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new FenceTile(BLOCK_NETHER_FENCE, Material::stone))->setTextureName(TEX_netherBrick)->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg(new StairTile(BLOCK_STAIRS_NETHER_BRICK, netherBrick, 0));
    reg(new NetherStalkTile(BLOCK_NETHER_WART));
    reg(new StairTile(BLOCK_STAIRS_SANDSTONE, sandStone, 0));
    reg(new StairTile(BLOCK_STAIRS_SPRUCE, wood, PLANK_SPRUCE));
    reg(new StairTile(BLOCK_STAIRS_BIRCH, wood, PLANK_BIRCH));
    reg(new StairTile(BLOCK_STAIRS_JUNGLE, wood, PLANK_JUNGLE));

    reg((new WoodSlabTile(BLOCK_WOOD_SLAB_DOUBLE, true))->setDestroyTime(2.0f)->setExplodeable(5)->setSoundType(SOUND_WOOD));
    reg((new WoodSlabTile(BLOCK_WOOD_SLAB, false))->setDestroyTime(2.0f)->setExplodeable(5)->setSoundType(SOUND_WOOD));
    reg((new StoneSlabTile(BLOCK_DOUBLE_SLAB, true))->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new StoneSlabTile(BLOCK_SLAB, false))->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new OreTile(BLOCK_ORE_EMERALD))->setTextureName(TEX_oreEmerald)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    reg((new Tile(BLOCK_EMERALD_BLOCK, Material::metal))->setTextureName(TEX_blockEmerald)->setDestroyTime(5.0f)->setExplodeable(10)->setSoundType(SOUND_METAL));
    reg((new CocoaTile(BLOCK_COCOA))->setDestroyTime(0.2f)->setExplodeable(5)->setSoundType(SOUND_WOOD));
    reg((new SkullTile(BLOCK_SKULL))->setDestroyTime(1.0f)->setSoundType(SOUND_STONE));
    reg(new WallTile(BLOCK_COBBLE_WALL, stoneBrick));

    reg((new RecordPlayerTile(BLOCK_JUKEBOX))->setTextureName(TEX_musicBlock)->setDestroyTime(2.0f)->setExplodeable(10)->setSoundType(SOUND_STONE));
    reg((new FlowerPotTile(BLOCK_FLOWER_POT))->setTextureName(TEX_flowerPot)->setDestroyTime(0.0f)->setSoundType(SOUND_STONE));

    reg((new EnchantmentTableTile(BLOCK_ENCHANTMENT_TABLE))->setDestroyTime(5.0f)->setExplodeable(2000));
    reg((new AnvilTile(BLOCK_ANVIL))->setDestroyTime(5.0f)->setSoundType(SOUND_ANVIL)->setExplodeable(2000));

    reg((new BrewingStandTile(BLOCK_BREWING_STAND))->setTextureName(TEX_brewingStand)->setDestroyTime(0.5f)
        ->setLightEmission(2 / 16.0f)->setSoundType(SOUND_STONE));
    reg((new CauldronTile(BLOCK_CAULDRON))->setTextureName(TEX_cauldron_side)->setDestroyTime(2.0f)->setSoundType(SOUND_STONE));

    reg((new TheEndPortalTile(BLOCK_END_PORTAL))->setLightEmission(1.0f)->setIndestructible()->setExplodeable(6000000));
    reg((new TheEndPortalFrameTile(BLOCK_END_PORTAL_FRAME))->setTextureName(TEX_endframe_side)->setSoundType(SOUND_GLASS)
        ->setLightEmission(2 / 16.0f)->setIndestructible()->setExplodeable(6000000));
    reg((new Tile(BLOCK_END_STONE, Material::stone))->setTextureName(TEX_whiteStone)->setDestroyTime(3.0f)
        ->setExplodeable(15)->setSoundType(SOUND_STONE));

    reg((new EggTile(BLOCK_DRAGON_EGG))->setTextureName(TEX_dragonEgg)->setDestroyTime(3.0f)->setExplodeable(15)
        ->setSoundType(SOUND_STONE)->setLightEmission(2.0f / 16.0f));

    reg((new EnderChestTile(BLOCK_ENDER_CHEST))->setDestroyTime(22.5f)->setExplodeable(1000)
        ->setSoundType(SOUND_STONE)->setLightEmission(0.5f));
    reg((new CarrotTile(BLOCK_CARROTS))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new PotatoTile(BLOCK_POTATOES))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));
    reg((new OreTile(BLOCK_ORE_QUARTZ))->setTextureName(TEX_netherquartz)->setDestroyTime(3.0f)->setExplodeable(5)->setSoundType(SOUND_STONE));
    Tile* quartzBlock = reg((new QuartzBlockTile(BLOCK_QUARTZ_BLOCK))->setSoundType(SOUND_STONE)->setDestroyTime(0.8f));
    reg(new StairTile(BLOCK_STAIRS_QUARTZ, quartzBlock, QZ_DEFAULT));
    reg((new WoolCarpetTile(BLOCK_CARPET))->setDestroyTime(0.1f)->setSoundType(SOUND_CLOTH)->setLightBlock(0));

    reg((new InvisibleBedrockTile(BLOCK_INVISIBLE_BEDROCK))->setIndestructible()->setExplodeable(6000000));
    reg((new HayBlockTile(BLOCK_HAY_BLOCK))->setDestroyTime(0.5f)->setSoundType(SOUND_GRASS));
    reg((new Tile(BLOCK_COAL_BLOCK, Material::metal))->setTextureName(12 | 8 << 4)->setDestroyTime(5.0f)->setExplodeable(10));
    reg((new BeetrootTile(BLOCK_BEETROOT))->setDestroyTime(0.0f)->setSoundType(SOUND_GRASS));

    static const unsigned char kRot3[] = { BLOCK_GRASS, BLOCK_SANDSTONE, BLOCK_TNT, BLOCK_LEAVES };
    static const unsigned char kRotAll[] = { BLOCK_DIRT, BLOCK_OBSIDIAN, BLOCK_CLAY, BLOCK_SNOW_BLOCK,
        BLOCK_TOPSNOW, BLOCK_GLOWSTONE, BLOCK_SAND, BLOCK_NETHERRACK, BLOCK_SPONGE, BLOCK_COAL_BLOCK };
    for (unsigned i = 0; i < sizeof(kRot3); i++)   tiles[kRot3[i]]->rotFaceMask = 3;
    for (unsigned i = 0; i < sizeof(kRotAll); i++) tiles[kRotAll[i]]->rotFaceMask = 255;

    for (int id = 0; id < 256; id++) {
        Tile* t = tiles[id];
        t->useDescriptionId = g_tileUseDescriptionIds[id];
        t->descriptionId    = g_tileDescriptionIds[id];
        t->wallConnect   = t->material->isSolidBlocking() && t->cube &&
                           t->material != &Material::vegetable;
        isEntityTile[id] = (t->getTileEntityType() != 0);
        if (t->asHeavyTile()) callsOnPlace[id] = true;
    }
    callsOnPlace[BLOCK_PUMPKIN] = callsOnPlace[BLOCK_PUMPKIN_LIT] = true;
    markRedstoneOnPlace();
    callsOnPlace[BLOCK_TNT] = true;

    callsOnPlace[BLOCK_DRAGON_EGG] = true;
    callsOnPlace[BLOCK_TORCH] = true;
    callsOnPlace[BLOCK_RAIL] = callsOnPlace[BLOCK_GOLDEN_RAIL] = callsOnPlace[BLOCK_DETECTOR_RAIL] =
        callsOnPlace[BLOCK_ACTIVATOR_RAIL] = true;
}

void AnvilTile::falling(FallingTile* entity) { entity->setHurtsEntities(true); }
void AnvilTile::onLand(World*, int x, int y, int z, int) {
    g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.anvil_land", 0.3f,
                      Entity::sharedRandom.nextFloat() * 0.1f + 0.9f);
}
