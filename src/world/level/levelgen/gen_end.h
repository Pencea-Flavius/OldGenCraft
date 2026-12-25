
#ifndef MCPSP_LEVELGEN_GEN_END_H
#define MCPSP_LEVELGEN_GEN_END_H

#include "world/level/levelgen/gen_noise.h"
#include "world/level/levelgen/gen_random.h"

namespace gen {

class EndLevelSource {
public:
    explicit EndLevelSource(long long seed);

    static const int GEN_DEPTH = 128;

    void getChunk(int cx, int cz, unsigned char* blocks);

    long long seed() const { return worldSeed; }

private:
    long long worldSeed;
    Random random;
    PerlinNoise lperlinNoise1, lperlinNoise2, perlinNoise1, scaleNoise, depthNoise;

    void prepareHeights(int xOffs, int zOffs, unsigned char* blocks);
    void getHeights(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize);
    void buildSurfaces(int xOffs, int zOffs, unsigned char* blocks);

    EndLevelSource(const EndLevelSource&);
    EndLevelSource& operator=(const EndLevelSource&);
};

}

#endif
