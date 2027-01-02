
#ifndef MCPSP_WORLD_LEVEL_DIMENSION_H
#define MCPSP_WORLD_LEVEL_DIMENSION_H

#include "world/level/local_players.h"
#include <stdio.h>

enum { DIM_OVERWORLD = 0, DIM_NETHER = -1, DIM_END = 1 };

static const int DIM_ALL[3] = { DIM_OVERWORLD, DIM_NETHER, DIM_END };

inline int g_dimension = DIM_OVERWORLD;

static const int HELL_SCALE = 3;

static const int END_LEVEL_WIDTH = 18;

#if MAX_LOCAL_PLAYERS > 1
inline bool g_dimSplit = false;
#else
static const bool g_dimSplit = false;
#endif
static const int DIM_NETHER_X = 1024, DIM_END_X = -1024;

bool dimAllUp();
inline int g_dimLive = 0;
static inline bool dimIsLive(int dim) { return g_dimSplit ? (g_dimLive >> (dim + 1)) & 1 : dim == g_dimension; }
static inline int dimShiftX(int dim) {
    return !g_dimSplit || dim == DIM_OVERWORLD ? 0 : dim == DIM_NETHER ? DIM_NETHER_X : DIM_END_X;
}
static inline int dimAtX(int x) {
    if (__builtin_expect(!g_dimSplit, 1)) return g_dimension;
    return x < -720 ? DIM_END : x < 720 ? DIM_OVERWORLD : DIM_NETHER;
}
static inline bool dimHasCeilingAt(int x) { return dimAtX(x) != DIM_OVERWORLD; }

void dimensionSet(int dim);
static inline void dimensionAt(float x) { if (g_dimSplit) dimensionSet(dimAtX((int)x)); }
struct DimScope {
    int was;
    DimScope() : was(g_dimension) {}
    explicit DimScope(float x) : was(g_dimension) { dimensionAt(x); }
    ~DimScope() { if (g_dimSplit) dimensionSet(was); }
};

void dimensionLook(int dim);
static inline bool dimIsNether() { return g_dimension == DIM_NETHER; }
static inline bool dimIsEnd()    { return g_dimension == DIM_END; }

static inline bool dimIsNatural() { return g_dimension == DIM_OVERWORLD; }

static inline bool dimHasCeiling() { return g_dimension != DIM_OVERWORLD; }

static inline bool dimUltraWarm() { return g_dimension == DIM_NETHER; }

inline void dimensionChunkDir(char* out, int cap, const char* worldDir, int dim) {
    if (dim == DIM_NETHER)   snprintf(out, cap, "%s/DIM-1", worldDir);
    else if (dim == DIM_END) snprintf(out, cap, "%s/DIM1", worldDir);
    else                     snprintf(out, cap, "%s", worldDir);
}

void dimensionApply(int dim);

#endif
