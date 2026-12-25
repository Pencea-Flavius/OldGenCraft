
#ifndef MCPSP_WORLD_FOOD_FOOD_CONSTANTS_H
#define MCPSP_WORLD_FOOD_FOOD_CONSTANTS_H

namespace FoodConstants {
    const int   MAX_FOOD         = 20;
    const float MAX_SATURATION   = (float)MAX_FOOD;
    const float START_SATURATION = MAX_SATURATION / 4.0f;
    const float SATURATION_FLOOR = MAX_SATURATION / 8.0f;

    const float EXHAUSTION_DROP = 4.0f;

    const int HEALTH_TICK_COUNT = 80;

    const int HEAL_LEVEL   = 18;
    const int STARVE_LEVEL = 0;

    const float FOOD_SATURATION_POOR         = .1f;
    const float FOOD_SATURATION_LOW          = .3f;
    const float FOOD_SATURATION_NORMAL       = .6f;
    const float FOOD_SATURATION_GOOD         = .8f;
    const float FOOD_SATURATION_MAX          = 1.0f;
    const float FOOD_SATURATION_SUPERNATURAL = 1.2f;

    const float EXHAUSTION_JUMP        = .2f;
    const float EXHAUSTION_SPRINT_JUMP = EXHAUSTION_JUMP * 4;
    const float EXHAUSTION_MINE        = .025f;
    const float EXHAUSTION_ATTACK      = .3f;
    const float EXHAUSTION_DAMAGE      = .1f;
    const float EXHAUSTION_WALK        = .010f;
    const float EXHAUSTION_SPRINT      = EXHAUSTION_WALK * 10;
    const float EXHAUSTION_SWIM        = .015f;
}

#endif
