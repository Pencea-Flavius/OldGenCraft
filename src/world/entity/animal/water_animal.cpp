#include "world/entity/animal/water_animal.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"

bool WaterAnimal::canSpawn() { return level->isUnobstructed(bb); }

int WaterAnimal::getCreatureBaseType() const { return EntityTypes::BaseWaterCreature; }

void WaterAnimal::baseTick() {
    int air = airSupply;
    PathfinderMob::baseTick();
    if (isAlive() && !wasInWater) {
        --air;
        airSupply = air;
        if (airSupply == -20) {
            airSupply = 0;
            hurt(DamageSource::drown, 2);
        }
    } else {
        airSupply = TOTAL_AIR_SUPPLY;
    }
}
