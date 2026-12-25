
#include "render/render_manager.h"
#include "client/renderer/entity/villager_golem_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/item_model.h"
#include "world/entity/animal/villager_golem.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include <math.h>

static const float PI = 3.14159265f;
static const float DEG2RAD = PI / 180.0f;

enum { P_HEAD, P_NOSE, P_BODY, P_WAIST, P_LEG0, P_LEG1, P_ARM0, P_ARM1, P_COUNT };
static MobPart parts[P_COUNT];
static bool    g_built = false;

static void setPos(MobPart& p, float x, float y, float z) { p.px = x; p.py = y; p.pz = z; }

static void build() {
    if (g_built) return;
    const float g = 0.0f, yOffset = -7.0f;
    const float T = 128;
    mobBuildBox(parts[P_HEAD].base, -4, -12, -5.5f, 4, -2, 2.5f, 0, 0, 8, 10, 8, false, g, T, T);
    mobBuildBox(parts[P_NOSE].base, -1, -5.0f, -7.5f, 1, -1, -5.5f, 24, 0, 2, 4, 2, false, g, T, T);
    setPos(parts[P_HEAD], 0, 0 + yOffset, -2);
    setPos(parts[P_NOSE], 0, 0 + yOffset, -2);
    mobBuildBox(parts[P_BODY].base, -9, -2, -6, 9, 10, 5, 0, 40, 18, 12, 11, false, g, T, T);
    mobBuildBox(parts[P_WAIST].base, -4.5f, 10, -3, 4.5f, 15, 3, 0, 70, 9, 5, 6, false, g + 0.5f, T, T);
    setPos(parts[P_BODY], 0, 0 + yOffset, 0);
    setPos(parts[P_WAIST], 0, 0 + yOffset, 0);
    mobBuildBox(parts[P_ARM0].base, -13, -2.5f, -3, -9, 27.5f, 3, 60, 21, 4, 30, 6, false, g, T, T);
    setPos(parts[P_ARM0], 0, -7, 0);
    mobBuildBox(parts[P_ARM1].base, 9, -2.5f, -3, 13, 27.5f, 3, 60, 58, 4, 30, 6, false, g, T, T);
    setPos(parts[P_ARM1], 0, -7, 0);
    mobBuildBox(parts[P_LEG0].base, -3.5f, -3, -3, 2.5f, 13, 2, 37, 0, 6, 16, 5, false, g, T, T);
    setPos(parts[P_LEG0], -4.0f, 18 + yOffset, 0);

    mobBuildBox(parts[P_LEG1].base, -3.5f, -3, -3, 2.5f, 13, 2, 60, 0, 6, 16, 5, true, g, T, T);
    setPos(parts[P_LEG1], 5.0f, 18 + yOffset, 0);
    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

static float triangleWave(float bob, float period) {
    return (fabsf(fmodf(bob, period) - period * 0.5f) - period * 0.25f) / (period * 0.25f);
}

static void setupRotations(Mob* mob, float ibody, float a) {
    g_renderer.MatrixRotateY((180.0f - ibody) * DEG2RAD);
    if (mob->deathTime > 0) {
        float fall = sqrtf(((mob->deathTime + a - 1.0f) / 20.0f) * 1.6f);
        if (fall > 1.0f) fall = 1.0f;
        g_renderer.MatrixRotateZ(fall * 90.0f * DEG2RAD);
    }
    if (mob->walkAnimSpeed < 0.01) return;
    float p = 13;
    float wp = mob->walkAnimPos - mob->walkAnimSpeed * (1 - a) + 6;
    float tw = (fabsf(fmodf(wp, p) - p * 0.5f) - p * 0.25f) / (p * 0.25f);
    g_renderer.MatrixRotateZ(6.5f * tw * DEG2RAD);
}

static void offeredRose(Mob* mob, MobPart* p, float , unsigned int light) {
    VillagerGolem* vg = (VillagerGolem*)mob;
    if (vg->getOfferFlowerTick() == 0) return;

    RenderVec3 s16 = { 16.0f, 16.0f, 16.0f }; g_renderer.MatrixScaleV(&s16);
    g_renderer.MatrixPush();

    g_renderer.MatrixRotateX((5 + 180 * p[P_ARM0].xRot / PI) * DEG2RAD);
    { RenderVec3 t = { -11 / 16.0f, 20 / 16.0f, -15 / 16.0f }; g_renderer.MatrixTranslateV(&t); }
    g_renderer.MatrixRotateX(90 * DEG2RAD);
    const float s = 0.8f;
    { RenderVec3 sc = { s, -s, s }; g_renderer.MatrixScaleV(&sc); }

    static ItemModelRenderer s_model;
    if (s_model.buildShared(BLOCK_ROSE, 0, light)) {
        RenderVec3 c = { -0.5f, -150.5f, -0.5f };
        g_renderer.MatrixTranslateV(&c);
        g_renderer.StateSetFaceCull(false);
        s_model.drawShared(true);
    }
    g_renderer.MatrixPop();
}

VillagerGolemRenderer::VillagerGolemRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void VillagerGolemRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static Texture tex;
    static bool haveTex = false, tried = false;
    if (!tried) { tried = true; haveTex = textureLoad16("data/images/mob/villager_golem.png", &tex, TEX_FMT_5551); }
    if (!haveTex) return;
    build();
    VillagerGolem* vg = (VillagerGolem*)e;
    MobAnim m = mobAnimSetup(vg, rot, a);
    const float time = m.pos, r = m.speed;
    MobPart* p = parts;

    int attackTick = vg->getAttackAnimationTick();
    if (attackTick > 0) {
        p[P_ARM0].xRot = (-2.0f + 1.5f * triangleWave(attackTick - a, 10));
        p[P_ARM1].xRot = (-2.0f + 1.5f * triangleWave(attackTick - a, 10));
    } else {
        int offerFlowerTick = vg->getOfferFlowerTick();
        if (offerFlowerTick > 0) {
            p[P_ARM0].xRot = -0.8f + 0.025f * triangleWave((float)offerFlowerTick, 70);
            p[P_ARM1].xRot = 0;
        } else {
            p[P_ARM0].xRot = (-0.2f + 1.5f * triangleWave(time, 13)) * r;
            p[P_ARM1].xRot = (-0.2f - 1.5f * triangleWave(time, 13)) * r;
        }
    }

    for (int i = P_HEAD; i <= P_NOSE; i++) {
        p[i].yRot = m.headYaw * DEG2RAD;
        p[i].xRot = -m.pitch * DEG2RAD;
    }
    p[P_LEG0].xRot = (-1.5f * triangleWave(time, 13)) * r;
    p[P_LEG1].xRot = (1.5f * triangleWave(time, 13)) * r;
    p[P_LEG0].yRot = 0;
    p[P_LEG1].yRot = 0;

    mobRenderParts(vg, parts, P_COUNT, &tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, 1.0f, 0.0f, -1, -1.0f, setupRotations, false, offeredRose);
}
