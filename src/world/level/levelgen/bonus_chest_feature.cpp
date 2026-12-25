
#include "world/level/levelgen/bonus_chest_feature.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/levelgen/structure/structure_piece.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/item/item.h"
#include "world/item/dye_powder_item.h"
#include <ctime>

using structure::WeighedTreasure;
using structure::WeighedTreasureArray;

static WeighedTreasure s_bonusItems[] = {
    WeighedTreasure(ITEM_STICK, 0, 1, 3, 10),
    WeighedTreasure(BLOCK_PLANKS, 0, 1, 3, 10),
    WeighedTreasure(BLOCK_LOG, 0, 1, 3, 10),
    WeighedTreasure(ITEM_HATCHET_STONE, 0, 1, 1, 3),
    WeighedTreasure(ITEM_HATCHET_WOOD, 0, 1, 1, 5),
    WeighedTreasure(ITEM_PICKAXE_STONE, 0, 1, 1, 3),
    WeighedTreasure(ITEM_PICKAXE_WOOD, 0, 1, 1, 5),
    WeighedTreasure(ITEM_APPLE, 0, 2, 3, 5),
    WeighedTreasure(ITEM_BREAD, 0, 2, 3, 3),
    WeighedTreasure(BLOCK_SAPLING, 0, 4, 4, 2),
    WeighedTreasure(BLOCK_SAPLING, 1, 4, 4, 2),
    WeighedTreasure(BLOCK_SAPLING, 2, 4, 4, 2),
    WeighedTreasure(BLOCK_SAPLING, 3, 4, 4, 4),
    WeighedTreasure(ITEM_SEEDS_MELON, 0, 1, 2, 3),
    WeighedTreasure(ITEM_SEEDS_PUMPKIN, 0, 1, 2, 3),
    WeighedTreasure(BLOCK_CACTUS, 0, 1, 2, 3),
    WeighedTreasure(ITEM_DYE_POWDER, DyePowderItem::BROWN, 1, 2, 2),
    WeighedTreasure(ITEM_POTATO, 0, 1, 2, 3),
    WeighedTreasure(ITEM_CARROT, 0, 1, 2, 3),
    WeighedTreasure(BLOCK_MUSHROOM_BROWN, 0, 1, 2, 2),
};

static bool isEmptyTile(Level* l, int x, int y, int z) { return l->getTile(x, y, z) == 0; }

static bool place(Level* level, gen::Random& random, const WeighedTreasureArray& treasure, int numRolls,
                  int x, int y, int z, bool force) {
    if (!force) {
        int t = 0;
        while (((t = level->getTile(x, y, z)) == 0 || t == BLOCK_LEAVES) && y > 1) y--;
        if (y < 1) return false;
        y++;
    }
    for (int i = 0; i < 4; i++) {
        int x2, y2, z2;
        if (force) {
            x2 = x; y2 = y - 1; z2 = z;
        } else {
            x2 = x + random.nextInt(4) - random.nextInt(4);
            y2 = y + random.nextInt(3) - random.nextInt(3);
            z2 = z + random.nextInt(4) - random.nextInt(4);
        }
        if (force || (isEmptyTile(level, x2, y2, z2) && level->isTopSolidBlocking(x2, y2 - 1, z2))) {
            level->setTile(x2, y2, z2, BLOCK_CHEST);
            TileEntity* te = level->getTileEntity(x2, y2, z2);
            if (te && te->type == TE_CHEST) {
                ChestTileEntity* chest = static_cast<ChestTileEntity*>(te);
                structure::addChestItems(&random, treasure, &chest->container, numRolls);
                chest->isBonusChest = true;
            }

            if (isEmptyTile(level, x2 - 1, y2, z2) && level->isTopSolidBlocking(x2 - 1, y2 - 1, z2))
                level->setTile(x2 - 1, y2, z2, BLOCK_TORCH);
            if (isEmptyTile(level, x2 + 1, y2, z2) && level->isTopSolidBlocking(x2 - 1, y2 - 1, z2))
                level->setTile(x2 + 1, y2, z2, BLOCK_TORCH);
            if (isEmptyTile(level, x2, y2, z2 - 1) && level->isTopSolidBlocking(x2 - 1, y2 - 1, z2))
                level->setTile(x2, y2, z2 - 1, BLOCK_TORCH);
            if (isEmptyTile(level, x2, y2, z2 + 1) && level->isTopSolidBlocking(x2 - 1, y2 - 1, z2))
                level->setTile(x2, y2, z2 + 1, BLOCK_TORCH);
            return true;
        }
    }
    return false;
}

void generateBonusItemsNearSpawn(Level* level) {
    const int xs = level->spawnX, zs = level->spawnZ;

    WeighedTreasureArray treasure;
    for (unsigned i = 0; i < sizeof(s_bonusItems) / sizeof(s_bonusItems[0]); i++) treasure.push_back(&s_bonusItems[i]);
    gen::Random random((long long)time(0));
    for (int attempt = 0; attempt < 16; attempt++) {
        int x = xs + random.nextInt(6) - random.nextInt(6);
        int z = zs + random.nextInt(6) - random.nextInt(6);
        int y = gen::genTopSolidBlock(level->w, x, z) + 1;
        if (place(level, random, treasure, 16, x, y, z, attempt == 15)) break;
    }
}
