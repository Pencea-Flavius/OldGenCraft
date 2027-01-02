#include "world/level/dimension.h"
#include "platform/fs.h"
#include "platform/sys.h"
#include "util/sleep_trace.h"
#include "world/level/storage/chunk_storage.h"
#include "platform/power.h"
#include "world/level/storage/region_file.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

#include <cstdio>
#include <cstdlib>
#include <new>
#include <cstring>
#include <vector>
#include <string>
#if defined(PLATFORM_GC)
#include "platform/gc/gc.h"
#endif
#include <sys/stat.h>
#include <dirent.h>
#include "net/net_game.h"

#define STORAGE_LOG 0
#if STORAGE_LOG
#define LOGI printf
#else
#define LOGI(...) ((void)0)
#endif

static const int CH_BLOCKS = 16 * 16 * 128;
static const int CH_NIBBLE = CH_BLOCKS / 2;
static const int CH_BIOMES = 256;
static const int CH_RAW    = CH_BLOCKS + CH_NIBBLE + CH_BIOMES;
static const int OFF_DATA  = CH_BLOCKS;
static const int OFF_BIOME = CH_BLOCKS + CH_NIBBLE;
static const char CH_MAGIC[4] = { 'M', 'P', 'S', '2' };
static const int CH_HDR    = 16;
static const int CH_RLE_MAX = 2 * CH_RAW;
static const unsigned char CH_UNPOPULATED = 0x01;
static const unsigned char CH_HAS_TAIL    = 0x02;

static const int CH_TAIL_MAX = 16 * 1024;
static const int CH_TAIL_HARD = 255 * 4096 - 4 - (CH_HDR + CH_RLE_MAX + 8);

ChunkEntityHooks g_chunkEntityHooks = { 0, 0, 0, 0 };

static unsigned int crc32(const unsigned char* p, int n) {
    static unsigned int table[256];
    static bool built = false;
    if (!built) {
        for (unsigned int i = 0; i < 256; i++) {
            unsigned int c = i;
            for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (unsigned int)(-(int)(c & 1)));
            table[i] = c;
        }
        built = true;
    }
    unsigned int c = 0xFFFFFFFFu;
    for (int i = 0; i < n; i++) c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}
static void putU32(unsigned char* p, unsigned int v) {
    for (int i = 0; i < 4; i++) p[i] = (unsigned char)(v >> (i * 8));
}
static unsigned int getU32(const unsigned char* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24);
}

int chunkRleEncode(const unsigned char* in, int n, unsigned char* out) {
    int i = 0, o = 0;
    while (i < n) {
        unsigned char b = in[i++];
        int count = 1;
        while (i < n && in[i] == b && count < 256) { i++; count++; }
        if (count <= 3) {
            if (b == 255) { out[o++] = 255; out[o++] = (unsigned char)(count - 1); }
            else for (int k = 0; k < count; k++) out[o++] = b;
        } else {
            out[o++] = 255; out[o++] = (unsigned char)(count - 1); out[o++] = b;
        }
    }
    return o;
}

int chunkRleDecode(const unsigned char* in, int inLen, unsigned char* out, int outCap) {
    int i = 0, o = 0;
    while (i < inLen) {
        unsigned char b = in[i++];
        if (b != 255) {
            if (o >= outCap) return -1;
            out[o++] = b;
            continue;
        }
        if (i >= inLen) return -1;
        int count = in[i++] + 1;
        if (count > 3) {
            if (i >= inLen) return -1;
            b = in[i++];
        }
        if (o + count > outCap) return -1;
        memset(out + o, b, count);
        o += count;
    }
    return o;
}

static inline int chunkIdx(int lx, int lz, int y) { return (lx << 11) | (lz << 7) | y; }

unsigned int g_chunkCrcFails = 0;

#define REGION_CACHE 8

struct OpenRegion {
    RegionFile* rf;
    int rx, rz;
    bool scratch;
    bool valid;
};
static OpenRegion s_cache[REGION_CACHE];
static int  s_next = 0;
static char s_dir[256];
static bool s_haveDir = false;

static unsigned char* s_payload = 0;

static const int CH_BUF = CH_RAW + CH_HDR + CH_RLE_MAX + 8 + CH_TAIL_MAX + 4096;

static inline int regionOf(int c) { return c >> 5; }

std::string chunkScratchDir(const std::string& dimDir) {
#if defined(PLATFORM_GC)

    const std::string last = dimDir.substr(dimDir.find_last_of('/') + 1);
    return last == "DIM-1" || last == "DIM1" ? "aram:/" + last : "aram:/main";
#else
    return dimDir + "/scratch";
#endif
}

static void regionPath(char* out, size_t n, int rx, int rz, bool scratch) {
    const char* dir = s_dir;
    char sub[300];
    if (g_dimSplit) {
        const int dim = dimAtX(rx * 512 + 256);
        dimensionChunkDir(sub, sizeof sub, s_dir, dim);
        dir = sub;
        rx -= dimShiftX(dim) / 512;
    }
    if (scratch) snprintf(out, n, "%s/r.%d.%d.dat", chunkScratchDir(dir).c_str(), rx, rz);
    else snprintf(out, n, "%s/region/r.%d.%d.dat", dir, rx, rz);
}

static bool s_toMain = false;
#if defined(PLATFORM_WII) || defined(PLATFORM_PC) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
static void syncSaveFiles();
#endif
void chunkStorageWriteToSave(bool on) {
#if defined(PLATFORM_WII) || defined(PLATFORM_PC) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
    if (s_toMain && !on) syncSaveFiles();
#endif
    s_toMain = on;
}

static const int SCR_SPAN = 16;
enum { FILE_UNKNOWN, FILE_ABSENT, FILE_THERE };
static unsigned char s_fileState[2][SCR_SPAN][SCR_SPAN];
static unsigned char* fileState(int rx, int rz, bool scratch) {
    rx += SCR_SPAN / 2; rz += SCR_SPAN / 2;
    if (rx < 0 || rz < 0 || rx >= SCR_SPAN || rz >= SCR_SPAN) return 0;
    return &s_fileState[scratch][rx][rz];
}
static void scratchForget() { memset(s_fileState, 0, sizeof(s_fileState)); }
static bool s_ioFailed = false;

static bool s_unreachable = false;
static unsigned int s_probedAt = 0;

bool chunkStorageUnreachable() { return s_unreachable; }

static void probeStick() {
    unsigned int now = sysTimeUs();
    if (s_probedAt && (unsigned int)(now - s_probedAt) < 500000u) return;
    s_probedAt = now ? now : 1;

    char root[320];
    snprintf(root, sizeof(root), "%s", s_dir);
    size_t n = strlen(root);
    while (n > 1 && (root[n - 1] == '/' || root[n - 1] == '\\')) root[--n] = 0;
    while (n > 1 && root[n - 1] != '/' && root[n - 1] != '\\') root[--n] = 0;
    if (n == 0) return;

    DIR* d = opendir(root);
    if (d) { closedir(d); s_unreachable = false; }
    else    s_unreachable = true;
}

static RegionFile* regionFor(int cx, int cz, bool create, bool scratch) {
    s_ioFailed = false;
    if (!s_haveDir) return 0;
    int rx = regionOf(cx), rz = regionOf(cz);
    for (int i = 0; i < REGION_CACHE; i++)
        if (s_cache[i].valid && s_cache[i].rx == rx && s_cache[i].rz == rz &&
            s_cache[i].scratch == scratch)
            return s_cache[i].rf;

    unsigned char* state = fileState(rx, rz, scratch);
    if (scratch && state && *state == FILE_ABSENT && !create) return 0;
    char path[320];
    regionPath(path, sizeof(path), rx, rz, scratch);
    if (!create) {
        FILE* f = fopen(path, "rb");

        if (!f) {
            struct stat st;
            s_ioFailed = state && *state != FILE_UNKNOWN ? *state == FILE_THERE : stat(path, &st) == 0;
            if (state && !s_ioFailed) *state = FILE_ABSENT;
            if (!scratch) probeStick();
            return 0;
        }
        fclose(f);
    }

    OpenRegion* slot = &s_cache[s_next];
    s_next = (s_next + 1) % REGION_CACHE;
    if (slot->valid) { delete slot->rf; slot->rf = 0; slot->valid = false; }

    RegionFile* rf = new (std::nothrow) RegionFile(path);
    if (!rf || !rf->open()) { delete rf; s_ioFailed = true; return 0; }
    if (state) *state = FILE_THERE;
    slot->rf = rf; slot->rx = rx; slot->rz = rz; slot->scratch = scratch; slot->valid = true;
    s_unreachable = false;
    return rf;
}

static void regionDrop(int cx, int cz) {
    for (int i = 0; i < REGION_CACHE; i++)
        if (s_cache[i].valid && s_cache[i].rx == regionOf(cx) && s_cache[i].rz == regionOf(cz)) {
            delete s_cache[i].rf;
            s_cache[i].rf = 0; s_cache[i].valid = false;
        }
}

static SysSema s_lock = -1;
static void storageLock() {
    if (s_lock < 0) s_lock = sysSemaCreate("mcChunkStore", 1, 1);
    if (s_lock >= 0) sysSemaWait(s_lock);
}
static void storageUnlock() {
    if (s_lock >= 0) sysSemaSignal(s_lock);
}

namespace { struct StorageGuard {
    StorageGuard()  { storageLock(); }
    ~StorageGuard() { storageUnlock(); }
    PowerHold hold;
}; }

static SysSema s_regionLock = -1;
namespace { struct RegionGuard {
    RegionGuard() {
        if (s_regionLock < 0) s_regionLock = sysSemaCreate("mcRegion", 1, 1);
        if (s_regionLock >= 0) sysSemaWait(s_regionLock);
    }
    ~RegionGuard() { if (s_regionLock >= 0) sysSemaSignal(s_regionLock); }
    PowerHold hold;
}; }

namespace {

struct WriteJob { int cx, cz; unsigned char* raw; int tlen; bool populated, toMain; };
#if defined(PLATFORM_ANDROID)
const int WQ = 32;
#else
const int WQ = 8;
#endif
WriteJob s_wq[WQ];
volatile int s_wqHead = 0, s_wqTail = 0;
volatile bool s_writerQuit = false;
int s_writerThid = -1;
SysSema s_writerWake = -1;
}

static RegionFile* regionFor(int cx, int cz, bool create, bool scratch);

static bool putRecord(int cx, int cz, bool toMain, const unsigned char* rec, int len) {
    RegionFile* rf;
#if defined(PLATFORM_GC)

    if (!toMain) {
        if (aramDiskFree() > 256u * 1024u && (rf = regionFor(cx, cz, true, true)) && rf->writeChunk(cx & 31, cz & 31, rec, len)) return true;
        rf = regionFor(cx, cz, true, false);
        if (!rf || !rf->writeChunk(cx & 31, cz & 31, rec, len)) return false;
        if ((rf = regionFor(cx, cz, false, true))) rf->forgetChunk(cx & 31, cz & 31);
        return true;
    }
#endif
    rf = regionFor(cx, cz, true, !toMain);
    if (!rf || !rf->writeChunk(cx & 31, cz & 31, rec, len)) return false;

    if (toMain && (rf = regionFor(cx, cz, false, true)) && rf->has(cx & 31, cz & 31)) return rf->writeChunk(cx & 31, cz & 31, rec, len);
    return true;
}

static const int IO_TRIES = 20;
static volatile bool s_writesFail = false;
static bool putRecordSure(int cx, int cz, bool toMain, const unsigned char* rec, int len) {
    for (int n = 0; ; n++) {
        {
            RegionGuard guard;
            if (putRecord(cx, cz, toMain, rec, len)) { s_writesFail = false; return true; }
#if defined(PLATFORM_GC)
            return false;
#endif
            regionDrop(cx, cz);
        }
        if (s_writesFail || n == IO_TRIES) break;
        sysSleepUs(100 * 1000);
    }
    s_writesFail = true;
    return false;
}
static int packRecord(const unsigned char* raw, bool populated,
                      const unsigned char* tail, int tlen, unsigned char* rec);
static unsigned char* s_wbuf = 0;

static int chunkWriter(unsigned int, void*) {
    while (!s_writerQuit || s_wqHead != s_wqTail) {
        if (s_wqHead == s_wqTail) { sysSemaWait(s_writerWake); continue; }
        WriteJob& j = s_wq[s_wqHead % WQ];
        {
            const int len = packRecord(j.raw, j.populated, j.raw + CH_RAW, j.tlen, s_wbuf);
            if (!putRecordSure(j.cx, j.cz, j.toMain, s_wbuf, len))
                LOGI("chunkStorage: queued write of %d,%d failed\n", j.cx, j.cz);
        }
        delete[] j.raw;
        j.raw = 0;
        s_wqHead = s_wqHead + 1;
    }
    return 0;
}

static void writerStart() {
    if (s_writerThid >= 0) return;
    if (!s_wbuf) s_wbuf = new (std::nothrow) unsigned char[CH_HDR + CH_RLE_MAX + 8 + CH_TAIL_MAX];
    if (!s_wbuf) return;
    if (s_writerWake < 0) s_writerWake = sysSemaCreate("mcWriteWake", 0, 1);
    if (s_writerWake < 0) return;
    s_writerQuit = false;
    s_writerThid = sysThreadCreate("chunk_write", chunkWriter, 0x24, 0x8000, 0);
    if (s_writerThid >= 0) sysThreadStart(s_writerThid, 0, 0);
}

static void writerDrain() {
    while (s_wqHead != s_wqTail) sysSleepUs(1000);
}

static bool writerHas(int cx, int cz) {
    for (int i = s_wqHead; i != s_wqTail; i++)
        if (s_wq[i % WQ].cx == cx && s_wq[i % WQ].cz == cz) return true;
    return false;
}

static void writerStop() {
    if (s_writerThid < 0) return;
    s_writerQuit = true;
    sysSemaSignal(s_writerWake);
    sysThreadWaitEnd(s_writerThid);
    sysThreadDelete(s_writerThid);
    s_writerThid = -1;
    delete[] s_wbuf;
    s_wbuf = 0;
}

void chunkStorageInit(const char* absDir) {
    chunkStorageShutdown();
    snprintf(s_dir, sizeof(s_dir), "%s", absDir);
    s_haveDir = true;
    mkdir(absDir, 0777);
    char region[340];
    snprintf(region, sizeof(region), "%s/region", absDir);
    mkdir(region, 0777);
    mkdir(chunkScratchDir(absDir).c_str(), 0777);
    scratchForget();
}

void chunkStorageShutdown() {
    writerStop();
    StorageGuard guard;
    RegionGuard rguard;
    for (int i = 0; i < REGION_CACHE; i++) {
        if (s_cache[i].valid) delete s_cache[i].rf;
        s_cache[i].rf = 0; s_cache[i].valid = false;
    }
    s_next = 0;
    s_haveDir = false;
    delete[] s_payload; s_payload = 0;
}

void chunkStorageDropOpenFiles() {
    sleepTrace("storage: drop open files (queue %d)", s_wqTail - s_wqHead);
    writerDrain();
    sleepTrace("storage: writer drained");
    StorageGuard guard;
    RegionGuard rguard;
    for (int i = 0; i < REGION_CACHE; i++) {
        if (s_cache[i].valid) delete s_cache[i].rf;
        s_cache[i].rf = 0; s_cache[i].valid = false;
    }
    s_next = 0;

}

bool chunkStorageHasSave(const char* absDir) {

    char path[320];
    snprintf(path, sizeof(path), "%s/level.dat", absDir);
    FILE* f = fopen(path, "rb");
    if (f) { fclose(f); return true; }
    return false;
}

static unsigned char* payload() {
    if (!s_payload) s_payload = new (std::nothrow) unsigned char[CH_BUF];
    return s_payload;
}

namespace { struct BigBuf {
    unsigned char* p = 0;
    ~BigBuf() { delete[] p; }
    unsigned char* get(int n) { delete[] p; p = new (std::nothrow) unsigned char[n]; return p; }
}; }

static bool readRecord(RegionFile* rf, int x, int z, unsigned char* buf, int cap,
                       const unsigned char** rec, int* len, BigBuf& big) {
    if (rf->readChunkInto(x, z, buf, cap, rec, len)) return true;
    const int need = rf->reservedBytes(x, z);
    if (need <= cap) return false;
    if (!big.get(need)) {
        LOGI("chunkStorage: no %d bytes for chunk record %d,%d\n", need, x, z);
        return false;
    }
    return rf->readChunkInto(x, z, big.p, need, rec, len);
}

enum LoadResult { LOAD_OK, LOAD_ABSENT, LOAD_FAILED, LOAD_DAMAGED };
static LoadResult loadOnce(World* w, int cx, int cz, bool* outPopulated, bool* outLitOre, bool last);

bool chunkStorageLoad(World* w, int cx, int cz, bool* outPopulated, bool* outLitOre) {
    for (int n = 0; ; n++) {
        const LoadResult r = loadOnce(w, cx, cz, outPopulated, outLitOre, n >= 50);
        if (r == LOAD_OK || r == LOAD_ABSENT) return r == LOAD_OK;
        if (n >= (r == LOAD_DAMAGED ? 2 : 50)) { if (r == LOAD_DAMAGED) g_chunkCrcFails++; return false; }
        { RegionGuard guard; regionDrop(cx, cz); }
        sysSleepUs(r == LOAD_DAMAGED ? 20 * 1000 : 100 * 1000);
    }
}

static LoadResult loadOnce(World* w, int cx, int cz, bool* outPopulated, bool* outLitOre, bool last) {
    if (outPopulated) *outPopulated = true;
    if (outLitOre) *outLitOre = false;

    if (writerHas(cx, cz)) writerDrain();

    StorageGuard guard;
    unsigned char* raw = payload();
    if (!raw) return LOAD_FAILED;

    const unsigned char* buf = NULL;
    int len = 0;
    BigBuf big;
    if (g_netClient) {
        buf = raw + CH_RAW;
        len = netChunkFetch(cx, cz, raw + CH_RAW, CH_BUF - CH_RAW);
        if (len <= 0) return LOAD_ABSENT;
    } else {
        RegionGuard rguard;

        bool got = false;
        for (int scratch = 1; scratch >= 0 && !got; scratch--) {
            RegionFile* rf = regionFor(cx, cz, false, scratch != 0);
            if (!rf && !s_ioFailed) continue;
            if (rf && !rf->has(cx & 31, cz & 31)) continue;
            got = rf && readRecord(rf, cx & 31, cz & 31, raw + CH_RAW, CH_BUF - CH_RAW, &buf, &len, big);
            if (!got && !(last && scratch))
                return !rf || rf->ioFailed() || rf->reservedBytes(cx & 31, cz & 31) > CH_BUF - CH_RAW ? LOAD_FAILED : LOAD_DAMAGED;
        }
        if (!got) return LOAD_ABSENT;
    }

    const bool hasTail = len >= CH_HDR && (buf[4] & CH_HAS_TAIL);
    const int rleLen = hasTail ? (int)(buf[5] | (buf[6] << 8) | (buf[7] << 16)) : len - CH_HDR;
    bool ok = len >= CH_HDR && memcmp(buf, CH_MAGIC, 4) == 0 &&
              (int)getU32(buf + 12) == CH_RAW && rleLen >= 0 && CH_HDR + rleLen <= len &&
              chunkRleDecode(buf + CH_HDR, rleLen, raw, CH_RAW) == CH_RAW;
    if (ok && getU32(buf + 8) != crc32(raw, CH_RAW)) {
        LOGI("chunkStorage: chunk %d,%d fails its checksum\n", cx, cz);
        ok = false;
    }
    if (ok && outPopulated && (buf[4] & CH_UNPOPULATED)) *outPopulated = false;
    if (!ok) return LOAD_DAMAGED;

    LevelChunk* lc = worldSlot(w, cx, cz);
    chunkDropPendingTail(lc);
    if (hasTail && CH_HDR + rleLen + 8 <= len) {
        const unsigned char* t = buf + CH_HDR + rleLen;
        int tlen = (int)getU32(t);
        if (tlen > 0 && tlen <= CH_TAIL_HARD && CH_HDR + rleLen + 8 + tlen <= len &&
            getU32(t + 4) == crc32(t + 8, tlen)) {
            lc->pendingTail = new (std::nothrow) unsigned char[tlen];

            if (!lc->pendingTail && !last) return LOAD_FAILED;
            if (lc->pendingTail) { memcpy(lc->pendingTail, t + 8, tlen); lc->pendingTailLen = tlen; }
            lc->hadTail = true;
        } else {
            LOGI("chunkStorage: chunk %d,%d has a damaged entity tail -- dropped\n", cx, cz);
        }
    }

    for (int lx = 0; lx < 16; lx++) {
        for (int lz = 0; lz < 16; lz++) {
            int gx = cx * 16 + lx, gz = cz * 16 + lz;
            int dstBase = chunkIdx(lx, lz, 0);

            blockColumnPut(w, gx, gz, raw + dstBase);

            worldDataColumnPut(w, gx, gz, raw + OFF_DATA + (dstBase >> 1));
            worldBiomeSet(w, gx, gz, raw[OFF_BIOME + lx + lz * 16]);
            for (int y = 0; y < 128; y++) {

                if (raw[dstBase + y] == BLOCK_ORE_REDSTONE_LIT) {
                    if (outLitOre) *outLitOre = true;
                    else worldScheduleTick(w, gx, y, gz, BLOCK_ORE_REDSTONE_LIT, 30);
                }
            }
        }
    }
    return LOAD_OK;
}

static void stageRaw(World* w, int cx, int cz, unsigned char* raw) {
    for (int lx = 0; lx < 16; lx++) {
        for (int lz = 0; lz < 16; lz++) {
            int gx = cx * 16 + lx, gz = cz * 16 + lz;
            int dstBase = chunkIdx(lx, lz, 0);

            blockColumnGet(w, gx, gz, raw + dstBase);
            worldDataColumnGet(w, gx, gz, raw + OFF_DATA + (dstBase >> 1));
            raw[OFF_BIOME + lx + lz * 16] = (unsigned char)worldBiomeAt(w, gx, gz);
        }
    }
}

static int stageTail(World* w, int cx, int cz, unsigned char* tail, BigBuf& big,
                     const unsigned char** at) {
    LevelChunk* lc = worldSlot(w, cx, cz);
    int tlen = 0;
    *at = tail;
    if (lc->pendingTail) {
        tlen = lc->pendingTailLen;
        *at = lc->pendingTail;
    } else if (g_chunkEntityHooks.write) {
        tlen = g_chunkEntityHooks.write(w, cx, cz, tail, CH_TAIL_MAX, false);
        if (tlen < 0) {
            const int need = -tlen;
            tlen = 0;
            if (need > CH_TAIL_HARD || !big.get(need)) {
                tlen = g_chunkEntityHooks.write(w, cx, cz, tail, CH_TAIL_MAX, true);
                if (tlen < 0) { LOGI("chunkStorage: chunk %d,%d tail of %d bytes LOST (no room)\n", cx, cz, need); tlen = 0; }
            } else if ((tlen = g_chunkEntityHooks.write(w, cx, cz, big.p, need, false)) > 0)
                *at = big.p;
            else
                tlen = 0;
        }
    }
    lc->unsaved = false;
    lc->hadTail = tlen > 0;
    return tlen;
}

static int packRecord(const unsigned char* raw, bool populated,
                      const unsigned char* tail, int tlen, unsigned char* rec) {
    memset(rec, 0, CH_HDR);
    memcpy(rec, CH_MAGIC, 4);
    if (!populated) rec[4] = CH_UNPOPULATED;
    putU32(rec + 8, crc32(raw, CH_RAW));
    putU32(rec + 12, CH_RAW);
    int n = chunkRleEncode(raw, CH_RAW, rec + CH_HDR);
    int total = CH_HDR + n;
    if (tlen > 0) {
        memmove(rec + total + 8, tail, tlen);
        rec[4] |= CH_HAS_TAIL;
        rec[5] = (unsigned char)n; rec[6] = (unsigned char)(n >> 8); rec[7] = (unsigned char)(n >> 16);
        putU32(rec + total, (unsigned int)tlen);
        putU32(rec + total + 4, crc32(rec + total + 8, tlen));
        total += 8 + tlen;
    }
    return total;
}

static int buildRecord(World* w, int cx, int cz, BigBuf& big, const unsigned char** rec) {
    unsigned char* raw = payload();
    if (!raw) { LOGI("chunkStorage: no room for the save buffer\n"); return -1; }
    stageRaw(w, cx, cz, raw);
    unsigned char* tail = raw + CH_BUF - CH_TAIL_MAX;
    BigBuf bigTail;
    const unsigned char* at;
    const int tlen = stageTail(w, cx, cz, tail, bigTail, &at);
    unsigned char* out = raw + CH_RAW;
    if (tlen > CH_TAIL_MAX && !(out = big.get(CH_HDR + CH_RLE_MAX + 8 + tlen))) {
        LOGI("chunkStorage: no room for chunk %d,%d's %d-byte record\n", cx, cz, tlen);
        return -1;
    }
    *rec = out;
    return packRecord(raw, worldSlot(w, cx, cz)->terrainPopulated, at, tlen, out);
}

int chunkStorageRecord(World* w, int cx, int cz, unsigned char* out, int cap) {
    StorageGuard guard;
    unsigned char* raw = payload();
    if (!raw) return 0;
    stageRaw(w, cx, cz, raw);
    unsigned char* tail = raw + CH_BUF - CH_TAIL_MAX;
    int tlen = g_chunkEntityHooks.tiles ? g_chunkEntityHooks.tiles(w, cx, cz, tail, CH_TAIL_MAX) : 0;
    if (tlen < 0) tlen = 0;
    const int n = packRecord(raw, true, tail, tlen, raw + CH_RAW);
    if (n > cap) return -n;
    memcpy(out, raw + CH_RAW, n);
    return n;
}

void chunkStorageScheduleLitOre(World* w, int cx, int cz) {
    for (int lx = 0; lx < 16; lx++)
        for (int lz = 0; lz < 16; lz++) {
            const int gx = cx * 16 + lx, gz = cz * 16 + lz;
            for (int y = 0; y < 128; y++)
                if (worldBlock(w, gx, y, gz) == BLOCK_ORE_REDSTONE_LIT)
                    worldScheduleTick(w, gx, y, gz, BLOCK_ORE_REDSTONE_LIT, 30);
        }
}

bool chunkStorageSave(World* w, int cx, int cz) {
    writerDrain();
    StorageGuard guard;
    BigBuf big;
    const unsigned char* rec = 0;
    const int total = buildRecord(w, cx, cz, big, &rec);
    if (total < 0) { worldSlot(w, cx, cz)->unsaved = true; return false; }
    if (!putRecordSure(cx, cz, s_toMain, rec, total)) {
        worldSlot(w, cx, cz)->unsaved = true;
        return false;
    }
    return true;
}

void chunkStorageMany(bool on) {
    writerDrain();
    StorageGuard guard;
    RegionGuard rguard;
    RegionFile::s_many = on;
    if (!on) for (int i = 0; i < REGION_CACHE; i++) if (s_cache[i].valid) s_cache[i].rf->writeTable();
}

bool chunkStorageCanQueue() { return s_writerThid < 0 || s_wqTail - s_wqHead < WQ; }

void chunkStorageSaveAsync(World* w, int cx, int cz) {
    writerStart();
    if (s_writerThid < 0 || s_wqTail - s_wqHead >= WQ) { chunkStorageSave(w, cx, cz); return; }

    static unsigned char s_tail[CH_TAIL_MAX];
    const bool populated = worldSlot(w, cx, cz)->terrainPopulated;
    BigBuf big;
    const unsigned char* at;
    const int tlen = stageTail(w, cx, cz, s_tail, big, &at);

    if (tlen > CH_TAIL_MAX) { chunkStorageSave(w, cx, cz); return; }
    unsigned char* raw = new (std::nothrow) unsigned char[CH_RAW + tlen];
    if (!raw) {

        chunkStorageSave(w, cx, cz);
        return;
    }
    stageRaw(w, cx, cz, raw);
    memcpy(raw + CH_RAW, at, tlen);
    WriteJob& j = s_wq[s_wqTail % WQ];
    j.cx = cx; j.cz = cz; j.raw = raw; j.tlen = tlen; j.populated = populated; j.toMain = s_toMain;
    s_wqTail = s_wqTail + 1;
    sysSemaSignal(s_writerWake);
}

void chunkDropPendingTail(LevelChunk* lc) {
    delete[] lc->pendingTail;
    lc->pendingTail = 0;
    lc->pendingTailLen = 0;
}

bool chunkStorageNeedsWrite(World* w, const LevelChunk* lc) {
    if (g_netClient) return false;
    if (lc->unsaved || lc->pendingTail || lc->hadTail) return true;
    return g_chunkEntityHooks.has && g_chunkEntityHooks.has(w, lc->x, lc->z);
}

static void dropCache() {
    writerDrain();
    StorageGuard guard;
    RegionGuard rguard;
    for (int i = 0; i < REGION_CACHE; i++) {
        if (s_cache[i].valid) delete s_cache[i].rf;
        s_cache[i].rf = 0; s_cache[i].valid = false;
    }
    s_next = 0;
    scratchForget();
}

#if defined(PLATFORM_WII) || defined(PLATFORM_PC) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)

static void syncSaveFiles() {
    writerDrain();
    StorageGuard guard;
    RegionGuard rguard;
    for (int i = 0; i < REGION_CACHE; i++)
        if (s_cache[i].valid && !s_cache[i].scratch) s_cache[i].rf->sync();
}
#endif

static std::vector<std::string> scratchFiles(const char* sdir) {
    std::vector<std::string> names;
    if (DIR* d = opendir(sdir)) {
        while (struct dirent* e = readdir(d))
            if (e->d_name[0] != '.') names.push_back(e->d_name);
        closedir(d);
    }
    return names;
}

#if defined(PLATFORM_PC)
bool chunkStorageSyncScratch(const char* dimDir) {
    dropCache();
    const std::string sdir = chunkScratchDir(dimDir);
    bool ok = true;
    const std::vector<std::string> names = scratchFiles(sdir.c_str());
    for (size_t i = 0; i < names.size(); i++)
        if (!fsSync((sdir + "/" + names[i]).c_str())) ok = false;
    if (!names.empty()) fsSync(sdir.c_str());
    return ok;
}
#endif

bool chunkStorageCommitScratch(const char* dimDir) {
    dropCache();
    StorageGuard guard;
    unsigned char* buf = payload();
    if (!buf) return false;
    char sdir[340];
    snprintf(sdir, sizeof(sdir), "%s", chunkScratchDir(dimDir).c_str());
    bool allOk = true;
    const std::vector<std::string> names = scratchFiles(sdir);
    for (size_t i = 0; i < names.size(); i++) {
        const char* name = names[i].c_str();
        char from[600], to[600];
        snprintf(from, sizeof(from), "%s/%s", sdir, name);
        int rx, rz;
        if (sscanf(name, "r.%d.%d.dat", &rx, &rz) != 2) {
            snprintf(to, sizeof(to), "%s/%s", dimDir, name);
#if defined(PLATFORM_PC)
            if (!strstr(name, "_old")) fsRename(to, (std::string(to) + "_old").c_str());
#else
            remove(to);
#endif
            if (fsRename(from, to) != 0) allOk = false;
            continue;
        }
        snprintf(to, sizeof(to), "%s/region/r.%d.%d.dat", dimDir, rx, rz);
        bool ok = true;
        {
            RegionFile src(from), dst(to);
            const auto opened = [](RegionFile& f) {
                for (int n = 0; !f.open(); n++) { if (n == IO_TRIES) return false; sysSleepUs(100 * 1000); }
                return true;
            };
            ok = opened(src) && opened(dst);
#if defined(PLATFORM_PC)
            if (ok) dst.forgetAllIn(src);
#endif
            for (int z = 0; ok && z < 32; z++)
                for (int x = 0; ok && x < 32; x++) {
                    if (!src.has(x, z)) continue;
                    const unsigned char* rec = 0; int len = 0;
                    BigBuf big;
                    bool got;

                    for (int n = 0; !(got = readRecord(&src, x, z, buf, CH_BUF, &rec, &len, big)) && n < (src.ioFailed() ? IO_TRIES : 2); n++) {
                        sysSleepUs(100 * 1000);
                        if (!opened(src)) break;
                    }
                    if (!got) {

                        if (!src.isOpen() || src.reservedBytes(x, z) > CH_BUF) ok = false;
                        continue;
                    }
#if defined(PLATFORM_GC)
                    ok = dst.writeChunk(x, z, rec, len);
#else
                    for (int n = 0; !(ok = dst.writeChunk(x, z, rec, len)) && !s_writesFail; n++) {
                        if (n == IO_TRIES) { s_writesFail = true; break; }
                        sysSleepUs(100 * 1000);
                        if (!opened(dst)) break;
                    }
#endif
                }
#if defined(PLATFORM_PC)
            ok = ok && dst.sync();
#endif
        }
        if (ok) remove(from); else allOk = false;
    }
    return allOk;
}

void chunkStorageDiscardScratch(const char* dimDir) {
    dropCache();
    char sdir[340];
    snprintf(sdir, sizeof(sdir), "%s", chunkScratchDir(dimDir).c_str());
    const std::vector<std::string> names = scratchFiles(sdir);
    for (size_t i = 0; i < names.size(); i++) {
        char p[600];
        snprintf(p, sizeof(p), "%s/%s", sdir, names[i].c_str());
        remove(p);
    }
}
