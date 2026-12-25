#include "world/item/enchantment/dig_durability_enchantment.h"
#include "world/item/item_instance.h"
#include "world/item/item.h"
#include "world/level/levelgen/Random.h"
#include "client/gui/strings.h"

DigDurabilityEnchantment::DigDurabilityEnchantment(int id, int frequency)
    : Enchantment(id, frequency, &EnchantmentCategory::digger) {
    setDescriptionId(IDS_ENCHANTMENT_DURABILITY);
}

bool DigDurabilityEnchantment::canEnchant(const ItemInstance& item) const {
    if (item.isDamageableItem()) return true;
    return Enchantment::canEnchant(item);
}

bool DigDurabilityEnchantment::shouldIgnoreDurabilityDrop(const ItemInstance& item, int level, Random& random) {
    Item* it = item.getItem();
    if (it && it->isArmor() && random.nextFloat() < 0.6f) return false;
    return random.nextInt(level + 1) > 0;
}
