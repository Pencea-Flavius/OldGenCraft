
#ifndef MCPSP_WORLD_ENTITY_ANIMAL_TAMABLE_ANIMAL_H
#define MCPSP_WORLD_ENTITY_ANIMAL_TAMABLE_ANIMAL_H

#include "world/entity/animal/animal.h"

class SitGoal;

class TamableAnimal : public Animal {
public:
    TamableAnimal(Level* level);
    virtual ~TamableAnimal();

    virtual bool isTame() { return m_tame; }
    void setTame(bool value) { m_tame = value; }
    bool isSitting() const { return sitting; }
    void setSitting(bool value) { sitting = value; }

    const char* getOwnerUUID() const { return ownerName; }
    void setOwnerUUID(const char* name);
    virtual Mob* getOwner();

    SitGoal* getSitGoal() { return sitGoal; }

    void spawnTamingParticles(bool success);

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    SitGoal* sitGoal;
    bool m_tame = false, sitting = false;
    char ownerName[24];
};

#endif
