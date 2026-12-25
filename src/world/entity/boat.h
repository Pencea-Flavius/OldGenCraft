
#ifndef MCPSP_WORLD_ENTITY_BOAT_H
#define MCPSP_WORLD_ENTITY_BOAT_H

#include "world/entity/entity.h"

class Boat : public Entity {
    typedef Entity super;
public:
    Boat(Level* level);
    Boat(Level* level, float x, float y, float z);
    virtual ~Boat();

    virtual void tick();
    virtual int  getEntityTypeId() const;
    virtual EntityRendererId queryEntityRenderer();

    virtual const AABB* getCollideAgainstBox(Entity* e) { return &e->bb; }
    virtual const AABB* getCollideBox() { return &bb; }
    virtual bool isPushable() { return true; }
    virtual bool isPickable() { return !removed; }

    virtual float getRideHeight() { return bbHeight * 0.0f - 0.3f; }
    virtual float getShadowHeightOffs() { return 0.0f; }

    virtual bool hurt(const DamageSource& source, int damage);
    virtual bool interact();

    virtual void positionRider(bool dying);

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    int hurtTime;
    int hurtDir;
    int damage;

    static int liveCount;

private:
    void init();
    float acceleration;

    static const float MAX_SPEED;
    static const float MAX_COLLISION_SPEED;
    static const float MIN_ACCELERATION;
    static const float MAX_ACCELERATION;
};

#endif
