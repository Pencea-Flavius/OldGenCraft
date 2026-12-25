
#ifndef MCPSP_LEVELGEN_GEN_NOISE_H
#define MCPSP_LEVELGEN_GEN_NOISE_H

#include "world/level/levelgen/gen_random.h"

namespace gen {

class ImprovedNoise {
public:
    explicit ImprovedNoise(Random* random);
    float xo, yo, zo;
    float noise(float x, float y, float z) const;
    float getValue(float x, float y) const { return noise(x, y, 0); }
    float getValue(float x, float y, float z) const { return noise(x, y, z); }

    void add(float* buffer, float x, float y, float z, int xSize, int ySize, int zSize,
             float xs, float ys, float zs, float pow, const unsigned char* need = 0) const;
private:
    unsigned char p[512];
};

class PerlinNoise {
public:
    PerlinNoise(Random* random, int levels);
    ~PerlinNoise();
    float getValue(float x, float y) const;
    float getValue(float x, float y, float z) const;

    float* getRegion(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize,
                     float xScale, float yScale, float zScale, const unsigned char* need = 0) const;

    float* getRegion(float* buffer, int x, int z, int xSize, int zSize,
                     float xScale, float zScale, float pow) const;
private:
    ImprovedNoise** noiseLevels;
    int levels;
    PerlinNoise(const PerlinNoise&);
    PerlinNoise& operator=(const PerlinNoise&);
};

inline void selectorNeeds(const float* pnr, int n, unsigned char* needA, unsigned char* needB) {
    for (int i = 0; i < n; i++) {
        float v = (pnr[i] / 10 + 1) / 2;
        needA[i] = !(v > 1);
        needB[i] = !(v < 0);
    }
}

}

#endif
