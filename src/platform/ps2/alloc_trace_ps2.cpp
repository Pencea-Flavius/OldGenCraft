
#if ALLOC_TRACE
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <new>

extern "C" {
void* __real_malloc(size_t);
void  __real_free(void*);
void* __real_memalign(size_t, size_t);
void* __real_realloc(void*, size_t);
}

namespace {
const unsigned MAGIC = 0xA110C8EDu;
struct Hdr { void* orig; unsigned size; unsigned short site; unsigned short pad; unsigned magic; };
static_assert(sizeof(Hdr) == 16, "header keeps 16-byte alignment");

struct Site { const void* pc; unsigned live, liveN, allocs, allocBytes; };
const int NSITE = 2048;
Site s_site[NSITE];
unsigned s_unknownFrees = 0;

int siteOf(const void* pc) {
    unsigned h = ((unsigned)(size_t)pc >> 2) * 2654435761u;
    for (int i = 0; i < NSITE; i++) {
        Site& s = s_site[(h + i) & (NSITE - 1)];
        if (s.pc == pc) return (h + i) & (NSITE - 1);
        if (!s.pc) { s.pc = pc; return (h + i) & (NSITE - 1); }
    }
    return 0;
}

void* traced(size_t n, size_t align, const void* pc) {
    if (align < 16) align = 16;
    unsigned char* raw = align == 16 ? (unsigned char*)__real_malloc(n + 16)
                                     : (unsigned char*)__real_memalign(align, n + align);
    if (!raw) return 0;
    unsigned char* p = raw + (align == 16 ? 16 : align);
    Hdr* h = (Hdr*)p - 1;
    h->orig = raw; h->size = (unsigned)n; h->magic = MAGIC; h->pad = 0;
    DI();
    const int si = siteOf(pc);
    h->site = (unsigned short)si;
    Site& s = s_site[si];
    s.live += (unsigned)n; s.liveN++; s.allocs++; s.allocBytes += (unsigned)n;
    EI();
    return p;
}

bool ours(void* p) { return p && ((Hdr*)p - 1)->magic == MAGIC; }

void untrace(void* p) {
    if (!p) return;
    if (!ours(p)) { DI(); s_unknownFrees++; EI(); __real_free(p); return; }
    Hdr* h = (Hdr*)p - 1;
    DI();
    Site& s = s_site[h->site];
    s.live -= h->size; s.liveN--;
    EI();
    h->magic = 0;
    __real_free(h->orig);
}
}

extern "C" {
void* __wrap_malloc(size_t n) { return traced(n, 16, __builtin_return_address(0)); }
void* __wrap_memalign(size_t a, size_t n) { return traced(n, a, __builtin_return_address(0)); }
void* __wrap_calloc(size_t c, size_t n) {
    void* p = traced(c * n, 16, __builtin_return_address(0));
    if (p) memset(p, 0, c * n);
    return p;
}
void __wrap_free(void* p) { untrace(p); }
void* __wrap_realloc(void* p, size_t n) {
    if (p && !ours(p)) return __real_realloc(p, n);
    void* q = traced(n, 16, __builtin_return_address(0));
    if (q && p) memcpy(q, p, ((Hdr*)p - 1)->size < n ? ((Hdr*)p - 1)->size : n);
    if (q || !n) untrace(p);
    return q;
}
}

void* operator new(size_t n) { void* p = traced(n ? n : 1, 16, __builtin_return_address(0)); if (!p) abort(); return p; }
void* operator new[](size_t n) { void* p = traced(n ? n : 1, 16, __builtin_return_address(0)); if (!p) abort(); return p; }
void operator delete(void* p) noexcept { untrace(p); }
void operator delete[](void* p) noexcept { untrace(p); }
void operator delete(void* p, size_t) noexcept { untrace(p); }
void operator delete[](void* p, size_t) noexcept { untrace(p); }

void allocTraceDump() {
    static Site snap[NSITE];
    DI();
    memcpy(snap, s_site, sizeof snap);
    for (int i = 0; i < NSITE; i++) s_site[i].allocs = s_site[i].allocBytes = 0;
    EI();
    unsigned total = 0;
    for (int i = 0; i < NSITE; i++) total += snap[i].live;
    printf("[ALLOC] live total %uKB, unknown frees %u\n", total / 1024, s_unknownFrees);
    for (int pass = 0; pass < 2; pass++) {
        bool used[NSITE] = {};
        for (int k = 0; k < 15; k++) {
            int best = -1;
            for (int i = 0; i < NSITE; i++) {
                if (used[i] || !snap[i].pc) continue;
                const unsigned v = pass ? snap[i].allocBytes : snap[i].live;
                const unsigned b = best < 0 ? 0 : (pass ? snap[best].allocBytes : snap[best].live);
                if (v > b) best = i;
            }
            if (best < 0) break;
            used[best] = true;
            const Site& s = snap[best];
            printf("[ALLOC] %s %08x live=%uKB n=%u allocs=%u allocKB=%u\n", pass ? "churn" : "live ",
                   (unsigned)(size_t)s.pc, s.live / 1024, s.liveN, s.allocs, s.allocBytes / 1024);
        }
    }
}
#endif
