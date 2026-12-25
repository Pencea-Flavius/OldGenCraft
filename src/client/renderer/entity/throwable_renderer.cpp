
#include "render/render_manager.h"
#include "client/renderer/entity/throwable_renderer.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "client/renderer/item_hand.h"
#include "client/renderer/item_model.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/player/player_state.h"
#include "client/renderer/render.h"
#include "gpu/texture.h"
#include "gpu/item_icons.h"
#include "gpu/spawn_egg_colors.h"
#include "client/gui/hud.h"
#include "util/mth.h"
#include <math.h>
#include "client/renderer/entity/entity_renderer.h"

extern World g_world;

void ItemSpriteRenderer::render(Entity* entity, float x, float y, float z, float , float ) {
    short itemId = 0, data = 0;
    if (!entity->getSpriteItem(&itemId, &data)) return;

    float u0, v0, u1, v1;
    const Texture* tex = itemFlatIconUV(itemId, data, &u0, &v0, &u1, &v1);
    if (!tex) return;

    unsigned int c = 0xFFFFFFFFu;
    if (!entity->isFullBright()) {

        c = lightColorAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z));
    }

    const float xo = 0.5f, yo = 0.25f, r = 1.0f;
    ChunkVertex q[6] = {
        { u0, v1, c, 0 - xo, 0 - yo, 0.0f },
        { u1, v1, c, r - xo, 0 - yo, 0.0f },
        { u1, v0, c, r - xo, 1 - yo, 0.0f },
        { u1, v0, c, r - xo, 1 - yo, 0.0f },
        { u0, v0, c, 0 - xo, 1 - yo, 0.0f },
        { u0, v1, c, 0 - xo, 0 - yo, 0.0f },
    };

    g_renderer.StateSetFaceCull(false);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    const float s = 0.5f;
    RenderVec3 sc = { s, s, s };
    g_renderer.MatrixScaleV(&sc);

    billboardFaceCamera();

    ItemLayers layers;
    if (itemLayers(itemId, data, &layers)) {
        for (int k = 0; k < 2; k++) {
            float cx, cy; flatIconCell(layers.icon[k], &cx, &cy);
            ChunkVertex ql[6];
            for (int i = 0; i < 6; i++) {
                ql[i] = q[i];
                ql[i].u = (cx + (q[i].u == u0 ? 0.5f : 15.5f)) / 512.0f;
                ql[i].v = (cy + (q[i].v == v0 ? 0.5f : 15.5f)) / 512.0f;
                ql[i].color = eggMul(c, layers.abgr[k]);
            }
            ItemModelRenderer::drawMesh(ql, 6, 0xFFFFFFFFu, tex, true);
        }
    } else {
        ItemModelRenderer::drawMesh(q, 6, 0xFFFFFFFFu, tex, true);
    }
    g_renderer.MatrixPop();
    g_renderer.StateSetFaceCull(true);
}
