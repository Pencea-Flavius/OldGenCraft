#include "world/inventory/container_click.h"
#include "world/level/tile/entity/beacon_tile_entity.h"
#include "world/item/armor_item.h"
#include "world/level/tile/entity/furnace_tile_entity.h"

bool ContainerMenu::mayPlace(int slot, const ItemInstance& item) const {
    if (armorSlot[slot] == RULE_ANY)    return true;
    if (armorSlot[slot] == RULE_OUTPUT) return false;

    if (armorSlot[slot] == RULE_POTION) return item.id == ITEM_POTION || item.id == ITEM_GLASS_BOTTLE;
    if (armorSlot[slot] == RULE_INGREDIENT) { Item* i = item.getItem(); return i && i->hasPotionBrewingFormula(); }
    if (armorSlot[slot] == RULE_BEACON) return BeaconTileEntity::isPayment(item.id);
    if (armorSlot[slot] == RULE_ENCHANT) return true;
    Item* it = item.getItem();
    if (it && it->isArmor()) return ((ArmorItem*)it)->getSlot() == armorSlot[slot];

    if (item.id == BLOCK_PUMPKIN || item.id == ITEM_SKULL) return armorSlot[slot] == ArmorItem::SLOT_HEAD;
    return false;
}

void ContainerMenu::clicked(int s, int buttonNum, bool quick) {
    if (s < 0 || s >= count) return;
    if (quick) {

        if (!quickMoveStack || slots[s].isNull()) return;
        short oldType = slots[s].id;
        while (quickMoveStack(*this, s) && !slots[s].isNull() && slots[s].id == oldType) {}
        return;
    }
    ItemInstance& clicked = slots[s];
    if (clicked.isNull()) {
        if (!carried.isNull() && mayPlace(s, carried)) {
            int c = buttonNum == 0 ? carried.count : 1;
            if (c > slotMax(s)) c = slotMax(s);
            clicked = carried.remove(c);
        }
    } else if (buttonNum == 1 && mayCombine(s, carried)) {

        ItemInstance combined = combine(s, carried);
        if (!combined.isNull()) {
            clicked = combined;
            carried.remove(1);
        }
    } else if (carried.isNull()) {

        int c = buttonNum == 0 ? clicked.count : (clicked.count + 1) / 2;
        carried = clicked.remove(c);
    } else if (mayPlace(s, carried)) {
        if (!clicked.matches(&carried)) {

            if (carried.count <= slotMax(s)) {
                ItemInstance t = clicked; clicked = carried; carried = t;
            }
        } else {

            int c = buttonNum == 0 ? carried.count : 1;
            if (c > slotMax(s) - clicked.count)                 c = slotMax(s) - clicked.count;
            if (c > carried.getMaxStackSize() - clicked.count)  c = carried.getMaxStackSize() - clicked.count;
            if (c > 0) { carried.remove(c); clicked.count += c; }
        }
    } else if (clicked.matches(&carried) && carried.getMaxStackSize() > 1) {

        int c = clicked.count;
        if (c > 0 && c + carried.count <= carried.getMaxStackSize()) {
            carried.count += c;
            clicked.setNull();
        }
    }
}

ItemInstance ContainerMenu::clickedOutside(int buttonNum) {
    ItemInstance out;
    if (carried.isNull()) return out;
    if (buttonNum == 0) { out = carried; carried.setNull(); }
    else                out = carried.remove(1);
    return out;
}

bool ContainerMenu::mayCombine(int s, const ItemInstance& second) const {
    if (!combines) return false;
    const ItemInstance& first = slots[s];
    if (first.isNull() || second.isNull()) return false;
    Item* it = first.getItem();
    if (!it) return false;
    if (ArmorItem* armor = ArmorItem::asArmor(first))
        return armor->isCloth() && second.id == ITEM_DYE_POWDER;
    if (first.id == second.id && first.count == 1 && second.count == 1 && it->canBeDepleted() &&
        (first.isDamaged() || second.isDamaged()))
        return !first.isEnchanted() && !second.isEnchanted();
    return false;
}

ItemInstance ContainerMenu::combine(int s, const ItemInstance& item) const {
    const ItemInstance& first = slots[s];
    if (ArmorItem::asArmor(first)) return ArmorItem::assembleDyedArmor(item, first);
    int max = first.getItem()->maxDamage;
    int remaining = (max - item.data) + (max - first.data) + max * 5 / 100;
    int damage = max - remaining;
    if (damage < 0) damage = 0;
    return ItemInstance(first.id, 1, (short)damage);
}

bool ContainerMenu::moveItemStackTo(ItemInstance& stack, int startSlot, int endSlot, bool backwards) {
    bool changed = false;
    const int max = stack.getMaxStackSize();

    if (stack.isStackable()) {
        for (int d = backwards ? endSlot - 1 : startSlot;
             stack.count > 0 && (backwards ? d >= startSlot : d < endSlot);
             d += backwards ? -1 : 1) {
            ItemInstance& t = slots[d];
            if (t.isNull() || !t.matches(&stack)) continue;
            int total = t.count + stack.count;
            if (total <= max) {
                stack.setNull(); t.count = total; changed = true;
            } else if (t.count < max) {
                stack.count -= max - t.count; t.count = max; changed = true;
            }
        }
    }

    if (stack.count > 0) {
        for (int d = backwards ? endSlot - 1 : startSlot;
             backwards ? d >= startSlot : d < endSlot;
             d += backwards ? -1 : 1) {
            if (!slots[d].isNull()) continue;
            slots[d] = stack; stack.setNull(); changed = true;
            break;
        }
    }
    return changed;
}

void inventoryMenuInit(ContainerMenu& m) {
    m.count = 0;
    for (int i = 0; i < 4; ++i) m.addSlot((signed char)i);
    for (int i = 0; i < 36; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = inventoryQuickMoveStack;
    m.combines = true;
}

bool inventoryQuickMoveStack(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull()) return false;
    const int before = stack.count;
    bool ok;
    if (s >= INV_SLOT_START) {
        Item* it = stack.getItem();
        int armor = (it && it->isArmor()) ? ((ArmorItem*)it)->getSlot() : -1;
        if (armor >= 0 && m.slots[INV_ARMOR_START + armor].isNull())
            ok = m.moveItemStackTo(stack, INV_ARMOR_START + armor, INV_ARMOR_START + armor + 1, false);
        else if (s < INV_SLOT_END)
            ok = m.moveItemStackTo(stack, INV_USE_START, INV_USE_END, false);
        else
            ok = m.moveItemStackTo(stack, INV_SLOT_START, INV_SLOT_END, false);
    } else {
        ok = m.moveItemStackTo(stack, INV_SLOT_START, INV_USE_END, false);
    }
    return ok && (stack.isNull() || stack.count != before);
}

void furnaceMenuInit(ContainerMenu& m) {
    m.count = 0;
    m.addSlot();
    m.addSlot();
    m.addSlot(ContainerMenu::RULE_OUTPUT);
    for (int i = 0; i < 36; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = furnaceQuickMoveStack;
}

bool furnaceQuickMoveStack(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull()) return false;
    const int before = stack.count;
    bool ok;
    if (s == FUR_RESULT)
        ok = m.moveItemStackTo(stack, FUR_SLOT_START, FUR_USE_END, true);
    else if (s == FUR_FUEL || s == FUR_INGREDIENT)
        ok = m.moveItemStackTo(stack, FUR_SLOT_START, FUR_USE_END, false);
    else if (!FurnaceTileEntity::furnaceResult(stack.id).isNull())
        ok = m.moveItemStackTo(stack, FUR_INGREDIENT, FUR_INGREDIENT + 1, false);
    else if (FurnaceTileEntity::isFuel(stack))
        ok = m.moveItemStackTo(stack, FUR_FUEL, FUR_FUEL + 1, false);
    else if (s >= FUR_SLOT_START && s < FUR_SLOT_END)
        ok = m.moveItemStackTo(stack, FUR_USE_START, FUR_USE_END, false);
    else
        ok = m.moveItemStackTo(stack, FUR_SLOT_START, FUR_SLOT_END, false);
    return ok && (stack.isNull() || stack.count != before);
}

void chestMenuInit(ContainerMenu& m, int size) {
    m.count = 0;
    for (int i = 0; i < size + 36; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = chestQuickMoveStack;
}

bool chestQuickMoveStack(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull()) return false;
    const int before = stack.count, chest = m.count - 36;
    bool ok = s < chest ? m.moveItemStackTo(stack, chest, m.count, true)
                        : m.moveItemStackTo(stack, 0, chest, false);
    return ok && (stack.isNull() || stack.count != before);
}

void creativeMenuInit(ContainerMenu& m) {
    m.count = 0;
    for (int i = CRE_PALETTE_START; i < CRE_PALETTE_END; ++i) m.addSlot(ContainerMenu::RULE_OUTPUT);
    for (int i = CRE_USE_START; i < CRE_USE_END; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = 0;
}

static int creativeRoom(const ContainerMenu& m, const ItemInstance& item) {
    for (int i = CRE_USE_START; i < CRE_USE_END; ++i) {
        const ItemInstance& s = m.slots[i];
        if (!s.isNull() && s.matches(&item) &&
            s.count + item.count <= item.getMaxStackSize())
            return i;
    }
    for (int i = CRE_USE_START; i < CRE_USE_END; ++i)
        if (m.slots[i].isNull()) return i;
    return -1;
}

int creativeClickPalette(ContainerMenu& m, int slot, bool all, int lastUse, bool* carrying) {
    if (slot < CRE_PALETTE_START || slot >= CRE_PALETTE_END || m.slots[slot].isNull()) return -1;
    m.carried = m.slots[slot];
    m.carried.count = all ? (short)m.carried.getMaxStackSize() : (short)1;
    *carrying = true;
    int to = creativeRoom(m, m.carried);
    if (to < 0) return lastUse < 0 || lastUse > 8 ? 0 : lastUse;
    creativeClickHotbar(m, to, 0, false, carrying);
    return -1;
}

void creativeClickHotbar(ContainerMenu& m, int slot, int button, bool quick, bool* carrying) {
    if (slot < CRE_USE_START || slot >= CRE_USE_END) return;
    m.clicked(slot, button, quick);
    if (*carrying) { m.carried.setNull(); *carrying = false; }
}

void creativeClearHotbar(ContainerMenu& m) {
    for (int i = CRE_USE_START; i < CRE_USE_END; ++i) m.slots[i].setNull();
}

void brewingMenuInit(ContainerMenu& m) {
    m.count = 0;
    for (int i = BREW_BOTTLE_START; i <= BREW_BOTTLE_END; ++i) m.addSlot(ContainerMenu::RULE_POTION);
    m.addSlot(ContainerMenu::RULE_INGREDIENT);
    for (int i = 0; i < 36; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = brewingQuickMoveStack;
}

bool brewingQuickMoveStack(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull()) return false;
    const int before = stack.count;
    const ItemInstance clicked = stack;
    const bool ingredientEmpty = m.slots[BREW_INGREDIENT].isNull();
    const bool potionFree = m.slots[0].isNull() || m.slots[1].isNull() || m.slots[2].isNull();
    Item* it = stack.getItem();
    const bool brews = it && it->hasPotionBrewingFormula();
    bool ok;
    if ((s >= BREW_BOTTLE_START && s <= BREW_BOTTLE_END) || s == BREW_INGREDIENT) {
        ok = m.moveItemStackTo(stack, BREW_SLOT_START, BREW_USE_END, true);
    } else if (ingredientEmpty && m.mayPlace(BREW_INGREDIENT, stack)) {
        ok = m.moveItemStackTo(stack, BREW_INGREDIENT, BREW_INGREDIENT + 1, false);
    } else if (clicked.id == ITEM_POTION || clicked.id == ITEM_GLASS_BOTTLE) {
        ok = m.moveItemStackTo(stack, BREW_BOTTLE_START, BREW_BOTTLE_END + 1, false);
    } else if (s >= BREW_SLOT_START && s < BREW_SLOT_END) {
        if (brews && (ingredientEmpty || stack.id == m.slots[BREW_INGREDIENT].id))
            ok = m.moveItemStackTo(stack, BREW_INGREDIENT, BREW_INGREDIENT + 1, false);
        else if (stack.id == ITEM_POTION && potionFree)
            ok = m.moveItemStackTo(stack, BREW_BOTTLE_START, BREW_BOTTLE_END + 1, false);
        else
            ok = m.moveItemStackTo(stack, BREW_USE_START, BREW_USE_END, false);
    } else if (s >= BREW_USE_START && s < BREW_USE_END) {
        if (brews && (ingredientEmpty || stack.id == m.slots[BREW_INGREDIENT].id))
            ok = m.moveItemStackTo(stack, BREW_INGREDIENT, BREW_INGREDIENT + 1, false);
        else if (stack.id == ITEM_POTION && potionFree)
            ok = m.moveItemStackTo(stack, BREW_BOTTLE_START, BREW_BOTTLE_END + 1, false);
        else
            ok = m.moveItemStackTo(stack, BREW_SLOT_START, BREW_SLOT_END, false);
    } else {
        ok = m.moveItemStackTo(stack, BREW_SLOT_START, BREW_USE_END, false);
    }
    if (!ok) return false;
    if (stack.count <= 0) stack.setNull();
    return stack.isNull() || stack.count != before;
}

void beaconMenuInit(ContainerMenu& m) {
    m.count = 0;
    m.addSlot(ContainerMenu::RULE_BEACON);
    for (int i = 0; i < 36; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = beaconQuickMoveStack;
}

bool beaconQuickMoveStack(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull()) return false;
    const int before = stack.count;
    bool ok;
    if (s == BEACON_PAY)
        ok = m.moveItemStackTo(stack, BEACON_SLOT_START, BEACON_USE_END, true);
    else if (m.slots[BEACON_PAY].isNull() && stack.count == 1 && m.mayPlace(BEACON_PAY, stack))
        ok = m.moveItemStackTo(stack, BEACON_PAY, BEACON_PAY + 1, false);
    else if (s < BEACON_SLOT_END)
        ok = m.moveItemStackTo(stack, BEACON_USE_START, BEACON_USE_END, false);
    else
        ok = m.moveItemStackTo(stack, BEACON_SLOT_START, BEACON_SLOT_END, false);
    if (!ok) return false;
    if (stack.count <= 0) stack.setNull();
    return stack.isNull() || stack.count != before;
}

void enchantMenuInit(ContainerMenu& m) {
    m.count = 0;
    m.addSlot(ContainerMenu::RULE_ENCHANT);
    for (int i = 0; i < 36; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = enchantQuickMoveStack;
}

bool enchantQuickMoveStack(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull()) return false;
    const int before = stack.count;
    const bool toSlot = stack.isEnchantable() && m.slots[ENCH_SLOT].isNull();
    bool ok;
    if (s == ENCH_SLOT) {
        ok = m.moveItemStackTo(stack, ENCH_SLOT_START, ENCH_SLOT_END, true) ||
             m.moveItemStackTo(stack, ENCH_USE_START, ENCH_USE_END, false);
    } else if (s >= ENCH_SLOT_START && s < ENCH_SLOT_END) {
        ok = toSlot ? m.moveItemStackTo(stack, ENCH_SLOT, ENCH_SLOT + 1, false)
                    : m.moveItemStackTo(stack, ENCH_USE_START, ENCH_USE_END, false);
    } else if (s >= ENCH_USE_START && s < ENCH_USE_END) {
        ok = toSlot ? m.moveItemStackTo(stack, ENCH_SLOT, ENCH_SLOT + 1, false)
                    : m.moveItemStackTo(stack, ENCH_SLOT_START, ENCH_SLOT_END, false);
    } else {
        return false;
    }
    if (!ok) return false;
    if (stack.count <= 0) stack.setNull();
    return stack.isNull() || stack.count != before;
}

void repairMenuInit(ContainerMenu& m) {
    m.count = 0;
    m.addSlot();
    m.addSlot();
    m.addSlot(ContainerMenu::RULE_OUTPUT);
    for (int i = 0; i < 36; ++i) m.addSlot();
    m.carried.setNull();
    m.quickMoveStack = repairQuickMoveStack;
}

bool repairQuickMoveStack(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull() || s == REP_RESULT) return false;
    const int before = stack.count;
    bool ok;
    if (s == REP_INPUT || s == REP_ADDITIONAL) ok = m.moveItemStackTo(stack, REP_SLOT_START, REP_USE_END, false);
    else                                       ok = m.moveItemStackTo(stack, REP_INPUT, REP_RESULT, false);
    if (!ok) return false;
    if (stack.count <= 0) stack.setNull();
    return stack.isNull() || stack.count != before;
}
