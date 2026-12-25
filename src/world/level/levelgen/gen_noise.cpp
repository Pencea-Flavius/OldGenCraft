#include "world/level/levelgen/gen_noise.h"

#include <math.h>
#include <new>

namespace gen {

ImprovedNoise::ImprovedNoise(Random* random) {
    xo = (float)(random->nextDouble() * 256);
    yo = (float)(random->nextDouble() * 256);
    zo = (float)(random->nextDouble() * 256);
    for (int i = 0; i < 256; i++) p[i] = (unsigned char)i;
    for (int i = 0; i < 256; i++) {
        int j = random->nextInt(256 - i) + i;
        unsigned char tmp = p[i];
        p[i] = p[j];
        p[j] = tmp;
        p[i + 256] = p[i];
    }
}

static inline float lerp(float t, float a, float b) { return a + t * (b - a); }

static inline float grad(int hash, float x, float y, float z) {
    int h = hash & 15;
    float u = h < 8 ? x : y;
    float v = h < 4 ? y : (h == 12 || h == 14) ? x : z;
    return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

static inline float grad2(int hash, float x, float z) {
    int h = hash & 15;
    float u = (1 - ((h & 8) >> 3)) * x;
    float v = h < 4 ? 0 : (h == 12 || h == 14) ? x : z;
    return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

static inline float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }

float ImprovedNoise::noise(float _x, float _y, float _z) const {
    float x = _x + xo, y = _y + yo, z = _z + zo;
    int xf = (int)x, yf = (int)y, zf = (int)z;
    if (x < xf) xf--;
    if (y < yf) yf--;
    if (z < zf) zf--;
    int X = xf & 255, Y = yf & 255, Z = zf & 255;
    x -= xf; y -= yf; z -= zf;
    float u = fade(x), v = fade(y), w = fade(z);
    int A = p[X] + Y, AA = p[A] + Z, AB = p[A + 1] + Z;
    int B = p[X + 1] + Y, BA = p[B] + Z, BB = p[B + 1] + Z;
    return lerp(w, lerp(v, lerp(u, grad(p[AA], x, y, z), grad(p[BA], x - 1, y, z)),
                           lerp(u, grad(p[AB], x, y - 1, z), grad(p[BB], x - 1, y - 1, z))),
                   lerp(v, lerp(u, grad(p[AA + 1], x, y, z - 1), grad(p[BA + 1], x - 1, y, z - 1)),
                           lerp(u, grad(p[AB + 1], x, y - 1, z - 1), grad(p[BB + 1], x - 1, y - 1, z - 1))));
}

void ImprovedNoise::add(float* buffer, float _x, float _y, float _z, int xSize, int ySize, int zSize,
                        float xs, float ys, float zs, float pow, const unsigned char* need) const {

    float fr[64], fd[64];
    int ci[64];
    if (ySize == 1) {

        for (int zz = 0; zz < zSize; zz++) {
            float z = _z + zz * zs + zo;
            int zf = (int)z;
            if (z < zf) zf--;
            ci[zz] = zf & 255;
            fr[zz] = z - zf;
            fd[zz] = fade(fr[zz]);
        }
        int pp = 0;
        float scale = 1.0f / pow;
        for (int xx = 0; xx < xSize; xx++) {
            float x = _x + xx * xs + xo;
            int xf = (int)x;
            if (x < xf) xf--;
            int X = xf & 255;
            x -= xf;
            float u = fade(x);
            int A = p[X], B = p[X + 1];
            for (int zz = 0; zz < zSize; zz++) {
                int Z = ci[zz];
                float z = fr[zz], w = fd[zz];
                int AA = p[A] + Z, BA = p[B] + Z;
                float vv0 = lerp(u, grad2(p[AA], x, z), grad(p[BA], x - 1, 0, z));
                float vv2 = lerp(u, grad(p[AA + 1], x, 0, z - 1), grad(p[BA + 1], x - 1, 0, z - 1));
                buffer[pp++] += lerp(w, vv0, vv2) * scale;
            }
        }
        return;
    }
    for (int yy = 0; yy < ySize; yy++) {
        float y = _y + yy * ys + yo;
        int yf = (int)y;
        if (y < yf) yf--;
        ci[yy] = yf & 255;
        fr[yy] = y - yf;
        fd[yy] = fade(fr[yy]);
    }
    int pp = 0;
    float scale = 1.0f / pow;
    int yOld = -1;
    int A = 0, AA = 0, AB = 0, B = 0, BA = 0, BB = 0;
    float vv0 = 0, vv1 = 0, vv2 = 0, vv3 = 0;
    for (int xx = 0; xx < xSize; xx++) {
        float x = _x + xx * xs + xo;
        int xf = (int)x;
        if (x < xf) xf--;
        int X = xf & 255;
        x -= xf;
        float u = fade(x);
        for (int zz = 0; zz < zSize; zz++) {
            float z = _z + zz * zs + zo;
            int zf = (int)z;
            if (z < zf) zf--;
            int Z = zf & 255;
            z -= zf;
            float w = fade(z);

            int run = -1;
            for (int yy = 0; yy < ySize; yy++) {
                int Y = ci[yy];
                if (yy == 0 || Y != yOld) { yOld = Y; run = yy; }
                if (need && !need[pp]) { pp++; continue; }
                if (run >= 0) {
                    float y = fr[run];
                    run = -1;
                    A = p[X] + Y; AA = p[A] + Z; AB = p[A + 1] + Z;
                    B = p[X + 1] + Y; BA = p[B] + Z; BB = p[B + 1] + Z;
                    vv0 = lerp(u, grad(p[AA], x, y, z), grad(p[BA], x - 1, y, z));
                    vv1 = lerp(u, grad(p[AB], x, y - 1, z), grad(p[BB], x - 1, y - 1, z));
                    vv2 = lerp(u, grad(p[AA + 1], x, y, z - 1), grad(p[BA + 1], x - 1, y, z - 1));
                    vv3 = lerp(u, grad(p[AB + 1], x, y - 1, z - 1), grad(p[BB + 1], x - 1, y - 1, z - 1));
                }
                float v = fd[yy];
                float v0 = lerp(v, vv0, vv1);
                float v1 = lerp(v, vv2, vv3);
                buffer[pp++] += lerp(w, v0, v1) * scale;
            }
        }
    }
}

PerlinNoise::PerlinNoise(Random* random, int levels_) : noiseLevels(0), levels(levels_) {
    noiseLevels = new (std::nothrow) ImprovedNoise*[levels];
    for (int i = 0; i < levels; i++)
        noiseLevels[i] = noiseLevels ? new (std::nothrow) ImprovedNoise(random) : 0;
}

PerlinNoise::~PerlinNoise() {
    if (!noiseLevels) return;
    for (int i = 0; i < levels; i++) delete noiseLevels[i];
    delete[] noiseLevels;
}

float PerlinNoise::getValue(float x, float y) const {
    float value = 0, pow = 1;
    for (int i = 0; i < levels; i++) {
        value += noiseLevels[i]->getValue(x * pow, y * pow) / pow;
        pow /= 2;
    }
    return value;
}

float PerlinNoise::getValue(float x, float y, float z) const {
    float value = 0, pow = 1;
    for (int i = 0; i < levels; i++) {
        value += noiseLevels[i]->getValue(x * pow, y * pow, z * pow) / pow;
        pow /= 2;
    }
    return value;
}

float* PerlinNoise::getRegion(float* buffer, int x, int y, int z, int xSize, int ySize, int zSize,
                              float xScale, float yScale, float zScale, const unsigned char* need) const {
    for (int i = 0; i < xSize * ySize * zSize; i++) buffer[i] = 0;
    float pow = 1;

    const int first = levels >= 8 ? levels * 3 / 8 : 0;
    for (int i = 0; i < first; i++) pow /= 2;
    for (int i = first; i < levels; i++) {
        float xx = x * pow * xScale;
        float yy = y * pow * yScale;
        float zz = z * pow * zScale;
        long long xb = (long long)floorf(xx);
        long long zb = (long long)floorf(zz);
        xx -= xb;
        zz -= zb;
        xb %= 16777216;
        zb %= 16777216;
        xx += xb;
        zz += zb;
        noiseLevels[i]->add(buffer, xx, yy, zz, xSize, ySize, zSize, xScale * pow, yScale * pow, zScale * pow, pow, need);
        pow /= 2;
    }
    return buffer;
}

float* PerlinNoise::getRegion(float* buffer, int x, int z, int xSize, int zSize,
                              float xScale, float zScale, float) const {
    return getRegion(buffer, x, 10, z, xSize, 1, zSize, xScale, 1, zScale);
}

}
