#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"

Inventory::Inventory(bool creative)
    : FillingContainer(SURVIVAL_SLOTS + HOTBAR, HOTBAR, ContainerType::INVENTORY, creative),
      selected(0) {
    setupDefault();
}

void Inventory::setupDefault() {
    clearInventory();
    selected = 0;
}

void Inventory::reinit(bool creative) {
    reconfigure(SURVIVAL_SLOTS + HOTBAR, creative);
    selected = 0;
    setupDefault();
}

void Inventory::consumeSelected() {
    if (_isCreative) return;
    ItemInstance* held = getSelected();
    if (!held || held->isNull()) return;
    if (--held->count <= 0) clearSlot(selected);
}

ItemInstance Inventory::removeSelected(int n) {
    ItemInstance* held = getSelected();
    if (!held || held->isNull()) return ItemInstance();
    ItemInstance piece = held->remove(n);
    if (held->count <= 0) clearSlot(selected);
    return piece;
}

bool Inventory::replaceSelected(short id, unsigned char data) {
    if (_isCreative) return false;
    ItemInstance* held = getSelected();
    if (!held || held->isNull()) return false;
    *held = ItemInstance(id, 1, (short)data);
    return true;
}

bool Inventory::hurtSelected(int amount) {
    ItemInstance* held = getSelected();
    if (!held || held->isNull()) return false;
    held->hurt(amount, (Mob*)g_level.player);

    if (held->count <= 0) {
        clearSlot(selected);
        return true;
    }
    return false;
}

void Inventory::tick(Player* owner) {
    ItemInstance* sel = getSelected();
    for (int i = 0; i < getContainerSize(); i++) {
        ItemInstance* it = getItem(i);
        if (!it || it->isNull()) continue;
        if (it->popTime > 0) it->popTime--;
        Item* item = it->getItem();

        if (item) item->inventoryTick(it, owner->level, owner, i, it == sel);
    }
}

int Inventory::getAttackDamage(Entity* target) {
    ItemInstance* sel = getSelected();
    if (sel && !sel->isNull() && sel->getItem()) return sel->getItem()->getAttackDamage(target);
    return 1;
}
