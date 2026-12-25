#include "world/inventory/inventory.h"
#include "world/inventory/filling_container.h"
#include "world/item/item.h"
#include "world/item/crafting/recipe.h"
#include "world/entity/player.h"

FillingContainer::FillingContainer(int numTotalSlots, int numLinkedSlots, int containerType, bool isCreative)
    : Container(containerType),
      numTotalSlots(numTotalSlots),
      numLinkedSlots(numLinkedSlots),
      _isCreative(isCreative) {
    items.assign(numTotalSlots, nullptr);
    linkedSlots = new LinkedSlot[numLinkedSlots];
    pinLinks();
}

FillingContainer::~FillingContainer() {
    clearInventory();
    delete[] linkedSlots;
}

ItemInstance* FillingContainer::getItem(int slot) {
    if (slot < 0 || slot >= (int)items.size()) return nullptr;
    return items[slot];
}

void FillingContainer::setItem(int slot, ItemInstance* item) {
    if (slot < 0 || slot >= (int)items.size()) return;
    delete items[slot];
    items[slot] = item ? new ItemInstance(*item) : 0;
}

ItemInstance FillingContainer::removeItem(int slot, int count) {
    ItemInstance* it = getItem(slot);
    if (!it) return ItemInstance();
    ItemInstance out = it->remove(count);
    if (it->isNull()) clearSlot(slot);
    return out;
}

void FillingContainer::clearSlot(int slot) {
    if (slot < 0) return;

    if (slot < numLinkedSlots) slot = linkedSlots[slot].inventorySlot;
    if (slot >= (int)items.size()) return;
    delete items[slot];
    items[slot] = nullptr;
}

void FillingContainer::pinLinks() {
    for (int k = 0; k < numLinkedSlots; ++k) linkedSlots[k].inventorySlot = numLinkedSlots + k;
}

void FillingContainer::clearInventory() {
    for (int i = 0; i < (int)items.size(); i++) {
        delete items[i];
        items[i] = nullptr;
    }
}

bool FillingContainer::stillValid(Player* player) {
    return !player->removed;
}

int FillingContainer::getFreeSlot() const {
    for (int i = numLinkedSlots; i < (int)items.size(); i++)
        if (!items[i] || items[i]->isNull()) return i;
    return -1;
}

void FillingContainer::reconfigure(int newTotalSlots, bool creative) {
    clearInventory();
    items.assign(newTotalSlots, nullptr);
    numTotalSlots = newTotalSlots;
    _isCreative   = creative;
    pinLinks();
}

int FillingContainer::addItem(ItemInstance& item) {
    int slot = getFreeSlot();
    if (slot < 0) return -1;
    setItem(slot, &item);
    return slot;
}

int FillingContainer::addResource(ItemInstance* item) {
    int max = item->getMaxStackSize();
    if (max < 1) max = 1;
    for (int i = numLinkedSlots; i < (int)items.size() && item->count > 0; i++) {
        ItemInstance* pile = items[i];
        if (pile && pile->matches(item) && pile->count < max) {
            int space = max - pile->count;
            int moved = item->count < space ? item->count : space;
            pile->count += moved;
            item->count -= moved;
            pile->popTime = Inventory::POP_TIME_DURATION;
        }
    }
    return item->count;
}

bool FillingContainer::add(ItemInstance& item) {
    if (item.isNull()) return true;

    if (item.isStackable()) addResource(&item);

    while (item.count > 0) {
        int slot = getFreeSlot();
        if (slot < 0) return false;
        int max = item.getMaxStackSize();
        if (max < 1) max = 1;
        int moved = item.count < max ? item.count : max;
        delete items[slot];
        items[slot] = new ItemInstance(item);
        items[slot]->count = (short)moved;
        items[slot]->popTime = Inventory::POP_TIME_DURATION;
        item.count -= moved;
    }
    return true;
}

int FillingContainer::removeResource(const ItemInstance& item, bool requireExactAux) {
    bool anyAux = !requireExactAux &&
                  (Recipe::isAnyAuxValue(&item) || item.data == Recipe::ANY_AUX_VALUE);
    int count = item.count;
    while (count > 0) {

        int slot = -1;
        for (int i = numLinkedSlots; i < (int)items.size(); i++) {
            ItemInstance* it = items[i];
            if (it && it->id == item.id && it->count > 0 &&
                (anyAux || it->data == item.data) &&
                (!requireExactAux || it->tagMatches(item))) { slot = i; break; }
        }
        if (slot < 0) return count;

        ItemInstance* slotItem = items[slot];
        int toRemove = count < slotItem->count ? count : slotItem->count;
        slotItem->count -= toRemove;
        count -= toRemove;
        if (slotItem->count <= 0) clearSlot(slot);
    }
    return 0;
}

bool FillingContainer::hasResource(int id) const {
    for (int i = numLinkedSlots; i < (int)items.size(); i++)
        if (items[i] && items[i]->id == id && items[i]->count > 0) return true;
    return false;
}

bool FillingContainer::removeResource(int id) {
    for (int i = numLinkedSlots; i < (int)items.size(); i++) {
        ItemInstance* it = items[i];
        if (!it || it->id != id || it->count <= 0) continue;
        if (--it->count <= 0) clearSlot(i);
        return true;
    }
    return false;
}

bool FillingContainer::linkSlot(int selectionSlot, int inventorySlot) {
    if (selectionSlot < 0 || selectionSlot >= numLinkedSlots) return false;
    if (inventorySlot < numLinkedSlots || inventorySlot >= (int)items.size()) return false;
    ItemInstance* t = items[numLinkedSlots + selectionSlot];
    items[numLinkedSlots + selectionSlot] = items[inventorySlot];
    items[inventorySlot] = t;
    return true;
}

int FillingContainer::getLinkedSlot(int selectionSlot) const {
    if (selectionSlot < 0 || selectionSlot >= numLinkedSlots) return -1;
    return linkedSlots[selectionSlot].inventorySlot;
}
ItemInstance* FillingContainer::getLinked(int selectionSlot) {
    if (selectionSlot < 0 || selectionSlot >= numLinkedSlots) return nullptr;
    return getItem(linkedSlots[selectionSlot].inventorySlot);
}
