
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_OPEN_DOOR_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_OPEN_DOOR_GOAL_H

#include "world/entity/ai/goals/door_interact_goal.h"

class OpenDoorGoal : public DoorInteractGoal {
public:
    OpenDoorGoal(Mob* mob, bool closeDoorAfter) : DoorInteractGoal(mob), closeDoor(closeDoorAfter) {}
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
private:
    bool closeDoor;
    int  forgetTime = 0;
};

#endif
