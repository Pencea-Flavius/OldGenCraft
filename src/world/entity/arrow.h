
#ifndef MCPSP_WORLD_ENTITY_ARROW_H
#define MCPSP_WORLD_ENTITY_ARROW_H

#include "world/entity/entity.h"

class Arrow : public Entity {
    typedef Entity super;
public:
    Arrow(Level* level);

    Arrow(Level* level, float x, float y, float z,
          float yaw, float pitch, float speed, bool crit,
          Mob* owner, float uncertainty = 1.0f);

    static const int PICKUP_DISALLOWED = 0;
    static const int PICKUP_ALLOWED = 1;
    static const int PICKUP_CREATIVE_ONLY = 2;

    virtual void tick();
    virtual bool isAttackable() { return false; }
    virtual int  getEntityTypeId() const;

    int  damageForSpeed();
    Entity* getOwner() const;

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    int  ownerId;

    int  ownerType;
    bool inGround;
    int  life;
    int  shakeTime;
    bool critArrow;
    int   pickup;
    float baseDamage;
    int   knockback;
    int  xTile, yTile, zTile;
    int  lastTile;
    int  lastData;

    int  flightTime;
};

#endif
