
#include "render/render_manager.h"
#include "client/renderer/entity/silverfish_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/mob.h"
#include <math.h>
#include <stdlib.h>

static const float PIF     = 3.14159265f;
static const float DEG2RAD = PIF / 180.0f;

enum { BODY_COUNT = 7, LAYER0 = BODY_COUNT, P_COUNT = BODY_COUNT + 3 };
static const int BODY_SIZES[BODY_COUNT][3] = { {3,2,2}, {4,3,2}, {6,4,3}, {3,3,3}, {2,2,3}, {2,1,2}, {1,1,2} };
static const int BODY_TEXS[BODY_COUNT][2]  = { {0,0}, {0,4}, {0,9}, {0,16}, {0,22}, {11,0}, {13,4} };
static MobPart parts[P_COUNT];
static bool    g_built = false;

static void box(MobPart& p, float x0, float y0, float z0, int w, int h, int d, int tx, int ty,
                float px, float py, float pz) {
    mobBuildBox(p.base, x0, y0, z0, x0 + w, y0 + h, z0 + d, tx, ty, w, h, d, false, 0);
    p.px = px; p.py = py; p.pz = pz;
}

static void build() {
    if (g_built) return;
    float zPlacement[BODY_COUNT];
    float placement = -3.5f;
    for (int i = 0; i < BODY_COUNT; i++) {
        const int* s = BODY_SIZES[i];
        box(parts[i], s[0] * -0.5f, 0, s[2] * -0.5f, s[0], s[1], s[2], BODY_TEXS[i][0], BODY_TEXS[i][1],
            0.0f, 24.0f - (float)s[1], placement);
        zPlacement[i] = placement;
        if (i < BODY_COUNT - 1) placement += (s[2] + BODY_SIZES[i + 1][2]) * 0.5f;
    }
    box(parts[LAYER0],     -5, 0, BODY_SIZES[2][2] * -0.5f, 10, 8, BODY_SIZES[2][2], 20, 0,  0, 24 - 8, zPlacement[2]);
    box(parts[LAYER0 + 1], -3, 0, BODY_SIZES[4][2] * -0.5f, 6, 4, BODY_SIZES[4][2], 20, 11, 0, 24 - 4, zPlacement[4]);
    box(parts[LAYER0 + 2], -3, 0, BODY_SIZES[4][2] * -0.5f, 6, 5, BODY_SIZES[1][2], 20, 18, 0, 24 - 5, zPlacement[1]);

    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

static void setupRotations(Mob* mob, float ibody, float a) {
    g_renderer.MatrixRotateY((180.0f - ibody) * DEG2RAD);
    if (mob->deathTime > 0) {
        float fall = sqrtf(((mob->deathTime + a - 1.0f) / 20.0f) * 1.6f);
        if (fall > 1.0f) fall = 1.0f;
        g_renderer.MatrixRotateZ(fall * 180.0f * DEG2RAD);
    }
}

SilverfishRenderer::SilverfishRenderer() : haveTex(false) {
    shadowRadius = 0.3f; shadowStrength = 1.0f;
}

void SilverfishRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!haveTex) { haveTex = textureLoad16("data/images/mob/silverfish.png", &tex, TEX_FMT_5551); if (!haveTex) return; }
    build();
    Mob* mob = (Mob*)e;
    MobAnim m = mobAnimSetup(mob, rot, a);

    const float bob = (float)mob->tickCount + a;
    for (int i = 0; i < BODY_COUNT; i++) {
        parts[i].xRot = parts[i].zRot = 0;
        parts[i].yRot = cosf(bob * 0.9f + i * 0.15f * PIF) * PIF * 0.05f * (1 + abs(i - 2));
        parts[i].px   = sinf(bob * 0.9f + i * 0.15f * PIF) * PIF * 0.2f * abs(i - 2);
    }
    for (int i = LAYER0; i < P_COUNT; i++) parts[i].xRot = parts[i].zRot = 0;
    parts[LAYER0].yRot     = parts[2].yRot;
    parts[LAYER0 + 1].yRot = parts[4].yRot; parts[LAYER0 + 1].px = parts[4].px;
    parts[LAYER0 + 2].yRot = parts[1].yRot; parts[LAYER0 + 2].px = parts[1].px;

    mobRenderParts(mob, parts, P_COUNT, &tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, 1.0f, 0.0f, -1, -1.0f, setupRotations);
}
