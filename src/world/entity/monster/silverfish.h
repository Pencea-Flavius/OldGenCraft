
#ifndef MCPSP_WORLD_ENTITY_MONSTER_SILVERFISH_H
#define MCPSP_WORLD_ENTITY_MONSTER_SILVERFISH_H

#include "world/entity/monster/monster.h"

class Silverfish : public Monster {
public:
    Silverfish(Level* level);

    virtual int  getMaxHealth() { return 8; }
    virtual void tick();
    virtual void updateAi();
    virtual bool hurt(const DamageSource& source, int damage);
    virtual int  getEntityTypeId() const;
    virtual MobType getMobType() { return ARTHROPOD; }

    virtual const char* getAmbientSound() { return "mob.silverfish.say"; }
    virtual const char* getStepSound()    { return "mob.silverfish.step"; }
    virtual const char* getHurtSound()    { return "mob.silverfish.hit"; }
    virtual const char* getDeathSound()   { return "mob.silverfish.kill"; }

protected:
    virtual Entity* findAttackTarget();
    virtual void    checkHurtTarget(Entity* target, float d);
    virtual float   getWalkTargetValue(int x, int y, int z);
    virtual bool    isDarkEnoughToSpawn() { return true; }

private:
    int lookForFriends;
};

#endif
