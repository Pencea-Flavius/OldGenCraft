#include "world/item/saddle_item.h"
#include "world/item/item_instance.h"
#include "world/entity/animal/pig.h"
#include "world/entity/entity_types.h"

SaddleItem::SaddleItem(short id) : Item(id) {
    maxStackSize = 1;
}

bool SaddleItem::interactEnemy(ItemInstance* item, Mob* mob) {
    if (!mob || mob->getEntityTypeId() != EntityTypes::IdPig) return false;
    Pig* pig = (Pig*)mob;
    if (!pig->hasSaddle() && !pig->isBaby()) {
        pig->setSaddle(true);
        pig->setDespawnProtected();
        item->count--;
    }
    return true;
}

void SaddleItem::hurtEnemy(ItemInstance* item, Mob* target, Player*) {
    interactEnemy(item, target);
}
