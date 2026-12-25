
#ifndef MCPSP_WORLD_ENTITY_BOSS_ENDER_CRYSTAL_H
#define MCPSP_WORLD_ENTITY_BOSS_ENDER_CRYSTAL_H

#include "world/entity/entity.h"

class EnderCrystal : public Entity {
    typedef Entity super;
public:
    explicit EnderCrystal(Level* level);
    EnderCrystal(Level* level, float x, float y, float z);

    virtual void tick();
    virtual int  getEntityTypeId() const;
    virtual void addAdditonalSaveData(CompoundTag*) {}
    virtual void readAdditionalSaveData(CompoundTag*) {}
    virtual float getShadowHeightOffs() { return 0; }
    virtual bool isPickable() { return true; }
    virtual bool hurt(const DamageSource& source, int damage);
    virtual bool isLevelGlobal() { return true; }

    static const int MAX_LIFE = 5;
    int time;
    int life;
};

#endif
