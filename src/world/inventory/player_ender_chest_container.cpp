#include "world/inventory/player_ender_chest_container.h"
#include "world/level/tile/entity/ender_chest_tile_entity.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"

PlayerEnderChestContainer::PlayerEnderChestContainer()
    : FillingContainer(9 * 3, 0, ContainerType::CONTAINER, false), activeChest(0) {}

void PlayerEnderChestContainer::setItemsByTag(ListTag* enderItemsList) {
    for (int i = 0; i < getContainerSize(); i++) setItem(i, 0);
    if (!enderItemsList) return;
    for (int i = 0; i < enderItemsList->size(); i++) {
        Tag* t = enderItemsList->get(i);
        if (!t || t->getId() != Tag::TAG_Compound) continue;
        CompoundTag* tag = (CompoundTag*)t;
        const int slot = tag->getByte("Slot") & 0xff;
        if (slot >= 0 && slot < getContainerSize()) {
            ItemInstance item = ItemInstance::fromTag(tag);
            if (!item.isNull()) setItem(slot, &item);
        }
    }
}

ListTag* PlayerEnderChestContainer::createTag() {
    ListTag* items = new ListTag();
    for (int i = 0; i < getContainerSize(); i++) {
        ItemInstance* item = getItem(i);
        if (item && !item->isNull()) {
            CompoundTag* tag = new CompoundTag();
            tag->putByte("Slot", (char)i);
            item->save(tag);
            items->add(tag);
        }
    }
    return items;
}

bool PlayerEnderChestContainer::stillValid(Player* player) {
    if (gone) return false;
    if (activeChest && !activeChest->stillValid(player)) return false;
    return FillingContainer::stillValid(player);
}

void PlayerEnderChestContainer::startOpen() {
    if (activeChest) activeChest->startOpen();
    FillingContainer::startOpen();
}

void PlayerEnderChestContainer::stopOpen() {
    if (activeChest) activeChest->stopOpen();
    FillingContainer::stopOpen();
    activeChest = 0;
}
