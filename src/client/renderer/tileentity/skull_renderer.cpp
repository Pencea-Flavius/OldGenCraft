
#include "render/render_manager.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/item/item.h"
#include "gpu/texture.h"
#include "platform/dcache.h"

static MobVertex s_head[36];
static bool      s_built = false;

static const char* const kSkullTex[SKULL_TYPE_COUNT] = {
    "data/images/mob/skeleton.png",
    "data/images/mob/skeleton_wither.png",
    "data/images/mob/zombie.png",
    "data/images/skins/char.png",
    "data/images/mob/creeper.png",
};
static Texture s_tex[SKULL_TYPE_COUNT];
static bool    s_tried[SKULL_TYPE_COUNT], s_ok[SKULL_TYPE_COUNT];

static void build() {
    if (s_built) return;

    mobBuildBox(s_head, -4, -8, -4, 4, 0, 4, 0, 0, 8, 8, 8, false, 0.1f, 64.0f, 32.0f);
    dcacheFlush(s_head, sizeof(s_head));
    s_built = true;
}

void renderSkullModel(int type, float rotDeg, unsigned int col, const float* toWorld) {
    if (type < 0 || type >= SKULL_TYPE_COUNT) type = SKULL_SKELETON;
    if (!s_tried[type]) { s_tried[type] = true; s_ok[type] = textureLoad16(kSkullTex[type], &s_tex[type], TEX_FMT_5551); }
    if (!s_ok[type]) return;
    build();
    g_renderer.MatrixPush();

    const float S = 1.0f / 16.0f;
    RenderVec3 sc = { -S, -S, S };
    g_renderer.MatrixScaleV(&sc);
    g_renderer.MatrixRotateY(rotDeg * 3.14159265f / 180.0f);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetAlphaTestEnable(true);
    textureBind(&s_tex[type]);
    mobDrawPartLit(s_head, col, toWorld);
    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}

void renderSkullTile(SkullTileEntity* skull, float ) {
    const int face = skull->getData() & 7;
    float rot = skull->getRotation() * 360 / 16.0f;
    float x = (float)skull->x, y = (float)skull->y, z = (float)skull->z;
    float tx, ty, tz;
    if (face != 1) {
        ty = y + 0.25f;
        switch (face) {
            case 2:  tx = x + 0.5f;  tz = z + 0.74f;               break;
            case 3:  tx = x + 0.5f;  tz = z + 0.26f; rot = 180.0f; break;
            case 4:  tx = x + 0.74f; tz = z + 0.5f;  rot = 270.0f; break;
            default: tx = x + 0.26f; tz = z + 0.5f;  rot = 90.0f;  break;
        }
    } else {
        tx = x + 0.5f; ty = y; tz = z + 0.5f;
    }
    const unsigned int col = tileEntityLightColor(skull->level, skull->x, skull->y, skull->z);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 t = { tx - g_relBaseX, ty - g_relBaseY, tz - g_relBaseZ };
    g_renderer.MatrixTranslateV(&t);
    renderSkullModel(skull->getSkullType(), rot, col);
    g_renderer.MatrixPop();
}
