
#include "render/render_manager.h"
#include "client/renderer/level/redstone_dynamic.h"
#include "client/renderer/level/frustum.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "platform/dcache.h"
#include <malloc.h>
#include <cstring>
#include <vector>

int emitRedstone(const World* w, int gx, int y, int gz, unsigned char id, unsigned char data,
                 ChunkVertex* out, int n, unsigned int bright);

namespace {

struct RedVertex { short u, v; unsigned int color; signed char nx, ny, nz, pad; float x, y, z; };
static_assert(sizeof(RedVertex) == 24, "VERTEX_TYPE_NEAR_PATCH");

struct RedData {
    std::vector<unsigned short> cells;
    RedVertex* mesh = 0;
    int meshN = 0;
    unsigned int sig = 0;
    bool built = false;
};
struct RedSlot {
    unsigned short gen;
    int ox, oy, oz;
    bool checked;
    RedData* d;
};
RedSlot s_slot[WORLD_CHUNKS_X * WORLD_CHUNKS_Z * N_SECTIONS];
std::vector<ChunkVertex> s_scratch;

struct Org { int ox, oy, oz; unsigned short gen; };

void dropMesh(RedData* d) {
    if (d->mesh) g_renderer.DeferFree(d->mesh);
    d->mesh = 0; d->meshN = 0; d->built = false;
}

void rescan(RedSlot& r, const World* w, const Org* s) {
    r.checked = true;
    r.gen = s->gen; r.ox = s->ox; r.oy = s->oy; r.oz = s->oz;
    const BlockSection& bs = w->bsec[bsSection(w, s->ox, s->oy, s->oz)];
    bool maybe;
    if (!bs.page) maybe = isDynRedstone(bs.uniform);
    else if (bs.palN) {
        maybe = false;
        for (int i = 0; i < bs.palN && !maybe; i++) maybe = isDynRedstone(bs.pal[i]);
    } else maybe = true;

    if (r.d) { dropMesh(r.d); r.d->cells.clear(); }
    if (maybe) {
        for (int lx = 0; lx < 16; lx++)
            for (int lz = 0; lz < 16; lz++)
                for (int ly = 0; ly < 16; ly++)
                    if (isDynRedstone(worldBlock(w, s->ox + lx, s->oy + ly, s->oz + lz))) {
                        if (!r.d) r.d = new RedData;
                        r.d->cells.push_back((unsigned short)((lx << 8) | (ly << 4) | lz));
                    }
    }
    if (r.d && r.d->cells.empty()) { delete r.d; r.d = 0; }
}

unsigned int signature(const World* w, const Org* s, const RedData* d) {
    unsigned int h = 2166136261u;
    for (size_t i = 0; i < d->cells.size(); i++) {
        const int c = d->cells[i];
        const int x = s->ox + (c >> 8), y = s->oy + ((c >> 4) & 15), z = s->oz + (c & 15);
        const unsigned char id = worldBlock(w, x, y, z);
        h = (h ^ id) * 16777619u;
        if (!isDynRedstone(id)) continue;
        h = (h ^ worldData(w, x, y, z)) * 16777619u;
        h = (h ^ (unsigned int)lightKeyAt(w, x, y, z)) * 16777619u;
    }
    return h;
}

void emit(const World* w, const Org* s, RedData* d, unsigned int sig) {
    dropMesh(d);
    d->sig = sig;
    d->built = true;
    s_scratch.resize(d->cells.size() * (size_t)REDSTONE_MAX_VERTS);
    int n = 0;
    for (size_t i = 0; i < d->cells.size(); i++) {
        const int c = d->cells[i];
        const int x = s->ox + (c >> 8), y = s->oy + ((c >> 4) & 15), z = s->oz + (c & 15);
        const unsigned char id = worldBlock(w, x, y, z);
        if (!isDynRedstone(id)) continue;
        n = emitRedstone(w, x, y, z, id, worldData(w, x, y, z), &s_scratch[0], n,
                         lightKeyColor(lightKeyAt(w, x, y, z)));
    }
    if (n <= 0) return;

    for (int i = 0; i < n; i++) {
        s_scratch[i].x -= (float)s->ox; s_scratch[i].y -= (float)s->oy; s_scratch[i].z -= (float)s->oz;
    }
    const size_t bytes = (size_t)n * sizeof(RedVertex);
    const size_t alloc = (bytes + 63) & ~(size_t)63;
    d->mesh = (RedVertex*)memalign(64, alloc);
    if (!d->mesh) { d->built = false; return; }

    for (int i = 0; i < n; i++) {
        const ChunkVertex& v = s_scratch[i];
        const signed char* kn = g_keyNormal[v.color >> 24];
        d->mesh[i] = RedVertex{ uvQ(v.u), uvQ(v.v), v.color | 0xFF000000u, kn[0], kn[1], kn[2], 0, v.x, v.y, v.z };
    }
    dcacheFlush(d->mesh, alloc);
    d->meshN = n;
}

}

void redstoneDynamicDraw(World* w, const ChunkMesh* const* vis, int nVis) {
    for (int i = 0; i < nVis; i++) {
        const ChunkMesh* c = vis[i];
        const int ci = (int)(c - w->chunks);
        for (int si = 0; si < N_SECTIONS; si++) {
            const Org org = { c->ox, si * SECTION_SY, c->oz, c->sec[si].gen };
            const Org* s = &org;
            RedSlot& r = s_slot[ci * N_SECTIONS + si];
            if (!r.checked || r.gen != s->gen || r.ox != s->ox || r.oy != s->oy || r.oz != s->oz)
                rescan(r, w, s);
            if (!r.d) continue;

            if (!boxInFrustum((float)s->ox, (float)s->oy, (float)s->oz,
                              (float)(s->ox + 16), (float)(s->oy + 16), (float)(s->oz + 16))) continue;
            const unsigned int sig = signature(w, s, r.d);
            if (!r.d->built || sig != r.d->sig) emit(w, s, r.d, sig);
            if (!r.d->meshN) continue;
            g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
            g_renderer.MatrixPush();
            g_renderer.MatrixSetIdentity();
            RenderVec3 t = { s->ox - g_relBaseX, s->oy - g_relBaseY, s->oz - g_relBaseZ };
            g_renderer.MatrixTranslateV(&t);

            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, r.d->meshN, r.d->mesh, Renderer::VERTEX_TYPE_NEAR_PATCH);
            g_renderer.MatrixPop();
        }
    }
}

void redstoneDynamicFree() {
    for (RedSlot& r : s_slot) {
        if (r.d) { dropMesh(r.d); delete r.d; r.d = 0; }
        r.checked = false;
    }
    std::vector<ChunkVertex>().swap(s_scratch);
}
