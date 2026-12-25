
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_PISTON_PIECE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_PISTON_PIECE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"

class PistonPieceEntity : public TileEntity {
    typedef TileEntity super;
public:
    PistonPieceEntity();
    PistonPieceEntity(int id, int data, int facing, bool extending, bool isSourcePiston);

    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);
    virtual void tick();

    int  getId() const { return id; }
    int  getData() const { return data; }
    bool isExtending() const { return extending; }
    int  getFacing() const { return facing; }
    bool isSourcePiston() const { return sourcePiston; }
    float getProgress(float a) const { if (a > 1) a = 1; return progressO + (progress - progressO) * a; }
    float getXOff(float a) const;
    float getYOff(float a) const;
    float getZOff(float a) const;
    void finalTick();

private:
    void moveCollidedEntities(float progress, float amount);
    int id, data, facing;
    bool extending, sourcePiston;
    float progress, progressO;
};

#endif
