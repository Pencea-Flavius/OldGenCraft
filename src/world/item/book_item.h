#ifndef MCPSP_WORLD_ITEM_BOOK_ITEM_H
#define MCPSP_WORLD_ITEM_BOOK_ITEM_H

#include "world/item/item.h"
#include "world/item/item_instance.h"

class BookItem : public Item {
public:
    BookItem(short id, int icon) : Item(id), icon(icon) {}
    virtual bool isEnchantable(const ItemInstance& item) const { return item.count == 1; }
    virtual int  getEnchantmentValue() const { return 1; }
    virtual int  getIcon(short) const { return icon; }
private:
    int icon;
};

#endif
