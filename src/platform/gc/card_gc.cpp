
#include "platform/gc/gc.h"
#include <gccore.h>
#include <ogc/cond.h>
#include <fat.h>
#include <ogc/lwp_watchdog.h>
#include <cstdio>
#include <cstring>
#include <zlib.h>

namespace {
const char* const FILE_NAME = "MinecraftWorlds";
const unsigned int BLOCK = 8192, PER = BLOCK / 512;
alignas(32) unsigned char s_work[CARD_WORKAREA_SIZE];
alignas(32) unsigned char s_block[BLOCK];
int s_held = -1;
alignas(32) unsigned char s_out[BLOCK];
int s_outBlock = -1;
cond_t s_outDone = LWP_COND_NULL;
const int KEPT = 64;
unsigned int s_kept = 0;
int s_keptBlock[KEPT];
bool s_keptDirty[KEPT];
int s_keptNext = 0, s_dirty = 0;
bool s_flushFailed = false;
unsigned long long s_lastWrite = 0;
card_file s_file;
unsigned int s_blocks = 0;

const unsigned int FIRST = 3, MAX_BLOCKS = 4000, MAGIC = 0x4D434D31;
struct Map { unsigned int magic, seq, blocks, crc; unsigned short at[MAX_BLOCKS]; };
static_assert(sizeof(Map) <= BLOCK, "the map is one block");
unsigned int s_total = 0, s_seq = 0;
unsigned short s_at[MAX_BLOCKS], s_savedAt[MAX_BLOCKS];
unsigned char s_uses[MAX_BLOCKS];
unsigned int s_nextSpare = 0;
bool s_moved = false;

mutex_t s_io = LWP_MUTEX_NULL, s_lock = LWP_MUTEX_NULL, s_device = LWP_MUTEX_NULL;
volatile bool s_soon = false;
volatile bool s_gone = false;

void onRemoved(s32 chn, s32) { s_gone = true; CARD_Unmount(chn); }

int keptAt(unsigned int b) {
    for (int i = 0; i < KEPT; i++) if (s_keptBlock[i] == (int)b) return i;
    return -1;
}

bool writeOut(unsigned int fileBlock) {
    LWP_MutexUnlock(s_lock);
    LWP_MutexLock(s_device);
    const bool ok = !s_gone && CARD_Write(&s_file, s_out, BLOCK, fileBlock * BLOCK) >= 0;
    LWP_MutexUnlock(s_device);
    LWP_MutexLock(s_lock);
    if (!ok) s_flushFailed = true;
    return ok;
}
const int THE_MAP = 1 << 20;
void waitOut() { while (s_outBlock >= 0) LWP_CondWait(s_outDone, s_lock); }
void outDone() { s_outBlock = -1; LWP_CondBroadcast(s_outDone); }

void commit() {
    waitOut();
    if (!s_moved || s_flushFailed) return;
    s_outBlock = THE_MAP;
    s_moved = false;
    memset(s_out, 0, BLOCK);
    Map& m = *(Map*)s_out;
    m.magic = MAGIC; m.seq = ++s_seq; m.blocks = s_blocks;
    memcpy(m.at, s_at, sizeof m.at);
    m.crc = (unsigned int)crc32(0, (const Bytef*)m.at, sizeof m.at);
    if (writeOut(1 + (m.seq & 1)))
        for (unsigned int i = 0; i < s_blocks; i++) { s_uses[s_savedAt[i]]--; s_savedAt[i] = m.at[i]; s_uses[m.at[i]]++; }
    outDone();
}

void flushOne() {
    waitOut();
    int at = -1;
    for (int i = 0; i < KEPT; i++) if (s_keptDirty[i] && (at < 0 || s_keptBlock[i] > s_keptBlock[at])) at = i;
    if (at < 0) return;
    const int b = s_keptBlock[at];
    unsigned int to = s_at[b];
    if (to == s_savedAt[b]) {
        unsigned int n = 0;
        while (n < s_total && s_uses[s_nextSpare]) { s_nextSpare = (s_nextSpare + 1) % s_total; n++; }
        if (n == s_total && !s_flushFailed) { commit(); return; }
        to = s_nextSpare;
    }
    aramRead(s_out, s_kept + at * BLOCK, BLOCK);
    s_outBlock = b;
    s_keptDirty[at] = false;
    s_dirty--;
    if (!s_flushFailed && writeOut(FIRST + to) && to != s_at[b]) {
        s_uses[s_at[b]]--; s_uses[to]++;
        s_at[b] = (unsigned short)to;
    }
    s_moved = true;
    outDone();
}
void keep(bool dirty) {
    int at = keptAt(s_held);
    if (at < 0) {

        if (s_dirty == KEPT) while (s_dirty > KEPT - 8) flushOne();
        while (s_keptDirty[s_keptNext]) s_keptNext = (s_keptNext + 1) % KEPT;
        at = s_keptNext;
        s_keptNext = (s_keptNext + 1) % KEPT;
        s_keptBlock[at] = s_held;
    }
    aramWrite(s_block, s_kept + at * BLOCK, BLOCK);
    if (dirty && !s_keptDirty[at]) { s_keptDirty[at] = true; s_dirty++; }
}
bool hold(unsigned int b) {
    if (s_held == (int)b) return true;
    s_held = -1;
    const int at = keptAt(b);
    if (at >= 0) aramRead(s_block, s_kept + at * BLOCK, BLOCK);
    else if (s_outBlock == (int)b) memcpy(s_block, s_out, BLOCK);
    else {
        LWP_MutexLock(s_device);
        const s32 r = CARD_Read(&s_file, s_block, BLOCK, (FIRST + s_at[b]) * BLOCK);
        LWP_MutexUnlock(s_device);
        if (r < 0) return false;
    }
    s_held = (int)b;
    if (at < 0) keep(false);
    return true;
}
bool cardIo(bool write, unsigned int sector, unsigned int n, unsigned char* p) {
    if (s_gone || sector + n > s_blocks * PER) return false;
    LWP_MutexLock(s_io);
    LWP_MutexLock(s_lock);
    bool ok = true;
    while (n && ok) {
        const unsigned int b = sector / PER, at = sector % PER, k = n < PER - at ? n : PER - at;
        unsigned char* const here = s_block + at * 512;
        ok = hold(b);
        if (ok && !write) memcpy(p, here, k * 512);
        else if (ok && memcmp(here, p, k * 512) != 0) {
            memcpy(here, p, k * 512);
            s_lastWrite = gettime();
            keep(true);
        }
        sector += k; n -= k; p += k * 512;
    }
    LWP_MutexUnlock(s_lock);
    LWP_MutexUnlock(s_io);
    return ok;
}
bool yes() { return true; }
bool here() { return !s_gone; }
bool rd(sec_t s, sec_t n, void* p) { return cardIo(false, s, n, (unsigned char*)p); }
bool wr(sec_t s, sec_t n, const void* p) { return cardIo(true, s, n, (unsigned char*)p); }
const DISC_INTERFACE s_disk = { 0x4D434152, FEATURE_MEDIUM_CANREAD | FEATURE_MEDIUM_CANWRITE, yes, here, rd, wr, yes, yes };

const char* const TITLE = "Minecraft";

void layOut(unsigned int fileBlocks) {
    s_total = fileBlocks - FIRST < MAX_BLOCKS ? fileBlocks - FIRST : MAX_BLOCKS;
    s_blocks = s_total - (s_total / 8 < 128 ? s_total / 8 : 128);
    memset(s_uses, 0, sizeof s_uses);
    memset(s_at, 0, sizeof s_at);
    s_seq = s_nextSpare = 0;
    s_moved = s_flushFailed = false;
}

int create(int slot) {
    u32 sector = 0;
    if (CARD_GetSectorSize(slot, &sector) < 0 || sector != BLOCK) return GC_CARD_ERROR;

    u32 blocks = 0;
    if (CARD_GetBlockCount(slot, &blocks) < 0) return GC_CARD_ERROR;
    card_dir d;
    for (s32 r = CARD_FindFirst(slot, &d, true); r >= 0; r = CARD_FindNext(&d)) {
        const u32 used = (d.filelen + BLOCK - 1) / BLOCK;
        blocks = used < blocks ? blocks - used : 0;
    }
    s32 r = CARD_ERROR_INSSPACE;
    for (; blocks >= 64; blocks--) {
        r = CARD_Create(slot, FILE_NAME, blocks * BLOCK, &s_file);
        if (r != CARD_ERROR_INSSPACE && r != CARD_ERROR_LIMIT) break;
    }
    if (r < 0) return blocks < 64 ? GC_CARD_FULL : GC_CARD_ERROR;
    memset(s_block, 0, BLOCK);
    bool ok = true;
    for (unsigned int i = 0; i < FIRST; i++) ok = ok && CARD_Write(&s_file, s_block, BLOCK, i * BLOCK) >= 0;
    layOut(blocks);
    for (unsigned int i = 0; i < s_blocks; i++) { s_at[i] = s_savedAt[i] = (unsigned short)i; s_uses[i] = 2; }
    s_held = -1;
    ok = ok && fatFormat(s_blocks * PER, [](unsigned int s, unsigned int n, const void* p) { return wr(s, n, p); }) && cardFlush();

    memset(s_block, 0, BLOCK);
    s_held = -1;
    snprintf((char*)s_block, 32, "%s", TITLE);
    snprintf((char*)s_block + 32, 32, "Worlds and options");
    ok = ok && CARD_Write(&s_file, s_block, BLOCK, 0) >= 0;
    card_stat st;
    if (ok && CARD_GetStatus(slot, s_file.filenum, &st) >= 0) {
        st.comment_addr = 0;
        CARD_SetStatus(slot, s_file.filenum, &st);
    }
    if (ok) return GC_CARD_OK;
    CARD_Close(&s_file);
    CARD_Delete(slot, FILE_NAME);
    return GC_CARD_ERROR;
}

int open(int slot) {
    s_held = -1;
    const unsigned int fileBlocks = s_file.len / BLOCK;
    if (fileBlocks < 64 || CARD_Read(&s_file, s_block, BLOCK, 0) < 0) return GC_CARD_ERROR;
    if (strcmp((const char*)s_block, TITLE) != 0) {
        CARD_Close(&s_file);
        return CARD_Delete(slot, FILE_NAME) < 0 ? GC_CARD_ERROR : GC_CARD_NONE;
    }
    layOut(fileBlocks);
    bool found = false;
    for (int i = 1; i <= 2; i++) {
        if (CARD_Read(&s_file, s_block, BLOCK, i * BLOCK) < 0) continue;
        const Map& m = *(const Map*)s_block;
        if (m.magic != MAGIC || m.blocks != s_blocks || (found && m.seq < s_seq) ||
            m.crc != (unsigned int)crc32(0, (const Bytef*)m.at, sizeof m.at)) continue;
        bool sane = true;
        for (unsigned int b = 0; b < s_blocks; b++) sane = sane && m.at[b] < s_total;
        if (!sane) continue;
        found = true;
        s_seq = m.seq;
        memcpy(s_at, m.at, sizeof s_at);
    }
    if (!found) return GC_CARD_ERROR;
    memcpy(s_savedAt, s_at, sizeof s_savedAt);
    for (unsigned int b = 0; b < s_blocks; b++) s_uses[s_at[b]] += 2;
    return GC_CARD_OK;
}
}

bool cardFlush() {
    if (s_lock == LWP_MUTEX_NULL) return true;
    LWP_MutexLock(s_lock);
    while (s_dirty || s_outBlock >= 0) flushOne();
    commit();
    LWP_MutexUnlock(s_lock);
    return !cardFailed();
}
void cardFlushSoon() { s_soon = cardBusy(); }
bool cardBusy() { return s_dirty || s_outBlock >= 0 || (s_moved && !s_flushFailed); }
bool cardFailed() { return s_flushFailed || s_gone; }
void cardFlushIdle() {
    const auto quiet = [](unsigned int ms) { return ticks_to_millisecs(gettime() - s_lastWrite) > ms; };
    while (s_dirty && (s_soon || quiet(2000))) {
        LWP_MutexLock(s_lock);
        flushOne();
        LWP_MutexUnlock(s_lock);
    }

    if (s_moved && quiet(500)) {
        LWP_MutexLock(s_lock);
        if (!s_dirty) commit();
        LWP_MutexUnlock(s_lock);
    }
    if (!s_dirty) s_soon = false;
}

int cardMount() {
    LWP_MutexInit(&s_io, false);
    LWP_MutexInit(&s_lock, false);
    LWP_MutexInit(&s_device, false);
    LWP_CondInit(&s_outDone);
    for (int i = 0; i < KEPT; i++) { s_keptBlock[i] = -1; s_keptDirty[i] = false; }
    s_kept = aramAlloc(KEPT * BLOCK);
    if (!s_kept) return GC_CARD_ERROR;
    CARD_Init("GMCE", "HB");
    int worst = GC_CARD_NONE;
    for (int pass = 0; pass < 2; pass++)
        for (int slot = CARD_SLOTA; slot <= CARD_SLOTB; slot++) {
            s32 r;
            for (int tries = 0; (r = CARD_ProbeEx(slot, 0, 0)) == CARD_ERROR_BUSY && tries < 100; tries++) VIDEO_WaitVSync();
            if (r < 0) continue;
            s_gone = false;
            r = CARD_Mount(slot, s_work, onRemoved);
            if (r < 0) { printf("card: slot %c mount %d\n", 'A' + slot, (int)r); worst = GC_CARD_ERROR; continue; }
            int got = GC_CARD_NONE;
            if (CARD_Open(slot, FILE_NAME, &s_file) >= 0) got = open(slot);
            if (got == GC_CARD_NONE && pass) got = create(slot);
            if (got == GC_CARD_OK && fatMount("card", &s_disk, 0, 12, PER)) {
                printf("card: slot %c, %u KB for worlds\n", 'A' + slot, s_blocks * 8);
                return GC_CARD_OK;
            }
            if (got != GC_CARD_NONE) printf("card: slot %c not usable (%d), %u blocks, map %u\n", 'A' + slot, got, s_total, s_seq);
            if (got == GC_CARD_OK) got = GC_CARD_ERROR;
            if (got != GC_CARD_NONE) worst = got;
            CARD_Unmount(slot);
        }
    return worst;
}
