#ifndef MCPSP_WORLD_ITEM_MAP_ITEM_H
#define MCPSP_WORLD_ITEM_MAP_ITEM_H

#include "world/item/item.h"

class MapItemSavedData;

class MapItem : public Item {
public:
    static const int IMAGE_WIDTH  = 128;
    static const int IMAGE_HEIGHT = 128;

    explicit MapItem(short id);

    virtual int getIcon(short) const;

    static MapItemSavedData* getSavedData(short idNum, Level* level);
    MapItemSavedData* getSavedData(ItemInstance* item, Level* level) const;
    void update(Level* level, Entity* player, MapItemSavedData* data) const;

    static void scan(const World* w, float playerX, float playerZ, bool hasCeiling, MapItemSavedData* data);

    static int dominantTile(const int* samples, int n);
    virtual void inventoryTick(ItemInstance* item, Level* level, Entity* owner, int slot, bool selected);
    virtual void onCraftedBy(ItemInstance* item, Level* level, Player* player);

    static void giveNewPlayerMap(Level* level, Player* player);

    static int  placementScale();
    static void placementCentre(double px, double pz, int scale, int* cx, int* cz);
};

#endif
