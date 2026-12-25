#include "world/entity/animal/snow_man.h"
#include "world/entity/entity_types.h"
#include "world/entity/ai/goals/arrow_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/nearest_type_target_goal.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/weather.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile.h"
#include "world/level/pathfinder/path_navigation.h"
#include <math.h>

SnowMan::SnowMan(Level* level) : Golem(level) {
    health = getMaxHealth();
    entityRendererId = ER_SNOWMAN_RENDERER;
    setSize(0.4f, 1.8f);
    heightOffset = 0.0f;

    getNavigation()->setAvoidWater(true);
    goalSelector.addGoal(1, new ArrowAttackGoal(this, 0.25f, ArrowAttackGoal::ATTACK_SNOWBALL, 20 * 1));
    goalSelector.addGoal(2, new RandomStrollGoal(this, 0.2f));
    goalSelector.addGoal(3, new LookAtPlayerGoal(this, 6));
    goalSelector.addGoal(4, new RandomLookAroundGoal(this));

    goalSelector2.addGoal(1, new NearestTypeTargetGoal(this, NearestTypeTargetGoal::TARGET_MONSTER, 16, 0, true));
}

int SnowMan::getEntityTypeId() const { return EntityTypes::IdSnowMan; }

void SnowMan::aiStep() {
    Golem::aiStep();
    World* w = level->w;

    if (isInWaterOrRain()) hurt(DamageSource::drown, 1);

    {
        int xx = (int)floorf(x);
        int zz = (int)floorf(z);
        if (weatherBiomeTemperature(w, xx, zz) > 1) hurt(DamageSource::onFire, 1);
    }

    for (int i = 0; i < 4; i++) {
        int xx = (int)floorf(x + (i % 2 * 2 - 1) * 0.25f);
        int yy = (int)floorf(y);
        int zz = (int)floorf(z + ((i / 2) % 2 * 2 - 1) * 0.25f);
        if (level->getTile(xx, yy, zz) == 0) {
            if (weatherBiomeTemperature(w, xx, zz) < 0.8f) {

                if (Tile::tiles[BLOCK_TOPSNOW]->mayPlace(w, xx, yy, zz, F_TOP))
                    worldSetTileUpdate(w, xx, yy, zz, BLOCK_TOPSNOW, 0);
            }
        }
    }
}

int SnowMan::getDeathLoot() { return ITEM_SNOWBALL; }

void SnowMan::dropDeathLoot(bool, int) {

    int count = sharedRandom.nextInt(16);
    for (int i = 0; i < count; i++) spawnAtLocation(ITEM_SNOWBALL, 1);
}
