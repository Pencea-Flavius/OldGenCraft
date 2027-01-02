
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_SQUID_H
#define MCPSP_WORLD_ENTITY_ANIMAL_SQUID_H

#include "world/entity/animal/water_animal.h"

class Squid : public WaterAnimal {
public:
    Squid(Level* level);

    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 10; }

    virtual const char* getAmbientSound() { return 0; }
    virtual const char* getHurtSound()    { return 0; }
    virtual const char* getDeathSound()   { return 0; }
    virtual float getSoundVolume() { return 0.4f; }
    virtual int  getDeathLoot() { return 0; }
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);

    virtual void aiStep();
    void swimStep(bool shown);
    virtual void travel(float xa, float ya);
    virtual void updateAi();
    virtual bool canSpawn();

    float xBodyRot, xBodyRotO;
    float zBodyRot, zBodyRotO;

    float tentacleMovement, oldTentacleMovement;
    float tentacleAngle, oldTentacleAngle;

private:
    float speed;
    float tentacleSpeed;
    float rotateSpeed;

    float tx, ty, tz;
};

#endif
