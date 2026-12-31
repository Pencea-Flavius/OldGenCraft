
#ifndef MCPSP_WORLD_STORAGE_CHUNK_ENTITIES_H
#define MCPSP_WORLD_STORAGE_CHUNK_ENTITIES_H

void chunkEntitiesInstall();

struct World;

void chunkEntitiesSpawn(World* w, int cx, int cz, const unsigned char* tail, int len, bool protect);

enum { CENSUS_COW, CENSUS_SHEEP, CENSUS_PIG, CENSUS_CHICKEN, CENSUS_WOLF,
       CENSUS_MOOSHROOM, CENSUS_SQUID, CENSUS_KINDS };
class CompoundTag;
void entityTagShift(CompoundTag* t, int dx);

int  censusKindOf(int entityTypeId);
void censusForget(int n);
int  censusStored(int kind);
void censusReset();
int  censusBytes();
void censusExport(void* out);
void censusImport(const void* in);

#endif
