
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_BREWING_STAND_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_BREWING_STAND_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"
#include "world/item/item_instance.h"
#include "world/Container.h"

class CompoundTag;

class BrewingStandTileEntity : public TileEntity, public Container {
    typedef TileEntity super;
public:
    enum { INGREDIENT_SLOT = 3, NUM_ITEMS = 4 };

    BrewingStandTileEntity();

    virtual void tick();
    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);

    virtual ItemInstance* getItem(int slot);
    virtual void          setItem(int slot, ItemInstance* item);
    virtual ItemInstance  removeItem(int slot, int count);
    virtual int getContainerSize() const { return NUM_ITEMS; }
    virtual int getMaxStackSize() const  { return 1; }
    virtual std::string getName() const { return "Brewing Stand"; }
    virtual bool stillValid(Player* player) { return TileEntity::stillValid(player); }
    virtual void setChanged() { TileEntity::setChanged(); }
    virtual void startOpen() {}
    virtual void stopOpen() {}

    int  getBrewTime() const { return brewTime; }
    bool isBrewable() const;
    void doBrew();

    static int applyIngredient(int currentBrew, const ItemInstance& ingredient);
    int  getPotionBits() const;

    ItemInstance items[NUM_ITEMS];
    int brewTime = 0;
    int lastPotionCount = -1;
    int ingredientId = 0;

private:

    static bool keepsBrew(int currentBrew, int newBrew);
};

#endif
