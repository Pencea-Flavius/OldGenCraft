#ifndef MCPSP_WORLD_INVENTORY_CONTAINER_CLICK_H
#define MCPSP_WORLD_INVENTORY_CONTAINER_CLICK_H

#include "world/item/item_instance.h"

struct ContainerMenu {

    static const int MAX_SLOTS = 90;
    ItemInstance slots[MAX_SLOTS];

    enum { RULE_ANY = -1, RULE_OUTPUT = 4, RULE_POTION = 5, RULE_INGREDIENT = 6, RULE_ENCHANT = 7,
           RULE_BEACON = 8 };
    signed char  armorSlot[MAX_SLOTS];
    int          count;
    ItemInstance carried;

    bool (*quickMoveStack)(ContainerMenu& m, int slot);

    bool         combines;

    ContainerMenu() : count(0), quickMoveStack(0), combines(false) {
        for (int i = 0; i < MAX_SLOTS; ++i) armorSlot[i] = -1;
    }

    int  addSlot(signed char armor = -1) {
        if (count >= MAX_SLOTS) return -1;
        armorSlot[count] = armor;
        return count++;
    }

    bool mayPlace(int slot, const ItemInstance& item) const;

    int  slotMax(int slot) const {
        return ((armorSlot[slot] >= 0 && armorSlot[slot] < 4) || armorSlot[slot] == RULE_POTION ||
                armorSlot[slot] == RULE_ENCHANT || armorSlot[slot] == RULE_BEACON) ? 1 : 64;
    }

    bool mayCombine(int slot, const ItemInstance& second) const;
    ItemInstance combine(int slot, const ItemInstance& item) const;

    void clicked(int slot, int buttonNum, bool quick);

    ItemInstance clickedOutside(int buttonNum);
    bool moveItemStackTo(ItemInstance& stack, int startSlot, int endSlot, bool backwards);
};

enum {
    INV_ARMOR_START = 0,  INV_ARMOR_END = 4,
    INV_SLOT_START  = 4,  INV_SLOT_END  = 31,
    INV_USE_START   = 31, INV_USE_END   = 40,
};
void inventoryMenuInit(ContainerMenu& m);
bool inventoryQuickMoveStack(ContainerMenu& m, int slot);

enum {
    FUR_INGREDIENT = 0, FUR_FUEL = 1, FUR_RESULT = 2,
    FUR_SLOT_START = 3,  FUR_SLOT_END = 30,
    FUR_USE_START  = 30, FUR_USE_END  = 39,
};

void chestMenuInit(ContainerMenu& m, int size);
bool chestQuickMoveStack(ContainerMenu& m, int slot);

#if defined(PLATFORM_3DS)
enum { CRE_PALETTE_START = 0, CRE_PALETTE_END = 24, CRE_USE_START = 24, CRE_USE_END = 33 };
#else
enum { CRE_PALETTE_START = 0, CRE_PALETTE_END = 40, CRE_USE_START = 40, CRE_USE_END = 49 };
#endif
void creativeMenuInit(ContainerMenu& m);

int  creativeClickPalette(ContainerMenu& m, int slot, bool all, int lastUse, bool* carrying);

void creativeClickHotbar(ContainerMenu& m, int slot, int button, bool quick, bool* carrying);

void creativeClearHotbar(ContainerMenu& m);

enum {
    BREW_BOTTLE_START = 0, BREW_BOTTLE_END = 2, BREW_INGREDIENT = 3,
    BREW_SLOT_START = 4, BREW_SLOT_END = 31, BREW_USE_START = 31, BREW_USE_END = 40,
};
void brewingMenuInit(ContainerMenu& m);
bool brewingQuickMoveStack(ContainerMenu& m, int slot);

enum {
    ENCH_SLOT = 0,
    ENCH_SLOT_START = 1, ENCH_SLOT_END = 28, ENCH_USE_START = 28, ENCH_USE_END = 37,
};
void enchantMenuInit(ContainerMenu& m);
bool enchantQuickMoveStack(ContainerMenu& m, int slot);

enum {
    BEACON_PAY = 0,
    BEACON_SLOT_START = 1, BEACON_SLOT_END = 28, BEACON_USE_START = 28, BEACON_USE_END = 37,
};
void beaconMenuInit(ContainerMenu& m);
bool beaconQuickMoveStack(ContainerMenu& m, int slot);

enum {
    REP_INPUT = 0, REP_ADDITIONAL = 1, REP_RESULT = 2,
    REP_SLOT_START = 3, REP_SLOT_END = 30, REP_USE_START = 30, REP_USE_END = 39,
};
void repairMenuInit(ContainerMenu& m);

bool repairQuickMoveStack(ContainerMenu& m, int slot);
void furnaceMenuInit(ContainerMenu& m);
bool furnaceQuickMoveStack(ContainerMenu& m, int slot);

#endif
