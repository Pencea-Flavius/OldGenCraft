
#include "client/renderer/entity/slime_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/monster/slime.h"
#include "gpu/texture.h"

enum { P_CUBE, P_EYE0, P_EYE1, P_MOUTH, P_COUNT };
static MobPart inner[P_COUNT];

static MobPart outer[1];
static bool    g_built = false;
static Texture g_tex;
static bool    g_have  = false;

static void build() {
    if (g_built) return;

    mobBuildBox(inner[P_CUBE].base,  -3, 17, -3, 3, 23, 3, 0, 16, 6, 6, 6, false, 0);

    mobBuildBox(inner[P_EYE0].base,  -3.25f, 18, -3.5f, -1.25f, 20, -1.5f, 32, 0, 2, 2, 2, false, 0);

    mobBuildBox(inner[P_EYE1].base,  1.25f, 18, -3.5f, 3.25f, 20, -1.5f, 32, 4, 2, 2, 2, false, 0);

    mobBuildBox(inner[P_MOUTH].base, 0, 21, -3.5f, 1, 22, -2.5f, 32, 8, 1, 1, 1, false, 0);

    mobBuildBox(outer[0].base, -4, 16, -4, 4, 24, 4, 0, 0, 8, 8, 8, false, 0);
    for (int i = 0; i < P_COUNT; i++) {
        inner[i].px = inner[i].py = inner[i].pz = 0;
        inner[i].xRot = inner[i].yRot = inner[i].zRot = 0;
    }
    outer[0].px = outer[0].py = outer[0].pz = 0;
    outer[0].xRot = outer[0].yRot = outer[0].zRot = 0;

    dcacheFlush(inner, sizeof(inner));
    dcacheFlush(outer, sizeof(outer));
    g_built = true;
}

SlimeRenderer::SlimeRenderer() { shadowRadius = 0.25f; shadowStrength = 1.0f; }

void SlimeRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {

    if (!g_have) { g_have = textureLoad4444("data/images/mob/slime.png", &g_tex); if (!g_have) return; }
    build();
    Mob*   mob   = (Mob*)e;
    Slime* slime = (Slime*)e;

    MobAnim m = mobAnimSetup(mob, rot, a);

    float size = (float)slime->getSize();
    float ss = (slime->oSquish + (slime->squish - slime->oSquish) * a) / (size * 0.5f + 1);
    float w = 1 / (ss + 1);
    float scaleXZ = w * size, scaleY = 1 / w * size;

    mobRenderParts(mob, inner, P_COUNT, &g_tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, scaleXZ, 0.0f, -1, scaleY);
    mobRenderParts(mob, outer, 1, &g_tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   8.0f, 4.0f, scaleXZ, 0.0f, -1, scaleY, 0, true);
}
