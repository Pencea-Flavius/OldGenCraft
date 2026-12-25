
#include "render/render_manager.h"
#include "platform/dcache.h"
#include <malloc.h>
#include <string.h>
#include "client/renderer/item_model.h"
#include "client/renderer/glint.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "client/renderer/item_hand.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include <cstdlib>
#include <cstring>

extern Texture g_terrain;
extern bool    g_haveTerrain;

static const float DEG2RAD = 3.14159265f / 180.0f;

namespace {
struct MeshCacheEntry { short id; short data; int stage; int color; int count; unsigned int used, frame; ChunkVertex* verts; };
const int MESH_CACHE_N = 24;
const unsigned int MESH_CACHE_BYTES = 128 * 1024;
MeshCacheEntry s_meshCache[MESH_CACHE_N];
int s_meshCacheN = 0;
unsigned int s_meshCacheBytes = 0, s_meshCacheClock = 0;

void meshCacheCheckPack() {
    static int s_gen = 0;
    if (s_gen == textureGeneration()) return;
    s_gen = textureGeneration();
    for (int i = 0; i < s_meshCacheN; i++) free(s_meshCache[i].verts);
    s_meshCacheN = 0;
    s_meshCacheBytes = 0;
}

MeshCacheEntry* meshCacheFind(short id, short data, int stage, int color) {
    meshCacheCheckPack();
    for (int i = 0; i < s_meshCacheN; i++)
        if (s_meshCache[i].id == id && s_meshCache[i].data == data && s_meshCache[i].stage == stage &&
            s_meshCache[i].color == color) {
            s_meshCache[i].used = ++s_meshCacheClock;
            s_meshCache[i].frame = g_renderer.FrameId();
            return &s_meshCache[i];
        }
    return 0;
}

bool meshCacheEvictOldest() {
    int old = -1;
    for (int i = 0; i < s_meshCacheN; i++)
        if (s_meshCache[i].frame != g_renderer.FrameId() && (old < 0 || s_meshCache[i].used < s_meshCache[old].used)) old = i;
    if (old < 0) return false;
    s_meshCacheBytes -= (unsigned int)s_meshCache[old].count * sizeof(ChunkVertex);
    free(s_meshCache[old].verts);
    s_meshCache[old] = s_meshCache[--s_meshCacheN];
    return true;
}
void meshCacheAdd(short id, short data, int stage, int color, const ChunkVertex* v, int count) {
    const unsigned int bytes = (unsigned int)count * sizeof(ChunkVertex);

    if (count <= 0 || bytes > MESH_CACHE_BYTES / 2) return;
    while (s_meshCacheN == MESH_CACHE_N || s_meshCacheBytes + bytes > MESH_CACHE_BYTES)
        if (!meshCacheEvictOldest()) return;
    ChunkVertex* copy = (ChunkVertex*)malloc(bytes);
    if (!copy) return;
    memcpy(copy, v, bytes);
    MeshCacheEntry& e = s_meshCache[s_meshCacheN++];
    e.id = id; e.data = data; e.stage = stage; e.color = color; e.count = count; e.verts = copy;
    e.used = ++s_meshCacheClock;
    e.frame = g_renderer.FrameId();
    s_meshCacheBytes += bytes;
}
}

static const Texture* itemModelTexture(short id, short data, bool flat) {
    return flat ? itemFlatTexture(id, data)
         : (id == BLOCK_CHEST) ? chestModelTexture()
         : (id == BLOCK_TRAPPED_CHEST) ? trappedChestModelTexture()
         : (id == BLOCK_ENDER_CHEST) ? enderChestModelTexture()
         : (g_haveTerrain ? &g_terrain : (const Texture*)0);
}

static int itemTriAxis(const ChunkVertex* base, int i, float nrm[3]);

bool ItemModelRenderer::build(short id, short data, int bowStage, int color, bool foil) {
    m_foil = foil;
    if (id != m_id || data != m_data || bowStage != m_bowStage || color != m_color ||
        m_texGen != textureGeneration()) {
        m_id = id; m_data = data; m_bowStage = bowStage; m_color = color;
        m_texGen = textureGeneration();
        m_flat = bowStage != AS_BLOCK && itemIsFlat2D(id);
        const ChunkVertex* src;
        int n;
        if (const MeshCacheEntry* e = meshCacheFind(id, data, bowStage, color)) {
            src = e->verts; n = e->count;
        } else {

            static ChunkVertex s_build[MESH_MAX];
            n = m_flat ? itemBuildFlatMesh(id, data, s_build, bowStage, MESH_MAX, color)
                       : itemBuildBlockMesh(id, data, s_build);
            meshCacheAdd(id, data, bowStage, color, s_build, n);
            src = s_build;
        }
        if (n > m_cap) {
            free(m_base);
            m_base = (ChunkVertex*)malloc((size_t)n * sizeof(ChunkVertex));
            m_cap = m_base ? n : 0;
        }
        m_count = n <= m_cap ? n : 0;
        if (m_count) memcpy(m_base, src, (size_t)m_count * sizeof(ChunkVertex));
        else m_id = -1;

        const int tris = m_count / 3;
        if (tris > m_axisCap) {
            free(m_axis);
            m_axis = (signed char*)malloc((size_t)tris);
            m_axisCap = m_axis ? tris : 0;
        }
        m_allAxis = false;
        if (m_axis && tris <= m_axisCap) {
            float nrm[3];
            m_allAxis = true;
            for (int t = 0; t < tris; t++) {
                m_axis[t] = (signed char)itemTriAxis(m_base, t * 3, nrm);
                if (m_axis[t] < 0) m_allAxis = false;
            }
        }
        m_buildSerial++;

        m_tex = itemModelTexture(id, data, m_flat);
    }
    return m_count > 0;
}

static void itemLightMatrix(RenderMatrix* m, const float* toWorld) {
    g_renderer.MatrixGet(m->m);
    if (!toWorld) return;
    const float* a = toWorld;
    const float* b = (const float*)m;
    float c[16];
    for (int i = 0; i < 16; i++) c[i] = b[i];
    for (int col = 0; col < 3; col++)
        for (int row = 0; row < 3; row++)
            c[col * 4 + row] = a[row] * b[col * 4]
                             + a[4 + row] * b[col * 4 + 1]
                             + a[8 + row] * b[col * 4 + 2];
    for (int i = 0; i < 16; i++) ((float*)m)[i] = c[i];
}

static int itemTriAxis(const ChunkVertex* base, int i, float nrm[3]) {
    const ChunkVertex& a = base[i];
    const ChunkVertex& b = base[i + 1];
    const ChunkVertex& c = base[i + 2];
    const float e1x = b.x - a.x, e1y = b.y - a.y, e1z = b.z - a.z;
    const float e2x = c.x - a.x, e2y = c.y - a.y, e2z = c.z - a.z;
    nrm[0] = e1y * e2z - e1z * e2y;
    nrm[1] = e1z * e2x - e1x * e2z;
    nrm[2] = e1x * e2y - e1y * e2x;
    if (nrm[1] == 0.0f && nrm[2] == 0.0f && nrm[0] != 0.0f) return nrm[0] > 0 ? 0 : 1;
    if (nrm[0] == 0.0f && nrm[2] == 0.0f && nrm[1] != 0.0f) return nrm[1] > 0 ? 2 : 3;
    if (nrm[0] == 0.0f && nrm[1] == 0.0f && nrm[2] != 0.0f) return nrm[2] > 0 ? 4 : 5;
    return -1;
}

static void itemShadeCopy(ChunkVertex* out, const ChunkVertex* base, int n,
                          unsigned int brCol, const float* lmf, const signed char* axes = 0) {
    static const float kIdentity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    if (!lmf) lmf = kIdentity;

    unsigned int axisLit[6];
    unsigned char axisDone = 0;
    int i = 0;
    for (; i + 2 < n; i += 3) {

        float nrm[3];
        int ax = axes ? axes[i / 3] : itemTriAxis(base, i, nrm);
        if (ax < 0 && axes) itemTriAxis(base, i, nrm);
        unsigned int lit;
        if (ax < 0) lit = mobDirLitColor(lmf, nrm, brCol);
        else {
            if (!(axisDone & (1 << ax))) {
                static const float AXN[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
                axisLit[ax] = mobDirLitColor(lmf, AXN[ax], brCol);
                axisDone |= (unsigned char)(1 << ax);
            }
            lit = axisLit[ax];
        }
        for (int k = 0; k < 3; k++) {
            out[i + k] = base[i + k];
            out[i + k].color = mulColor(base[i + k].color, lit);
        }
    }
    for (; i < n; i++) {
        out[i] = base[i];
        out[i].color = mulColor(base[i].color, brCol);
    }
}

void ItemModelRenderer::draw(unsigned int brCol, bool noMip, bool priority,
                             const float* toWorld) {
    if (m_count <= 0) return;

    if ((priority || m_keepLit) && m_allAxis && m_count % 3 == 0) {
        RenderMatrix lm;
        itemLightMatrix(&lm, toWorld);
        static const float AXN[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
        unsigned int key[7];
        key[0] = brCol;
        for (int a = 0; a < 6; a++) key[1 + a] = mobDirLitColor((const float*)&lm, AXN[a], brCol);
        if (m_litCap < m_count) {
            for (int b = 0; b < 2; b++) { if (m_lit[b]) g_renderer.DeferFree(m_lit[b]); m_lit[b] = 0; m_litDrawn[b] = 0xFFFFFFFFu; }
            m_litCap = 0; m_litFront = -1;
            m_lit[0] = (ChunkVertex*)memalign(64, (size_t)m_count * sizeof(ChunkVertex));
            m_lit[1] = m_lit[0] ? (ChunkVertex*)memalign(64, (size_t)m_count * sizeof(ChunkVertex)) : 0;
            if (m_lit[1]) m_litCap = m_count;
            else if (m_lit[0]) { free(m_lit[0]); m_lit[0] = 0; }
        }
        const unsigned int fid = g_renderer.FrameId();
        const bool hit = m_litCap >= m_count && m_litFront >= 0 && m_litSerial == m_buildSerial &&
                         memcmp(key, m_litKey, sizeof(key)) == 0;
        const int wb = m_litFront < 0 ? 0 : 1 - m_litFront;
        const bool wbFree = m_litDrawn[wb] == 0xFFFFFFFFu || fid - m_litDrawn[wb] >= 2;
        if (m_litCap >= m_count && (hit || wbFree)) {
            if (!hit) {
                const int b = wb;

                ChunkVertex* out = m_lit[b];
                for (int i = 0; i < m_count; i += 3) {
                    const unsigned int lit = key[1 + m_axis[i / 3]];
                    for (int k = 0; k < 3; k++) {
                        out[i + k] = m_base[i + k];
                        out[i + k].color = mulColor(m_base[i + k].color, lit);
                    }
                }
                dcacheFlush(out, (size_t)m_count * sizeof(ChunkVertex));
                m_litFront = b;
                memcpy(m_litKey, key, sizeof(key));
                m_litSerial = m_buildSerial;
            }
            ChunkVertex* v = m_lit[m_litFront];
            m_litDrawn[m_litFront] = fid;
            if (m_tex) { noMip ? textureBindNoMip(m_tex) : textureBind(m_tex); }
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, m_count, v, Renderer::VERTEX_TYPE_PCT);
            if (m_foil && m_flat) glintDraw3D(v, m_count, 0.0f, 0.0f);
            return;
        }
    }

    ChunkVertex* v = (ChunkVertex*)(priority ? g_renderer.FrameAllocPriority(m_count * sizeof(ChunkVertex))
                                             : g_renderer.FrameAlloc(m_count * sizeof(ChunkVertex)));
    if (!v) return;
    RenderMatrix lm;
    itemLightMatrix(&lm, toWorld);
    itemShadeCopy(v, m_base, m_count, brCol, (const float*)&lm, m_axis);
    if (m_tex) { noMip ? textureBindNoMip(m_tex) : textureBind(m_tex); }
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, m_count, v, Renderer::VERTEX_TYPE_PCT);

    if (m_foil && m_flat) glintDraw3D(v, m_count, 0.0f, 0.0f);
}

namespace {
struct SharedItem {
    short          id;
    short          data;
    int            color;
    unsigned int   col;
    int            count;
    void*          verts;
    const Texture* tex;
    bool           flat;
};
const int SHARED_SLOTS = 8;
SharedItem   s_shared[SHARED_SLOTS];
int          s_sharedN  = 0;
unsigned int s_sharedFrame = 0;
}

bool ItemModelRenderer::buildShared(short id, short data, unsigned int brCol, int color, bool foil) {
    m_foil = foil;
    if (s_sharedFrame != g_renderer.FrameId()) { s_sharedFrame = g_renderer.FrameId(); s_sharedN = 0; }

    m_sharedSlot = -1;
    int loose = -1;
    for (int i = 0; i < s_sharedN; i++) {
        if (s_shared[i].id != id || s_shared[i].data != data || s_shared[i].color != color) continue;
        if (s_shared[i].col == brCol) {
            m_sharedSlot = i;
            return s_shared[i].count > 0;
        }
        if (loose < 0) loose = i;
    }

    if (loose >= 0 && s_sharedN >= SHARED_SLOTS / 2) {
        m_sharedSlot = loose;
        return s_shared[loose].count > 0;
    }

    if (s_sharedN >= SHARED_SLOTS) {
        m_sharedSlot = -2;
        m_fallbackCol = brCol;
        return build(id, data, -1, color, foil);
    }

    if (const MeshCacheEntry* e = meshCacheFind(id, data, -1, color)) {
        ChunkVertex* v = (ChunkVertex*)g_renderer.FrameAlloc(e->count * sizeof(ChunkVertex));
        if (!v) return false;
        itemShadeCopy(v, e->verts, e->count, brCol, 0);
        const bool flat = itemIsFlat2D(id);
        s_shared[s_sharedN].id = id; s_shared[s_sharedN].data = data; s_shared[s_sharedN].color = color;
        s_shared[s_sharedN].col = brCol;
        s_shared[s_sharedN].count = e->count; s_shared[s_sharedN].verts = v;
        s_shared[s_sharedN].tex = itemModelTexture(id, data, flat); s_shared[s_sharedN].flat = flat;
        m_sharedSlot = s_sharedN++;
        return true;
    }

    if (!build(id, data, -1, color, foil)) {

        s_shared[s_sharedN].id = id; s_shared[s_sharedN].data = data; s_shared[s_sharedN].color = color;
        s_shared[s_sharedN].col = brCol;
        s_shared[s_sharedN].count = 0; s_shared[s_sharedN].verts = 0;
        s_shared[s_sharedN].tex = 0;  s_shared[s_sharedN].flat = false;
        s_sharedN++;
        return false;
    }

    ChunkVertex* v = (ChunkVertex*)g_renderer.FrameAlloc(m_count * sizeof(ChunkVertex));
    if (!v) return false;

    itemShadeCopy(v, m_base, m_count, brCol, 0, m_axis);
    s_shared[s_sharedN].id = id; s_shared[s_sharedN].data = data; s_shared[s_sharedN].color = color;
    s_shared[s_sharedN].col = brCol;
    s_shared[s_sharedN].count = m_count; s_shared[s_sharedN].verts = v;
    s_shared[s_sharedN].tex = m_tex;     s_shared[s_sharedN].flat = m_flat;
    m_sharedSlot = s_sharedN++;
    return true;
}

void ItemModelRenderer::drawShared(bool noMip) {
    if (m_sharedSlot == -2) { draw(m_fallbackCol, noMip); return; }
    if (m_sharedSlot < 0) return;
    const SharedItem& s = s_shared[m_sharedSlot];
    if (s.count <= 0 || !s.verts) return;
    if (s.tex) { noMip ? textureBindNoMip(s.tex) : textureBind(s.tex); }
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, s.count, s.verts, Renderer::VERTEX_TYPE_PCT);
    if (m_foil && s.flat) glintDraw3D((const ChunkVertex*)s.verts, s.count, 0.0f, 0.0f);
}

void ItemModelRenderer::drawMesh(ChunkVertex* m, int n, unsigned int brCol,
                                 const Texture* tex, bool noMip) {
    if (n <= 0) return;
    if (brCol != 0xFFFFFFFFu)
        for (int i = 0; i < n; i++) m[i].color = mulColor(m[i].color, brCol);
    if (tex) { noMip ? textureBindNoMip(tex) : textureBind(tex); }

    void* v = g_renderer.FrameCopy(m, n * sizeof(ChunkVertex));
    if (!v) return;
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PCT);
}

void ItemModelRenderer::applyFlatPreTransform() {
    RenderVec3 t1 = { 0.0f, -0.3f, 0.0f };            g_renderer.MatrixTranslateV(&t1);
    RenderVec3 sc = { 1.5f, 1.5f, 1.5f };             g_renderer.MatrixScaleV(&sc);
    g_renderer.MatrixRotateY(50.0f * DEG2RAD);
    g_renderer.MatrixRotateZ(335.0f * DEG2RAD);
    RenderVec3 t2 = { -15.0f/16.0f, -1.0f/16.0f, 0.0f }; g_renderer.MatrixTranslateV(&t2);
}
