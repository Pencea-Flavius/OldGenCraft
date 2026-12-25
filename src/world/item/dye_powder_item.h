#ifndef MCPSP_WORLD_ITEM_DYE_POWDER_ITEM_H
#define MCPSP_WORLD_ITEM_DYE_POWDER_ITEM_H

#include "world/item/item.h"

class DyePowderItem : public Item {
public:

    static const int BLACK = 0;
    static const int RED = 1;
    static const int GREEN = 2;
    static const int BROWN = 3;
    static const int BLUE = 4;
    static const int PURPLE = 5;
    static const int CYAN = 6;
    static const int SILVER = 7;
    static const int GRAY = 8;
    static const int PINK = 9;
    static const int LIME = 10;
    static const int YELLOW = 11;
    static const int LIGHT_BLUE = 12;
    static const int MAGENTA = 13;
    static const int ORANGE = 14;
    static const int WHITE = 15;

    DyePowderItem(short id) : Item(id) {
        maxStackSize = 64;
        maxDamage = 0;
    }
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face, float, float, float);

    virtual unsigned short getUseDescriptionId(const ItemInstance* item) const;

    virtual int  getIcon(short data) const {
        int c = data; if (c < 0) c = 0; if (c > 15) c = 15;
        return 78 + (c % 8) * 16 + (c / 8);
    }
};

#endif
