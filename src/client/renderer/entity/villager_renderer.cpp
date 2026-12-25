
#include "client/renderer/entity/villager_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/npc/villager.h"
#include "gpu/texture.h"
#include <math.h>

static const float PI = 3.14159265f;
static const float DEG2RAD = PI / 180.0f;

enum { P_HEAD, P_NOSE, P_BODY, P_ROBE, P_LEG0, P_LEG1, P_ARM0, P_ARM1, P_HANDS, P_COUNT };
static MobPart parts[P_COUNT];
static bool    g_built = false;

static void setPos(MobPart& p, float x, float y, float z) { p.px = x; p.py = y; p.pz = z; }

static void build() {
    if (g_built) return;
    const float g = 0.0f, yOffset = 0.0f;
    const float T = 64;
    mobBuildBox(parts[P_HEAD].base, -4, -10, -4, 4, 0, 4, 0, 0, 8, 10, 8, false, g, T, T);
    mobBuildBox(parts[P_NOSE].base, -1, -3, -6, 1, 1, -4, 24, 0, 2, 4, 2, false, g, T, T);
    setPos(parts[P_HEAD], 0, 0 + yOffset, 0);
    setPos(parts[P_NOSE], 0, 0 + yOffset, 0);
    mobBuildBox(parts[P_BODY].base, -4, 0, -3, 4, 12, 3, 16, 20, 8, 12, 6, false, g, T, T);
    mobBuildBox(parts[P_ROBE].base, -4, 0, -3, 4, 18, 3, 0, 38, 8, 18, 6, false, g + 0.5f, T, T);
    setPos(parts[P_BODY], 0, 0 + yOffset, 0);
    setPos(parts[P_ROBE], 0, 0 + yOffset, 0);
    mobBuildBox(parts[P_ARM0].base, -6 - 2, -2, -2, -6 + 2, 6, 2, 44, 22, 4, 8, 4, false, g, T, T);
    mobBuildBox(parts[P_ARM1].base, 6 - 2, -2, -2, 6 + 2, 6, 2, 44, 22, 4, 8, 4, false, g, T, T);
    mobBuildBox(parts[P_HANDS].base, -4, 2, -2, 4, 6, 2, 40, 38, 8, 4, 4, false, g, T, T);

    for (int i = P_ARM0; i <= P_HANDS; i++) { setPos(parts[i], 0, 3, -1); parts[i].xRot = -0.75f; }
    mobBuildBox(parts[P_LEG0].base, -2, 0, -2, 2, 12, 2, 0, 22, 4, 12, 4, false, g, T, T);
    setPos(parts[P_LEG0], -2, 12 + yOffset, 0);
    mobBuildBox(parts[P_LEG1].base, -2, 0, -2, 2, 12, 2, 0, 22, 4, 12, 4, true, g, T, T);
    setPos(parts[P_LEG1], 2, 12 + yOffset, 0);

    for (int i = 0; i < P_COUNT; i++) parts[i].head = true;
    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

VillagerRenderer::VillagerRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void VillagerRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {

    static const char* const PATHS[Villager::PROFESSION_MAX] = {
        "data/images/mob/villager/farmer.png", "data/images/mob/villager/librarian.png",
        "data/images/mob/villager/priest.png", "data/images/mob/villager/smith.png",
        "data/images/mob/villager/butcher.png",
    };
    static Texture tex[Villager::PROFESSION_MAX];
    static signed char state[Villager::PROFESSION_MAX];
    Villager* v = (Villager*)e;
    int prof = v->getProfession();
    if (prof < 0 || prof >= Villager::PROFESSION_MAX) prof = 0;
    if (state[prof] == 0) state[prof] = textureLoad16(PATHS[prof], &tex[prof], TEX_FMT_5551) ? 1 : -1;
    if (state[prof] < 0) return;
    build();

    MobAnim m = mobAnimSetup(v, rot, a);
    const float time = m.pos, r = m.speed;

    parts[P_HEAD].yRot = parts[P_NOSE].yRot = m.headYaw * DEG2RAD;
    parts[P_HEAD].xRot = parts[P_NOSE].xRot = -m.pitch * DEG2RAD;
    parts[P_LEG0].xRot = (cosf(time * 0.6662f) * 1.4f) * r * 0.5f;
    parts[P_LEG1].xRot = (cosf(time * 0.6662f + PI) * 1.4f) * r * 0.5f;
    parts[P_LEG0].yRot = 0;
    parts[P_LEG1].yRot = 0;

    float s = 15 / 16.0f;
    if (v->getAge() < 0) {
        s *= 0.5f;
        shadowRadius = 0.25f;
    } else shadowRadius = 0.5f;

    mobRenderParts(v, parts, P_COUNT, &tex[prof], x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   0.0f, 0.0f, s);
}
