
#ifndef MCPSP_TILE_HUGE_MUSHROOM_TILE_H
#define MCPSP_TILE_HUGE_MUSHROOM_TILE_H

#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"

class HugeMushroomTile : public Tile {
public:
    HugeMushroomTile(unsigned char id, const Material& m, int type) : Tile(id, m), type(type) {}
    void getTexture(unsigned char data, int face, int* col, int* row, unsigned int* tint);
    Drop getResource(int data);
    int  getResourceCount(int data, Random& rng);
private:
    int type;
};

#endif
