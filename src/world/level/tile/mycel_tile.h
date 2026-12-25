
#ifndef MCPSP_TILE_MYCEL_TILE_H
#define MCPSP_TILE_MYCEL_TILE_H

#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"

class MycelTile : public Tile {
public:
    explicit MycelTile(unsigned char id) : Tile(id, Material::grass) { randomTicks = true; }
    void getTexture(unsigned char data, int face, int* col, int* row, unsigned int* tint);
    void randomTick(World* w, int x, int y, int z);
    Drop getResource(int data);
};

#endif
