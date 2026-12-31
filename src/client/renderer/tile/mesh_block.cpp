
#include "gpu/terrain_names.h"
#include <cmath>
#include "world/level/chunk/chunk.h"
#include "world/level/chunk/mesh_sink.h"
#include "client/renderer/tile/mesh_light.h"
#include "world/level/world.h"
#include "world/level/tile/fire.h"
#include "world/level/levelgen/biome_colours.h"
#include <string.h>
#include "util/prof.h"

#ifndef MESH_PROBES
#define MESH_PROBES 0
#endif

static const unsigned char kFaceUV[6][4][2] = {

     { {1,1},{1,0},{0,0},{0,1} },
     { {1,1},{1,0},{0,0},{0,1} },
     { {0,0},{1,0},{1,1},{0,1} },
     { {0,1},{1,1},{1,0},{0,0} },
     { {1,0},{0,0},{0,1},{1,1} },
     { {0,1},{1,1},{1,0},{0,0} },
};

#define FENCE_GATE_VERTS 288

#define WALL_VERTS (5 * 36)

static const float SEAM_INFLATE = 0.0f;

static inline float seamOff(int corner) { return corner ? SEAM_INFLATE : -SEAM_INFLATE; }

static const signed char kFaceCorner[6][4][3] = {
     { {0,0,1},{0,1,1},{0,1,0},{0,0,0} },
     { {1,0,0},{1,1,0},{1,1,1},{1,0,1} },
     { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
     { {0,1,1},{1,1,1},{1,1,0},{0,1,0} },
     { {0,1,0},{1,1,0},{1,0,0},{0,0,0} },
     { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
};

static const unsigned int kFaceShadeNone[6] = {
    0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu,
};
const unsigned int* g_faceShade = kFaceShade;

void meshUseFaceShade(bool on) { g_faceShade = on ? kFaceShade : kFaceShadeNone; }

#define WATER_TOP 0.889f

static int writeQuadDouble(ChunkVertex* out, int n, const float P[4][3],
                           const float UV[4][2], unsigned int color,
                           bool mirrorBack = true) {
    static const int triF[6] = { 0, 1, 2, 2, 3, 0 };

    static const int triB[6] = { 0, 3, 2, 2, 1, 0 };
    for (int pass = 0; pass < 2; pass++) {
        const int* tri = pass ? triB : triF;
        for (int t = 0; t < 6; t++) {
            int k = tri[t];

            const int uk = (pass && mirrorBack) ? (3 - k) : k;
            out[n].u = UV[uk][0]; out[n].v = UV[uk][1]; out[n].color = color;
            out[n].x = P[k][0]; out[n].y = P[k][1]; out[n].z = P[k][2];
            n++;
        }
    }
    return n;
}

static int writeQuadSingle(ChunkVertex* out, int n, const float P[4][3],
                           const float UV[4][2], unsigned int color) {
    static const int tri[6] = { 0, 1, 2, 2, 3, 0 };
    for (int t = 0; t < 6; t++) {
        int k = tri[t];
        out[n].u = UV[k][0]; out[n].v = UV[k][1]; out[n].color = color;
        out[n].x = P[k][0]; out[n].y = P[k][1]; out[n].z = P[k][2];
        n++;
    }
    return n;
}

static inline int fireQuad(ChunkVertex* out, int n, unsigned int color,
    float ax,float ay,float az,float au,float av, float bx,float by,float bz,float bu,float bv,
    float cx,float cy,float cz,float cu,float cv, float dx,float dy,float dz,float du,float dv) {
    if (!out) return n + 6;
    const float P[4][3]  = { {ax,ay,az}, {bx,by,bz}, {cx,cy,cz}, {dx,dy,dz} };
    const float UV[4][2] = { {au,av},    {bu,bv},    {cu,cv},    {du,dv} };
    return writeQuadSingle(out, n, P, UV, color);
}

int emitFire(ChunkVertex* out, int n, const World* w, int gx, int y, int gz, unsigned int c) {
    int col, row; unsigned int tint;
    tileForBlock(BLOCK_FIRE, 0, 0, &col, &row, &tint);
    const float HT = UV_INSET(32.0f);
    float u0 = col * TILE_UV + HT, v0 = row * TILE_UV + HT;
    float u1 = (col + 1) * TILE_UV - HT, v1 = (row + 1) * TILE_UV - HT;
    float x = (float)gx, z = (float)gz, yb = (float)y, h = 1.4f;
#define FQ(a...) n = fireQuad(out, n, c, a)

    if (isSolidBlocking(worldBlock(w, gx, y - 1, gz)) || fireCanBurn(w, gx, y - 1, gz)) {

        float x0 = x+0.7f, x1 = x+0.3f, z0 = z+0.7f, z1 = z+0.3f;
        float x0_ = x+0.2f, x1_ = x+0.8f, z0_ = z+0.2f, z1_ = z+0.8f;
        FQ(x0_,yb+h,z+1,u1,v0,  x0,yb,z+1,u1,v1,  x0,yb,z,u0,v1,   x0_,yb+h,z,u0,v0);
        FQ(x1_,yb+h,z,u1,v0,    x1,yb,z,u1,v1,    x1,yb,z+1,u0,v1, x1_,yb+h,z+1,u0,v0);
        FQ(x+1,yb+h,z1_,u1,v0,  x+1,yb,z1,u1,v1,  x,yb,z1,u0,v1,   x,yb+h,z1_,u0,v0);
        FQ(x,yb+h,z0_,u1,v0,    x,yb,z0,u1,v1,    x+1,yb,z0,u0,v1, x+1,yb+h,z0_,u0,v0);
        x0 = x; x1 = x+1; z0 = z; z1 = z+1;
        x0_ = x+0.1f; x1_ = x+0.9f; z0_ = z+0.1f; z1_ = z+0.9f;
        FQ(x0_,yb+h,z,u0,v0,    x0,yb,z,u0,v1,    x0,yb,z+1,u1,v1, x0_,yb+h,z+1,u1,v0);
        FQ(x1_,yb+h,z+1,u0,v0,  x1,yb,z+1,u0,v1,  x1,yb,z,u1,v1,   x1_,yb+h,z,u1,v0);
        FQ(x,yb+h,z1_,u0,v0,    x,yb,z1,u0,v1,    x+1,yb,z1,u1,v1, x+1,yb+h,z1_,u1,v0);
        FQ(x+1,yb+h,z0_,u0,v0,  x+1,yb,z0,u0,v1,  x,yb,z0,u1,v1,   x,yb+h,z0_,u1,v0);
    } else {

        const float r = 0.2f, yo = 1.0f / 16.0f;
        float b = yb + yo, t = yb + h + yo;
        if (fireCanBurn(w, gx - 1, y, gz)) {
            FQ(x+r,t,z+1,u1,v0,  x,b,z+1,u1,v1,  x,b,z,u0,v1,    x+r,t,z,u0,v0);
            FQ(x+r,t,z,u0,v0,    x,b,z,u0,v1,    x,b,z+1,u1,v1,  x+r,t,z+1,u1,v0);
        }
        if (fireCanBurn(w, gx + 1, y, gz)) {
            FQ(x+1-r,t,z,u0,v0,  x+1,b,z,u0,v1,  x+1,b,z+1,u1,v1, x+1-r,t,z+1,u1,v0);
            FQ(x+1-r,t,z+1,u1,v0,x+1,b,z+1,u1,v1,x+1,b,z,u0,v1,   x+1-r,t,z,u0,v0);
        }
        if (fireCanBurn(w, gx, y, gz - 1)) {
            FQ(x,t,z+r,u1,v0,    x,b,z,u1,v1,    x+1,b,z,u0,v1,   x+1,t,z+r,u0,v0);
            FQ(x+1,t,z+r,u0,v0,  x+1,b,z,u0,v1,  x,b,z,u1,v1,     x,t,z+r,u1,v0);
        }
        if (fireCanBurn(w, gx, y, gz + 1)) {
            FQ(x+1,t,z+1-r,u0,v0,x+1,b,z+1,u0,v1,x,b,z+1,u1,v1,   x,t,z+1-r,u1,v0);
            FQ(x,t,z+1-r,u1,v0,  x,b,z+1,u1,v1,  x+1,b,z+1,u0,v1, x+1,t,z+1-r,u0,v0);
        }
        if (fireCanBurn(w, gx, y + 1, gz)) {
            float yy = yb + 1.0f, hh = -0.2f, tt = yy + hh;
            FQ(x,tt,z,u1,v0,     x+1,yy,z,u1,v1,   x+1,yy,z+1,u0,v1, x,tt,z+1,u0,v0);
            FQ(x+1,tt,z+1,u1,v0, x,yy,z+1,u1,v1,   x,yy,z,u0,v1,     x+1,tt,z,u0,v0);
        }
    }
#undef FQ
    return n;
}

static inline unsigned int rgbToAbgr(unsigned int c) {
    return 0xFF000000u | ((c & 0xFFu) << 16) | (c & 0xFF00u) | ((c >> 16) & 0xFFu);
}

static inline int clampTo(int v, int lo, int hi) {
#if WORLD_SIZE_CHUNKS
    if (v < lo) return lo;
    if (v >= hi) return hi - 1;
#endif
    return v;
}

static unsigned int biomeBlend9(const World* w, int x, int z, unsigned int (*colour)(LceBiomeId)) {
    const WorldBox in = worldBoxAt(x);
    const int ex = clampTo(x, in.x0, in.x1), ez = clampTo(z, in.z0, in.z1);
    const int dx = x > ex ? x - ex : ex - x, dz = z > ez ? z - ez : ez - z;
    const int past = dx > dz ? dx : dz;
    const unsigned int plain = colour(LCE_BIOME_PLAINS);
    if (past >= CHUNK_SX) return plain;
    unsigned int c[9];
    int i = 0;
    for (int oz = -1; oz <= 1; oz++)
        for (int ox = -1; ox <= 1; ox++) {
            int bx = clampTo(x + ox, in.x0, in.x1), bz = clampTo(z + oz, in.z0, in.z1);
            if (past && !worldReady(w, bx, bz)) { bx = ex; bz = ez; }
            c[i++] = colour((LceBiomeId)worldBiomeAt(w, bx, bz));
        }
    const unsigned int edge = lceBlend9(c);
    if (!past) return edge;
    unsigned int out = 0;
    for (int s = 0; s < 24; s += 8)
        out |= (((edge >> s & 255) * (CHUNK_SX - past) + (plain >> s & 255) * past) / CHUNK_SX) << s;
    return out;
}

enum { BLEND_GRASS, BLEND_FOLIAGE, BLEND_WATER, BLEND_N };
static unsigned int (*const kBlendColour[BLEND_N])(LceBiomeId) = {
    lceBiomeGrassColour, lceBiomeFoliageColour, lceBiomeWaterColour };
static const World* s_blendWorld = 0;
static int s_blendX0, s_blendZ0;
static unsigned int s_blend[BLEND_N][18 * 18];
static unsigned char s_blendHave[BLEND_N][18 * 18];

static void biomeTintBegin(const World* w, int ox, int oz) {
    s_blendWorld = w; s_blendX0 = ox - 1; s_blendZ0 = oz - 1;
    memset(s_blendHave, 0, sizeof(s_blendHave));
}

static unsigned int blendAt(const World* w, int x, int z, int kind) {
    const unsigned int lx = (unsigned int)(x - s_blendX0), lz = (unsigned int)(z - s_blendZ0);
    if (w != s_blendWorld || lx >= 18 || lz >= 18)
        return rgbToAbgr(biomeBlend9(w, x, z, kBlendColour[kind]));
    const int i = (int)(lx * 18 + lz);
    if (!s_blendHave[kind][i]) {
        s_blend[kind][i] = rgbToAbgr(biomeBlend9(w, x, z, kBlendColour[kind]));
        s_blendHave[kind][i] = 1;
    }
    return s_blend[kind][i];
}

unsigned int biomeTint(const World* w, unsigned char id, unsigned char data, int f, int x, int z, unsigned int tint) {
    if (!w) return tint;
    switch (id) {
        case BLOCK_GRASS:
            return f == F_TOP ? blendAt(w, x, z, BLEND_GRASS) : tint;
        case BLOCK_TALLGRASS:
            return data == TG_DEAD_SHRUB ? tint
                 : rgbToAbgr(lceBiomeGrassColour((LceBiomeId)worldBiomeAt(w, x, z)));
        case BLOCK_LEAVES: {
            const int t = data & LEAF_TYPE_MASK;
            return (t == LEAF_SPRUCE || t == LEAF_BIRCH) ? tint : blendAt(w, x, z, BLEND_FOLIAGE);
        }
        case BLOCK_VINE:
            return rgbToAbgr(lceBiomeFoliageColour((LceBiomeId)worldBiomeAt(w, x, z)));
        case BLOCK_WATER: case BLOCK_CALM_WATER:
            return blendAt(w, x, z, BLEND_WATER);
    }
    return tint;
}

int emitCross(ChunkVertex* out, int n, int gx, int y, int gz, unsigned char id,
                     unsigned char data, unsigned int bright, bool jitter, const World* w, bool twoSided) {
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    tint = biomeTint(w, id, data, 0, gx, gz, tint);

    const float HT = UV_INSET(64.0f);
    float u0 = col * TILE_UV + HT, v0 = row * TILE_UV + HT;
    float u1 = (col + 1) * TILE_UV - HT, v1 = (row + 1) * TILE_UV - HT;

    unsigned int color = mulColor(bright, tint);

    float dx = 0.0f, dy = 0.0f, dz = 0.0f;
    if (jitter) crossJitter81(id, gx, y, gz, &dx, &dy, &dz);

    float x0 = gx + dx + 0.05f, x1 = gx + dx + 0.95f;
    float z0 = gz + dz + 0.05f, z1 = gz + dz + 0.95f;
    float yb = (float)y + dy, yt = (float)y + dy + 1.0f;
    const float UV[4][2] = { {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0} };

    float A[4][3] = { {x0, yt, z0}, {x0, yb, z0}, {x1, yb, z1}, {x1, yt, z1} };
    float B[4][3] = { {x0, yt, z1}, {x0, yb, z1}, {x1, yb, z0}, {x1, yt, z0} };
    if (!twoSided) {
        n = writeQuadSingle(out, n, A, UV, color);
        return writeQuadSingle(out, n, B, UV, color);
    }
    n = writeQuadDouble(out, n, A, UV, color);
    n = writeQuadDouble(out, n, B, UV, color);
    return n;
}

static int emitCrossTexture(ChunkVertex* out, int n, float fx, float fy, float fz,
                            unsigned char id, unsigned char data, float scale, unsigned int color) {
    if (!out) return n + 24;
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    const float HT = UV_INSET(64.0f);
    const float u0 = col * TILE_UV + HT, v0 = row * TILE_UV + HT;
    const float u1 = (col + 1) * TILE_UV - HT, v1 = (row + 1) * TILE_UV - HT;
    const float width = 0.45f * scale;
    const float x0 = fx + 0.5f - width, x1 = fx + 0.5f + width;
    const float z0 = fz + 0.5f - width, z1 = fz + 0.5f + width;
    const float yb = fy, yt = fy + scale;
    const float UV[4][2] = { {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0} };
    const float A[4][3] = { {x0, yt, z0}, {x0, yb, z0}, {x1, yb, z1}, {x1, yt, z1} };
    const float B[4][3] = { {x0, yt, z1}, {x0, yb, z1}, {x1, yb, z0}, {x1, yt, z0} };
    n = writeQuadDouble(out, n, A, UV, color);
    n = writeQuadDouble(out, n, B, UV, color);
    return n;
}

int emitCauldron(const World* w, int gx, int y, int gz, unsigned char id, unsigned char data,
                 ChunkVertex* out, int n, unsigned int bright) {

    const float IN = UV_INSET(128.0f);
    n = emitPartialBox(w, gx, y, gz, id, data, 0, 0, 0, 1, 1, 1,
                       boxBoundaryMask(0, 0, 0, 1, 1, 1), 0, out, n, true);
    const int waterLevel = data > 3 ? 3 : data;
    if (!out) return n + 4 * 12 + 12 + (waterLevel > 0 ? 12 : 0);
    int col, row; unsigned int tint;
    tileForBlock(id, data, F_LEFT, &col, &row, &tint);
    const float u0 = col * TILE_UV + IN, u1 = col * TILE_UV + TILE_UV - IN;
    const float v0 = row * TILE_UV + IN, v1 = row * TILE_UV + TILE_UV - IN;
    const float UV[4][2] = { {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0} };
    const unsigned int c = mulColor(bright, tint);
    const float cw = (2.0f / 16.0f) - (1.0f / 128.0f);
    const float X0 = (float)gx, X1 = gx + 1.0f, Z0 = (float)gz, Z1 = gz + 1.0f, Y0 = (float)y, Y1 = y + 1.0f;
    {   const float xe = X0 + cw;
        const float P[4][3] = { {xe, Y1, Z0}, {xe, Y0, Z0}, {xe, Y0, Z1}, {xe, Y1, Z1} };
        n = writeQuadDouble(out, n, P, UV, c); }
    {   const float xw = X1 - cw;
        const float P[4][3] = { {xw, Y1, Z0}, {xw, Y0, Z0}, {xw, Y0, Z1}, {xw, Y1, Z1} };
        n = writeQuadDouble(out, n, P, UV, c); }
    {   const float zs = Z0 + cw;
        const float P[4][3] = { {X0, Y1, zs}, {X0, Y0, zs}, {X1, Y0, zs}, {X1, Y1, zs} };
        n = writeQuadDouble(out, n, P, UV, c); }
    {   const float zn = Z1 - cw;
        const float P[4][3] = { {X0, Y1, zn}, {X0, Y0, zn}, {X1, Y0, zn}, {X1, Y1, zn} };
        n = writeQuadDouble(out, n, P, UV, c); }
    {
        const float yf = y + 4.0f / 16.0f;
        const float iu0 = texCol(TEX_cauldron_inner) * TILE_UV + IN, iv0 = texRow(TEX_cauldron_inner) * TILE_UV + IN;
        const float iu1 = iu0 + TILE_UV - 2 * IN, iv1 = iv0 + TILE_UV - 2 * IN;
        const float IUV[4][2] = { {iu0, iv0}, {iu0, iv1}, {iu1, iv1}, {iu1, iv0} };
        const float P[4][3] = { {X0, yf, Z0}, {X0, yf, Z1}, {X1, yf, Z1}, {X1, yf, Z0} };
        n = writeQuadDouble(out, n, P, IUV, c); }
    if (waterLevel > 0) {
        int wc, wr; unsigned int wt;
        tileForBlock(BLOCK_CALM_WATER, 0, F_TOP, &wc, &wr, &wt);
        const float yw = y + (6.0f + waterLevel * 3.0f) / 16.0f;
        const float wu0 = wc * TILE_UV + IN, wv0 = wr * TILE_UV + IN;
        const float wu1 = wu0 + TILE_UV - 2 * IN, wv1 = wv0 + TILE_UV - 2 * IN;
        const float WUV[4][2] = { {wu0, wv0}, {wu0, wv1}, {wu1, wv1}, {wu1, wv0} };
        const float P[4][3] = { {X0, yw, Z0}, {X0, yw, Z1}, {X1, yw, Z1}, {X1, yw, Z0} };
        n = writeQuadSingle(out, n, P, WUV, c);
    }
    return n;
}

int emitBrewingStand(const World* w, int gx, int y, int gz, unsigned char id, unsigned char data,
                     ChunkVertex* out, int n, unsigned int bright) {
    const float s = 1.0f / 16.0f;
    const float IN = UV_INSET(32.0f);
    g_meshUvInset = IN;
    n = emitPartialBox(w, gx, y, gz, id, data, 7 * s, 0, 7 * s, 9 * s, 14 * s, 9 * s,
                       boxBoundaryMask(7 * s, 0, 7 * s, 9 * s, 14 * s, 9 * s), 0, out, n, true);
    g_meshFixedTex = TEX_brewingStand_base;
    static const float B[3][6] = { { 9, 0, 5, 15, 2, 11 }, { 2, 0, 1, 8, 2, 7 }, { 2, 0, 9, 8, 2, 15 } };
    for (int i = 0; i < 3; i++)
        n = emitPartialBox(w, gx, y, gz, id, data, B[i][0] * s, B[i][1] * s, B[i][2] * s, B[i][3] * s, B[i][4] * s, B[i][5] * s,
                           boxBoundaryMask(B[i][0] * s, B[i][1] * s, B[i][2] * s, B[i][3] * s, B[i][4] * s, B[i][5] * s),
                           0, out, n, true);
    g_meshFixedTex = -1;
    g_meshUvInset = UV_INSET(128.0f);
    if (!out) return n + 3 * 12;
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    const unsigned int c = mulColor(bright, tint);
    const float v0 = row * TILE_UV + IN, v1 = row * TILE_UV + TILE_UV - IN;
    for (int arm = 0; arm < 3; arm++) {
        const float angle = arm * 3.14159265f * 2.0f / 3.0f + 3.14159265f * 0.5f;
        const float u0 = col * TILE_UV + TILE_UV * 0.5f;
        const float u1 = (data & (1 << arm)) ? col * TILE_UV + IN : (col + 1) * TILE_UV - IN;
        const float x0 = gx + 0.5f, x1 = gx + 0.5f + sinf(angle) * 0.5f;
        const float z0 = gz + 0.5f, z1 = gz + 0.5f + cosf(angle) * 0.5f;
        const float P[4][3] = { {x0, y + 1.0f, z0}, {x0, (float)y, z0}, {x1, (float)y, z1}, {x1, y + 1.0f, z1} };
        const float UV[4][2] = { {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0} };

        n = writeQuadDouble(out, n, P, UV, c, false);
    }
    return n;
}

int emitFlowerPot(const World* w, int gx, int y, int gz, unsigned char id, unsigned char data,
                  ChunkVertex* out, int n, unsigned int bright) {
    const float size = 6.0f / 16.0f, half = size / 2;
    const float lo = 0.5f - half, hi = 0.5f + half, top = size;

    n = emitPartialBox(w, gx, y, gz, id, data, lo, 0.0f, lo, hi, top, hi,
                       boxBoundaryMask(lo, 0.0f, lo, hi, top, hi), 0, out, n, true);

    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    const unsigned int c = mulColor(bright, tint);
    const float halfWidth = size / 2 - 0.001f;

    const float uLo = col * TILE_UV + lo * TILE_UV, uHi = col * TILE_UV + hi * TILE_UV;
    const float vTop = row * TILE_UV + (1.0f - top) * TILE_UV, vBot = (row + 1) * TILE_UV;
    const float UV[4][2] = { {uLo, vTop}, {uLo, vBot}, {uHi, vBot}, {uHi, vTop} };
    const float Y0 = (float)y, Y1 = y + top;

    if (!out) n += 5 * 12;
    else {
    {
        const float xe = gx + hi - 0.5f + halfWidth;
        const float P[4][3] = { {xe, Y1, gz + lo}, {xe, Y0, gz + lo}, {xe, Y0, gz + hi}, {xe, Y1, gz + hi} };
        n = writeQuadDouble(out, n, P, UV, c);
    }
    {
        const float xw = gx + lo + 0.5f - halfWidth;
        const float P[4][3] = { {xw, Y1, gz + lo}, {xw, Y0, gz + lo}, {xw, Y0, gz + hi}, {xw, Y1, gz + hi} };
        n = writeQuadDouble(out, n, P, UV, c);
    }
    {
        const float zs = gz + hi - 0.5f + halfWidth;
        const float P[4][3] = { {gx + lo, Y1, zs}, {gx + lo, Y0, zs}, {gx + hi, Y0, zs}, {gx + hi, Y1, zs} };
        n = writeQuadDouble(out, n, P, UV, c);
    }
    {
        const float zn = gz + lo + 0.5f - halfWidth;
        const float P[4][3] = { {gx + lo, Y1, zn}, {gx + lo, Y0, zn}, {gx + hi, Y0, zn}, {gx + hi, Y1, zn} };
        n = writeQuadDouble(out, n, P, UV, c);
    }
    {

        int dc, dr; unsigned int dt;
        tileForBlock(BLOCK_DIRT, 0, F_TOP, &dc, &dr, &dt);
        const float yd = y + top - 0.5f + halfWidth + 3.0f / 16.0f;
        const float du0 = dc * TILE_UV + lo * TILE_UV, du1 = dc * TILE_UV + hi * TILE_UV;
        const float dv0 = dr * TILE_UV + lo * TILE_UV, dv1 = dr * TILE_UV + hi * TILE_UV;
        const float DUV[4][2] = { {du0, dv0}, {du0, dv1}, {du1, dv1}, {du1, dv0} };
        const float P[4][3] = { {gx + lo, yd, gz + lo}, {gx + lo, yd, gz + hi}, {gx + hi, yd, gz + hi}, {gx + hi, yd, gz + lo} };
        n = writeQuadDouble(out, n, P, DUV, mulColor(bright, dt));
    }
    }

    if (data == POT_EMPTY) return n;
    const float yOff = 4.0f / 16.0f;
    unsigned char plant = 0, pdata = 0;
    switch (data) {
        case POT_FLOWER_RED:     plant = BLOCK_ROSE; break;
        case POT_FLOWER_YELLOW:  plant = BLOCK_FLOWER; break;
        case POT_MUSHROOM_BROWN: plant = BLOCK_MUSHROOM_BROWN; break;
        case POT_MUSHROOM_RED:   plant = BLOCK_MUSHROOM_RED; break;
    }
    if (plant) {

        int pc, pr; unsigned int pt;
        tileForBlock(plant, 0, 0, &pc, &pr, &pt);
        return emitCrossTexture(out, n, (float)gx, y + yOff, (float)gz, plant, 0, 1.0f, mulColor(bright, pt));
    }
    if (data == POT_CACTUS) {

        const float h = 0.25f / 2;
        for (int i = 0; i < 3; i++)
            n = emitPartialBox(w, gx, y, gz, BLOCK_CACTUS, 0, 0.5f - h, 0.25f * i, 0.5f - h,
                               0.5f + h, 0.25f * (i + 1), 0.5f + h, 0, 0, out, n, true, false, 0, yOff);
        return n;
    }
    switch (data) {
        case POT_SAPLING_DEFAULT:   plant = BLOCK_SAPLING;   pdata = LEAF_OAK;      break;
        case POT_SAPLING_BIRCH:     plant = BLOCK_SAPLING;   pdata = LEAF_BIRCH;    break;
        case POT_SAPLING_EVERGREEN: plant = BLOCK_SAPLING;   pdata = LEAF_SPRUCE;   break;
        case POT_SAPLING_JUNGLE:    plant = BLOCK_SAPLING;   pdata = LEAF_JUNGLE;   break;
        case POT_FERN:              plant = BLOCK_TALLGRASS; pdata = TG_FERN;       break;
        case POT_DEAD_BUSH:         plant = BLOCK_TALLGRASS; pdata = TG_DEAD_SHRUB; break;
        default: return n;
    }

    unsigned int pc = 0xFFFFFFFFu;
    if (data == POT_FERN) {
        int fc, fr; unsigned int ft;
        tileForBlock(BLOCK_TALLGRASS, TG_FERN, 0, &fc, &fr, &ft);
        pc = biomeTint(w, BLOCK_TALLGRASS, TG_FERN, 0, gx, gz, ft);
    }
    return emitCrossTexture(out, n, (float)gx, y + yOff, (float)gz, plant, pdata, 0.75f, mulColor(bright, pc));
}

int emitCropRows(ChunkVertex* out, int n, int gx, int y, int gz, unsigned char id,
                  unsigned char data, unsigned int bright, bool twoSided) {
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    const float HT = UV_INSET(64.0f);
    float u0 = col * TILE_UV + HT, v0 = row * TILE_UV + HT;
    float u1 = (col + 1) * TILE_UV - HT, v1 = (row + 1) * TILE_UV - HT;
    unsigned int color = mulColor(bright, tint);
    const float UV[4][2] = { {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0} };

    const float SINK = 1.0f / 16.0f;
    float yb = (float)y - SINK, yt = (float)y + 1.0f - SINK;

    for (int i = 0; i < 2; i++) {
        float px = gx + (i == 0 ? 0.25f : 0.75f);
        float za = (i == 0) ? (float)gz : gz + 1.0f;
        float zb = (i == 0) ? gz + 1.0f : (float)gz;
        float P[4][3] = { {px, yt, za}, {px, yb, za}, {px, yb, zb}, {px, yt, zb} };
        n = twoSided ? writeQuadDouble(out, n, P, UV, color) : writeQuadSingle(out, n, P, UV, color);
    }
    for (int i = 0; i < 2; i++) {
        float pz = gz + (i == 0 ? 0.25f : 0.75f);
        float xa = (i == 0) ? (float)gx : gx + 1.0f;
        float xb = (i == 0) ? gx + 1.0f : (float)gx;
        float P[4][3] = { {xa, yt, pz}, {xa, yb, pz}, {xb, yb, pz}, {xb, yt, pz} };
        n = twoSided ? writeQuadDouble(out, n, P, UV, color) : writeQuadSingle(out, n, P, UV, color);
    }
    return n;
}

int emitMelonStem(const World* w, ChunkVertex* out, int n, int gx, int y, int gz, unsigned char id, unsigned char data, unsigned int bright) {
    int col, row; unsigned int tint;

    const unsigned char fruit = stemFruit(id);
    tileForBlock(id, data, 0, &col, &row, &tint);
    unsigned int color = mulColor(bright, tint);

    int connectDir = -1;
    if (data >= 7) {
        static const signed char dir[4][2] = { {-1,0}, {1,0}, {0,-1}, {0,1} };
        for (int i = 0; i < 4; i++)
            if (worldBlock(w, gx + dir[i][0], y, gz + dir[i][1]) == fruit) { connectDir = i; break; }
    }

    float yy1 = (data * 2 + 2) / 16.0f;
    float hCross = (connectDir >= 0) ? 0.5f : yy1;
    float yb = (float)y - 1.0f / 16.0f, yt = yb + hCross;
    float x0 = gx + 0.05f, x1 = gx + 0.95f;
    float z0 = gz + 0.05f, z1 = gz + 0.95f;

    const float HT = UV_INSET(64.0f);
    float u0 = col * TILE_UV + HT, u1 = (col + 1) * TILE_UV - HT;
    float v0 = row * TILE_UV + HT, v1 = row * TILE_UV + hCross * TILE_UV;
    const float UV[4][2] = { {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0} };

    float A[4][3] = { {x0, yt, z0}, {x0, yb, z0}, {x1, yb, z1}, {x1, yt, z1} };
    float B[4][3] = { {x0, yt, z1}, {x0, yb, z1}, {x1, yb, z0}, {x1, yt, z0} };

    n = writeQuadDouble(out, n, A, UV, color, false);
    n = writeQuadDouble(out, n, B, UV, color, false);

    if (connectDir >= 0) {
        float cyb = (float)y - 1.0f / 16.0f, cyt = cyb + yy1;
        int crow = row + 1;
        float cu0 = col * TILE_UV + HT, cu1 = (col + 1) * TILE_UV - HT;
        float cv0 = crow * TILE_UV + HT, cv1 = crow * TILE_UV + yy1 * TILE_UV;
        if (connectDir == 1 || connectDir == 2) { float t = cu0; cu0 = cu1; cu1 = t; }
        const float CUV[4][2] = { {cu0, cv0}, {cu0, cv1}, {cu1, cv1}, {cu1, cv0} };
        float gxf = (float)gx, gzf = (float)gz;
        float P[4][3];
        if (connectDir < 2) {
            float zm = gzf + 0.5f;
            P[0][0] = gxf;        P[0][1] = cyt; P[0][2] = zm;
            P[1][0] = gxf;        P[1][1] = cyb; P[1][2] = zm;
            P[2][0] = gxf + 1.0f; P[2][1] = cyb; P[2][2] = zm;
            P[3][0] = gxf + 1.0f; P[3][1] = cyt; P[3][2] = zm;
        } else {
            float xm = gxf + 0.5f;
            P[0][0] = xm; P[0][1] = cyt; P[0][2] = gzf + 1.0f;
            P[1][0] = xm; P[1][1] = cyb; P[1][2] = gzf + 1.0f;
            P[2][0] = xm; P[2][1] = cyb; P[2][2] = gzf;
            P[3][0] = xm; P[3][1] = cyt; P[3][2] = gzf;
        }
        n = writeQuadDouble(out, n, P, CUV, color, false);
    }
    return n;
}

int emitLadder(ChunkVertex* out, int n, int gx, int y, int gz, unsigned char id, unsigned char data, unsigned int bright) {
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);

    const float HT = UV_INSET(128.0f);
    float u0 = col * TILE_UV + HT, v0 = row * TILE_UV + HT;
    float u1 = (col + 1) * TILE_UV - HT, v1 = (row + 1) * TILE_UV - HT;
    float x0 = gx, x1 = gx + 1.0f;
    float z0 = gz, z1 = gz + 1.0f;
    float yb = (float)y, yt = (float)y + 1.0f;
    float r = 0.05f;
    float P[4][3];
    if (data == 2) {
        P[0][0]=x1; P[0][1]=yt; P[0][2]=z1-r; P[1][0]=x1; P[1][1]=yb; P[1][2]=z1-r; P[2][0]=x0; P[2][1]=yb; P[2][2]=z1-r; P[3][0]=x0; P[3][1]=yt; P[3][2]=z1-r;
    } else if (data == 3) {
        P[0][0]=x0; P[0][1]=yt; P[0][2]=z0+r; P[1][0]=x0; P[1][1]=yb; P[1][2]=z0+r; P[2][0]=x1; P[2][1]=yb; P[2][2]=z0+r; P[3][0]=x1; P[3][1]=yt; P[3][2]=z0+r;
    } else if (data == 4) {
        P[0][0]=x1-r; P[0][1]=yt; P[0][2]=z0; P[1][0]=x1-r; P[1][1]=yb; P[1][2]=z0; P[2][0]=x1-r; P[2][1]=yb; P[2][2]=z1; P[3][0]=x1-r; P[3][1]=yt; P[3][2]=z1;
    } else if (data == 5) {
        P[0][0]=x0+r; P[0][1]=yt; P[0][2]=z1; P[1][0]=x0+r; P[1][1]=yb; P[1][2]=z1; P[2][0]=x0+r; P[2][1]=yb; P[2][2]=z0; P[3][0]=x0+r; P[3][1]=yt; P[3][2]=z0;
    } else return n;
    const float UV[4][2] = { {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0} };
    return writeQuadDouble(out, n, P, UV, bright);
}

int emitVine(ChunkVertex* out, int n, const World* w, int gx, int y, int gz,
             unsigned char id, unsigned char data, unsigned int bright) {
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    tint = biomeTint(w, id, data, 0, gx, gz, tint);
    const unsigned int color = mulColor(bright, tint);
    const float HT = UV_INSET(128.0f);
    const float u0 = col * TILE_UV + HT, v0 = row * TILE_UV + HT;
    const float u1 = (col + 1) * TILE_UV - HT, v1 = (row + 1) * TILE_UV - HT;
    const float x = (float)gx, yf = (float)y, z = (float)gz;
    const float r = 0.05f;
    float P[4][3], UV[4][2];
    #define V(i, px, py, pz, uu, vv) do { P[i][0] = (px); P[i][1] = (py); P[i][2] = (pz); \
                                          UV[i][0] = (uu); UV[i][1] = (vv); } while (0)
    if (data & VINE_WEST) {
        V(0, x + r, yf + 1, z + 1, u0, v0); V(1, x + r, yf + 0, z + 1, u0, v1);
        V(2, x + r, yf + 0, z + 0, u1, v1); V(3, x + r, yf + 1, z + 0, u1, v0);
        n = writeQuadDouble(out, n, P, UV, color, false);
    }
    if (data & VINE_EAST) {
        V(0, x + 1 - r, yf + 0, z + 1, u1, v1); V(1, x + 1 - r, yf + 1, z + 1, u1, v0);
        V(2, x + 1 - r, yf + 1, z + 0, u0, v0); V(3, x + 1 - r, yf + 0, z + 0, u0, v1);
        n = writeQuadDouble(out, n, P, UV, color, false);
    }
    if (data & VINE_NORTH) {
        V(0, x + 1, yf + 0, z + r, u1, v1); V(1, x + 1, yf + 1, z + r, u1, v0);
        V(2, x + 0, yf + 1, z + r, u0, v0); V(3, x + 0, yf + 0, z + r, u0, v1);
        n = writeQuadDouble(out, n, P, UV, color, false);
    }
    if (data & VINE_SOUTH) {
        V(0, x + 1, yf + 1, z + 1 - r, u0, v0); V(1, x + 1, yf + 0, z + 1 - r, u0, v1);
        V(2, x + 0, yf + 0, z + 1 - r, u1, v1); V(3, x + 0, yf + 1, z + 1 - r, u1, v0);
        n = writeQuadDouble(out, n, P, UV, color, false);
    }

    unsigned char above = worldBlock(w, gx, y + 1, gz);
    if (isSolidBlocking(above) && isCubeShaped(above)) {
        V(0, x + 1, yf + 1 - r, z + 0, u0, v0); V(1, x + 1, yf + 1 - r, z + 1, u0, v1);
        V(2, x + 0, yf + 1 - r, z + 1, u1, v1); V(3, x + 0, yf + 1 - r, z + 0, u1, v0);
        n = writeQuadDouble(out, n, P, UV, color, false);
    }
    #undef V
    return n;
}

int emitCocoa(ChunkVertex* out, int n, int gx, int y, int gz,
              unsigned char id, unsigned char data, unsigned int bright) {
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    const float HT = UV_INSET(128.0f);

    #define TU(px) (col * TILE_UV + (px) * (TILE_UV / 16.0f) + ((px) <= 0 ? HT : (px) >= 16 ? -HT : 0.0f))
    #define TV(px) (row * TILE_UV + (px) * (TILE_UV / 16.0f) + ((px) <= 0 ? HT : (px) >= 16 ? -HT : 0.0f))
    const int dir = cocoaDir(data);
    int age = cocoaAge(data); if (age > 2) age = 2;
    const int cocoaWidth = 4 + age * 2;
    const int cocoaHeight = 5 + age * 2;

    float u0 = TU(15.0f - cocoaWidth), u1 = TU(15.0f);
    float v0 = TV(4.0f), v1 = TV(4.0f + cocoaHeight);

    float offX = 0, offZ = 0;
    switch (dir) {
        case 2:  offX = 8.0f - cocoaWidth / 2; offZ = 1.0f; break;
        case 0:  offX = 8.0f - cocoaWidth / 2; offZ = 15.0f - cocoaWidth; break;
        case 3:  offX = 15.0f - cocoaWidth; offZ = 8.0f - cocoaWidth / 2; break;
        case 1:  offX = 1.0f; offZ = 8.0f - cocoaWidth / 2; break;
    }
    float x0 = gx + offX / 16.0f, x1 = gx + (offX + cocoaWidth) / 16.0f;
    float y0 = y + (12.0f - cocoaHeight) / 16.0f, y1 = y + 12.0f / 16.0f;
    float z0 = gz + offZ / 16.0f, z1 = gz + (offZ + cocoaWidth) / 16.0f;

    float P[4][3], UV[4][2];
    #define V(i, px, py, pz, uu, vv) do { P[i][0] = (px); P[i][1] = (py); P[i][2] = (pz); \
                                          UV[i][0] = (uu); UV[i][1] = (vv); } while (0)
    #define QUAD() (n = writeQuadDouble(out, n, P, UV, bright, false))

    V(0, x0, y0, z0, u0, v1); V(1, x0, y0, z1, u1, v1); V(2, x0, y1, z1, u1, v0); V(3, x0, y1, z0, u0, v0); QUAD();

    V(0, x1, y0, z1, u0, v1); V(1, x1, y0, z0, u1, v1); V(2, x1, y1, z0, u1, v0); V(3, x1, y1, z1, u0, v0); QUAD();

    V(0, x1, y0, z0, u0, v1); V(1, x0, y0, z0, u1, v1); V(2, x0, y1, z0, u1, v0); V(3, x1, y1, z0, u0, v0); QUAD();

    V(0, x0, y0, z1, u0, v1); V(1, x1, y0, z1, u1, v1); V(2, x1, y1, z1, u1, v0); V(3, x0, y1, z1, u0, v0); QUAD();

    int topWidth = cocoaWidth;
    if (age >= 2) topWidth--;
    u0 = TU(0.0f); u1 = TU((float)topWidth);
    v0 = TV(0.0f); v1 = TV((float)topWidth);

    V(0, x0, y1, z1, u0, v1); V(1, x1, y1, z1, u1, v1); V(2, x1, y1, z0, u1, v0); V(3, x0, y1, z0, u0, v0); QUAD();

    V(0, x0, y0, z0, u0, v0); V(1, x1, y0, z0, u1, v0); V(2, x1, y0, z1, u1, v1); V(3, x0, y0, z1, u0, v1); QUAD();

    u0 = TU(12.0f); u1 = TU(16.0f);
    v0 = TV(0.0f);  v1 = TV(4.0f);
    offX = 8; offZ = 0;
    switch (dir) {
        case 2:  offX = 8.0f;  offZ = 0.0f; break;
        case 0:  offX = 8.0f;  offZ = 12.0f; { float t = u0; u0 = u1; u1 = t; } break;
        case 3:  offX = 12.0f; offZ = 8.0f;  { float t = u0; u0 = u1; u1 = t; } break;
        case 1:  offX = 0.0f;  offZ = 8.0f; break;
    }
    x0 = gx + offX / 16.0f; x1 = gx + (offX + 4.0f) / 16.0f;
    y0 = y + 12.0f / 16.0f; y1 = y + 16.0f / 16.0f;
    z0 = gz + offZ / 16.0f; z1 = gz + (offZ + 4.0f) / 16.0f;
    if (dir == 2 || dir == 0) {
        V(0, x0, y0, z0, u1, v1); V(1, x0, y0, z1, u0, v1); V(2, x0, y1, z1, u0, v0); V(3, x0, y1, z0, u1, v0); QUAD();
    } else {
        V(0, x1, y0, z0, u0, v1); V(1, x0, y0, z0, u1, v1); V(2, x0, y1, z0, u1, v0); V(3, x1, y1, z0, u0, v0); QUAD();
    }
    #undef QUAD
    #undef V
    #undef TU
    #undef TV
    return n;
}

int emitRail(ChunkVertex* out, int n, int gx, int y, int gz, unsigned char id,
             unsigned char data, unsigned int bright) {
    int col, row; unsigned int tint;
    tileForBlock(id, data, 0, &col, &row, &tint);
    const float HT = UV_INSET(128.0f);
    const float u0 = col * TILE_UV + HT,       v0t = row * TILE_UV + HT;
    const float u1 = (col + 1) * TILE_UV - HT, v1t = (row + 1) * TILE_UV - HT;

    const int dir = railDir(id, data);

    const float CX[4] = { gx + 1.0f, gx + 1.0f, gx + 0.0f, gx + 0.0f };
    const float CZ[4] = { gz + 0.0f, gz + 1.0f, gz + 1.0f, gz + 0.0f };

    int rot;
    switch (dir) {
        case 1: case 2: case 3: case 7: rot = 1; break;
        case 8:                         rot = 2; break;
        case 9:                         rot = 3; break;
        default:                        rot = 0; break;
    }

    const bool lift03 = (dir == 2 || dir == 4);
    const bool lift12 = (dir == 3 || dir == 5);

    const float yb = (float)y + 0.0625f;
    float P[4][3];
    for (int k = 0; k < 4; k++) {
        const int c = (k + rot) & 3;
        P[k][0] = CX[c];
        P[k][2] = CZ[c];
        P[k][1] = yb + (((k == 0 || k == 3) && lift03) || ((k == 1 || k == 2) && lift12) ? 1.0f : 0.0f);
    }
    const float UV[4][2] = { {u1, v0t}, {u1, v1t}, {u0, v1t}, {u0, v0t} };

    return writeQuadDouble(out, n, P, UV, bright, false);
}

static inline bool isNoMipLayerId(unsigned char id) {

    return isCrossShaped(id)
        || id == BLOCK_FIRE || isLadder(id) || isRail(id) || id == BLOCK_BED || isTorch(id)
        || isPane(id) || isDoor(id) || isTrapdoor(id)
        || isCutoutCube(id) || id == BLOCK_CAKE
        || isVine(id) || isCocoa(id) || isWaterlily(id) || id == BLOCK_FLOWER_POT
        || id == BLOCK_CAULDRON || id == BLOCK_BREWING_STAND
        || Tile::tiles[id]->shape == SHAPE_REDSTONE || Tile::tiles[id]->shape == SHAPE_REDSTONE_BLOCK
        || Tile::tiles[id]->shape == SHAPE_PISTON;
}

static inline bool isLeafSolidBlock(unsigned char b) {
    return isLeaf(b) || isOpaque(b);
}

static inline bool isLeafWrappedAt(const unsigned char* lc, int cx, int cy, int cz, int idx) {
    if (cx < 1 || cx > 16 || cz < 1 || cz > 16 || cy < 1 || cy > 16) return false;
    return isLeafSolidBlock(lc[idx - 324]) && isLeafSolidBlock(lc[idx + 324]) &&
           isLeafSolidBlock(lc[idx - 1])   && isLeafSolidBlock(lc[idx + 1]) &&
           isLeafSolidBlock(lc[idx - 18])  && isLeafSolidBlock(lc[idx + 18]);
}

static inline bool isSpawnerWrappedAt(const unsigned char* lc, int cx, int cy, int cz, int idx) {
    if (cx < 1 || cx > 16 || cz < 1 || cz > 16 || cy < 1 || cy > 16) return false;
    static const int kSide[6] = { -324, 324, -1, 1, -18, 18 };
    for (int i = 0; i < 6; i++) {
        const unsigned char b = lc[idx + kSide[i]];
        if (b != BLOCK_MOB_SPAWNER && !isOpaque(b)) return false;
    }
    return true;
}

static inline bool isSolidRenderTile(const unsigned char* lc, int cx, int cy, int cz, int idx,
                                     unsigned char id, bool leavesOpaque, bool wrap) {
    if (isOpaque(id)) return true;
    if (isLeaf(id)) return leavesOpaque || (wrap && isLeafWrappedAt(lc, cx, cy, cz, idx));
    if (id == BLOCK_MOB_SPAWNER) return isSpawnerWrappedAt(lc, cx, cy, cz, idx);
    return false;
}

static inline bool plantOneSided(const World* w, unsigned char id, int gx, int y, int gz) {
    return isOneSidedPlant(id) &&
           !(id == BLOCK_TALLGRASS && worldData(w, gx, y, gz) == TG_DEAD_SHRUB);
}

bool sectionCannotEmit(const World* w, int ox, int oz, int si) {

    if (!worldReady(w, ox, oz)) return false;
    unsigned char id = 0;
    return blockSectionUniform(w, ox, si * SECTION_SY, oz, &id) && id == BLOCK_AIR;
}

int meshPass(const World* w, int ox, int oz, int y0, int y1, ChunkVertex* out, int layer, int cap, bool leavesOpaque, bool leavesCull, int* nLava, int* nPlant) {
    biomeTintBegin(w, ox, oz);
    int n = 0;
    bool sawLava = false, sawWater = false;
    bool sawPlant = false;

    unsigned char lc[18 * 18 * 18];
    unsigned char llc[18 * 18 * 18];
    {
        for (int dx = 0; dx < 18; dx++)
        for (int dz = 0; dz < 18; dz++)
            blockSpanGet(w, ox - 1 + dx, y0 - 1, oz - 1 + dz, 18, lc + (dx * 18 + dz) * 18);
        memset(llc, 0xFF, sizeof llc);
    }
    #define LCB(X, Y, Z) lc[((((X) - ox + 1) * 18 + ((Z) - oz + 1)) * 18) + ((Y) - y0 + 1)]
    #define LLB(X, Y, Z) lightLazy(w, lc, llc, \
        ((((X) - ox + 1) * 18 + ((Z) - oz + 1)) * 18) + ((Y) - y0 + 1), (X), (Y), (Z))

    for (int lx = 0; lx < CHUNK_SX; lx++)
    for (int lz = 0; lz < CHUNK_SZ; lz++)
    for (int y = y0; y < y1; y++) {
        int gx = ox + lx, gz = oz + lz;
        unsigned char id = (layer == 1) ? worldBlock(w, gx, y, gz) : LCB(gx, y, gz);

        if (layer == 1) {
            if (id == BLOCK_PORTAL) {
                if (out && n + 12 > cap) return -1;
                if (out) n = emitPortal(w, gx, y, gz, id, 0, out, n);
                else n += 12;
                continue;
            }
            if (id != BLOCK_ICE) {
                if (isWaterId(id)) sawWater = true;
                continue;
            }
        }
        else if (layer == 2) {
            if (!isLeaf(id)) continue;
        }
        else {
            if (id == BLOCK_AIR || isWaterId(id) || isLeaf(id) || id == BLOCK_PORTAL || id == BLOCK_ICE) continue;
            if (isLavaId(id)) {
                if (layer != 3) continue;
                sawLava = true;
                continue;
            }
        }

        if (layer == 0 && isOpaque(id)
            && isOpaque(LCB(gx - 1, y, gz)) && isOpaque(LCB(gx + 1, y, gz))
            && isOpaque(LCB(gx, y - 1, gz)) && isOpaque(LCB(gx, y + 1, gz))
            && isOpaque(LCB(gx, y, gz - 1)) && isOpaque(LCB(gx, y, gz + 1)))
            continue;

        {
            const int sh = Tile::tiles[id]->shape;
            if (sh == SHAPE_SIGN || sh == SHAPE_CHEST || sh == SHAPE_SKULL || sh == SHAPE_INVISIBLE) continue;
        }

        if (layer == 0 && isNoMipLayerId(id)) continue;

        if (layer == 3 && isStemTile(id)) {
            if (out && n + 36 > cap) return -1;
            if (out) n = emitMelonStem(w, out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)));
            else n += 36;
            continue;
        }

        if (layer == 3 && plantOneSided(w, id, gx, y, gz)) { sawPlant = true; continue; }
        if (layer == 3 && isRowsShaped(id)) {
            if (out && n + 48 > cap) return -1;
            if (out) emitCropRows(out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)));
            n += 48;
            continue;
        }

        if (layer == 3 && isCrossShaped(id)) {
            if (out && n + 24 > cap) return -1;
            if (out) emitCross(out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)), true, w);
            n += 24;
            continue;
        }

        if (layer == 3 && id == BLOCK_FIRE) {
            if (out && n + 60 > cap) return -1;
            n = emitFire(out, n, w, gx, y, gz, out ? lightKeyColor(LLB(gx, y, gz)) : 0);
            continue;
        }

        if (layer == 3 && isLadder(id)) {
            if (out && n + 12 > cap) return -1;
            if (out) n = emitLadder(out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)));
            else n += 12;
            continue;
        }

        if (layer == 3 && isVine(id)) {
            if (out && n + 60 > cap) return -1;
            if (out) n = emitVine(out, n, w, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)));
            else n += 60;
            continue;
        }

        if (layer == 3 && isCocoa(id)) {
            if (out && n + 96 > cap) return -1;
            if (out) n = emitCocoa(out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)));
            else n += 96;
            continue;
        }

        if (layer == 3 && isRail(id)) {
            if (out && n + 12 > cap) return -1;
            if (out) n = emitRail(out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)));
            else n += 12;
            continue;
        }

        if (layer == 3 && id == BLOCK_BED) {
            if (out && n + 36 > cap) return -1;
            if (out) n = emitBed(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            else n += 36;
            continue;
        }

        if (layer == 3 && (Tile::tiles[id]->shape == SHAPE_REDSTONE || Tile::tiles[id]->shape == SHAPE_REDSTONE_BLOCK ||
                           Tile::tiles[id]->shape == SHAPE_PISTON)) {
            if (isDynRedstone(id)) continue;
            if (out && n + REDSTONE_MAX_VERTS > cap) return -1;
            n = emitRedstone(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n,
                             out ? lightKeyColor(LLB(gx, y, gz)) : 0);
            continue;
        }

        if (layer == 3 && isTorch(id)) {
            if (out && n + 36 > cap) return -1;
            if (out) n = emitTorch(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            else n += 36;
            continue;
        }

        if (layer == 3 && isWaterlily(id)) {
            if (out && n + 12 > cap) return -1;
            if (out) n = emitWaterlily(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            else n += 12;
            continue;
        }

        if (layer == 0 && isCarpet(id)) {
            if (out && n + 36 > cap) return -1;
            if (out) n = emitCarpet(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            else n += 36;
            continue;
        }

        if (layer == 0 && (isSlab(id) || isStairs(id))) {
            if (out && n + 108 > cap) return -1;
            n = isSlab(id) ? emitSlab(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n)
                           : emitStairs(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 3 && isPane(id)) {

            if (out && n + 108 > cap) return -1;
            n = emitPane(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 0 && isFence(id)) {
            if (out && n + 324 > cap) return -1;
            n = emitFence(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 0 && isWall(id)) {
            if (out && n + WALL_VERTS > cap) return -1;
            n = emitWall(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 3 && isDoor(id)) {
            if (out && n + 36 > cap) return -1;
            n = emitDoor(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 3 && isTrapdoor(id)) {
            if (out && n + 36 > cap) return -1;
            n = emitTrapdoor(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 3 && id == BLOCK_CAKE) {
            if (out && n + 36 > cap) return -1;
            n = emitCake(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 3 && id == BLOCK_CAULDRON) {
            if (out && n + 108 > cap) return -1;
            n = emitCauldron(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n, lightKeyColor(LLB(gx, y, gz)));
            continue;
        }
        if (layer == 3 && id == BLOCK_BREWING_STAND) {
            if (out && n + 180 > cap) return -1;
            n = emitBrewingStand(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n, lightKeyColor(LLB(gx, y, gz)));
            continue;
        }

        if (layer == 3 && id == BLOCK_FLOWER_POT) {
            if (out && n + 204 > cap) return -1;
            n = emitFlowerPot(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n, lightKeyColor(LLB(gx, y, gz)));
            continue;
        }

        if (layer == 0 && Tile::tiles[id]->shape == SHAPE_ENCHANT_TABLE) {
            if (out && n + 36 > cap) return -1;
            if (out) n = emitEnchantTable(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n, true);
            else n += 36;
            continue;
        }
        if (layer == 0 && Tile::tiles[id]->shape == SHAPE_EGG) {
            if (out && n + 8 * 36 > cap) return -1;
            if (out) n = emitEgg(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            else n += 8 * 36;
            continue;
        }
        if (layer == 0 && Tile::tiles[id]->shape == SHAPE_PORTAL_FRAME) {
            if (out && n + 72 > cap) return -1;
            if (out) n = emitPortalFrame(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n, true);
            else n += 72;
            continue;
        }
        if (layer == 0 && Tile::tiles[id]->shape == SHAPE_ANVIL) {
            if (out && n + 4 * 36 > cap) return -1;
            if (out) n = emitAnvil(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n, true);
            else n += 4 * 36;
            continue;
        }

        if (layer == 0 && isFenceGate(id)) {
            if (out && n + FENCE_GATE_VERTS > cap) return -1;
            n = emitFenceGate(w, gx, y, gz, id, worldData(w, gx, y, gz), out, n);
            continue;
        }

        if (layer == 3 && id == BLOCK_GRASS && LCB(gx, y + 1, gz) != BLOCK_TOPSNOW) {
            if (out && n + 24 > cap) return -1;
            static const int gtri[6] = { 0, 1, 2, 2, 3, 0 };
            const unsigned int GRASS_TINT = biomeTint(w, BLOCK_GRASS, 0, F_TOP, gx, gz, 0);
            const float ou0 = 6 * TILE_UV, ov0 = 2 * TILE_UV;

            const float TE = UV_INSET(128.0f), TILE_INNER = TILE_UV - 2.0f * TE;
            for (int f = 0; f < 6; f++) {
                if (f == F_TOP || f == F_DOWN) continue;
                int nx = gx + kFaceNeighbor[f][0];
                int ny = y  + kFaceNeighbor[f][1];
                int nz = gz + kFaceNeighbor[f][2];
                if (isOpaque(LCB(nx, ny, nz))) continue;
                if (!out) { n += 6; continue; }
                int col, row; unsigned int tint;
                tileForBlock(id, worldData(w, gx, y, gz), f, &col, &row, &tint);
                unsigned int cc[2][2];
                faceCornerColors(w, lc, llc,
                                 ((((nx - ox + 1) * 18 + (nz - oz + 1)) * 18) + (ny - y0 + 1)),
                                 nx, ny, nz, f, id, tint, g_faceShade[f], cc);
                const int ca = f >> 1, ca1 = (ca + 1) % 3, ca2 = (ca + 2) % 3;
                for (int t = 0; t < 6; t++) {
                    int k = gtri[t];
                    const signed char* c = kFaceCorner[f][k];
                    out[n + t].u = ou0 + (TE + kFaceUV[f][k][0] * TILE_INNER);
                    out[n + t].v = ov0 + (TE + kFaceUV[f][k][1] * TILE_INNER);
                    out[n + t].color = mulColor(cc[c[ca1]][c[ca2]], GRASS_TINT);
                    out[n + t].x = (float)(gx + c[0]);
                    out[n + t].y = (c[1] == 1) ? ((float)y + 1.0f) : (float)(y + c[1]);
                    out[n + t].z = (float)(gz + c[2]);
                }
                n += 6;
            }
            continue;
        }

        bool noMipCube = isCutoutCube(id);

        if (layer == 3 && !noMipCube) continue;

        bool leaf = isLeaf(id);
        int cx = lx + 1, cy = y - y0 + 1, cz = lz + 1;
        int base = (cx * 18 + cz) * 18 + cy;
        bool idWrapped = leaf && !leavesOpaque && !leavesCull && isLeafWrappedAt(lc, cx, cy, cz, base);

        if (out && n + 36 > cap) return -1;

        int blockData = -1;

        for (int f = 0; f < 6; f++) {

            int nx = gx + kFaceNeighbor[f][0];
            int ny = y  + kFaceNeighbor[f][1];
            int nz = gz + kFaceNeighbor[f][2];
            int ncx = cx + kFaceNeighbor[f][0];
            int ncy = cy + kFaceNeighbor[f][1];
            int ncz = cz + kFaceNeighbor[f][2];
            int nbi = (ncx * 18 + ncz) * 18 + ncy;
            unsigned char nb = lc[nbi];

            bool hide = isSolidRenderTile(lc, ncx, ncy, ncz, nbi, nb, leavesOpaque, !leavesCull);
            if (id == BLOCK_TOPSNOW && blockData < 0) blockData = worldData(w, gx, y, gz);
            if (id == BLOCK_TOPSNOW && f == F_TOP) hide = false;
            if (nb == BLOCK_TOPSNOW && f == F_TOP) hide = true;

            bool leafLeafCull = false;
            if (leaf && isLeaf(nb)) {
                if (!idWrapped && !hide) {
                    leafLeafCull = (leavesOpaque || leavesCull);
                }
            }

            if (hide || leafLeafCull ||
                (id == BLOCK_TOPSNOW && nb == BLOCK_TOPSNOW && !(blockData & 7)) ||
                (id == BLOCK_CACTUS && nb == BLOCK_CACTUS) ||
                (id == BLOCK_GLASS && nb == BLOCK_GLASS) ||
                (id == BLOCK_ICE && nb == BLOCK_ICE)) continue;

            if (out) {
                int col, row; unsigned int tint;
                if (blockData < 0) blockData = worldData(w, gx, y, gz);
                tileForBlock(id, (unsigned char)blockData, f, &col, &row, &tint);
                tint = biomeTint(w, id, (unsigned char)blockData, f, gx, gz, tint);
                if (id == BLOCK_GRASS && LCB(gx, y + 1, gz) == BLOCK_TOPSNOW) {
                    if (f != F_TOP && f != F_DOWN) { col = 4; row = 4; tint = 0xFFFFFFFFu; }
                }

                if (layer == 2 && (leavesOpaque || idWrapped)) col += 1;
                float u0 = col * TILE_UV, v0 = row * TILE_UV;

                unsigned int cc[2][2];
                faceCornerColors(w, lc, llc,
                                 ((((nx - ox + 1) * 18 + (nz - oz + 1)) * 18) + (ny - y0 + 1)),
                                 nx, ny, nz, f, id, tint, g_faceShade[f], cc);
                const int ca = f >> 1, ca1 = (ca + 1) % 3, ca2 = (ca + 2) % 3;

                float th = (id == BLOCK_TOPSNOW) ? 0.125f * (1 + (blockData & 7))
                         : (id == BLOCK_FARMLAND) ? 0.9375f
                         : 1.0f;

                float ix = 0.0f, iz = 0.0f;
                if (id == BLOCK_CACTUS) {
                    if (f == F_LEFT)         ix =  0.0625f;
                    else if (f == F_RIGHT)   ix = -0.0625f;
                    else if (f == F_BACK)    iz =  0.0625f;
                    else if (f == F_FORWARD) iz = -0.0625f;
                }

                static const int tri[6] = { 0, 1, 2, 2, 3, 0 };

                int fr = pillarFaceRotation(id, (unsigned char)blockData, f);
                if (fr == 0) fr = faceRotation(rotFaceMask(id), f, gx, y, gz);
                for (int t = 0; t < 6; t++) {
                    int k = tri[t];
                    const signed char* c = kFaceCorner[f][k];
                    float uv_u = kFaceUV[f][k][0];
                    float uv_v = kFaceUV[f][k][1];

                    if (id == BLOCK_TOPSNOW && f != F_TOP && f != F_DOWN) {
                        if (uv_v == 0) uv_v = 1.0f - th;
                    }

                    if (fr) applyFaceRot(fr, f, &uv_u, &uv_v);

                    float bx = (float)(gx + c[0]) + ix + seamOff(c[0]);
                    float by = ((c[1] == 1) ? ((float)y + th) : (float)(y + c[1])) + seamOff(c[1]);
                    float bz = (float)(gz + c[2]) + iz + seamOff(c[2]);

                    const float TE = UV_INSET(128.0f);
                    out[n + t].u = u0 + (TE + uv_u * (TILE_UV - 2.0f * TE));
                    out[n + t].v = v0 + (TE + uv_v * (TILE_UV - 2.0f * TE));
                    out[n + t].color = cc[c[ca1]][c[ca2]];

                    out[n + t].x = bx;
                    out[n + t].y = by;
                    out[n + t].z = bz;
                }
            }
            n += 6;
        }
    }

    if (nPlant) *nPlant = n;
    if (sawPlant) {
        for (int lx = 0; lx < CHUNK_SX; lx++)
        for (int lz = 0; lz < CHUNK_SZ; lz++)
        for (int y = y0; y < y1; y++) {
            int gx = ox + lx, gz = oz + lz;
            unsigned char id = worldBlock(w, gx, y, gz);
            if (!plantOneSided(w, id, gx, y, gz)) continue;
            const int nv = isRowsShaped(id) ? 24 : 12;
            if (out && n + nv > cap) return -1;
            if (!out) { n += nv; continue; }
            n = isRowsShaped(id)
                ? emitCropRows(out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)), false)
                : emitCross(out, n, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(LLB(gx, y, gz)), true, w, false);
        }
    }
    if (sawWater) {
        for (int lx = 0; lx < CHUNK_SX; lx++)
        for (int lz = 0; lz < CHUNK_SZ; lz++)
        for (int y = y0; y < y1; y++) {
            int gx = ox + lx, gz = oz + lz;
            unsigned char id = worldBlock(w, gx, y, gz);
            if (!isWaterId(id)) continue;
            if (out && n + 36 > cap) return -1;
            n = emitLiquid(w, gx, y, gz, id, out, n);
        }
    }

    if (nLava) *nLava = n;
    if (sawLava) {
        for (int lx = 0; lx < CHUNK_SX; lx++)
        for (int lz = 0; lz < CHUNK_SZ; lz++)
        for (int y = y0; y < y1; y++) {
            int gx = ox + lx, gz = oz + lz;
            unsigned char id = worldBlock(w, gx, y, gz);
            if (!isLavaId(id)) continue;
            if (out && n + 36 > cap) return -1;
            n = emitLiquid(w, gx, y, gz, id, out, n);
        }
    }
    #undef LCB
    #undef LLB
    return n;
}

#if MESH_RESERVE_CHECK

int g_sinkReserved[4] = { -1, -1, -1, -1 };
int g_sinkStart[4]    = { 0, 0, 0, 0 };
unsigned int g_sinkOverruns = 0;
#endif

static inline int ccLight(const World* w, const unsigned char* lc, unsigned char* llc,
                          int i, int ox, int y0, int oz) {
    const int v = llc[i];
    if (v != 0xFF) return v;
    const int dx = i / 324, r = i - dx * 324, dz = r / 18, dy = r - dz * 18;
    return lightLazy(w, lc, llc, i, ox - 1 + dx, y0 - 1 + dy, oz - 1 + dz);
}

static unsigned char s_ccShade[256], s_ccTrans[256];

static unsigned char s_ccShadeOpenLeaf[256];
static bool s_ccBuilt = false;
static void ccTablesBuild() {
    for (int i = 0; i < 256; i++) {
        s_ccShade[i] = aoShadeOf((unsigned char)i);
        s_ccShadeOpenLeaf[i] = isLeaf((unsigned char)i) ? 255 : s_ccShade[i];
        s_ccTrans[i] = !Tile::tiles[i]->blocksLight;
    }
    s_ccBuilt = true;
}
static inline void cubeFaceLight(const World* w, const unsigned char* lc, unsigned char* llc,
                                 int nbi, int f, int ox, int y0, int oz, const unsigned char* shade,
                                 unsigned char br[2][2], unsigned char ao[2][2]) {
    static const int kAxisStride[3] = { 18 * 18, 1, 18 };
    const int a  = f >> 1;
    const int s1 = kAxisStride[(a + 1) % 3], s2 = kAxisStride[(a + 2) % 3];
    const int mid = ccLight(w, lc, llc, nbi, ox, y0, oz);
    if (!g_smoothLighting) {
        br[0][0] = br[0][1] = br[1][0] = br[1][1] = mid;
        ao[0][0] = ao[0][1] = ao[1][0] = ao[1][1] = 255;
        return;
    }
    const int midShade = shade[lc[nbi]];
    int ei[2], eb1[2], eb2[2], ea1[2], ea2[2];
    bool et1[2], et2[2];
    for (int i = 0; i < 2; i++) {
        const int e = nbi + (i ? s1 : -s1);
        ei[i] = e;
        eb1[i] = ccLight(w, lc, llc, e, ox, y0, oz);
        ea1[i] = shade[lc[e]];
        et1[i] = s_ccTrans[lc[e]];
    }
    for (int j = 0; j < 2; j++) {
        const int e = nbi + (j ? s2 : -s2);
        eb2[j] = ccLight(w, lc, llc, e, ox, y0, oz);
        ea2[j] = shade[lc[e]];
        et2[j] = s_ccTrans[lc[e]];
    }
    for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
        const int b1 = eb1[i], b2 = eb2[j];
        int bc = (a == 2) ? b1 : b2;
        int bcShade = (a == 2) ? ea1[i] : ea2[j];
        if (et1[i] || et2[j]) {
            const int d = ei[i] + (j ? s2 : -s2);
            bc = ccLight(w, lc, llc, d, ox, y0, oz);
            bcShade = shade[lc[d]];
        }
        const int e1 = b1 ? b1 : mid, e2 = b2 ? b2 : mid, ec = bc ? bc : mid;
        br[i][j] = (unsigned char)lightKeyAvg4(mid, e1, e2, ec);
        ao[i][j] = (unsigned char)((midShade + ea1[i] + ea2[j] + bcShade + 2) >> 2);
    }
}

int meshSectionSink(const World* w, int ox, int oz, int y0, int y1,
                    MeshSink* skp, int* nLava, bool leavesOpaque, bool leavesCull, int* nPlant) {
    biomeTintBegin(w, ox, oz);
    MeshSink& sk = *skp;

    int& no = sk.n[0]; int& nw = sk.n[1]; int& nn = sk.n[3];
    bool sawLava = false, sawWater = false;
    bool sawPlant = false;

    unsigned char lc[18 * 18 * 18];
    unsigned char llc[18 * 18 * 18];
    if (!s_ccBuilt) ccTablesBuild();

    profBegin(PROF_MGATHER);
    int li = 0;
    for (int dx = 0; dx < 18; dx++)
    for (int dz = 0; dz < 18; dz++, li += 18)
        blockSpanGet(w, ox - 1 + dx, y0 - 1, oz - 1 + dz, 18, lc + li);
    memset(llc, 0xFF, sizeof llc);
    profEnd(PROF_MGATHER);

    int pfBlocks = 0, pfCube = 0, pfFaces = 0;

#if PROF && MESH_PROBES
    unsigned int mpAcc[PMS_N] = {};
    unsigned int mpPrev = 0; int mpKind = -1;
    #define MP_BLOCK(kind) do { const unsigned int mpNow = profNow(); \
        if (mpKind >= 0) { mpAcc[mpKind] += mpNow - mpPrev; } \
        mpPrev = mpNow; mpKind = (kind); } while (0)
    #define MP_T0() const unsigned int mpT0 = profNow()
    #define MP_ADD(part) mpAcc[part] += profNow() - mpT0
#else
    #define MP_BLOCK(kind) do {} while (0)
    #define MP_T0() do {} while (0)
    #define MP_ADD(part) do {} while (0)
#endif
    #define LCB(X, Y, Z) lc[((((X) - ox + 1) * 18 + ((Z) - oz + 1)) * 18) + ((Y) - y0 + 1)]
    #define LLB(X, Y, Z) lightLazy(w, lc, llc, \
        ((((X) - ox + 1) * 18 + ((Z) - oz + 1)) * 18) + ((Y) - y0 + 1), (X), (Y), (Z))

    static const int kFaceStride[6] = { -324, 324, -1, 1, -18, 18 };

    const float TE = UV_INSET(128.0f), TILE_INNER = TILE_UV - 2.0f * TE;

    for (int lx = 0; lx < CHUNK_SX; lx++)
    for (int lz = 0; lz < CHUNK_SZ; lz++)
    for (int y = y0; y < y1; y++) {
        int gx = ox + lx, gz = oz + lz;
        int base = (((lx + 1) * 18 + (lz + 1)) * 18) + (y - y0 + 1);
        unsigned char id = lc[base];
        if (id == BLOCK_AIR) continue;

        if (isOpaque(id)
            && isOpaque(lc[base + kFaceStride[0]]) && isOpaque(lc[base + kFaceStride[1]])
            && isOpaque(lc[base + kFaceStride[2]]) && isOpaque(lc[base + kFaceStride[3]])
            && isOpaque(lc[base + kFaceStride[4]]) && isOpaque(lc[base + kFaceStride[5]]))
            continue;
        pfBlocks++;
        MP_BLOCK(PMS_SHAPE);

        switch (Tile::tiles[id]->shape) {

            case SHAPE_SIGN: case SHAPE_CHEST: case SHAPE_SKULL: case SHAPE_INVISIBLE:
                continue;

            case SHAPE_LIQUID:

                if (isLavaId(id)) { sawLava = true; continue; }

                sawWater = true;
                continue;

            case SHAPE_PORTAL:
                if (!sinkReserve(&sk, 1, 12)) return -1;
                nw = emitPortal(w, gx, y, gz, id, 0, sk.buf[1], nw);
                continue;

            case SHAPE_MELON_STEM:
                if (!sinkReserve(&sk, 3, 36)) return -1;
                nn = emitMelonStem(w, sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_WHEAT:
                if (plantOneSided(w, id, gx, y, gz)) { sawPlant = true; continue; }
                if (!sinkReserve(&sk, 3, 48)) return -1;
                nn = emitCropRows(sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_CROSS: case SHAPE_REEDS:
                if (plantOneSided(w, id, gx, y, gz)) { sawPlant = true; continue; }
                if (!sinkReserve(&sk, 3, 24)) return -1;
                emitCross(sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)), true, w);
                nn += 24;
                continue;

            case SHAPE_FIRE:
                if (!sinkReserve(&sk, 3, 60)) return -1;
                nn = emitFire(sk.buf[3], nn, w, gx, y, gz, lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_LADDER:
                if (!sinkReserve(&sk, 3, 12)) return -1;
                nn = emitLadder(sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_VINE:
                if (!sinkReserve(&sk, 3, 60)) return -1;
                nn = emitVine(sk.buf[3], nn, w, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_COCOA:
                if (!sinkReserve(&sk, 3, 96)) return -1;
                nn = emitCocoa(sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_RAIL:
                if (!sinkReserve(&sk, 3, 12)) return -1;
                nn = emitRail(sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_BED:
                if (!sinkReserve(&sk, 3, 36)) return -1;
                nn = emitBed(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn);
                continue;

            case SHAPE_REDSTONE: case SHAPE_REDSTONE_BLOCK: case SHAPE_PISTON:
                if (isDynRedstone(id)) continue;
                if (!sinkReserve(&sk, 3, REDSTONE_MAX_VERTS)) return -1;
                nn = emitRedstone(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn,
                                  lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_TORCH:
                if (!sinkReserve(&sk, 3, 36)) return -1;
                nn = emitTorch(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn);
                continue;

            case SHAPE_WATERLILY:
                if (!sinkReserve(&sk, 3, 12)) return -1;
                nn = emitWaterlily(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn);
                continue;

            case SHAPE_CARPET:
                if (!sinkReserve(&sk, 0, 36)) return -1;
                no = emitCarpet(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no);
                continue;

            case SHAPE_SLAB: case SHAPE_STAIRS:
                if (!sinkReserve(&sk, 0, 108)) return -1;
                no = isSlab(id) ? emitSlab(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no)
                                : emitStairs(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no);
                continue;

            case SHAPE_PANE:
                if (!sinkReserve(&sk, 3, 204)) return -1;
                nn = emitPane(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn);
                continue;

            case SHAPE_FENCE:
                if (!sinkReserve(&sk, 0, 324)) return -1;
                no = emitFence(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no);
                continue;

            case SHAPE_WALL:
                if (!sinkReserve(&sk, 0, WALL_VERTS)) return -1;
                no = emitWall(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no);
                continue;

            case SHAPE_DOOR:
                if (!sinkReserve(&sk, 3, 36)) return -1;
                nn = emitDoor(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn);
                continue;

            case SHAPE_TRAPDOOR:
                if (!sinkReserve(&sk, 3, 36)) return -1;
                nn = emitTrapdoor(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn);
                continue;

            case SHAPE_CAKE:
                if (!sinkReserve(&sk, 3, 36)) return -1;
                nn = emitCake(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn);
                continue;

            case SHAPE_FLOWER_POT:
                if (!sinkReserve(&sk, 3, 204)) return -1;
                nn = emitFlowerPot(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn,
                                   lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_CAULDRON:
                if (!sinkReserve(&sk, 3, 108)) return -1;
                nn = emitCauldron(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn,
                                  lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_ENCHANT_TABLE:
                if (!sinkReserve(&sk, 0, 36)) return -1;
                no = emitEnchantTable(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no, true);
                continue;

            case SHAPE_EGG:
                if (!sinkReserve(&sk, 0, 8 * 36)) return -1;
                no = emitEgg(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no);
                continue;

            case SHAPE_PORTAL_FRAME:
                if (!sinkReserve(&sk, 0, 72)) return -1;
                no = emitPortalFrame(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no, true);
                continue;

            case SHAPE_ANVIL:
                if (!sinkReserve(&sk, 0, 4 * 36)) return -1;
                no = emitAnvil(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no, true);
                continue;

            case SHAPE_BREWING_STAND:
                if (!sinkReserve(&sk, 3, 180)) return -1;
                nn = emitBrewingStand(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[3], nn,
                                      lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz)));
                continue;

            case SHAPE_FENCEGATE:
                if (!sinkReserve(&sk, 0, FENCE_GATE_VERTS)) return -1;
                no = emitFenceGate(w, gx, y, gz, id, worldData(w, gx, y, gz), sk.buf[0], no);
                continue;
        }

        pfCube++;
#if PROF && MESH_PROBES
        mpKind = PMS_CUBE;
#endif
        bool leaf = isLeaf(id);
        int cx = lx + 1, cy = y - y0 + 1, cz = lz + 1;
        bool idWrapped = leaf && !leavesOpaque && !leavesCull && isLeafWrappedAt(lc, cx, cy, cz, base);
        bool leafTransparent = leaf && !leavesOpaque;
        bool leafOpaqueDst = leaf && !leafTransparent;

        const bool caged = id == BLOCK_MOB_SPAWNER && isSpawnerWrappedAt(lc, cx, cy, cz, base);
        bool noMip = (isCutoutCube(id) && !caged) || leafTransparent;

        int layer = (id == BLOCK_ICE) ? 1 : leafOpaqueDst ? 2 : noMip ? 3 : 0;

        bool grassSide = (id == BLOCK_GRASS) && (lc[base + 1] != BLOCK_TOPSNOW);

        if (grassSide && !sinkReserve(&sk, 3, 24)) return -1;

        if (!sinkReserve(&sk, layer, 36)) return -1;
        ChunkVertex* dst = sk.buf[layer];
        int nd = sk.n[layer];
        ChunkVertex* ovl = sk.buf[3];
        int nOvl = sk.n[3];

        unsigned char blockData = worldData(w, gx, y, gz);

        for (int f = 0; f < 6; f++) {
            int nbi = base + kFaceStride[f];
            unsigned char nb = lc[nbi];
            int ncx = cx + kFaceNeighbor[f][0];
            int ncy = cy + kFaceNeighbor[f][1];
            int ncz = cz + kFaceNeighbor[f][2];

            bool hide = isSolidRenderTile(lc, ncx, ncy, ncz, nbi, nb, leavesOpaque, !leavesCull);
            if (id == BLOCK_TOPSNOW && f == F_TOP) hide = false;
            if (nb == BLOCK_TOPSNOW && f == F_TOP) hide = true;

            bool leafLeafCull = false;
            if (leaf && isLeaf(nb)) {
                if (!idWrapped && !hide) {
                    leafLeafCull = (leavesOpaque || leavesCull);
                }
            }

            if (hide || leafLeafCull ||
                (id == BLOCK_TOPSNOW && nb == BLOCK_TOPSNOW && !(blockData & 7)) ||
                (id == BLOCK_CACTUS && nb == BLOCK_CACTUS) ||
                (id == BLOCK_GLASS && nb == BLOCK_GLASS) ||
                (id == BLOCK_ICE && nb == BLOCK_ICE)) continue;

            int col, row; unsigned int tint;
            {
            MP_T0();
            tileForBlock(id, blockData, f, &col, &row, &tint);
            tint = biomeTint(w, id, blockData, f, gx, gz, tint);
            if (id == BLOCK_GRASS && lc[base + 1] == BLOCK_TOPSNOW) {
                if (f != F_TOP && f != F_DOWN) { col = 4; row = 4; tint = 0xFFFFFFFFu; }
            }
            MP_ADD(PMS_TEX);
            }

            if (leafOpaqueDst || (leaf && idWrapped)) col += 1;
            float u0 = col * TILE_UV, v0 = row * TILE_UV;

            unsigned int cc[2][2];
            {
            MP_T0();
            {
                unsigned char sm[2][2], ao[2][2];

                const bool openLeaf = !leaf && leavesCull && !leavesOpaque && (isLog(id) || isLeaf(nb));
                cubeFaceLight(w, lc, llc, nbi, f, ox, y0, oz, openLeaf ? s_ccShadeOpenLeaf : s_ccShade, sm, ao);
                faceCornerColorsOf(sm, ao, id, tint, g_faceShade[f], cc);
            }
            MP_ADD(PMS_LIGHT);
            }
            const int ca = f >> 1, ca1 = (ca + 1) % 3, ca2 = (ca + 2) % 3;

            float th = (id == BLOCK_TOPSNOW) ? 0.125f * (1 + (blockData & 7))
                     : (id == BLOCK_FARMLAND) ? 0.9375f
                     : 1.0f;
            float ix = 0.0f, iz = 0.0f;
            if (id == BLOCK_CACTUS) {
                if (f == F_LEFT)         ix =  0.0625f;
                else if (f == F_RIGHT)   ix = -0.0625f;
                else if (f == F_BACK)    iz =  0.0625f;
                else if (f == F_FORWARD) iz = -0.0625f;
            }

            static const int tri[6] = { 0, 1, 2, 2, 3, 0 };

            float cTE = TE, cInner = TILE_INNER;

            int fr = pillarFaceRotation(id, (unsigned char)blockData, f);
            if (fr == 0) fr = faceRotation(rotFaceMask(id), f, gx, y, gz);

            MP_T0();
            ChunkVertex corner[4];
            for (int k = 0; k < 4; k++) {
                const signed char* c = kFaceCorner[f][k];
                float uv_u = kFaceUV[f][k][0];
                float uv_v = kFaceUV[f][k][1];
                if (id == BLOCK_TOPSNOW && f != F_TOP && f != F_DOWN) {
                    if (uv_v == 0) uv_v = 1.0f - th;
                }
                if (fr) applyFaceRot(fr, f, &uv_u, &uv_v);
                float bx = (float)(gx + c[0]) + ix + seamOff(c[0]);
                float by = ((c[1] == 1) ? ((float)y + th) : (float)(y + c[1])) + seamOff(c[1]);
                float bz = (float)(gz + c[2]) + iz + seamOff(c[2]);
                corner[k].u = u0 + (cTE + uv_u * cInner);
                corner[k].v = v0 + (cTE + uv_v * cInner);
                corner[k].color = cc[c[ca1]][c[ca2]];
                corner[k].x = bx;
                corner[k].y = by;
                corner[k].z = bz;
            }
            for (int t = 0; t < 6; t++) dst[nd + t] = corner[tri[t]];
            MP_ADD(PMS_VTX);

            if (grassSide && f != F_TOP && f != F_DOWN) {
                const unsigned int GRASS_TINT = biomeTint(w, BLOCK_GRASS, 0, F_TOP, gx, gz, 0);
                float ou0 = 6 * TILE_UV, ov0 = 2 * TILE_UV;
                for (int t = 0; t < 6; t++) {
                    int k = tri[t];
                    const signed char* c = kFaceCorner[f][k];
                    ovl[nOvl + t].u = ou0 + (cTE + kFaceUV[f][k][0] * cInner);
                    ovl[nOvl + t].v = ov0 + (cTE + kFaceUV[f][k][1] * cInner);
                    ovl[nOvl + t].color = mulColor(cc[c[ca1]][c[ca2]], GRASS_TINT);
                    ovl[nOvl + t].x = dst[nd + t].x;
                    ovl[nOvl + t].y = dst[nd + t].y;
                    ovl[nOvl + t].z = dst[nd + t].z;
                }
                nOvl += 6;
            }
            nd += 6;
            pfFaces++;
        }
        sk.n[layer] = nd;
        if (grassSide) sk.n[3] = nOvl;
    }

    const int nPlantStart = sinkCount(&sk, 3);
    if (sawPlant) {
        for (int lx = 0; lx < CHUNK_SX; lx++)
        for (int lz = 0; lz < CHUNK_SZ; lz++)
        for (int y = y0; y < y1; y++) {
            const int base = (((lx + 1) * 18 + (lz + 1)) * 18) + (y - y0 + 1);
            const unsigned char id = lc[base];
            const int gx = ox + lx, gz = oz + lz;
            if (!plantOneSided(w, id, gx, y, gz)) continue;
            const unsigned int br = lightKeyColor(lightLazy(w, lc, llc, base, gx, y, gz));
            if (isRowsShaped(id)) {
                if (!sinkReserve(&sk, 3, 24)) return -1;
                nn = emitCropRows(sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), br, false);
            } else {
                if (!sinkReserve(&sk, 3, 12)) return -1;
                nn = emitCross(sk.buf[3], nn, gx, y, gz, id, worldData(w, gx, y, gz), br, true, w, false);
            }
        }
    }
    MP_BLOCK(PMS_TAIL);
    if (sawWater) {
        for (int lx = 0; lx < CHUNK_SX; lx++)
        for (int lz = 0; lz < CHUNK_SZ; lz++)
        for (int y = y0; y < y1; y++) {
            unsigned char id = lc[(((lx + 1) * 18 + (lz + 1)) * 18) + (y - y0 + 1)];
            if (!isWaterId(id)) continue;
            if (!sinkReserve(&sk, 1, 36)) return -1;
            nw = emitLiquid(w, ox + lx, y, oz + lz, id, sk.buf[1], nw);
        }
    }
    int nLavaStart = sinkCount(&sk, 3);
    if (sawLava) {
        for (int lx = 0; lx < CHUNK_SX; lx++)
        for (int lz = 0; lz < CHUNK_SZ; lz++)
        for (int y = y0; y < y1; y++) {
            unsigned char id = lc[(((lx + 1) * 18 + (lz + 1)) * 18) + (y - y0 + 1)];
            if (!isLavaId(id)) continue;
            if (!sinkReserve(&sk, 3, 36)) return -1;
            nn = emitLiquid(w, ox + lx, y, oz + lz, id, sk.buf[3], nn);
        }
    }
    #undef LCB
    #undef LLB

    for (int L = 0; L < 4; L++) sinkCheckPrev(&sk, L);
    if (sk.flush)
        for (int L = 0; L < 4; L++)
            if (sk.n[L] && !sk.flush(&sk, L)) return -1;
    *nLava = nLavaStart;
    if (nPlant) *nPlant = nPlantStart;
#if PROF && MESH_PROBES
    MP_BLOCK(-1);
    for (int k = 0; k < PMS_N; k++) profMeshPart(k, mpAcc[k]);
#endif
    #undef MP_BLOCK
    #undef MP_T0
    #undef MP_ADD
    profAdd(PROFC_MBLOCKS, pfBlocks);
    profAdd(PROFC_MCUBE, pfCube);
    profAdd(PROFC_MFACES, pfFaces);
    return 0;
}

int meshSection(const World* w, int ox, int oz, int y0, int y1,
                ChunkVertex* out0, ChunkVertex* out1, ChunkVertex* out2, ChunkVertex* out3,
                int cap0, int cap1, int cap2, int cap3, int* n0, int* n1, int* n2, int* n3,
                int* nLava, bool leavesOpaque, bool leavesCull, int* nPlant) {
    MeshSink sk;
    sk.buf[0] = out0; sk.buf[1] = out1; sk.buf[2] = out2; sk.buf[3] = out3;
    sk.cap[0] = cap0; sk.cap[1] = cap1; sk.cap[2] = cap2; sk.cap[3] = cap3;
    for (int L = 0; L < 4; L++) { sk.n[L] = 0; sk.total[L] = 0; }
    sk.flush = 0; sk.ctx = 0;
    int rc = meshSectionSink(w, ox, oz, y0, y1, &sk, nLava, leavesOpaque, leavesCull, nPlant);
    *n0 = sinkCount(&sk, 0); *n1 = sinkCount(&sk, 1);
    *n2 = sinkCount(&sk, 2); *n3 = sinkCount(&sk, 3);
    return rc;
}

static_assert(MESH_BLOCK_SHAPE_MAX >= 324 && MESH_BLOCK_SHAPE_MAX >= FENCE_GATE_VERTS && MESH_BLOCK_SHAPE_MAX >= 8 * 36,
              "meshBlockShape's buffer holds the biggest emitter (the fence)");
static int blockShape(const World* w, int x, int y, int z, ChunkVertex* out) {
    const unsigned char id = worldBlock(w, x, y, z);
    const unsigned char d = worldData(w, x, y, z);
    const unsigned int br = 0xFFFFFFFFu;
    switch (Tile::tiles[id]->shape) {
        case SHAPE_MELON_STEM:    return emitMelonStem(w, out, 0, x, y, z, id, d, br);
        case SHAPE_WHEAT:         return emitCropRows(out, 0, x, y, z, id, d, br, true);
        case SHAPE_CROSS: case SHAPE_REEDS:
                                  return emitCross(out, 0, x, y, z, id, d, br, true, w);
        case SHAPE_FIRE:          return emitFire(out, 0, w, x, y, z, br);
        case SHAPE_LADDER:        return emitLadder(out, 0, x, y, z, id, d, br);
        case SHAPE_VINE:          return emitVine(out, 0, w, x, y, z, id, d, br);
        case SHAPE_COCOA:         return emitCocoa(out, 0, x, y, z, id, d, br);
        case SHAPE_RAIL:          return emitRail(out, 0, x, y, z, id, d, br);
        case SHAPE_BED:           return emitBed(w, x, y, z, id, d, out, 0);
        case SHAPE_REDSTONE: case SHAPE_REDSTONE_BLOCK: case SHAPE_PISTON:
            if (isDynRedstone(id)) return -1;
            return emitRedstone(w, x, y, z, id, d, out, 0, br);
        case SHAPE_TORCH:         return emitTorch(w, x, y, z, id, d, out, 0);
        case SHAPE_WATERLILY:     return emitWaterlily(w, x, y, z, id, d, out, 0);
        case SHAPE_CARPET:        return emitCarpet(w, x, y, z, id, d, out, 0);
        case SHAPE_SLAB: case SHAPE_STAIRS:
            return isSlab(id) ? emitSlab(w, x, y, z, id, d, out, 0) : emitStairs(w, x, y, z, id, d, out, 0);
        case SHAPE_PANE:          return emitPane(w, x, y, z, id, d, out, 0);
        case SHAPE_FENCE:         return emitFence(w, x, y, z, id, d, out, 0);
        case SHAPE_WALL:          return emitWall(w, x, y, z, id, d, out, 0);
        case SHAPE_DOOR:          return emitDoor(w, x, y, z, id, d, out, 0);
        case SHAPE_TRAPDOOR:      return emitTrapdoor(w, x, y, z, id, d, out, 0);
        case SHAPE_CAKE:          return emitCake(w, x, y, z, id, d, out, 0);
        case SHAPE_FLOWER_POT:    return emitFlowerPot(w, x, y, z, id, d, out, 0, br);
        case SHAPE_CAULDRON:      return emitCauldron(w, x, y, z, id, d, out, 0, br);
        case SHAPE_ENCHANT_TABLE: return emitEnchantTable(w, x, y, z, id, d, out, 0, true);
        case SHAPE_EGG:           return emitEgg(w, x, y, z, id, d, out, 0);
        case SHAPE_PORTAL_FRAME:  return emitPortalFrame(w, x, y, z, id, d, out, 0, true);
        case SHAPE_ANVIL:         return emitAnvil(w, x, y, z, id, d, out, 0, true);
        case SHAPE_BREWING_STAND: return emitBrewingStand(w, x, y, z, id, d, out, 0, br);
        case SHAPE_FENCEGATE:     return emitFenceGate(w, x, y, z, id, d, out, 0);
        default:                  return -1;
    }
}

void meshCrackUV(bool on);
int meshBlockShape(const World* w, int x, int y, int z, ChunkVertex* out) {
    meshCrackUV(true);
    const int n = blockShape(w, x, y, z, out);
    meshCrackUV(false);
    return n;
}
