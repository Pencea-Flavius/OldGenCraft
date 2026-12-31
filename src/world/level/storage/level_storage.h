
#ifndef MCPSP_WORLD_STORAGE_LEVEL_STORAGE_H
#define MCPSP_WORLD_STORAGE_LEVEL_STORAGE_H

#include "world/level/levelgen/level_source.h"

struct World;
class CompoundTag;

class LocalPlayer;

namespace LevelStorage {

bool hasSave(const char* absDir);

bool save(World* w, const char* absDir, long long seed, int gameType, const char* levelName,
          bool fullSave = false, bool commit = true);

void discardUnsaved(const char* absDir);
#if defined(PLATFORM_PC)
bool saveCutShort(const char* absDir);
#endif

bool load(World* w, const char* absDir, long long* outSeed, int* outGameType);

bool loadDimension(World* w, const char* absDir);

enum GuestLoad { GUEST_NEW, GUEST_HERE, GUEST_ELSEWHERE };
GuestLoad guestLoad(LocalPlayer* p);
int guestDimension();
void guestKeep(LocalPlayer* p);
void guestForget();

void applyLoadedHotbar();

bool loadedValidPlayerPos();

bool loadedPlayerData();

bool loadedMovedFromNether();

bool resetDimensionPlayerPositions(const char* absDir, int dim);

bool readInfo(const char* absDir, char* nameOut, int nameCap, int* outGameType, long long* outSeed);

void setActiveWorld(const char* absDir, long long seed, int gameType, const char* levelName,
                    int worldType = WORLD_TYPE_OLD, bool mapFeatures = true, bool bonusChest = false);
const char* getActiveDir();
long long getActiveSeed();
int getActiveGameType();
void setActiveGameType(int gameType);
int getActiveWorldType();

bool getActiveMapFeatures();

bool getActiveBonusChest();
const char* getActiveName();

CompoundTag* readDataFile(const char* absDir, const char* id);
bool writeDataFile(const char* absDir, const char* id, CompoundTag* root);
bool dataFileExists(const char* absDir, const char* id);
void deleteDataFile(const char* absDir, const char* id);

bool readRawFile(const char* absDir, const char* name, void* out, int size);
bool writeRawFile(const char* absDir, const char* name, const void* data, int size);

enum { WORLD_BORDER_BY_TYPE = -1, WORLD_BORDER_OCEAN = 0, WORLD_BORDER_SUPERFLAT = 1, WORLD_BORDER_VOID = 2 };
int getActiveBorder();

}

#endif
