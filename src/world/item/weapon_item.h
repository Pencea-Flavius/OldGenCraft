#ifndef MCPSP_WORLD_ITEM_WEAPON_ITEM_H
#define MCPSP_WORLD_ITEM_WEAPON_ITEM_H

#include "world/item/item.h"
#include "world/item/item_instance.h"

class WeaponItem : public Item {
public:
    WeaponItem(short id, const Tier& tier, int icon)
        : Item(id), repairItemId(tier.getTierItemId()), damage(4 + tier.getAttackDamageBonus()), icon(icon),
          enchantmentValue(tier.getEnchantmentValue()) {
        maxStackSize = 1;
        maxDamage    = (short)tier.getUses();
    }

    virtual float getDestroySpeed(int blockId) const { return blockId == BLOCK_COBWEB ? 15.0f : 1.5f; }
    virtual int   getAttackDamage(Entity* target) const { return damage; }
    virtual bool  canDestroySpecial(int blockId) const { return blockId == BLOCK_COBWEB; }

    virtual void hurtEnemy(ItemInstance* item, Mob* target, Player* attacker);
    virtual bool mineBlock(ItemInstance* item, World* world, int blockId, int x, int y, int z, Player* player);
    virtual bool  isHandEquipped() const { return true; }

    virtual int   getMaxUseDuration() const { return 20 * 60 * 60; }
    virtual int   getUseAnimation() const { return 3; }
    virtual void  use(ItemInstance* item, Player* player, World*);
    virtual int   getIcon(short data) const { return icon; }
    virtual int   getEnchantmentValue() const { return enchantmentValue; }
    virtual bool  isWeapon() const { return true; }
    virtual bool  isValidRepairItem(const ItemInstance&, const ItemInstance& r) const { return r.id == repairItemId; }
private:
    int repairItemId;
    int damage;
    int icon;
    int enchantmentValue;
};

#endif
