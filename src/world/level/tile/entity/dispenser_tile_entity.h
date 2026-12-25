
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_DISPENSER_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_DISPENSER_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"
#include "world/inventory/filling_container.h"

class DispenserTileEntity : public TileEntity, public Container {
    typedef TileEntity super;
public:
    static const int CONTAINER_SIZE = 9;
    explicit DispenserTileEntity(int type = TE_TRAP, int size = CONTAINER_SIZE);

    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);

    FillingContainer container;
    const int size;

    int getRandomSlot();

    int addItem(const ItemInstance& item);

    ItemInstance* getItem(int i) { return container.getItem(i); }
    void          setItem(int i, ItemInstance* item);
    ItemInstance  removeItem(int i, int count);
    void          setChanged() { TileEntity::setChanged(); }
    std::string   getName() const { return type == TE_DROPPER ? "Dropper" : "Dispenser"; }
    int  getContainerSize() const { return size; }
    int  getMaxStackSize() const  { return Container::LARGE_MAX_STACK_SIZE; }
    bool stillValid(Player* player) { return TileEntity::stillValid(player); }
    void startOpen() {}
    void stopOpen() {}
};

#endif
