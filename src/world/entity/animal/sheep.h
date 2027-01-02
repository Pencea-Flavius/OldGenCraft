
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_SHEEP_H
#define MCPSP_WORLD_ENTITY_ANIMAL_SHEEP_H

#include "world/entity/animal/animal.h"

class Sheep : public Animal {
public:

    static const float COLOR[16][3];

    Sheep(Level* level);
    virtual ~Sheep();

    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 8; }
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
    virtual bool playerInteract();
    virtual bool  useNewAi() { return true; }
    virtual bool  isFood(ItemInstance* item);
    virtual AgableMob* getBreedOffspring(AgableMob* partner);
    virtual void  serverAiMobStep();
    virtual void  ate();

    virtual const char* getAmbientSound() { return "mob.sheep"; }
    virtual const char* getStepSound()    { return "mob.sheep.step"; }
    virtual const char* getHurtSound()    { return "mob.sheep"; }
    virtual const char* getDeathSound()   { return "mob.sheep"; }

    int  getColor() const { return woolColor; }
    bool isSheared() const { return sheared; }
    void setColor(int c) { woolColor = c & 0x0f; }
    void setSheared(bool v) { sheared = v; }

    static const int EAT_ANIMATION_TICKS = 40;
    void  eatStep(bool begin) { if (begin) eatAnimationTick = EAT_ANIMATION_TICKS; else if (eatAnimationTick > 0) eatAnimationTick--; }
    int   getEatAnimationTick() const { return eatAnimationTick; }
    float getHeadEatPositionScale(float a) const;
    float getHeadEatAngleScale(float a) const;

    static int getSheepColor(Random& random);

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    class EatTileGoal* eatTileGoal;
    int  woolColor;
    bool sheared;
    int  eatAnimationTick = 0;
};

#endif
