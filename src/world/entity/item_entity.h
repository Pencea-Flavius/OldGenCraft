
#ifndef MCPSP_WORLD_ENTITY_ITEM_ENTITY_H
#define MCPSP_WORLD_ENTITY_ITEM_ENTITY_H

#include "world/entity/entity.h"
#include "world/item/item_instance.h"

class CompoundTag;

namespace drops {
    bool take(ItemEntity* e);
    void settle();
    int  waiting();
    bool anyIn(int cx, int cz);
    void saveChunk(int cx, int cz, void (*put)(CompoundTag*, void*), void* arg);
    void dropChunk(int cx, int cz);
    void clear();
}

class ItemEntity : public Entity {
    typedef Entity super;
public:
    static void* operator new(size_t n) { return dropAlloc(n); }
    ItemEntity(Level* level);
    ItemEntity(Level* level, float x, float y, float z, const ItemInstance& item);

    virtual void tick();
    void glide();
    virtual bool hurt(const DamageSource& source, int damage);
    virtual bool isItemEntity();

    bool updateInWaterState() override;
    virtual bool isAttackable() { return false; }
    virtual int  getEntityTypeId() const;
    int getLifeTime() const;

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    ItemInstance item;
    int   age;
    int   throwTime;
    float bobOffs;

protected:
    virtual void burn(int dmg);

private:
    unsigned int hopperKey = 0;
    void tryPlayerPickup();
    void tryPickupBy(class LocalPlayer* p);
    void tryMergeNearby();

    int tickCount;
    int health;
    int lifeTime;
};

void itemFliesTo(ItemEntity* e, class LocalPlayer* taker);

#endif
