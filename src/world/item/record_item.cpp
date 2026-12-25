#include "world/item/record_item.h"
#include "world/item/item_instance.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/level/tile/tile_behavior.h"

static const char* const kRecordNames[12] = {
    "13", "cat", "blocks", "chirp", "far", "mall", "mellohi",
    "stal", "strad", "ward", "11", "where are we now"
};

const char* recordName(short id) {
    return isRecord(id) ? kRecordNames[id - ITEM_RECORD_13] : 0;
}

bool RecordItem::useOn(ItemInstance*, Player* player, World* world, int x, int y, int z, int,
                       float, float, float) {
    if (!recordPlayerInsert(world, x, y, z, id)) return false;
    if (player) player->inventory->consumeSelected();
    return true;
}
