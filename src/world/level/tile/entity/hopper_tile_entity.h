
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_HOPPER_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_HOPPER_TILE_ENTITY_H

#include "world/level/tile/entity/dispenser_tile_entity.h"

class Entity;
class Minecart;
class AABB;

class HopperTileEntity : public DispenserTileEntity {
    typedef DispenserTileEntity super;
public:
    static const int HOPPER_SIZE = 5;
    static const int MOVE_ITEM_SPEED = 8;

    HopperTileEntity();
    virtual ~HopperTileEntity();
    virtual void tick();
    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);
    virtual std::string getName() const { return "Item Hopper"; }

    int  cooldown;
    bool itemsAbove;
    bool cartNear;
    bool poked;

    static int count;

private:
    bool tryMove();
    bool pushOut(int facing);
    bool pullIn();
    void refreshNeighbours(int facing);

    TileEntity *dst, *src;
    unsigned int epoch;
    int  knownFacing;
    bool failed;
    unsigned int ownMod, dstMod, srcMod;
};

namespace hopper {

Container* containerOf(TileEntity* te);

Container* openContainerOf(TileEntity* te);

bool canInsert(TileEntity* te, int slot, const ItemInstance& item, int side);
bool canExtract(TileEntity* te, int slot, const ItemInstance& item, int side);

bool insert(Container* c, TileEntity* te, ItemInstance& item, int side);

bool pullOne(Container* from, TileEntity* fromTe, Container* to, TileEntity* toTe);

void announceItem(const AABB& bb, unsigned int& key);
void announceCart(const AABB& bb, unsigned int& key);

extern unsigned int itemMoves, cartMoves;

Minecart* cartAt(Level* level, int x, int y, int z, const Entity* except);

bool takeDrop(Level* level, const AABB& box, Container* to, TileEntity* toTe, bool* seen = 0);

int  signalOf(Container* c);
}

#endif
