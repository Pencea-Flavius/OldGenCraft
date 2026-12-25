#ifndef MCPSP_WORLD_ITEM_ENCHANTED_BOOK_ITEM_H
#define MCPSP_WORLD_ITEM_ENCHANTED_BOOK_ITEM_H

#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/enchantment_helper.h"

class EnchantedBookItem : public Item {
public:
    EnchantedBookItem(short id, int icon) : Item(id), icon(icon) { maxStackSize = 1; }
    virtual bool isFoil(const ItemInstance*) const { return true; }
    virtual bool isEnchantable(const ItemInstance&) const { return false; }
    virtual int  getIcon(short) const { return icon; }

    virtual int  getRarityColor(const ItemInstance& item) const {
        return (item.storedEnch && item.enchCount) ? RARITY_UNCOMMON : Item::getRarityColor(item);
    }

    static ItemInstance createForEnchantment(const EnchantmentInstance& e) {
        ItemInstance book(ITEM_ENCHANTED_BOOK, 1, 0);
        EnchantmentHelper::addStoredEnchantment(book, e);
        return book;
    }

    template <class R>
    static ItemInstance createForRandomLoot(R& random) {
        Enchantment* e = Enchantment::validEnchantments[random.nextInt(Enchantment::validEnchantmentCount)];
        int lo = e->getMinLevel(), hi = e->getMaxLevel();
        int level = lo >= hi ? lo : lo + random.nextInt(hi - lo + 1);
        return createForEnchantment(EnchantmentInstance(e, level));
    }
private:
    int icon;
};

#endif
