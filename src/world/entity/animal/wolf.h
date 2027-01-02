
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_WOLF_H
#define MCPSP_WORLD_ENTITY_ANIMAL_WOLF_H

#include "world/entity/animal/tamable_animal.h"

class Wolf : public TamableAnimal {
public:
    static const int START_HEALTH = 8;
    static const int MAX_HEALTH = 20;
    static const int TAME_HEALTH = 20;

    Wolf(Level* level);

    virtual int  getEntityTypeId() const;
    virtual int  getCreatureBaseType() const;
    virtual bool useNewAi() { return true; }
    virtual void setTarget(Entity* target);
    virtual void serverAiMobStep() {}
    virtual int  getMaxHealth();

    virtual bool removeWhenFarAway() { return !isTame(); }
    virtual const char* getAmbientSound();
    virtual const char* getStepSound()    { return "mob.wolf.step"; }
    virtual const char* getHurtSound()  { return "mob.wolf.hurt"; }
    virtual const char* getDeathSound() { return "mob.wolf.death"; }
    virtual float getSoundVolume() { return 0.4f; }
    virtual int  getDeathLoot() { return 0; }

    virtual void aiStep();
    virtual void tick();
    bool  isWet() const { return m_isWet; }
    bool  shakes() const { return isShaking; }
    void  shownStep(bool wet, bool begin);
    float getWetShade(float a) const;
    float getBodyRollAngle(float a, float offset) const;
    float getHeadRollAngle(float a) const;
    virtual float getHeadHeight() { return bbHeight * 0.8f; }
    virtual float getMaxHeadXRot();
    virtual bool hurt(const DamageSource& source, int dmg);
    virtual bool doHurtTarget(Entity* target);
    virtual bool playerInteract();
    float getTailAngle() const;
    virtual bool isFood(ItemInstance* item);
    virtual int  getMaxSpawnClusterSize() { return 4; }
    bool isAngry() const { return angry; }
    void setAngry(bool value) { angry = value; }
    int  getCollarColor() const { return collarColor & 0xF; }
    void setCollarColor(int color) { collarColor = color & 0xF; }
    void tame(const char* owner, bool displayTamingParticles, bool setSitting);

    virtual AgableMob* getBreedOffspring(AgableMob* partner);
    void setIsInterested(bool value) { interested = value; }
    bool isInterested() const { return interested; }
    virtual bool canMate(Animal* animal);

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    float interestedAngle, interestedAngleO;
    bool  m_isWet, isShaking;
    float shakeAnim, shakeAnimO;
    bool  angry = false, interested = false;
    int   collarColor;
};

#endif
