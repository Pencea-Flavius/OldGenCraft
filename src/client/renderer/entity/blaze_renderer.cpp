
#include "client/renderer/entity/blaze_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/mob.h"
#include "gpu/texture.h"
#include <math.h>

static const float DEG2RAD = 3.14159265f / 180.0f;
static const float PIF = 3.14159265f;

enum { P_HEAD, P_ROD0, P_COUNT = P_ROD0 + 12 };
static MobPart parts[P_COUNT];
static bool    g_built = false;
static Texture g_tex;
static bool    g_have = false;

static void build() {
    if (g_built) return;
    for (int i = 0; i < 12; i++) {

        mobBuildBox(parts[P_ROD0 + i].base, 0, 0, 0, 2, 8, 2, 0, 16, 2, 8, 2, false, 0);
        parts[P_ROD0 + i].px = parts[P_ROD0 + i].py = parts[P_ROD0 + i].pz = 0;
        parts[P_ROD0 + i].xRot = parts[P_ROD0 + i].yRot = parts[P_ROD0 + i].zRot = 0;
    }

    mobBuildBox(parts[P_HEAD].base, -4, -4, -4, 4, 4, 4, 0, 0, 8, 8, 8, false, 0);
    parts[P_HEAD].px = parts[P_HEAD].py = parts[P_HEAD].pz = 0;
    parts[P_HEAD].zRot = 0;
    parts[P_HEAD].head = true;
    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

BlazeRenderer::BlazeRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void BlazeRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!g_have) { g_have = textureLoad16("data/images/mob/fire.png", &g_tex, TEX_FMT_5551); if (!g_have) return; }
    build();
    Mob* mob = (Mob*)e;

    MobAnim m = mobAnimSetup(mob, rot, a);
    float bob = (float)mob->tickCount + a;

    float angle = bob * PIF * -.1f;
    for (int i = 0; i < 4; i++) {
        parts[P_ROD0 + i].py = -2 + cosf((i * 2 + bob) * .25f);
        parts[P_ROD0 + i].px = cosf(angle) * 9.0f;
        parts[P_ROD0 + i].pz = sinf(angle) * 9.0f;
        angle += PIF * 0.5f;
    }
    angle = .25f * PIF + bob * PIF * .03f;
    for (int i = 4; i < 8; i++) {
        parts[P_ROD0 + i].py = 2 + cosf((i * 2 + bob) * .25f);
        parts[P_ROD0 + i].px = cosf(angle) * 7.0f;
        parts[P_ROD0 + i].pz = sinf(angle) * 7.0f;
        angle += PIF * 0.5f;
    }
    angle = .15f * PIF + bob * PIF * -.05f;
    for (int i = 8; i < 12; i++) {
        parts[P_ROD0 + i].py = 11 + cosf((i * 1.5f + bob) * .5f);
        parts[P_ROD0 + i].px = cosf(angle) * 5.0f;
        parts[P_ROD0 + i].pz = sinf(angle) * 5.0f;
        angle += PIF * 0.5f;
    }

    parts[P_HEAD].yRot = m.headYaw * DEG2RAD;
    parts[P_HEAD].xRot = -m.pitch * DEG2RAD;

    mobRenderParts(mob, parts, P_COUNT, &g_tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu);
}
