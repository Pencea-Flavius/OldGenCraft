
#ifndef MCPSP_LEVELGEN_GEN_HELL_H
#define MCPSP_LEVELGEN_GEN_HELL_H

#include "world/level/levelgen/gen_noise.h"
#include "world/level/levelgen/gen_random.h"

namespace gen {

class HellLevelSource {
public:

    HellLevelSource(long long seed, int xzSizeChunks);

    static const int GEN_DEPTH = 128;

    void getChunk(int cx, int cz, unsigned char* blocks);

    long long seed() const { return worldSeed; }
    int xzSize() const { return xzSizeChunks; }

private:
    long long worldSeed;
    int xzSizeChunks;
    Random random;
    PerlinNoise lperlinNoise1, lperlinNoise2, perlinNoise1, perlinNoise2, perlinNoise3, scaleNoise, depthNoise;
    Random caveRandom;

    void prepareHeights(int xOffs, int zOffs, unsigned char* blocks);
    void getHeights(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize);
    void buildSurfaces(int xOffs, int zOffs, unsigned char* blocks);
    void applyCaves(int xOffs, int zOffs, unsigned char* blocks);
    void caveTunnel(int xOffs, int zOffs, unsigned char* blocks, float xCave, float yCave, float zCave,
                    float thickness, float yRot, float xRot, int step, int dist, float yScale);

    HellLevelSource(const HellLevelSource&);
    HellLevelSource& operator=(const HellLevelSource&);
};

}

#endif
