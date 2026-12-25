#pragma once

class Item;

class EnchantmentCategory {
public:
    static const EnchantmentCategory all, armor, armor_feet, armor_legs, armor_torso,
                                     armor_head, weapon, digger, bow;
    bool canEnchant(const Item* item) const;
};
