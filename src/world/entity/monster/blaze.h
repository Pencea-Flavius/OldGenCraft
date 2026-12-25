
#ifndef MCPSP_WORLD_ENTITY_MONSTER_BLAZE_H
#define MCPSP_WORLD_ENTITY_MONSTER_BLAZE_H

#include "world/entity/monster/monster.h"

class Blaze : public Monster {
public:
    Blaze(Level* level);

    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 20; }

    virtual const char* getAmbientSound() { return "mob.blaze.breathe"; }
    virtual const char* getHurtSound()    { return "mob.blaze.hit"; }
    virtual const char* getDeathSound()   { return "mob.blaze.death"; }

    virtual bool  isFullBright() { return true; }
    virtual float getBrightness(float ) { return 1.0f; }

    virtual void aiStep();
    virtual void causeFallDamage(float ) {}
    virtual int  getDeathLoot();
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual bool isOnFire() { return isCharged(); }

    bool isCharged() const { return charged; }
    void setCharged(bool value) { charged = value; }

protected:
    virtual void checkHurtTarget(Entity* target, float d);
    virtual bool isDarkEnoughToSpawn() { return true; }

private:
    float allowedHeightOffset;
    int   nextHeightOffsetChangeTick;
    int   attackCounter;
    bool  charged;
};

#endif
