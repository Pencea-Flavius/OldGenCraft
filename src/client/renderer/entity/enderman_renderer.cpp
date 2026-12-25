
#include "render/render_manager.h"
#include "client/renderer/entity/enderman_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/item_model.h"
#include "world/entity/monster/enderman.h"
#include "world/level/chunk/chunk.h"
#include "world/level/levelgen/Random.h"
#include "platform/dcache.h"
#include <math.h>

static const float PIF = 3.14159265f;
static const float DEG2RAD = PIF / 180.0f;

enum { P_HEAD, P_JAW, P_BODY, P_ARM0, P_ARM1, P_LEG0, P_LEG1, P_COUNT };
static MobPart s_parts[P_COUNT];
static bool    s_built = false;

static void build() {
    if (s_built) return;
    const float yOffset = -14.0f, g = 0.0f;
    MobPart* p = s_parts;

    mobBuildBox(p[P_HEAD].base, -4, -8, -4,  4, 0, 4,  0,  0, 8, 8, 8, false, g);

    mobBuildBox(p[P_JAW].base,  -4, -8, -4,  4, 0, 4,  0, 16, 8, 8, 8, false, g - 0.5f);
    mobBuildBox(p[P_BODY].base, -4,  0, -2,  4, 12, 2, 32, 16, 8, 12, 4, false, g);
    mobBuildBox(p[P_ARM0].base, -1, -2, -1,  1, 28, 1, 56,  0, 2, 30, 2, false, g);
    mobBuildBox(p[P_ARM1].base, -1, -2, -1,  1, 28, 1, 56,  0, 2, 30, 2, true,  g);
    mobBuildBox(p[P_LEG0].base, -1,  0, -1,  1, 30, 1, 56,  0, 2, 30, 2, false, g);
    mobBuildBox(p[P_LEG1].base, -1,  0, -1,  1, 30, 1, 56,  0, 2, 30, 2, true,  g);
    for (int i = 0; i < P_COUNT; i++) { p[i].px = p[i].py = p[i].pz = 0; p[i].xRot = p[i].yRot = p[i].zRot = 0; p[i].head = false; }
    p[P_HEAD].py = yOffset; p[P_JAW].py = yOffset; p[P_BODY].py = yOffset;
    p[P_ARM0].px = -3; p[P_ARM0].py = 2 + yOffset;
    p[P_ARM1].px =  5; p[P_ARM1].py = 2 + yOffset;
    p[P_LEG0].px = -2; p[P_LEG0].py = 12 + yOffset;
    p[P_LEG1].px =  2; p[P_LEG1].py = 12 + yOffset;
    p[P_HEAD].head = p[P_JAW].head = true;
    dcacheFlush(s_parts, sizeof(s_parts));
    s_built = true;
}

static void carriedBlock(Mob* mob, MobPart* , float , unsigned int light) {
    Enderman* em = (Enderman*)mob;
    const int carry = em->getCarryingTile();
    if (carry <= 0) return;

    RenderVec3 s16 = { 16.0f, 16.0f, 16.0f }; g_renderer.MatrixScaleV(&s16);
    g_renderer.MatrixPush();
    const float s = 8 / 16.0f;
    { RenderVec3 t = { 0, 11 / 16.0f, -12 / 16.0f }; g_renderer.MatrixTranslateV(&t); }
    g_renderer.MatrixRotateX(20 * DEG2RAD);
    g_renderer.MatrixRotateY(45 * DEG2RAD);
    { RenderVec3 sc = { s, -s, s }; g_renderer.MatrixScaleV(&sc); }

    const unsigned char id = (unsigned char)carry;
    if (!isCrossShaped(id) && id != BLOCK_CACTUS) g_renderer.MatrixRotateY(90 * DEG2RAD);
    static ItemModelRenderer s_model;
    if (s_model.buildShared(id, (unsigned char)em->getCarryingData(), light)) {
        RenderVec3 c = { -0.5f, -150.5f, -0.5f };
        g_renderer.MatrixTranslateV(&c);
        g_renderer.StateSetFaceCull(false);
        g_renderer.StateSetBlendEnable(false);
        s_model.drawShared(true);
    }
    g_renderer.MatrixPop();
}

EndermanRenderer::EndermanRenderer() : haveTex(false), haveEyes(false) {
    shadowRadius = 0.5f; shadowStrength = 1.0f;
}

void EndermanRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!haveTex) { haveTex = textureLoad16("data/images/mob/enderman.png", &tex, TEX_FMT_5551); if (!haveTex) return; }
    if (!haveEyes) haveEyes = textureLoad16("data/images/mob/enderman_eyes.png", &eyes, TEX_FMT_5551);
    build();
    Enderman* em = (Enderman*)e;
    Mob* mob = (Mob*)e;
    MobPart* p = s_parts;
    const bool carrying = em->getCarryingTile() > 0;
    const bool creepy = em->isCreepy();

    if (creepy) {
        static Random s_rnd(0);
        const float d = 0.02f;
        x += s_rnd.nextGaussian() * d;
        z += s_rnd.nextGaussian() * d;
    }

    MobAnim m = mobAnimSetup(mob, rot, a);
    const float t = m.pos * 0.6662f, r = m.speed;

    p[P_HEAD].yRot = m.headYaw * DEG2RAD;
    p[P_HEAD].xRot = -m.pitch * DEG2RAD;
    p[P_HEAD].zRot = 0;
    p[P_ARM0].xRot = (cosf(t + PIF) * 2.0f) * r * 0.5f;
    p[P_ARM1].xRot = (cosf(t) * 2.0f) * r * 0.5f;
    p[P_ARM0].zRot = 0; p[P_ARM1].zRot = 0;
    p[P_LEG0].yRot = 0; p[P_LEG1].yRot = 0;
    if (mob->riding) {
        const float HALF_PI = PIF * 0.5f;
        p[P_ARM0].xRot += -HALF_PI * 0.4f; p[P_ARM1].xRot += -HALF_PI * 0.4f;
        p[P_LEG0].xRot = -HALF_PI * 0.8f;  p[P_LEG1].xRot = -HALF_PI * 0.8f;
        p[P_LEG0].yRot =  HALF_PI * 0.2f;  p[P_LEG1].yRot = -HALF_PI * 0.2f;
    } else {
        p[P_LEG0].xRot = (cosf(t) * 1.4f) * r;
        p[P_LEG1].xRot = (cosf(t + PIF) * 1.4f) * r;
    }
    p[P_ARM0].yRot = 0; p[P_ARM1].yRot = 0;
    {

        const float attackTime = mob->getAttackAnim(a);
        float swing = attackTime;
        p[P_BODY].yRot = sinf(sqrtf(swing) * PIF * 2.0f) * 0.2f;
        p[P_ARM0].pz =  sinf(p[P_BODY].yRot) * 5.0f;
        p[P_ARM0].px = -cosf(p[P_BODY].yRot) * 5.0f;
        p[P_ARM1].pz = -sinf(p[P_BODY].yRot) * 5.0f;
        p[P_ARM1].px =  cosf(p[P_BODY].yRot) * 5.0f;
        p[P_ARM0].yRot += p[P_BODY].yRot;
        p[P_ARM1].yRot += p[P_BODY].yRot;
        p[P_ARM1].xRot += p[P_BODY].yRot;
        swing = 1.0f - attackTime;
        swing *= swing; swing *= swing;
        swing = 1.0f - swing;
        float aa = sinf(swing * PIF);
        float bb = sinf(attackTime * PIF) * -(p[P_HEAD].xRot - 0.7f) * 0.75f;
        p[P_ARM0].xRot -= aa * 1.2f + bb;
        p[P_ARM0].yRot += p[P_BODY].yRot * 2.0f;
        p[P_ARM0].zRot = sinf(attackTime * PIF) * -0.4f;
    }
    p[P_BODY].xRot = 0.0f;
    {
        const float bob = (float)mob->tickCount + a;
        p[P_ARM0].zRot += cosf(bob * 0.09f) * 0.05f + 0.05f;
        p[P_ARM1].zRot -= cosf(bob * 0.09f) * 0.05f + 0.05f;
        p[P_ARM0].xRot += sinf(bob * 0.067f) * 0.05f;
        p[P_ARM1].xRot -= sinf(bob * 0.067f) * 0.05f;
    }

    const float yOffs = -14.0f;
    p[P_BODY].xRot = 0.0f; p[P_BODY].py = yOffs; p[P_BODY].pz = 0.0f;
    p[P_ARM0].xRot *= 0.5f; p[P_ARM1].xRot *= 0.5f;
    p[P_LEG0].xRot *= 0.5f; p[P_LEG1].xRot *= 0.5f;
    const float mx = 0.4f;
    for (int i = P_ARM0; i <= P_LEG1; i++) {
        if (p[i].xRot >  mx) p[i].xRot =  mx;
        if (p[i].xRot < -mx) p[i].xRot = -mx;
    }
    if (carrying) {
        p[P_ARM0].xRot = -0.5f; p[P_ARM1].xRot = -0.5f;
        p[P_ARM0].zRot = 0.05f; p[P_ARM1].zRot = -0.05f;
    }
    p[P_ARM0].pz = p[P_ARM1].pz = p[P_LEG0].pz = p[P_LEG1].pz = 0.0f;
    p[P_ARM0].py = 2.0f + yOffs; p[P_ARM1].py = 2.0f + yOffs;
    p[P_LEG0].py = 9.0f + yOffs; p[P_LEG1].py = 9.0f + yOffs;
    p[P_HEAD].pz = 0.0f;
    p[P_HEAD].py = yOffs + 1;
    p[P_JAW].px = p[P_HEAD].px; p[P_JAW].py = p[P_HEAD].py; p[P_JAW].pz = p[P_HEAD].pz;
    p[P_JAW].xRot = p[P_HEAD].xRot; p[P_JAW].yRot = p[P_HEAD].yRot; p[P_JAW].zRot = p[P_HEAD].zRot;

    if (creepy) p[P_HEAD].py -= 5.0f;

    MobArmorPass eyesPass = { &eyes, p, P_COUNT, 0xFFFFFFFFu, true, 0.0f, 0.0f };
    mobRenderParts(mob, p, P_COUNT, &tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, 1.0f, 0.0f, -1, -1.0f, 0, false, carriedBlock,
                   haveEyes ? &eyesPass : 0, 1.0f, true);
}
