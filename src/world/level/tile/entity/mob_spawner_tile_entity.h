#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_MOB_SPAWNER_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_MOB_SPAWNER_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"
#include <string>
#include <vector>

class MobSpawnerTileEntity : public TileEntity {
public:
    static const int MAX_DIST = 16;

    MobSpawnerTileEntity();

    const std::string& getEntityId() const { return entityId; }
    void setEntityId(const std::string& id);

    bool setEntityType(int mobType);

    int  getEntityType() const;

    bool isNearPlayer();
    virtual void tick();

    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);

    int spawnDelay;
    float spin, oSpin;

    static int         typeForName(const std::string& name);
    static const char* nameForType(int mobType);

private:
    void delay();

    void fillExtraData(class Entity* entity);

    std::string entityId;

    std::vector<unsigned char> spawnData;
    int minSpawnDelay;
    int maxSpawnDelay;
    int spawnCount;
};

#endif
