
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_PIG_H
#define MCPSP_WORLD_ENTITY_ANIMAL_PIG_H

#include "world/entity/animal/animal.h"

class ControlledByPlayerGoal;

class Pig : public Animal {
public:
    Pig(Level* level);

    virtual int  getEntityTypeId() const;
    virtual void thunderHit();
    virtual int  getMaxHealth() { return 10; }
    virtual int  getDeathLoot();

    virtual bool  useNewAi() { return true; }
    virtual bool  isFood(ItemInstance* item);
    virtual AgableMob* getBreedOffspring(AgableMob* partner);

    virtual const char* getAmbientSound() { return "mob.pig"; }
    virtual const char* getStepSound()    { return "mob.pig.step"; }
    virtual const char* getHurtSound()    { return "mob.pig"; }
    virtual const char* getDeathSound()   { return "mob.pigdeath"; }

    bool hasSaddle() const { return saddle; }
    void setSaddle(bool value) { saddle = value; }

    virtual bool playerInteract();
    virtual void causeFallDamage(float distance);
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);

    bool canBeControlledByRider() const;
    ControlledByPlayerGoal* getControlGoal() { return controlGoal; }

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    bool saddle = false;
    ControlledByPlayerGoal* controlGoal = 0;
};

#endif
