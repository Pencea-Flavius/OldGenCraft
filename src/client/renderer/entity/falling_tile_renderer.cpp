
#include "render/render_manager.h"
#include "client/renderer/entity/falling_tile_renderer.h"
#include "world/entity/falling_tile.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "util/mth.h"

extern World g_world;
extern bool g_haveTerrain;
extern Texture g_terrain;

static ChunkVertex s_mesh[8 * 36];
static int s_meshCount = 0;
static int s_lastTile = -1;
static int s_lastData = -1;

void FallingTileRenderer::render(Entity* entity, float x, float y, float z, float , float ) {
    if (!g_haveTerrain) return;
    FallingTile* ft = (FallingTile*)entity;
    if (ft->tile == 0) return;

    if (ft->tile != s_lastTile || ft->data != s_lastData) {
        s_lastTile = ft->tile; s_lastData = ft->data;

        if (ft->tile == BLOCK_ANVIL)
            s_meshCount = emitAnvil(&g_world, 0, 150, 0, (unsigned char)ft->tile, (unsigned char)ft->data,
                                    s_mesh, 0, true);
        else if (ft->tile == BLOCK_DRAGON_EGG)
            s_meshCount = emitEgg(&g_world, 0, 150, 0, (unsigned char)ft->tile, (unsigned char)ft->data, s_mesh, 0);
        else
            s_meshCount = emitPartialBox(&g_world, 0, 150, 0, (unsigned char)ft->tile, (unsigned char)ft->data,
                                         0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f,
                                         0, 0, s_mesh, 0);
    }
    if (s_meshCount <= 0) return;

    const unsigned int key = lightKeyColor(lightKeyAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z)));
    ChunkVertex* mesh = (ChunkVertex*)g_renderer.FrameAlloc(s_meshCount * sizeof(ChunkVertex));
    if (!mesh) return;
    for (int i = 0; i < s_meshCount; i++) {
        mesh[i] = s_mesh[i];
        mesh[i].color = mulColor(s_mesh[i].color, key);
    }

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();

    RenderVec3 tr = { x - 0.5f - g_relBaseX, y - 150.5f - g_relBaseY, z - 0.5f - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);

    textureBind(&g_terrain);
    meshDrawLit(mesh, s_meshCount, g_world.lightningBoltTime > 0);

    g_renderer.MatrixPop();
}
