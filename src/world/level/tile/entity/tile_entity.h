
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_TILE_ENTITY_H

class Level;
class CompoundTag;

enum TileEntityRendererId {
    TR_NO_RENDER = 0,
    TR_SIGN_RENDERER,
    TR_CHEST_RENDERER,
    TR_MOB_SPAWNER_RENDERER,
    TR_SKULL_RENDERER,
    TR_PISTON_RENDERER,
    TR_ENCHANTMENT_TABLE_RENDERER,
    TR_END_PORTAL_RENDERER,
    TR_ENDER_CHEST_RENDERER,
    TR_BEACON_RENDERER
};

enum TileEntityType {
    TE_CHEST   = 1,
    TE_FURNACE = 2,
    TE_SIGN    = 4,
    TE_MOB_SPAWNER = 5,
    TE_SKULL = 6,
    TE_MUSIC = 7,
    TE_TRAP = 8,
    TE_PISTON = 9,
    TE_RECORD_PLAYER = 10,
    TE_BREWING_STAND = 11,
    TE_ENCHANTMENT_TABLE = 12,
    TE_END_PORTAL = 13,
    TE_ENDER_CHEST = 14,
    TE_HOPPER = 15,
    TE_DROPPER = 16,
    TE_COMPARATOR = 17,
    TE_BEACON = 18,
    TE_TYPE_COUNT
};

class TileEntity {
public:
    explicit TileEntity(int type);
    virtual ~TileEntity();

    virtual void setLevelAndPos(Level* level, int x, int y, int z);

    virtual void tick() {}

    virtual bool worksUnloaded() const { return false; }

    virtual bool save(CompoundTag* tag);

    virtual bool shouldSave() { return true; }

    virtual void setRemoved() { removed = true; }
    bool isRemoved() const { return removed; }

    virtual bool stillValid(class Player* player);
    virtual void load(CompoundTag* tag);

    virtual void setChanged();
    unsigned int modCount;

    int  comparatorSignal();

    static unsigned int containerEpoch;

    int getTile() const;
    int getData() const;

    int type;
    int x, y, z;
    Level* level;
    int rendererId;
    bool removed;
private:
    signed char  signal;
    unsigned int signalMod;
};

#endif
