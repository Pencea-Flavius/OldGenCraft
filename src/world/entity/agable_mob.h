
#ifndef MCPSP_WORLD_ENTITY_AGABLE_MOB_H
#define MCPSP_WORLD_ENTITY_AGABLE_MOB_H

#include "world/entity/path_finder_mob.h"

class CompoundTag;

class AgableMob : public PathfinderMob {
public:
    AgableMob(Level* level);

    virtual AgableMob* getBreedOffspring(AgableMob* partner) = 0;

    virtual bool playerInteract();

    int  getAge() const { return age; }
    void setAge(int a);
    virtual bool isBaby() { return age < 0; }

    virtual void baseTick();

    virtual void setSize(float w, float h);

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    void updateSize(bool baby) { internalSetSize(baby ? 0.5f : 1.0f); }
    void internalSetSize(float scale);

private:
    int   age = 0;
    float registeredBBWidth = -1.0f;
    float registeredBBHeight = 0.0f;
};

#endif
