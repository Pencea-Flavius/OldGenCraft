
#ifndef MCPSP_WORLD_ENTITY_MONSTER_GHAST_H
#define MCPSP_WORLD_ENTITY_MONSTER_GHAST_H

#include "world/entity/flying_mob.h"

class LocalPlayer;

class Ghast : public FlyingMob {
public:
    Ghast(Level* level);

    virtual int  getEntityTypeId() const;
    virtual int  getCreatureBaseType() const;
    virtual bool hurt(const DamageSource& source, int dmg);
    virtual int  getMaxHealth() { return 10; }
    virtual void updateAi();

    virtual const char* getAmbientSound() { return "mob.ghast.moan"; }
    virtual const char* getHurtSound()    { return "mob.ghast.scream"; }
    virtual const char* getDeathSound()   { return "mob.ghast.death"; }
    virtual int  getDeathLoot();
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual float getSoundVolume() { return 0.4f; }
    virtual bool canSpawn();
    virtual int  getMaxSpawnClusterSize() { return 1; }

    bool isCharging() const { return charging; }
    void setCharging(bool v) { charging = v; }

    int floatDuration;
    int oCharge;
    int charge;

private:
    bool canReach(float xt, float yt, float zt, float dist);

    float xTarget, yTarget, zTarget;
    LocalPlayer* target;
    int  retargetTime;
    bool charging;
};

#endif
