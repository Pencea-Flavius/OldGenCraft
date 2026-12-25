
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/world.h"

static bool isEmptyTile(World* w, int x, int y, int z) { return worldBlock(w, x, y, z) == BLOCK_AIR; }

bool desertWellFeature(World* w, gen::Random& random, int x, int y, int z) {
    (void)random;
    while (isEmptyTile(w, x, y, z) && y > 2) y--;

    if (worldBlock(w, x, y, z) != BLOCK_SAND) return false;

    for (int ox = -2; ox <= 2; ox++)
        for (int oz = -2; oz <= 2; oz++)
            if (isEmptyTile(w, x + ox, y - 1, z + oz) && isEmptyTile(w, x + ox, y - 2, z + oz)) return false;

    for (int oy = -1; oy <= 0; oy++)
        for (int ox = -2; ox <= 2; ox++)
            for (int oz = -2; oz <= 2; oz++)
                gen::genSet(w, x + ox, y + oy, z + oz, BLOCK_SANDSTONE);

    gen::genSet(w, x, y, z, BLOCK_CALM_WATER);
    gen::genSet(w, x - 1, y, z, BLOCK_CALM_WATER);
    gen::genSet(w, x + 1, y, z, BLOCK_CALM_WATER);
    gen::genSet(w, x, y, z - 1, BLOCK_CALM_WATER);
    gen::genSet(w, x, y, z + 1, BLOCK_CALM_WATER);

    for (int ox = -2; ox <= 2; ox++)
        for (int oz = -2; oz <= 2; oz++)
            if (ox == -2 || ox == 2 || oz == -2 || oz == 2)
                gen::genSet(w, x + ox, y + 1, z + oz, BLOCK_SANDSTONE);
    gen::genSet(w, x + 2, y + 1, z, BLOCK_SLAB, DSLAB_SAND);
    gen::genSet(w, x - 2, y + 1, z, BLOCK_SLAB, DSLAB_SAND);
    gen::genSet(w, x, y + 1, z + 2, BLOCK_SLAB, DSLAB_SAND);
    gen::genSet(w, x, y + 1, z - 2, BLOCK_SLAB, DSLAB_SAND);

    for (int ox = -1; ox <= 1; ox++)
        for (int oz = -1; oz <= 1; oz++)
            if (ox == 0 && oz == 0) gen::genSet(w, x + ox, y + 4, z + oz, BLOCK_SANDSTONE);
            else                    gen::genSet(w, x + ox, y + 4, z + oz, BLOCK_SLAB, DSLAB_SAND);

    for (int oy = 1; oy <= 3; oy++) {
        gen::genSet(w, x - 1, y + oy, z - 1, BLOCK_SANDSTONE);
        gen::genSet(w, x - 1, y + oy, z + 1, BLOCK_SANDSTONE);
        gen::genSet(w, x + 1, y + oy, z - 1, BLOCK_SANDSTONE);
        gen::genSet(w, x + 1, y + oy, z + 1, BLOCK_SANDSTONE);
    }
    return true;
}
