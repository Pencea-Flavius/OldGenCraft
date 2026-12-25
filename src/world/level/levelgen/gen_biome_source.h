
#ifndef MCPSP_LEVELGEN_GEN_BIOME_SOURCE_H
#define MCPSP_LEVELGEN_GEN_BIOME_SOURCE_H

#include "world/level/levelgen/gen_layer.h"
#include "world/level/levelgen/gen_random.h"

namespace gen {

class BiomeSource {
public:
    explicit BiomeSource(long long seed);
    ~BiomeSource();

    void getRawBiomeBlock(int* out, int x, int z, int w, int h);

    void getBiomeBlock(unsigned char* out, int x, int z, int w, int h);

    int getBiome(int x, int z);
    int arenaPeakInts() const { return arena.peakInts(); }

    bool containsOnly(int x, int z, int r, const int* allowed, int n);

    bool findBiome(int x, int z, int r, const int* allowed, int n, Random* random, int* outX, int* outZ);

    static long long findSeed(Random& pick, void (*progress)(int tries), int* outTries = 0);
    static bool isGoodSeed(long long seed);
private:
    IntArena arena;
    Layer* layer;
    Layer* zoomedLayer;

    enum { CACHE_N = 4 };
    int cacheX[CACHE_N], cacheZ[CACHE_N];
    bool cacheValid[CACHE_N];
    int cacheNext;
    unsigned char cache[CACHE_N][256];
    BiomeSource(const BiomeSource&);
    BiomeSource& operator=(const BiomeSource&);
};

}

#endif
