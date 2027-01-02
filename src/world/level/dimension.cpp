#include "net/net_game.h"
#include "world/level/local_players.h"
#include "world/level/dimension.h"
#include "world/level/world.h"

static void setSize(int dim) {
    g_dimension = dim;
#if WORLD_SIZE_CHUNKS
    g_worldChunks = dimSizeChunks(dim);
#endif
}

void dimensionApply(int dim) {
    setSize(dim);
    chunkInitBrightRamp();
}

void dimensionSet(int dim) {
    if (dim == g_dimension) return;
    setSize(dim);
    chunkRampGame(dim);
}

void dimensionLook(int dim) {
    dimensionSet(dim);
    chunkRampLook(dim);
    worldSkyLook();
}

bool dimAllUp() { return netGuestsHere() > 1 && g_netWanted; }
