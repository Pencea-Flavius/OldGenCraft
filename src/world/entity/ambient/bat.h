
#ifndef MCPSP_WORLD_ENTITY_AMBIENT_BAT_H
#define MCPSP_WORLD_ENTITY_AMBIENT_BAT_H

#include "world/entity/mob.h"

class Bat : public Mob {
public:
    Bat(Level* level);

    virtual int  getEntityTypeId() const;
    virtual int  getCreatureBaseType() const;
    virtual int  getMaxHealth() { return 6; }
    virtual float getSoundVolume() { return 0.1f; }
    virtual float getVoicePitch() { return Mob::getVoicePitch() * 0.95f; }
    virtual const char* getAmbientSound();
    virtual const char* getHurtSound()  { return "mob.bat.hurt"; }
    virtual const char* getDeathSound() { return "mob.bat.death"; }

    virtual bool isPushable() { return false; }
    virtual void push(Entity*) {}
    virtual bool pushesOthers() { return false; }
    virtual bool triggersPlates() { return false; }
    virtual void causeFallDamage(float) {}
    virtual bool hurt(const DamageSource& source, int damage);
    virtual void tick();
    virtual void updateAi();
    virtual bool canSpawn();

    bool isHanging() const { return hanging; }
    void setHanging(bool v) { hanging = v; }

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    bool solidAbove();
    void takeOff();

    bool  hanging, hasTarget;
    int   tx, ty, tz;
    float hangHeadYaw;
};

#endif
