
#ifndef MCPSP_WORLD_ENTITY_BOSS_WITHER_BOSS_H
#define MCPSP_WORLD_ENTITY_BOSS_WITHER_BOSS_H

#include "world/entity/monster/monster.h"

struct World;

class WitherBoss : public Monster {
public:
    WitherBoss(Level* level);
    virtual ~WitherBoss() { live--; }

    static int live;

    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 300; }
    virtual bool useNewAi() { return true; }
    virtual MobType getMobType() { return UNDEAD; }
    virtual float getHeadHeight() { return 3.0f; }
    virtual int  getArmorValue() { return 4; }
    virtual float getShadowHeightOffs() { return bbHeight / 8.0f; }
    virtual bool isFullBright() { return true; }
    virtual float getBrightness(float) { return 1.0f; }

    virtual void aiStep();
    virtual void newServerAiStep();
    virtual void serverAiMobStep();
    virtual void performRangedAttack(Entity* target, float uncertainty);
    virtual bool hurt(const DamageSource& source, int damage);
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual bool canBeAffected(const MobEffectInstance&) { return false; }
    virtual void causeFallDamage(float) {}
    virtual void makeStuckInWeb() {}
    virtual bool removeWhenFarAway() { return false; }
    virtual void checkDespawn() { noActionTime = 0; }

    virtual const char* getAmbientSound() { return "mob.wither.idle"; }
    virtual const char* getHurtSound()    { return "mob.wither.hurt"; }
    virtual const char* getDeathSound()   { return "mob.wither.death"; }

    void makeInvulnerable();
    bool isPowered() { return health <= getMaxHealth() / 2; }

    int   invulnerableTicks;
    float headYaw[2], headPitch[2];

protected:
    virtual Entity* findAttackTarget();
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    void headPos(int head, float* hx, float* hy, float* hz);
    void shootAt(int head, float tx, float ty, float tz, bool dangerous);
    void shootAt(int head, Entity* target);
    Entity* pickTarget(float rx, float ry, float rz, bool needSight, bool nearest);
    void tickSideHeads();
    void breakBlocks();

    int sideTarget[2], nextHeadUpdate[2], idleHeadUpdates[2];
    int blockBreakTime;
};

void witherTrySummon(World* w, int x, int y, int z);

#endif
