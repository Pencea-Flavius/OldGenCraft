#include "platform/sys.h"
#include <algorithm>
#include <cstring>

#include "world/level/world.h"
#include "util/prof.h"

#include <string.h>

static inline bool isSkyLitAt(const World* w, int x, int y, int z) {
    if (dimHasCeilingAt(x)) return false;
    if (y >= WORLD_H) return true;
    if (y < 0 || !worldReady(w, x, z)) return false;
    return y >= w->heightmap[worldColumn(w, x, z)];
}

static const signed char kLN[6][3] = {{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};

static const signed char kHN[4][2] = {{-1,0},{1,0},{0,-1},{0,1}};

static inline unsigned int lpack(const World* w, int x, int y, int z) {
    return ((unsigned)worldSlotIndex(w, x >> 4, z >> 4) << 15)
         | ((unsigned)(x & 15) << 11) | ((unsigned)(z & 15) << 7) | (unsigned)y;
}
static inline void lunpack(const World* w, unsigned int p, int* x, int* y, int* z) {
    const LevelChunk* c = &w->slots[(p >> 15) & 0xFF];
    *x = (c->x << 4) | (int)((p >> 11) & 15);
    *z = (c->z << 4) | (int)((p >> 7) & 15);
    *y = (int)(p & 0x7F);
}
static std::vector<unsigned int> g_lightBfs;

#define LIGHT_BFS_RESERVE   32768
#define LIGHT_QUEUE_RESERVE 32768

static inline unsigned int qpack(const World* w, int layer, int x, int y, int z) {
    return ((unsigned)layer << 23) | lpack(w, x, y, z);
}

static bool g_floodMarks = false;

static bool g_lightYield = true;

static bool g_floodConfine = false;
static int g_confCx = 0, g_confCz = 0;

static void markReaders(World* w, int x, int y, int z) {
    int cx[2], cz[2], sy[2], ncx = 1, ncz = 1, nsy = 1;
    cx[0] = (x - 1) >> 4;  if (((x + 1) >> 4) != cx[0]) cx[ncx++] = (x + 1) >> 4;
    cz[0] = (z - 1) >> 4;  if (((z + 1) >> 4) != cz[0]) cz[ncz++] = (z + 1) >> 4;
    int ylo = (y > 0) ? y - 1 : 0;
    int yhi = (y < WORLD_H - 1) ? y + 1 : WORLD_H - 1;
    sy[0] = ylo >> 4;      if ((yhi >> 4) != sy[0]) sy[nsy++] = yhi >> 4;
    for (int a = 0; a < ncx; a++)
        for (int b = 0; b < ncz; b++) {
            if (!worldChunkReady(w, cx[a], cz[b])) continue;
            ChunkMesh* m = worldMesh(w, cx[a], cz[b]);
            for (int c = 0; c < nsy; c++) m->sec[sy[c]].dirty = true;
        }
}

static bool g_markRecord = false;
static int g_recCx = 0, g_recCz = 0;
struct LightRec { unsigned int p; unsigned char old; };
static std::vector<LightRec> g_rec;

static bool g_editMarks = false;
static int g_markLast = -1;
static void markEdit(World* w, int x, int y, int z) {
    const int lx = x & 15, ly = y & 15, lz = z & 15;
    if (lx > 0 && lx < 15 && ly > 0 && ly < 15 && lz > 0 && lz < 15) {
        const int sec = worldSlotIndex(w, x >> 4, z >> 4) * N_SECTIONS + (y >> 4);
        if (sec == g_markLast) return;
        g_markLast = sec;
    }
    worldMarkDirty(w, x, y, z);
}
static inline void floodMark(World* w, int x, int y, int z, int old) {
    if (g_editMarks) { markEdit(w, x, y, z); return; }
    if (!g_floodMarks) return;
    if (!g_markRecord) { markReaders(w, x, y, z); return; }
    if ((x >> 4) == g_recCx && (z >> 4) == g_recCz) return;
    g_rec.push_back({ lpack(w, x, y, z), (unsigned char)old });
}

static void markRecordedChanges(World* w, int layer) {
    std::stable_sort(g_rec.begin(), g_rec.end(),
                     [](const LightRec& a, const LightRec& b) { return a.p < b.p; });
    for (size_t i = 0; i < g_rec.size(); i++) {
        if (i > 0 && g_rec[i].p == g_rec[i - 1].p) continue;
        int x, y, z; lunpack(w, g_rec[i].p, &x, &y, &z);
        int now = (layer == 0) ? lightSkyGet(w, x, y, z) : lightBlockGet(w, x, y, z);
        if (now != g_rec[i].old) markReaders(w, x, y, z);
    }
    g_rec.clear();
}

static void lightOpacityTable(unsigned char* op) {
    for (int i = 0; i < 256; i++) op[i] = (unsigned char)lightOpacity((unsigned char)i);
}

static void lightFlood(World* w, int layer) {
    size_t head = 0;
    unsigned char opT[256];
    lightOpacityTable(opT);
    while (head < g_lightBfs.size()) {

        if (g_lightYield && (head & 1023) == 0) sysSleepUs(100);

        if (head >= 65536 && head * 2 >= g_lightBfs.size()) {
            g_lightBfs.erase(g_lightBfs.begin(), g_lightBfs.begin() + head);
            head = 0;
        }
        unsigned int p = g_lightBfs[head++];
        int x, y, z; lunpack(w, p, &x, &y, &z);

        const unsigned int slot = (p >> 15) & 0xFF;
        const LevelChunk* sc = &w->slots[slot];
        if (sc->resident) {
            const int lx = x & 15, lz = z & 15;
            const int cur = lightLayerGetAt(w, (int)((((slot << 7) | (unsigned)y) << 1) | (unsigned)layer), (lx << 4) | lz);
            if (cur <= 1) continue;
            const bool confOk = !g_floodConfine || (sc->x == g_confCx && sc->z == g_confCz);
            const BlockSection* secs = &w->bsec[slot * N_SECTIONS];
            for (int d = 0; d < 6; d++) {
                const int nlx = lx + kLN[d][0], ny = y + kLN[d][1], nlz = lz + kLN[d][2];
                if ((unsigned)nlx < 16u && (unsigned)nlz < 16u) {
                    if ((unsigned)ny >= (unsigned)WORLD_H || !confOk) continue;
                    const BlockSection* bs = &secs[ny >> 4];
                    unsigned char id;
                    if (!bs->page) id = bs->uniform;
                    else {
                        const int off = bsOffset(nlx, ny, nlz);
                        id = !bs->palN ? bs->page[off] : bs->pal[(bs->page[off >> 1] >> ((off & 1) << 2)) & 0x0F];
                    }
                    int op = opT[id]; if (op < 1) op = 1;
                    const int nl = cur - op;
                    if (nl <= 0) continue;
                    const int plane = (int)((((slot << 7) | (unsigned)ny) << 1) | (unsigned)layer);
                    const int pi = (nlx << 4) | nlz;
                    const int have = lightLayerGetAt(w, plane, pi);
                    if (have < nl) {
                        lightLayerSetAt(w, plane, pi, nl);
                        floodMark(w, x + kLN[d][0], ny, z + kLN[d][2], have);
                        g_lightBfs.push_back((slot << 15) | ((unsigned)nlx << 11) | ((unsigned)nlz << 7) | (unsigned)ny);
                    }
                    continue;
                }
                const int nx = x + kLN[d][0], nz = z + kLN[d][2];
                if (!worldReady(w, nx, nz)) continue;
                if (g_floodConfine && ((nx >> 4) != g_confCx || (nz >> 4) != g_confCz)) continue;
                int op = opT[worldBlock(w, nx, ny, nz)]; if (op < 1) op = 1;
                const int nl = cur - op;
                if (nl <= 0) continue;
                const int have = (layer == 0) ? lightSkyGet(w, nx, ny, nz) : lightBlockGet(w, nx, ny, nz);
                if (have < nl) {
                    if (layer == 0) lightSkySet(w, nx, ny, nz, nl); else lightBlockSet(w, nx, ny, nz, nl);
                    floodMark(w, nx, ny, nz, have);
                    g_lightBfs.push_back(lpack(w, nx, ny, nz));
                }
            }
            continue;
        }
        int cur = (layer == 0) ? lightSkyGet(w, x, y, z) : lightBlockGet(w, x, y, z);
        if (cur <= 1) continue;
        for (int d = 0; d < 6; d++) {
            int nx = x + kLN[d][0], ny = y + kLN[d][1], nz = z + kLN[d][2];
            if (ny < 0 || ny >= WORLD_H || !worldReady(w, nx, nz)) continue;
            if (g_floodConfine && ((nx >> 4) != g_confCx || (nz >> 4) != g_confCz)) continue;
            int op = opT[worldBlock(w, nx, ny, nz)]; if (op < 1) op = 1;
            int nl = cur - op;
            if (nl <= 0) continue;
            int have = (layer == 0) ? lightSkyGet(w, nx, ny, nz) : lightBlockGet(w, nx, ny, nz);
            if (have < nl) {
                if (layer == 0) lightSkySet(w, nx, ny, nz, nl); else lightBlockSet(w, nx, ny, nz, nl);
                floodMark(w, nx, ny, nz, have);
                g_lightBfs.push_back(lpack(w, nx, ny, nz));
            }
        }
    }
    g_lightBfs.clear();
}

#define FOR_RESIDENT_COLUMNS(w, si, x, z)                                     \
    for (int si = 0; si < (w)->slotN * (w)->slotN; si++)                      \
        if ((w)->slots[si].resident)                                          \
            for (int x = (w)->slots[si].x * 16; x < (w)->slots[si].x * 16 + 16; x++) \
                for (int z = (w)->slots[si].z * 16; z < (w)->slots[si].z * 16 + 16; z++)

void worldRecalcHeightmap(World* w) {
    FOR_RESIDENT_COLUMNS(w, si, x, z) {
            if ((x & 15) == 0 && (z & 15) == 0) sysSleepUs(100);
            int hy = 0;
            for (int y = WORLD_H - 1; y >= 0; y--) {
                if (lightOpacity(worldBlock(w, x, y, z)) > 0) { hy = y + 1; break; }
            }
            w->heightmap[worldColumn(w, x, z)] = (unsigned char)hy;
    }
}

void lightQueuesReserve(World* w) {
    g_lightBfs.reserve(LIGHT_BFS_RESERVE);
    w->lightQueue.reserve(LIGHT_QUEUE_RESERVE);
}

static void lightBfsShrink() {
    std::vector<unsigned int>().swap(g_lightBfs);
    g_lightBfs.reserve(LIGHT_BFS_RESERVE);
}

void worldInitLight(World* w) {
    lightClearAll(w);

    worldRecalcHeightmap(w);
    lightInitSkyFromHeightmap(w);

    g_lightBfs.clear();
    const int nSlots = w->slotN * w->slotN;
    FOR_RESIDENT_COLUMNS(w, si, x, z) {
        if ((x & 15) == 0 && (z & 15) == 0) {
            sysSleepUs(100);
            g_terrainProgress = 60 + (si * 10) / nSlots;
        }
        for (int y = 0; y < WORLD_H; y++) {
            int s = lightSkyGet(w, x, y, z);
            if (s <= 1) continue;
            for (int d = 0; d < 6; d++) {
                int nx = x + kLN[d][0], ny = y + kLN[d][1], nz = z + kLN[d][2];
                if (ny < 0 || ny >= WORLD_H || !worldReady(w, nx, nz)) continue;
                if (lightOpacity(worldBlock(w, nx, ny, nz)) >= 15) continue;
                if (lightSkyGet(w, nx, ny, nz) < s - 1) { g_lightBfs.push_back(lpack(w, x, y, z)); break; }
            }
        }

        if (g_lightBfs.size() >= 65536) lightFlood(w, 0);
    }
    lightFlood(w, 0);
    g_terrainProgress = 80;

    g_lightBfs.clear();
    FOR_RESIDENT_COLUMNS(w, si, x, z) {
        if ((x & 15) == 0 && (z & 15) == 0) {
            sysSleepUs(100);
            g_terrainProgress = 80 + (si * 5) / nSlots;
        }
        for (int y = 0; y < WORLD_H; y++) {
            int e = lightEmit(worldBlock(w, x, y, z));
            if (e > 0) { lightBlockSet(w, x, y, z, e); g_lightBfs.push_back(lpack(w, x, y, z)); }
        }
    }
    lightFlood(w, 1);

    lightBfsShrink();

    lightCompactAll(w);
}

void worldInitLightAfterPipeline(World* w) {
    for (int si = 0; si < w->slotN * w->slotN; si++)
        if (w->slots[si].resident && worldSlotBusy(&w->slots[si])) { worldInitLight(w); return; }
    lightBfsShrink();
    lightCompactAll(w);
}

void worldRecalcChunkHeightmap(World* w, int cx, int cz) {

    unsigned char opT[256];
    lightOpacityTable(opT);
    const bool ready = worldChunkReady(w, cx, cz);
    const BlockSection* secs = &w->bsec[worldSlotIndex(w, cx, cz) * N_SECTIONS];
    for (int lx = 0; lx < 16; lx++)
        for (int lz = 0; lz < 16; lz++) {
            int x = cx * 16 + lx, z = cz * 16 + lz, hy = 0;
            if (ready)
                for (int si = N_SECTIONS - 1; si >= 0 && !hy; si--) {
                    const BlockSection* s = &secs[si];
                    if (!s->page) { if (opT[s->uniform]) hy = si * SECTION_SY + SECTION_SY; continue; }
                    const int off0 = bsOffset(lx, si * SECTION_SY, lz);
                    for (int dy = SECTION_SY - 1; dy >= 0; dy--) {
                        const int off = off0 + dy;
                        const unsigned char id = !s->palN ? s->page[off]
                            : s->pal[(s->page[off >> 1] >> ((off & 1) << 2)) & 0x0F];
                        if (opT[id]) { hy = si * SECTION_SY + dy + 1; break; }
                    }
                }
            w->heightmap[worldColumn(w, x, z)] = (unsigned char)hy;
        }
}

static void lightSeamRemove(World* w, int cx, int cz, int layer) {
    struct RN { int x, y, z, lvl; };
    static std::vector<RN> rem;
    rem.clear();
    const int x0 = cx * 16, z0 = cz * 16;

    bool same[WORLD_H];
    for (int y = 0; y < WORLD_H; y++) same[y] = lightChunkPlaneSame(w, cx, cz, layer, y);
    for (int e = 0; e < 4; e++)
        for (int k = 0; k < 16; k++) {
            int ilx, ilz, ox, oz;
            switch (e) {
                case 0: ilx = 0;  ilz = k;  ox = x0 - 1;  oz = z0 + k;  break;
                case 1: ilx = 15; ilz = k;  ox = x0 + 16; oz = z0 + k;  break;
                case 2: ilx = k;  ilz = 0;  ox = x0 + k;  oz = z0 - 1;  break;
                default: ilx = k; ilz = 15; ox = x0 + k;  oz = z0 + 16; break;
            }
            if (!worldReady(w, ox, oz)) continue;
            const int ix = x0 + ilx, iz = z0 + ilz;

            const int top = (layer == 0) ? w->heightmap[worldColumn(w, ix, iz)] : WORLD_H;
            for (int y = top; y < WORLD_H; y++)
                if (!same[y] && lightChunkSnapshotGet(0, ilx, y, ilz) < 15) g_lightBfs.push_back(lpack(w, ix, y, iz));
            for (int y = 0; y < top; y++) {
                if (same[y]) continue;
                if (layer == 1 && lightPlaneAllDark(w, 1, ix, y, iz) &&
                    lightChunkSnapshotGet(1, ilx, y, ilz) == 0) continue;
                int old = lightChunkSnapshotGet(layer, ilx, y, ilz);
                int now = (layer == 0) ? lightSkyGet(w, ix, y, iz) : lightBlockGet(w, ix, y, iz);
                if (old > now && old > 1) rem.push_back({ ox, y, oz, old });
                if (now > old && now > 1) g_lightBfs.push_back(lpack(w, ix, y, iz));
            }
        }

    size_t head = 0;
    const size_t nSeeds = rem.size();
    while (head < rem.size()) {
        RN n = rem[head];
        const bool seed = head < nSeeds;
        head++;
        for (int d = seed ? -1 : 0; d < 6; d++) {
            int nx = n.x, ny = n.y, nz = n.z;
            if (d >= 0) { nx += kLN[d][0]; ny += kLN[d][1]; nz += kLN[d][2]; }
            if (ny < 0 || ny >= WORLD_H || !worldReady(w, nx, nz)) continue;
            if ((nx >> 4) == cx && (nz >> 4) == cz) continue;
            int nl = (layer == 0) ? lightSkyGet(w, nx, ny, nz) : lightBlockGet(w, nx, ny, nz);
            if (nl == 0) continue;
            int op = lightOpacity(worldBlock(w, nx, ny, nz)); if (op < 1) op = 1;
            if (nl == n.lvl - op) {
                floodMark(w, nx, ny, nz, nl);
                if (layer == 0) lightSkySet(w, nx, ny, nz, 0); else lightBlockSet(w, nx, ny, nz, 0);

                for (int h = 0; h < 4; h++) {
                    int ax = nx + kHN[h][0], az = nz + kHN[h][1];
                    if ((ax >> 4) == cx && (az >> 4) == cz) {
                        int v = (layer == 0) ? lightSkyGet(w, ax, ny, az) : lightBlockGet(w, ax, ny, az);
                        if (v > 1) g_lightBfs.push_back(lpack(w, ax, ny, az));
                    }
                }
                int e = (layer == 1) ? lightEmit(worldBlock(w, nx, ny, nz)) : 0;
                if (e > 0) { lightBlockSet(w, nx, ny, nz, e); g_lightBfs.push_back(lpack(w, nx, ny, nz)); }
                else rem.push_back({ nx, ny, nz, nl });
            } else if (nl > n.lvl - op) {
                g_lightBfs.push_back(lpack(w, nx, ny, nz));
            }
        }
    }
}

static void lightRelightOwn(World* w, int cx, int cz, int layer) {
    g_floodConfine = true; g_confCx = cx; g_confCz = cz;
    lightFlood(w, layer);
    g_floodConfine = false;
    lightSeamRemove(w, cx, cz, layer);
}

void worldInitChunkLight(World* w, int cx, int cz) {
    const int x0 = cx * 16, z0 = cz * 16;
    const bool relight = !worldSlotBusy(worldSlot(w, cx, cz));
    if (relight) lightChunkSnapshot(w, cx, cz);

    g_floodMarks = true;
    g_markRecord = relight; g_recCx = cx; g_recCz = cz; g_rec.clear();
    g_lightYield = false;
    worldRecalcChunkHeightmap(w, cx, cz);

    lightInitSkyChunk(w, cx, cz);

    lightChunkClearBlock(w, cx, cz);

    g_lightBfs.clear();
    for (int lx = 0; lx < 16; lx++)
        for (int lz = 0; lz < 16; lz++) {
            int x = x0 + lx, z = z0 + lz;
            int h = w->heightmap[worldColumn(w, x, z)];
            int top = h;
            for (int d = 0; d < 4; d++) {
                int nx = x + kHN[d][0], nz = z + kHN[d][1];
                if (!worldReady(w, nx, nz)) continue;
                int nh = w->heightmap[worldColumn(w, nx, nz)];
                if (nh > top) top = nh;
            }

            if (h > 0 && lightOpacity(worldBlock(w, x, h - 1, z)) < 15 && h < WORLD_H)
                g_lightBfs.push_back(lpack(w, x, h, z));
            for (int y = h; y < top && y < WORLD_H; y++)
                g_lightBfs.push_back(lpack(w, x, y, z));
        }
    if (relight) lightRelightOwn(w, cx, cz, 0);

    for (int e = 0; e < 4; e++) {
        bool dark[WORLD_H];
        {
            const int nx = x0 + (e == 0 ? -1 : e == 1 ? 16 : 0), nz = z0 + (e == 2 ? -1 : e == 3 ? 16 : 0);
            if (!worldReady(w, nx, nz)) continue;
            for (int y = 0; y < WORLD_H; y++) dark[y] = lightPlaneAllDark(w, 0, nx, y, nz);
        }
        for (int k = 0; k < 16; k++) {
            int lx, lz, ix, iz;
            switch (e) {
                case 0: lx = -1; lz = k;  ix = 0;  iz = k;  break;
                case 1: lx = 16; lz = k;  ix = 15; iz = k;  break;
                case 2: lx = k;  lz = -1; ix = k;  iz = 0;  break;
                default: lx = k; lz = 16; ix = k;  iz = 15; break;
            }
            int x = x0 + lx, z = z0 + lz;
            if (!worldReady(w, x, z)) continue;
            int ih = w->heightmap[worldColumn(w, x0 + ix, z0 + iz)];
            for (int y = 0; y < ih && y < WORLD_H; y++)
                if (!dark[y] && lightSkyGet(w, x, y, z) > 1) g_lightBfs.push_back(lpack(w, x, y, z));
        }
    }
    lightFlood(w, 0);
    if (relight) markRecordedChanges(w, 0);

    g_lightBfs.clear();
    {

        bool emits[256];
        for (int i = 0; i < 256; i++) emits[i] = lightEmit((unsigned char)i) > 0;
        bool scan[N_SECTIONS], any = false;
        for (int si = 0; si < N_SECTIONS; si++)
            any |= scan[si] = blockSectionMayHold(w, x0, si * SECTION_SY, z0, emits);

        unsigned char col[SECTION_SY];
        if (any)
        for (int lx = 0; lx < 16; lx++)
            for (int lz = 0; lz < 16; lz++) {
                int x = x0 + lx, z = z0 + lz;
                for (int si = 0; si < N_SECTIONS; si++) {
                    if (!scan[si]) continue;
                    blockSpanGet(w, x, si * SECTION_SY, z, SECTION_SY, col);
                    for (int dy = 0; dy < SECTION_SY; dy++) {
                        if (!emits[col[dy]]) continue;
                        const int y = si * SECTION_SY + dy;
                        int e = lightEmit(col[dy]);
                        lightBlockSet(w, x, y, z, e); g_lightBfs.push_back(lpack(w, x, y, z));
                    }
                }
            }
    }
    if (relight) lightRelightOwn(w, cx, cz, 1);

    for (int e = 0; e < 4; e++) {
        int lx = (e == 0) ? -1 : (e == 1) ? 16 : 0;
        int lz = (e == 2) ? -1 : (e == 3) ? 16 : 0;
        int x = x0 + lx, z = z0 + lz;
        if (!worldReady(w, x, z)) continue;
        for (int y = 0; y < WORLD_H; y++) {
            if (lightPlaneAllDark(w, 1, x, y, z)) continue;
            for (int k = 0; k < 16; k++) {
                int cxx = (e < 2) ? x : x0 + k;
                int czz = (e < 2) ? z0 + k : z;
                if (lightBlockGet(w, cxx, y, czz) > 1) g_lightBfs.push_back(lpack(w, cxx, y, czz));
            }
        }
    }
    lightFlood(w, 1);
    if (relight) { markRecordedChanges(w, 1); lightChunkForEachChanged(w, cx, cz, markReaders); }
    g_floodMarks = false; g_markRecord = false;
    g_lightYield = true;
}

unsigned int g_lightQueueDrops = 0;
static void lightEnqueue(World* w, int layer, int x, int y, int z) {

    if (w->lightQueue.size() >= LIGHT_QUEUE_RESERVE) { g_lightQueueDrops++; return; }
    w->lightQueue.push_back(qpack(w, layer, x, y, z));
}

static void lightUpdateIfOther(World* w, int layer, int x, int y, int z, int expected) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return;
    if (layer == 0) { if (isSkyLitAt(w, x, y, z)) expected = 15; }
    else { int e = lightEmit(worldBlock(w, x, y, z)); if (e > expected) expected = e; }
    int have = (layer == 0) ? lightSkyGet(w, x, y, z) : lightBlockGet(w, x, y, z);
    if (have != expected) lightEnqueue(w, layer, x, y, z);
}

static void lightUpdateCell(World* w, int layer, int x, int y, int z) {
    int old = (layer == 0) ? lightSkyGet(w, x, y, z) : lightBlockGet(w, x, y, z);
    unsigned char tile = worldBlock(w, x, y, z);
    int opac = lightOpacity(tile); if (opac == 0) opac = 1;
    int emit = 0;
    if (layer == 0) { if (isSkyLitAt(w, x, y, z)) emit = 15; }
    else emit = lightEmit(tile);

    int target;
    if (opac >= 15 && emit == 0) target = 0;
    else {
        int m = 0;
        for (int d = 0; d < 6; d++) {
            int nx = x + kLN[d][0], ny = y + kLN[d][1], nz = z + kLN[d][2];
            int v = (layer == 0) ? lightSkyGet(w, nx, ny, nz) : lightBlockGet(w, nx, ny, nz);
            if (v > m) m = v;
        }
        target = m - opac; if (target < 0) target = 0;
        if (emit > target) target = emit;
    }

    if (old != target) {
        if (layer == 0) lightSkySet(w, x, y, z, target); else lightBlockSet(w, x, y, z, target);
        worldMarkDirty(w, x, y, z);
        int t = target - 1; if (t < 0) t = 0;
        for (int d = 0; d < 6; d++)
            lightUpdateIfOther(w, layer, x + kLN[d][0], y + kLN[d][1], z + kLN[d][2], t);
    }
}

static bool lightDrain(World* w, unsigned int budgetUs) {
    unsigned int tStart = sysTimeUs();
    int steps = 0;

    std::vector<unsigned int>& Q = w->lightQueue;
    size_t head = 0;
    while (head < Q.size()) {

        if (head >= 1024 && Q.size() + 64 >= LIGHT_QUEUE_RESERVE) { Q.erase(Q.begin(), Q.begin() + head); head = 0; }
        unsigned int q = Q[head++];
        int x, y, z; lunpack(w, q, &x, &y, &z);
        lightUpdateCell(w, (int)(q >> 23) & 1, x, y, z);

        if ((++steps & 63) == 0 && sysTimeUs() - tStart >= budgetUs) break;
    }
    Q.erase(Q.begin(), Q.begin() + head);
    return Q.empty();
}

void worldUpdateLights(World* w) {
    static const unsigned int TIME_BUDGET_US = 1500;
    static const unsigned int EDIT_CAP_US = 50000;
    if (w->simTick) { lightDrain(w, TIME_BUDGET_US); return; }
    profBegin(PROF_XELIGHT);
    lightDrain(w, EDIT_CAP_US);
    profEnd(PROF_XELIGHT);
}

void worldRemoveBlockLight(World* w, int x, int y, int z) {
    struct RN { int x, y, z, lvl; };
    static std::vector<RN> rem;
    rem.clear();
    g_lightBfs.clear();

    int start = lightBlockGet(w, x, y, z);
    if (start <= 0) return;
    lightBlockSet(w, x, y, z, 0);
    g_markLast = -1;
    markEdit(w, x, y, z);
    rem.push_back({ x, y, z, start });

    size_t head = 0;
    while (head < rem.size()) {
        RN n = rem[head++];
        for (int d = 0; d < 6; d++) {
            int nx = n.x + kLN[d][0], ny = n.y + kLN[d][1], nz = n.z + kLN[d][2];
            if (ny < 0 || ny >= WORLD_H || !worldReady(w, nx, nz)) continue;
            int nl = lightBlockGet(w, nx, ny, nz);
            if (nl == 0) continue;
            if (nl < n.lvl) {

                int e = lightEmit(worldBlock(w, nx, ny, nz));
                lightBlockSet(w, nx, ny, nz, 0);
                markEdit(w, nx, ny, nz);
                if (e > 0) { lightBlockSet(w, nx, ny, nz, e); g_lightBfs.push_back(lpack(w, nx, ny, nz)); }
                else rem.push_back({ nx, ny, nz, nl });
            } else {

                g_lightBfs.push_back(lpack(w, nx, ny, nz));
            }
        }
    }
    const bool yield = g_lightYield;
    g_lightYield = false;
    lightFlood(w, 1);
    g_lightYield = yield;
}

void worldAddBlockLight(World* w, int x, int y, int z) {
    const int e = lightEmit(worldBlock(w, x, y, z));
    if (lightBlockGet(w, x, y, z) >= e) return;
    const bool yield = g_lightYield;
    g_lightYield = false; g_editMarks = true; g_markLast = -1;
    lightBlockSet(w, x, y, z, e);
    markEdit(w, x, y, z);
    g_lightBfs.clear();
    g_lightBfs.push_back(lpack(w, x, y, z));
    lightFlood(w, 1);
    g_lightYield = yield; g_editMarks = false;
}

void lightOnBlockChanged(World* w, int x, int y, int z) {

    int oldH = w->heightmap[worldColumn(w, x, z)];
    int newH = 0;
    for (int yy = WORLD_H - 1; yy >= 0; yy--) {
        if (lightOpacity(worldBlock(w, x, yy, z)) > 0) { newH = yy + 1; break; }
    }
    w->heightmap[worldColumn(w, x, z)] = (unsigned char)newH;

    int lo = y, hi = y + 1;
    if (oldH < lo) lo = oldH;
    if (newH < lo) lo = newH;
    if (oldH > hi) hi = oldH;
    if (newH > hi) hi = newH;
    if (lo < 0) lo = 0;
    if (hi > WORLD_H) hi = WORLD_H;
    for (int yy = lo; yy < hi; yy++) lightEnqueue(w, 0, x, yy, z);
    lightEnqueue(w, 1, x, y, z);
}
