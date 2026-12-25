#include "world/level/tile/mycel_tile.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

#include <stdlib.h>

void MycelTile::getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
    *tint = 0xFFFFFFFFu;
    if (f == F_TOP)       { *col = 14; *row = 4; }
    else if (f == F_DOWN) { *col = 2;  *row = 0; }
    else                  { *col = 13; *row = 4; }
}

void MycelTile::randomTick(World* w, int x, int y, int z) {
    const int MIN_BRIGHTNESS = 4, MAX_BRIGHTNESS = 15;
    if (lightRawAt(w, x, y + 1, z) < MIN_BRIGHTNESS && lightOpacity(worldBlock(w, x, y + 1, z)) > 2) {
        worldSetBlockAndData(w, x, y, z, BLOCK_DIRT, 0);
        worldNotifyNeighborsChanged(w, x, y, z);
        return;
    }
    if (lightRawAt(w, x, y + 1, z) < MAX_BRIGHTNESS - 6) return;
    for (int i = 0; i < 4; i++) {
        int xt = x + (rand() % 3) - 1;
        int yt = y + (rand() % 5) - 3;
        int zt = z + (rand() % 3) - 1;
        unsigned char above = worldBlock(w, xt, yt + 1, zt);
        if (worldBlock(w, xt, yt, zt) == BLOCK_DIRT && lightRawAt(w, xt, yt + 1, zt) >= MIN_BRIGHTNESS &&
            lightOpacity(above) <= 2) {
            worldSetBlockAndData(w, xt, yt, zt, id, 0);
            worldNotifyNeighborsChanged(w, xt, yt, zt);
        }
    }
}

Drop MycelTile::getResource(int) {
    return Tile::tiles[BLOCK_DIRT]->getResource(0);
}
