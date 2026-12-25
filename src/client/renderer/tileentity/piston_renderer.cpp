
#include "render/render_manager.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "world/level/tile/entity/piston_piece_entity.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile.h"
#include "client/renderer/item_hand.h"
#include "gpu/texture.h"
#include "gpu/terrain_names.h"

extern World g_world;
extern bool g_haveTerrain;
extern Texture g_terrain;

int redstoneEmitPistonBase(const World* w, int x, int y, int z, unsigned char id, unsigned char data,
                           bool forceExtended, ChunkVertex* out, int n, unsigned int br);
int redstoneEmitPistonHead(const World* w, int x, int y, int z, unsigned char data, bool fullArm,
                           int overrideTop, ChunkVertex* out, int n, unsigned int br);

static void draw(const ChunkVertex* src, int n, float ox, float oy, float oz) {
    if (n <= 0) return;
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { ox - g_relBaseX, oy - g_relBaseY, oz - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    meshDrawLit(src, n, g_world.lightningBoltTime > 0);
    g_renderer.MatrixPop();
}

static void drawPiece(int id, unsigned char data, int x, int y, int z, float p,
                      bool source, bool extending, float ox, float oy, float oz,
                      bool moving = true, bool still = true);

void renderPistonPiece(PistonPieceEntity* e, float a) {
    if (!g_haveTerrain) return;
    const int id = e->getId();
    if (id <= 0 || id >= 256) return;
    const float p = e->getProgress(a);
    if (p > 1) return;
    drawPiece(id, (unsigned char)e->getData(), e->x, e->y, e->z, p, e->isSourcePiston(), e->isExtending(),
              e->getXOff(a), e->getYOff(a), e->getZOff(a));
}

namespace {
struct Landed { int x, y, z, id, data, frames; };
const int MAX_LANDED = 64;
Landed s_landed[MAX_LANDED];
int s_landedN = 0;
}
void pistonLandedBlock(int x, int y, int z, int id, int data) {
    if (s_landedN == MAX_LANDED) s_landedN--;
    for (int i = s_landedN; i > 0; i--) s_landed[i] = s_landed[i - 1];
    s_landed[0] = Landed{ x, y, z, id, data, 0 };
    s_landedN++;
}
void renderPistonLanded() {
    for (int i = 0; i < s_landedN; ) {
        Landed& l = s_landed[i];

        const int now = worldBlock(&g_world, l.x, l.y, l.z);
        if (!worldSectionDirtyAt(&g_world, l.x, l.y, l.z) || now == 0 || now == BLOCK_PISTON_MOVING ||
            ++l.frames > 600) {
            s_landed[i] = s_landed[--s_landedN];
            continue;
        }
        l.id = now;
        l.data = worldData(&g_world, l.x, l.y, l.z);
        if (g_haveTerrain && l.id > 0 && l.id < 256)
            drawPiece(l.id, (unsigned char)l.data, l.x, l.y, l.z, 1.0f, false, true, 0, 0, 0);
        i++;
    }
}

static void drawPiece(int id, unsigned char data, int x, int y, int z, float p,
                      bool source, bool extending, float ox, float oy, float oz,
                      bool moving, bool still) {

    const unsigned int br = lightKeyColor(lightKeyAt(&g_world, x, y, z));

    static ChunkVertex buf[256];
    textureBind(&g_terrain);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);

    if (source && !extending) {

        const int top = id == BLOCK_PISTON_STICKY ? TEX_piston_top_sticky : TEX_piston_top;
        if (moving)
            draw(buf, redstoneEmitPistonHead(&g_world, x, y, z, data, p < 0.5f, top, buf, 0, br), ox, oy, oz);

        if (still)
            draw(buf, redstoneEmitPistonBase(&g_world, x, y, z, (unsigned char)id, data, true, buf, 0, br), 0, 0, 0);
        return;
    }
    if (!moving) return;
    if (id == BLOCK_PISTON_HEAD && p < 0.5f) {

        draw(buf, redstoneEmitPistonHead(&g_world, x, y, z, data, false, -1, buf, 0, br), ox, oy, oz);
    } else if (id == BLOCK_PISTON_HEAD) {
        draw(buf, redstoneEmitPistonHead(&g_world, x, y, z, data, true, -1, buf, 0, br), ox, oy, oz);
    } else if (id == BLOCK_PISTON || id == BLOCK_PISTON_STICKY) {
        draw(buf, redstoneEmitPistonBase(&g_world, x, y, z, (unsigned char)id, data, false, buf, 0, br), ox, oy, oz);
    } else if (Tile::tiles[id]->cube) {

        draw(buf, emitPartialBox(&g_world, x, y, z, (unsigned char)id, data, 0, 0, 0, 1, 1, 1, 0, 0, buf, 0),
             ox, oy, oz);
    } else {

        int n = itemBuildBlockMesh((short)id, data, buf);
        for (int i = 0; i < n; i++) buf[i].color = mulColor(buf[i].color, br);
        draw(buf, n, x + ox, y - 150 + oy, z + oz);
    }
}
