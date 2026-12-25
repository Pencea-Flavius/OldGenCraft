
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_COW_H
#define MCPSP_WORLD_ENTITY_ANIMAL_COW_H

#include "world/entity/animal/animal.h"

class Cow : public Animal {
public:
    Cow(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 10; }
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);

    virtual bool  useNewAi() { return true; }
    virtual bool  isFood(ItemInstance* item);
    virtual AgableMob* getBreedOffspring(AgableMob* partner);
    virtual bool playerInteract();

    virtual const char* getAmbientSound() { return "mob.cow"; }
    virtual const char* getStepSound()    { return "mob.cow.step"; }
    virtual const char* getHurtSound()    { return "mob.cowhurt"; }
    virtual const char* getDeathSound()   { return "mob.cowhurt"; }
    virtual float getSoundVolume() { return 0.4f; }
};

#endif
