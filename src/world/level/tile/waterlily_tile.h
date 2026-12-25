
#ifndef MCPSP_TILE_WATERLILY_TILE_H
#define MCPSP_TILE_WATERLILY_TILE_H

#include "world/level/tile/tile.h"

class WaterlilyTile : public Tile {
public:
    explicit WaterlilyTile(unsigned char id);
    void getTexture(unsigned char data, int face, int* col, int* row, unsigned int* tint);
    bool mayPlace(World* w, int x, int y, int z);
    bool canSurvive(World* w, int x, int y, int z);
};

#endif
