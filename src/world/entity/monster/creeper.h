
#ifndef MCPSP_WORLD_ENTITY_MONSTER_CREEPER_H
#define MCPSP_WORLD_ENTITY_MONSTER_CREEPER_H

#include "world/entity/monster/monster.h"
#include "world/item/item.h"

class Creeper : public Monster {
public:
    Creeper(Level* level);

    virtual int  getMaxHealth() { return 20; }
    virtual bool useNewAi() { return true; }

    int  getSwellDir() const { return swellDir; }
    void setSwellDir(int d) { swellDir = d; }
    void swellTick() { oldSwell = swell; swell += swellDir; if (swell < 0) swell = 0; if (swell > 28) swell = 28; }
    virtual void tick();

    virtual void causeFallDamage(float dist);
    virtual int  getMaxFallDistance() { return getTarget() ? 3 + health - 1 : 3; }
    virtual int  getEntityTypeId() const;

    virtual bool playerInteract();

    virtual const char* getHurtSound()  { return "mob.creeper"; }
    virtual const char* getDeathSound() { return "mob.creeperdeath"; }

    float getSwelling(float a) const;

    bool isPowered() const { return powered; }
    virtual void thunderHit();
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
    virtual int  getSkullType() { return SKULL_CREEPER; }

    bool canDropHead() const { return headsDropped < 1; }
    void headDropped() { headsDropped++; }
    static const int MAX_SWELL = 30;

protected:
    virtual int  getDeathLoot();
    virtual void die(const DamageSource& source);
    virtual void checkHurtTarget(Entity* target, float d);
    virtual void checkCantSeeTarget(Entity* target, float d);

    virtual bool doHurtTarget(Entity*) { return false; }

private:
    int swell, oldSwell, swellDir;
    bool powered;
    int headsDropped;
};

#endif
