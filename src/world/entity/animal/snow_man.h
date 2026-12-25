
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_SNOW_MAN_H
#define MCPSP_WORLD_ENTITY_ANIMAL_SNOW_MAN_H

#include "world/entity/animal/golem.h"

class SnowMan : public Golem {
public:
    SnowMan(Level* level);
    virtual int  getEntityTypeId() const;
    virtual bool useNewAi() { return true; }
    virtual int  getMaxHealth() { return 4; }
    virtual void aiStep();
    virtual int  getDeathLoot();
    virtual void dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel);
};

#endif
