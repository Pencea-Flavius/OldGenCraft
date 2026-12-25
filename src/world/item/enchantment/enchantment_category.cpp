#include "world/item/enchantment/enchantment_category.h"
#include "world/item/armor_item.h"

const EnchantmentCategory EnchantmentCategory::all;
const EnchantmentCategory EnchantmentCategory::armor;
const EnchantmentCategory EnchantmentCategory::armor_feet;
const EnchantmentCategory EnchantmentCategory::armor_legs;
const EnchantmentCategory EnchantmentCategory::armor_torso;
const EnchantmentCategory EnchantmentCategory::armor_head;
const EnchantmentCategory EnchantmentCategory::weapon;
const EnchantmentCategory EnchantmentCategory::digger;
const EnchantmentCategory EnchantmentCategory::bow;

bool EnchantmentCategory::canEnchant(const Item* item) const {
    if (this == &all) return true;
    if (!item) return false;
    if (item->isArmor()) {
        if (this == &armor) return true;
        const int slot = ((const ArmorItem*)item)->getSlot();
        if (slot == ArmorItem::SLOT_HEAD)  return this == &armor_head;
        if (slot == ArmorItem::SLOT_LEGS)  return this == &armor_legs;
        if (slot == ArmorItem::SLOT_TORSO) return this == &armor_torso;
        if (slot == ArmorItem::SLOT_FEET)  return this == &armor_feet;
        return false;
    }
    if (item->isWeapon()) return this == &weapon;
    if (item->isDigger()) return this == &digger;
    if (item->isBow())    return this == &bow;
    return false;
}
