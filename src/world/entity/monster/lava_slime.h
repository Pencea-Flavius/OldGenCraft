
#ifndef MCPSP_WORLD_ENTITY_MONSTER_LAVA_SLIME_H
#define MCPSP_WORLD_ENTITY_MONSTER_LAVA_SLIME_H

#include "world/entity/monster/slime.h"

class LavaSlime : public Slime {
public:
    LavaSlime(Level* level);

    virtual int  getEntityTypeId() const;
    virtual bool canSpawn();
    virtual int  getArmorValue();
    virtual float getBrightness(float ) { return 1.0f; }
    virtual bool isFullBright() { return true; }
    virtual int  getDeathLoot();
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual bool isOnFire() { return false; }
    virtual void jumpFromGround();
    virtual void causeFallDamage(float ) {}
    virtual bool isInLava() { return false; }

protected:
    virtual void spawnSquishParticle(float x, float y, float z);
    virtual const char* getSquishSound();
    virtual void decreaseSquish() { targetSquish = targetSquish * 0.90f; }
    virtual int  getJumpDelay();
    virtual Slime* createChild(int reserve);
    virtual bool isDealsDamage() { return true; }
    virtual int  getAttackDamage() { return Slime::getAttackDamage() + 2; }
    virtual bool doPlayLandSound() { return true; }
};

#endif
