#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class WaterWorkerEnchantment : public Enchantment {
public:
    WaterWorkerEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::armor_head) {
        setDescriptionId(IDS_ENCHANTMENT_WATER_WORKER);
    }
    virtual int getMinCost(int level) const { return 1; }
    virtual int getMaxCost(int level) const { return getMinCost(level) + 40; }
    virtual int getMaxLevel() const { return 1; }
};
