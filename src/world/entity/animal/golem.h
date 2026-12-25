
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_GOLEM_H
#define MCPSP_WORLD_ENTITY_ANIMAL_GOLEM_H

#include "world/entity/path_finder_mob.h"

class CompoundTag;
struct World;

class Golem : public PathfinderMob {
public:
    Golem(Level* level) : PathfinderMob(level) {}
    virtual void causeFallDamage(float) {}
    virtual const char* getAmbientSound() { return 0; }
    virtual const char* getHurtSound()    { return 0; }
    virtual const char* getDeathSound()   { return 0; }
    virtual int  getAmbientSoundInterval() { return 20 * 6; }
    virtual bool removeWhenFarAway() { return false; }
protected:
    virtual void readAdditionalSaveData(CompoundTag* tag) { Mob::readAdditionalSaveData(tag); }
    virtual void addAdditonalSaveData(CompoundTag* tag)   { Mob::addAdditonalSaveData(tag); }
};

void golemTryBuild(World* w, int x, int y, int z);

#endif
