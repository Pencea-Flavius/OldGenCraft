
#include "platform/boot.h"
#include "platform/gc/gc.h"
#include <gccore.h>
#include <fat.h>
#include <sdcard/gcsd.h>
#include <sys/iosupport.h>
#include <cerrno>
#include <initializer_list>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <malloc.h>
#include <strings.h>
#include <unistd.h>
#include <sys/statvfs.h>

namespace {
struct Entry { unsigned int name, at, size; };
Entry* s_fst = 0;
unsigned int s_entries = 0;
const char* s_names = 0;
mutex_t s_dvdLock = LWP_MUTEX_NULL;
const unsigned int WINDOW = 16384;
alignas(32) unsigned char s_window[WINDOW];
unsigned int s_winAt = 0, s_winLen = 0;

bool isDir(unsigned int e) { return s_fst[e].name >> 24; }
const char* nameOf(unsigned int e) { return s_names + (s_fst[e].name & 0xFFFFFF); }

unsigned int s_pics = 0, s_picsAt = 0, s_picsEnd = 0;

bool dvdRaw(void* p, unsigned int at, unsigned int len) {
    if (s_pics && at >= s_picsAt && at + len <= s_picsEnd) { aramRead(p, s_pics + (at - s_picsAt), len); return true; }
    dvdcmdblk b;
    for (int tries = 0; tries < 3; tries++)
        if (DVD_ReadPrio(&b, p, len, at, 2) >= 0) return true;
    return false;
}
bool dvdRead(unsigned char* p, unsigned int at, unsigned int len) {
    LWP_MutexLock(s_dvdLock);
    bool ok = true;
    while (len && ok) {
        if (at >= s_winAt && at < s_winAt + s_winLen) {
            unsigned int n = s_winAt + s_winLen - at;
            if (n > len) n = len;
            memcpy(p, s_window + (at - s_winAt), n);
            p += n; at += n; len -= n;
        } else if (len >= WINDOW && !(at & 31) && !((unsigned int)p & 31)) {
            const unsigned int n = len & ~31u;
            ok = dvdRaw(p, at, n);
            p += n; at += n; len -= n;
        } else {
            s_winAt = at & ~2047u;
            s_winLen = 0;
            ok = dvdRaw(s_window, s_winAt, WINDOW);
            if (ok) s_winLen = WINDOW;
        }
    }
    LWP_MutexUnlock(s_dvdLock);
    return ok;
}

int find(const char* path) {
    if (const char* c = strchr(path, ':')) path = c + 1;
    unsigned int at = 0;
    for (;;) {
        while (*path == '/') path++;
        if (!*path) return (int)at;
        const size_t n = strcspn(path, "/");
        if (n == 1 && *path == '.') { path++; continue; }
        if (!isDir(at)) return -1;
        unsigned int e = at + 1;
        const unsigned int end = s_fst[at].size;
        while (e < end && !(strncasecmp(nameOf(e), path, n) == 0 && !nameOf(e)[n])) e = isDir(e) ? s_fst[e].size : e + 1;
        if (e >= end) return -1;
        at = e;
        path += n;
    }
}
void fillStat(int e, struct stat* st) {
    memset(st, 0, sizeof *st);
    st->st_ino = e;
    st->st_mode = isDir(e) ? S_IFDIR | 0555 : S_IFREG | 0444;
    st->st_nlink = 1;
    st->st_size = isDir(e) ? 0 : s_fst[e].size;
    st->st_blksize = 2048;
}

struct Open { int e; unsigned int pos; };
int fail(_reent* r, int err) { r->_errno = err; return -1; }
int dOpen(_reent* r, void* f, const char* path, int flags, int) {
    if ((flags & O_ACCMODE) != O_RDONLY) return fail(r, EROFS);
    const int e = find(path);
    if (e < 0) return fail(r, ENOENT);
    if (isDir(e)) return fail(r, EISDIR);
    *(Open*)f = { e, 0 };
    return 0;
}
int dClose(_reent*, void*) { return 0; }
ssize_t dRead(_reent* r, void* f, char* p, size_t n) {
    Open& o = *(Open*)f;
    const unsigned int left = s_fst[o.e].size - o.pos;
    if (n > left) n = left;
    if (!n) return 0;
    if (!dvdRead((unsigned char*)p, s_fst[o.e].at + o.pos, n)) return fail(r, EIO);
    o.pos += n;
    return n;
}
off_t dSeek(_reent* r, void* f, off_t pos, int dir) {
    Open& o = *(Open*)f;
    const off_t size = s_fst[o.e].size;
    if (dir == SEEK_CUR) pos += o.pos; else if (dir == SEEK_END) pos += size;
    if (pos < 0) return fail(r, EINVAL);
    return o.pos = pos > size ? size : pos;
}
int dFstat(_reent*, void* f, struct stat* st) { fillStat(((Open*)f)->e, st); return 0; }
int dStat(_reent* r, const char* path, struct stat* st) {
    const int e = find(path);
    if (e < 0) return fail(r, ENOENT);
    fillStat(e, st);
    return 0;
}
int dChdir(_reent* r, const char* path) { return find(path) == 0 ? 0 : fail(r, ENOENT); }
struct Dir { unsigned int first, next, end; };
DIR_ITER* dDirOpen(_reent* r, DIR_ITER* it, const char* path) {
    const int e = find(path);
    if (e < 0 || !isDir(e)) { r->_errno = e < 0 ? ENOENT : ENOTDIR; return 0; }
    *(Dir*)it->dirStruct = { (unsigned int)e + 1, (unsigned int)e + 1, s_fst[e].size };
    return it;
}
int dDirReset(_reent*, DIR_ITER* it) { Dir& d = *(Dir*)it->dirStruct; d.next = d.first; return 0; }
int dDirNext(_reent* r, DIR_ITER* it, char* name, struct stat* st) {
    Dir& d = *(Dir*)it->dirStruct;
    if (d.next >= d.end) return fail(r, ENOENT);
    strcpy(name, nameOf(d.next));
    if (st) fillStat(d.next, st);
    d.next = isDir(d.next) ? s_fst[d.next].size : d.next + 1;
    return 0;
}
int dDirClose(_reent*, DIR_ITER*) { return 0; }
devoptab_t s_dvd;

bool dvdMount() {
    DVD_Init();
    if (DVD_Mount() < 0) return false;
    LWP_MutexInit(&s_dvdLock, false);
    alignas(32) unsigned int h[8];
    LWP_MutexLock(s_dvdLock);
    bool ok = dvdRaw(h, 0x420, 32);
    const unsigned int size = (h[2] + 31) & ~31u;
    if (ok) ok = size >= 12 && size < (1u << 20) && (s_fst = (Entry*)memalign(32, size)) != 0;
    if (ok) ok = dvdRaw(s_fst, h[1], size);
    LWP_MutexUnlock(s_dvdLock);
    if (!ok || !isDir(0) || s_fst[0].size * sizeof(Entry) >= size) return false;
    s_entries = s_fst[0].size;
    s_names = (const char*)(s_fst + s_entries);
    s_dvd.name = "dvd";
    s_dvd.structSize = sizeof(Open);
    s_dvd.open_r = dOpen; s_dvd.close_r = dClose; s_dvd.read_r = dRead; s_dvd.seek_r = dSeek;
    s_dvd.fstat_r = dFstat; s_dvd.stat_r = dStat; s_dvd.lstat_r = dStat; s_dvd.chdir_r = dChdir;
    s_dvd.dirStateSize = sizeof(Dir);
    s_dvd.diropen_r = dDirOpen; s_dvd.dirreset_r = dDirReset; s_dvd.dirnext_r = dDirNext; s_dvd.dirclose_r = dDirClose;
    return AddDevice(&s_dvd) >= 0 && find("data") > 0;
}
}

namespace {
void picsRange(unsigned int* lo, unsigned int* hi) {
    *lo = ~0u; *hi = 0;
    const int dir = s_fst ? find("data/images") : -1;
    for (unsigned int e = dir + 1; dir > 0 && e < s_fst[dir].size; e++) {
        if (isDir(e)) continue;
        if (s_fst[e].at < *lo) *lo = s_fst[e].at;
        if (s_fst[e].at + s_fst[e].size > *hi) *hi = s_fst[e].at + s_fst[e].size;
    }
    if (*hi) *hi = ((*hi + 2047) & ~2047u) + WINDOW;
    if (!*hi || *hi - *lo > (4u << 20)) *lo = *hi = 0;
}
void picsLoad(unsigned int lo, unsigned int hi) {
    const unsigned int to = hi > lo ? aramAlloc(hi - lo) : 0;
    if (!to) return;
    LWP_MutexLock(s_dvdLock);
    bool ok = true;
    s_winLen = 0;
    for (unsigned int at = lo; ok && at < hi; at += WINDOW) {
        const unsigned int n = hi - at < WINDOW ? hi - at : WINDOW;
        ok = dvdRaw(s_window, at, n);
        if (ok) aramWrite(s_window, to + (at - lo), n);
    }
    if (ok) { s_pics = to; s_picsAt = lo; s_picsEnd = hi; }
    LWP_MutexUnlock(s_dvdLock);
}
}

bool fatFormat(unsigned int sectors, bool (*write)(unsigned int, unsigned int, const void*)) {
    const unsigned int SPC = 2, ROOT = 512, reserved = 16;
    if (sectors > 65535) sectors = 65535;
    unsigned int fat = 1, clusters = 0;
    bool fat16 = false;
    for (int i = 0; i < 8; i++) {
        clusters = (sectors - reserved - 2 * fat - ROOT / 16) / SPC;
        fat16 = clusters >= 4085;
        fat = ((clusters + 2) * (fat16 ? 4 : 3) / 2 + 511) / 512;
        fat = (fat + 7) & ~7u;
    }
    alignas(32) static unsigned char s[8192];
    memset(s, 0, sizeof s);
    for (unsigned int at = 0, end = reserved + 2 * fat + ROOT / 16; at < end; at += 16)
        if (!write(at, 16, s)) return false;
    const auto put16 = [&](int o, unsigned int v) { s[o] = (u8)v; s[o + 1] = (u8)(v >> 8); };
    s[0] = fat16 ? 0xF8 : 0xF8; s[1] = 0xFF; s[2] = 0xFF; if (fat16) s[3] = 0xFF;
    if (!write(reserved, 1, s) || !write(reserved + fat, 1, s)) return false;
    memset(s, 0, 512);
    s[0] = 0xEB; s[1] = 0x3C; s[2] = 0x90;
    memcpy(s + 3, "MSDOS5.0", 8);
    put16(11, 512); s[13] = SPC; put16(14, reserved); s[16] = 2; put16(17, ROOT); put16(19, sectors);
    s[21] = 0xF8; put16(22, fat); put16(24, 63); put16(26, 255);
    s[36] = 0x80; s[38] = 0x29; put16(39, 0x4D43); put16(41, 0x4743);
    memcpy(s + 43, "MINECRAFT  ", 11);
    memcpy(s + 54, fat16 ? "FAT16   " : "FAT12   ", 8);
    s[510] = 0x55; s[511] = 0xAA;
    return write(0, 1, s);
}

namespace {
mutex_t s_lateLock = LWP_MUTEX_NULL, s_lateBusy = LWP_MUTEX_NULL;
char* s_late = 0;
unsigned int s_lateSize = 0;
char s_latePath[320];
void lateWrite() {
    LWP_MutexLock(s_lateBusy);
    LWP_MutexLock(s_lateLock);
    char* const text = s_late;
    const unsigned int n = s_lateSize;
    char path[320];
    strcpy(path, s_latePath);
    s_late = 0;
    LWP_MutexUnlock(s_lateLock);
    if (text) {
        FILE* f = fopen(path, "wb");
        const bool ok = f && fwrite(text, 1, n, f) == n;
        if ((f && fclose(f) != 0) || !ok) printf("boot: could not write %s\n", path);
        free(text);
    }
    LWP_MutexUnlock(s_lateBusy);
}
void* lateLoop(void*) {
    for (;;) {
        usleep(200000);
        if (s_late) lateWrite();
        cardFlushIdle();
    }
    return 0;
}
void lateStart() {
    static lwp_t thread;
    LWP_MutexInit(&s_lateBusy, false);
    LWP_MutexInit(&s_lateLock, false);
    LWP_CreateThread(&thread, lateLoop, 0, 0, 16 * 1024, 40);
}
}
void gcWriteLater(const char* path, char* text, unsigned int size) {
    LWP_MutexLock(s_lateLock);
    free(s_late);
    s_late = text;
    s_lateSize = size;
    snprintf(s_latePath, sizeof s_latePath, "%s", path);
    LWP_MutexUnlock(s_lateLock);
}

namespace {
void (*s_onExit)() = 0;
void onReset(u32, void*) { if (s_onExit) s_onExit(); }
const char *s_assets = "sd:/mcgc/", *s_saves = "aram:/";
}
const char* gcAssetBase() { return s_assets; }
const char* gcSaveBase() { return s_saves; }
bool gcCanSave() { return s_saves[0] != 'a'; }
unsigned int gcSaveFree() {
    struct statvfs v;
    if (statvfs(s_saves, &v) != 0) return 0;
    const unsigned long long n = (unsigned long long)v.f_bfree * v.f_frsize;
    return n > 0x7FFFFFFF ? 0x7FFFFFFF : (unsigned int)n;
}

void platformBoot() {
    SYS_STDIO_Report(true);

    static char out[1024];
    setvbuf(stdout, out, _IOLBF, sizeof out);
    lateStart();
    VIDEO_Init();
    const bool disc = dvdMount();
    if (disc) s_assets = "dvd:/";

    struct stat st;
    unsigned int sounds = 0;
    for (const char* f : { "data/sound/sounds.bin", "data/sound/caves.bin" }) {
        char path[64];
        snprintf(path, sizeof path, "%s%s", s_assets, f);
        if (stat(path, &st) == 0) sounds += (unsigned int)st.st_size + 32;
    }
    unsigned int lo = 0, hi = 0;
    if (disc) picsRange(&lo, &hi);
    if (!aramMount(sounds + (hi - lo) + CARD_ARAM + 32)) printf("boot: no room in the ARAM for the session's chunks\n");
    bool sd = false;
    for (const DISC_INTERFACE* io : { &__io_gcsd2, &__io_gcsdb, &__io_gcsda })
        if (!sd) sd = fatMount("sd", io, 0, 16, 8);
    if (sd) s_saves = "sd:/mcgc/";
    else if (cardMount() == GC_CARD_OK) s_saves = "card:/";
    if (disc) picsLoad(lo, hi);
    printf("boot: files on %s, worlds on %s\n", s_assets, s_saves);
}
void platformSetupCallbacks(void (*onExit)(), void (*)(), void (*)()) {
    s_onExit = onExit;
    SYS_SetResetCallback(onReset);
}
void platformDetect(int*, int*) {}
void platformKeepAwake() {}
bool platformStorageReady(const char*) { return true; }
void platformExit() {
    lateWrite();
    fatUnmount("sd");
    fatUnmount("card");
    cardFlush();
    exit(0);
}
