
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_INTERACT_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_INTERACT_GOAL_H

#include "world/entity/ai/goals/look_at_player_goal.h"

class InteractGoal : public LookAtPlayerGoal {
public:
    InteractGoal(Mob* mob, int lookAtType, float lookDistance, float probability = 0.02f)
    :   LookAtPlayerGoal(mob, lookAtType, lookDistance, probability) {
        setRequiredControlFlags(CONTROL_LOOK | CONTROL_MOVE);
    }
};

#endif
