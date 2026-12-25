
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_ENDER_CHEST_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_ENDER_CHEST_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"

class Player;

class EnderChestTileEntity : public TileEntity {
public:
    EnderChestTileEntity();
    virtual ~EnderChestTileEntity();

    virtual void tick();

    void triggerEvent(int b0, int b1);
    void startOpen();
    void stopOpen();
    bool stillValid(Player* player);

    float openness, oOpenness;
    int openCount;
private:
    int tickInterval;
};

#endif
