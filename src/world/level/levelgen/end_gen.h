
#ifndef MCPSP_LEVELGEN_END_GEN_H
#define MCPSP_LEVELGEN_END_GEN_H

struct World;

void endGenInit(long long seed);
void endGenFree();

void chunkGenerateEnd(World* w, int cx, int cz);

bool endPostProcessPhase(World* w, int cx, int cz, int phase);

#endif
