#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class DiggingEnchantment : public Enchantment {
public:
    DiggingEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::digger) {
        setDescriptionId(IDS_ENCHANTMENT_DIGGING);
    }
    virtual int getMinCost(int level) const { return 1 + 10 * (level - 1); }
    virtual int getMaxCost(int level) const { return Enchantment::getMinCost(level) + 50; }
    virtual int getMaxLevel() const { return 5; }

    virtual bool canEnchant(const ItemInstance& item) const;
};
