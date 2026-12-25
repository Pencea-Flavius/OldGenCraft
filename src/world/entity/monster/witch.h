
#ifndef MCPSP_WORLD_ENTITY_MONSTER_WITCH_H
#define MCPSP_WORLD_ENTITY_MONSTER_WITCH_H

#include "world/entity/monster/monster.h"

class Witch : public Monster {
public:
    Witch(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 26; }
    virtual bool useNewAi() { return true; }
    virtual void aiStep();

    virtual float getWalkingSpeedModifier() { return Monster::getWalkingSpeedModifier() * (drinking ? 0.75f : 1.0f); }
    virtual int  getDamageAfterMagicAbsorb(const DamageSource& source, int damage);
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual void performRangedAttack(Entity* target, float uncertainty);
    virtual const char* getAmbientSound() { return "mob.witch.ambient"; }
    virtual const char* getHurtSound()    { return "mob.witch.hurt"; }
    virtual const char* getDeathSound()   { return "mob.witch.death"; }

    int drinking;

private:
    int drinkTime;
};

#endif
