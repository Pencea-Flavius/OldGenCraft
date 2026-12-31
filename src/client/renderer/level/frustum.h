#pragma once
#include "world/level/world.h"

void worldSetFrustumCamera(float, float, float, float, float, float,
                           float, float, float, float, float);
bool sectionVisible(const ChunkMesh* c, const ChunkSection* s);
bool columnVisible(const ChunkMesh* c);
extern float g_frustumEye[3];

bool boxInFrustum(float x0, float y0, float z0, float x1, float y1, float z1);
float dist3D_sq(float camX, float camY, float camZ,
                const ChunkMesh* c, float cy0, float cy1);

bool leafOpaqueBand(const ChunkMesh* c, int y0, int y1,
                    float camX, float camY, float camZ, bool fancyGraphics);

bool leafCullBand(const ChunkMesh* c, int y0, int y1,
                  float camX, float camY, float camZ, bool fancyGraphics);
