
#ifndef MCPSP_WORLD_ENTITY_MONSTER_SPIDER_H
#define MCPSP_WORLD_ENTITY_MONSTER_SPIDER_H

#include "world/entity/monster/monster.h"

class Spider : public Monster {
public:
    Spider(Level* level);

    virtual int  getMaxHealth() { return 16; }
    virtual void tick();
    virtual bool onLadder();
    virtual void makeStuckInWeb();
    virtual int  getEntityTypeId() const;
    virtual MobType getMobType() { return ARTHROPOD; }

    virtual float getRideHeight() { return bbHeight * 0.75f - 0.5f; }

    virtual const char* getAmbientSound() { return "mob.spider"; }
    virtual const char* getStepSound()    { return "mob.spider.step"; }
    virtual const char* getHurtSound()    { return "mob.spider"; }
    virtual const char* getDeathSound()   { return "mob.spiderdeath"; }

    bool isClimbing() const { return climbing; }

    virtual float getModelScale() const { return 1.0f; }

protected:
    virtual Entity* findAttackTarget();
    virtual void    checkHurtTarget(Entity* target, float d);
    virtual int     getDeathLoot();

    virtual void    dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);

private:
    bool climbing;
};

class CaveSpider : public Spider {
public:
    CaveSpider(Level* level);
    virtual int   getMaxHealth() { return 12; }
    virtual float getModelScale() const { return 0.7f; }
    virtual int   getEntityTypeId() const;
    virtual bool  doHurtTarget(Entity* target);
};

#endif
