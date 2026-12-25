
#ifndef MCPSP_WORLD_ENTITY_EXPERIENCE_ORB_H
#define MCPSP_WORLD_ENTITY_EXPERIENCE_ORB_H

#include "world/entity/entity.h"

class LocalPlayer;

class ExperienceOrb : public Entity {
    typedef Entity super;
public:
    static void* operator new(size_t n) { return dropAlloc(n); }
    ExperienceOrb(Level* level);
    ExperienceOrb(Level* level, float x, float y, float z, int count);

    static const int MAX_ORBS = 50;

    virtual void tick();
    virtual bool hurt(const DamageSource& source, int damage);
    virtual void playerTouch(Player* player);
    bool updateInWaterState() override;
    virtual bool shouldRender(float cx, float cy, float cz);
    virtual bool isAttackable() { return false; }
    virtual int  getEntityTypeId() const;

    int getValue() const { return value; }
    int getIcon() const;

    static int getExperienceValue(int maxValue);

    static void spawnOrbs(Level* level, float x, float y, float z, int amount);

    static void spawnOne(Level* level, float x, float y, float z, int value);

    int age;
    int throwTime;

protected:
    virtual void burn(int dmg);
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    void init();
    int health;
    int value;
    LocalPlayer* followingPlayer;
    int followingTime;
};

#endif
