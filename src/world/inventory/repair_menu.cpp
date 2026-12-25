#include "world/inventory/repair_menu.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/item/item.h"
#include "world/entity/player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

extern Level g_level;

static int lowerUnit(unsigned short c) {
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    return c;
}
static bool equalsIgnoreCase(const unsigned short* a, const unsigned short* b) {
    for (int i = 0;; i++) {
        if (lowerUnit(a[i]) != lowerUnit(b[i])) return false;
        if (a[i] == 0) return true;
    }
}

static int frequencyFee(const Enchantment* e) {
    switch (e->getFrequency()) {
        case Enchantment::FREQ_COMMON:    return 1;
        case Enchantment::FREQ_UNCOMMON:  return 2;
        case Enchantment::FREQ_RARE:      return 4;
        case Enchantment::FREQ_VERY_RARE: return 8;
    }
    return 0;
}

void RepairMenu::createResult(const ItemInstance& input, const ItemInstance& addition, bool creative,
                              const unsigned short* inputHoverName) {
    cost = 0;
    int price = 0, tax = 0, namingCost = 0;
    if (input.isNull()) { result.setNull(); cost = 0; return; }

    ItemInstance res = input;
    EnchantmentMap enchantments = EnchantmentHelper::getEnchantments(res);
    bool usingBook = false;
    tax += input.getBaseRepairCost() + (addition.isNull() ? 0 : addition.getBaseRepairCost());
    repairItemCountCost = 0;

    if (!addition.isNull()) {
        usingBook = addition.id == ITEM_ENCHANTED_BOOK && EnchantmentHelper::getEnchantments(addition).n > 0;
        Item* resItem = res.getItem();
        if (res.isDamageableItem() && resItem && resItem->isValidRepairItem(input, addition)) {
            int repairAmount = res.data < res.getMaxDamage() / 4 ? res.data : res.getMaxDamage() / 4;
            if (repairAmount <= 0) { result.setNull(); cost = 0; return; }
            int count = 0;
            while (repairAmount > 0 && count < addition.count) {
                res.data = (short)(res.data - repairAmount);
                price += (repairAmount / 100 > 1 ? repairAmount / 100 : 1) + enchantments.n;
                repairAmount = res.data < res.getMaxDamage() / 4 ? res.data : res.getMaxDamage() / 4;
                count++;
            }
            repairItemCountCost = count;
        } else if (!usingBook && (res.id != addition.id || !res.isDamageableItem())) {
            result.setNull(); cost = 0; return;
        } else {
            if (res.isDamageableItem() && !usingBook) {
                int remaining1 = input.getMaxDamage() - input.data;
                int remaining2 = addition.getMaxDamage() - addition.data;
                int additional = remaining2 + res.getMaxDamage() * 12 / 100;
                int remaining = remaining1 + additional;
                int resultDamage = res.getMaxDamage() - remaining;
                if (resultDamage < 0) resultDamage = 0;
                if (resultDamage < res.data) {
                    res.data = (short)resultDamage;
                    price += additional / 100 > 1 ? additional / 100 : 1;
                }
            }
            EnchantmentMap additional = EnchantmentHelper::getEnchantments(addition);
            for (int a = 0; a < additional.n; a++) {
                const int id = additional.id[a];
                Enchantment* enchantment = Enchantment::byId(id);
                if (!enchantment) continue;
                const int current = enchantments.get(id);
                int level = additional.lvl[a];
                level = (current == level) ? level + 1 : (level > current ? level : current);
                const int extra = level - current;
                bool compatible = enchantment->canEnchant(input);

                if (creative || input.id == ITEM_ENCHANTED_BOOK) compatible = true;
                for (int e = 0; e < enchantments.n; e++) {
                    const int other = enchantments.id[e];
                    if (other != id && !enchantment->isCompatibleWith(Enchantment::byId(other))) {
                        compatible = false;
                        price += extra;
                    }
                }
                if (!compatible) continue;
                if (level > enchantment->getMaxLevel()) level = enchantment->getMaxLevel();
                enchantments.put(id, level);
                int fee = frequencyFee(enchantment);
                if (usingBook) fee = fee / 2 > 1 ? fee / 2 : 1;
                price += fee * extra;
            }
        }
    }

    if (itemName[0] && !equalsIgnoreCase(itemName, inputHoverName)) {
        namingCost = input.isDamageableItem() ? 7 : input.count * 5;
        price += namingCost;
        if (input.hasCustomHoverName()) tax += namingCost / 2;
        res.setHoverName(itemName);
    }

    int count = 0;
    for (int e = 0; e < enchantments.n; e++) {
        Enchantment* enchantment = Enchantment::byId(enchantments.id[e]);
        if (!enchantment) continue;
        int fee = frequencyFee(enchantment);
        count++;
        if (usingBook) fee = fee / 2 > 1 ? fee / 2 : 1;
        tax += count + enchantments.lvl[e] * fee;
    }
    if (usingBook) tax = tax / 2 > 1 ? tax / 2 : 1;
    cost = tax + price;
    bool none = false;
    if (price <= 0) none = true;

    if (namingCost == price && namingCost > 0 && cost >= 40) cost = 39;
    if (cost >= 40 && !creative) none = true;
    if (none) { result.setNull(); return; }

    int baseCost = res.getBaseRepairCost();
    if (!addition.isNull() && baseCost < addition.getBaseRepairCost()) baseCost = addition.getBaseRepairCost();
    if (res.hasCustomHoverName()) baseCost -= 9;
    if (baseCost < 0) baseCost = 0;
    baseCost += 2;
    res.setRepairCost(baseCost);
    EnchantmentHelper::setEnchantments(enchantments, res);
    result = res;
}

void RepairMenu::setItemName(const unsigned short* name) {
    int i = 0;
    for (; i < ItemInstance::MAX_NAME && name[i]; i++) itemName[i] = name[i];
    itemName[i] = 0;
    if (!result.isNull()) result.setHoverName(itemName);
}

void RepairMenu::onTake(World* w, Player* player, bool creative, ItemInstance& input, ItemInstance& addition) {
    if (!creative) player->withdrawExperienceLevels(cost);
    input.setNull();
    if (repairItemCountCost > 0 && !addition.isNull() && addition.count > repairItemCountCost)
        addition.count = (short)(addition.count - repairItemCountCost);
    else
        addition.setNull();
    cost = 0;
    const float pitch = Entity::sharedRandom.nextFloat() * 0.1f + 0.9f;
    if (!creative && worldBlock(w, x, y, z) == BLOCK_ANVIL && Entity::sharedRandom.nextFloat() < 0.12f) {
        const int data = worldData(w, x, y, z);
        const int dir = data & 0x3;
        int dmg = data >> 2;
        if (++dmg > 2) {
            worldSetBlockAndData(w, x, y, z, BLOCK_AIR, 0);
            worldNotifyNeighborsChanged(w, x, y, z);
            g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.anvil_break", 1.0f, pitch);
        } else {
            worldSetData(w, x, y, z, (unsigned char)(dir | (dmg << 2)));
            g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.anvil_use", 1.0f, pitch);
        }
    } else {
        g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.anvil_use", 1.0f, pitch);
    }
}
