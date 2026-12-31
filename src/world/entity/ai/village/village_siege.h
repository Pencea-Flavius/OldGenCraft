
#ifndef MCPSP_WORLD_ENTITY_AI_VILLAGE_VILLAGE_SIEGE_H
#define MCPSP_WORLD_ENTITY_AI_VILLAGE_VILLAGE_SIEGE_H

#include <memory>

class Level;
class Village;
class LocalPlayer;

class VillageSiege {
public:
    explicit VillageSiege(Level* level = 0) : level(level) {}
    void tick();

private:
    bool tryToSetupSiege();
    bool tryToSetupSiege(LocalPlayer* player);
    bool trySpawn();
    bool findRandomSpawnPos(int x, int y, int z, int* ox, int* oy, int* oz);

    enum { SIEGE_NOT_INITED = -1, SIEGE_CAN_ACTIVATE = 0, SIEGE_TONIGHT = 1, SIEGE_DONE = 2 };

    Level* level;
    bool hasSetupSiege = false;
    int  siegeState = SIEGE_NOT_INITED;
    int  siegeCount = 0;
    int  nextSpawnTime = 0;
    std::weak_ptr<Village> village;
    int  spawnX = 0, spawnY = 0, spawnZ = 0;
};

#endif
