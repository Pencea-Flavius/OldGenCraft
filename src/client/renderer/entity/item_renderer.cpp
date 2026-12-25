
#include "render/render_manager.h"
#include "client/renderer/entity/item_renderer.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "client/renderer/item_hand.h"
#include "gpu/spawn_egg_colors.h"
#include "client/gui/hud.h"
#include "client/renderer/glint.h"
#include "gpu/item_icons.h"
#include "client/renderer/item_model.h"
#include "world/entity/item_entity.h"
#include "world/item/item.h"
#include "world/level/chunk/chunk.h"
#include "world/level/world.h"
#include "client/player/player_state.h"
#include "client/renderer/render.h"
#include "gpu/texture.h"
#include "util/mth.h"
#include "world/level/levelgen/Random.h"
#include <math.h>

extern bool    g_haveTerrain;
extern Texture g_terrain;
extern World   g_world;

static unsigned int dropLight(float x, float y, float z) {

    return lightColorAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z));
}

void ItemRenderer::render(Entity* entity, float x, float y, float z, float , float a) {
    ItemEntity* ie = (ItemEntity*)entity;
    ItemInstance* it = &ie->item;
    if (it->isNull()) return;

    short id = it->id;

    short data = it->data;
    float bob = sinf((ie->age + a) / 10.0f + ie->bobOffs) * 0.1f + 0.1f;

    int count = 1;
    if      (it->count > 20) count = 4;
    else if (it->count > 5)  count = 3;
    else if (it->count > 1)  count = 2;
    Random pileRnd(187);

    g_renderer.StateSetFaceCull(false);

    if (!itemIsFlat2D(id)) {

        if (!g_haveTerrain) { g_renderer.StateSetFaceCull(true); return; }
        static ItemModelRenderer model;

        unsigned int lc = dropLight(x, y, z);
        if (!model.buildShared(id, data, lc, ie->item.customColor, ie->item.isFoil())) { g_renderer.StateSetFaceCull(true); return; }

        float spin = (ie->age + a) / 20.0f + ie->bobOffs;

        g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
        g_renderer.MatrixPush();
        g_renderer.MatrixSetIdentity();
        RenderVec3 tr = { x - g_relBaseX, y + bob - g_relBaseY, z - g_relBaseZ };
        g_renderer.MatrixTranslateV(&tr);
        g_renderer.MatrixRotateY(spin);
        const float s = 0.25f;
        RenderVec3 sc = { s, s, s };
        g_renderer.MatrixScaleV(&sc);

        if (!isCrossShaped(id)) { g_renderer.StateSetFaceCull(true); g_renderer.StateSetFrontFaceCCW(true); }
        for (int i = 0; i < count; ++i) {
            g_renderer.MatrixPush();
            if (i > 0) {

                RenderVec3 off = { (pileRnd.nextFloat() * 2 - 1) * 0.2f / s,
                                       (pileRnd.nextFloat() * 2 - 1) * 0.2f / s,
                                       (pileRnd.nextFloat() * 2 - 1) * 0.2f / s };
                g_renderer.MatrixTranslateV(&off);
            }
            RenderVec3 center = { -0.5f, -150.5f, -0.5f };
            g_renderer.MatrixTranslateV(&center);

            model.drawShared(true);
            g_renderer.MatrixPop();
        }
        g_renderer.StateSetFaceCull(false);
        g_renderer.MatrixPop();
    } else {

        float u0, v0, u1, v1;
        unsigned int tileTint = 0xFFFFFFFFu;
        const Texture* tex = itemFlatIconUV(id, data, &u0, &v0, &u1, &v1, &tileTint);
        if (!tex) { g_renderer.StateSetFaceCull(true); return; }

        const unsigned int c = eggMul(dropLight(x, y, z), tileTint);
        const float xo = 0.5f, yo = 0.25f, r = 1.0f;
        ChunkVertex q[6] = {
            { u0, v1, c, 0 - xo, 0 - yo, 0.0f },
            { u1, v1, c, r - xo, 0 - yo, 0.0f },
            { u1, v0, c, r - xo, 1 - yo, 0.0f },
            { u1, v0, c, r - xo, 1 - yo, 0.0f },
            { u0, v0, c, 0 - xo, 1 - yo, 0.0f },
            { u0, v1, c, 0 - xo, 0 - yo, 0.0f },
        };

        ChunkVertex q2[6];
        const bool foil = ie->item.isFoil();
        ItemLayers layers;
        const bool egg = itemLayers(id, data, &layers, ie->item.customColor);
        if (egg) {
            const unsigned int light = dropLight(x, y, z);
            float c0x, c0y, c1x, c1y;
            flatIconCell(layers.icon[0], &c0x, &c0y);
            flatIconCell(layers.icon[1], &c1x, &c1y);
            for (int k = 0; k < 6; ++k) {

                const float fu = (q[k].u == u0) ? 0.5f : 15.5f, fv = (q[k].v == v0) ? 0.5f : 15.5f;
                q[k].u = (c0x + fu) / 512.0f; q[k].v = (c0y + fv) / 512.0f;
                q[k].color = eggMul(light, layers.abgr[0]);
                q2[k] = q[k];
                q2[k].u = (c1x + fu) / 512.0f; q2[k].v = (c1y + fv) / 512.0f;
                q2[k].color = eggMul(light, layers.abgr[1]);
            }
        }

        g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
        g_renderer.MatrixPush();
        g_renderer.MatrixSetIdentity();
        RenderVec3 tr = { x - g_relBaseX, y + bob - g_relBaseY, z - g_relBaseZ };
        g_renderer.MatrixTranslateV(&tr);
        const float s = 0.5f;
        RenderVec3 sc = { s, s, s };
        g_renderer.MatrixScaleV(&sc);
        float bill = atan2f(g_camX - x, g_camZ - z);

        for (int i = 0; i < count; ++i) {
            g_renderer.MatrixPush();
            if (i > 0) {

                RenderVec3 off = { (pileRnd.nextFloat() * 2 - 1) * 0.3f,
                                       (pileRnd.nextFloat() * 2 - 1) * 0.3f,
                                       (pileRnd.nextFloat() * 2 - 1) * 0.3f };
                g_renderer.MatrixTranslateV(&off);
            }

            g_renderer.MatrixRotateY(bill);
            ItemModelRenderer::drawMesh(q, 6, 0xFFFFFFFFu, tex, true);
            if (egg) ItemModelRenderer::drawMesh(q2, 6, 0xFFFFFFFFu, tex, true);

#if defined(PLATFORM_PS2)
            extern void ps2AlphaMask(int mode);
            if (foil) {
                ps2AlphaMask(1);
                ItemModelRenderer::drawMesh(q, 6, 0xFFFFFFFFu, tex, true);
                if (egg) { ps2AlphaMask(4); ItemModelRenderer::drawMesh(q2, 6, 0xFFFFFFFFu, tex, true); }
                ps2AlphaMask(2);
            }
#endif
            if (foil) glintDraw3D((const ChunkVertex*)g_renderer.FrameCopy(q, 6 * sizeof(ChunkVertex)), 6, 0.5f, 0.25f);
#if defined(PLATFORM_PS2)
            if (foil) ps2AlphaMask(0);
#endif
            g_renderer.MatrixPop();
        }
        g_renderer.MatrixPop();
    }

    g_renderer.StateSetFaceCull(true);
}
