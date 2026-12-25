
#ifndef MCPSP_LEVELGEN_HELL_GEN_H
#define MCPSP_LEVELGEN_HELL_GEN_H

struct World;

void hellGenInit(long long seed);
void hellGenFree();

void chunkGenerateHell(World* w, int cx, int cz);

bool hellPostProcessPhase(World* w, int cx, int cz, int phase);

void hellFlatGenInit(long long seed);
void chunkGenerateHellFlat(World* w, int cx, int cz);
bool hellFlatPostProcessPhase(World* w, int cx, int cz, int phase);

void hellAfterLight(World* w);

namespace structure { struct MobSpawnerData; }
bool hellFortressMobs(int x, int y, int z, const structure::MobSpawnerData** list, int* n);

#endif
