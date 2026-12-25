#ifndef MCPSP_WORLD_INVENTORY_INVENTORY_H
#define MCPSP_WORLD_INVENTORY_INVENTORY_H

#include "world/inventory/filling_container.h"

class Entity;
class Player;

class Inventory : public FillingContainer {
public:
    static const int HOTBAR   = 9;
    static const int POP_TIME_DURATION = 5;
    static const int SURVIVAL_SLOTS = 36;

    explicit Inventory(bool creative);

    void          reinit(bool creative);

    void          setupDefault();

    void          consumeSelected();

    ItemInstance  removeSelected(int n);

    bool          replaceSelected(short id, unsigned char data);

    bool          hurtSelected(int amount);

    int           getAttackDamage(Entity* target);

    void          tick(Player* owner);

    void          selectSlot(int slot) { selected = slot; }
    ItemInstance* getSelected() { return getLinked(selected); }

    int           firstGridSlot() const { return numLinkedSlots; }
    ItemInstance* gridItem(int gridIndex) { return getItem(gridIndex + numLinkedSlots); }

    int selected;
};

#endif
