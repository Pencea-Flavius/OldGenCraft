
#ifndef MCPSP_WORLD_ENTITY_MONSTER_MONSTER_H
#define MCPSP_WORLD_ENTITY_MONSTER_MONSTER_H

#include "world/entity/path_finder_mob.h"

class Monster : public PathfinderMob {
public:
    Monster(Level* level);

    virtual void tick();
    virtual bool hurt(const DamageSource& source, int damage);
    virtual bool isMonsterClass() { return true; }
    virtual int  getCreatureBaseType() const;

    bool canSpawn();

    virtual void aiStep();
    virtual bool doHurtTarget(Entity* target);
    virtual int  getMeleeDamage() { return attackDamage; }
    virtual int  getAttackTime() { return 20; }

protected:
    virtual Entity* findAttackTarget();
    virtual bool isDarkEnoughToSpawn();
    virtual void  checkHurtTarget(Entity* target, float distance);
    virtual float getWalkTargetValue(int x, int y, int z);

    void updateSunburn();

    int attackDamage;
    int sunburnCounter;

    int frozenTicks;
};

#endif
