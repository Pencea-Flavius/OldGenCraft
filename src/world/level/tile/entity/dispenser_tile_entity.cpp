#include "world/level/tile/entity/dispenser_tile_entity.h"
#include "world/entity/entity.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"

DispenserTileEntity::DispenserTileEntity(int type, int size)
    : super(type), Container(ContainerType::CONTAINER),
      container(size, 0, ContainerType::CONTAINER, false), size(size) {}

void DispenserTileEntity::setItem(int i, ItemInstance* item) {
    container.setItem(i, item);
    setChanged();
}
ItemInstance DispenserTileEntity::removeItem(int i, int count) {
    ItemInstance out = container.removeItem(i, count);
    if (!out.isNull()) setChanged();
    return out;
}

int DispenserTileEntity::getRandomSlot() {
    int replaceSlot = -1;
    int replaceOdds = 1;
    for (int i = 0; i < size; i++) {
        ItemInstance* it = container.getItem(i);
        if (it && !it->isNull() && Entity::sharedRandom.nextInt(replaceOdds++) == 0) replaceSlot = i;
    }
    return replaceSlot;
}

int DispenserTileEntity::addItem(const ItemInstance& item) {
    for (int i = 0; i < size; i++) {
        ItemInstance* it = container.getItem(i);
        if (!it || it->isNull() || it->id == 0) {
            ItemInstance copy = item;
            setItem(i, &copy);
            return i;
        }
    }
    return -1;
}

bool DispenserTileEntity::save(CompoundTag* tag) {
    if (!super::save(tag)) return false;
    ListTag* items = new ListTag("Items");
    for (int i = 0; i < size; i++) {
        ItemInstance* it = container.getItem(i);
        if (it && !it->isNull()) {
            CompoundTag* c = new CompoundTag();
            c->putByte("Slot", (char)i);
            it->save(c);
            items->add(c);
        }
    }
    tag->put("Items", items);
    return true;
}

void DispenserTileEntity::load(CompoundTag* tag) {
    super::load(tag);
    container.clearInventory();
    ListTag* items = tag->getList("Items");
    for (int i = 0; i < items->size(); i++) {
        CompoundTag* c = (CompoundTag*)items->get(i);
        if (!c) continue;
        int slot = (unsigned char)c->getByte("Slot");
        if (slot < 0 || slot >= size) continue;
        ItemInstance stack = ItemInstance::fromTag(c);
        container.setItem(slot, &stack);
    }
}
