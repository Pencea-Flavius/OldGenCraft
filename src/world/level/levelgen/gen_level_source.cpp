#include "world/level/levelgen/gen_level_source.h"
#include "world/level/levelgen/gen_biome.h"

#include <math.h>
#include <string.h>

namespace gen {

static const float PI = 3.1415926535897932384626f;

static float s_sinTable[4096];
static struct SinTableInit {
    SinTableInit() { for (int i = 0; i < 4096; i++) s_sinTable[i] = sinf(i * (PI * 2 / 4096.0f)); }
} s_sinTableInit;

float msin(float f) {
    const float sinScale = 65536.0f / (PI * 2);
    return s_sinTable[(((int)(f * sinScale)) & 65535) >> 4];
}
float mcos(float f) {
    const float sinScale = 65536.0f / (PI * 2);
    return s_sinTable[(((int)(f * sinScale + 65536 / 4)) & 65535) >> 4];
}

static inline long long mulw(long long a, long long b) {
    return (long long)((unsigned long long)a * (unsigned long long)b);
}

static inline int mfloor(float v) {
    int i = (int)v;
    return v < i ? i - 1 : i;
}

static const int CHUNK_WIDTH = 4, CHUNK_HEIGHT = 8;
static const int CARVE_RADIUS = 8;

LevelSource::LevelSource(long long seed, int xzSize)
    : worldSeed(seed), xzSizeChunks(xzSize), biomeSource(seed), random(seed),
      lperlinNoise1(&random, 16), lperlinNoise2(&random, 16), perlinNoise1(&random, 8),
      perlinNoise3(&random, 4), scaleNoise(&random, 10), depthNoise(&random, 16),
      forestNoise(&random, 8) {
    for (int xb = -2; xb <= 2; xb++)
        for (int zb = -2; zb <= 2; zb++)
            pows[xb + 2 + (zb + 2) * 5] = 10.0f / sqrtf(xb * xb + zb * zb + 0.2f);
}

void LevelSource::getHeights(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize,
                             const int* biomes) {
    const float s = 1 * 684.412f, hs = 1 * 684.412f;
    float pnr[5 * 17 * 5], ar[5 * 17 * 5], br[5 * 17 * 5], dr[5 * 5];

    depthNoise.getRegion(dr, x, z, xSize, zSize, 200.0f, 200.0f, 0.5f);
    perlinNoise1.getRegion(pnr, x, y, z, xSize, ySize, zSize, s / 80.0f, hs / 160.0f, s / 80.0f);

    unsigned char needA[5 * 17 * 5], needB[5 * 17 * 5];
    selectorNeeds(pnr, xSize * ySize * zSize, needA, needB);
    lperlinNoise1.getRegion(ar, x, y, z, xSize, ySize, zSize, s, hs, s, needA);
    lperlinNoise2.getRegion(br, x, y, z, xSize, ySize, zSize, s, hs, s, needB);

    int p = 0, pp = 0;
    for (int xx = 0; xx < xSize; xx++) {
        for (int zz = 0; zz < zSize; zz++) {
            float sss = 0, ddd = 0, pow = 0;
            const int rr = 2;
            const Biome& mb = biome(biomes[(xx + 2) + (zz + 2) * (xSize + 5)]);
            for (int xb = -rr; xb <= rr; xb++)
                for (int zb = -rr; zb <= rr; zb++) {
                    const Biome& b = biome(biomes[(xx + xb + 2) + (zz + zb + 2) * (xSize + 5)]);
                    float ppp = pows[xb + 2 + (zb + 2) * 5] / (b.depth + 2);
                    if (b.depth > mb.depth) ppp /= 2;
                    sss += b.scale * ppp;
                    ddd += b.depth * ppp;
                    pow += ppp;
                }
            sss /= pow;
            ddd /= pow;
            sss = sss * 0.9f + 0.1f;
            ddd = (ddd * 4 - 1) / 8.0f;

            float rdepth = (dr[pp] / 8000.0f);
            if (rdepth < 0) rdepth = -rdepth * 0.3f;
            rdepth = rdepth * 3.0f - 2.0f;
            if (rdepth < 0) {
                rdepth = rdepth / 2;
                if (rdepth < -1) rdepth = -1;
                rdepth = rdepth / 1.4f;
                rdepth /= 2;
            } else {
                if (rdepth > 1) rdepth = 1;
                rdepth = rdepth / 8;
            }
            pp++;

            for (int yy = 0; yy < ySize; yy++) {
                float depth = ddd;
                float scale = sss;
                depth += rdepth * 0.2f;
                depth = depth * ySize / 16.0f;
                float yCenter = ySize / 2.0f + depth * 4;
                float val = 0;
                float yOffs = (yy - (yCenter)) * 12 * 128 / GEN_DEPTH / scale;
                if (yOffs < 0) yOffs *= 4;
                float bb = ar[p] / 512;
                float cc = br[p] / 512;
                float v = (pnr[p] / 10 + 1) / 2;
                if (v < 0) val = bb;
                else if (v > 1) val = cc;
                else val = bb + (cc - bb) * v;
                val -= yOffs;
                if (yy > ySize - 4) {
                    float slide = (yy - (ySize - 4)) / (4 - 1.0f);
                    val = val * (1 - slide) + -10 * slide;
                }
                buffer[p] = val;
                p++;
            }
        }
    }
}

void LevelSource::prepareHeights(int xOffs, int zOffs, unsigned char* blocks) {
    const int xChunks = 16 / CHUNK_WIDTH;
    const int yChunks = GEN_DEPTH / CHUNK_HEIGHT;
    const int waterHeight = SEA_LEVEL;
    const int xSize = xChunks + 1, ySize = GEN_DEPTH / CHUNK_HEIGHT + 1, zSize = xChunks + 1;

    int biomes[10 * 10];
    biomeSource.getRawBiomeBlock(biomes, xOffs * CHUNK_WIDTH - 2, zOffs * CHUNK_WIDTH - 2, xSize + 5, zSize + 5);
    float buffer[5 * 17 * 5];
    getHeights(buffer, xOffs * xChunks, 0, zOffs * xChunks, xSize, ySize, zSize, biomes);

    const int worldSize = xzSizeChunks * 16;
    const int falloffStart = 32;
    const float falloffMax = 128.0f;

    float comps[16 * 16];
    bool edges[16 * 16];
    for (int x = 0; x < 16; x++)
        for (int z = 0; z < 16; z++) {
            const int xxx = xOffs * 16 + x, zzz = zOffs * 16 + z;
            int xxx0 = xxx + (worldSize / 2); if (xxx0 < 0) xxx0 = 0;
            int xxx1 = ((worldSize / 2) - 1) - xxx; if (xxx1 < 0) xxx1 = 0;
            int zzz0 = zzz + (worldSize / 2); if (zzz0 < 0) zzz0 = 0;
            int zzz1 = ((worldSize / 2) - 1) - zzz; if (zzz1 < 0) zzz1 = 0;
            int emin = xxx0;
            if (xxx1 < emin) emin = xxx1;
            if (zzz0 < emin) emin = zzz0;
            if (zzz1 < emin) emin = zzz1;
            comps[x * 16 + z] = emin < falloffStart ? ((float)(falloffStart - emin) / (float)falloffStart) * falloffMax : 0.0f;
            edges[x * 16 + z] = emin == 0;
        }

    for (int xc = 0; xc < xChunks; xc++)
    for (int zc = 0; zc < xChunks; zc++)
    for (int yc = 0; yc < yChunks; yc++) {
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
                offs -= step;
                const float zStep = 1 / (float)CHUNK_WIDTH;
                float val = _s0;
                float vala = (_s1 - _s0) * zStep;
                val -= vala;
                for (int z = 0; z < CHUNK_WIDTH; z++) {
                    const int col = (x + xc * CHUNK_WIDTH) * 16 + z + zc * CHUNK_WIDTH;
                    const float comp = comps[col];
                    const bool edge = edges[col];
                    int tileId = 0;
                    const int yy = yc * CHUNK_HEIGHT + y;
                    if ((val += vala) > comp) tileId = T_ROCK;
                    else if (yy < waterHeight) tileId = T_CALM_WATER;
                    if (edge) {
                        if (yy <= (SEA_LEVEL - 10)) tileId = T_ROCK;
                        else if (yy < SEA_LEVEL) tileId = T_CALM_WATER;
                    }
                    blocks[offs += step] = (unsigned char)tileId;
                }
                _s0 += _s0a;
                _s1 += _s1a;
            }
            s0 += s0a; s1 += s1a; s2 += s2a; s3 += s3a;
        }
    }
}

void LevelSource::buildSurfaces(int xOffs, int zOffs, unsigned char* blocks, const unsigned char* biomes) {
    const int waterHeight = SEA_LEVEL;
    const float s = 1 / 32.0f;
    float depthBuffer[16 * 16];
    perlinNoise3.getRegion(depthBuffer, xOffs * 16, zOffs * 16, 0, 16, 16, 1, s * 2, s * 2, s * 2);

    for (int x = 0; x < 16; x++) {
        for (int z = 0; z < 16; z++) {
            const Biome& b = biome(biomes[z + x * 16]);
            const float temp = b.temperature;
            const int runDepth = (int)(depthBuffer[x + z * 16] / 3 + 3 + random.nextDouble() * 0.25);
            int run = -1;
            unsigned char top = b.topMaterial;
            unsigned char material = b.material;

            int unread = 0;
            for (int y = GEN_DEPTH - 1; y >= 0; y--) {
                const int offs = (z * 16 + x) * GEN_DEPTH + y;

                if (y >= 3) {
                    unread++;
                } else {
                    random.skip(unread);
                    unread = 0;
                    if (y <= 1 + random.nextInt(2)) {
                        blocks[offs] = T_BEDROCK;
                        continue;
                    }
                }
                const int old = blocks[offs];
                if (old == 0) {
                    run = -1;
                } else if (old == T_ROCK) {
                    if (run == -1) {
                        if (runDepth <= 0) {
                            top = 0;
                            material = T_ROCK;
                        } else if (y >= waterHeight - 4 && y <= waterHeight + 1) {
                            top = b.topMaterial;
                            material = b.material;
                        }
                        if (y < waterHeight && top == 0) top = (temp < 0.15f) ? T_ICE : T_CALM_WATER;
                        run = runDepth;
                        blocks[offs] = (y >= waterHeight - 1) ? top : material;
                    } else if (run > 0) {
                        run--;
                        blocks[offs] = material;

                        if (run == 0 && material == T_SAND) {
                            random.skip(unread);
                            unread = 0;
                            run = random.nextInt(4);
                            material = T_SANDSTONE;
                        }
                    }
                }
            }
        }
    }
}

void LevelSource::getChunk(int cx, int cz, unsigned char* blocks, unsigned char* biomes) {
    random.setSeed(mulw(cx, 341873128712LL) + mulw(cz, 132897987541LL));
    memset(blocks, 0, 16 * 16 * GEN_DEPTH);
    prepareHeights(cx, cz, blocks);
    biomeSource.getBiomeBlock(biomes, cx * 16, cz * 16, 16, 16);
    buildSurfaces(cx, cz, blocks, biomes);
    applyCaves(cx, cz, blocks);
    applyCanyons(cx, cz, blocks);
}

void LevelSource::carveAt(unsigned char* blocks, int p, int yy, bool& hasGrass, int wx, int wz) {
    const int block = blocks[p];
    if (block == T_GRASS) hasGrass = true;
    if (block == T_ROCK || block == T_DIRT || block == T_GRASS) {
        if (yy < 10) {
            blocks[p] = T_LAVA;
        } else {
            blocks[p] = 0;
            if (hasGrass && blocks[p - 1] == T_DIRT)
                blocks[p - 1] = biome(biomeSource.getBiome(wx, wz)).topMaterial;
        }
    }
}

static bool tunnelBox(const unsigned char* blocks, int xOffs, int zOffs, float xCave, float yCave, float zCave,
                      float rad, float yRad, int* x0, int* x1, int* y0, int* y1, int* z0, int* z1) {
    *x0 = mfloor(xCave - rad) - xOffs * 16 - 1;
    *x1 = mfloor(xCave + rad) - xOffs * 16 + 1;
    *y0 = mfloor(yCave - yRad) - 1;
    *y1 = mfloor(yCave + yRad) + 1;
    *z0 = mfloor(zCave - rad) - zOffs * 16 - 1;
    *z1 = mfloor(zCave + rad) - zOffs * 16 + 1;
    if (*x0 < 0) *x0 = 0;
    if (*x1 > 16) *x1 = 16;
    if (*y0 < 1) *y0 = 1;
    if (*y1 > LevelSource::GEN_DEPTH - 8) *y1 = LevelSource::GEN_DEPTH - 8;
    if (*z0 < 0) *z0 = 0;
    if (*z1 > 16) *z1 = 16;
    for (int xx = *x0; xx < *x1; xx++)
        for (int zz = *z0; zz < *z1; zz++)
            for (int yy = *y1 + 1; yy >= *y0 - 1; yy--) {
                const int p = (xx * 16 + zz) * LevelSource::GEN_DEPTH + yy;
                if (yy < 0 || yy >= LevelSource::GEN_DEPTH) continue;
                if (blocks[p] == T_WATER || blocks[p] == T_CALM_WATER) return false;

                if (yy != *y0 - 1 && xx != *x0 && xx != *x1 - 1 && zz != *z0 && zz != *z1 - 1) yy = *y0;
            }
    return true;
}

void LevelSource::caveTunnel(long long seed, int xOffs, int zOffs, unsigned char* blocks, float xCave, float yCave,
                             float zCave, float thickness, float yRot, float xRot, int step, int dist, float yScale) {
    const float xMid = xOffs * 16 + 8, zMid = zOffs * 16 + 8;
    float yRota = 0, xRota = 0;
    Random random(seed);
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
        if (!singleStep && step == splitPoint && thickness > 1 && dist > 0) {
            caveTunnel(random.nextLong(), xOffs, zOffs, blocks, xCave, yCave, zCave, random.nextFloat() * 0.5f + 0.5f, yRot - PI / 2, xRot / 3, step, dist, 1.0f);
            caveTunnel(random.nextLong(), xOffs, zOffs, blocks, xCave, yCave, zCave, random.nextFloat() * 0.5f + 0.5f, yRot + PI / 2, xRot / 3, step, dist, 1.0f);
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
        int x0, x1, y0, y1, z0, z1;
        if (!tunnelBox(blocks, xOffs, zOffs, xCave, yCave, zCave, rad, yRad, &x0, &x1, &y0, &y1, &z0, &z1)) continue;
        for (int xx = x0; xx < x1; xx++) {
            float xd = ((xx + xOffs * 16 + 0.5f) - xCave) / rad;
            for (int zz = z0; zz < z1; zz++) {
                float zd = ((zz + zOffs * 16 + 0.5f) - zCave) / rad;
                int p = (xx * 16 + zz) * GEN_DEPTH + y1;
                bool hasGrass = false;
                if (xd * xd + zd * zd < 1) {
                    for (int yy = y1 - 1; yy >= y0; yy--) {
                        float yd = (yy + 0.5f - yCave) / yRad;
                        if (yd > -0.7f && xd * xd + yd * yd + zd * zd < 1)
                            carveAt(blocks, p, yy, hasGrass, xx + xOffs * 16, zz + zOffs * 16);
                        p--;
                    }
                }
            }
        }
        if (singleStep) break;
    }
}

void LevelSource::applyCaves(int xOffs, int zOffs, unsigned char* blocks) {
    Random& r = caveRandom;
    r.setSeed(worldSeed);
    const long long xScale = r.nextLong(), zScale = r.nextLong();
    for (int x = xOffs - CARVE_RADIUS; x <= xOffs + CARVE_RADIUS; x++)
        for (int z = zOffs - CARVE_RADIUS; z <= zOffs + CARVE_RADIUS; z++) {
            r.setSeed(mulw(x, xScale) ^ mulw(z, zScale) ^ worldSeed);

            int caves = r.nextInt(r.nextInt(r.nextInt(40) + 1) + 1);
            if (r.nextInt(15) != 0) caves = 0;
            for (int cave = 0; cave < caves; cave++) {
                float xCave = x * 16 + r.nextInt(16);
                float yCave = r.nextInt(r.nextInt(GEN_DEPTH - 8) + 8);
                float zCave = z * 16 + r.nextInt(16);
                int tunnels = 1;
                if (r.nextInt(4) == 0) {

                    long long s = r.nextLong();
                    caveTunnel(s, xOffs, zOffs, blocks, xCave, yCave, zCave, 1 + r.nextFloat() * 6, 0, 0, -1, -1, 0.5f);
                    tunnels += r.nextInt(4);
                }
                for (int i = 0; i < tunnels; i++) {
                    float yRot = r.nextFloat() * PI * 2;
                    float xRot = ((r.nextFloat() - 0.5f) * 2) / 8;
                    float thickness = r.nextFloat() * 2 + r.nextFloat();
                    if (r.nextInt(10) == 0) thickness *= r.nextFloat() * r.nextFloat() * 3 + 1;
                    caveTunnel(r.nextLong(), xOffs, zOffs, blocks, xCave, yCave, zCave, thickness, yRot, xRot, 0, 0, 1.0f);
                }
            }
        }
}

void LevelSource::canyonTunnel(long long seed, int xOffs, int zOffs, unsigned char* blocks, float xCave, float yCave,
                               float zCave, float thickness, float yRot, float xRot, int step, int dist, float yScale) {
    Random random(seed);
    const float xMid = xOffs * 16 + 8, zMid = zOffs * 16 + 8;
    float yRota = 0, xRota = 0;
    if (dist <= 0) {
        int max = CARVE_RADIUS * 16 - 16;
        dist = max - random.nextInt(max / 4);
    }
    bool singleStep = false;
    if (step == -1) {
        step = dist / 2;
        singleStep = true;
    }
    float f = 1;
    for (int i = 0; i < GEN_DEPTH; i++) {
        if (i == 0 || random.nextInt(3) == 0) f = 1 + (random.nextFloat() * random.nextFloat()) * 1.0f;
        canyonRs[i] = f * f;
    }
    for (; step < dist; step++) {
        float rad = 1.5f + (msin(step * PI / dist) * thickness) * 1;
        float yRad = rad * yScale;
        rad *= (random.nextFloat() * 0.25f + 0.75f);
        yRad *= (random.nextFloat() * 0.25f + 0.75f);
        float xc = mcos(xRot), xs = msin(xRot);
        xCave += mcos(yRot) * xc;
        yCave += xs;
        zCave += msin(yRot) * xc;
        xRot *= 0.7f;
        xRot += xRota * 0.05f;
        yRot += yRota * 0.05f;
        xRota *= 0.80f;
        yRota *= 0.50f;
        xRota += (random.nextFloat() - random.nextFloat()) * random.nextFloat() * 2;
        yRota += (random.nextFloat() - random.nextFloat()) * random.nextFloat() * 4;
        if (!singleStep && random.nextInt(4) == 0) continue;
        {
            float xd = xCave - xMid, zd = zCave - zMid;
            float remaining = dist - step;
            float rr = (thickness + 2) + 16;
            if (xd * xd + zd * zd - (remaining * remaining) > rr * rr) return;
        }
        if (xCave < xMid - 16 - rad * 2 || zCave < zMid - 16 - rad * 2 ||
            xCave > xMid + 16 + rad * 2 || zCave > zMid + 16 + rad * 2) continue;
        int x0, x1, y0, y1, z0, z1;
        if (!tunnelBox(blocks, xOffs, zOffs, xCave, yCave, zCave, rad, yRad, &x0, &x1, &y0, &y1, &z0, &z1)) continue;
        for (int xx = x0; xx < x1; xx++) {
            float xd = ((xx + xOffs * 16 + 0.5f) - xCave) / rad;
            for (int zz = z0; zz < z1; zz++) {
                float zd = ((zz + zOffs * 16 + 0.5f) - zCave) / rad;
                int p = (xx * 16 + zz) * GEN_DEPTH + y1;
                bool hasGrass = false;
                if (xd * xd + zd * zd < 1) {
                    for (int yy = y1 - 1; yy >= y0; yy--) {
                        float yd = (yy + 0.5f - yCave) / yRad;
                        if ((xd * xd + zd * zd) * canyonRs[yy] + (yd * yd / 6) < 1)
                            carveAt(blocks, p, yy, hasGrass, xx + xOffs * 16, zz + zOffs * 16);
                        p--;
                    }
                }
            }
        }
        if (singleStep) break;
    }
}

void LevelSource::applyCanyons(int xOffs, int zOffs, unsigned char* blocks) {
    Random& r = canyonRandom;
    r.setSeed(worldSeed);
    const long long xScale = r.nextLong(), zScale = r.nextLong();
    for (int x = xOffs - CARVE_RADIUS; x <= xOffs + CARVE_RADIUS; x++)
        for (int z = zOffs - CARVE_RADIUS; z <= zOffs + CARVE_RADIUS; z++) {
            r.setSeed(mulw(x, xScale) ^ mulw(z, zScale) ^ worldSeed);

            if (r.nextInt(50) != 0) continue;
            float xCave = x * 16 + r.nextInt(16);
            float yCave = r.nextInt(r.nextInt(40) + 8) + 20;
            float zCave = z * 16 + r.nextInt(16);
            float yRot = r.nextFloat() * PI * 2;
            float xRot = ((r.nextFloat() - 0.5f) * 2) / 8;
            float thickness = (r.nextFloat() * 2 + r.nextFloat()) * 2;
            canyonTunnel(r.nextLong(), xOffs, zOffs, blocks, xCave, yCave, zCave, thickness, yRot, xRot, 0, 0, 3.0f);
        }
}

}
