#ifndef MCPSP_WORLD_ITEM_RECORD_ITEM_H
#define MCPSP_WORLD_ITEM_RECORD_ITEM_H

#include "world/item/item.h"
#include "client/gui/strings.h"

class RecordItem : public Item {
public:

    explicit RecordItem(short id) : Item(id) { maxStackSize = 1; useDescriptionId = IDS_DESC_RECORD; }
    virtual int getRarityColor(const ItemInstance&) const { return RARITY_RARE; }
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face,
                       float clickX, float clickY, float clickZ);
};

const char* recordName(short id);
inline bool isRecord(short id) { return id >= ITEM_RECORD_13 && id <= ITEM_RECORD_WHERE_ARE_WE_NOW; }

#endif
