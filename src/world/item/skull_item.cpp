
#include "net/net_game.h"
#include "world/item/skull_item.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "world/entity/boss/wither_boss.h"
#include "util/mth.h"
#include <cmath>

extern Level g_level;

static const int kPortFaceToFacing[6] = { 4, 5, 0, 1, 2, 3 };

SkullItem::SkullItem(short id) : Item(id) {
    maxDamage = 0;
}

bool SkullItem::useOn(ItemInstance* item, Player* player, World* world,
                      int x, int y, int z, int face, float, float, float) {
    const int facing = (face >= 0 && face < 6) ? kPortFaceToFacing[face] : 0;
    if (facing == 0) return false;
    if (!materialOf(worldBlock(world, x, y, z)).isSolid()) return false;

    x += kFaceNeighbor[face][0];
    y += kFaceNeighbor[face][1];
    z += kFaceNeighbor[face][2];

    if (!Tile::tiles[BLOCK_SKULL]->mayPlace(world, x, y, z)) return false;

    worldSetBlockAndData(world, x, y, z, BLOCK_SKULL, (unsigned char)facing);
    worldNotifyNeighborsChanged(world, x, y, z);
    worldUpdateLights(world);
    worldRebuildAroundNow(world, x, y, z);

    int rot = 0;
    if (facing == 1 && player) rot = Mth::floor((player->yRot * 16) / 360 + 0.5f) & 15;

    TileEntity* te = g_level.getTileEntity(x, y, z);
    if (te && te->type == TE_SKULL) {
        int type = item->data;
        if (type < 0 || type >= SKULL_TYPE_COUNT) type = SKULL_SKELETON;
        ((SkullTileEntity*)te)->setSkullType(type);
        ((SkullTileEntity*)te)->setRotation(rot);
        if (g_netHost || g_netClient) netTileChanged(x, y, z);
        if (type == SKULL_WITHER) witherTrySummon(world, x, y, z);
    }

    if (player) player->inventory->consumeSelected();
    return true;
}
