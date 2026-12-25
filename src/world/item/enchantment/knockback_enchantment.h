#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class KnockbackEnchantment : public Enchantment {
public:
    KnockbackEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::weapon) {
        setDescriptionId(IDS_ENCHANTMENT_KNOCKBACK);
    }
    virtual int getMinCost(int level) const { return 5 + 20 * (level - 1); }
    virtual int getMaxCost(int level) const { return Enchantment::getMinCost(level) + 50; }
    virtual int getMaxLevel() const { return 2; }
};
