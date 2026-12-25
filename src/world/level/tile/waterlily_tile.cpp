#include "world/level/tile/waterlily_tile.h"
#include "world/level/tile/material.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

WaterlilyTile::WaterlilyTile(unsigned char id) : Tile(id, Material::plant, false) {
    shape = SHAPE_WATERLILY;
    cube = false;
}

void WaterlilyTile::getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
    *col = 12; *row = 4;
    *tint = 0xFF308020u;
}

bool WaterlilyTile::mayPlace(World* w, int x, int y, int z) {
    return Tile::mayPlace(w, x, y, z) && worldBlock(w, x, y - 1, z) == BLOCK_CALM_WATER;
}

bool WaterlilyTile::canSurvive(World* w, int x, int y, int z) {
    if (y < 0 || y >= WORLD_H) return false;
    return isWaterId(worldBlock(w, x, y - 1, z)) && worldData(w, x, y - 1, z) == 0;
}
