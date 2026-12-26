#ifndef MCPSP_CLIENT_RENDERER_LEVEL_REDSTONE_DYNAMIC_H
#define MCPSP_CLIENT_RENDERER_LEVEL_REDSTONE_DYNAMIC_H

struct World;
struct ChunkMesh;

void redstoneDynamicDraw(World* w, const ChunkMesh* const* vis, int nVis);

void redstoneDynamicFree();

#endif
