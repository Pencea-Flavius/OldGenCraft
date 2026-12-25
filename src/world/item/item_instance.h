#ifndef MCPSP_WORLD_ITEM_INSTANCE_H
#define MCPSP_WORLD_ITEM_INSTANCE_H

#include "world/item/item_extra.h"

class Item;
struct World;
class Player;
class CompoundTag;
class Mob;

struct ItemInstance {
    short id;
    short count;
    short data;

    short popTime;

    int customColor;
    short repairCost;
    unsigned char enchCount;
    bool storedEnch;

    static const int MAX_ENCHANTMENTS = 16;
    unsigned char ench[MAX_ENCHANTMENTS][2];
    static const int MAX_NAME = 30;
    unsigned short name[MAX_NAME];
    ItemExtra extra;

    ItemInstance() : id(0), count(0), data(0), popTime(0) { clearTag(); }
    ItemInstance(short id, short count, short data) : id(id), count(count), data(data), popTime(0) { clearTag(); }

    void clearTag() { customColor = -1; repairCost = 0; enchCount = 0; storedEnch = false; name[0] = 0; extra.clear(); }
    bool hasTag() const { return customColor >= 0 || repairCost != 0 || enchCount || name[0] || extra.size(); }

    bool tagMatches(const ItemInstance& o) const;

    bool isEnchanted() const { return enchCount > 0 && !storedEnch; }

    bool isFoil() const;
    bool isEnchantable() const;
    void enchant(int enchantmentId, int level);

    int  getBaseRepairCost() const { return repairCost; }
    void setRepairCost(int cost) { repairCost = (short)cost; }

    bool hasCustomHoverName() const { return name[0] != 0; }
    void setHoverName(const unsigned short* utf16);
    void resetHoverName() { name[0] = 0; }

    void getCustomNameUtf8(char* out, int outSize) const;

    static int utf8ToUtf16(const char* in, unsigned short* out, int max);

    Item* getItem() const;

    bool useOn(Player* player, World* world, int x, int y, int z, int face,
               float clickX, float clickY, float clickZ);

    bool isNull() const { return id == 0 || count <= 0; }
    void setNull() { id = 0; count = 0; data = 0; clearTag(); }

    bool sameItem(const ItemInstance& o) const { return id == o.id && data == o.data; }

    bool matches(const ItemInstance* o) const { return o && sameItem(*o) && tagMatches(*o); }

    void save(CompoundTag* t) const;
    void load(const CompoundTag* t);
    static ItemInstance fromTag(const CompoundTag* t) { ItemInstance i; i.load(t); return i; }

    int  getMaxStackSize() const;
    bool isStackable() const { return getMaxStackSize() > 1; }

    bool isDamageableItem() const;
    bool isDamaged() const { return isDamageableItem() && data > 0; }
    int  getMaxDamage() const;

    void hurt(int amount, Mob* owner);

    ItemInstance remove(int n);

    void useAsFuel();
};

#endif
