#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/item/dye_powder_item.h"
#include "world/level/world.h"
#include "world/level/tile/tile.h"
#include "world/item/crafting/recipes.h"

bool DyePowderItem::useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face, float cx, float cy, float cz) {

    if (item->data == DyePowderItem::BROWN) {
        if (worldBlock(world, x, y, z) != BLOCK_LOG ||
            (worldData(world, x, y, z) & LOG_TYPE_MASK) != LOG_JUNGLE) return false;
        switch (face) {
            case F_BACK:    z--; break;
            case F_FORWARD: z++; break;
            case F_LEFT:    x--; break;
            case F_RIGHT:   x++; break;
            default:        return false;
        }
        if (worldBlock(world, x, y, z) == BLOCK_AIR) {
            int cocoaData = Tile::tiles[BLOCK_COCOA]->getPlacedOnFaceDataValue(world, x, y, z, face, cx, cy, cz, 0);
            worldSetTileUpdate(world, x, y, z, BLOCK_COCOA, (unsigned char)cocoaData);
            if (player) player->inventory->consumeSelected();
        }
        return true;
    }

    if (item->data != DyePowderItem::WHITE) return false;
    Tile* tile = Tile::tiles[worldBlock(world, x, y, z)];
    if (!tile || !tile->onFertilized(world, x, y, z)) return false;
    if (player) player->inventory->consumeSelected();
    return true;
}

extern const unsigned short g_dyeUseDescriptionIds[16];

unsigned short DyePowderItem::getUseDescriptionId(const ItemInstance* item) const {
    int c = item ? item->data : 0; if (c < 0) c = 0; if (c > 15) c = 15;
    return g_dyeUseDescriptionIds[c];
}
