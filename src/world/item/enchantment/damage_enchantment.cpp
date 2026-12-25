#include "world/item/enchantment/damage_enchantment.h"
#include "world/item/item_instance.h"
#include "world/item/item.h"
#include "world/entity/mob.h"
#include "client/gui/strings.h"
#include "util/mth.h"

static const int names[] = { IDS_ENCHANTMENT_DAMAGE_ALL, IDS_ENCHANTMENT_DAMAGE_UNDEAD, IDS_ENCHANTMENT_DAMAGE_ARTHROPODS };
static const int minCost[] = { 1, 5, 5 };
static const int levelCost[] = { 11, 8, 8 };
static const int levelCostSpan[] = { 20, 20, 20 };

int DamageEnchantment::getMinCost(int level) const { return minCost[type] + (level - 1) * levelCost[type]; }
int DamageEnchantment::getMaxCost(int level) const { return getMinCost(level) + levelCostSpan[type]; }
int DamageEnchantment::getDescriptionId() const { return names[type]; }

int DamageEnchantment::getDamageBonus(int level, Mob* target) const {
    if (type == ALL) return Mth::floor(level * 2.75f);
    if (type == UNDEAD && target->getMobType() == Mob::UNDEAD) return Mth::floor(level * 4.5f);
    if (type == ARTHROPODS && target->getMobType() == Mob::ARTHROPOD) return Mth::floor(level * 4.5f);
    return 0;
}

bool DamageEnchantment::isCompatibleWith(const Enchantment* other) const {
    return !(other && other->id >= DAMAGE_BONUS && other->id <= DAMAGE_BONUS_ARTHROPODS);
}

bool DamageEnchantment::canEnchant(const ItemInstance& item) const {
    Item* it = item.getItem();
    if (it && it->isHatchet()) return true;
    return Enchantment::canEnchant(item);
}
