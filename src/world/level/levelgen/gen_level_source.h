
#ifndef MCPSP_LEVELGEN_GEN_LEVEL_SOURCE_H
#define MCPSP_LEVELGEN_GEN_LEVEL_SOURCE_H

#include "world/level/levelgen/gen_biome_source.h"
#include "world/level/levelgen/gen_noise.h"
#include "world/level/levelgen/gen_random.h"

namespace gen {

enum {
    T_AIR = 0, T_ROCK = 1, T_GRASS = 2, T_DIRT = 3, T_BEDROCK = 7, T_WATER = 8, T_CALM_WATER = 9,
    T_LAVA = 10, T_CALM_LAVA = 11, T_SAND = 12, T_GRAVEL = 13, T_SANDSTONE = 24, T_ICE = 79
};

float msin(float f);
float mcos(float f);

class LevelSource {
public:

    LevelSource(long long seed, int xzSizeChunks);

    static const int GEN_DEPTH = 128;
    static const int SEA_LEVEL = 63;

    void getChunk(int cx, int cz, unsigned char* blocks, unsigned char* biomes);

    long long seed() const { return worldSeed; }
    int xzSize() const { return xzSizeChunks; }
    BiomeSource& biomes() { return biomeSource; }

    Random& terrainRandom() { return random; }

private:
    long long worldSeed;
    int xzSizeChunks;
    BiomeSource biomeSource;
    Random random;
    PerlinNoise lperlinNoise1, lperlinNoise2, perlinNoise1, perlinNoise3, scaleNoise, depthNoise, forestNoise;
    float pows[25];
    Random caveRandom, canyonRandom;
    float canyonRs[1024];

    void prepareHeights(int cx, int cz, unsigned char* blocks);
    void getHeights(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize, const int* biomes);
    void buildSurfaces(int cx, int cz, unsigned char* blocks, const unsigned char* biomes);

    void applyCaves(int cx, int cz, unsigned char* blocks);
    void applyCanyons(int cx, int cz, unsigned char* blocks);
    void caveTunnel(long long seed, int xOffs, int zOffs, unsigned char* blocks, float xCave, float yCave, float zCave,
                    float thickness, float yRot, float xRot, int step, int dist, float yScale);
    void canyonTunnel(long long seed, int xOffs, int zOffs, unsigned char* blocks, float xCave, float yCave, float zCave,
                      float thickness, float yRot, float xRot, int step, int dist, float yScale);
    void carveAt(unsigned char* blocks, int p, int yy, bool& hasGrass, int wx, int wz);

    LevelSource(const LevelSource&);
    LevelSource& operator=(const LevelSource&);
};

}

#endif
