
#ifndef MCPSP_WORLD_STORAGE_CHUNK_STORAGE_H
#define MCPSP_WORLD_STORAGE_CHUNK_STORAGE_H

#include <string>

struct World;
struct LevelChunk;

struct ChunkEntityHooks {
    int  (*write)(World* w, int cx, int cz, unsigned char* out, int cap, bool trim);
    bool (*has)(World* w, int cx, int cz);
    void (*drop)(World* w, int cx, int cz);
    void (*spawn)(World* w, int cx, int cz, const unsigned char* tail, int len);

    void (*leaving)(World* w, int cx, int cz);

    int  (*tiles)(World* w, int cx, int cz, unsigned char* out, int cap);
};
extern ChunkEntityHooks g_chunkEntityHooks;

void chunkDropPendingTail(LevelChunk* lc);

bool chunkStorageNeedsWrite(World* w, const LevelChunk* lc);

void chunkStorageInit(const char* absDir);
void chunkStorageShutdown();

void chunkStorageDropOpenFiles();

bool chunkStorageHasSave(const char* absDir);

bool chunkStorageUnreachable();

bool chunkStorageLoad(World* w, int cx, int cz, bool* outPopulated = 0, bool* outLitOre = 0);
void chunkStorageScheduleLitOre(World* w, int cx, int cz);
extern unsigned int g_chunkCrcFails;

bool chunkStorageSave(World* w, int cx, int cz);

int chunkStorageRecord(World* w, int cx, int cz, unsigned char* out, int cap);

void chunkStorageSaveAsync(World* w, int cx, int cz);

bool chunkStorageCanQueue();

void chunkStorageMany(bool on);

void chunkStorageWriteToSave(bool on);

std::string chunkScratchDir(const std::string& dimDir);

bool chunkStorageCommitScratch(const char* dimDir);
#if defined(PLATFORM_PC)

bool chunkStorageSyncScratch(const char* dimDir);
#endif

void chunkStorageDiscardScratch(const char* dimDir);

int chunkRleEncode(const unsigned char* in, int n, unsigned char* out);
int chunkRleDecode(const unsigned char* in, int inLen, unsigned char* out, int outCap);

#endif
