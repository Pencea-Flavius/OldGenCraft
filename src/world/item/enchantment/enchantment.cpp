#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/protection_enchantment.h"
#include "world/item/enchantment/oxygen_enchantment.h"
#include "world/item/enchantment/water_worker_enchantment.h"
#include "world/item/enchantment/thorns_enchantment.h"
#include "world/item/enchantment/damage_enchantment.h"
#include "world/item/enchantment/knockback_enchantment.h"
#include "world/item/enchantment/fire_aspect_enchantment.h"
#include "world/item/enchantment/loot_bonus_enchantment.h"
#include "world/item/enchantment/digging_enchantment.h"
#include "world/item/enchantment/untouching_enchantment.h"
#include "world/item/enchantment/dig_durability_enchantment.h"
#include "world/item/enchantment/arrow_damage_enchantment.h"
#include "world/item/enchantment/arrow_knockback_enchantment.h"
#include "world/item/enchantment/arrow_fire_enchantment.h"
#include "world/item/enchantment/arrow_infinite_enchantment.h"
#include "world/item/item_instance.h"
#include "world/item/item.h"
#include "client/gui/strings.h"
#include <stdio.h>

Enchantment* Enchantment::enchantments[256];
Enchantment* Enchantment::validEnchantments[32];
int Enchantment::validEnchantmentCount = 0;

void Enchantment::staticCtor() {
    if (validEnchantmentCount) return;
    new ProtectionEnchantment(0, FREQ_COMMON, ProtectionEnchantment::ALL);
    new ProtectionEnchantment(1, FREQ_UNCOMMON, ProtectionEnchantment::FIRE);
    new ProtectionEnchantment(2, FREQ_UNCOMMON, ProtectionEnchantment::FALL);
    new ProtectionEnchantment(3, FREQ_RARE, ProtectionEnchantment::EXPLOSION);
    new ProtectionEnchantment(4, FREQ_UNCOMMON, ProtectionEnchantment::PROJECTILE);
    new OxygenEnchantment(5, FREQ_RARE);
    new WaterWorkerEnchantment(6, FREQ_RARE);
    new ThornsEnchantment(7, FREQ_VERY_RARE);
    new DamageEnchantment(16, FREQ_COMMON, DamageEnchantment::ALL);
    new DamageEnchantment(17, FREQ_UNCOMMON, DamageEnchantment::UNDEAD);
    new DamageEnchantment(18, FREQ_UNCOMMON, DamageEnchantment::ARTHROPODS);
    new KnockbackEnchantment(19, FREQ_UNCOMMON);
    new FireAspectEnchantment(20, FREQ_RARE);
    new LootBonusEnchantment(21, FREQ_RARE, &EnchantmentCategory::weapon);
    new DiggingEnchantment(32, FREQ_COMMON);
    new UntouchingEnchantment(33, FREQ_VERY_RARE);
    new DigDurabilityEnchantment(34, FREQ_UNCOMMON);
    new LootBonusEnchantment(35, FREQ_RARE, &EnchantmentCategory::digger);
    new ArrowDamageEnchantment(48, FREQ_COMMON);
    new ArrowKnockbackEnchantment(49, FREQ_RARE);
    new ArrowFireEnchantment(50, FREQ_RARE);
    new ArrowInfiniteEnchantment(51, FREQ_VERY_RARE);
    for (int i = 0; i < 256; i++)
        if (enchantments[i]) validEnchantments[validEnchantmentCount++] = enchantments[i];
}

Enchantment::Enchantment(int id, int frequency, const EnchantmentCategory* category)
    : id(id), category(category), frequency(frequency) {
    enchantments[id] = this;
}

bool Enchantment::canEnchant(const ItemInstance& item) const {
    return category->canEnchant(item.getItem());
}

const char* Enchantment::getLevelString(int level) {
    switch (level) {
        case 2:  return getString(IDS_ENCHANTMENT_LEVEL_2);
        case 3:  return getString(IDS_ENCHANTMENT_LEVEL_3);
        case 4:  return getString(IDS_ENCHANTMENT_LEVEL_4);
        case 5:  return getString(IDS_ENCHANTMENT_LEVEL_5);
        case 6:  return getString(IDS_ENCHANTMENT_LEVEL_6);
        case 7:  return getString(IDS_ENCHANTMENT_LEVEL_7);
        case 8:  return getString(IDS_ENCHANTMENT_LEVEL_8);
        case 9:  return getString(IDS_ENCHANTMENT_LEVEL_9);
        case 10: return getString(IDS_ENCHANTMENT_LEVEL_10);
        default: return getString(IDS_ENCHANTMENT_LEVEL_1);
    }
}

void Enchantment::getFullname(int level, char* out, int outSize) const {
    snprintf(out, outSize, "%s %s", getString(getDescriptionId()), getLevelString(level));
}

bool DiggingEnchantment::canEnchant(const ItemInstance& item) const {
    if (item.id == ITEM_SHEARS) return true;
    return Enchantment::canEnchant(item);
}

bool UntouchingEnchantment::canEnchant(const ItemInstance& item) const {
    if (item.id == ITEM_SHEARS) return true;
    return Enchantment::canEnchant(item);
}
