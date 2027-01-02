
#ifndef MCPSP_WORLD_ENTITY_MONSTER_SLIME_H
#define MCPSP_WORLD_ENTITY_MONSTER_SLIME_H

#include "world/entity/mob.h"

class Slime : public Mob {
public:
    Slime(Level* level);

    virtual int  getEntityTypeId() const;
    virtual int  getCreatureBaseType() const;

    using Entity::setSize;
    void setSize(int size);
    int  getSize() const { return size; }
    virtual int getMaxHealth() { return size * size; }

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    virtual void tick();
    virtual void updateAi();
    virtual void remove();
    virtual void playerTouch(Player* player);

    virtual const char* getHurtSound()  { return "mob.slime"; }
    virtual const char* getDeathSound() { return "mob.slime"; }
    virtual int  getDeathLoot();
    virtual bool canSpawn();
    virtual float getSoundVolume() { return 0.4f * size; }
    virtual float getMaxHeadXRot() { return 0; }

    bool  shownOnGround = true;
    void  squishStep() { oSquish = squish += (targetSquish - squish) * .5f; if (shownOnGround != onGround) targetSquish = onGround ? -0.5f : 1; shownOnGround = onGround; decreaseSquish(); }
    float targetSquish;
    float squish;
    float oSquish;

protected:

    virtual void spawnSquishParticle(float x, float y, float z);
    virtual const char* getSquishSound() { return "mob.slime"; }
    virtual void decreaseSquish() { targetSquish = targetSquish * 0.6f; }
    virtual int  getJumpDelay();
    virtual Slime* createChild(int reserve);
    virtual bool isDealsDamage() { return size > 1; }
    virtual int  getAttackDamage() { return size; }
    virtual bool doPlayJumpSound() { return size > 1; }
    virtual bool doPlayLandSound() { return size > 2; }

private:
    int jumpDelay;
    int size;
};

#endif
