
#ifndef MCPSP_WORLD_ENTITY_FISHING_HOOK_H
#define MCPSP_WORLD_ENTITY_FISHING_HOOK_H

#include "world/entity/entity.h"

class Player;

class FishingHook : public Entity {
    typedef Entity super;
public:
    FishingHook(Level* level);
    FishingHook(Level* level, Player* mob);

    virtual ~FishingHook();

    virtual int  getEntityTypeId() const;

    virtual bool shouldRenderAtSqrDistance(float distance) {
        float size = bb.getSize() * 4;
        size *= 64.0f;
        return distance < size * size;
    }
    void shoot(float xd, float yd, float zd, float pow, float uncertainty);
    virtual void tick();

    virtual bool save(CompoundTag*) { return false; }
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
    virtual float getShadowHeightOffs() { return 0; }
    int  retrieve();
    virtual void remove();

    int  xTile, yTile, zTile;
    int  lastTile;
    bool inGround;
    int  shakeTime;
    Player* owner;

    bool  shown;
    float toX, toY, toZ;

private:
    void _init();
    int  life;
    int  flightTime;
    int  nibble;

    int  hookedInId;
};

#endif
