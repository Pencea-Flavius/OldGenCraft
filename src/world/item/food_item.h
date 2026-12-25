#ifndef MCPSP_WORLD_ITEM_FOOD_ITEM_H
#define MCPSP_WORLD_ITEM_FOOD_ITEM_H

#include "world/item/item.h"

class FoodItem : public Item {
public:

    static const int EAT_TICKS = 32;

    FoodItem(short id, int nutrition, bool isMeat, int icon, float saturationModifier = .6f)
        : Item(id), nutrition(nutrition), icon(icon), meat(isMeat), saturationModifier(saturationModifier) {}
    virtual bool isFood() const { return true; }
    virtual int  getIcon(short data) const { return icon; }

    virtual void use(ItemInstance* item, Player* player, World* world);
    virtual int  getMaxUseDuration() const { return EAT_TICKS; }
    virtual void useTimeDepleted(ItemInstance* item, Player* player);
    virtual int  getUseAnimation() const { return 1; }
    int   getNutrition() const { return nutrition; }
    float getSaturationModifier() const { return saturationModifier; }
    bool  isMeat() const { return meat; }

    bool  canEat(Player* player) const;

    FoodItem* setEatEffect(int id, int durationInSeconds, int amplifier, float probability) {
        effectId = id; effectDurationSeconds = durationInSeconds;
        effectAmplifier = amplifier; effectProbability = probability;
        return this;
    }
    FoodItem* setCanAlwaysEat() { canAlwaysEat = true; return this; }
protected:

    virtual void addEatEffect(ItemInstance* item, Player* player);
    int   nutrition;
    int   icon;
    bool  meat;
    float saturationModifier;
    int   effectId = 0, effectDurationSeconds = 0, effectAmplifier = 0;
    float effectProbability = 0.0f;
    bool  canAlwaysEat = false;
};

class GoldenAppleItem : public FoodItem {
public:
    GoldenAppleItem(short id, int nutrition, float saturationModifier, int icon)
        : FoodItem(id, nutrition, false, icon, saturationModifier) {}

    virtual bool isFoil(const ItemInstance* item) const { return item && item->data > 0; }

    virtual int getRarityColor(const ItemInstance& item) const { return item.data == 0 ? RARITY_RARE : RARITY_EPIC; }

    virtual unsigned short getUseDescriptionId(const ItemInstance* item) const;
protected:
    virtual void addEatEffect(ItemInstance* item, Player* player);
};

class BowlFoodItem : public FoodItem {
public:
    BowlFoodItem(short id, int nutrition, int icon) : FoodItem(id, nutrition, false, icon, .6f) {
        maxStackSize = 1;
    }
    virtual void useTimeDepleted(ItemInstance* item, Player* player);
};

class SeedFoodItem : public FoodItem {
public:
    short plantTile;

    SeedFoodItem(short id, int nutrition, float saturationModifier, short plantTile, int icon)
        : FoodItem(id, nutrition, false, icon, saturationModifier), plantTile(plantTile) {}
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face, float, float, float);

    virtual bool placesTile() const { return true; }
    virtual short plantedTileId() const { return plantTile; }
};

#endif
