
#ifndef MCPSP_CIRCLE_PAD_PRO_H
#define MCPSP_CIRCLE_PAD_PRO_H
#include <3ds.h>
const u32 CPP_THERE = 1u << 31;
void cppSet(bool on);
u32 cppRead(circlePosition* stick);
#endif
