#include "world/level/levelgen/gen_hell.h"
#include "world/level/levelgen/gen_level_source.h"

#include <math.h>
#include <string.h>

namespace gen {

static const float PI = 3.1415926535897932384626f;

static inline long long mulw(long long a, long long b) {
    return (long long)((unsigned long long)a * (unsigned long long)b);
}
static inline int mfloor(float v) {
    int i = (int)v;
    return v < i ? i - 1 : i;
}

enum {
    H_AIR = 0, H_DIRT = 3, H_GRASS = 2, H_BEDROCK = 7, H_LAVA = 10, H_CALM_LAVA = 11, H_GRAVEL = 13,
    H_HELLROCK = 87, H_HELLSAND = 88, H_NETHERSTALK = 115
};

static const int CHUNK_WIDTH = 4, CHUNK_HEIGHT = 8;
static const int CARVE_RADIUS = 8;

HellLevelSource::HellLevelSource(long long seed, int xzSize)
    : worldSeed(seed), xzSizeChunks(xzSize), random(seed),
      lperlinNoise1(&random, 16), lperlinNoise2(&random, 16), perlinNoise1(&random, 8),
      perlinNoise2(&random, 4), perlinNoise3(&random, 4), scaleNoise(&random, 10),
      depthNoise(&random, 16) {}

void HellLevelSource::getHeights(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize) {
    const float s = 1 * 684.412f, hs = 1 * 684.412f * 3;
    float pnr[5 * 17 * 5], ar[5 * 17 * 5], br[5 * 17 * 5], sr[5 * 5], dr[5 * 5];
    scaleNoise.getRegion(sr, x, y, z, xSize, 1, zSize, 1.0f, 0, 1.0f);
    depthNoise.getRegion(dr, x, y, z, xSize, 1, zSize, 100.0f, 0, 100.0f);
    perlinNoise1.getRegion(pnr, x, y, z, xSize, ySize, zSize, s / 80.0f, hs / 60.0f, s / 80.0f);
    unsigned char needA[5 * 17 * 5], needB[5 * 17 * 5];
    selectorNeeds(pnr, xSize * ySize * zSize, needA, needB);
    lperlinNoise1.getRegion(ar, x, y, z, xSize, ySize, zSize, s, hs, s, needA);
    lperlinNoise2.getRegion(br, x, y, z, xSize, ySize, zSize, s, hs, s, needB);

    float yoffs[17];
    for (int yy = 0; yy < ySize; yy++) {
        yoffs[yy] = cosf(yy * PI * 6 / (float)ySize) * 2;
        float dd = yy;
        if (yy > ySize / 2) dd = (ySize - 1) - yy;
        if (dd < 4) {
            dd = 4 - dd;
            yoffs[yy] -= dd * dd * dd * 10;
        }
    }

    int p = 0, pp = 0;
    for (int xx = 0; xx < xSize; xx++) {
        for (int zz = 0; zz < zSize; zz++) {

            float scale = ((sr[pp] + 256.0f) / 512);
            if (scale > 1) scale = 1;
            const float floating = 0;
            float depth = (dr[pp] / 8000.0f);
            if (depth < 0) depth = -depth;
            depth = depth * 3.0f - 3.0f;
            if (depth < 0) {
                depth = depth / 2;
                if (depth < -1) depth = -1;
                depth = depth / 1.4f;
                depth /= 2;
                scale = 0;
            } else {
                if (depth > 1) depth = 1;
                depth = depth / 6;
            }
            (void)scale; (void)depth;
            pp++;

            for (int yy = 0; yy < ySize; yy++) {
                float val = 0;
                const float yOffs = yoffs[yy];
                const float bb = ar[p] / 512;
                const float cc = br[p] / 512;
                const float v = (pnr[p] / 10 + 1) / 2;
                if (v < 0) val = bb;
                else if (v > 1) val = cc;
                else val = bb + (cc - bb) * v;
                val -= yOffs;
                if (yy > ySize - 4) {
                    float slide = (yy - (ySize - 4)) / (4 - 1.0f);
                    val = val * (1 - slide) + -10 * slide;
                }
                if (yy < floating) {
                    float slide = (floating - yy) / (4);
                    if (slide < 0) slide = 0;
                    if (slide > 1) slide = 1;
                    val = val * (1 - slide) + -10 * slide;
                }
                buffer[p] = val;
                p++;
            }
        }
    }
}

void HellLevelSource::prepareHeights(int xOffs, int zOffs, unsigned char* blocks) {
    const int xChunks = 16 / CHUNK_WIDTH;
    const int waterHeight = 32;
    const int xSize = xChunks + 1, ySize = GEN_DEPTH / CHUNK_HEIGHT + 1, zSize = xChunks + 1;
    float buffer[5 * 17 * 5];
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
            float _s0a = (s2 - s0) * xStep;
            float _s1a = (s3 - s1) * xStep;
            for (int x = 0; x < CHUNK_WIDTH; x++) {
                int offs = (x + xc * CHUNK_WIDTH) << 11 | (0 + zc * CHUNK_WIDTH) << 7 | (yc * CHUNK_HEIGHT + y);
                const int step = 1 << 7;
                const float zStep = 1 / (float)CHUNK_WIDTH;
                float val = _s0;
                float vala = (_s1 - _s0) * zStep;
                for (int z = 0; z < CHUNK_WIDTH; z++) {
                    int tileId = 0;
                    if (yc * CHUNK_HEIGHT + y < waterHeight) tileId = H_CALM_LAVA;
                    if (val > 0) tileId = H_HELLROCK;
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

void HellLevelSource::buildSurfaces(int xOffs, int zOffs, unsigned char* blocks) {
    const int waterHeight = GEN_DEPTH - 64;
    const float s = 1 / 32.0f;
    float sandBuffer[16 * 16], gravelBuffer[16 * 16], depthBuffer[16 * 16];
    perlinNoise2.getRegion(sandBuffer, xOffs * 16, zOffs * 16, 0, 16, 16, 1, s, s, 1);
    perlinNoise2.getRegion(gravelBuffer, xOffs * 16, 109, zOffs * 16, 16, 1, 16, s, 1, s);
    perlinNoise3.getRegion(depthBuffer, xOffs * 16, zOffs * 16, 0, 16, 16, 1, s * 2, s * 2, s * 2);
    const int half = xzSizeChunks / 2;

    for (int x = 0; x < 16; x++) {
        for (int z = 0; z < 16; z++) {
            const bool sand = (sandBuffer[x + z * 16] + random.nextDouble() * 0.2f) > 0;
            const bool gravel = (gravelBuffer[x + z * 16] + random.nextDouble() * 0.2f) > 0;
            int runDepth = (int)(depthBuffer[x + z * 16] / 3 + 3 + random.nextDouble() * 0.25f);
            int run = -1;
            unsigned char top = H_HELLROCK;
            unsigned char material = H_HELLROCK;

            for (int y = GEN_DEPTH - 1; y >= 0; y--) {
                int offs = (z * 16 + x) * GEN_DEPTH + y;

                bool blockSet = false;
                if (xOffs <= -half) {
                    if (z - random.nextInt(4) <= 0 || xOffs < -half) { blocks[offs] = H_BEDROCK; blockSet = true; }
                }
                if (zOffs <= -half) {
                    if (x - random.nextInt(4) <= 0 || zOffs < -half) { blocks[offs] = H_BEDROCK; blockSet = true; }
                }
                if (xOffs >= half - 1) {
                    if (z + random.nextInt(4) >= 15 || xOffs > half) { blocks[offs] = H_BEDROCK; blockSet = true; }
                }
                if (zOffs >= half - 1) {
                    if (x + random.nextInt(4) >= 15 || zOffs > half) { blocks[offs] = H_BEDROCK; blockSet = true; }
                }
                if (blockSet) continue;

                if (y >= GEN_DEPTH - 1 - random.nextInt(5) || y <= 0 + random.nextInt(5)) {
                    blocks[offs] = H_BEDROCK;
                } else {
                    const int old = blocks[offs];
                    if (old == 0) {
                        run = -1;
                    } else if (old == H_HELLROCK) {
                        if (run == -1) {
                            if (runDepth <= 0) {
                                top = 0;
                                material = H_HELLROCK;
                            } else if (y >= waterHeight - 4 && y <= waterHeight + 1) {
                                top = H_HELLROCK;
                                material = H_HELLROCK;
                                if (gravel) top = H_GRAVEL;
                                if (gravel) material = H_HELLROCK;
                                if (sand) {

                                    if (random.nextInt(16) == 0) {
                                        top = H_NETHERSTALK;
                                        y += 1;
                                        if (y > GEN_DEPTH - 1) y = GEN_DEPTH - 1;
                                        runDepth += 1;
                                        offs = (z * 16 + x) * GEN_DEPTH + y;
                                    } else {
                                        top = H_HELLSAND;
                                    }
                                }
                                if (sand) material = H_HELLSAND;
                            }
                            if (y < waterHeight && top == 0) top = H_CALM_LAVA;
                            run = runDepth;

                            if (y >= waterHeight - 1 || sand) blocks[offs] = top;
                            else blocks[offs] = material;
                        } else if (run > 0) {
                            run--;
                            blocks[offs] = material;
                        }
                    }
                }
            }
        }
    }
}

void HellLevelSource::getChunk(int cx, int cz, unsigned char* blocks) {
    random.setSeed(mulw(cx, 341873128712LL) + mulw(cz, 132897987541LL));
    memset(blocks, 0, 16 * 16 * GEN_DEPTH);
    prepareHeights(cx, cz, blocks);
    buildSurfaces(cx, cz, blocks);
    applyCaves(cx, cz, blocks);
}

void HellLevelSource::caveTunnel(int xOffs, int zOffs, unsigned char* blocks, float xCave, float yCave, float zCave,
                                 float thickness, float yRot, float xRot, int step, int dist, float yScale) {
    const float xMid = xOffs * 16 + 8, zMid = zOffs * 16 + 8;
    float yRota = 0, xRota = 0;
    Random random(caveRandom.nextLong());
    if (dist <= 0) {
        int max = CARVE_RADIUS * 16 - 16;
        dist = max - random.nextInt(max / 4);
    }
    bool singleStep = false;
    if (step == -1) {
        step = dist / 2;
        singleStep = true;
    }
    const int splitPoint = random.nextInt(dist / 2) + dist / 4;
    const bool steep = random.nextInt(6) == 0;
    for (; step < dist; step++) {
        float rad = 1.5f + (msin(step * PI / dist) * thickness) * 1;
        float yRad = rad * yScale;
        float xc = mcos(xRot), xs = msin(xRot);
        xCave += mcos(yRot) * xc;
        yCave += xs;
        zCave += msin(yRot) * xc;
        if (steep) xRot *= 0.92f;
        else xRot *= 0.7f;
        xRot += xRota * 0.1f;
        yRot += yRota * 0.1f;
        xRota *= 0.90f;
        yRota *= 0.75f;
        xRota += (random.nextFloat() - random.nextFloat()) * random.nextFloat() * 2;
        yRota += (random.nextFloat() - random.nextFloat()) * random.nextFloat() * 4;
        if (!singleStep && step == splitPoint && thickness > 1) {
            caveTunnel(xOffs, zOffs, blocks, xCave, yCave, zCave, random.nextFloat() * 0.5f + 0.5f, yRot - PI / 2, xRot / 3, step, dist, 1.0f);
            caveTunnel(xOffs, zOffs, blocks, xCave, yCave, zCave, random.nextFloat() * 0.5f + 0.5f, yRot + PI / 2, xRot / 3, step, dist, 1.0f);
            return;
        }
        if (!singleStep && random.nextInt(4) == 0) continue;
        {
            float xd = xCave - xMid, zd = zCave - zMid;
            float remaining = dist - step;
            float rr = (thickness + 2) + 16;
            if (xd * xd + zd * zd - (remaining * remaining) > rr * rr) return;
        }
        if (xCave < xMid - 16 - rad * 2 || zCave < zMid - 16 - rad * 2 ||
            xCave > xMid + 16 + rad * 2 || zCave > zMid + 16 + rad * 2) continue;

        int x0 = mfloor(xCave - rad) - xOffs * 16 - 1;
        int x1 = mfloor(xCave + rad) - xOffs * 16 + 1;
        int y0 = mfloor(yCave - yRad) - 1;
        int y1 = mfloor(yCave + yRad) + 1;
        int z0 = mfloor(zCave - rad) - zOffs * 16 - 1;
        int z1 = mfloor(zCave + rad) - zOffs * 16 + 1;
        if (x0 < 0) x0 = 0;
        if (x1 > 16) x1 = 16;
        if (y0 < 1) y0 = 1;
        if (y1 > GEN_DEPTH - 8) y1 = GEN_DEPTH - 8;
        if (z0 < 0) z0 = 0;
        if (z1 > 16) z1 = 16;

        bool detectedWater = false;
        for (int xx = x0; !detectedWater && xx < x1; xx++)
            for (int zz = z0; !detectedWater && zz < z1; zz++)
                for (int yy = y1 + 1; !detectedWater && yy >= y0 - 1; yy--) {
                    const int p = (xx * 16 + zz) * GEN_DEPTH + yy;
                    if (yy < 0 || yy >= GEN_DEPTH) continue;
                    if (blocks[p] == H_LAVA || blocks[p] == H_CALM_LAVA) detectedWater = true;
                    if (yy != y0 - 1 && xx != x0 && xx != x1 - 1 && zz != z0 && zz != z1 - 1) yy = y0;
                }
        if (detectedWater) continue;

        for (int xx = x0; xx < x1; xx++) {
            float xd = ((xx + xOffs * 16 + 0.5f) - xCave) / rad;
            for (int zz = z0; zz < z1; zz++) {
                float zd = ((zz + zOffs * 16 + 0.5f) - zCave) / rad;
                int p = (xx * 16 + zz) * GEN_DEPTH + y1;
                for (int yy = y1 - 1; yy >= y0; yy--) {
                    float yd = (yy + 0.5f - yCave) / yRad;
                    if (yd > -0.7f && xd * xd + yd * yd + zd * zd < 1) {
                        const int block = blocks[p];
                        if (block == H_HELLROCK || block == H_DIRT || block == H_GRASS) blocks[p] = 0;
                    }
                    p--;
                }
            }
        }
        if (singleStep) break;
    }
}

void HellLevelSource::applyCaves(int xOffs, int zOffs, unsigned char* blocks) {
    Random& r = caveRandom;
    r.setSeed(worldSeed);
    const long long xScale = r.nextLong(), zScale = r.nextLong();
    for (int x = xOffs - CARVE_RADIUS; x <= xOffs + CARVE_RADIUS; x++)
        for (int z = zOffs - CARVE_RADIUS; z <= zOffs + CARVE_RADIUS; z++) {
            r.setSeed(mulw(x, xScale) ^ mulw(z, zScale) ^ worldSeed);
            int caves = r.nextInt(r.nextInt(r.nextInt(10) + 1) + 1);
            if (r.nextInt(5) != 0) caves = 0;
            for (int cave = 0; cave < caves; cave++) {
                float xCave = x * 16 + r.nextInt(16);
                float yCave = r.nextInt(GEN_DEPTH);
                float zCave = z * 16 + r.nextInt(16);
                int tunnels = 1;
                if (r.nextInt(4) == 0) {

                    caveTunnel(xOffs, zOffs, blocks, xCave, yCave, zCave, 1 + r.nextFloat() * 6, 0, 0, -1, -1, 0.5f);
                    tunnels += r.nextInt(4);
                }
                for (int i = 0; i < tunnels; i++) {
                    float yRot = r.nextFloat() * PI * 2;
                    float xRot = ((r.nextFloat() - 0.5f) * 2) / 8;
                    float thickness = r.nextFloat() * 2 + r.nextFloat();
                    caveTunnel(xOffs, zOffs, blocks, xCave, yCave, zCave, thickness * 2, yRot, xRot, 0, 0, 0.5f);
                }
            }
        }
}

}
