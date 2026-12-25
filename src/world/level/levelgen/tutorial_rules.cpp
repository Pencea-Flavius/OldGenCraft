
#include "platform/sys.h"
#include "platform/path.h"
#include "util/prof.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/storage/chunk_entities.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/enchantment_category.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/item/enchantment/enchantment_instance.h"
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <zlib.h>

extern Level g_level;

namespace tutorial {

static const int HALF = 27;

static const char* DATA = "data/tutorial/tutorial.dat";
void setDataPath(const char* path) { DATA = path; }

struct Box { int x0, y0, z0, x1, y1, z1, inclusive; };
struct Feature { int cx, cz, feature; };

static bool s_on = false;
static FILE* s_file = 0;

static int s_fd = -1;
#if defined(PLATFORM_ANDROID)
static bool readAt(int off, void* to, int n) {
    if (!s_file) s_file = fopen(assetPath(DATA), "rb");
    return s_file && fseek(s_file, off, SEEK_SET) == 0 && (int)fread(to, 1, n, s_file) == n;
}
#endif

static unsigned char* s_all = 0;
static int s_allLen = 0;
static long long s_seed;
static int s_spawn[3], s_minY;
static int s_nBox, s_nFeat, s_actLen;
static Box* s_box = 0;
static Feature* s_feat = 0;
static unsigned char* s_act = 0;
static int s_nAct;
static int s_index[2 * HALF * 2 * HALF];

static int rd32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | p[3] << 24; }
static int rd16(const unsigned char* p) { return (short)(p[0] | p[1] << 8); }

static void closeAll() {
    if (s_file) fclose(s_file);
    s_file = 0;
    if (s_fd >= 0) close(s_fd);
    s_fd = -1;
    free(s_box); free(s_feat); free(s_act); free(s_all);
    s_all = 0; s_allLen = 0;
    s_box = 0; s_feat = 0; s_act = 0;
    s_on = false;
}

static bool readInt(int* v) {
    unsigned char b[4];
    if (fread(b, 1, 4, s_file) != 4) return false;
    *v = rd32(b);
    return true;
}

void open(const char* worldDir) {
    closeAll();
    if (!worldDir) return;
    char marker[320];
    snprintf(marker, sizeof(marker), "%s/tutorial", worldDir);
    FILE* m = fopen(marker, "rb");
    if (!m) return;
    fclose(m);

    s_file = fopen(assetPath(DATA), "rb");
    if (!s_file) s_file = fopen(DATA, "rb");
    if (!s_file) return;
    unsigned char h[28];
    if (fread(h, 1, 28, s_file) != 28 || memcmp(h, "TUT2", 4)) { closeAll(); return; }
    s_seed = (long long)(unsigned)rd32(h + 4) | (long long)rd32(h + 8) << 32;
    s_spawn[0] = rd32(h + 12); s_spawn[1] = rd32(h + 16); s_spawn[2] = rd32(h + 20);
    s_minY = rd32(h + 24);

    if (!readInt(&s_nBox)) { closeAll(); return; }
    s_box = (Box*)malloc(sizeof(Box) * (s_nBox ? s_nBox : 1));
    if (!s_box) { closeAll(); return; }
    for (int i = 0; i < s_nBox; i++) {
        unsigned char b[28];
        if (fread(b, 1, 28, s_file) != 28) { closeAll(); return; }
        int* d = &s_box[i].x0;
        for (int k = 0; k < 7; k++) d[k] = rd32(b + 4 * k);
    }
    if (!readInt(&s_nFeat)) { closeAll(); return; }
    s_feat = (Feature*)malloc(sizeof(Feature) * (s_nFeat ? s_nFeat : 1));
    if (!s_feat) { closeAll(); return; }
    for (int i = 0; i < s_nFeat; i++) {
        unsigned char b[12];
        if (fread(b, 1, 12, s_file) != 12) { closeAll(); return; }
        s_feat[i].cx = rd32(b); s_feat[i].cz = rd32(b + 4); s_feat[i].feature = rd32(b + 8);
    }

    if (!readInt(&s_nAct)) { closeAll(); return; }
    long actAt = ftell(s_file);
    fseek(s_file, 0, SEEK_END);
    long end = ftell(s_file);
    fseek(s_file, actAt, SEEK_SET);

    s_actLen = (int)((end - actAt) < 65536 ? (end - actAt) : 65536);
    s_act = (unsigned char*)malloc(s_actLen);
    if (!s_act || (int)fread(s_act, 1, s_actLen, s_file) != s_actLen) { closeAll(); return; }
    int p = 0;
    for (int i = 0; i < s_nAct; i++) {
        int kind = s_act[p + 14];
        p += 15;
        if (kind == 1) p += 1 + s_act[p];
        else {
            int n = s_act[p++];
            for (int k = 0; k < n; k++) p += 9 + 2 * s_act[p + 8];
        }
        if (p > s_actLen) { closeAll(); return; }
    }
    s_actLen = p;
    fseek(s_file, actAt + p, SEEK_SET);
    for (int i = 0; i < 2 * HALF * 2 * HALF; i++)
        if (!readInt(&s_index[i])) { closeAll(); return; }
#if defined(PLATFORM_PS2)
    s_all = (unsigned char*)malloc(end);
    if (s_all && fseek(s_file, 0, SEEK_SET) == 0 && (long)fread(s_all, 1, end, s_file) == end) s_allLen = (int)end;
    else { free(s_all); s_all = 0; }
#endif

    fclose(s_file);
    s_file = 0;
    s_on = true;
}

bool active() { return s_on; }
static bool s_mode = false;
void setTutorialMode(bool on) { s_mode = on; }
bool tutorialMode() { return s_mode && s_on; }
long long seed() { return s_seed; }
void spawn(int* x, int* y, int* z) { *x = s_spawn[0]; *y = s_spawn[1]; *z = s_spawn[2]; }

bool intersects(int x0, int y0, int z0, int x1, int y1, int z1) {
    if (!s_on) return false;

    if (y1 < s_minY) return false;
    for (int i = 0; i < s_nBox; i++) {
        const Box& b = s_box[i];
        if (!b.inclusive) {
            if (x1 <= b.x0 || x0 >= b.x1 || y1 <= b.y0 || y0 >= b.y1 || z1 <= b.z0 || z0 >= b.z1) continue;
        } else {
            if (b.x1 < x0 || b.x0 > x1 || b.z1 < z0 || b.z0 > z1 || b.y1 < y0 || b.y0 > y1) continue;
        }
        return true;
    }
    return false;
}

bool isFeatureChunk(int cx, int cz, int feature) {
    if (!s_on) return false;
    for (int i = 0; i < s_nFeat; i++)
        if (s_feat[i].cx == cx && s_feat[i].cz == cz && s_feat[i].feature == feature) return true;
    return false;
}

static void enchant(ItemInstance& it, int id, int level) {
    if (it.id == ITEM_ENCHANTED_BOOK) {
        EnchantmentHelper::addStoredEnchantment(it, EnchantmentInstance(Enchantment::enchantments[id], level));
    } else if (it.isEnchantable()) {
        const Enchantment* e = Enchantment::enchantments[id];
        if (e && e->category->canEnchant(it.getItem())) it.enchant(id, level);
    }
}

static void placeAction(World* w, int x, int y, int z, const unsigned char* p) {
    int tile = p[0], data = p[1], kind = p[2];
    p += 3;
    if (g_level.getTileEntity(x, y, z)) {
        g_level.removeTileEntity(x, y, z);
        gen::genSet(w, x, y, z, 0);
    }
    gen::genSet(w, x, y, z, tile);
    TileEntity* te = g_level.getTileEntity(x, y, z);
    if (!te) return;
    if (kind == 1) {
        if (tile == BLOCK_MOB_SPAWNER) ((MobSpawnerTileEntity*)te)->setEntityId(std::string((const char*)p + 1, p[0]));
        return;
    }
    worldSetData(w, x, y, z, (unsigned char)data);

    if (tile != BLOCK_CHEST) return;
    ChestTileEntity* c = (ChestTileEntity*)te;
    int n = *p++;
    for (int slotId = 0; slotId < n && slotId < c->getContainerSize(); slotId++) {
        int id = rd16(p), count = rd16(p + 2), aux = rd16(p + 4), slot = rd16(p + 6), nEnch = p[8];
        const unsigned char* ench = p + 9;
        p += 9 + 2 * nEnch;

        if (id <= 0 || id >= 4096 || !Item::items[id]) continue;
        ItemInstance it((short)id, 1, (short)aux);
        int max = Item::items[id]->getMaxStackSize(&it);
        it.count = (short)(count < max ? count : max);
        for (int k = 0; k < nEnch; k++) enchant(it, ench[2 * k], ench[2 * k + 1]);
        c->setItem(slot >= 0 && slot < c->getContainerSize() ? slot : slotId, &it);
    }
}

static unsigned int s_lastReadUs = 0;
void releaseIdle(unsigned int nowUs) {

    if (s_fd >= 0 && (int)(nowUs - s_lastReadUs) > 3000000) { close(s_fd); s_fd = -1; }
}

void applyChunk(World* w, int cx, int cz) {
    if (!s_on || cx < -HALF || cx >= HALF || cz < -HALF || cz >= HALF) return;

    int off = s_index[(cz + HALF) * 2 * HALF + cx + HALF];

    unsigned char* z = 0;
    unsigned char lb[8];
    int zlen = 0, len = 0;
    if (off && s_all && off + 8 <= s_allLen) {
        memcpy(lb, s_all + off, 8);
        zlen = rd32(lb);
        if (zlen > 0 && zlen <= s_allLen - off - 8) z = s_all + off + 8;
    }
#if defined(PLATFORM_ANDROID)
    if (off && readAt(off, lb, 8) && (zlen = rd32(lb)) > 0 && (z = (unsigned char*)malloc(zlen)) && !readAt(off + 8, z, zlen)) {
        free(z);
        z = 0;
    }
#else
    for (int attempt = 0; off && attempt < 2 && !z; attempt++) {
        if (attempt && s_fd >= 0) { close(s_fd); s_fd = -1; }
        profBegin(PROF_XTOPEN);
        if (s_fd < 0) s_fd = ::open(assetPath(DATA), O_RDONLY);
        if (s_fd < 0) s_fd = ::open(DATA, O_RDONLY);
        profEnd(PROF_XTOPEN);
        if (s_fd < 0) break;
        ProfScope prof(PROF_XTREAD);
        if (lseek(s_fd, off, SEEK_SET) != off || read(s_fd, lb, 8) != 8 || (zlen = rd32(lb)) <= 0) continue;
        z = (unsigned char*)malloc(zlen);
        if (z && (int)read(s_fd, z, zlen) != zlen) { free(z); z = 0; }
    }
#endif
    unsigned char* rec = 0;
    if (z && (len = rd32(lb + 4)) > 8 && (rec = (unsigned char*)malloc(len)) != 0) {
        uLongf got = (uLongf)len;
        if (uncompress(rec, &got, z, (uLong)zlen) != Z_OK || got != (uLongf)len) { free(rec); rec = 0; }
    }
    if (!s_all) free(z);
    if (off) s_lastReadUs = sysTimeUs();
    if (rec) {
        {

            profBegin(PROF_XTWRITE);
            unsigned char col[WORLD_H], dcol[WORLD_H / 2];
            int p = 4, runs = rd32(rec), yMin = WORLD_H, yMax = 0;
            for (int r = 0; r < runs && p + 4 <= len; r++) {
                int x = cx * 16 + rec[p], z = cz * 16 + rec[p + 1], y0 = rec[p + 2], n = rec[p + 3];
                const unsigned char* ids = rec + p + 4;
                const unsigned char* dat = ids + n;
                p += 4 + 2 * n;
                if (y0 + n > WORLD_H || p > len) break;
                blockColumnGet(w, x, z, col);
                worldDataColumnGet(w, x, z, dcol);
                memcpy(col + y0, ids, n);
                for (int k = 0; k < n; k++) {
                    int y = y0 + k;
                    unsigned char& b = dcol[y >> 1];
                    b = (y & 1) ? (unsigned char)((b & 0x0F) | dat[k] << 4) : (unsigned char)((b & 0xF0) | dat[k]);
                }
                blockColumnPut(w, x, z, col);
                worldDataColumnPut(w, x, z, dcol);
                if (y0 < yMin) yMin = y0;
                if (y0 + n > yMax) yMax = y0 + n;
            }

            for (int y = yMin & ~15; y < yMax; y += 16) worldMarkDirty(w, cx * 16 + 8, y + 8, cz * 16 + 8);
            if (yMin < yMax && g_genLitCapture) worldGenWroteLit(w, cx * 16, yMin, cz * 16);
            profEnd(PROF_XTWRITE);
            ProfScope profEnt(PROF_XTENT);

            int tlen = p + 4 <= len ? rd32(rec + p) : 0;
            if (tlen > 0 && p + 4 + tlen <= len) chunkEntitiesSpawn(w, cx, cz, rec + p + 4, tlen, true);
        }
        free(rec);
    }

    ProfScope profAct(PROF_XTACT);
    int p = 0;
    for (int i = 0; i < s_nAct; i++) {
        const unsigned char* a = s_act + p;
        int kind = a[14];
        p += 15;
        if (kind == 1) p += 1 + s_act[p];
        else {
            int n = s_act[p++];
            for (int k = 0; k < n; k++) p += 9 + 2 * s_act[p + 8];
        }
        int x = rd32(a), y = rd32(a + 4), z = rd32(a + 8);
        if ((x >> 4) == cx && (z >> 4) == cz) placeAction(w, x, y, z, a + 12);
    }
}

}
