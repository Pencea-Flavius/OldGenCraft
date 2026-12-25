#ifndef MCPSP_WORLD_ITEM_ARMOR_ITEM_H
#define MCPSP_WORLD_ITEM_ARMOR_ITEM_H

#include "world/item/item.h"

class ArmorItem : public Item {
public:
    enum { SLOT_HEAD = 0, SLOT_TORSO = 1, SLOT_LEGS = 2, SLOT_FEET = 3 };

    static const int healthPerSlot[4];

    class ArmorMaterial {
    public:
        ArmorMaterial(int durabilityMultiplier, int p0, int p1, int p2, int p3, int enchantmentValue);
        int getHealthForSlot(int slot) const;
        int getDefenseForSlot(int slot) const;
        int getEnchantmentValue() const { return enchantmentValue; }
        int getTierItemId() const;
    private:
        int durabilityMultiplier;
        int enchantmentValue;
        int slotProtections[4];
    };

    static const ArmorMaterial CLOTH, CHAIN, IRON, GOLD, DIAMOND;

    ArmorItem(short id, const ArmorMaterial& material, int slot, int icon);

    static const int DEFAULT_LEATHER_COLOR = 0xA06540;

    virtual bool isArmor() const { return true; }
    virtual void use(ItemInstance* item, Player* player, World* world);
    virtual int  getEnchantmentValue() const { return material->getEnchantmentValue(); }
    virtual bool isValidRepairItem(const ItemInstance&, const ItemInstance& r) const { return r.id == material->getTierItemId(); }
    const ArmorMaterial* getMaterial() const { return material; }
    bool isCloth() const { return material == &CLOTH; }

    static bool hasCustomColor(const ItemInstance& item);
    static int  getColor(const ItemInstance& item);
    static void clearColor(ItemInstance& item);
    static void setColor(ItemInstance& item, int color);

    static ItemInstance assembleDyedArmor(const ItemInstance& dye, const ItemInstance& armor);
    static ArmorItem* asArmor(const ItemInstance& item);
    virtual int  getIcon(short data) const { return icon; }
    int  getSlot() const { return slot; }
    int  getDefense() const { return defense; }

private:
    const ArmorMaterial* material;
    int slot;
    int defense;
    int icon;
};

#endif
