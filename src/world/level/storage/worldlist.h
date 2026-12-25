
#ifndef MCPSP_WORLD_WORLDLIST_H
#define MCPSP_WORLD_WORLDLIST_H

#include "world/level/game_options.h"

#define MCPSP_MAX_WORLDS 64

struct WorldList {
    char names[MCPSP_MAX_WORLDS][64];
    char displayNames[MCPSP_MAX_WORLDS][64];
    char dates[MCPSP_MAX_WORLDS][64];
    int gameModes[MCPSP_MAX_WORLDS];
    long long seeds[MCPSP_MAX_WORLDS];
    int worldTypes[MCPSP_MAX_WORLDS];
    int mapFeatures[MCPSP_MAX_WORLDS];
    int bonusChest[MCPSP_MAX_WORLDS];
    int hostOptions[MCPSP_MAX_WORLDS];
    int gameRules[MCPSP_MAX_WORLDS];
    int count;
};

long long worldSeedFromString(const char* str);

void worldListScan(WorldList* out);

bool worldListCreate(WorldList* list, const char* inName, char* outName, int gamemode, long long seed,
                     int worldType, bool mapFeatures = true, bool bonusChest = false,
                     int hostOptions = HOST_OPTIONS_DEFAULT, int gameRules = GAME_RULES_DEFAULT);

bool worldListSetOptions(WorldList* list, int index, int hostOptions, int gameRules);

bool worldListDelete(WorldList* list, int index);

bool worldListResetDimension(WorldList* list, int index, int dim);

bool worldListSetGameMode(WorldList* list, int index, int gamemode);

bool worldListCommit(WorldList* list, int index);

bool worldListSetSeed(WorldList* list, int index, long long seed);

bool worldListRename(WorldList* list, int index, const char* name);

#endif
