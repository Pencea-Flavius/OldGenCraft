#include "world/level/levelgen/gen_end.h"

#include <math.h>
#include <string.h>

namespace gen {

static inline long long mulw(long long a, long long b) {
    return (long long)((unsigned long long)a * (unsigned long long)b);
}

enum { E_AIR = 0, E_ROCK = 1, E_WHITESTONE = 121 };

static const int CHUNK_HEIGHT = 4, CHUNK_WIDTH = 8;

EndLevelSource::EndLevelSource(long long seed)
    : worldSeed(seed), random(seed),
      lperlinNoise1(&random, 16), lperlinNoise2(&random, 16), perlinNoise1(&random, 8),
      scaleNoise(&random, 10), depthNoise(&random, 16) {}

void EndLevelSource::getHeights(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize) {
    float s = 1 * 684.412f;
    const float hs = 1 * 684.412f;
    float pnr[3 * 33 * 3], ar[3 * 33 * 3], br[3 * 33 * 3], sr[3 * 3], dr[3 * 3];
    scaleNoise.getRegion(sr, x, z, xSize, zSize, 1.121f, 1.121f, 0.5f);
    depthNoise.getRegion(dr, x, z, xSize, zSize, 200.0f, 200.0f, 0.5f);
    s *= 2;
    perlinNoise1.getRegion(pnr, x, y, z, xSize, ySize, zSize, s / 80.0f, hs / 160.0f, s / 80.0f);
    unsigned char needA[3 * 33 * 3], needB[3 * 33 * 3];
    selectorNeeds(pnr, xSize * ySize * zSize, needA, needB);
    lperlinNoise1.getRegion(ar, x, y, z, xSize, ySize, zSize, s, hs, s, needA);
    lperlinNoise2.getRegion(br, x, y, z, xSize, ySize, zSize, s, hs, s, needB);

    int p = 0, pp = 0;
    for (int xx = 0; xx < xSize; xx++) {
        for (int zz = 0; zz < zSize; zz++) {
            float scale = ((sr[pp] + 256.0f) / 512);
            if (scale > 1) scale = 1;

            float depth = (dr[pp] / 8000.0f);
            if (depth < 0) depth = -depth * 0.3f;
            depth = depth * 3.0f - 2.0f;
            const float xd = ((xx + x) - 0) / 1.0f;
            const float zd = ((zz + z) - 0) / 1.0f;
            float doffs = 100 - sqrtf(xd * xd + zd * zd) * 8;
            if (doffs > 80) doffs = 80;
            if (doffs < -100) doffs = -100;
            if (depth > 1) depth = 1;
            depth = depth / 8;
            depth = 0;
            if (scale < 0) scale = 0;
            scale = (scale) + 0.5f;
            depth = depth * ySize / 16;
            (void)depth;
            pp++;

            const float yCenter = ySize / 2.0f;
            for (int yy = 0; yy < ySize; yy++) {
                float val = 0;
                float yOffs = (yy - (yCenter)) * 8 / scale;
                if (yOffs < 0) yOffs *= -1;
                (void)yOffs;
                const float bb = ar[p] / 512;
                const float cc = br[p] / 512;
                const float v = (pnr[p] / 10 + 1) / 2;
                if (v < 0) val = bb;
                else if (v > 1) val = cc;
                else val = bb + (cc - bb) * v;
                val -= 8;
                val += doffs;

                int r = 2;
                if (yy > ySize / 2 - r) {
                    float slide = (yy - (ySize / 2 - r)) / (64.0f);
                    if (slide < 0) slide = 0;
                    if (slide > 1) slide = 1;
                    val = val * (1 - slide) + -3000 * slide;
                }
                r = 8;
                if (yy < r) {
                    float slide = (r - yy) / (r - 1.0f);
                    val = val * (1 - slide) + -30 * slide;
                }
                buffer[p] = val;
                p++;
            }
        }
    }
}

void EndLevelSource::prepareHeights(int xOffs, int zOffs, unsigned char* blocks) {
    const int xChunks = 16 / CHUNK_WIDTH;
    const int xSize = xChunks + 1, ySize = GEN_DEPTH / CHUNK_HEIGHT + 1, zSize = xChunks + 1;
    float buffer[3 * 33 * 3];
    getHeights(buffer, xOffs * xChunks, 0, zOffs * xChunks, xSize, ySize, zSize);

    for (int xc = 0; xc < xChunks; xc++)
    for (int zc = 0; zc < xChunks; zc++)
    for (int yc = 0; yc < GEN_DEPTH / CHUNK_HEIGHT; yc++) {
        const float yStep = 1 / (float)CHUNK_HEIGHT;
        float s0 = buffer[((xc + 0) * zSize + (zc + 0)) * ySize + (yc + 0)];
        float s1 = buffer[((xc + 0) * zSize + (zc + 1)) * ySize + (yc + 0)];
        float s2 = buffer[((xc + 1) * zSize + (zc + 0)) * ySize + (yc + 0)];
        float s3 = buffer[((xc + 1) * zSize + (zc + 1)) * ySize + (yc + 0)];
        float s0a = (buffer[((xc + 0) * zSize + (zc + 0)) * ySize + (yc + 1)] - s0) * yStep;
        float s1a = (buffer[((xc + 0) * zSize + (zc + 1)) * ySize + (yc + 1)] - s1) * yStep;
        float s2a = (buffer[((xc + 1) * zSize + (zc + 0)) * ySize + (yc + 1)] - s2) * yStep;
        float s3a = (buffer[((xc + 1) * zSize + (zc + 1)) * ySize + (yc + 1)] - s3) * yStep;
        for (int y = 0; y < CHUNK_HEIGHT; y++) {
            const float xStep = 1 / (float)CHUNK_WIDTH;
            float _s0 = s0, _s1 = s1;
            const float _s0a = (s2 - s0) * xStep;
            const float _s1a = (s3 - s1) * xStep;
            for (int x = 0; x < CHUNK_WIDTH; x++) {
                int offs = (x + xc * CHUNK_WIDTH) << 11 | (0 + zc * CHUNK_WIDTH) << 7 | (yc * CHUNK_HEIGHT + y);
                const int step = 1 << 7;
                const float zStep = 1 / (float)CHUNK_WIDTH;
                float val = _s0;
                const float vala = (_s1 - _s0) * zStep;
                for (int z = 0; z < CHUNK_WIDTH; z++) {
                    int tileId = 0;
                    if (val > 0) tileId = E_WHITESTONE;
                    blocks[offs] = (unsigned char)tileId;
                    offs += step;
                    val += vala;
                }
                _s0 += _s0a;
                _s1 += _s1a;
            }
            s0 += s0a; s1 += s1a; s2 += s2a; s3 += s3a;
        }
    }
}

void EndLevelSource::buildSurfaces(int, int, unsigned char* blocks) {
    for (int x = 0; x < 16; x++) {
        for (int z = 0; z < 16; z++) {
            const int runDepth = 1;
            int run = -1;
            unsigned char top = E_WHITESTONE;
            const unsigned char material = E_WHITESTONE;
            for (int y = GEN_DEPTH - 1; y >= 0; y--) {
                const int offs = (z * 16 + x) * GEN_DEPTH + y;
                const int old = blocks[offs];
                if (old == E_AIR) {
                    run = -1;
                } else if (old == E_ROCK) {
                    if (run == -1) {
                        if (runDepth <= 0) top = 0;
                        run = runDepth;
                        blocks[offs] = top;
                    } else if (run > 0) {
                        run--;
                        blocks[offs] = material;
                    }
                }
            }
        }
    }
}

void EndLevelSource::getChunk(int cx, int cz, unsigned char* blocks) {
    random.setSeed(mulw(cx, 341873128712LL) + mulw(cz, 132897987541LL));
    memset(blocks, 0, 16 * 16 * GEN_DEPTH);
    prepareHeights(cx, cz, blocks);
    buildSurfaces(cx, cz, blocks);
}

}
