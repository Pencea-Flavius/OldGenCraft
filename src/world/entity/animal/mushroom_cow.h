
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_MUSHROOM_COW_H
#define MCPSP_WORLD_ENTITY_ANIMAL_MUSHROOM_COW_H

#include "world/entity/animal/cow.h"

class MushroomCow : public Cow {
public:
    MushroomCow(Level* level);

    virtual int  getEntityTypeId() const;
    virtual bool playerInteract();
    virtual bool canSpawn();
    virtual AgableMob* getBreedOffspring(AgableMob* partner);
};

#endif
