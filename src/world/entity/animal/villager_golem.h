
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_VILLAGER_GOLEM_H
#define MCPSP_WORLD_ENTITY_ANIMAL_VILLAGER_GOLEM_H

#include "world/entity/animal/golem.h"
#include <memory>

class Village;

class VillagerGolem : public Golem {
public:
    VillagerGolem(Level* level);
    virtual int  getEntityTypeId() const;
    virtual bool useNewAi() { return true; }
    virtual void serverAiMobStep();
    virtual int  getMaxHealth() { return 100; }
    virtual void aiStep();
    virtual bool canAttackType(int entityTypeId);
    virtual bool doHurtTarget(Entity* target);

    virtual void knockback(Entity*, int, float, float) {}
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual void playStepSound(int xt, int yt, int zt, int t);

    virtual const char* getHurtSound()  { return "mob.irongolem.hit"; }
    virtual const char* getDeathSound() { return "mob.irongolem.death"; }

    virtual void baseTick() { int air = airSupply; Golem::baseTick(); airSupply = air; }

    std::shared_ptr<Village> getVillage() { return village.lock(); }
    int  getAttackAnimationTick() const { return attackAnimationTick; }
    void offerFlower(bool offer);
    void armStep(bool begin) { if (begin) attackAnimationTick = 10; else if (attackAnimationTick > 0) attackAnimationTick--; if (offerFlowerTick > 0) offerFlowerTick--; }
    int  getOfferFlowerTick() const { return offerFlowerTick; }
    bool isPlayerCreated() const { return playerCreated; }
    void setPlayerCreated(bool value) { playerCreated = value; }

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    int  villageUpdateInterval = 0;
    std::weak_ptr<Village> village;
    int  attackAnimationTick = 0;
    int  offerFlowerTick = 0;
    bool playerCreated = false;
};

#endif
