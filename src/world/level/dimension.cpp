#include "world/level/dimension.h"
#include "world/level/world.h"

#include <stdio.h>

void dimensionChunkDir(char* out, int cap, const char* worldDir, int dim) {
    if (dim == DIM_NETHER)   snprintf(out, cap, "%s/DIM-1", worldDir);
    else if (dim == DIM_END) snprintf(out, cap, "%s/DIM1", worldDir);
    else                     snprintf(out, cap, "%s", worldDir);
}

void dimensionApply(int dim) {
    g_dimension = dim;
#if WORLD_SIZE_CHUNKS

    g_worldChunks = (dim == DIM_NETHER) ? (WORLD_SIZE_CHUNKS + HELL_SCALE - 1) / HELL_SCALE
                  : (dim == DIM_END)    ? END_LEVEL_WIDTH
                                        : WORLD_SIZE_CHUNKS;
#endif
    chunkInitBrightRamp();
}
