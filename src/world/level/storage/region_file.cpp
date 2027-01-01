#if defined(PLATFORM_WII) || defined(PLATFORM_PC) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
#include <unistd.h>
#endif
#include <sys/stat.h>
#include "world/level/storage/region_file.h"
#include "util/endian.h"

#include <new>
#include <cstring>
#include <cstdio>

#define STORAGE_LOG 0
#if STORAGE_LOG
#define LOGI printf
#else
#define LOGI(...) ((void)0)
#endif

#include <cstdlib>

static const int SECTOR_BYTES = RF_SECTOR_BYTES;
static const int SECTOR_INTS  = 1024;
static const int HEAD_SECTORS = SECTOR_INTS * 4 / SECTOR_BYTES;
static const int SECTOR_COLS  = 32;

#if defined(PLATFORM_GC)
#include "platform/sys.h"
#include <sys/statvfs.h>
#include <zlib.h>

static SysSema s_zLock = -1;
static unsigned char* s_zbuf = 0;
static int s_zbufCap = 0;
static z_stream s_def, s_inf;
static bool s_defOk = false, s_infOk = false;
namespace { struct ZGuard {
    ZGuard() { if (s_zLock < 0) s_zLock = sysSemaCreate("mcRegionZ", 1, 1); sysSemaWait(s_zLock); }
    ~ZGuard() { sysSemaSignal(s_zLock); }
}; }
static bool zRoom(int n) {
    if (n <= s_zbufCap) return true;
    n = (n + 4095) & ~4095;
    unsigned char* p = new (std::nothrow) unsigned char[n];
    if (!p) return false;
    delete[] s_zbuf;
    s_zbuf = p; s_zbufCap = n;
    return true;
}

static int zPack(const unsigned char* data, int len) {
    if (!s_defOk) s_defOk = deflateInit2(&s_def, 5, Z_DEFLATED, 12, 5, Z_DEFAULT_STRATEGY) == Z_OK;
    if (!s_defOk || deflateReset(&s_def) != Z_OK || !zRoom(4 + (int)deflateBound(&s_def, len))) return -1;
    int raw = len;
    leFix(raw);
    memcpy(s_zbuf, &raw, 4);
    s_def.next_in = (Bytef*)data; s_def.avail_in = len;
    s_def.next_out = s_zbuf + 4; s_def.avail_out = s_zbufCap - 4;
    if (deflate(&s_def, Z_FINISH) != Z_STREAM_END) return -1;
    return 4 + (int)s_def.total_out;
}
static int zRawLength(const unsigned char* z) { int raw; memcpy(&raw, z, 4); leFix(raw); return raw; }
static bool zUnpack(const unsigned char* z, int len, unsigned char* out, int raw) {
    if (!s_infOk) s_infOk = inflateInit2(&s_inf, 12) == Z_OK;
    if (!s_infOk || inflateReset(&s_inf) != Z_OK) return false;
    s_inf.next_in = (Bytef*)z + 4; s_inf.avail_in = len - 4;
    s_inf.next_out = out; s_inf.avail_out = raw;
    return inflate(&s_inf, Z_FINISH) == Z_STREAM_END && (int)s_inf.total_out == raw;
}
#endif

static void logAssert(int actual, int expected) {
    if (actual != expected)
        LOGI("RegionFile: I/O op failed (%d vs %d)\n", actual, expected);
}

RegionFile::RegionFile(const char* path)
    : file(NULL), offsets(0), emptyChunk(0), freeBits(0), knownSectors(0) {
    snprintf(filename, sizeof(filename), "%s", path);

    offsets    = new (std::nothrow) int[SECTOR_INTS];
    emptyChunk = new (std::nothrow) int[SECTOR_INTS];
    freeBits   = new (std::nothrow) unsigned char[(RF_MAX_SECTORS + 7) / 8];
    if (emptyChunk) memset(emptyChunk, 0, SECTOR_INTS * sizeof(int));
}

RegionFile::~RegionFile() {
    close();
    delete[] offsets;
    delete[] emptyChunk;
    delete[] freeBits;
}

bool RegionFile::open() {
    close();
    if (!offsets || !emptyChunk || !freeBits) return false;
    memset(offsets, 0, SECTOR_INTS * sizeof(int));
    memset(freeBits, 0, (RF_MAX_SECTORS + 7) / 8);
    knownSectors = 0;

    file = fopen(filename, "r+b");
    if (file) {
        const int table = (int)fread(offsets, sizeof(int), SECTOR_INTS, file);
        logAssert(table, SECTOR_INTS);
        for (int i = 0; i < SECTOR_INTS; i++) leFix(offsets[i]);

        fseek(file, 0, SEEK_END);
        long fsize = ftell(file);
        int fileSectors = (fsize > 0) ? (int)(fsize / SECTOR_BYTES) : 0;

        if (fsize < 0 || (table < SECTOR_INTS && fsize >= SECTOR_INTS * 4)) { fclose(file); file = NULL; return false; }
        fseek(file, 0, SEEK_SET);

        if (fileSectors > RF_MAX_SECTORS) fileSectors = RF_MAX_SECTORS;
        for (int i = HEAD_SECTORS; i < fileSectors; i++)
            sectorSetFree(i, true);
        for (int i = 0; i < HEAD_SECTORS; i++) sectorSetFree(i, false);
        for (int sector = 0; sector < SECTOR_INTS; sector++) {
            int offset = offsets[sector];
            if (offset) {
                int base = offset >> 8;
                int count = offset & 0xff;
                if (count == 0 || base < HEAD_SECTORS || base + count > fileSectors) {
                    offsets[sector] = 0;
                    continue;
                }
                for (int i = 0; i < count; i++)
                    sectorSetFree(base + i, false);
            }
        }
    } else {

        struct stat st;
        if (stat(filename, &st) == 0) return false;

        file = fopen(filename, "w+b");
        if (!file) {
            LOGI("RegionFile: failed to create %s\n", filename);
            return false;
        }
        logAssert(fwrite(offsets, sizeof(int), SECTOR_INTS, file), SECTOR_INTS);
        for (int i = 0; i < HEAD_SECTORS; i++) sectorSetFree(i, false);
    }
#if defined(PLATFORM_3DS)

    if (file) { fflush(file); setvbuf(file, 0, _IOFBF, 32768); }
#endif
    return file != NULL;
}

bool RegionFile::s_many = false;
void RegionFile::writeTable() {
    if (!file || !tableOld) return;
    tableOld = false; at = -1;
    for (int i = 0; i < SECTOR_INTS; i++) leFix(offsets[i]);
    fseek(file, 0, SEEK_SET);
    logAssert(fwrite(offsets, sizeof(int), SECTOR_INTS, file), SECTOR_INTS);
    for (int i = 0; i < SECTOR_INTS; i++) leFix(offsets[i]);
    fflush(file);
}

void RegionFile::close() {
    writeTable();
    at = -1;
    if (file) { fclose(file); file = NULL; }
}

bool RegionFile::readChunk(int x, int z, unsigned char** dest, int* destLen) {
    *dest = NULL; *destLen = 0;
    if (!file) return false;
    int idx = x + z * SECTOR_COLS;
    if (idx < 0 || idx >= SECTOR_INTS) return false;

    int offset = offsets[idx];
    if (offset == 0) return false;

    int sectorNum = offset >> 8;
    at = -1;
    fseek(file, sectorNum * SECTOR_BYTES, SEEK_SET);
    int length = 0;
    if (fread(&length, sizeof(int), 1, file) != 1) return false;
    leFix(length);

    if (length <= (int)sizeof(int) || length > (offset & 0xff) * SECTOR_BYTES)
        return false;
    length -= sizeof(int);

    unsigned char* data = new unsigned char[length];
    if ((int)fread(data, 1, length, file) != length) { delete[] data; return false; }
    *dest = data;
    *destLen = length;
    return true;
}

bool RegionFile::readChunkInto(int x, int z, unsigned char* buf, int cap,
                               const unsigned char** data, int* dataLen) {
    if (!file) return false;
    int idx = x + z * SECTOR_COLS;
    if (idx < 0 || idx >= SECTOR_INTS) return false;
    const int offset = offsets[idx];
    if (offset == 0) return false;

    const int reserved = (offset & 0xff) * SECTOR_BYTES;
#if defined(PLATFORM_GC)
    ZGuard zguard;
    if (!zRoom(reserved)) return false;
    at = -1;
    fseek(file, (offset >> 8) * SECTOR_BYTES, SEEK_SET);
    const int have = (int)fread(s_zbuf, 1, reserved, file);
    shortRead = have <= 0;
    if (have < 12) return false;
    int zlen;
    getLE(zlen, s_zbuf);
    if (zlen <= 8 || zlen > have) return false;
    const int raw = zRawLength(s_zbuf + 4);
    if (raw <= 0 || raw > cap || !zUnpack(s_zbuf + 4, zlen - 4, buf, raw)) return false;
    *data = buf;
    *dataLen = raw;
    return true;
#endif
    if (reserved > cap) return false;
    at = -1;
    fseek(file, (offset >> 8) * SECTOR_BYTES, SEEK_SET);
    const int got = (int)fread(buf, 1, reserved, file);
    shortRead = got <= 0;
    if (got < (int)sizeof(int)) return false;
    int length;
    getLE(length, buf);
    if (length <= (int)sizeof(int) || length > got) return false;
    *data = buf + sizeof(int);
    *dataLen = length - (int)sizeof(int);
    return true;
}

int RegionFile::reservedBytes(int x, int z) const {
    const int idx = x + z * SECTOR_COLS;
    if (!file || idx < 0 || idx >= SECTOR_INTS) return 0;
#if defined(PLATFORM_GC)
    if (!offsets[idx]) return 0;
    unsigned char h[8];
    at = -1;
    fseek(file, (offsets[idx] >> 8) * SECTOR_BYTES, SEEK_SET);
    if (fread(h, 1, 8, file) != 8) return 0;
    const int raw = zRawLength(h + 4);
    return raw > 0 && raw < (2 << 20) ? raw : 0;
#endif
    return (offsets[idx] & 0xff) * SECTOR_BYTES;
}

bool RegionFile::writeChunk(int x, int z, const unsigned char* data, int len) {
    if (!file) return false;
    int idx = x + z * SECTOR_COLS;
    if (idx < 0 || idx >= SECTOR_INTS) return false;
#if defined(PLATFORM_GC)
    ZGuard zguard;
    if ((len = zPack(data, len)) < 0) return false;
    data = s_zbuf;
#endif

    int size = len + sizeof(int);
    int offset = offsets[idx];
    int sectorNum = offset >> 8;
    int sectorCount = offset & 0xff;
    int sectorsNeeded = (size / SECTOR_BYTES) + 1;
    bool ok = true;

    if (sectorsNeeded > (SECTOR_BYTES == 4096 ? 256 : 255)) {
        LOGI("RegionFile: chunk too big to save\n");
        return false;
    }

    if (sectorNum != 0 && sectorCount == sectorsNeeded) {

        ok = write(sectorNum, data, len);
    } else {

        for (int i = 0; i < sectorCount; i++)
            sectorSetFree(sectorNum + i, true);

        int slot = 0, runLength = 0;
        bool extendFile = false;
        while (runLength < sectorsNeeded) {
            if (!sectorKnown(slot + runLength)) {
                extendFile = true;
                break;
            }
            if (sectorIsFree(slot + runLength)) {
                runLength++;
            } else {
                slot = slot + runLength + 1;
                runLength = 0;
            }
        }
        if (slot + sectorsNeeded > RF_MAX_SECTORS) {
            LOGI("RegionFile: region full\n");
#if defined(PLATFORM_GC)
            for (int i = 0; i < sectorCount; i++) sectorSetFree(sectorNum + i, false);
#endif
            return false;
        }
#if defined(PLATFORM_GC)

        if (extendFile) {
            struct statvfs v;
            if (statvfs(filename, &v) == 0 && (unsigned long long)v.f_bfree * v.f_frsize < (unsigned)(sectorsNeeded * SECTOR_BYTES) + 16384u) {
                for (int i = 0; i < sectorCount; i++) sectorSetFree(sectorNum + i, false);
                return false;
            }
        }
#endif

        offsets[idx] = (slot << 8) | sectorsNeeded;
        for (int i = 0; i < sectorsNeeded; i++)
            sectorSetFree(slot + i, false);

        ok = write(slot, data, len);

        if (extendFile && (int)fwrite(emptyChunk, 1, sectorsNeeded * SECTOR_BYTES - size, file) != sectorsNeeded * SECTOR_BYTES - size) ok = false;

        if (s_many && !sectorNum) {
            tableOld = true;
            at = extendFile ? (long)(slot + sectorsNeeded) * SECTOR_BYTES : -1;
            return ok && !ferror(file);
        }
        if (!ok) { fflush(file); return false; }
        at = -1;

        fseek(file, idx * sizeof(int), SEEK_SET);
        leFix(offsets[idx]);
        if (fwrite(&offsets[idx], sizeof(int), 1, file) != 1) ok = false;
        leFix(offsets[idx]);
    }
    if (fflush(file) != 0 || ferror(file)) ok = false;
#if defined(PLATFORM_GC)
    clearerr(file);
#endif
    return ok;
}

#if defined(PLATFORM_GC)
void RegionFile::forgetChunk(int x, int z) {
    const int idx = x + z * SECTOR_COLS;
    if (!file || idx < 0 || idx >= SECTOR_INTS || !offsets[idx]) return;
    for (int i = 0; i < (offsets[idx] & 0xff); i++) sectorSetFree((offsets[idx] >> 8) + i, true);
    offsets[idx] = 0;
    fseek(file, idx * sizeof(int), SEEK_SET);
    fwrite(&offsets[idx], sizeof(int), 1, file);
    fflush(file);
}
#endif

#if defined(PLATFORM_WII) || defined(PLATFORM_PC) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)

bool RegionFile::sync() { return file && !ferror(file) && fflush(file) == 0 && fsync(fileno(file)) == 0; }
#endif
#if defined(PLATFORM_PC)
void RegionFile::forgetAllIn(const RegionFile& src) {
    if (!file || !src.file) return;
    for (int i = 0; i < SECTOR_INTS; i++)
        if (src.offsets[i]) offsets[i] = 0;

    for (int i = HEAD_SECTORS; i < knownSectors; i++) sectorSetFree(i, true);
    for (int i = 0; i < SECTOR_INTS; i++)
        for (int k = 0; k < (offsets[i] & 0xff); k++) sectorSetFree((offsets[i] >> 8) + k, false);
}
#endif

bool RegionFile::write(int sector, const unsigned char* data, int len) {
    if (at != (long)sector * SECTOR_BYTES) fseek(file, sector * SECTOR_BYTES, SEEK_SET);
    at = -1;
    int size = len + sizeof(int);
    leFix(size);
    return fwrite(&size, sizeof(int), 1, file) == 1 && (int)fwrite(data, 1, len, file) == len;
}
