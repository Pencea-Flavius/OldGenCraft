
#ifndef MCPSP_WORLD_ENTITY_MINECART_H
#define MCPSP_WORLD_ENTITY_MINECART_H

#include "world/entity/entity.h"
#include "world/inventory/filling_container.h"

class Player;

class Minecart : public Entity, public Container {
    typedef Entity super;
public:
    static const int RIDEABLE = 0;
    static const int CHEST    = 1;
    static const int FURNACE  = 2;
    static const int TNT      = 3;
    static const int HOPPER   = 5;

    Minecart(Level* level);
    Minecart(Level* level, float x, float y, float z, int type);
    virtual ~Minecart();

    virtual void tick();

    static void soundTick();
    float rumblePitch = 0.0f;
    virtual int  getEntityTypeId() const;
    virtual EntityRendererId queryEntityRenderer();

    virtual bool isPickable()  { return !removed; }
    virtual bool isPushable()  { return true; }

    virtual const AABB* getCollideAgainstBox(Entity* e) { return &e->bb; }

    virtual float getRideHeight() { return -0.3f; }
    virtual float getShadowHeightOffs() { return 0.0f; }

    virtual bool interact();

    virtual bool hurt(const DamageSource& source, int damage);

    virtual void remove();

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    virtual void push(Entity* e);

    virtual ItemInstance* getItem(int slot)                  { return items.getItem(slot); }
    virtual void          setItem(int slot, ItemInstance* item) { items.setItem(slot, item); setChanged(); }
    virtual ItemInstance  removeItem(int slot, int count)    { setChanged(); return items.removeItem(slot, count); }
    virtual void          setChanged()                       { hopperKey = 0; modCount++; }
    bool isContainer() const { return type == CHEST || type == HOPPER; }
    virtual std::string   getName() const                    { return "Minecart"; }
    virtual int  getContainerSize() const { return type == HOPPER ? 5 : 9 * 3; }
    virtual int  getMaxStackSize() const  { return Container::LARGE_MAX_STACK_SIZE; }
    virtual bool stillValid(Player* player);
    virtual void startOpen() {}
    virtual void stopOpen() {}

    int   type;

    int   fuel;
    float xPush, zPush;
    bool  hasFuel() const { return fuelLit; }

    int   fuse;
    void  ignite();
    virtual void causeFallDamage(float distance);

    float damage;
    int   hurtTime;
    int   hurtDir;
    bool  flipped;
    bool  pushedCartThisTick;

    bool railPos(float px, float py, float pz, float* out);

    bool railPosOffs(float px, float py, float pz, float offs, float* out);

private:
    void init();
    void setHasFuel(bool lit) { fuelLit = lit; }

    bool fuelLit;
    unsigned int hopperKey = 0;
    void explode(float speed2);
    float blast = -1.0f;

    void tickHopper();
    bool hopperOn = true;
    bool counted = false, asleep = false;
    int  cooldown = 0;
    unsigned int modCount = 0, sleepMod = 0, sleepSrcMod = 0, sleepItems = 0, sleepCarts = 0, srcEpoch = 0;
    float sleepX = 0, sleepY = 0, sleepZ = 0;
    class TileEntity* src = 0;
    int  srcCell[3] = { 0, -1, 0 };

    FillingContainer items;
};

Container* minecartSpawnChest(float x, float y, float z);

#endif
