
#include "client/renderer/entity/lava_slime_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/monster/lava_slime.h"
#include "gpu/texture.h"

enum { P_INSIDE, P_SLAB0, P_COUNT = P_SLAB0 + 8 };
static MobPart parts[P_COUNT];
static bool    g_built = false;
static Texture g_tex;
static bool    g_have = false;

static void build() {
    if (g_built) return;
    for (int i = 0; i < 8; i++) {
        int u = 0, v = i;
        if (i == 2)      { u = 24; v = 10; }
        else if (i == 3) { u = 24; v = 19; }

        mobBuildBox(parts[P_SLAB0 + i].base, -4, 16.0f + i, -4, 4, 17.0f + i, 4, u, v, 8, 1, 8, false, 0);
        parts[P_SLAB0 + i].px = parts[P_SLAB0 + i].py = parts[P_SLAB0 + i].pz = 0;
        parts[P_SLAB0 + i].xRot = parts[P_SLAB0 + i].yRot = parts[P_SLAB0 + i].zRot = 0;
    }

    mobBuildBox(parts[P_INSIDE].base, -2, 18, -2, 2, 22, 2, 0, 16, 4, 4, 4, false, 0);
    parts[P_INSIDE].px = parts[P_INSIDE].py = parts[P_INSIDE].pz = 0;
    parts[P_INSIDE].xRot = parts[P_INSIDE].yRot = parts[P_INSIDE].zRot = 0;
    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

LavaSlimeRenderer::LavaSlimeRenderer() { shadowRadius = 0.25f; shadowStrength = 1.0f; }

void LavaSlimeRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!g_have) { g_have = textureLoad16("data/images/mob/lava.png", &g_tex, TEX_FMT_5551); if (!g_have) return; }
    build();
    Mob*       mob   = (Mob*)e;
    LavaSlime* slime = (LavaSlime*)e;

    MobAnim m = mobAnimSetup(mob, rot, a);

    float slimeSquish = slime->oSquish + (slime->squish - slime->oSquish) * a;
    if (slimeSquish < 0) slimeSquish = 0.0f;
    for (int i = 0; i < 8; i++) parts[P_SLAB0 + i].py = -(4 - i) * slimeSquish * 1.7f;

    int size = slime->getSize();
    float ss = (slime->oSquish + (slime->squish - slime->oSquish) * a) / (size * 0.5f + 1);
    float w = 1 / (ss + 1);
    float s = (float)size;

    mobRenderParts(mob, parts, P_COUNT, &g_tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, w * s, 0.0f, -1, 1 / w * s,
                   0, false, 0, 0, 1.0f, true);
}
