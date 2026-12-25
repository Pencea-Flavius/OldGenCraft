#ifndef MCPSP_WORLD_LEVEL_TILE_HEAVY_TILE_H
#define MCPSP_WORLD_LEVEL_TILE_HEAVY_TILE_H

#include "world/level/tile/tile.h"

class FallingTile;

struct HeavyTile : Tile {
    HeavyTile(unsigned char i, const Material& m = Material::sand, bool isSolidRender = true)
        : Tile(i, m, isSolidRender) { scheduledTick = true; }
    void onPlace(World* w, int x, int y, int z);
    void neighborChanged(World* w, int x, int y, int z);
    void tick(World* w, int x, int y, int z) { checkSlide(w, x, y, z); }
    void checkSlide(World* w, int x, int y, int z);
    virtual void falling(FallingTile* entity) { (void)entity; }
    virtual void onLand(World* w, int x, int y, int z, int data) { (void)w; (void)x; (void)y; (void)z; (void)data; }

    static bool isFree(World* w, int x, int y, int z);

    static bool dropsInstantly(World* w, int x, int y, int z, int id);
    HeavyTile* asHeavyTile() { return this; }
};

#endif
