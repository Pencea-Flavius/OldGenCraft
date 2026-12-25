
#ifndef MCPSP_LEVELGEN_WORLD_GEN_H
#define MCPSP_LEVELGEN_WORLD_GEN_H

struct World;

void worldGenInit(long long seed);
void worldGenFree();

long long worldGenFindSeed(void (*progress)(int tries));

void worldGenerateWindow(World* w);

void chunkGenerateTerrain(World* w, int cx, int cz);

bool chunkPostProcessPhase(World* w, int cx, int cz, int phase);

void flatGenInit(long long seed);
void chunkGenerateFlatStructures(World* w, int cx, int cz);
bool flatPostProcessPhase(World* w, int cx, int cz, int phase);

bool structuresStronghold(int* chunkX, int* chunkZ);
bool structuresStrongholdEndPortal(int* x, int* z);

void worldGenAfterLight(World* w);

#endif
