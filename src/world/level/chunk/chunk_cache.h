
#ifndef MCPSP_WORLD_CHUNK_CACHE_H
#define MCPSP_WORLD_CHUNK_CACHE_H

struct World;

void worldGetChunk(World* w, int cx, int cz);

void worldEnsureArea(World* w, int cx, int cz, int r);

void worldPregenerate(World* w, int progressMax);

int worldStream(World* w, float px, float pz, int budgetMs, const float* other = 0, int others = 1);
#if MAX_LOCAL_PLAYERS > 1

void worldSetTwoWay(World* w, bool two, float px, float pz);
#endif

int worldLoadRadius(const World* w);

bool worldStreamBusy();
bool worldGenBusy();
bool worldStreamComing();

bool worldArrivalTouches(int cx, int cz);

bool worldDropChunk(World* w, int cx, int cz);

void worldSaveResident(World* w);

void worldGenWorkerStart(World* w);
void worldGenWorkerStop();

extern unsigned int g_streamIn, g_streamOut;

void worldQueueGenWrite(int x, int y, int z, unsigned char id, unsigned char data);

void worldGenWritesReset();
int  worldGenWritesBytes();
int  worldGenWritesExport(void* out);
void worldGenWritesImport(const void* in, int n);

#endif
