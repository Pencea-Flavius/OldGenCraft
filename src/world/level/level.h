
#ifndef MCPSP_WORLD_LEVEL_LEVEL_H
#define MCPSP_WORLD_LEVEL_LEVEL_H

#include "net/net_game.h"
#include <vector>
#include "world/phys/aabb.h"
#include "world/level/local_players.h"
#include "world/level/world.h"
#include "world/level/saveddata/saved_data_storage.h"
#include <string>

struct World;
class Entity;
class TileEntity;
class Material;
class LocalPlayer;
class Path;

typedef std::vector<Entity*> EntityList;

#include "world/entity/ai/village/village_siege.h"

class Level {
public:
    World* w;
    EntityList entities;
    std::vector<TileEntity*> tileEntities;

    std::vector<TileEntity*> farTileEntities;

    TileEntity* tickingTileEntity = 0;
    std::vector<AABB> boxes;

    Entity* chunkEntityHead[WORLD_CHUNKS_X * WORLD_CHUNKS_Z];

    LocalPlayer* player;
    LocalPlayer* players[MAX_PLAYERS] = {};
    int playerCount = 0;

    int localCount() const;

    void seatPlayer(int slot, LocalPlayer* p) {
        players[slot] = p;
        playerCount = 0;
        for (int i = 0; i < MAX_PLAYERS; i++) if (players[i]) playerCount = i + 1;
        if (!isLocalPlayer(player)) player = players[0];
    }

#if MAX_LOCAL_PLAYERS > 1
    void setCurrentPlayer(int slot);
    void forgetPlayerState();
#else
    void setCurrentPlayer(int) {}
    void forgetPlayerState() {}
#endif
    int  currentPlayerIdx() const { for (int i = 1; i < playerCount; i++) if (players[i] == player) return i; return 0; }
    bool isLocalPlayer(const void* e) const { for (int i = 0; i < playerCount; i++) if ((const void*)players[i] == e) return true; return false; }

    const char* currentPlayerName() const { return currentPlayerIdx() ? "Player2" : "Player"; }

    inline LocalPlayer* nearestPlayer(float x, float y, float z) const;
    bool isClientSide;

    int spawnX, spawnY, spawnZ;
    void setSpawnPos(int x, int y, int z) { spawnX = x; spawnY = y; spawnZ = z; }

    bool hasStronghold = false;
    int  xStronghold = 0, yStronghold = 0, zStronghold = 0;
    bool hasStrongholdEndPortal = false;
    int  xStrongholdEndPortal = 0, zStrongholdEndPortal = 0;

    void validateSpawn();

    explicit Level(World* world);

    int   getTile(int x, int y, int z) const;
    int   getData(int x, int y, int z) const;

    void  setTile(int x, int y, int z, int id);
    int   getRawBrightness(int x, int y, int z) const;
    float getBrightness(int x, int y, int z) const;
    bool  hasChunksAt(int x0, int y0, int z0, int x1, int y1, int z1) const;

    bool  isLoadedAt(float x, float z) const;

    bool  canTickAt(float x, float z) const;
    bool  inCensusArea(const Entity* e) const;

    void  removeEntityNow(Entity* e);
    bool  isSolidBlockingTile(int x, int y, int z) const;
    bool  isSolidTile(int x, int y, int z) const;

    std::vector<AABB>& getCubes(Entity* except, const AABB& box);

    void getEntities(Entity* except, const AABB& box, EntityList& out) const;

    int getEntitiesOfType(int entityType, const AABB& box, EntityList& out) const;
    int getEntitiesOfClass(int baseType, const AABB& box, EntityList& out) const;

    enum { ANY_MOB = -2 };
    Entity* getClosestEntityOfClass(int entityType, const AABB& box, Entity* source) const;

    LocalPlayer* getNearestPlayer(Entity* from, float maxDist) const;

    LocalPlayer* getNearestAttackablePlayer(Entity* from, float maxDist) const;

    bool isDay() const;

    void addMirror(Entity* e) { entities.push_back(e); linkEntity(e); }
    void linkEntity(Entity* e);
    void unlinkEntity(Entity* e);
    void relinkIfMoved(Entity* e);

    bool isUnobstructed(const AABB& box) const;

    bool findPath(Path* path, Entity* from, Entity* to, float maxDist, bool openDoors, bool avoidWater);
    bool findPath(Path* path, Entity* from, int x, int y, int z, float maxDist, bool openDoors, bool avoidWater);

    bool pathOnHold(Entity* e) const;

    void addEntity(Entity* e);
    void tickEntities();

    int  countInstanceOfBaseType(int baseType, bool excludeSpawner = false) const;

    int  countSpawnerMobs() const;

    int  countInstanceOfType(int entityType, bool excludeSpawner = false) const;

    enum SpawnAttempt { SPAWN_EGG, SPAWN_BREED, SPAWN_SPAWNER };
    bool canCreateMore(int mobType, SpawnAttempt how, int* why = 0) const;

    Entity* getNearestPlayer(float x, float y, float z, float maxDist) const;
    Entity* getEntity(int id) const;
    int  getDifficulty() const;
    int  getTopSolidBlock(int x, int z) const;
    bool isTopSolidBlocking(int x, int y, int z) const { return ::isTopSolidBlocking(w, x, y, z); }
    void removeAllEntities();

    SavedDataStorage savedDataStorage;

    class Villages* getVillages();

    void tickVillages();

    VillageSiege villageSiege;
    MapItemSavedData* getSavedData(const std::string& id) { return savedDataStorage.get(id); }
    void setSavedData(const std::string& id, MapItemSavedData* data) { savedDataStorage.set(id, data); }
    int getAuxValueForMap(PlayerUID xuid, int dimension, int centreXC, int centreZC, int scale) {
        return savedDataStorage.getAuxValueForMap(xuid, dimension, centreXC, centreZC, scale);
    }

    struct TileCrack { int id, x, y, z, progress; };
    enum { MAX_TILE_CRACKS = 16 };
    TileCrack tileCracks[MAX_TILE_CRACKS];
    void destroyTileProgress(int id, int x, int y, int z, int progress);

    TileEntity* getTileEntity(int x, int y, int z);
    void setTileEntity(int x, int y, int z, TileEntity* te);
    void tickTileEntities();
    void removeTileEntity(int x, int y, int z);

    TileEntity* findTileEntity(int x, int y, int z);
    void removeAllTileEntities();

    bool containsAnyLiquid(const AABB& box) const;
    bool containsLiquid(const AABB& box, const Material& material) const;
    bool containsFireTile(const AABB& box) const;

    bool isInWater(Entity*, const AABB& box) const;
    bool isInLava(const AABB& box) const;

    void playSound(Entity* e, const char* name, float volume, float pitch) const;
    void playSound(float x, float y, float z, const char* name, float volume, float pitch,
                   float clipDist = 16.0f) const;

    void tickCaveMood();
    float caveMood;

    void playStepSound(Entity*, int x, int y, int z, int tileId) const;

    void playLandSound(Entity*, int x, int y, int z, int tileId) const;

    void handleFallOn(int x, int y, int z, Entity* e, float dist) const;
};

extern Level g_level;

inline int Level::localCount() const { return g_netHost ? 1 : playerCount; }

#endif
