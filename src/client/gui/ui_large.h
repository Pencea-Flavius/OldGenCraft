
#pragma once
#include "platform/platform.h"

#if defined(PLATFORM_TV)
extern bool g_guiLarge;
extern bool g_uiBig;
extern bool g_uiBigNow;
void guiLargeUpdate();
void guiLargeDraw(bool on);
float guiScaleNow();
float guiLargeScale();
#define UI_BIG g_uiBig
extern bool g_menuBig;
#define MENU_BIG g_menuBig
#define MENU_BIG_NOW (guiScaleNow() > 1.0f)
struct MenuBig { explicit MenuBig(bool on = true); ~MenuBig(); bool was; };

#define UI_DIM(name, ...) static const struct name##_dim { operator float() const { return (float)(__VA_ARGS__); } } name{}
#define LARGE_GRIDS(name, ...) static const LceGrid name[] = { __VA_ARGS__ }
#define LARGE(w, h, grids) large(w, h, grids)
#else
#define UI_BIG false
#define MENU_BIG false
#define MENU_BIG_NOW false
struct MenuBig { explicit MenuBig(bool = true) {} ~MenuBig() {} };
#define UI_DIM(name, ...) static const float name = __VA_ARGS__
#define LARGE_GRIDS(name, ...) static_assert(true, "")
#define LARGE(w, h, grids) ((void)0)
inline void guiLargeUpdate() {}
inline void guiLargeDraw(bool) {}
#endif
