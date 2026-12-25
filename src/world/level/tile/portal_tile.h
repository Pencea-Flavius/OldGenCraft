
#ifndef MCPSP_TILE_PORTAL_TILE_H
#define MCPSP_TILE_PORTAL_TILE_H

#include "world/level/tile/tile.h"

class Entity;

class PortalTile : public Tile {
public:
    explicit PortalTile(unsigned char id);
    void getTexture(unsigned char data, int face, int* col, int* row, unsigned int* tint);
    int  getAABB(const World*, int, int, int, BlockAABB*) { return 0; }
    void neighborChanged(World* w, int x, int y, int z);
    void entityInside(World* w, int x, int y, int z, Entity* e);
    void randomTick(World* w, int x, int y, int z);
    void animateTick(World* w, int x, int y, int z);
    Drop getResource(int) { Drop d = { 0, 0, 0 }; return d; }

    static bool trySpawnPortal(World* w, int x, int y, int z, bool actuallySpawn);
};

void portalForce(World* w, Entity* e);

#endif
