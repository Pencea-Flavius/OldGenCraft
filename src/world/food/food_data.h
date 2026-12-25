
#ifndef MCPSP_WORLD_FOOD_FOOD_DATA_H
#define MCPSP_WORLD_FOOD_FOOD_DATA_H

class Player;
class CompoundTag;

class FoodData {
public:
    FoodData();

    void  eat(int food, float saturationModifier);
    void  tick(Player* player);
    void  readAdditionalSaveData(CompoundTag* entityTag);
    void  addAdditonalSaveData(CompoundTag* entityTag);
    int   getFoodLevel() const { return foodLevel; }
    int   getLastFoodLevel() const { return lastFoodLevel; }
    bool  needsFood() const;
    void  addExhaustion(float amount);
    float getExhaustionLevel() const { return exhaustionLevel; }
    float getSaturationLevel() const { return saturationLevel; }
    void  setFoodLevel(int food) { foodLevel = food; }
    void  setSaturation(float saturation) { saturationLevel = saturation; }
    void  setExhaustion(float exhaustion) { exhaustionLevel = exhaustion; }

private:
    int   foodLevel;
    float saturationLevel;
    float exhaustionLevel;
    int   tickTimer;
    int   lastFoodLevel;
};

#endif
