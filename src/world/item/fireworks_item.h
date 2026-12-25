#ifndef MCPSP_WORLD_ITEM_FIREWORKS_ITEM_H
#define MCPSP_WORLD_ITEM_FIREWORKS_ITEM_H

#include "world/item/item.h"

class FireworksItem : public Item {
public:
    FireworksItem(short id, int icon) : Item(id), icon(icon) {}
    virtual int  getIcon(short) const { return icon; }
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face,
                       float clickX, float clickY, float clickZ);
private:
    int icon;
};

class WrittenBookItem : public Item {
public:
    WrittenBookItem(short id, int icon) : Item(id), icon(icon) { maxStackSize = 1; }
    virtual int  getIcon(short) const { return icon; }
    virtual bool isFoil(const ItemInstance*) const { return id == ITEM_WRITTEN_BOOK; }
    virtual void use(ItemInstance* item, Player* player, World* world);
private:
    int icon;
};

class NetherStarItem : public Item {
public:
    NetherStarItem(short id, int icon) : Item(id), icon(icon) {}
    virtual int  getIcon(short) const { return icon; }
    virtual bool isFoil(const ItemInstance*) const { return true; }
private:
    int icon;
};

#endif
