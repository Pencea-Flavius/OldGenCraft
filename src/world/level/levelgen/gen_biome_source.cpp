#include "world/level/levelgen/gen_biome_source.h"
#include "world/level/levelgen/gen_biome.h"

#include <stdlib.h>

namespace gen {

BiomeSource::BiomeSource(long long seed)
    : layer(0), zoomedLayer(0), cacheNext(0) {
    for (int i = 0; i < CACHE_N; i++) cacheValid[i] = false;
    Layer::arena = &arena;
    getDefaultLayers(seed, &layer, &zoomedLayer);
}

BiomeSource::~BiomeSource() {
    deleteLayers(layer, zoomedLayer);
    if (Layer::arena == &arena) Layer::arena = 0;
}

void BiomeSource::getRawBiomeBlock(int* out, int x, int z, int w, int h) {
    Layer::arena = &arena;
    const int* r = layer->getArea(x, z, w, h);
    for (int i = 0; i < w * h; i++) out[i] = r[i];
    arena.releaseAll();
}

void BiomeSource::getBiomeBlock(unsigned char* out, int x, int z, int w, int h) {
    Layer::arena = &arena;
    const int* r = zoomedLayer->getArea(x, z, w, h);
    for (int i = 0; i < w * h; i++) out[i] = (unsigned char)r[i];
    arena.releaseAll();
}

int BiomeSource::getBiome(int x, int z) {
    const int bx = x >> 4, bz = z >> 4;
    for (int i = 0; i < CACHE_N; i++)
        if (cacheValid[i] && cacheX[i] == bx && cacheZ[i] == bz) return cache[i][(x & 15) + (z & 15) * 16];
    const int i = cacheNext;
    cacheNext = (cacheNext + 1) % CACHE_N;
    getBiomeBlock(cache[i], bx << 4, bz << 4, 16, 16);
    cacheX[i] = bx; cacheZ[i] = bz; cacheValid[i] = true;
    return cache[i][(x & 15) + (z & 15) * 16];
}

static bool inList(int b, const int* allowed, int n) {
    for (int i = 0; i < n; i++) if (allowed[i] == b) return true;
    return false;
}

bool BiomeSource::containsOnly(int x, int z, int r, const int* allowed, int n) {
    int x0 = ((x - r) >> 2);
    int z0 = ((z - r) >> 2);
    int x1 = ((x + r) >> 2);
    int z1 = ((z + r) >> 2);
    int w = x1 - x0 + 1;
    int h = z1 - z0 + 1;
    Layer::arena = &arena;
    const int* biomes = layer->getArea(x0, z0, w, h);
    bool ok = true;
    for (int i = 0; i < w * h; i++)
        if (!inList(biomes[i], allowed, n)) { ok = false; break; }
    arena.releaseAll();
    return ok;
}

bool BiomeSource::findBiome(int x, int z, int r, const int* allowed, int n, Random* random, int* outX, int* outZ) {
    int x0 = ((x - r) >> 2);
    int z0 = ((z - r) >> 2);
    int x1 = ((x + r) >> 2);
    int z1 = ((z + r) >> 2);
    int w = x1 - x0 + 1;
    int h = z1 - z0 + 1;
    Layer::arena = &arena;
    const int* biomes = layer->getArea(x0, z0, w, h);
    bool res = false;
    int found = 0;
    for (int i = 0; i < w * h; i++) {
        int xx = (x0 + i % w) << 2;
        int zz = (z0 + i / w) << 2;
        if (inList(biomes[i], allowed, n)) {
            if (!res || random->nextInt(found + 1) == 0) {
                *outX = xx; *outZ = zz;
                res = true;
                found++;
            }
        }
    }
    arena.releaseAll();
    return res;
}

static bool isMatch(const int* indices, int n) {

    static const bool critical[BIOME_COUNT] = {
        true, true, true, false, true, true, true, false, false, false, false, false,
        false, false, true, false, false, false, false, false, false, true, false };
    float frac[BIOME_COUNT];
    for (int i = 0; i < BIOME_COUNT; i++) frac[i] = 0.0f;
    for (int i = 0; i < n; i++) frac[indices[i]] += 1.0f;
    for (int i = 0; i < BIOME_COUNT; i++) frac[i] /= (float)n;

    if (frac[0] > 0.15f) return false;

    frac[14] = (frac[15] > frac[14]) ? frac[15] : frac[14];
    frac[2]  = (frac[17] > frac[2])  ? frac[17] : frac[2];
    frac[4]  = (frac[18] > frac[4])  ? frac[18] : frac[4];
    frac[5]  = (frac[19] > frac[5])  ? frac[19] : frac[5];
    frac[21] = (frac[22] > frac[21]) ? frac[22] : frac[21];
    int typeCount = 0;
    for (int i = 0; i < BIOME_COUNT; i++) {
        if (i == 15 || i == 17 || i == 18 || i == 19 || i == 22) continue;
        if (frac[i] > 0.001f) typeCount++;
        else if (critical[i]) return false;
    }
    return typeCount >= 9;
}

static const int kFindWidth = (54 * 4) - 16;
static const int kFindOffset = -(kFindWidth / 2);

bool BiomeSource::isGoodSeed(long long seed) {
    int* indices = (int*)malloc(sizeof(int) * kFindWidth * kFindWidth);
    if (!indices) return true;
    BiomeSource src(seed);
    src.getRawBiomeBlock(indices, kFindOffset, kFindOffset, kFindWidth, kFindWidth);
    bool ok = isMatch(indices, kFindWidth * kFindWidth);
    free(indices);
    return ok;
}

long long BiomeSource::findSeed(Random& pick, void (*progress)(int), int* outTries) {
    int tries = 0;
    long long seed;
    do {
        seed = pick.nextLong();
        tries++;
        if (progress) progress(tries);
    } while (!isGoodSeed(seed));
    if (outTries) *outTries = tries;
    return seed;
}

}
