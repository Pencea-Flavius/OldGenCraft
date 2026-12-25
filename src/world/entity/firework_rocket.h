
#ifndef MCPSP_WORLD_ENTITY_FIREWORK_ROCKET_H
#define MCPSP_WORLD_ENTITY_FIREWORK_ROCKET_H

#include "world/entity/entity.h"
#include "world/item/item_instance.h"

class FireworkRocket : public Entity {
public:
    explicit FireworkRocket(Level* level);
    FireworkRocket(Level* level, float x, float y, float z, const ItemInstance& item);

    virtual void tick();
    virtual int  getEntityTypeId() const;
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
    virtual bool isAttackable() { return false; }
    virtual bool getSpriteItem(short* id, short* data) const;

    int life, lifetime;
    ItemExtra firework;

private:
    void init();
};

#endif
