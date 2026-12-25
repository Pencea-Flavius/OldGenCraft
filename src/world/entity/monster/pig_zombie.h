
#ifndef MCPSP_WORLD_ENTITY_MONSTER_PIG_ZOMBIE_H
#define MCPSP_WORLD_ENTITY_MONSTER_PIG_ZOMBIE_H

#include "world/entity/monster/zombie.h"

class PigZombie : public Zombie {
public:
    PigZombie(Level* level);

    virtual void tick();
    virtual bool hurt(const DamageSource& source, int damage);
    virtual int  getEntityTypeId() const;
    virtual int  getAttackTime() { return 40; }

    bool canSpawn();

    virtual const char* getAmbientSound() { return "mob.zombiepig.zpig"; }
    virtual const char* getHurtSound()    { return "mob.zombiepig.zpighurt"; }
    virtual const char* getDeathSound()   { return "mob.zombiepig.zpigdeath"; }

    void alert(Entity* target);

protected:
    virtual Entity* findAttackTarget();
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual int  getMeleeDamage() { return attackDamage; }
    virtual void dropRareDeathLoot(int rareLootLevel);
    virtual int  getDeathLoot() { return ITEM_ROTTEN_FLESH; }

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    int angerTime, playAngrySoundIn, stunedTime;
};

#endif
