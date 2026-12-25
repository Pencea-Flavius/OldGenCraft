
#include "platform/gc/gc.h"
#include <gccore.h>
#include <fat.h>
#include <sys/statvfs.h>
#include <cstring>

namespace {
mutex_t s_lock = LWP_MUTEX_NULL;
unsigned int s_top = 0, s_end = 0, s_disk = 0;
const unsigned int BOUNCE = 8192;
alignas(32) unsigned char s_bounce[BOUNCE];

void dma(int dir, void* ram, unsigned int aram, unsigned int bytes) {
    AR_StartDMA(dir, (u32)ram, aram, bytes);
    while (AR_GetDMAStatus()) {}
}
bool diskIo(bool write, unsigned int sector, unsigned int n, unsigned char* p) {
    unsigned int at = s_disk + sector * 512, left = n * 512;
    if (at + left > s_end) return false;
    LWP_MutexLock(s_lock);
    while (left) {
        const unsigned int k = left < BOUNCE ? left : BOUNCE;
        if (write) { memcpy(s_bounce, p, k); DCFlushRange(s_bounce, k); dma(AR_MRAMTOARAM, s_bounce, at, k); }
        else { DCInvalidateRange(s_bounce, k); dma(AR_ARAMTOMRAM, s_bounce, at, k); memcpy(p, s_bounce, k); }
        at += k; p += k; left -= k;
    }
    LWP_MutexUnlock(s_lock);
    return true;
}
bool yes() { return true; }
bool rd(sec_t s, sec_t n, void* p) { return diskIo(false, s, n, (unsigned char*)p); }
bool wr(sec_t s, sec_t n, const void* p) { return diskIo(true, s, n, (unsigned char*)p); }
const DISC_INTERFACE s_io = { 0x4152414D, FEATURE_MEDIUM_CANREAD | FEATURE_MEDIUM_CANWRITE, yes, yes, rd, wr, yes, yes };
}

void aramRead(void* ram, unsigned int aram, unsigned int bytes) {
    LWP_MutexLock(s_lock);
    DCInvalidateRange(ram, bytes);
    dma(AR_ARAMTOMRAM, ram, aram, bytes);
    LWP_MutexUnlock(s_lock);
}
void aramWrite(const void* ram, unsigned int aram, unsigned int bytes) {
    LWP_MutexLock(s_lock);
    DCFlushRange((void*)ram, bytes);
    dma(AR_MRAMTOARAM, (void*)ram, aram, bytes);
    LWP_MutexUnlock(s_lock);
}
unsigned int aramAlloc(unsigned int bytes) {
    bytes = (bytes + 31) & ~31u;
    if (bytes > s_disk - s_top) return 0;
    const unsigned int at = s_top;
    s_top += bytes;
    return at;
}
bool aramMount(unsigned int keep) {
    LWP_MutexInit(&s_lock, false);
    AR_Init(0, 0);
    s_top = AR_GetBaseAddress();
    s_end = AR_GetInternalSize();
    s_disk = s_top + ((keep + 31) & ~31u);
    if (s_disk + (1u << 20) > s_end) { s_disk = s_end; return false; }
    return fatFormat((s_end - s_disk) / 512, [](unsigned int s, unsigned int n, const void* p) { return wr(s, n, p); }) &&
           fatMount("aram", &s_io, 0, 4, 8);
}
unsigned int aramDiskFree() {
    struct statvfs v;
    return statvfs("aram:/", &v) == 0 ? (unsigned int)(v.f_bfree * v.f_frsize) : 0;
}
