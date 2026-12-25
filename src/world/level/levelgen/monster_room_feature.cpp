
#include "world/level/levelgen/monster_room_feature.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/tile/material.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/item/item.h"
#include "world/item/bucket_item.h"
#include "world/item/crafting/recipes.h"
#include "world/item/enchanted_book_item.h"

static const Material& materialAt(World* w, int x, int y, int z) {
    return materialOf(worldBlock(w, x, y, z));
}
static bool isEmptyTile(World* w, int x, int y, int z) { return worldBlock(w, x, y, z) == 0; }

ItemInstance monsterRoomRandomItem(gen::Random& random) {
    const ItemInstance none;
    int type = random.nextInt(12);
    if (type == 0) return ItemInstance(ITEM_SADDLE, 1, 0);
    if (type == 1) return ItemInstance(ITEM_IRON_INGOT, (short)(random.nextInt(4) + 1), 0);
    if (type == 2) return ItemInstance(ITEM_BREAD, 1, 0);
    if (type == 3) return ItemInstance(ITEM_WHEAT, (short)(random.nextInt(4) + 1), 0);
    if (type == 4) return ItemInstance(ITEM_GUNPOWDER, (short)(random.nextInt(4) + 1), 0);
    if (type == 5) return ItemInstance(ITEM_STRING, (short)(random.nextInt(4) + 1), 0);
    if (type == 6) return ItemInstance(ITEM_BUCKET, 1, BUCKET_EMPTY);
    if (type == 7 && random.nextInt(100) == 0) return ItemInstance(ITEM_GOLDEN_APPLE, 1, 0);
    if (type == 8 && random.nextInt(2) == 0)
        return ItemInstance(ITEM_REDSTONE, (short)(random.nextInt(4) + 1), 0);
    if (type == 9 && random.nextInt(10) == 0)
        return ItemInstance((short)(ITEM_RECORD_13 + random.nextInt(2)), 1, 0);
    if (type == 10) return ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BROWN);
    if (type == 11) return EnchantedBookItem::createForRandomLoot(random);
    return none;
}

const char* monsterRoomRandomEntityId(gen::Random& random) {
    int id = random.nextInt(4);
    if (id == 0) return "Skeleton";
    if (id == 1) return "Zombie";
    if (id == 2) return "Zombie";
    if (id == 3) return "Spider";
    return "";
}

bool monsterRoomFeature(World* w, gen::Random& random, int x, int y, int z) {
    int hr = 3;
    int xr = random.nextInt(2) + 2;
    int zr = random.nextInt(2) + 2;

    int holeCount = 0;
    for (int xx = x - xr - 1; xx <= x + xr + 1; xx++) {
        for (int yy = y - 1; yy <= y + hr + 1; yy++) {
            for (int zz = z - zr - 1; zz <= z + zr + 1; zz++) {
                const Material& m = materialAt(w, xx, yy, zz);
                if (yy == y - 1 && !m.isSolid()) return false;
                if (yy == y + hr + 1 && !m.isSolid()) return false;

                if (xx == x - xr - 1 || xx == x + xr + 1 || zz == z - zr - 1 || zz == z + zr + 1) {
                    if (yy == y && isEmptyTile(w, xx, yy, zz) && isEmptyTile(w, xx, yy + 1, zz)) {
                        holeCount++;
                    }
                }
            }
        }
    }

    if (holeCount < 1 || holeCount > 5) return false;

    for (int xx = x - xr - 1; xx <= x + xr + 1; xx++) {
        for (int yy = y + hr; yy >= y - 1; yy--) {
            for (int zz = z - zr - 1; zz <= z + zr + 1; zz++) {
                if (xx == x - xr - 1 || yy == y - 1 || zz == z - zr - 1 || xx == x + xr + 1 || yy == y + hr + 1 || zz == z + zr + 1) {
                    if (yy >= 0 && !materialAt(w, xx, yy - 1, zz).isSolid()) {
                        gen::genSet(w, xx, yy, zz, 0);
                    } else if (materialAt(w, xx, yy, zz).isSolid()) {
                        if (yy == y - 1 && random.nextInt(4) != 0) {
                            gen::genSet(w, xx, yy, zz, BLOCK_MOSSY_COBBLE);
                        } else {
                            gen::genSet(w, xx, yy, zz, BLOCK_COBBLESTONE);
                        }
                    }
                } else {
                    gen::genSet(w, xx, yy, zz, 0);
                }
            }
        }
    }

    for (int cc = 0; cc < 2; cc++) {
        for (int i = 0; i < 3; i++) {
            int xc = x + random.nextInt(xr * 2 + 1) - xr;
            int yc = y;
            int zc = z + random.nextInt(zr * 2 + 1) - zr;
            if (!isEmptyTile(w, xc, yc, zc)) continue;

            int count = 0;
            if (materialAt(w, xc - 1, yc, zc).isSolid()) count++;
            if (materialAt(w, xc + 1, yc, zc).isSolid()) count++;
            if (materialAt(w, xc, yc, zc - 1).isSolid()) count++;
            if (materialAt(w, xc, yc, zc + 1).isSolid()) count++;

            if (count != 1) continue;

            gen::genSet(w, xc, yc, zc, BLOCK_CHEST);
            TileEntity* te = g_level.getTileEntity(xc, yc, zc);
            if (te && te->type == TE_CHEST) {
                ChestTileEntity* chest = (ChestTileEntity*)te;
                for (int j = 0; j < 8; j++) {
                    ItemInstance item = monsterRoomRandomItem(random);

                    if (!item.isNull()) chest->container.setItem(random.nextInt(ChestTileEntity::CONTAINER_SIZE), &item);
                }
            }
            break;
        }
    }

    gen::genSet(w, x, y, z, BLOCK_MOB_SPAWNER);
    TileEntity* te = g_level.getTileEntity(x, y, z);
    if (te && te->type == TE_MOB_SPAWNER)
        ((MobSpawnerTileEntity*)te)->setEntityId(monsterRoomRandomEntityId(random));

    return true;
}
