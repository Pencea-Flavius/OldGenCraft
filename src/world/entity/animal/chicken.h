
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_CHICKEN_H
#define MCPSP_WORLD_ENTITY_ANIMAL_CHICKEN_H

#include "world/entity/animal/animal.h"

class Chicken : public Animal {
public:
    Chicken(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 4; }
    virtual void aiStep();
    virtual void causeFallDamage(float) {}

    virtual bool  useNewAi() { return true; }
    virtual bool  isFood(ItemInstance* item);
    virtual AgableMob* getBreedOffspring(AgableMob* partner);
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);

    void setChickenJockey(bool v) { chickenJockey = v; }
    bool isChickenJockey() const { return chickenJockey; }
    virtual bool removeWhenFarAway();
    virtual void positionRider(bool dying);

    virtual float getWalkingSpeedModifier() { return Animal::getWalkingSpeedModifier() * (rider ? 1.5f : 1.0f); }
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    virtual const char* getAmbientSound() { return "mob.chicken"; }
    virtual const char* getStepSound()    { return "mob.chicken.step"; }
    virtual const char* getHurtSound()    { return "mob.chickenhurt"; }
    virtual const char* getDeathSound()   { return "mob.chickenhurt"; }

    void flapStep();
    float flap, oFlap;
    float flapSpeed, oFlapSpeed;
    float flapping;

private:
    int eggTime;
    bool chickenJockey;
};

#endif
