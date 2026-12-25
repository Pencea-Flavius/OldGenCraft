
#include "render/render_manager.h"
#include "client/renderer/entity/squid_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/animal/squid.h"
#include "gpu/texture.h"
#include <math.h>

static const float DEG2RAD = 3.14159265f / 180.0f;
static const float PIF = 3.14159265f;

enum { P_BODY, P_TENTACLE0, P_COUNT = P_TENTACLE0 + 8 };
static MobPart parts[P_COUNT];
static bool    g_built = false;
static Texture g_tex;
static bool    g_have  = false;

static void build() {
    if (g_built) return;
    const int yoffs = -16;

    mobBuildBox(parts[P_BODY].base, -6, -8, -6, 6, 8, 6, 0, 0, 12, 16, 12, false, 0);
    parts[P_BODY].px = 0; parts[P_BODY].py = (8 + 16) + yoffs; parts[P_BODY].pz = 0;
    for (int i = 0; i < 8; i++) {
        MobPart& t = parts[P_TENTACLE0 + i];

        mobBuildBox(t.base, -1, 0, -1, 1, 18, 1, 48, 0, 2, 18, 2, false, 0);
        float angle = i * PIF * 2.0f / 8;
        t.px = cosf(angle) * 5;
        t.pz = sinf(angle) * 5;
        t.py = (float)(31 + yoffs);
        t.yRot = i * PIF * -2.0f / 8 + PIF * .5f;
        t.xRot = 0; t.zRot = 0;
    }

    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

static void squidSetupRotations(Mob* m, float bodyRot, float a) {
    Squid* mob = (Squid*)m;
    float bodyXRot = mob->xBodyRotO + (mob->xBodyRot - mob->xBodyRotO) * a;
    float bodyZRot = mob->zBodyRotO + (mob->zBodyRot - mob->zBodyRotO) * a;

    RenderVec3 up = { 0, 0.5f, 0 }; g_renderer.MatrixTranslateV(&up);
    g_renderer.MatrixRotateY((180 - bodyRot) * DEG2RAD);
    g_renderer.MatrixRotateX(bodyXRot * DEG2RAD);
    g_renderer.MatrixRotateY(bodyZRot * DEG2RAD);
    RenderVec3 down = { 0, -1.2f, 0 }; g_renderer.MatrixTranslateV(&down);
}

SquidRenderer::SquidRenderer() { shadowRadius = 0.7f; shadowStrength = 1.0f; }

void SquidRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!g_have) { g_have = textureLoad16("data/images/mob/squid.png", &g_tex, TEX_FMT_5551); if (!g_have) return; }
    build();
    Mob*   mob = (Mob*)e;
    Squid* sq  = (Squid*)e;

    MobAnim m = mobAnimSetup(mob, rot, a);

    float bob = sq->oldTentacleAngle + (sq->tentacleAngle - sq->oldTentacleAngle) * a;
    for (int i = 0; i < 8; i++) parts[P_TENTACLE0 + i].xRot = bob;

    mobRenderParts(mob, parts, P_COUNT, &g_tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, 1.0f, 0.0f, -1, -1.0f, squidSetupRotations);
}
