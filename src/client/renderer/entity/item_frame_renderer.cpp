
#include "render/render_manager.h"
#include "client/renderer/entity/item_frame_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/item_model.h"
#include "client/renderer/item_hand.h"
#include "client/renderer/item_anim_icon.h"
#include "client/gui/hud.h"
#include "world/entity/local_player.h"
#include "client/renderer/minimap.h"
#include "world/entity/item_frame.h"
#include "world/direction.h"
#include "world/item/item.h"
#include "world/item/map_item.h"
#include "world/item/dial_math.h"
#include "world/level/level.h"
#include "world/level/dimension.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "gpu/texture.h"
#include "platform/dcache.h"
#include <math.h>

extern World   g_world;
extern Level   g_level;
extern bool    g_haveTerrain;
extern Texture g_terrain;

static const float DEG = 3.14159265f / 180.0f;

static const float DEPTH = 1.0f / 16.0f, WH = (12.0f / 16.0f) / 2.0f, PX = 1.0f / 16.0f;
static const float kBoxes[5][6] = {
    { 0, 0.5f - WH + PX, 0.5f - WH + PX, DEPTH * .5f,     0.5f + WH - PX,  0.5f + WH - PX },
    { 0, 0.5f - WH,      0.5f - WH,      DEPTH + 0.0001f, DEPTH + 0.5f - WH, 0.5f + WH },
    { 0, 0.5f + WH - DEPTH, 0.5f - WH,   DEPTH + 0.0001f, 0.5f + WH,       0.5f + WH },

    { 0, 0.5f - WH + DEPTH, 0.5f - WH,   DEPTH,  0.5f + WH - DEPTH, DEPTH + 0.5f - WH },
    { 0, 0.5f - WH + DEPTH, 0.5f + WH - DEPTH, DEPTH, 0.5f + WH - DEPTH, 0.5f + WH },
};

static ChunkVertex s_frame[5 * 36];
static int s_frameN = -1;

struct FrameVtx { float u, v, x, y, z; };
static FrameVtx s_framePT[5 * 36] __attribute__((aligned(64)));
static long long s_frameFlat = -1;

static void buildFrame() {

    meshUseFaceShade(false);
    s_frameN = 0;
    for (int b = 0; b < 5; b++) {
        const float* k = kBoxes[b];
        int n = emitPartialBox(&g_world, 0, 150, 0, BLOCK_PLANKS, PLANK_BIRCH,
                               k[0], k[1], k[2], k[3], k[4], k[5],
                               0, 0, s_frame + s_frameN, 0);

        if (b == 0)
            for (int i = 0; i < n; i++) {
                s_frame[s_frameN + i].u += (9 - 6) * TILE_UV;
                s_frame[s_frameN + i].v += (11 - 13) * TILE_UV;
            }
        s_frameN += n;
    }
    meshUseFaceShade(true);
    s_frameFlat = s_frameN > 0 ? (long long)s_frame[0].color : -1;
    for (int i = 0; i < s_frameN; i++) {
        if (s_frame[i].color != (unsigned int)s_frameFlat) s_frameFlat = -1;
        s_framePT[i] = { s_frame[i].u, s_frame[i].v, s_frame[i].x, s_frame[i].y, s_frame[i].z };
    }
    dcacheFlush(s_framePT, sizeof(s_framePT));
}

static void drawFrame(float yRot, unsigned int col) {
    if (s_frameN < 0) buildFrame();
    if (s_frameN <= 0) return;
    if (s_frameFlat >= 0) {
        g_renderer.MatrixPush();
        g_renderer.MatrixRotateY((yRot + 90) * DEG);
        RenderVec3 c = { -0.5f, -150.5f, -0.5f };
        g_renderer.MatrixTranslateV(&c);
        g_renderer.StateSetFaceCull(true);
        g_renderer.StateSetFrontFaceCCW(true);
        textureBind(&g_terrain);
        g_renderer.StateSetColour(mulColor((unsigned int)s_frameFlat, col));
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, s_frameN, s_framePT, Renderer::VERTEX_TYPE_PT);
        g_renderer.StateSetColour(0xFFFFFFFFu);
        g_renderer.MatrixPop();
        return;
    }

    static const int SLOTS = 4;
    static unsigned s_slotFrame = ~0u, s_slotCol[SLOTS];
    static ChunkVertex* s_slotMesh[SLOTS];
    static int s_slotN = 0;
    if (s_slotFrame != g_renderer.FrameId()) { s_slotFrame = g_renderer.FrameId(); s_slotN = 0; }
    ChunkVertex* m = 0;
    for (int i = 0; i < s_slotN && !m; i++)
        if (s_slotCol[i] == col) m = s_slotMesh[i];
    if (!m) {
        m = (ChunkVertex*)g_renderer.FrameAlloc(s_frameN * sizeof(ChunkVertex));
        if (!m) return;
        for (int i = 0; i < s_frameN; i++) {
            m[i] = s_frame[i];
            m[i].color = mulColor(s_frame[i].color, col);
        }
        if (s_slotN < SLOTS) { s_slotCol[s_slotN] = col; s_slotMesh[s_slotN++] = m; }
    }
    g_renderer.MatrixPush();

    g_renderer.MatrixRotateY((yRot + 90) * DEG);
    RenderVec3 c = { -0.5f, -150.5f, -0.5f };
    g_renderer.MatrixTranslateV(&c);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetFrontFaceCCW(true);
    textureBind(&g_terrain);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, s_frameN, m, Renderer::VERTEX_TYPE_PCT);
    g_renderer.MatrixPop();
}

static const int kMapSlots = 8;
static Minimap* s_maps[kMapSlots];
static short    s_mapId[kMapSlots];
static unsigned s_mapUsed[kMapSlots], s_mapClock;

static Minimap* frameMinimap(short id) {
    int victim = 0;
    for (int i = 0; i < kMapSlots; i++) {
        if (s_maps[i] && s_mapId[i] == id) { s_mapUsed[i] = ++s_mapClock; return s_maps[i]; }
        if (!s_maps[i]) { victim = i; break; }
        if (s_mapUsed[i] < s_mapUsed[victim]) victim = i;
    }
    if (!s_maps[victim]) s_maps[victim] = new Minimap(false);
    s_mapId[victim] = id;
    s_mapUsed[victim] = ++s_mapClock;
    return s_maps[victim];
}

void itemFrameRendererFree() {
    for (Minimap*& m : s_maps) { delete m; m = 0; }
}

static void drawMap(ItemFrame* f, unsigned int col) {
    g_renderer.MatrixRotateY(180 * DEG);
    g_renderer.MatrixRotateZ(180 * DEG);
    RenderVec3 s = { 1.0f / 256.0f, 1.0f / 256.0f, 1.0f / 256.0f };
    g_renderer.MatrixScaleV(&s);
    RenderVec3 t = { -65, -107, -3 };
    g_renderer.MatrixTranslateV(&t);

    g_renderer.StateSetDepthWrite(false);
    if (const Texture* bg = itemHandMapBg()) {
        textureBind(bg);
        struct V { float u, v; unsigned int c; float x, y, z; };
        const float vo = 7;
        V q[6] = {
            { 0, 1, col, 0 - vo,   128 + vo, 0 }, { 1, 1, col, 128 + vo, 128 + vo, 0 },
            { 1, 0, col, 128 + vo, 0 - vo,   0 },
            { 0, 1, col, 0 - vo,   128 + vo, 0 }, { 1, 0, col, 128 + vo, 0 - vo,   0 },
            { 0, 0, col, 0 - vo,   0 - vo,   0 },
        };
        if (void* p = g_renderer.FrameCopy(q, sizeof(q)))
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, p, Renderer::VERTEX_TYPE_PCT);
    }
    const ItemInstance& it = f->getItem();
    if (MapItemSavedData* data = MapItem::getSavedData(it.data, &g_level))
        frameMinimap(it.data)->render(0, data, f->entityId, col);
    g_renderer.StateSetDepthWrite(true);
}

static const float LOD_DIST = 5.0f;

static bool drawFarIcon(ItemFrame* f, const ItemInstance& it, unsigned int brCol) {
    if (!g_level.player || it.isFoil()) return false;
    const float dx = f->x - g_level.player->x, dy = f->y - g_level.player->y, dz = f->z - g_level.player->z;
    if (dx * dx + dy * dy + dz * dz < LOD_DIST * LOD_DIST) return false;
    ItemLayers layers;
    if (itemLayers(it.id, it.data, &layers, it.customColor)) return false;
    float u0, v0, u1, v1;
    unsigned int tint = 0xFFFFFFFFu;
    const Texture* tex = itemFlatIconUV(it.id, it.data, &u0, &v0, &u1, &v1, &tint);
    if (!tex) return false;
    static const float kIdentity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    static const float kFront[3] = { 0, 0, -1 };
    const unsigned int c = mulColor(tint, mobDirLitColor(kIdentity, kFront, brCol));

    const float z = -1.0f / 16.0f;
    const ChunkVertex q[6] = {
        { u1, v0, c, 0, 1, z }, { u0, v0, c, 1, 1, z }, { u0, v1, c, 1, 0, z },
        { u0, v1, c, 1, 0, z }, { u1, v1, c, 0, 0, z }, { u1, v0, c, 0, 1, z },
    };
    void* p = g_renderer.FrameCopy(q, sizeof(q));
    if (!p) return true;
    textureBindNoMip(tex);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, p, Renderer::VERTEX_TYPE_PCT);
    return true;
}

static void drawItem(ItemFrame* f, unsigned int brCol, unsigned int litCol) {
    const ItemInstance& it = f->getItem();
    if (it.isNull()) return;

    g_renderer.MatrixPush();
    RenderVec3 t = { (-7.25f / 16.0f) * Direction::STEP_X[f->dir], -0.18f,
                         (-7.25f / 16.0f) * Direction::STEP_Z[f->dir] };
    g_renderer.MatrixTranslateV(&t);
    g_renderer.MatrixRotateY((180 + f->yRot) * DEG);
    g_renderer.MatrixRotateZ(-90 * f->getRotation() * DEG);
    switch (f->getRotation()) {
        case 1: { RenderVec3 o = { -0.16f, -0.16f, 0 }; g_renderer.MatrixTranslateV(&o); break; }
        case 2: { RenderVec3 o = { 0, -0.32f, 0 };      g_renderer.MatrixTranslateV(&o); break; }
        case 3: { RenderVec3 o = { 0.16f, -0.16f, 0 };  g_renderer.MatrixTranslateV(&o); break; }
    }

    if (it.id == ITEM_MAP) {
        drawMap(f, litCol);
        g_renderer.MatrixPop();
        return;
    }

    RenderVec3 bob = { 0, 0.1f, 0 };
    g_renderer.MatrixTranslateV(&bob);

    static ItemModelRenderer s_model;
    if (!itemIsFlat2D(it.id)) {

        RenderVec3 s0 = { 1.25f, 1.25f, 1.25f };
        g_renderer.MatrixScaleV(&s0);
        RenderVec3 up = { 0, 0.05f, 0 };
        g_renderer.MatrixTranslateV(&up);
        const unsigned char bid = (unsigned char)it.id;
        if (isStairs(bid) || isFence(bid) || isFenceGate(bid) || isWall(bid))
            g_renderer.MatrixRotateY(-90 * DEG);
        const float s = isCrossShaped((unsigned char)it.id) ? 0.5f : 0.25f;
        RenderVec3 s1 = { s, s, s };
        g_renderer.MatrixScaleV(&s1);

        if (s_model.buildShared(it.id, it.data, brCol, it.customColor, it.isFoil())) {
            RenderVec3 c = { -0.5f, -150.5f, -0.5f };
            g_renderer.MatrixTranslateV(&c);
            if (isCrossShaped((unsigned char)it.id)) g_renderer.StateSetFaceCull(false);
            else { g_renderer.StateSetFaceCull(true); g_renderer.StateSetFrontFaceCCW(true); }
            s_model.drawShared(true);
            g_renderer.StateSetFaceCull(true);
        }
    } else {

        RenderVec3 s0 = { 1 / 1.95f, 1 / 1.95f, 1 / 1.95f };
        g_renderer.MatrixScaleV(&s0);
        RenderVec3 dn = { 0, -0.05f, 0 };
        g_renderer.MatrixTranslateV(&dn);
        g_renderer.MatrixRotateY(180 * DEG);
        const float w = 1 / 16.0f, margin = 0.35f / 16.0f;
        RenderVec3 o = { -0.5f, -0.25f, (w + margin) * 0.5f };
        g_renderer.MatrixTranslateV(&o);

        int stage = -1;
        if (it.id == ITEM_COMPASS)
            stage = dimIsNatural()
                  ? Dial::compassFrame((float)g_level.spawnX, (float)g_level.spawnZ,
                                       f->x, f->z, 180.0f + f->dir * 90.0f)
                  : itemAnimFrame(ITEM_COMPASS, 0);
        else if (it.id == ITEM_CLOCK)
            stage = itemAnimFrame(ITEM_CLOCK, 0);

        g_renderer.StateSetFaceCull(true);
        g_renderer.StateSetFrontFaceCCW(true);
        if (stage < 0 && drawFarIcon(f, it, brCol)) {

        } else if (stage >= 0) {
            if (s_model.build(it.id, it.data, stage, -1, it.isFoil())) s_model.draw(brCol, true);
        } else if (s_model.buildShared(it.id, it.data, brCol, it.customColor, it.isFoil())) {
            s_model.drawShared(true);
        }
    }
    g_renderer.MatrixPop();
}

void ItemFrameRenderer::render(Entity* entity, float , float , float , float , float ) {
    if (!g_haveTerrain) return;
    ItemFrame* f = (ItemFrame*)entity;

    const int xt = f->xTile + Direction::STEP_X[f->dir];
    const int yt = f->yTile;
    const int zt = f->zTile + Direction::STEP_Z[f->dir];

    unsigned int brCol = lightKeyRGB(f->getLightKey(), ENTITY_LIGHT_FLOOR);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 t = { xt + 0.5f - g_relBaseX, yt + 0.5f - g_relBaseY, zt + 0.5f - g_relBaseZ };
    g_renderer.MatrixTranslateV(&t);

    RenderMatrix lm;
    g_renderer.MatrixPush();
    g_renderer.MatrixRotateY((f->yRot + 90) * DEG);
    g_renderer.MatrixGet(lm.m);
    g_renderer.MatrixPop();
    static const float OUT[3] = { 1.0f, 0.0f, 0.0f };
    unsigned int litCol = mobDirLitColor((const float*)&lm, OUT, brCol);

    int bias = 0;
    if (const Entity* p = g_level.player)
        if ((p->x - xt - 0.5f) * Direction::STEP_X[f->dir] + (p->z - zt - 0.5f) * Direction::STEP_Z[f->dir] > -0.5f) bias = 4;
    g_renderer.StateSetDepthBias(bias);
    drawFrame(f->yRot, litCol);
    g_renderer.StateSetDepthBias(2 * bias);
    drawItem(f, brCol, litCol);
    g_renderer.StateSetDepthBias(0);

    g_renderer.MatrixPop();
}
