
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_OCELOT_SIT_ON_TILE_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_OCELOT_SIT_ON_TILE_GOAL_H

#include "world/entity/ai/goal.h"

class Ozelot;
class Level;

class OcelotSitOnTileGoal : public Goal {
public:
    static const int GIVE_UP_TICKS = 3 * 20;
    static const int SIT_TICKS = 60 * 20;
    static const int SEARCH_RANGE = 8;

    OcelotSitOnTileGoal(Ozelot* ocelot, float speed);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
    static bool isValidTarget(Level* level, int x, int y, int z);
private:
    bool findNearestTile();
    Ozelot* ocelot;
    float speed;
    int _tick, tryTicks, maxTicks;
    int tileX, tileY, tileZ;
};

#endif
