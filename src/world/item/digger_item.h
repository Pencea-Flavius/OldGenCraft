#ifndef MCPSP_WORLD_ITEM_DIGGER_ITEM_H
#define MCPSP_WORLD_ITEM_DIGGER_ITEM_H

#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/level/tile/material.h"

class DiggerItem : public Item {
public:
    virtual float getDestroySpeed(int blockId) const {
        if (blockId >= 0 && blockId < 256 && mineable[blockId]) return speed;
        return 1.0f;
    }
    virtual int  getAttackDamage(Entity* target) const { return attackDamage; }
    virtual bool isHandEquipped() const { return true; }

    virtual void hurtEnemy(ItemInstance* item, Mob* target, Player* attacker);
    virtual bool mineBlock(ItemInstance* item, World* world, int blockId, int x, int y, int z, Player* player);
    virtual int  getIcon(short data) const { return icon; }
    virtual int  getEnchantmentValue() const { return enchantmentValue; }
    virtual bool isDigger() const { return true; }
    virtual bool isValidRepairItem(const ItemInstance&, const ItemInstance& r) const { return r.id == repairItemId; }

protected:
    DiggerItem(short id, int baseAttack, const Tier& tier, int icon)
        : Item(id), speed(tier.getSpeed()), icon(icon),
          attackDamage(baseAttack + tier.getAttackDamageBonus()), level(tier.getLevel()),
          enchantmentValue(tier.getEnchantmentValue()), repairItemId(tier.getTierItemId()) {
        maxStackSize = 1;
        maxDamage    = (short)tier.getUses();
        for (int i = 0; i < 256; i++) mineable[i] = false;
    }
    void addTile(int b) { if (b >= 0 && b < 256) mineable[b] = true; }

    float speed;
    int   icon;
    int   attackDamage;
    int   level;
    int   enchantmentValue;
    int   repairItemId;
    bool  mineable[256];
};

class ShovelItem : public DiggerItem {
public:
    ShovelItem(short id, const Tier& tier, int icon) : DiggerItem(id, 1, tier, icon) {
        addTile(BLOCK_GRASS); addTile(BLOCK_DIRT); addTile(BLOCK_SAND); addTile(BLOCK_GRAVEL);
        addTile(BLOCK_TOPSNOW); addTile(BLOCK_SNOW_BLOCK); addTile(BLOCK_CLAY); addTile(BLOCK_FARMLAND);
        addTile(BLOCK_SOUL_SAND);
        addTile(BLOCK_MYCELIUM);
    }
    virtual bool canDestroySpecial(int b) const {
        return b == BLOCK_TOPSNOW || b == BLOCK_SNOW_BLOCK;
    }
};

class PickaxeItem : public DiggerItem {
public:

    virtual float getDestroySpeed(int blockId) const {
        if (blockId >= 0 && blockId < 256) {
            const Material& m = materialOf((unsigned char)blockId);

            if (&m == &Material::stone || &m == &Material::metal || &m == &Material::heavyMetal) return speed;
        }
        return DiggerItem::getDestroySpeed(blockId);
    }
public:

    PickaxeItem(short id, const Tier& tier, int icon) : DiggerItem(id, 2, tier, icon) {
        addTile(BLOCK_COBBLESTONE);

        addTile(BLOCK_DOUBLE_SLAB); addTile(BLOCK_SLAB);
        addTile(BLOCK_STONE);
        addTile(BLOCK_SANDSTONE); addTile(BLOCK_MOSSY_COBBLE);
        addTile(BLOCK_ORE_IRON); addTile(BLOCK_IRON_BLOCK);
        addTile(BLOCK_ORE_COAL);
        addTile(BLOCK_GOLD_BLOCK); addTile(BLOCK_ORE_GOLD);
        addTile(BLOCK_ORE_DIAMOND);
        addTile(BLOCK_DIAMOND_BLOCK);
        addTile(BLOCK_ICE);
        addTile(BLOCK_ORE_LAPIS); addTile(BLOCK_LAPIS_BLOCK);
        addTile(BLOCK_ORE_REDSTONE); addTile(BLOCK_ORE_REDSTONE_LIT);

        addTile(BLOCK_NETHERRACK);
        addTile(BLOCK_RAIL); addTile(BLOCK_DETECTOR_RAIL); addTile(BLOCK_GOLDEN_RAIL);
        addTile(BLOCK_ACTIVATOR_RAIL);
    }
    virtual bool canDestroySpecial(int b) const {
        if (b == BLOCK_OBSIDIAN)                                return level == 3;
        if (b == BLOCK_DIAMOND_BLOCK || b == BLOCK_ORE_DIAMOND) return level >= 2;
        if (b == BLOCK_ORE_EMERALD || b == BLOCK_EMERALD_BLOCK) return level >= 2;
        if (b == BLOCK_GOLD_BLOCK || b == BLOCK_ORE_GOLD)       return level >= 2;
        if (b == BLOCK_IRON_BLOCK || b == BLOCK_ORE_IRON)       return level >= 1;
        if (b == BLOCK_LAPIS_BLOCK || b == BLOCK_ORE_LAPIS)     return level >= 1;
        if (b == BLOCK_ORE_REDSTONE || b == BLOCK_ORE_REDSTONE_LIT) return level >= 2;

        if (b >= 0 && b < 256) {
            const Material& m = materialOf((unsigned char)b);

            if (&m == &Material::stone || &m == &Material::metal || &m == &Material::heavyMetal) return true;
        }
        return mineable[b >= 0 && b < 256 ? b : 0];
    }
};

class HatchetItem : public DiggerItem {
public:

    virtual float getDestroySpeed(int blockId) const {
        if (blockId >= 0 && blockId < 256 &&
            &materialOf((unsigned char)blockId) == &Material::wood) return speed;
        return DiggerItem::getDestroySpeed(blockId);
    }
public:
    virtual bool isHatchet() const { return true; }
    HatchetItem(short id, const Tier& tier, int icon) : DiggerItem(id, 3, tier, icon) {
        addTile(BLOCK_PLANKS); addTile(BLOCK_BOOKSHELF);
        addTile(BLOCK_LOG);
        addTile(BLOCK_CHEST); addTile(BLOCK_TRAPPED_CHEST);

        addTile(BLOCK_DOUBLE_SLAB); addTile(BLOCK_SLAB);
        addTile(BLOCK_PUMPKIN); addTile(BLOCK_PUMPKIN_LIT);
    }
};

#endif
