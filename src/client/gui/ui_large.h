
#pragma once
#include "platform/platform.h"

#if defined(PLATFORM_TV)
extern bool g_guiLarge;
extern bool g_uiBig;
extern bool g_uiBigNow;
void guiLargeUpdate();
void guiLargeDraw(bool on);
float guiLargeScale();
#define UI_BIG g_uiBig

#define UI_DIM(name, ...) static const struct name##_dim { operator float() const { return (float)(__VA_ARGS__); } } name{}
#define LARGE_GRIDS(name, ...) static const LceGrid name[] = { __VA_ARGS__ }
#define LARGE(w, h, grids) large(w, h, grids)
#else
#define UI_BIG false
#define UI_DIM(name, ...) static const float name = __VA_ARGS__
#define LARGE_GRIDS(name, ...) static_assert(true, "")
#define LARGE(w, h, grids) ((void)0)
inline void guiLargeUpdate() {}
inline void guiLargeDraw(bool) {}
#endif
