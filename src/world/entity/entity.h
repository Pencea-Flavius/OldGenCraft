
#ifndef MCPSP_WORLD_ENTITY_ENTITY_H
#define MCPSP_WORLD_ENTITY_ENTITY_H

#include <vector>

#include "world/phys/aabb.h"
#include <cstddef>
#include "world/entity/entity_renderer_id.h"
#include "world/level/levelgen/Random.h"
#include "world/damagesource/damage_source.h"

class Level;
class Mob;
class ItemEntity;
class ItemInstance;
class SynchedEntityData;
class CompoundTag;
class Player;

class Entity {
public:
    static int entityCounter;
    static const int TicksPerSecond = 20;
    static const int TOTAL_AIR_SUPPLY = 15 * TicksPerSecond;

    Entity(Level* level);
    virtual ~Entity();

    static const int ENTITY_POOL_MAX = 120;
    static const int ENTITY_POOL_LOWMEM = 88;

    static const unsigned DROP_SLOT = sizeof(void*) == 8 ? 576 : 384;
#if defined(PLATFORM_PC)
    static const int DROP_POOL_MAX = 320;
#else
    static const int DROP_POOL_MAX = 128;
#endif
    static const int DROP_POOL_LOWMEM = 96;
    static int   dropPoolSize();
    static int   freeDropSlots();
    static void* dropAlloc(size_t n);
    static void  initPool(bool lowMem);
    static int   poolSize();

    struct HeapAllocScope { HeapAllocScope(); ~HeapAllocScope(); };
    static bool allocatingOnHeap();

    static const unsigned ENTITY_SLOT = 2704;
    static bool  hasFreeSlot();
    static int   freeSlots();
    static void* operator new(size_t n);
    static void  operator delete(void* p);

    void _init();
    virtual void reset();

    int  hashCode();
    bool operator==(Entity& rhs);

    virtual void setLevel(Level* level);
    virtual void remove();

    virtual void setPos(float x, float y, float z);
    virtual void move(float xa, float ya, float za);
    virtual void moveTo(float x, float y, float z, float yRot, float xRot);
    virtual void moveRelative(float xa, float za, float speed);

    virtual void lerpTo(float x, float y, float z, float yRot, float xRot, int steps);
    virtual void lerpMotion(float xd, float yd, float zd);

    virtual void turn(float xo, float yo);
    virtual void interpolateTurn(float xo, float yo);

    virtual void tick();
    virtual void baseTick();

    virtual void doWaterSplashEffect();

    virtual bool intersects(float x0, float y0, float z0, float x1, float y1, float z1);
    virtual bool isFree(float xa, float ya, float za, float grow);
    virtual bool isFree(float xa, float ya, float za);
    virtual bool isInWall();

    bool isInWater() { return wasInWater; }

    virtual bool updateInWaterState();
    bool isInWaterOrRain();

    virtual void thunderHit();

    bool isInWaterQuiet();
    virtual bool isInLava();

    virtual void makeStuckInWeb();

    virtual float getHeadHeight();
    virtual float getShadowHeightOffs();
    virtual float getBrightness(float a);

    float distanceTo(Entity* e);
    float distanceTo(float x2, float y2, float z2);
    float distanceToSqr(float x2, float y2, float z2);
    float distanceToSqr(Entity* e);

    virtual bool interactPreventDefault();
    virtual bool interact();

    void ride(Entity* e);

    virtual void positionRider(bool dying);

    virtual void rideTick();

    void applyRideRotation();

    virtual float getRideHeight() { return bbHeight * 0.75f; }

    virtual float getRidingHeight() { return 0.0f; }

    virtual void push(Entity* e);
    virtual void push(float xa, float ya, float za);

    virtual bool isPickable();
    virtual bool isPushable();

    virtual bool triggersPlates() { return true; }
    void checkInsideTiles();

    virtual const AABB* getCollideAgainstBox(Entity* e) { (void)e; return 0; }

    virtual const AABB* getCollideBox() { return 0; }
    virtual bool isShootable();
    virtual bool isSneaking();
    virtual bool isAlive();
    virtual bool isOnFire();
    bool isFireImmune() const { return fireImmune; }

    virtual bool isFullBright() { return false; }

    virtual bool getSpriteItem(short* id, short* data) const { (void)id; (void)data; return false; }

    void setOnFire(int seconds);
    void clearFire() { onFire = 0; }

    virtual bool isAttackable() { return true; }
    virtual bool isPlayer();

    virtual bool canCreateParticles() const { return true; }
    virtual bool isCreativeModeAllowed();

    virtual bool shouldRender(float cx, float cy, float cz);
    virtual bool shouldRenderAtSqrDistance(float distance);

    virtual bool shouldAlwaysRender() { return false; }

    virtual bool isLevelGlobal() { return false; }

    virtual const std::vector<Entity*>* getSubEntities() { return 0; }

    virtual bool hurt(const DamageSource& source, int damage);
    virtual void animateHurt();
    virtual void handleEntityEvent(char eventId) {}
    virtual float getPickRadius();

    virtual void spawnAtLocation(int resource, int count);
    virtual void spawnAtLocation(int resource, int count, float yOffs);

    virtual void spawnAtLocation(const ItemInstance& item, float yOffs);

    virtual void awardKillScore(Entity* victim, int score);

    virtual void killed(Mob* ) {}
    virtual void setEquippedSlot(int slot, int item, int auxValue);

    virtual bool save(CompoundTag* entityTag);
    virtual void saveWithoutId(CompoundTag* entityTag);
    virtual bool load(CompoundTag* entityTag);
    virtual SynchedEntityData* getEntityData();

    inline bool isEntityType(int type) { return getEntityTypeId() == type; }
    virtual int getEntityTypeId() const = 0;
    virtual int getCreatureBaseType() const { return 0; }
    virtual EntityRendererId queryEntityRenderer() { return ER_DEFAULT_RENDERER; }

    virtual bool isMob() { return false; }

    static const int MAX_EQUIPMENT_SLOTS = 5;
    virtual int getEquipmentSlots(ItemInstance** out) { return 0; }
    virtual bool isItemEntity();
    virtual bool isHangingEntity();

    virtual bool isDespawnProtected() { return false; }
    virtual void setDespawnProtected() {}

    virtual void handleInsidePortal() {}

    virtual void playerTouch(Player* ) {}
    virtual int  getAuxData();
    virtual bool isBaby() { return false; }

    virtual void resetPos(bool clearMore);

protected:
    virtual void setRot(float yRot, float xRot);
    virtual void setSize(float w, float h);
    virtual void outOfWorld();

    void checkFireAndWaterTiles();

    bool checkInTile(float x, float y, float z);

    virtual void checkFallDamage(float ya, bool onGround);
    virtual void causeFallDamage(float fallDamage2);
    virtual void markHurt();

    virtual void burn(int dmg);
    virtual void lavaHurt();

    virtual void readAdditionalSaveData(CompoundTag* tag) = 0;
    virtual void addAdditonalSaveData(CompoundTag* tag) = 0;

    virtual void playStepSound(int xt, int yt, int zt, int t);

    virtual const char* getStepSound() { return 0; }

public:
    float x, y, z;

    int xChunk, yChunk, zChunk;
    Entity* nextInChunk;
    int entityId;
    float viewScale;

    Level* level;
    float xo, yo, zo;
    float xd, yd, zd;
    float yRot, xRot;
    float yRotO, xRotO;

    AABB bb;
    float heightOffset;
    float bbWidth, bbHeight;
    float walkDistO, walkDist;
    float xOld, yOld, zOld;
    float aimX, aimY, aimZ;
    float ySlideOffset;
    float footSize;
    float pushthrough;

    int tickCount;
    int invulnerableTime;
    int airSupply;
    int onFire;
    int flameTime;

    Entity* rider;
    Entity* riding;
    float yRideRotA, xRideRotA;

    EntityRendererId entityRendererId;

    float fallDistance;
    bool blocksBuilding;
    bool inChunk;
    bool onGround;
    bool horizontalCollision, verticalCollision;
    bool collision;
    bool hurtMarked;
    bool slide;
    bool removed;
    bool noPhysics;
    bool canRemove;
    bool invisible;
    bool reallyRemoveIfPlayer;
    bool sneaking;

    static Random sharedRandom;

protected:
    bool isStuckInWeb;
    int airCapacity;
    bool makeStepSound;
    bool wasInWater;
    bool fireImmune;
    bool firstTick;
    int  nextStep;
    float stepDist;
};

#endif
