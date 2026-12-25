
#ifndef MCPSP_WORLD_ENTITY_MONSTER_ZOMBIE_H
#define MCPSP_WORLD_ENTITY_MONSTER_ZOMBIE_H

#include "world/entity/monster/monster.h"
#include "world/entity/entity_types.h"
#include "world/item/item.h"

class Zombie : public Monster {
public:
    Zombie(Level* level);

    virtual int  getMaxHealth() { return 20; }

    virtual int  getArmorValue() { int v = Monster::getArmorValue() + 2; return v >= 20 ? 20 : v; }
    virtual void aiStep();

    virtual bool useNewAi() { return true; }
    virtual int  getEntityTypeId() const;
    virtual MobType getMobType() { return UNDEAD; }
    virtual int  getDeathLoot();
    virtual void dropRareDeathLoot(int rareLootLevel);

    virtual bool isBaby() { return baby; }

    virtual int  getSkullType() { return getEntityTypeId() == EntityTypes::IdZombie ? SKULL_ZOMBIE : -1; }
    void setBaby(bool b);
    virtual float getWalkingSpeedModifier();
    virtual void finalizeMobSpawn();
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    bool isVillager() const { return villager; }
    void setVillager(bool v) { villager = v; }
    bool isConverting() const { return converting; }
    virtual bool doHurtTarget(Entity* target);

    virtual int  getMeleeDamage() { return 3 + (getMaxHealth() - health) * 4 / getMaxHealth(); }
    virtual void tick();
    virtual void killed(Mob* mob);
    virtual bool playerInteract();

    static const int MAX_SPECIAL_BLOCKS_COUNT = 14;
    static const int SPECIAL_BLOCK_RADIUS = 4;

    virtual const char* getAmbientSound() { return "mob.zombie"; }
    virtual const char* getStepSound()    { return "mob.zombie.step"; }
    virtual const char* getHurtSound()    { return "mob.zombiehurt"; }
    virtual const char* getDeathSound()   { return "mob.zombiedeath"; }

protected:
    Zombie(Level* level, int rendererId);
    bool baby;

    void addZombieGoals(float speed, int meleeType, bool alertOthers);

private:
    static const int VILLAGER_CONVERSION_WAIT_MIN = 20 * 60 * 3;
    static const int VILLAGER_CONVERSION_WAIT_MAX = 20 * 60 * 5;
    void startConverting(int time);
    void finishConversion();
    int  getConversionProgress();

    bool villager = false;
    bool converting = false;
    int  villagerConversionTime = 0;
};

#endif
