
#ifndef MCPSP_WORLD_ENTITY_MONSTER_WITHER_SKELETON_H
#define MCPSP_WORLD_ENTITY_MONSTER_WITHER_SKELETON_H

#include "world/entity/monster/monster.h"
#include "world/item/item.h"

class WitherSkeleton : public Monster {
public:
    WitherSkeleton(Level* level);
    virtual int  getEntityTypeId() const;
    virtual void finalizeMobSpawn();
    virtual void aiStep();
    virtual int  getMaxHealth() { return 20; }
    virtual bool useNewAi() { return true; }
    virtual int  getSkullType() { return SKULL_WITHER; }
    virtual MobType getMobType() { return UNDEAD; }
    virtual bool doHurtTarget(Entity* target);
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual void dropRareDeathLoot(int rareLootLevel);
    virtual const char* getAmbientSound() { return "mob.skeleton"; }
    virtual const char* getStepSound()    { return "mob.skeleton.step"; }
    virtual const char* getHurtSound()    { return "mob.skeletonhurt"; }
    virtual const char* getDeathSound()   { return "mob.skeletonhurt"; }
};

#endif
