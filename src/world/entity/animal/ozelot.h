
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_OZELOT_H
#define MCPSP_WORLD_ENTITY_ANIMAL_OZELOT_H

#include "world/entity/animal/tamable_animal.h"
#include "world/item/item.h"

class TemptGoal;

class Ozelot : public TamableAnimal {
public:
    static constexpr float SNEAK_SPEED = 0.18f;
    static constexpr float WALK_SPEED = 0.23f;
    static constexpr float FOLLOW_SPEED = 0.3f;
    static constexpr float SPRINT_SPEED = 0.4f;

    static const int TYPE_OZELOT = 0;
    static const int TYPE_BLACK = 1;
    static const int TYPE_RED = 2;
    static const int TYPE_SIAMESE = 3;

    Ozelot(Level* level);
    virtual ~Ozelot();

    virtual int  getEntityTypeId() const;
    virtual bool useNewAi() { return true; }
    virtual void serverAiMobStep();
    virtual bool removeWhenFarAway();
    virtual int  getMaxHealth() { return 10; }
    virtual void causeFallDamage(float) {}

    virtual const char* getAmbientSound();
    virtual const char* getHurtSound()  { return "mob.cat.hitt"; }
    virtual const char* getDeathSound() { return "mob.cat.hitt"; }
    virtual float getSoundVolume() { return 0.4f; }
    virtual int  getDeathLoot() { return ITEM_LEATHER; }
    virtual void dropDeathLoot(bool, int) {}

    virtual bool doHurtTarget(Entity* target);
    virtual bool hurt(const DamageSource& source, int dmg);
    virtual bool playerInteract();
    virtual AgableMob* getBreedOffspring(AgableMob* partner);
    virtual bool isFood(ItemInstance* item);
    virtual bool canMate(Animal* animal);
    virtual bool canSpawn();
    virtual bool isSneaking() { return sneaking; }

    int  getCatType() const { return catType; }
    void setCatType(int type) { catType = type; }
    bool isSprinting() const { return sprinting; }

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    TemptGoal* temptGoal;
    int  catType = TYPE_OZELOT;
    bool sneaking = false, sprinting = false;
};

#endif
