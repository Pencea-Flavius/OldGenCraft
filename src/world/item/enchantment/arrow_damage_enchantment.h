#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class ArrowDamageEnchantment : public Enchantment {
public:
    ArrowDamageEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::bow) {
        setDescriptionId(IDS_ENCHANTMENT_ARROW_DAMAGE);
    }
    virtual int getMinCost(int level) const { return 1 + (level - 1) * 10; }
    virtual int getMaxCost(int level) const { return getMinCost(level) + 15; }
    virtual int getMaxLevel() const { return 5; }
};
