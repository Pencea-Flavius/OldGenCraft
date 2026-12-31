
#include "world/level/dimension.h"
#include "world/level/local_players.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tiles.h"
#include <math.h>
#include <string.h>

#include <malloc.h>

unsigned int g_brightColor[16];

float g_brightRamp[16];
float g_blockRamp[16];

float g_gameRamp[16];

float g_brightGamma = 0.0f;
bool g_nightVision = false;
PLAYER_STATE(g_nightVision)

static void rampBuild(void) {
    const float amb = 0.05f;
    for (int i = 0; i <= 15; i++) {
        float v = 1.0f - i / 16.0f;
        float b = ((1.0f - v) / (v * 3.0f + 1.0f)) * (1.0f - amb) + amb * 3.0f;

        if (!dimIsNether() && !dimIsEnd()) {
            const float lv = 1.0f - i / 15.0f;
            b = ((1.0f - lv) / (lv * 3.0f + 1.0f)) * 0.96f + 0.03f;
        }

        if (dimIsNether()) {
            const float hv = 1.0f - i / 15.0f, hamb = 0.10f;
            const float rampB = ((1.0f - hv) / (hv * 3.0f + 1.0f)) * (1.0f - hamb) + hamb;
            const float sd = 0.2f, sky = hamb * (sd * 0.95f + 0.05f);
            const float block = rampB * 1.5f;
            float rgb[3] = {
                sky * (sd * 0.65f + 0.35f) + block,
                sky * (sd * 0.65f + 0.35f) + block * ((block * 0.6f + 0.4f) * 0.6f + 0.4f),
                sky + block * ((block * block) * 0.6f + 0.4f),
            };
            for (int k = 0; k < 3; k++) {
                float c = rgb[k] * 0.96f + 0.03f; if (c > 1.0f) c = 1.0f;
                c = c * 0.96f + 0.03f;            if (c > 1.0f) c = 1.0f;
                rgb[k] = c;
            }
            b = 0.299f * rgb[0] + 0.587f * rgb[1] + 0.114f * rgb[2];
        } else if (dimIsEnd()) {

            const float ev = 1.0f - i / 15.0f;
            const float rampB = (1.0f - ev) / (ev * 3.0f + 1.0f);
            const float block = rampB * 1.5f;
            float rgb[3] = {
                0.22f + block * 0.75f,
                0.28f + block * ((block * 0.6f + 0.4f) * 0.6f + 0.4f) * 0.75f,
                0.25f + block * ((block * block) * 0.6f + 0.4f) * 0.75f,
            };
            for (int k = 0; k < 3; k++) {
                float c = rgb[k]; if (c > 1.0f) c = 1.0f;
                c = c * 0.96f + 0.03f; if (c > 1.0f) c = 1.0f;
                rgb[k] = c;
            }
            b = 0.299f * rgb[0] + 0.587f * rgb[1] + 0.114f * rgb[2];
        }
        if (b > 1.0f) b = 1.0f;
        if (b < 0.0f) b = 0.0f;
        g_gameRamp[i] = b;

        const float block = dimIsNether() || dimIsEnd() ? b : lightBlockTerm(i, 0.03f);
        g_blockRamp[i] = brightGammaApply(block, g_brightGamma);
        b = brightGammaApply(b, g_brightGamma);
        unsigned int c = (unsigned int)(b * 255.0f + 0.5f);
        g_brightColor[i] = 0xFF000000u | (c << 16) | (c << 8) | c;
        g_brightRamp[i] = b;
    }

    for (int k = 0; k < 256; k++)
        lightKeyNormal(g_brightRamp[k >> 4], g_blockRamp[k & 15], g_brightRamp[0], g_keyNormal[k]);
}

signed char g_keyNormal[256][3];

#if MAX_LOCAL_PLAYERS > 1
static struct Ramps { unsigned int col[16]; float bright[16], block[16], game[16]; signed char key[256][3]; } s_ramps[3];
static const int NO_RAMP = 99;
static int s_rampLook = NO_RAMP;
const KeyNormals& keyNormalsAt(int x) { return g_dimSplit ? s_ramps[dimAtX(x) + 1].key : g_keyNormal; }
void chunkRampGame(int dim) { memcpy(g_gameRamp, s_ramps[dim + 1].game, sizeof g_gameRamp); }
void chunkRampLook(int dim) {
    if (dim == s_rampLook) return;
    s_rampLook = dim;
    const Ramps& r = s_ramps[dim + 1];
    memcpy(g_brightColor, r.col, sizeof r.col);
    memcpy(g_brightRamp, r.bright, sizeof r.bright);
    memcpy(g_blockRamp, r.block, sizeof r.block);
    memcpy(g_keyNormal, r.key, sizeof r.key);
}
void chunkInitBrightRamp(void) {
    if (!g_dimSplit) { rampBuild(); return; }
    const int was = g_dimension;
    for (int dim : DIM_ALL) {
        g_dimension = dim;
        rampBuild();
        Ramps& r = s_ramps[dim + 1];
        memcpy(r.col, g_brightColor, sizeof r.col);
        memcpy(r.bright, g_brightRamp, sizeof r.bright);
        memcpy(r.block, g_blockRamp, sizeof r.block);
        memcpy(r.game, g_gameRamp, sizeof r.game);
        memcpy(r.key, g_keyNormal, sizeof r.key);
    }
    g_dimension = was;
    s_rampLook = NO_RAMP;
    chunkRampGame(was);
    chunkRampLook(was);
}
#else
void chunkRampGame(int) {}
void chunkRampLook(int) {}
void chunkInitBrightRamp(void) { rampBuild(); }
#endif

const signed char kFaceNeighbor[6][3] = {
    {-1,0,0}, {1,0,0}, {0,-1,0}, {0,1,0}, {0,0,-1}, {0,0,1},
};

const unsigned int kFaceShade[6] = {
    0xFF999999u,
    0xFF999999u,
    0xFF7F7F7Fu,
    0xFFFFFFFFu,
    0xFFCCCCCCu,
    0xFFCCCCCCu,
};

void tileForBlock(unsigned char id, unsigned char data, int f, int* col, int* row, unsigned int* tint) {
    Tile::tiles[id]->getTexture(data, f, col, row, tint);
}
