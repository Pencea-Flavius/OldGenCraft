
#include "client/renderer/entity/wolf_renderer.h"
#include "client/renderer/entity/sheep_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/animal/wolf.h"
#include "gpu/texture.h"
#include <math.h>

static const float PI = 3.14159265f;
static const float DEG2RAD = PI / 180.0f;
static const int legSize = 8;

enum { P_HEAD, P_EAR0, P_EAR1, P_NOSE, P_BODY, P_LEG0, P_LEG1, P_LEG2, P_LEG3,
       P_TAIL, P_UPPER, P_COUNT };
static MobPart parts[P_COUNT];
static bool    g_built = false;

static void setPos(MobPart& p, float x, float y, float z) { p.px = x; p.py = y; p.pz = z; }

static void build() {
    if (g_built) return;
    const float headHeight = 12 + 9.5f - legSize;

    mobBuildBox(parts[P_HEAD].base, -3, -3, -2, 3, 3, 2, 0, 0, 6, 6, 4, false, 0);
    mobBuildBox(parts[P_EAR0].base, -3, -5, 0, -1, -3, 1, 16, 14, 2, 2, 1, false, 0);
    mobBuildBox(parts[P_EAR1].base, 1, -5, 0, 3, -3, 1, 16, 14, 2, 2, 1, false, 0);
    mobBuildBox(parts[P_NOSE].base, -1.5f, 0, -5, 1.5f, 3, -1, 0, 10, 3, 3, 4, false, 0);
    for (int i = P_HEAD; i <= P_NOSE; i++) {
        setPos(parts[i], -1, headHeight, -7);
        parts[i].head = true;
        parts[i].rollable = true;
    }
    mobBuildBox(parts[P_BODY].base, -4, -2, -3, 2, 7, 3, 18, 14, 6, 9, 6, false, 0);
    setPos(parts[P_BODY], 0, 11 + 11 - legSize, 2);
    mobBuildBox(parts[P_UPPER].base, -4, -3, -3, 4, 3, 4, 21, 0, 8, 6, 7, false, 0);
    setPos(parts[P_UPPER], -1.0f, 11 + 11.0f - legSize, 2);
    for (int i = 0; i < 4; i++)
        mobBuildBox(parts[P_LEG0 + i].base, -1, 0, -1, 1, legSize, 1, 0, 18, 2, legSize, 2, false, 0);
    setPos(parts[P_LEG0], -2.5f, 18 + 6 - legSize, 7);
    setPos(parts[P_LEG1], .5f, 18 + 6 - legSize, 7);
    setPos(parts[P_LEG2], -2.5f, 18 + 6 - legSize, -4);
    setPos(parts[P_LEG3], .5f, 18 + 6 - legSize, -4);
    mobBuildBox(parts[P_TAIL].base, -1, 0, -1, 1, 8, 1, 9, 18, 2, 8, 2, false, 0);
    setPos(parts[P_TAIL], -1, 2 + 18 - legSize, 8);
    parts[P_TAIL].rollable = true;
    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

WolfRenderer::WolfRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void WolfRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {

    static Texture texWild, texTame, texAngry, texCollar;
    static bool haveWild = false, haveTame = false, haveAngry = false, haveCollar = false;
    static bool tried = false;
    if (!tried) {
        tried = true;
        haveWild   = textureLoad16("data/images/mob/wolf.png", &texWild, TEX_FMT_5551);
        haveTame   = textureLoad16("data/images/mob/wolf_tame.png", &texTame, TEX_FMT_5551);
        haveAngry  = textureLoad16("data/images/mob/wolf_angry.png", &texAngry, TEX_FMT_5551);
        haveCollar = textureLoad16("data/images/mob/wolf_collar.png", &texCollar, TEX_FMT_5551);
    }
    Wolf* wolf = (Wolf*)e;
    Texture* tex = 0;
    if (wolf->isTame())       tex = haveTame  ? &texTame  : 0;
    else if (wolf->isAngry()) tex = haveAngry ? &texAngry : 0;
    else                      tex = haveWild  ? &texWild  : 0;
    if (!tex) return;
    build();

    MobAnim m = mobAnimSetup(wolf, rot, a);
    const float time = m.pos, r = m.speed;

    MobPart* p = parts;
    if (wolf->isAngry()) p[P_TAIL].yRot = 0;
    else                 p[P_TAIL].yRot = (cosf(time * 0.6662f) * 1.4f) * r;

    if (wolf->isSitting()) {
        setPos(p[P_UPPER], -1.0f, 11 + 13.0f - 8, -3);
        p[P_UPPER].xRot = .40f * PI;
        p[P_UPPER].yRot = .0f * PI;

        setPos(p[P_BODY], 0, 11 + 15 - legSize, 0);
        p[P_BODY].xRot = .25f * PI;

        setPos(p[P_TAIL], -1, 11 + 18 - legSize, 6);

        setPos(p[P_LEG0], -2.5f, 18 + 12 - legSize, 2);
        p[P_LEG0].xRot = 1.5f * PI;
        setPos(p[P_LEG1], .5f, 18 + 12 - legSize, 2);
        p[P_LEG1].xRot = 1.5f * PI;

        p[P_LEG2].xRot = 1.85f * PI;
        setPos(p[P_LEG2], -2.49f, 18 + 7.0f - legSize, -4);
        p[P_LEG3].xRot = 1.85f * PI;
        setPos(p[P_LEG3], .51f, 18 + 7.0f - legSize, -4);
    } else {
        setPos(p[P_BODY], 0, 11 + 11 - legSize, 2);
        p[P_BODY].xRot = 90 * DEG2RAD;

        setPos(p[P_UPPER], -1.0f, 11 + 11.0f - legSize, -3);
        p[P_UPPER].xRot = p[P_BODY].xRot;

        setPos(p[P_TAIL], -1, 2 + 18 - legSize, 8);

        setPos(p[P_LEG0], -2.5f, 18 + 6 - legSize, 7);
        setPos(p[P_LEG1], .5f, 18 + 6 - legSize, 7);
        setPos(p[P_LEG2], -2.5f, 18 + 6 - legSize, -4);
        setPos(p[P_LEG3], .5f, 18 + 6 - legSize, -4);

        p[P_LEG0].xRot = (cosf(time * 0.6662f) * 1.4f) * r;
        p[P_LEG1].xRot = (cosf(time * 0.6662f + PI) * 1.4f) * r;
        p[P_LEG2].xRot = (cosf(time * 0.6662f + PI) * 1.4f) * r;
        p[P_LEG3].xRot = (cosf(time * 0.6662f) * 1.4f) * r;
    }

    float angle = wolf->getHeadRollAngle(a) + wolf->getBodyRollAngle(a, 0);
    for (int i = P_HEAD; i <= P_NOSE; i++) p[i].zRot = angle;
    p[P_UPPER].zRot = wolf->getBodyRollAngle(a, -.08f);
    p[P_BODY].zRot  = wolf->getBodyRollAngle(a, -.16f);
    p[P_TAIL].zRot  = wolf->getBodyRollAngle(a, -.2f);

    for (int i = P_HEAD; i <= P_NOSE; i++) {
        p[i].xRot = -m.pitch * DEG2RAD;
        p[i].yRot = m.headYaw * DEG2RAD;
    }
    p[P_TAIL].xRot = wolf->getTailAngle();
    for (int i = P_LEG0; i <= P_LEG3; i++) p[i].yRot = p[i].zRot = 0;
    p[P_BODY].yRot = 0;

    unsigned int tint = 0xFFFFFFFFu;
    if (wolf->isWet()) {
        unsigned int s = (unsigned int)(wolf->getWetShade(a) * 255.0f);
        if (s > 255) s = 255;
        tint = 0xFF000000u | (s << 16) | (s << 8) | s;
    }

    MobArmorPass collar = { &texCollar, parts, P_COUNT,
                            woolTint(wolf->getCollarColor()), false, 0.0f, 0.0f, true };
    const bool drawCollar = wolf->isTame() && haveCollar && !wolf->invisible;

    mobRenderParts(wolf, parts, P_COUNT, tex, x, y, z, m.bodyRot, a, tint, 5.0f, 2.0f,
                   1.0f, 0.0f, -1, -1.0f, 0, false, 0, drawCollar ? &collar : 0);
}
