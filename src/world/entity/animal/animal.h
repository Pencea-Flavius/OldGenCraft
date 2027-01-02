
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_ANIMAL_H
#define MCPSP_WORLD_ENTITY_ANIMAL_ANIMAL_H

#include "world/entity/agable_mob.h"

class CompoundTag;
class ItemInstance;

class Animal : public AgableMob {
public:

    virtual bool removeWhenFarAway() { return !despawnProtected; }
    Animal(Level* level);

    virtual void setDespawnProtected();
    virtual bool isDespawnProtected() { return despawnProtected; }

    virtual void aiStep();

    virtual bool  hurt(const DamageSource& source, int damage);
    virtual float getWalkTargetValue(int x, int y, int z);
    virtual bool  canSpawn();
    virtual int   getCreatureBaseType() const;

    virtual int   getAmbientSoundInterval() { return 12 * TicksPerSecond; }

    virtual int   getExperienceReward() { return 1 + sharedRandom.nextInt(3); }

    bool isInLove() const { return inLove > 0; }
    int loveCause = 0;
    void resetLove() { inLove = 0; }

    virtual bool canMate(Animal* other);

    virtual bool isFood(ItemInstance* item);

    virtual bool playerInteract();

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    void updateDespawnProtectedState();

    static const int MAX_WANDER_DISTANCE = 20;

    int inLove = 0;
    bool despawnProtected = true;
    short minWanderX = 0, maxWanderX = 0, minWanderZ = 0, maxWanderZ = 0;
};

#endif
