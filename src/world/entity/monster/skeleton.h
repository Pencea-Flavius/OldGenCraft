
#ifndef MCPSP_WORLD_ENTITY_MONSTER_SKELETON_H
#define MCPSP_WORLD_ENTITY_MONSTER_SKELETON_H

#include "world/entity/monster/monster.h"
#include "world/item/item.h"

class Skeleton : public Monster {
public:
    Skeleton(Level* level);

    virtual int  getMaxHealth() { return 20; }
    virtual bool useNewAi() { return true; }
    virtual void aiStep();
    virtual int  getSkullType() { return SKULL_SKELETON; }
    virtual int  getEntityTypeId() const;
    virtual MobType getMobType() { return UNDEAD; }
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual void finalizeMobSpawn();

    bool hasBow() { ItemInstance* i = getCarriedItem(); return i && i->id == ITEM_BOW; }

    virtual const char* getAmbientSound() { return "mob.skeleton"; }
    virtual const char* getStepSound()    { return "mob.skeleton.step"; }
    virtual const char* getHurtSound()    { return "mob.skeletonhurt"; }
    virtual const char* getDeathSound()   { return "mob.skeletonhurt"; }

protected:
    virtual void checkHurtTarget(Entity* target, float d);
    void aimAt(Entity* target);
    virtual void performRangedAttack(Entity* target, float uncertainty);
};

#endif
