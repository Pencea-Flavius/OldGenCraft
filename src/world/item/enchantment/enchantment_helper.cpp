#include "world/item/enchantment/enchantment_helper.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/damagesource/damage_source.h"
#include "world/level/levelgen/Random.h"

namespace EnchantmentHelper {

static Random random;

int getEnchantmentLevel(int enchantmentId, const ItemInstance* piece) {
    if (!piece || piece->isNull() || !piece->isEnchanted()) return 0;
    for (int i = 0; i < piece->enchCount; i++)
        if (piece->ench[i][0] == enchantmentId) return piece->ench[i][1];
    return 0;
}

int getEnchantmentLevel(int enchantmentId, ItemInstance* const* items, int count) {
    int bestLevel = 0;
    for (int i = 0; i < count; i++) {
        int newLevel = getEnchantmentLevel(enchantmentId, items[i]);
        if (newLevel > bestLevel) bestLevel = newLevel;
    }
    return bestLevel;
}

EnchantmentMap getEnchantments(const ItemInstance& item) {
    EnchantmentMap result;

    const bool book = item.id == ITEM_ENCHANTED_BOOK;
    if (item.enchCount && item.storedEnch == book)
        for (int i = 0; i < item.enchCount; i++) result.put(item.ench[i][0], item.ench[i][1]);
    return result;
}

void addStoredEnchantment(ItemInstance& book, const EnchantmentInstance& e) {
    if (!book.storedEnch) book.enchCount = 0;
    book.storedEnch = true;
    for (int i = 0; i < book.enchCount; i++) {
        if (book.ench[i][0] == e.enchantment->id) {
            if (book.ench[i][1] < e.level) book.ench[i][1] = (unsigned char)e.level;
            return;
        }
    }
    if (book.enchCount < ItemInstance::MAX_ENCHANTMENTS) {
        book.ench[book.enchCount][0] = (unsigned char)e.enchantment->id;
        book.ench[book.enchCount][1] = (unsigned char)e.level;
        book.enchCount++;
    }
}

void setEnchantments(const EnchantmentMap& enchantments, ItemInstance& item) {
    if (item.id == ITEM_ENCHANTED_BOOK) {
        for (int i = 0; i < enchantments.n; i++)
            if (Enchantment* e = Enchantment::byId(enchantments.id[i]))
                addStoredEnchantment(item, EnchantmentInstance(e, enchantments.lvl[i]));
        return;
    }
    item.storedEnch = false;
    item.enchCount = 0;
    for (int i = 0; i < enchantments.n; i++) item.enchant(enchantments.id[i], enchantments.lvl[i]);
}

static int armorItems(Player* player, ItemInstance** out) {
    int n = 0;
    for (int i = 0; i < Player::NUM_ARMOR; i++) out[n++] = player->getArmor(i);
    return n;
}

int getDamageProtection(Mob* mob, const DamageSource& source) {
    ItemInstance* armor[Entity::MAX_EQUIPMENT_SLOTS];
    int n = mob->getEquipmentSlots(armor);
    int sum = 0;
    for (int a = 0; a < n; a++) {
        const ItemInstance* piece = armor[a];
        if (!piece || !piece->isEnchanted()) continue;
        for (int i = 0; i < piece->enchCount; i++)
            if (Enchantment* e = Enchantment::byId(piece->ench[i][0]))
                sum += e->getDamageProtection(piece->ench[i][1], source);
    }
    if (sum > 25) sum = 25;
    return ((sum + 1) >> 1) + random.nextInt((sum >> 1) + 1);
}

int getDamageBonus(Mob* source, Mob* target) {
    const ItemInstance* piece = source->getCarriedItem();
    int sum = 0;
    if (piece && !piece->isNull() && piece->isEnchanted())
        for (int i = 0; i < piece->enchCount; i++)
            if (Enchantment* e = Enchantment::byId(piece->ench[i][0]))
                sum += e->getDamageBonus(piece->ench[i][1], target);
    if (sum > 0) return 1 + random.nextInt(sum);
    return 0;
}

int getKnockbackBonus(Mob* source, Mob*) {
    return getEnchantmentLevel(Enchantment::KNOCKBACK, source->getCarriedItem());
}
int getFireAspect(Mob* source) {
    return getEnchantmentLevel(Enchantment::FIRE_ASPECT, source->getCarriedItem());
}
int getOxygenBonus(Player* player) {
    ItemInstance* armor[Player::NUM_ARMOR];
    return getEnchantmentLevel(Enchantment::DROWN_PROTECTION, armor, armorItems(player, armor));
}
int getDiggingBonus(Player* player) {
    return getEnchantmentLevel(Enchantment::DIGGING_BONUS, player->inventory->getSelected());
}
int getDigDurability(Player* player) {
    return getEnchantmentLevel(Enchantment::DIG_DURABILITY, player->inventory->getSelected());
}
bool hasSilkTouch(Player* player) {
    return getEnchantmentLevel(Enchantment::UNTOUCHING, player->inventory->getSelected()) > 0;
}
int getDiggingLootBonus(Player* player) {
    return getEnchantmentLevel(Enchantment::RESOURCE_BONUS, player->inventory->getSelected());
}
int getKillingLootBonus(Player* player) {
    return getEnchantmentLevel(Enchantment::LOOT_BONUS, player->inventory->getSelected());
}
bool hasWaterWorkerBonus(Player* player) {
    ItemInstance* armor[Player::NUM_ARMOR];
    return getEnchantmentLevel(Enchantment::WATER_WORKER, armor, armorItems(player, armor)) > 0;
}

int getEquipmentLevel(int enchantmentId, Entity* entity) {
    ItemInstance* slots[Entity::MAX_EQUIPMENT_SLOTS];
    int n = entity->getEquipmentSlots(slots);
    return getEnchantmentLevel(enchantmentId, slots, n);
}

int getArmorThorns(Mob* source) { return getEquipmentLevel(Enchantment::THORNS, source); }

ItemInstance* getRandomItemWith(int enchantmentId, Mob* source) {
    ItemInstance* slots[Entity::MAX_EQUIPMENT_SLOTS];
    int n = source->getEquipmentSlots(slots);
    for (int i = 0; i < n; i++)
        if (slots[i] && getEnchantmentLevel(enchantmentId, slots[i]) > 0) return slots[i];
    return 0;
}

int getAvailableEnchantmentResults(int value, const ItemInstance& itemInstance, EnchantmentInstance* out) {
    Item* item = itemInstance.getItem();
    const bool isBook = itemInstance.id == ITEM_BOOK;
    int n = 0;
    for (int i = 0; i < 256; i++) {
        Enchantment* e = Enchantment::enchantments[i];
        if (!e) continue;
        if (!e->category->canEnchant(item) && !isBook) continue;
        int found = 0;
        for (int level = e->getMinLevel(); level <= e->getMaxLevel(); level++)
            if (value >= e->getMinCost(level) && value <= e->getMaxCost(level)) found = level;
        if (found) out[n++] = EnchantmentInstance(e, found);
    }
    return n;
}

}
