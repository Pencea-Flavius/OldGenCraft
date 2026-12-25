
#ifndef MCPSP_PLATFORM_DCACHE_H
#define MCPSP_PLATFORM_DCACHE_H

#include <stddef.h>

#ifdef __psp__
#include <pspkernel.h>

static inline void dcacheFlush(const void* p, size_t bytes) {
    unsigned int a = (unsigned int)p & ~63u;
    unsigned int e = ((unsigned int)p + (unsigned int)bytes + 63u) & ~63u;
    sceKernelDcacheWritebackRange((void*)a, e - a);
}
#elif defined(RENDER_GL)

void renderGlPixelsWritten(const void* p, size_t bytes);
static inline void dcacheFlush(const void* p, size_t bytes) { renderGlPixelsWritten(p, bytes); }
#elif defined(PLATFORM_PS2)

void renderPs2PixelsWritten(const void* p, size_t bytes);
static inline void dcacheFlush(const void* p, size_t bytes) { renderPs2PixelsWritten(p, bytes); }
#elif defined(PLATFORM_WII)

void renderGxPixelsWritten(const void* p, size_t bytes);
static inline void dcacheFlush(const void* p, size_t bytes) { renderGxPixelsWritten(p, bytes); }
#elif defined(PLATFORM_3DS)

void renderC3dPixelsWritten(const void* p, size_t bytes);
static inline void dcacheFlush(const void* p, size_t bytes) { renderC3dPixelsWritten(p, bytes); }
#else

static inline void dcacheFlush(const void*, size_t) {}
#endif

#endif
