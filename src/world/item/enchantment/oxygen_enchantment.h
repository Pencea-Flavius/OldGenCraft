#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class OxygenEnchantment : public Enchantment {
public:
    OxygenEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::armor_head) {
        setDescriptionId(IDS_ENCHANTMENT_OXYGEN);
    }
    virtual int getMinCost(int level) const { return 10 * level; }
    virtual int getMaxCost(int level) const { return getMinCost(level) + 30; }
    virtual int getMaxLevel() const { return 3; }
};
