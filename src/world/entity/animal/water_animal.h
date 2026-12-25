
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_WATER_ANIMAL_H
#define MCPSP_WORLD_ENTITY_ANIMAL_WATER_ANIMAL_H

#include "world/entity/path_finder_mob.h"

class WaterAnimal : public PathfinderMob {
public:
    WaterAnimal(Level* level) : PathfinderMob(level) {}

    virtual bool isWaterMob() { return true; }
    virtual bool canSpawn();
    virtual int  getAmbientSoundInterval() { return 20 * 6; }
    virtual bool removeWhenFarAway() { return true; }
    virtual int  getCreatureBaseType() const;
    virtual void baseTick();

    virtual int  getExperienceReward() { return 1 + sharedRandom.nextInt(3); }
};

#endif
