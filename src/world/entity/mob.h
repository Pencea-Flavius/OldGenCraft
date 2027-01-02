
#ifndef MCPSP_WORLD_ENTITY_MOB_H
#define MCPSP_WORLD_ENTITY_MOB_H

#include "world/entity/entity.h"
#include "world/entity/ai/goal_selector.h"
#include "world/level/pathfinder/path.h"
#include "world/entity/entity_types.h"
#include "world/effect/mob_effect.h"
#include <map>
#include <math.h>

class LookControl;
class MoveControl;
class JumpControl;
class BodyControl;
class PathNavigation;
class Sensing;

float mobAiRange();

bool mobSeenToTheEdge(const Entity* e);

struct MobGear {
    ItemInstance* item[5];
    float drop[5];
};

class Mob : public Entity {
public:
    Mob(Level* level);
    virtual ~Mob();

    float xxa, yya, yRotA;
    bool  flying;
    bool  jumping;
    float flyingSpeed;

    float walkingSpeed;

    float flySlowdown;
    float defaultLookAngle;

    int   health, lastHealth, lastHurt;
    int   hurtTime, hurtDuration, deathTime, attackTime;
    int   lastHurtByPlayerTime;

    int   xpReward = 0;
    virtual int  getExperienceReward() { return xpReward; }
    virtual bool isAlwaysExperienceDropper() { return false; }
    void dropDeathExperience();
    int   noJumpDelay;
    int   invulnerableDuration;
    int   dmgSpill;
    float hurtDir;
    int   noActionTime;

    float yHeadRot, yHeadRotO;
    float yBodyRot, yBodyRotO;
    float walkAnimSpeed, walkAnimSpeedO;
    float walkAnimPos,   walkAnimPosO;
    float run, oRun, animStep, animStepO;
    int   lookTime;

    float attackAnim, oAttackAnim;
    int   swingTime;
    bool  swinging;
    bool  swingOdd;
    void  swing();
    void  updateAttackAnim();

    float getAttackAnim(float a) {
        float aa = attackAnim;
        if (aa < oAttackAnim) aa += 1.0f;
        return oAttackAnim + (aa - oAttackAnim) * a;
    }

    virtual bool isMob() { return true; }

    virtual bool removeWhenFarAway() { return true; }

    static void tickExtraWandering(Level* level);
    int extraWanderQuadrant() const;

    virtual void finalizeMobSpawn() {}

    virtual bool isWaterMob() { return false; }
    virtual bool isPickable() { return true; }
    virtual bool isPushable() { return true; }
    virtual bool pushesOthers() { return true; }
    virtual bool playerInteract() { return false; }
    virtual int  getMaxHealth() { return 10; }
    virtual bool isBaby() { return false; }

    enum MobType { UNDEFINED, UNDEAD, ARTHROPOD };
    virtual MobType getMobType() { return UNDEFINED; }
    bool isInvertedHealAndHarm() { return getMobType() == UNDEAD; }

    std::map<int, MobEffectInstance> activeEffects;
    bool effectsDirty = false;
    unsigned int effectColor = 0;
    bool effectsAmbient = false;
    bool canPickUpLoot = false;
    bool persistenceRequired = false;
    void tickEffects();
    void effectSwirl();
    void removeAllEffects();
    bool hasEffect(int id) const { return activeEffects.count(id) != 0; }
    MobEffectInstance* getEffect(int id);
    void addEffect(const MobEffectInstance& newEffect);
    void removeEffect(int id);
    virtual bool canBeAffected(const MobEffectInstance& newEffect);
    virtual void onEffectAdded(MobEffectInstance& ) { effectsDirty = true; }
    virtual void onEffectUpdated(MobEffectInstance& ) { effectsDirty = true; }
    virtual void onEffectRemoved(MobEffectInstance& ) { effectsDirty = true; }
    virtual void outOfWorld();
    virtual bool isImmobile() { return health <= 0; }

    virtual bool useNewAi() { return false; }
    virtual void newServerAiStep();
    virtual void serverAiMobStep() {}

    virtual void ate() {}

    LookControl*    getLookControl() { return lookControl; }
    MoveControl*    getMoveControl() { return moveControl; }
    JumpControl*    getJumpControl() { return jumpControl; }
    BodyControl*    getBodyControl() { return bodyControl; }
    PathNavigation* getNavigation();
    Sensing*        getSensing()     { return sensing; }

    GoalSelector goalSelector;
    GoalSelector goalSelector2;

    virtual float getBaseSpeed() { return 0.1f; }
    float getSpeed() { return useNewAi() ? speed : getBaseSpeed(); }
    void  setSpeed(float s) { speed = s; yya = s; }
    void  setYya(float v) { yya = v; }
    void  setJumping(bool v) { jumping = v; }
    virtual float getMaxHeadXRot() { return 40.0f; }

    void lookAt(Entity* e, float yMax, float xMax);

    static const int STEER_TURN_RATE = 30;
    static const int BODY_TURN_RATE  = 30;

    Mob* getLastHurtByMob();
    virtual void setLastHurtByMob(Mob* m);
    int  lastHurtByMobId, lastHurtByMobTime;

    Mob* getLastHurtMob();
    void setLastHurtMob(Entity* e) { if (e && e->isMob()) lastHurtMobId = e->entityId; }
    int  lastHurtMobId;

    virtual bool   isTame() { return false; }
    virtual Mob*   getOwner() { return 0; }

    virtual bool   isMonsterClass() { return false; }

    virtual bool   canAttackType(int entityTypeId) {
        return !(entityTypeId == EntityTypes::IdCreeper || entityTypeId == EntityTypes::IdGhast);
    }

    bool isWithinRestriction() { return isWithinRestriction((int)floorf(x), (int)floorf(y), (int)floorf(z)); }
    bool isWithinRestriction(int x, int y, int z) {
        if (restrictRadius == -1) return true;
        int dx = restrictX - x, dy = restrictY - y, dz = restrictZ - z;
        return (float)(dx * dx + dy * dy + dz * dz) < restrictRadius * restrictRadius;
    }
    void restrictTo(int x, int y, int z, int radius) {
        restrictX = x; restrictY = y; restrictZ = z; restrictRadius = (float)radius;
    }
    void clearRestriction() { restrictRadius = -1.0f; }
    bool hasRestriction() const { return restrictRadius != -1.0f; }
    int  restrictX = 0, restrictY = 0, restrictZ = 0;
    float restrictRadius = -1.0f;

    int  attackTargetId;
    Entity* getTarget();
    virtual void setTarget(Entity* e) { attackTargetId = e ? e->entityId : 0; }

    virtual bool doHurtTarget(Entity* ) { return false; }

    virtual void performRangedAttack(Entity* , float ) {}
    float speed;

    Path path;

    virtual void tick();

    virtual void rideTick();
    virtual void baseTick();
    virtual void aiStep();
    virtual void updateAi();

    void applySwimUrge();

    virtual void checkDespawn();

    virtual void tickDeath();
    void updateWalkAnim();
    virtual void jumpFromGround();
    virtual float getWalkingSpeedModifier();

    virtual bool canSee(Entity* e);

    virtual bool hurt(const DamageSource& source, int damage);
    virtual void actuallyHurt(const DamageSource& source, int damage);
    virtual int  getArmorValue();
    virtual void hurtArmor(int ) {}
    virtual int getDamageAfterMagicAbsorb(const DamageSource& source, int damage);
    int getDamageAfterArmorAbsorb(const DamageSource& source, int damage);
    virtual void knockback(Entity* source, int damage, float xdir, float zdir);
    virtual void die(const DamageSource& source);
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual int  getDeathLoot() { return 0; }

    virtual int  getSkullType() { return -1; }

    virtual void dropRareDeathLoot(int ) {}
    void heal(int amount);

    virtual int decreaseAirSupply(int currentSupply) { return currentSupply - 1; }

    virtual ItemInstance* getCarriedItem() { return getGear(0); }

    MobGear* gear = 0;
    ItemInstance* getGear(int slot) const { return gear ? gear->item[slot] : 0; }
    void setGear(int slot, const ItemInstance& item);
    void clearGear();
    static int gearSlotFor(const ItemInstance& item);
    virtual int getEquipmentSlots(ItemInstance** out);
protected:
    void wearRandomArmor();
    void enchantGear();
    void rollPickUpLoot();
    void pickUpLoot();
    void dropGear(bool killedByPlayer, int looting);
public:

    void breakItem(const ItemInstance& item);

    bool isHurt() { return health > 0 && health < getMaxHealth(); }
    virtual void animateHurt();
    virtual bool isAlive();

    virtual bool canSpawn();
    virtual int  getMaxSpawnClusterSize() { return 4; }

    bool fromSpawner;

    virtual float getHeadHeight() { return bbHeight * 0.85f; }

    virtual const char* getHurtSound()  { return "damage.hurtflesh"; }
    virtual const char* getDeathSound() { return "damage.hurtflesh"; }
    virtual const char* getAmbientSound() { return 0; }
    virtual float getSoundVolume() { return 1.0f; }

    virtual float getVoicePitch();
    virtual int   getAmbientSoundInterval() { return 8 * TicksPerSecond; }
    void playAmbientSound();
    int  ambientSoundTime;

    virtual void travel(float xs, float yf);

    virtual void causeFallDamage(float dist);

    virtual int  getMaxFallDistance();

protected:
    virtual void readAdditionalSaveData(CompoundTag* tag);
    virtual void addAdditonalSaveData(CompoundTag* tag);

    bool isFreeM(float dx, float dy, float dz);
    unsigned char bodyBlock();
    virtual bool onLadder();

    LookControl*    lookControl;
    MoveControl*    moveControl;
    JumpControl*    jumpControl;
    BodyControl*    bodyControl;
    PathNavigation* navigation;
    Sensing*        sensing;
};

#endif
