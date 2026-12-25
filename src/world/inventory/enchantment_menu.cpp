#include "world/inventory/enchantment_menu.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/item/enchanted_book_item.h"
#include "world/entity/player.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

int EnchantmentMenu::countBookcases(World* w, int x, int y, int z) {
    int bookcases = 0;
    for (int oz = -1; oz <= 1; oz++) {
        for (int ox = -1; ox <= 1; ox++) {
            if (oz == 0 && ox == 0) continue;
            if (worldBlock(w, x + ox, y, z + oz) != BLOCK_AIR || worldBlock(w, x + ox, y + 1, z + oz) != BLOCK_AIR) continue;
            if (worldBlock(w, x + ox * 2, y, z + oz * 2) == BLOCK_BOOKSHELF) bookcases++;
            if (worldBlock(w, x + ox * 2, y + 1, z + oz * 2) == BLOCK_BOOKSHELF) bookcases++;
            if (ox != 0 && oz != 0) {
                if (worldBlock(w, x + ox * 2, y, z + oz) == BLOCK_BOOKSHELF) bookcases++;
                if (worldBlock(w, x + ox * 2, y + 1, z + oz) == BLOCK_BOOKSHELF) bookcases++;
                if (worldBlock(w, x + ox, y, z + oz * 2) == BLOCK_BOOKSHELF) bookcases++;
                if (worldBlock(w, x + ox, y + 1, z + oz * 2) == BLOCK_BOOKSHELF) bookcases++;
            }
        }
    }
    return bookcases;
}

void EnchantmentMenu::slotsChanged(World* w, const ItemInstance& item) {
    if (item.isNull() || !item.isEnchantable()) {
        costs[0] = costs[1] = costs[2] = 0;
        return;
    }
    (void)random.nextLong();
    const int bookcases = countBookcases(w, x, y, z);
    for (int i = 0; i < 3; i++) costs[i] = EnchantmentHelper::getEnchantmentCost(random, i, bookcases, item);
}

bool EnchantmentMenu::clickMenuButton(Player* player, bool creative, ItemInstance& item, int i) {
    if (!(costs[i] > 0 && !item.isNull() && (player->experienceLevel >= costs[i] || creative))) return false;
    const bool isBook = item.id == ITEM_BOOK;
    EnchantmentInstance picks[ItemInstance::MAX_ENCHANTMENTS];
    const int n = EnchantmentHelper::selectEnchantment(random, item, costs[i], picks);
    if (n > 0) {
        player->withdrawExperienceLevels(costs[i]);
        if (isBook) item.id = ITEM_ENCHANTED_BOOK;
        const int randomIndex = isBook ? random.nextInt(n) : -1;
        for (int k = 0; k < n; k++) {
            if (isBook && k != randomIndex) continue;
            if (isBook) EnchantmentHelper::addStoredEnchantment(item, picks[k]);
            else        item.enchant(picks[k].enchantment->id, picks[k].level);
        }
    }
    return true;
}
