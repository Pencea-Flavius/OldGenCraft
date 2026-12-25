
#include "world/level/chunk/chunk.h"
#include "world/level/world.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/tile_shapes.h"
#include "world/level/tile/material.h"
#include "world/level/tile/rail_tile.h"
#include "gpu/terrain_names.h"
#include <math.h>

namespace {

const float PI = 3.14159265f;

inline bool solidBlocking(const World* w, int x, int y, int z) {
    Tile* t = Tile::tiles[worldBlock(w, x, y, z)];
    return t->material->isSolidBlocking() && t->cube && !t->isSignalSource();
}

inline unsigned int tinted(unsigned int bright, float r, float g, float b) {
    unsigned int R = (unsigned int)((bright & 0xFF) * r);
    unsigned int G = (unsigned int)(((bright >> 8) & 0xFF) * g);
    unsigned int B = (unsigned int)(((bright >> 16) & 0xFF) * b);
    if (R > 255) R = 255;
    if (G > 255) G = 255;
    if (B > 255) B = 255;
    return (bright & 0xFF000000u) | (B << 16) | (G << 8) | R;
}

int quad2(ChunkVertex* out, int n, const float P[4][3], const float UV[4][2], unsigned int c) {
    static const int triF[6] = { 0, 1, 2, 2, 3, 0 };
    static const int triB[6] = { 0, 3, 2, 2, 1, 0 };
    for (int pass = 0; pass < 2; pass++) {
        const int* tri = pass ? triB : triF;
        for (int t = 0; t < 6; t++) {
            const int k = tri[t];
            out[n].u = UV[k][0]; out[n].v = UV[k][1]; out[n].color = c;
            out[n].x = P[k][0]; out[n].y = P[k][1]; out[n].z = P[k][2];
            n++;
        }
    }
    return n;
}

inline float U(int tex, float px) {
    const float HT = UV_INSET(128.0f);
    float u = texCol(tex) * TILE_UV + px * (TILE_UV / 16.0f);
    if (px <= 0.0f)  u += HT;
    if (px >= 16.0f) u -= HT;
    return u;
}
inline float V(int tex, float px) {
    const float HT = UV_INSET(128.0f);
    float v = texRow(tex) * TILE_UV + px * (TILE_UV / 16.0f);
    if (px <= 0.0f)  v += HT;
    if (px >= 16.0f) v -= HT;
    return v;
}

bool dustConnectsTo(const World* w, int x, int y, int z, int direction) {
    const unsigned char t = worldBlock(w, x, y, z);
    if (t == BLOCK_REDSTONE_WIRE) return true;
    if (t == 0) return false;
    if (t == BLOCK_REPEATER_OFF || t == BLOCK_REPEATER_ON) {
        static const int OPP[4] = { 2, 3, 0, 1 };
        const int d = worldData(w, x, y, z) & 3;
        return direction == d || direction == OPP[d];
    }
    return Tile::tiles[t]->isSignalSource() && direction != -1;
}

}

unsigned int redstoneDustColour(int data) {

    unsigned int colour;
    if (data == 0) {
        colour = 0x4c0000;
    } else {
        const unsigned int minColour = 0x700000, maxColour = 0xff3200;
        unsigned char redComponent   = ((minColour>>16)&0xFF) + (( ((maxColour>>16)&(0xFF - (minColour>>16)))&0xFF)*( (data-1)/14.0f));
        unsigned char greenComponent = ((minColour>>8)&0xFF) + (( ((maxColour>>8)&(0xFF - (minColour>>8)))&0xFF)*( (data-1)/14.0f));
        unsigned char blueComponent  = ((minColour)&0xFF) + (( ((maxColour)&(0xFF - (minColour)))&0xFF)*( (data-1)/14.0f));
        colour = redComponent << 16 | greenComponent << 8 | blueComponent;
    }
    return colour;
}

namespace {

int emitDust(const World* w, int x, int y, int z, unsigned char data, ChunkVertex* out, int n,
             unsigned int br) {
    const unsigned int colour = redstoneDustColour(data);
    const float red = ((colour >> 16) & 0xFF) / 255.0f;
    const float green = ((colour >> 8) & 0xFF) / 255.0f;
    const float blue = (colour & 0xFF) / 255.0f;
    const unsigned int dustCol = tinted(br, red, green, blue);

    const float dustOffset = 0.25f / 16.0f;
    const float overlayOffset = 0.25f / 16.0f;

    bool wc = dustConnectsTo(w, x - 1, y, z, 1) || (!solidBlocking(w, x - 1, y, z) && dustConnectsTo(w, x - 1, y - 1, z, -1));
    bool ec = dustConnectsTo(w, x + 1, y, z, 3) || (!solidBlocking(w, x + 1, y, z) && dustConnectsTo(w, x + 1, y - 1, z, -1));
    bool nc = dustConnectsTo(w, x, y, z - 1, 2) || (!solidBlocking(w, x, y, z - 1) && dustConnectsTo(w, x, y - 1, z - 1, -1));
    bool sc = dustConnectsTo(w, x, y, z + 1, 0) || (!solidBlocking(w, x, y, z + 1) && dustConnectsTo(w, x, y - 1, z + 1, -1));
    if (!solidBlocking(w, x, y + 1, z)) {
        if (solidBlocking(w, x - 1, y, z) && dustConnectsTo(w, x - 1, y + 1, z, -1)) wc = true;
        if (solidBlocking(w, x + 1, y, z) && dustConnectsTo(w, x + 1, y + 1, z, -1)) ec = true;
        if (solidBlocking(w, x, y, z - 1) && dustConnectsTo(w, x, y + 1, z - 1, -1)) nc = true;
        if (solidBlocking(w, x, y, z + 1) && dustConnectsTo(w, x, y + 1, z + 1, -1)) sc = true;
    }
    float x0 = x + 0.0f, x1 = x + 1.0f, z0 = z + 0.0f, z1 = z + 1.0f;

    int pic = 0;
    if ((wc || ec) && (!nc && !sc)) pic = 1;
    if ((nc || sc) && (!ec && !wc)) pic = 2;

    const int CROSS = TEX_redstoneDust_cross, LINE = TEX_redstoneDust_line;
    const int CROSS_O = TEX_redstoneDust_cross_overlay, LINE_O = TEX_redstoneDust_line_overlay;
    const float yd = y + dustOffset, yo = y + overlayOffset;
    if (pic == 0) {
        float u0 = 0, v0 = 0, u1 = 16, v1 = 16;
        const int cutDistance = 5;
        if (!wc) { x0 += cutDistance / 16.0f; u0 += cutDistance; }
        if (!ec) { x1 -= cutDistance / 16.0f; u1 -= cutDistance; }
        if (!nc) { z0 += cutDistance / 16.0f; v0 += cutDistance; }
        if (!sc) { z1 -= cutDistance / 16.0f; v1 -= cutDistance; }
        const float P[4][3] = { { x1, yd, z1 }, { x1, yd, z0 }, { x0, yd, z0 }, { x0, yd, z1 } };
        const float A[4][2] = { { U(CROSS, u1), V(CROSS, v1) }, { U(CROSS, u1), V(CROSS, v0) },
                                { U(CROSS, u0), V(CROSS, v0) }, { U(CROSS, u0), V(CROSS, v1) } };
        n = quad2(out, n, P, A, dustCol);
        const float Q[4][3] = { { x1, yo, z1 }, { x1, yo, z0 }, { x0, yo, z0 }, { x0, yo, z1 } };
        const float B[4][2] = { { U(CROSS_O, u1), V(CROSS_O, v1) }, { U(CROSS_O, u1), V(CROSS_O, v0) },
                                { U(CROSS_O, u0), V(CROSS_O, v0) }, { U(CROSS_O, u0), V(CROSS_O, v1) } };
        n = quad2(out, n, Q, B, br);
    } else if (pic == 1) {
        const float P[4][3] = { { x1, yd, z1 }, { x1, yd, z0 }, { x0, yd, z0 }, { x0, yd, z1 } };
        const float A[4][2] = { { U(LINE, 16), V(LINE, 16) }, { U(LINE, 16), V(LINE, 0) },
                                { U(LINE, 0), V(LINE, 0) }, { U(LINE, 0), V(LINE, 16) } };
        n = quad2(out, n, P, A, dustCol);
        const float Q[4][3] = { { x1, yo, z1 }, { x1, yo, z0 }, { x0, yo, z0 }, { x0, yo, z1 } };
        const float B[4][2] = { { U(LINE_O, 16), V(LINE_O, 16) }, { U(LINE_O, 16), V(LINE_O, 0) },
                                { U(LINE_O, 0), V(LINE_O, 0) }, { U(LINE_O, 0), V(LINE_O, 16) } };
        n = quad2(out, n, Q, B, br);
    } else {
        const float P[4][3] = { { x1, yd, z1 }, { x1, yd, z0 }, { x0, yd, z0 }, { x0, yd, z1 } };
        const float A[4][2] = { { U(LINE, 16), V(LINE, 16) }, { U(LINE, 0), V(LINE, 16) },
                                { U(LINE, 0), V(LINE, 0) }, { U(LINE, 16), V(LINE, 0) } };
        n = quad2(out, n, P, A, dustCol);
        const float Q[4][3] = { { x1, yo, z1 }, { x1, yo, z0 }, { x0, yo, z0 }, { x0, yo, z1 } };
        const float B[4][2] = { { U(LINE_O, 16), V(LINE_O, 16) }, { U(LINE_O, 0), V(LINE_O, 16) },
                                { U(LINE_O, 0), V(LINE_O, 0) }, { U(LINE_O, 16), V(LINE_O, 0) } };
        n = quad2(out, n, Q, B, br);
    }

    if (!solidBlocking(w, x, y + 1, z)) {
        const float yStretch = .35f / 16.0f;
        const float yt = y + 1 + yStretch, yb = y + 0.0f;
        if (solidBlocking(w, x - 1, y, z) && worldBlock(w, x - 1, y + 1, z) == BLOCK_REDSTONE_WIRE) {
            const float xa = x + dustOffset;
            const float P[4][3] = { { xa, yt, z + 1.0f }, { xa, yb, z + 1.0f }, { xa, yb, z + 0.0f }, { xa, yt, z + 0.0f } };
            const float A[4][2] = { { U(LINE, 16), V(LINE, 0) }, { U(LINE, 0), V(LINE, 0) }, { U(LINE, 0), V(LINE, 16) }, { U(LINE, 16), V(LINE, 16) } };
            n = quad2(out, n, P, A, dustCol);
            const float B[4][2] = { { U(LINE_O, 16), V(LINE_O, 0) }, { U(LINE_O, 0), V(LINE_O, 0) }, { U(LINE_O, 0), V(LINE_O, 16) }, { U(LINE_O, 16), V(LINE_O, 16) } };
            n = quad2(out, n, P, B, br);
        }
        if (solidBlocking(w, x + 1, y, z) && worldBlock(w, x + 1, y + 1, z) == BLOCK_REDSTONE_WIRE) {
            const float xa = x + 1 - dustOffset;
            const float P[4][3] = { { xa, yb, z + 1.0f }, { xa, yt, z + 1.0f }, { xa, yt, z + 0.0f }, { xa, yb, z + 0.0f } };
            const float A[4][2] = { { U(LINE, 0), V(LINE, 16) }, { U(LINE, 16), V(LINE, 16) }, { U(LINE, 16), V(LINE, 0) }, { U(LINE, 0), V(LINE, 0) } };
            n = quad2(out, n, P, A, dustCol);
            const float B[4][2] = { { U(LINE_O, 0), V(LINE_O, 16) }, { U(LINE_O, 16), V(LINE_O, 16) }, { U(LINE_O, 16), V(LINE_O, 0) }, { U(LINE_O, 0), V(LINE_O, 0) } };
            n = quad2(out, n, P, B, br);
        }
        if (solidBlocking(w, x, y, z - 1) && worldBlock(w, x, y + 1, z - 1) == BLOCK_REDSTONE_WIRE) {
            const float za = z + dustOffset;
            const float P[4][3] = { { x + 1.0f, yb, za }, { x + 1.0f, yt, za }, { x + 0.0f, yt, za }, { x + 0.0f, yb, za } };
            const float A[4][2] = { { U(LINE, 0), V(LINE, 16) }, { U(LINE, 16), V(LINE, 16) }, { U(LINE, 16), V(LINE, 0) }, { U(LINE, 0), V(LINE, 0) } };
            n = quad2(out, n, P, A, dustCol);
            const float B[4][2] = { { U(LINE_O, 0), V(LINE_O, 16) }, { U(LINE_O, 16), V(LINE_O, 16) }, { U(LINE_O, 16), V(LINE_O, 0) }, { U(LINE_O, 0), V(LINE_O, 0) } };
            n = quad2(out, n, P, B, br);
        }
        if (solidBlocking(w, x, y, z + 1) && worldBlock(w, x, y + 1, z + 1) == BLOCK_REDSTONE_WIRE) {
            const float za = z + 1 - dustOffset;
            const float P[4][3] = { { x + 1.0f, yt, za }, { x + 1.0f, yb, za }, { x + 0.0f, yb, za }, { x + 0.0f, yt, za } };
            const float A[4][2] = { { U(LINE, 16), V(LINE, 0) }, { U(LINE, 0), V(LINE, 0) }, { U(LINE, 0), V(LINE, 16) }, { U(LINE, 16), V(LINE, 16) } };
            n = quad2(out, n, P, A, dustCol);
            const float B[4][2] = { { U(LINE_O, 16), V(LINE_O, 0) }, { U(LINE_O, 0), V(LINE_O, 0) }, { U(LINE_O, 0), V(LINE_O, 16) }, { U(LINE_O, 16), V(LINE_O, 16) } };
            n = quad2(out, n, P, B, br);
        }
    }
    return n;
}

inline void xRot(float* v, float a) { float c = cosf(a), s = sinf(a); float y = v[1] * c + v[2] * s, z = v[2] * c - v[1] * s; v[1] = y; v[2] = z; }
inline void yRot(float* v, float a) { float c = cosf(a), s = sinf(a); float x = v[0] * c + v[2] * s, z = v[2] * c - v[0] * s; v[0] = x; v[2] = z; }
inline void zRot(float* v, float a) { float c = cosf(a), s = sinf(a); float x = v[0] * c + v[1] * s, y = v[1] * c - v[0] * s; v[0] = x; v[1] = y; }

int emitLever(const World* w, int x, int y, int z, unsigned char data, ChunkVertex* out, int n,
              unsigned int br) {
    const int dir = data & 7;
    const bool flipped = (data & 8) > 0;

    const float w1 = 4.0f / 16.0f, w2 = 3.0f / 16.0f, h = 3.0f / 16.0f;
    float b[6];
    switch (dir) {
        case 5:  { const float s[6] = { 0.5f - w2, 0.0f, 0.5f - w1, 0.5f + w2, h, 0.5f + w1 }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
        case 6:  { const float s[6] = { 0.5f - w1, 0.0f, 0.5f - w2, 0.5f + w1, h, 0.5f + w2 }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
        case 4:  { const float s[6] = { 0.5f - w2, 0.5f - w1, 1.0f - h, 0.5f + w2, 0.5f + w1, 1.0f }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
        case 3:  { const float s[6] = { 0.5f - w2, 0.5f - w1, 0, 0.5f + w2, 0.5f + w1, h }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
        case 2:  { const float s[6] = { 1.0f - h, 0.5f - w1, 0.5f - w2, 1.0f, 0.5f + w1, 0.5f + w2 }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
        case 1:  { const float s[6] = { 0, 0.5f - w1, 0.5f - w2, h, 0.5f + w1, 0.5f + w2 }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
        case 0:  { const float s[6] = { 0.5f - w1, 1 - h, 0.5f - w2, 0.5f + w1, 1, 0.5f + w2 }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
        default: { const float s[6] = { 0.5f - w2, 1 - h, 0.5f - w1, 0.5f + w2, 1, 0.5f + w1 }; for (int i = 0; i < 6; i++) b[i] = s[i]; break; }
    }
    n = emitPartialBox(w, x, y, z, BLOCK_COBBLESTONE, 0, b[0], b[1], b[2], b[3], b[4], b[5],
                       boxBoundaryMask(b[0], b[1], b[2], b[3], b[4], b[5]), 0, out, n);

    const float xv = 1.0f / 16.0f, zv = 1.0f / 16.0f, yv = 10.0f / 16.0f;
    float c[8][3] = { { -xv, 0, -zv }, { +xv, 0, -zv }, { +xv, 0, +zv }, { -xv, 0, +zv },
                      { -xv, +yv, -zv }, { +xv, +yv, -zv }, { +xv, +yv, +zv }, { -xv, +yv, +zv } };
    for (int i = 0; i < 8; i++) {
        if (flipped) { c[i][2] -= 1 / 16.0f; xRot(c[i], 40 * PI / 180); }
        else         { c[i][2] += 1 / 16.0f; xRot(c[i], -40 * PI / 180); }
        if (dir == 0 || dir == 7) zRot(c[i], 180 * PI / 180);
        if (dir == 6 || dir == 0) yRot(c[i], 90 * PI / 180);
        if (dir > 0 && dir < 5) {
            c[i][1] -= 6 / 16.0f;
            xRot(c[i], 90 * PI / 180);
            if (dir == 4) yRot(c[i], 0 * PI / 180);
            if (dir == 3) yRot(c[i], 180 * PI / 180);
            if (dir == 2) yRot(c[i], 90 * PI / 180);
            if (dir == 1) yRot(c[i], -90 * PI / 180);
            c[i][0] += x + 0.5f; c[i][1] += y + 8 / 16.0f; c[i][2] += z + 0.5f;
        } else if (dir == 0 || dir == 7) {
            c[i][0] += x + 0.5f; c[i][1] += y + 14 / 16.0f; c[i][2] += z + 0.5f;
        } else {
            c[i][0] += x + 0.5f; c[i][1] += y + 2 / 16.0f; c[i][2] += z + 0.5f;
        }
    }

    const int T = TEX_lever;
    static const int FACE[6][4] = { { 0, 1, 2, 3 }, { 7, 6, 5, 4 }, { 1, 0, 4, 5 },
                                    { 2, 1, 5, 6 }, { 3, 2, 6, 7 }, { 0, 3, 7, 4 } };
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    for (int i = 0; i < 6; i++) {
        if (i == 0)      { u0 = U(T, 7); v0 = V(T, 6); u1 = U(T, 9); v1 = V(T, 8); }
        else if (i == 2) { u0 = U(T, 7); v0 = V(T, 6); u1 = U(T, 9); v1 = V(T, 16); }
        const float P[4][3] = { { c[FACE[i][0]][0], c[FACE[i][0]][1], c[FACE[i][0]][2] },
                                { c[FACE[i][1]][0], c[FACE[i][1]][1], c[FACE[i][1]][2] },
                                { c[FACE[i][2]][0], c[FACE[i][2]][1], c[FACE[i][2]][2] },
                                { c[FACE[i][3]][0], c[FACE[i][3]][1], c[FACE[i][3]][2] } };
        const float A[4][2] = { { u0, v1 }, { u1, v1 }, { u1, v0 }, { u0, v0 } };
        n = quad2(out, n, P, A, br);
    }
    return n;
}

bool tripwireConnectsTo(const World* w, int x, int y, int z, int data, int dir) {
    static const int STEP_X[4] = { 0, -1, 0, 1 }, STEP_Z[4] = { 1, 0, -1, 0 }, OPP[4] = { 2, 3, 0, 1 };
    const int tx = x + STEP_X[dir], tz = z + STEP_Z[dir];
    const unsigned char t = worldBlock(w, tx, y, tz);
    if (t == BLOCK_TRIPWIRE_HOOK) return (worldData(w, tx, y, tz) & 3) == OPP[dir];
    if (t == BLOCK_TRIPWIRE) return ((worldData(w, tx, y, tz) & 2) != 0) == ((data & 2) != 0);
    return false;
}

inline int wq(ChunkVertex* out, int n, unsigned int c, const float q[4][5]) {
    const float P[4][3] = { { q[0][0], q[0][1], q[0][2] }, { q[1][0], q[1][1], q[1][2] },
                            { q[2][0], q[2][1], q[2][2] }, { q[3][0], q[3][1], q[3][2] } };
    const float A[4][2] = { { q[0][3], q[0][4] }, { q[1][3], q[1][4] }, { q[2][3], q[2][4] }, { q[3][3], q[3][4] } };
    return quad2(out, n, P, A, c);
}

int emitTripwire(const World* w, int x, int y, int z, unsigned char data, ChunkVertex* out, int n,
                 unsigned int br) {
    const bool attached = (data & 4) != 0, suspended = (data & 2) != 0;
    const unsigned int c = tinted(br, 0.75f, 0.75f, 0.75f);
    const int T = TEX_tripWire;
    const float X0 = U(T, 0), X1 = U(T, 16);
    const float Y0 = V(T, attached ? 2 : 0), Y1 = V(T, attached ? 4 : 2);
    const float fl = y + (suspended ? 3.5f : 1.5f) / 16.0f;

    bool wc = tripwireConnectsTo(w, x, y, z, data, 1), ec = tripwireConnectsTo(w, x, y, z, data, 3);
    bool nc = tripwireConnectsTo(w, x, y, z, data, 2), sc = tripwireConnectsTo(w, x, y, z, data, 0);
    const float width = 0.5f / 16.0f, top = x + 0.5f - width / 2, bottom = top + width;
    const float ztop = z + 0.5f - width / 2, zbot = ztop + width;
    if (!nc && !ec && !sc && !wc) { nc = true; sc = true; }

    auto zseg = [&](float za, float zb) {
        const float q[4][5] = { { top, fl, za, X0, Y0 }, { bottom, fl, za, X0, Y1 },
                                { bottom, fl, zb, X1, Y1 }, { top, fl, zb, X1, Y0 } };
        n = wq(out, n, c, q);
    };
    auto xseg = [&](float xa, float xb) {
        const float q[4][5] = { { xa, fl, zbot, X0, Y1 }, { xb, fl, zbot, X1, Y1 },
                                { xb, fl, ztop, X1, Y0 }, { xa, fl, ztop, X0, Y0 } };
        n = wq(out, n, c, q);
    };
    if (nc) zseg(z + 0.25f, z + 0.0f);
    if (nc || (sc && !ec && !wc)) zseg(z + 0.5f, z + 0.25f);
    if (sc || (nc && !ec && !wc)) zseg(z + 0.75f, z + 0.5f);
    if (sc) zseg(z + 1.0f, z + 0.75f);
    if (wc) xseg(x + 0.0f, x + 0.25f);
    if (wc || (ec && !nc && !sc)) xseg(x + 0.25f, x + 0.5f);
    if (ec || (wc && !nc && !sc)) xseg(x + 0.5f, x + 0.75f);
    if (ec) xseg(x + 0.75f, x + 1.0f);
    return n;
}

int emitTripwireSource(const World* w, int x, int y, int z, unsigned char data, ChunkVertex* out, int n,
                       unsigned int br) {
    const int dir = data & 3;
    const bool attached = (data & 4) != 0, powered = (data & 8) != 0;
    const bool suspended = !isTopSolidBlocking((World*)w, x, y - 1, z);

    const float bh = 4 / 16.0f, bw = 2 / 16.0f, bd = 2 / 16.0f;
    const float by0 = 0.3f - bh, by1 = 0.3f + bh;
    float b[6];
    if (dir == 2)      { const float s[6] = { 0.5f - bw, by0, 1 - bd, 0.5f + bw, by1, 1 };  for (int i = 0; i < 6; i++) b[i] = s[i]; }
    else if (dir == 0) { const float s[6] = { 0.5f - bw, by0, 0, 0.5f + bw, by1, bd };      for (int i = 0; i < 6; i++) b[i] = s[i]; }
    else if (dir == 1) { const float s[6] = { 1 - bd, by0, 0.5f - bw, 1, by1, 0.5f + bw };  for (int i = 0; i < 6; i++) b[i] = s[i]; }
    else               { const float s[6] = { 0, by0, 0.5f - bw, bd, by1, 0.5f + bw };      for (int i = 0; i < 6; i++) b[i] = s[i]; }
    n = emitPartialBox(w, x, y, z, BLOCK_PLANKS, 0, b[0], b[1], b[2], b[3], b[4], b[5],
                       boxBoundaryMask(b[0], b[1], b[2], b[3], b[4], b[5]), 0, out, n);

    const int T = TEX_tripWireSource;
    static const int FACE[6][4] = { { 0, 1, 2, 3 }, { 7, 6, 5, 4 }, { 1, 0, 4, 5 },
                                    { 2, 1, 5, 6 }, { 3, 2, 6, 7 }, { 0, 3, 7, 4 } };

    auto place = [&](float (*c)[3], bool stick) {
        for (int i = 0; i < 8; i++) {
            if (stick) xRot(c[i], 90 * PI / 180);
            if (dir == 0) yRot(c[i], 180 * PI / 180);
            if (dir == 1) yRot(c[i], 90 * PI / 180);
            if (dir == 3) yRot(c[i], -90 * PI / 180);
            c[i][0] += x + 0.5f; c[i][1] += y + 5 / 16.0f; c[i][2] += z + 0.5f;
        }
    };

    auto box = [&](float (*c)[3], const float uvA[4], const float uvB[4]) {
        for (int i = 0; i < 6; i++) {
            const float* uv = i < 2 ? uvA : uvB;
            const float u0 = U(T, uv[0]), v0 = V(T, uv[1]), u1 = U(T, uv[2]), v1 = V(T, uv[3]);
            const float P[4][3] = { { c[FACE[i][0]][0], c[FACE[i][0]][1], c[FACE[i][0]][2] },
                                    { c[FACE[i][1]][0], c[FACE[i][1]][1], c[FACE[i][1]][2] },
                                    { c[FACE[i][2]][0], c[FACE[i][2]][1], c[FACE[i][2]][2] },
                                    { c[FACE[i][3]][0], c[FACE[i][3]][1], c[FACE[i][3]][2] } };
            const float A[4][2] = { { u0, v1 }, { u1, v1 }, { u1, v0 }, { u0, v0 } };
            n = quad2(out, n, P, A, br);
        }
    };

    {
        const float sw = 0.75f / 16.0f, sh = 0.75f / 16.0f, sl = 5 / 16.0f;
        float c[8][3] = { { -sw, 0, -sh }, { +sw, 0, -sh }, { +sw, 0, +sh }, { -sw, 0, +sh },
                          { -sw, sl, -sh }, { +sw, sl, -sh }, { +sw, sl, +sh }, { -sw, sl, +sh } };
        for (int i = 0; i < 8; i++) {
            c[i][2] += 1 / 16.0f;
            if (powered)       { xRot(c[i], 30 * PI / 180);  c[i][1] -= 7 / 16.0f; }
            else if (attached) { xRot(c[i], 5 * PI / 180);   c[i][1] -= 7 / 16.0f; }
            else               { xRot(c[i], -40 * PI / 180); c[i][1] -= 6 / 16.0f; }
        }
        place(c, true);
        const float a[4] = { 7, 9, 9, 11 }, bb[4] = { 7, 9, 9, 16 };
        box(c, a, bb);
    }

    float hoopBottomY;
    {
        const float hw = 1.5f / 16.0f, hh = 1.5f / 16.0f, hl = 0.5f / 16.0f;
        float c[8][3] = { { -hw, 0, -hh }, { +hw, 0, -hh }, { +hw, 0, +hh }, { -hw, 0, +hh },
                          { -hw, hl, -hh }, { +hw, hl, -hh }, { +hw, hl, +hh }, { -hw, hl, +hh } };
        for (int i = 0; i < 8; i++) {
            c[i][2] += 3.5f / 16.0f;
            if (powered)       { c[i][1] -= 1.5f / 16.0f; c[i][2] -= 2.6f / 16.0f; }
            else if (attached) { c[i][1] += 0.25f / 16.0f; c[i][2] -= 2.75f / 16.0f; xRot(c[i], 10 * PI / 180); }
            else               { xRot(c[i], 50 * PI / 180); }
        }
        place(c, false);
        const float a[4] = { 5, 3, 11, 9 }, bb[4] = { 5, 3, 11, 5 };
        box(c, a, bb);
        hoopBottomY = c[0][1];
    }

    if (attached) {
        const float width = 0.5f / 16.0f, top = 0.5f - width / 2, bottom = top + width;
        const int W = TEX_tripWire;
        const float X0 = U(W, 0), X1 = U(W, 16), Y0 = V(W, 2), Y1 = V(W, 4);
        const float fl = y + (suspended ? 3.5f : 1.5f) / 16.0f;
        const unsigned int c = tinted(br, 0.75f, 0.75f, 0.75f);
        if (dir == 2) {
            const float q1[4][5] = { { x + top, fl, z + 0.25f, X0, Y0 }, { x + bottom, fl, z + 0.25f, X0, Y1 },
                                     { x + bottom, fl, z + 0.0f, X1, Y1 }, { x + top, fl, z + 0.0f, X1, Y0 } };
            const float q2[4][5] = { { x + top, hoopBottomY, z + 0.5f, X0, Y0 }, { x + bottom, hoopBottomY, z + 0.5f, X0, Y1 },
                                     { x + bottom, fl, z + 0.25f, X1, Y1 }, { x + top, fl, z + 0.25f, X1, Y0 } };
            n = wq(out, n, c, q1); n = wq(out, n, c, q2);
        } else if (dir == 0) {
            const float q1[4][5] = { { x + top, fl, z + 0.75f, X0, Y0 }, { x + bottom, fl, z + 0.75f, X0, Y1 },
                                     { x + bottom, hoopBottomY, z + 0.5f, X1, Y1 }, { x + top, hoopBottomY, z + 0.5f, X1, Y0 } };
            const float q2[4][5] = { { x + top, fl, z + 1.0f, X0, Y0 }, { x + bottom, fl, z + 1.0f, X0, Y1 },
                                     { x + bottom, fl, z + 0.75f, X1, Y1 }, { x + top, fl, z + 0.75f, X1, Y0 } };
            n = wq(out, n, c, q1); n = wq(out, n, c, q2);
        } else if (dir == 1) {
            const float q1[4][5] = { { x + 0.0f, fl, z + bottom, X0, Y1 }, { x + 0.25f, fl, z + bottom, X1, Y1 },
                                     { x + 0.25f, fl, z + top, X1, Y0 }, { x + 0.0f, fl, z + top, X0, Y0 } };
            const float q2[4][5] = { { x + 0.25f, fl, z + bottom, X0, Y1 }, { x + 0.5f, hoopBottomY, z + bottom, X1, Y1 },
                                     { x + 0.5f, hoopBottomY, z + top, X1, Y0 }, { x + 0.25f, fl, z + top, X0, Y0 } };
            n = wq(out, n, c, q1); n = wq(out, n, c, q2);
        } else {
            const float q1[4][5] = { { x + 0.5f, hoopBottomY, z + bottom, X0, Y1 }, { x + 0.75f, fl, z + bottom, X1, Y1 },
                                     { x + 0.75f, fl, z + top, X1, Y0 }, { x + 0.5f, hoopBottomY, z + top, X0, Y0 } };
            const float q2[4][5] = { { x + 0.75f, fl, z + bottom, X0, Y1 }, { x + 1.0f, fl, z + bottom, X1, Y1 },
                                     { x + 1.0f, fl, z + top, X1, Y0 }, { x + 0.75f, fl, z + top, X0, Y0 } };
            n = wq(out, n, c, q1); n = wq(out, n, c, q2);
        }
    }
    return n;
}

int emitLceTorch(float x, float y, float z, float xxa, float zza, int tex,
                 ChunkVertex* out, int n, unsigned int br) {
    const float u0 = U(tex, 0), v0 = V(tex, 0), u1 = U(tex, 16), v1 = V(tex, 16);
    const float ut0 = U(tex, 7), vt0 = V(tex, 6), ut1 = U(tex, 9), vt1 = V(tex, 8);
    const float ub0 = U(tex, 7), vb0 = V(tex, 13), ub1 = U(tex, 9), vb1 = V(tex, 15);
    x += 0.5f; z += 0.5f;
    const float x0 = x - 0.5f, x1 = x + 0.5f, z0 = z - 0.5f, z1 = z + 0.5f;
    const float r = 1 / 16.0f, h = 10.0f / 16.0f;
    const float tx = x + xxa * (1 - h), tz = z + zza * (1 - h);
    const float q[6][4][5] = {
        { { tx - r, y + h, tz - r, ut0, vt0 }, { tx - r, y + h, tz + r, ut0, vt1 },
          { tx + r, y + h, tz + r, ut1, vt1 }, { tx + r, y + h, tz - r, ut1, vt0 } },
        { { x + r + xxa, y, z - r + zza, ub1, vb0 }, { x + r + xxa, y, z + r + zza, ub1, vb1 },
          { x - r + xxa, y, z + r + zza, ub0, vb1 }, { x - r + xxa, y, z - r + zza, ub0, vb0 } },
        { { x - r, y + 1, z0, u0, v0 }, { x - r + xxa, y, z0 + zza, u0, v1 },
          { x - r + xxa, y, z1 + zza, u1, v1 }, { x - r, y + 1, z1, u1, v0 } },
        { { x + r, y + 1, z1, u0, v0 }, { x + xxa + r, y, z1 + zza, u0, v1 },
          { x + xxa + r, y, z0 + zza, u1, v1 }, { x + r, y + 1, z0, u1, v0 } },
        { { x0, y + 1, z + r, u0, v0 }, { x0 + xxa, y, z + r + zza, u0, v1 },
          { x1 + xxa, y, z + r + zza, u1, v1 }, { x1, y + 1, z + r, u1, v0 } },
        { { x1, y + 1, z - r, u0, v0 }, { x1 + xxa, y, z - r + zza, u0, v1 },
          { x0 + xxa, y, z - r + zza, u1, v1 }, { x0, y + 1, z - r, u1, v0 } },
    };
    for (int i = 0; i < 6; i++) {
        const float P[4][3] = { { q[i][0][0], q[i][0][1], q[i][0][2] }, { q[i][1][0], q[i][1][1], q[i][1][2] },
                                { q[i][2][0], q[i][2][1], q[i][2][2] }, { q[i][3][0], q[i][3][1], q[i][3][2] } };
        const float A[4][2] = { { q[i][0][3], q[i][0][4] }, { q[i][1][3], q[i][1][4] },
                                { q[i][2][3], q[i][2][4] }, { q[i][3][3], q[i][3][4] } };
        n = quad2(out, n, P, A, br);
    }
    return n;
}

int emitRedTorch(int x, int y, int z, unsigned char id, unsigned char dir, ChunkVertex* out, int n,
                 unsigned int br) {
    const int tex = id == BLOCK_REDSTONE_TORCH_ON ? TEX_redtorch_lit : TEX_redtorch;
    const float r = 0.40f, r2 = 0.5f - r, h = 0.20f;
    if (dir == 1)      return emitLceTorch(x - r2, y + h, (float)z, -r, 0, tex, out, n, br);
    else if (dir == 2) return emitLceTorch(x + r2, y + h, (float)z, +r, 0, tex, out, n, br);
    else if (dir == 3) return emitLceTorch((float)x, y + h, z - r2, 0, -r, tex, out, n, br);
    else if (dir == 4) return emitLceTorch((float)x, y + h, z + r2, 0, +r, tex, out, n, br);
    return emitLceTorch((float)x, (float)y, (float)z, 0, 0, tex, out, n, br);
}

int emitDiodeTop(int x, int y, int z, int dir, int tex, ChunkVertex* out, int n, unsigned int br) {
    const float u0 = U(tex, 0), u1 = U(tex, 16), v0 = V(tex, 0), v1 = V(tex, 16);
    const float r = 2.0f / 16.0f;
    float x0 = x + 1.0f, x1 = x + 1.0f, x2 = x + 0.0f, x3 = x + 0.0f;
    float z0 = z + 0.0f, z1 = z + 1.0f, z2 = z + 1.0f, z3 = z + 0.0f;
    const float y0 = y + r;
    if (dir == 2) {
        x0 = x1 = x + 0.0f; x2 = x3 = x + 1.0f; z0 = z3 = z + 1.0f; z1 = z2 = z + 0.0f;
    } else if (dir == 3) {
        x0 = x3 = x + 0.0f; x1 = x2 = x + 1.0f; z0 = z1 = z + 0.0f; z2 = z3 = z + 1.0f;
    } else if (dir == 1) {
        x0 = x3 = x + 1.0f; x1 = x2 = x + 0.0f; z0 = z1 = z + 1.0f; z2 = z3 = z + 0.0f;
    }

    const float P[4][3] = { { x3, y0, z3 }, { x2, y0, z2 }, { x1, y0, z1 }, { x0, y0, z0 } };
    const float A[4][2] = { { u0, v0 }, { u0, v1 }, { u1, v1 }, { u1, v0 } };
    return quad2(out, n, P, A, br);
}

int emitDiode(const World* w, int x, int y, int z, unsigned char id, unsigned char data,
              ChunkVertex* out, int n, unsigned int br) {

    const int hide = (1 << F_TOP) | (1 << F_DOWN);
    n = emitPartialBox(w, x, y, z, id, data, 0, 0, 0, 1, 2.0f / 16.0f, 1,
                       boxBoundaryMask(0, 0, 0, 1, 2.0f / 16.0f, 1), hide, out, n);

    static const float DELAY_RENDER_OFFSETS[4] = { -1.0f / 16.0f, 1.0f / 16.0f, 3.0f / 16.0f, 5.0f / 16.0f };
    const int dir = data & 3;
    const int delay = (data & 12) >> 2;
    const float h = -3.0f / 16.0f;
    float tX = 0, tZ = 0, rX = 0, rZ = 0;
    switch (dir) {
        case 0: rZ = -5.0f / 16.0f; tZ =  DELAY_RENDER_OFFSETS[delay]; break;
        case 2: rZ =  5.0f / 16.0f; tZ = -DELAY_RENDER_OFFSETS[delay]; break;
        case 3: rX = -5.0f / 16.0f; tX =  DELAY_RENDER_OFFSETS[delay]; break;
        case 1: rX =  5.0f / 16.0f; tX = -DELAY_RENDER_OFFSETS[delay]; break;
    }

    const unsigned char torch = (id == BLOCK_REPEATER_ON) ? BLOCK_REDSTONE_TORCH_ON : BLOCK_REDSTONE_TORCH_OFF;
    const int ttex = torch == BLOCK_REDSTONE_TORCH_ON ? TEX_redtorch_lit : TEX_redtorch;
    n = emitLceTorch(x + tX, y + h, z + tZ, 0, 0, ttex, out, n, br);
    n = emitLceTorch(x + rX, y + h, z + rZ, 0, 0, ttex, out, n, br);

    return emitDiodeTop(x, y, z, dir, (id == BLOCK_REPEATER_ON) ? TEX_repeater_lit : TEX_repeater, out, n, br);
}

int emitComparator(const World* w, int x, int y, int z, unsigned char id, unsigned char data,
                   ChunkVertex* out, int n, unsigned int br) {
    const int hide = (1 << F_TOP) | (1 << F_DOWN);
    n = emitPartialBox(w, x, y, z, id, data, 0, 0, 0, 1, 2.0f / 16.0f, 1,
                       boxBoundaryMask(0, 0, 0, 1, 2.0f / 16.0f, 1), hide, out, n);
    const int dir = data & 3;
    const bool lit = (data & 8) != 0, subtract = (data & 4) != 0;
    static const float SIDE_X[4] = { 0, -1, 0, 1 }, SIDE_Z[4] = { 1, 0, -1, 0 };
    const float sx = SIDE_X[dir], sz = SIDE_Z[dir], h = -3.0f / 16.0f;
    const int back = lit ? TEX_redtorch_lit : TEX_redtorch;
    n = emitLceTorch(x + 0.25f * sx + 0.1875f * sz, y + h, z + 0.25f * sz + 0.1875f * sx, 0, 0, back, out, n, br);
    n = emitLceTorch(x + 0.25f * sx - 0.1875f * sz, y + h, z + 0.25f * sz - 0.1875f * sx, 0, 0, back, out, n, br);
    n = emitLceTorch(x - 0.3125f * sx, y + h - (subtract ? 0.0f : 3.0f / 16.0f), z - 0.3125f * sz, 0, 0,
                     subtract ? TEX_redtorch_lit : TEX_redtorch, out, n, br);
    return emitDiodeTop(x, y, z, dir, lit ? TEX_comparator_lit : TEX_comparator, out, n, br);
}

int emitHopper(const World* w, int x, int y, int z, unsigned char id, unsigned char data,
               ChunkVertex* out, int n, unsigned int br) {
    const float B = 0.625f, T = 0.125f, X = (float)x, Y = (float)y, Z = (float)z;
    n = emitPartialBox(w, x, y, z, id, data, 0, B, 0, 1, 1, 1, boxBoundaryMask(0, B, 0, 1, 1, 1), 0, out, n);
    const int o = TEX_hopper, in = TEX_hopper_inside;
    const float A[4][2] = { { U(o, 0), V(o, 0) }, { U(o, 0), V(o, 6) }, { U(o, 16), V(o, 6) }, { U(o, 16), V(o, 0) } };
    const unsigned int ew = tinted(br, 0.6f, 0.6f, 0.6f), ns = tinted(br, 0.8f, 0.8f, 0.8f);

    const float W = T - 1.0f / 64.0f;
    for (int k = 0; k < 2; k++) {
        const float wx = k ? X + 1 - W : X + W, wz = k ? Z + 1 - W : Z + W;
        const float P[4][3] = { { wx, Y + 1, Z }, { wx, Y + B, Z }, { wx, Y + B, Z + 1 }, { wx, Y + 1, Z + 1 } };
        const float Q[4][3] = { { X, Y + 1, wz }, { X, Y + B, wz }, { X + 1, Y + B, wz }, { X + 1, Y + 1, wz } };
        n = quad2(out, n, P, A, ew);
        n = quad2(out, n, Q, A, ns);
    }
    const float F[4][3] = { { X, Y + B, Z }, { X, Y + B, Z + 1 }, { X + 1, Y + B, Z + 1 }, { X + 1, Y + B, Z } };
    const float FA[4][2] = { { U(in, 0), V(in, 0) }, { U(in, 0), V(in, 16) }, { U(in, 16), V(in, 16) }, { U(in, 16), V(in, 0) } };
    n = quad2(out, n, F, FA, br);
    n = emitPartialBox(w, x, y, z, id, data, 0.25f, 0.25f, 0.25f, 0.75f, B - 0.002f, 0.75f, 0, 1 << F_TOP, out, n);
    static const float SPOUT[6][6] = {
        { 0.375f, 0, 0.375f, 0.625f, 0.25f, 0.625f }, { 0, 0, 0, 0, 0, 0 },
        { 0.375f, 0.25f, 0, 0.625f, 0.5f, 0.25f },    { 0.375f, 0.25f, 0.75f, 0.625f, 0.5f, 1 },
        { 0, 0.25f, 0.375f, 0.25f, 0.5f, 0.625f },    { 0.75f, 0.25f, 0.375f, 1, 0.5f, 0.625f },
    };
    const int f = (data & 7) > 5 || (data & 7) == 1 ? 0 : data & 7;
    const float* s = SPOUT[f];
    n = emitPartialBox(w, x, y, z, id, data, s[0], s[1], s[2], s[3], s[4], s[5],
                       boxBoundaryMask(s[0], s[1], s[2], s[3], s[4], s[5]), 1 << F_TOP, out, n);
    if (f) {
        const float P[4][3] = { { X + s[0], Y + s[4], Z + s[2] }, { X + s[0], Y + s[4], Z + s[5] },
                                { X + s[3], Y + s[4], Z + s[5] }, { X + s[3], Y + s[4], Z + s[2] } };
        const float SA[4][2] = { { U(o, s[0] * 16), V(o, s[2] * 16) }, { U(o, s[0] * 16), V(o, s[5] * 16) },
                                 { U(o, s[3] * 16), V(o, s[5] * 16) }, { U(o, s[3] * 16), V(o, s[2] * 16) } };
        n = quad2(out, n, P, SA, br);
    }
    return n;
}

int emitBeacon(const World* w, int x, int y, int z, ChunkVertex* out, int n) {
    n = emitPartialBox(w, x, y, z, BLOCK_GLASS, 0, 0, 0, 0, 1, 1, 1, boxBoundaryMask(0, 0, 0, 1, 1, 1), 0, out, n);
    n = emitPartialBox(w, x, y, z, BLOCK_OBSIDIAN, 0, 0.125f, 0.00625f, 0.125f, 0.875f, 0.1875f, 0.875f, 0, 0, out, n);
    return emitPartialBox(w, x, y, z, BLOCK_BEACON, 0, 0.1875f, 0.1875f, 0.1875f, 0.8125f, 0.875f, 0.8125f, 0, 0, out, n);
}

enum { FLIP_NONE = 0, FLIP_CW = 1, FLIP_CCW = 2, FLIP_180 = 3 };

struct FaceCtx {
    float sx0, sy0, sz0, sx1, sy1, sz1;
    ChunkVertex* out; int n; unsigned int color;
    float q[4][5]; int k;
    void vertex(float x, float y, float z, float u, float v) {
        q[k][0] = x; q[k][1] = y; q[k][2] = z; q[k][3] = u; q[k][4] = v;
        if (++k < 4) return;
        k = 0;
        const float P[4][3] = { { q[0][0], q[0][1], q[0][2] }, { q[1][0], q[1][1], q[1][2] },
                                { q[2][0], q[2][1], q[2][2] }, { q[3][0], q[3][1], q[3][2] } };
        const float A[4][2] = { { q[0][3], q[0][4] }, { q[1][3], q[1][4] }, { q[2][3], q[2][4] }, { q[3][3], q[3][4] } };
        n = quad2(out, n, P, A, color);
    }
};

#include "client/renderer/tile/render_faces.inc"

int emitShadedBox(const World* w, int x, int y, int z, const float b[6], const int tex[6],
                  const int flips[6], bool noCulling, ChunkVertex* out, int n, unsigned int br) {
    FaceCtx fc;
    fc.sx0 = b[0]; fc.sy0 = b[1]; fc.sz0 = b[2]; fc.sx1 = b[3]; fc.sy1 = b[4]; fc.sz1 = b[5];
    fc.out = out; fc.n = n; fc.k = 0;
    auto culled = [&](int dx, int dy, int dz, bool atWall) {
        return !noCulling && atWall && isOpaque(worldBlock(w, x + dx, y + dy, z + dz));
    };
    if (!culled(0, -1, 0, b[1] <= 0)) { fc.color = tinted(br, 0.5f, 0.5f, 0.5f); lce_renderFaceDown(fc, x, y, z, tex[0], flips[0]); }
    if (!culled(0, 1, 0, b[4] >= 1))  { fc.color = br;                          lce_renderFaceUp(fc, x, y, z, tex[1], flips[1]); }
    if (!culled(0, 0, -1, b[2] <= 0)) { fc.color = tinted(br, 0.8f, 0.8f, 0.8f); lce_renderNorth(fc, x, y, z, tex[2], flips[2]); }
    if (!culled(0, 0, 1, b[5] >= 1))  { fc.color = tinted(br, 0.8f, 0.8f, 0.8f); lce_renderSouth(fc, x, y, z, tex[3], flips[3]); }
    if (!culled(-1, 0, 0, b[0] <= 0)) { fc.color = tinted(br, 0.6f, 0.6f, 0.6f); lce_renderWest(fc, x, y, z, tex[4], flips[4]); }
    if (!culled(1, 0, 0, b[3] >= 1))  { fc.color = tinted(br, 0.6f, 0.6f, 0.6f); lce_renderEast(fc, x, y, z, tex[5], flips[5]); }
    return fc.n;
}

void pistonFlips(int facing, int f[6]) {
    for (int i = 0; i < 6; i++) f[i] = FLIP_NONE;
    switch (facing) {
        case 0: f[2] = f[3] = f[5] = f[4] = FLIP_180; break;
        case 2: f[5] = FLIP_CW;  f[4] = FLIP_CCW; break;
        case 3: f[5] = FLIP_CCW; f[4] = FLIP_CW;  f[1] = f[0] = FLIP_180; break;
        case 4: f[2] = FLIP_CW;  f[3] = FLIP_CCW; f[1] = FLIP_CCW; f[0] = FLIP_CW; break;
        case 5: f[2] = FLIP_CCW; f[3] = FLIP_CW;  f[1] = FLIP_CW;  f[0] = FLIP_CCW; break;
    }
}

static const int OPPOSITE[6] = { 1, 0, 3, 2, 5, 4 };

void pistonBaseTextures(bool sticky, int data, bool shortened, int tex[6]) {
    const int facing = data & 7;
    for (int f = 0; f < 6; f++) {
        if (facing > 5)                    tex[f] = sticky ? TEX_piston_top_sticky : TEX_piston_top;
        else if (f == facing)              tex[f] = ((data & 8) || shortened) ? TEX_piston_inner_top
                                                     : (sticky ? TEX_piston_top_sticky : TEX_piston_top);
        else if (f == OPPOSITE[facing])    tex[f] = TEX_piston_bottom;
        else                               tex[f] = TEX_piston_side;
    }
}

int emitPistonBase(const World* w, int x, int y, int z, unsigned char id, unsigned char data,
                   bool forceExtended, bool noCulling, ChunkVertex* out, int n, unsigned int br) {
    const bool extended = forceExtended || (data & 8) != 0;
    const int facing = data & 7;
    const float t = 4.0f / 16.0f;
    float b[6] = { 0, 0, 0, 1, 1, 1 };
    if (extended) switch (facing) {
        case 0: b[1] = t; break;     case 1: b[4] = 1 - t; break;
        case 2: b[2] = t; break;     case 3: b[5] = 1 - t; break;
        case 4: b[0] = t; break;     case 5: b[3] = 1 - t; break;
    }
    int flips[6]; pistonFlips(facing > 5 ? 1 : facing, flips);
    int tex[6]; pistonBaseTextures(id == BLOCK_PISTON_STICKY, data, extended, tex);
    return emitShadedBox(w, x, y, z, b, tex, flips, noCulling, out, n, br);
}

static int arm(ChunkVertex* out, int n, int kind, float x0, float x1, float y0, float y1, float z0, float z1,
               unsigned int c, float armLengthPixels) {
    const int T = TEX_piston_side;
    const float u00 = U(T, 0), v00 = V(T, 0), u11 = U(T, armLengthPixels), v11 = V(T, 4.0f);
    if (kind == 0) {
        const float P[4][3] = { { x0, y1, z0 }, { x0, y0, z0 }, { x1, y0, z1 }, { x1, y1, z1 } };
        const float A[4][2] = { { u11, v00 }, { u00, v00 }, { u00, v11 }, { u11, v11 } };
        return quad2(out, n, P, A, c);
    }
    if (kind == 1) {
        const float P[4][3] = { { x0, y0, z1 }, { x0, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 } };
        const float A[4][2] = { { u11, v00 }, { u00, v00 }, { u00, v11 }, { u11, v11 } };
        return quad2(out, n, P, A, c);
    }
    const float P[4][3] = { { x1, y0, z0 }, { x0, y0, z0 }, { x0, y1, z1 }, { x1, y1, z1 } };
    const float A[4][2] = { { u11, v00 }, { u00, v00 }, { u00, v11 }, { u11, v11 } };
    return quad2(out, n, P, A, c);
}

int emitPistonHead(const World* w, int x, int y, int z, unsigned char data, bool fullArm, bool noCulling,
                   int overrideTop, ChunkVertex* out, int n, unsigned int br) {
    const int facing = data & 7;
    const float t = 4.0f / 16.0f;
    const float le = (8.0f - 2.0f) / 16.0f, re = (8.0f + 2.0f) / 16.0f;
    const float armLength = fullArm ? 1.0f : 0.5f, armPx = fullArm ? 16.0f : 8.0f;
    int flips[6]; pistonFlips(facing, flips);
    int tex[6];
    for (int f = 0; f < 6; f++) {
        if (f == facing)                        tex[f] = overrideTop >= 0 ? overrideTop : ((data & 8) ? TEX_piston_top_sticky : TEX_piston_top);
        else if (facing < 6 && f == OPPOSITE[facing]) tex[f] = TEX_piston_top;
        else                                    tex[f] = TEX_piston_side;
    }
    float b[6];
    const float X = (float)x, Y = (float)y, Z = (float)z;
    auto sh = [&](float r) { return tinted(br, r, r, r); };
    switch (facing) {
        case 0: { const float s[6] = { 0, 0, 0, 1, t, 1 }; for (int i = 0; i < 6; i++) b[i] = s[i];
            n = emitShadedBox(w, x, y, z, b, tex, flips, noCulling, out, n, br);
            n = arm(out, n, 0, X + le, X + re, Y + t, Y + t + armLength, Z + re, Z + re, sh(0.8f), armPx);
            n = arm(out, n, 0, X + re, X + le, Y + t, Y + t + armLength, Z + le, Z + le, sh(0.8f), armPx);
            n = arm(out, n, 0, X + le, X + le, Y + t, Y + t + armLength, Z + le, Z + re, sh(0.6f), armPx);
            n = arm(out, n, 0, X + re, X + re, Y + t, Y + t + armLength, Z + re, Z + le, sh(0.6f), armPx);
            break; }
        case 1: { const float s[6] = { 0, 1 - t, 0, 1, 1, 1 }; for (int i = 0; i < 6; i++) b[i] = s[i];
            n = emitShadedBox(w, x, y, z, b, tex, flips, noCulling, out, n, br);
            n = arm(out, n, 0, X + le, X + re, Y - t + 1 - armLength, Y - t + 1, Z + re, Z + re, sh(0.8f), armPx);
            n = arm(out, n, 0, X + re, X + le, Y - t + 1 - armLength, Y - t + 1, Z + le, Z + le, sh(0.8f), armPx);
            n = arm(out, n, 0, X + le, X + le, Y - t + 1 - armLength, Y - t + 1, Z + le, Z + re, sh(0.6f), armPx);
            n = arm(out, n, 0, X + re, X + re, Y - t + 1 - armLength, Y - t + 1, Z + re, Z + le, sh(0.6f), armPx);
            break; }
        case 2: { const float s[6] = { 0, 0, 0, 1, 1, t }; for (int i = 0; i < 6; i++) b[i] = s[i];
            n = emitShadedBox(w, x, y, z, b, tex, flips, noCulling, out, n, br);
            n = arm(out, n, 1, X + le, X + le, Y + re, Y + le, Z + t, Z + t + armLength, sh(0.6f), armPx);
            n = arm(out, n, 1, X + re, X + re, Y + le, Y + re, Z + t, Z + t + armLength, sh(0.6f), armPx);
            n = arm(out, n, 1, X + le, X + re, Y + le, Y + le, Z + t, Z + t + armLength, sh(0.5f), armPx);
            n = arm(out, n, 1, X + re, X + le, Y + re, Y + re, Z + t, Z + t + armLength, br, armPx);
            break; }
        case 3: { const float s[6] = { 0, 0, 1 - t, 1, 1, 1 }; for (int i = 0; i < 6; i++) b[i] = s[i];
            n = emitShadedBox(w, x, y, z, b, tex, flips, noCulling, out, n, br);
            n = arm(out, n, 1, X + le, X + le, Y + re, Y + le, Z - t + 1 - armLength, Z - t + 1, sh(0.6f), armPx);
            n = arm(out, n, 1, X + re, X + re, Y + le, Y + re, Z - t + 1 - armLength, Z - t + 1, sh(0.6f), armPx);
            n = arm(out, n, 1, X + le, X + re, Y + le, Y + le, Z - t + 1 - armLength, Z - t + 1, sh(0.5f), armPx);
            n = arm(out, n, 1, X + re, X + le, Y + re, Y + re, Z - t + 1 - armLength, Z - t + 1, br, armPx);
            break; }
        case 4: { const float s[6] = { 0, 0, 0, t, 1, 1 }; for (int i = 0; i < 6; i++) b[i] = s[i];
            n = emitShadedBox(w, x, y, z, b, tex, flips, noCulling, out, n, br);
            n = arm(out, n, 2, X + t, X + t + armLength, Y + le, Y + le, Z + re, Z + le, sh(0.5f), armPx);
            n = arm(out, n, 2, X + t, X + t + armLength, Y + re, Y + re, Z + le, Z + re, br, armPx);
            n = arm(out, n, 2, X + t, X + t + armLength, Y + le, Y + re, Z + le, Z + le, sh(0.6f), armPx);
            n = arm(out, n, 2, X + t, X + t + armLength, Y + re, Y + le, Z + re, Z + re, sh(0.6f), armPx);
            break; }
        default: { const float s[6] = { 1 - t, 0, 0, 1, 1, 1 }; for (int i = 0; i < 6; i++) b[i] = s[i];
            n = emitShadedBox(w, x, y, z, b, tex, flips, noCulling, out, n, br);
            n = arm(out, n, 2, X - t + 1 - armLength, X - t + 1, Y + le, Y + le, Z + re, Z + le, sh(0.5f), armPx);
            n = arm(out, n, 2, X - t + 1 - armLength, X - t + 1, Y + re, Y + re, Z + le, Z + re, br, armPx);
            n = arm(out, n, 2, X - t + 1 - armLength, X - t + 1, Y + le, Y + re, Z + le, Z + le, sh(0.6f), armPx);
            n = arm(out, n, 2, X - t + 1 - armLength, X - t + 1, Y + re, Y + le, Z + re, Z + re, sh(0.6f), armPx);
            break; }
    }
    return n;
}

}

int redstoneEmitPistonBase(const World* w, int x, int y, int z, unsigned char id, unsigned char data,
                           bool forceExtended, ChunkVertex* out, int n, unsigned int br) {
    return emitPistonBase(w, x, y, z, id, data, forceExtended, true, out, n, br);
}
int redstoneEmitPistonHead(const World* w, int x, int y, int z, unsigned char data, bool fullArm,
                           int overrideTop, ChunkVertex* out, int n, unsigned int br) {
    return emitPistonHead(w, x, y, z, data, fullArm, true, overrideTop, out, n, br);
}

const int REDSTONE_MAX_VERTS = 256;

int emitRedstone(const World* w, int gx, int y, int gz, unsigned char id, unsigned char data,
                 ChunkVertex* out, int n, unsigned int bright) {
    if (!out) return n + REDSTONE_MAX_VERTS;
    switch (id) {
        case BLOCK_REDSTONE_WIRE: return emitDust(w, gx, y, gz, data, out, n, bright);
        case BLOCK_LEVER:         return emitLever(w, gx, y, gz, data, out, n, bright);
        case BLOCK_REPEATER_OFF:
        case BLOCK_REPEATER_ON:   return emitDiode(w, gx, y, gz, id, data, out, n, bright);
        case BLOCK_COMPARATOR:    return emitComparator(w, gx, y, gz, id, data, out, n, bright);
        case BLOCK_HOPPER:        return emitHopper(w, gx, y, gz, id, data, out, n, bright);
        case BLOCK_BEACON:        return emitBeacon(w, gx, y, gz, out, n);
        case BLOCK_PISTON:
        case BLOCK_PISTON_STICKY: return emitPistonBase(w, gx, y, gz, id, data, false, false, out, n, bright);
        case BLOCK_REDSTONE_TORCH_OFF:
        case BLOCK_REDSTONE_TORCH_ON: return emitRedTorch(gx, y, gz, id, data, out, n, bright);
        case BLOCK_TRIPWIRE:      return emitTripwire(w, gx, y, gz, data, out, n, bright);
        case BLOCK_TRIPWIRE_HOOK: return emitTripwireSource(w, gx, y, gz, data, out, n, bright);
        case BLOCK_PISTON_HEAD:   return emitPistonHead(w, gx, y, gz, data, true, false, -1, out, n, bright);
        default: {

            float b[TILE_MAX_BOXES][6];
            const int nb = tileShapeBoxes(w, gx, y, gz, id, data, b);
            for (int i = 0; i < nb; i++) {
                const float x0 = b[i][0] - gx, y0 = b[i][1] - y, z0 = b[i][2] - gz;
                const float x1 = b[i][3] - gx, y1 = b[i][4] - y, z1 = b[i][5] - gz;
                n = emitPartialBox(w, gx, y, gz, id, data, x0, y0, z0, x1, y1, z1,
                                   boxBoundaryMask(x0, y0, z0, x1, y1, z1), 0, out, n);
            }
            return n;
        }
    }
}
