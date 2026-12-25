#pragma once

#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/enchantment_instance.h"
#include "world/item/item_instance.h"
#include "world/item/item.h"

class Entity;
class Mob;
class Player;
struct DamageSource;

struct EnchantmentMap {
    int n = 0;
    unsigned char id[ItemInstance::MAX_ENCHANTMENTS];
    unsigned char lvl[ItemInstance::MAX_ENCHANTMENTS];
    int  find(int e) const { for (int i = 0; i < n; i++) if (id[i] == e) return i; return -1; }
    bool contains(int e) const { return find(e) >= 0; }
    int  get(int e) const { int i = find(e); return i < 0 ? 0 : lvl[i]; }
    void put(int e, int level) {
        int i = find(e);
        if (i >= 0) { lvl[i] = (unsigned char)level; return; }
        if (n < ItemInstance::MAX_ENCHANTMENTS) { id[n] = (unsigned char)e; lvl[n] = (unsigned char)level; n++; }
    }
};

namespace EnchantmentHelper {

    int  getEnchantmentLevel(int enchantmentId, const ItemInstance* piece);
    inline int getEnchantmentLevel(int enchantmentId, const ItemInstance& piece) { return getEnchantmentLevel(enchantmentId, &piece); }
    int  getEnchantmentLevel(int enchantmentId, ItemInstance* const* items, int count);

    EnchantmentMap getEnchantments(const ItemInstance& item);
    void setEnchantments(const EnchantmentMap& enchantments, ItemInstance& item);

    int  getDamageProtection(Mob* mob, const DamageSource& source);
    int  getDamageBonus(Mob* source, Mob* target);
    int  getKnockbackBonus(Mob* source, Mob* target);
    int  getFireAspect(Mob* source);
    int  getOxygenBonus(Player* player);
    int  getDiggingBonus(Player* player);
    int  getDigDurability(Player* player);
    bool hasSilkTouch(Player* player);
    int  getDiggingLootBonus(Player* player);
    int  getKillingLootBonus(Player* player);
    bool hasWaterWorkerBonus(Player* player);
    int  getArmorThorns(Mob* source);

    ItemInstance* getRandomItemWith(int enchantmentId, Mob* source);

    int  getEquipmentLevel(int enchantmentId, Entity* entity);

    int  getAvailableEnchantmentResults(int value, const ItemInstance& item, EnchantmentInstance* out);

    template <class R>
    int getEnchantmentCost(R& random, int slot, int bookcases, const ItemInstance& itemInstance) {
        Item* item = itemInstance.getItem();
        int itemValue = item ? item->getEnchantmentValue() : 0;
        if (itemValue <= 0) return 0;
        if (bookcases > 15) bookcases = 15;
        int selected = random.nextInt(8) + 1 + (bookcases >> 1) + random.nextInt(bookcases + 1);
        if (slot == 0) return (selected / 3) > 1 ? (selected / 3) : 1;
        if (slot == 1) return selected > bookcases * 2 ? selected : bookcases * 2;
        return selected;
    }

    template <class R>
    int weighedPick(R& random, const EnchantmentInstance* items, int n) {
        int total = 0;
        for (int i = 0; i < n; i++) total += items[i].enchantment->getFrequency();
        if (total <= 0) return -1;
        int selection = random.nextInt(total);
        for (int i = 0; i < n; i++) {
            selection -= items[i].enchantment->getFrequency();
            if (selection < 0) return i;
        }
        return -1;
    }

    template <class R>
    int selectEnchantment(R& random, const ItemInstance& itemInstance, int enchantmentCost, EnchantmentInstance* out) {
        Item* item = itemInstance.getItem();
        int itemBonus = item ? item->getEnchantmentValue() : 0;
        if (itemBonus <= 0) return 0;
        itemBonus /= 2;
        itemBonus = 1 + random.nextInt((itemBonus >> 1) + 1) + random.nextInt((itemBonus >> 1) + 1);
        int enchantmentValue = itemBonus + enchantmentCost;
        float deviation = (random.nextFloat() + random.nextFloat() - 1.0f) * .15f;
        int realValue = (int)((float)enchantmentValue * (1.0f + deviation) + .5f);
        if (realValue < 1) realValue = 1;

        EnchantmentInstance available[32];
        int n = getAvailableEnchantmentResults(realValue, itemInstance, available);
        if (n == 0) return 0;
        int pick = weighedPick(random, available, n);
        if (pick < 0) return 0;
        int count = 0;
        out[count++] = available[pick];
        int bonusChance = realValue;
        while (random.nextInt(50) <= bonusChance) {
            int k = 0;
            for (int i = 0; i < n; i++) {
                bool valid = true;
                for (int r = 0; r < count; r++)
                    if (!out[r].enchantment->isCompatibleWith(available[i].enchantment)) { valid = false; break; }
                if (valid) available[k++] = available[i];
            }
            n = k;
            if (n > 0 && count < ItemInstance::MAX_ENCHANTMENTS) {
                int next = weighedPick(random, available, n);
                if (next >= 0) out[count++] = available[next];
            }
            bonusChance >>= 1;
        }
        return count;
    }

    void addStoredEnchantment(ItemInstance& book, const EnchantmentInstance& e);

    template <class R>
    void enchantItem(R& random, ItemInstance& itemInstance, int enchantmentCost) {
        EnchantmentInstance picks[ItemInstance::MAX_ENCHANTMENTS];
        int n = selectEnchantment(random, itemInstance, enchantmentCost, picks);
        bool isBook = itemInstance.id == ITEM_BOOK;
        if (isBook) itemInstance.id = ITEM_ENCHANTED_BOOK;
        for (int i = 0; i < n; i++) {
            if (isBook) addStoredEnchantment(itemInstance, picks[i]);
            else        itemInstance.enchant(picks[i].enchantment->id, picks[i].level);
        }
    }
}
