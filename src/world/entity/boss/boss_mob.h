
#ifndef MCPSP_WORLD_ENTITY_BOSS_BOSS_MOB_H
#define MCPSP_WORLD_ENTITY_BOSS_BOSS_MOB_H

#include "world/entity/mob.h"

class BossMobPart;

class BossMob : public Mob {
public:
    explicit BossMob(Level* level) : Mob(level), maxHealth(100) { health = getMaxHealth(); }
    virtual int  getMaxHealth() { return maxHealth; }
    virtual bool hurt(BossMobPart*, const DamageSource& source, int damage) { return hurt(source, damage); }
    virtual bool hurt(const DamageSource&, int) { return false; }
protected:
    bool reallyHurt(const DamageSource& source, int damage) { return Mob::hurt(source, damage); }
    int maxHealth;
};

class BossMobPart : public Entity {
public:
    BossMobPart() : Entity(0), bossMob(0), id("") {}

    void bind(BossMob* boss, const char* partId, float w, float h) {
        bossMob = boss;
        id = partId;
        setLevel(boss->level);
        setSize(w, h);
    }
    virtual int  getEntityTypeId() const { return 0; }
    virtual void readAdditionalSaveData(CompoundTag*) {}
    virtual void addAdditonalSaveData(CompoundTag*) {}
    virtual bool isPickable() { return true; }
    virtual bool hurt(const DamageSource& source, int damage) { return bossMob->hurt(this, source, damage); }

    BossMob* bossMob;
    const char* id;
};

#endif
