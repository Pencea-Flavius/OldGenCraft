
#include "client/renderer/entity/bat_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "platform/dcache.h"
#include "world/entity/ambient/bat.h"
#include "gpu/texture.h"

static const float PI = 3.14159265f, DEG2RAD = PI / 180.0f;

enum { P_HEAD, P_EAR0, P_EAR1, P_BODY, P_TAIL, P_WING0, P_WING1, P_TIP0, P_TIP1, P_COUNT };
static MobPart parts[P_COUNT];

static void build() {
    static bool built = false;
    if (built) return;
    built = true;
    const float T = 64;
    #define BOX(p, tx, ty, x, y, z, w, h, d, m) mobBuildBox(parts[p].base, x, y, z, (x) + (w), (y) + (h), (z) + (d), tx, ty, w, h, d, m, 0.0f, T, T)
    BOX(P_HEAD,   0,  0,  -3, -3, -3,    6,  6, 6, false);
    BOX(P_EAR0,  24,  0,  -4, -6, -2,    3,  4, 1, false);
    BOX(P_EAR1,  24,  0,   1, -6, -2,    3,  4, 1, true);
    BOX(P_BODY,   0, 16,  -3,  4, -3,    6, 12, 6, false);
    BOX(P_TAIL,   0, 34,  -5, 16,  0,   10,  6, 1, false);
    BOX(P_WING0, 42,  0, -12,  1, 1.5f, 10, 16, 1, false);
    BOX(P_WING1, 42,  0,   2,  1, 1.5f, 10, 16, 1, true);
    BOX(P_TIP0,  24, 16,  -8,  1,  0,    8, 12, 1, false);
    BOX(P_TIP1,  24, 16,   0,  1,  0,    8, 12, 1, true);
    #undef BOX
    dcacheFlush(parts, sizeof(parts));
}

BatRenderer::BatRenderer() { shadowRadius = 0.25f; shadowStrength = 1.0f; }

void BatRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static Texture tex;
    static bool tried = false, have = false;
    if (!tried) { tried = true; have = textureLoad16("data/images/mob/bat.png", &tex, TEX_FMT_5551); }
    if (!have) return;
    build();
    Bat* bat = (Bat*)e;
    const MobAnim m = mobAnimSetup(bat, rot, a);
    const float age = bat->tickCount + a;
    const bool hang = bat->isHanging();

    MobPart& head = parts[P_HEAD];
    head.xRot = -m.pitch * DEG2RAD;
    head.yRot = hang ? PI - m.headYaw * DEG2RAD : m.headYaw * DEG2RAD;
    head.zRot = hang ? PI : 0.0f;
    head.py = hang ? -2.0f : 0.0f;
    for (int i = P_EAR0; i <= P_EAR1; i++) {
        parts[i].py = head.py;
        parts[i].xRot = head.xRot; parts[i].yRot = head.yRot; parts[i].zRot = head.zRot;
    }
    MobPart& body = parts[P_BODY];
    body.xRot = hang ? PI : PI / 4.0f + cosf(age * 0.1f) * 0.15f;
    parts[P_TAIL].xRot = body.xRot;
    const float wx = hang ? -0.15707964f : 0.0f;
    const float wy = hang ? -PI * 2.0f / 5.0f : cosf(age * 1.3f) * PI * 0.25f;
    const float ty = hang ? -1.7278761f : wy * 0.5f;
    const float px = hang ? 3.0f : 0.0f;
    mobPartAttach(parts[P_WING0], body, -px, 0, px, wx,  wy, 0);
    mobPartAttach(parts[P_WING1], body,  px, 0, px, wx, -wy, 0);
    mobPartAttach(parts[P_TIP0], parts[P_WING0], -12, 1, 1.5f, 0,  ty, 0);
    mobPartAttach(parts[P_TIP1], parts[P_WING1],  12, 1, 1.5f, 0, -ty, 0);

    mobRenderParts(bat, parts, P_COUNT, &tex, x, y + (hang ? -0.1f : cosf(age * 0.3f) * 0.1f), z,
                   m.bodyRot, a, 0xFFFFFFFFu, 0.0f, 0.0f, 0.35f);
}
