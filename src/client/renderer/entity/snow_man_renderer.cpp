
#include "render/render_manager.h"
#include "client/renderer/entity/snow_man_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/item_model.h"
#include "world/entity/mob.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include <math.h>

static const float PI = 3.14159265f;
static const float DEG2RAD = PI / 180.0f;

enum { P_PIECE1, P_PIECE2, P_HEAD, P_ARM1, P_ARM2, P_COUNT };
static MobPart parts[P_COUNT];
static bool    g_built = false;

static void build() {
    if (g_built) return;
    const float yOffset = 4, g = 0;

    mobBuildBox(parts[P_HEAD].base, -4, -8, -4, 4, 0, 4, 0, 0, 8, 8, 8, false, g - 0.5f, 64, 64);
    parts[P_HEAD].px = 0; parts[P_HEAD].py = 0 + yOffset; parts[P_HEAD].pz = 0;
    for (int i = P_ARM1; i <= P_ARM2; i++) {
        mobBuildBox(parts[i].base, -1, 0, -1, 11, 2, 1, 32, 0, 12, 2, 2, false, g - 0.5f, 64, 64);
        parts[i].px = 0; parts[i].py = 0 + yOffset + 9 - 7; parts[i].pz = 0;
    }
    mobBuildBox(parts[P_PIECE1].base, -5, -10, -5, 5, 0, 5, 0, 16, 10, 10, 10, false, g - 0.5f, 64, 64);
    parts[P_PIECE1].px = 0; parts[P_PIECE1].py = 0 + yOffset + 9; parts[P_PIECE1].pz = 0;
    mobBuildBox(parts[P_PIECE2].base, -6, -12, -6, 6, 0, 6, 0, 36, 12, 12, 12, false, g - 0.5f, 64, 64);
    parts[P_PIECE2].px = 0; parts[P_PIECE2].py = 0 + yOffset + 20; parts[P_PIECE2].pz = 0;
    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

static void pumpkinHead(Mob* , MobPart* p, float , unsigned int light) {

    RenderVec3 s16 = { 16.0f, 16.0f, 16.0f }; g_renderer.MatrixScaleV(&s16);
    g_renderer.MatrixPush();

    const MobPart& h = p[P_HEAD];
    { RenderVec3 t = { h.px / 16.0f, h.py / 16.0f, h.pz / 16.0f }; g_renderer.MatrixTranslateV(&t); }
    if (h.zRot != 0.0f) g_renderer.MatrixRotateZ(h.zRot);
    if (h.yRot != 0.0f) g_renderer.MatrixRotateY(h.yRot);
    if (h.xRot != 0.0f) g_renderer.MatrixRotateX(h.xRot);
    const float s = 10 / 16.0f;
    { RenderVec3 t = { -0 / 16.0f, -5.5f / 16.0f, 0 / 16.0f }; g_renderer.MatrixTranslateV(&t); }
    g_renderer.MatrixRotateY(90 * DEG2RAD);
    { RenderVec3 sc = { s, -s, s }; g_renderer.MatrixScaleV(&sc); }

    g_renderer.MatrixRotateY(90 * DEG2RAD);
    static ItemModelRenderer s_model;
    if (s_model.buildShared(BLOCK_PUMPKIN, 0, light)) {
        RenderVec3 c = { -0.5f, -150.5f, -0.5f };
        g_renderer.MatrixTranslateV(&c);
        g_renderer.StateSetFaceCull(false);
        g_renderer.StateSetBlendEnable(false);
        s_model.drawShared(true);
    }
    g_renderer.MatrixPop();
}

SnowManRenderer::SnowManRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void SnowManRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static Texture tex;
    static bool haveTex = false, tried = false;
    if (!tried) { tried = true; haveTex = textureLoad16("data/images/mob/snowman.png", &tex, TEX_FMT_5551); }
    if (!haveTex) return;
    build();
    Mob* mob = (Mob*)e;
    MobAnim m = mobAnimSetup(mob, rot, a);

    MobPart* p = parts;
    p[P_HEAD].yRot = m.headYaw * DEG2RAD;
    p[P_HEAD].xRot = -m.pitch * DEG2RAD;
    p[P_PIECE1].yRot = (m.headYaw * DEG2RAD) * 0.25f;

    float s = sinf(p[P_PIECE1].yRot);
    float c = cosf(p[P_PIECE1].yRot);

    p[P_ARM1].zRot = 1;
    p[P_ARM2].zRot = -1;
    p[P_ARM1].yRot = 0 + p[P_PIECE1].yRot;
    p[P_ARM2].yRot = PI + p[P_PIECE1].yRot;

    p[P_ARM1].px = (c) * 5;
    p[P_ARM1].pz = (-s) * 5;

    p[P_ARM2].px = (-c) * 5;
    p[P_ARM2].pz = (s) * 5;

    mobRenderParts(mob, parts, P_COUNT, &tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, 1.0f, 0.0f, -1, -1.0f, 0, false, pumpkinHead);
}
