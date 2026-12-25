
#include "world/level/game_options.h"
#include "world/food/food_data.h"
#include "world/food/food_constants.h"
#include "world/entity/player.h"
#include "world/level/level.h"
#include "world/difficulty.h"
#include "nbt/compound_tag.h"

FoodData::FoodData() {
    exhaustionLevel = 0;
    tickTimer = 0;
    this->foodLevel = FoodConstants::MAX_FOOD;
    this->lastFoodLevel = FoodConstants::MAX_FOOD;
    this->saturationLevel = FoodConstants::START_SATURATION;
}

void FoodData::eat(int food, float saturationModifier) {
    foodLevel = food + foodLevel < FoodConstants::MAX_FOOD ? food + foodLevel : FoodConstants::MAX_FOOD;
    float s = saturationLevel + (float)food * saturationModifier * 2.0f;
    saturationLevel = s < (float)foodLevel ? s : (float)foodLevel;
}

void FoodData::tick(Player* player) {
    int difficulty = player->level->getDifficulty();

    lastFoodLevel = foodLevel;

    if (exhaustionLevel > FoodConstants::EXHAUSTION_DROP) {
        exhaustionLevel -= FoodConstants::EXHAUSTION_DROP;

        if (saturationLevel > 0) {
            saturationLevel = saturationLevel - 1 > 0.0f ? saturationLevel - 1 : 0.0f;
        } else if (difficulty > Difficulty::PEACEFUL) {
            foodLevel = foodLevel - 1 > 0 ? foodLevel - 1 : 0;
        }
    }

    const bool regen = gameRule(RULE_NATURAL_REGEN);
    if (player->isAllowedToIgnoreExhaustion()) {
        if (regen && foodLevel > 0 && player->isHurt()) {
            tickTimer++;
            if (tickTimer >= FoodConstants::HEALTH_TICK_COUNT) {
                player->heal(1);
                --foodLevel;
                tickTimer = 0;
            }
        }
    } else if (regen && foodLevel >= FoodConstants::HEAL_LEVEL && player->isHurt()) {
        tickTimer++;
        if (tickTimer >= FoodConstants::HEALTH_TICK_COUNT) {
            player->heal(1);
            tickTimer = 0;
        }
    } else if (foodLevel <= FoodConstants::STARVE_LEVEL) {
        tickTimer++;
        if (tickTimer >= FoodConstants::HEALTH_TICK_COUNT) {
            if (player->health > 10 || difficulty >= Difficulty::HARD ||
                (player->health > 1 && difficulty >= Difficulty::NORMAL)) {
                player->hurt(DamageSource::starve, 1);
            }
            tickTimer = 0;
        }
    } else {
        tickTimer = 0;
    }
}

void FoodData::readAdditionalSaveData(CompoundTag* entityTag) {
    if (entityTag->contains("foodLevel")) {
        foodLevel = entityTag->getInt("foodLevel");
        tickTimer = entityTag->getInt("foodTickTimer");
        saturationLevel = entityTag->getFloat("foodSaturationLevel");
        exhaustionLevel = entityTag->getFloat("foodExhaustionLevel");
    }
}

void FoodData::addAdditonalSaveData(CompoundTag* entityTag) {
    entityTag->putInt("foodLevel", foodLevel);
    entityTag->putInt("foodTickTimer", tickTimer);
    entityTag->putFloat("foodSaturationLevel", saturationLevel);
    entityTag->putFloat("foodExhaustionLevel", exhaustionLevel);
}

bool FoodData::needsFood() const {
    return foodLevel < FoodConstants::MAX_FOOD;
}

void FoodData::addExhaustion(float amount) {
    float e = exhaustionLevel + amount;
    exhaustionLevel = e < FoodConstants::MAX_SATURATION * 2 ? e : FoodConstants::MAX_SATURATION * 2;
}
