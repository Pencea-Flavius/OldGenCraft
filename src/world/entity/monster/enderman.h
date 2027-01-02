
#ifndef MCPSP_WORLD_ENTITY_MONSTER_ENDERMAN_H
#define MCPSP_WORLD_ENTITY_MONSTER_ENDERMAN_H

#include "world/entity/monster/monster.h"

class Player;

class Enderman : public Monster {
public:
    Enderman(Level* level);

    virtual int  getMaxHealth() { return 40; }
    virtual int  getEntityTypeId() const;
    virtual void aiStep();
    virtual bool hurt(const DamageSource& source, int damage);

    virtual const char* getAmbientSound() { return creepy ? "mob.endermen.scream" : "mob.endermen.idle"; }
    virtual const char* getHurtSound()    { return "mob.endermen.hit"; }
    virtual const char* getDeathSound()   { return "mob.endermen.death"; }
    virtual int  getDeathLoot();
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    int  getCarryingTile() const { return carryTile; }
    int  getCarryingData() const { return carryData; }
    bool isCreepy() const { return creepy; }
    void setCreepy(bool v) { creepy = v; }

    static bool MAY_TAKE[256];
    static void staticCtor();

protected:
    virtual Entity* findAttackTarget();

    virtual void checkCantSeeTarget(Entity*, float) {}

private:
    bool isLookingAtMe(Player* player);
    bool teleport();
    bool teleportTowards(Entity* e);
    bool teleport(float xx, float yy, float zz);

    int  carryTile, carryData;
    bool creepy;
    int  teleportTime, aggroTime;
};

#endif
