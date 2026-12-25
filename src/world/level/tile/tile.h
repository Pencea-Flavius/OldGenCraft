
#ifndef MCPSP_WORLD_LEVEL_TILE_TILE_H
#define MCPSP_WORLD_LEVEL_TILE_TILE_H

#ifndef TILE_MAX_BOXES
#define TILE_MAX_BOXES 5
#endif

#include "client/player/physics.h"
#include "world/item/item_instance.h"
#include "world/level/tile/tile_shapes.h"

class Random;
class Player;
class Entity;

struct Drop { short id; int count; short aux; };

enum TileShape {
    SHAPE_AIR = 0, SHAPE_CUBE, SHAPE_CROSS, SHAPE_LIQUID,
    SHAPE_CACTUS, SHAPE_TOPSNOW, SHAPE_REEDS, SHAPE_WHEAT, SHAPE_MELON_STEM,
    SHAPE_SLAB, SHAPE_STAIRS, SHAPE_PANE, SHAPE_FENCE, SHAPE_FENCEGATE,
    SHAPE_DOOR, SHAPE_TRAPDOOR, SHAPE_LADDER, SHAPE_TORCH, SHAPE_BED,
    SHAPE_SIGN, SHAPE_CHEST, SHAPE_FIRE, SHAPE_CAKE, SHAPE_RAIL, SHAPE_CARPET,
    SHAPE_WALL, SHAPE_VINE, SHAPE_COCOA, SHAPE_WATERLILY, SHAPE_PORTAL,
    SHAPE_FLOWER_POT,
    SHAPE_CAULDRON,
    SHAPE_BREWING_STAND,
    SHAPE_SKULL,
    SHAPE_REDSTONE,

    SHAPE_REDSTONE_BLOCK,
    SHAPE_PISTON,
    SHAPE_INVISIBLE,
    SHAPE_ENCHANT_TABLE,
    SHAPE_ANVIL,
    SHAPE_PORTAL_FRAME,
    SHAPE_EGG
};

static inline bool tileCanRenderAsBlock(int shape) {
    switch (shape) {
        case SHAPE_CUBE:
        case SHAPE_SLAB: case SHAPE_TOPSNOW:
        case SHAPE_CARPET:
        case SHAPE_TRAPDOOR:
        case SHAPE_CAKE:
        case SHAPE_CACTUS:
        case SHAPE_STAIRS:
        case SHAPE_FENCE:
        case SHAPE_FENCEGATE:
        case SHAPE_WALL:

        case SHAPE_CHEST:
        case SHAPE_REDSTONE_BLOCK:
        case SHAPE_PISTON:
        case SHAPE_ENCHANT_TABLE:
        case SHAPE_ANVIL:
        case SHAPE_EGG:
        case SHAPE_PORTAL_FRAME:
            return true;
        default:
            return false;
    }
}

enum TileSound {
    SOUND_SILENT = 0, SOUND_STONE, SOUND_WOOD, SOUND_GRAVEL, SOUND_GRASS,
    SOUND_METAL, SOUND_GLASS, SOUND_CLOTH, SOUND_SAND,
    SOUND_ANVIL, SOUND_SNOW, SOUND_LADDER,
    SOUND_TYPE_COUNT
};

struct SoundType {
    float       volume;
    float       pitch;
    const char* breakSound;
    const char* stepSound;
    const char* placeSound;
};

extern const SoundType g_tileSounds[SOUND_TYPE_COUNT];

class Tile {
public:
    unsigned char id;
    int  shape;

    bool solidPhys;
    bool cube;
    bool opaque;
    bool replaceable;

    bool blocksLight;

    bool wallConnect;
    bool randomTicks;
    bool scheduledTick;
    unsigned char lightBlock;
    unsigned char lightEmission;
    unsigned char soundType;

    unsigned char rotFaceMask;

    float destroySpeed;

    float explosionResistance;

    float slipperiness;

    const class Material* material;

    unsigned short useDescriptionId;
    unsigned short getUseDescriptionId() const { return useDescriptionId; }

    unsigned short descriptionId;
    virtual unsigned short getDescriptionId(int ) const { return descriptionId; }

    unsigned char icon;

    Tile(unsigned char id_, const class Material& m, bool isSolidRender = true);
    virtual ~Tile() {}

    virtual int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]);
    virtual int getTileAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]);

    virtual void getTexture(unsigned char data, int face, int* col, int* row, unsigned int* tint);

    virtual struct HeavyTile* asHeavyTile() { return 0; }
    virtual bool mayPlace(World* w, int x, int y, int z, int face);
    virtual bool mayPlace(World* w, int x, int y, int z);
    virtual bool canSurvive(World* w, int x, int y, int z);

    virtual void neighborChanged(World* w, int x, int y, int z);

    virtual void neighborChanged(World* w, int x, int y, int z, int type) { (void)type; neighborChanged(w, x, y, z); }

    virtual bool isSignalSource() { return false; }

    virtual bool getSignal(World* w, int x, int y, int z, int dir) { (void)w; (void)x; (void)y; (void)z; (void)dir; return false; }

    virtual bool getDirectSignal(World* w, int x, int y, int z, int dir) { (void)w; (void)x; (void)y; (void)z; (void)dir; return false; }

    virtual int getSignalStrength(World* w, int x, int y, int z, int dir) { return getSignal(w, x, y, z, dir) ? 15 : 0; }
    virtual int getDirectStrength(World* w, int x, int y, int z, int dir) { return getDirectSignal(w, x, y, z, dir) ? 15 : 0; }

    virtual int getAnalogOutput(World* w, int x, int y, int z);

    virtual void tick(World* w, int x, int y, int z) { (void)w; (void)x; (void)y; (void)z; }

    virtual void animateTick(World* w, int x, int y, int z) { (void)w; (void)x; (void)y; (void)z; }

    virtual int  getTickDelay() { return 10; }

    virtual void triggerEvent(World* w, int x, int y, int z, int b0, int b1) { (void)w; (void)x; (void)y; (void)z; (void)b0; (void)b1; }

    virtual void entityInside(World* w, int x, int y, int z, Entity* e);

    virtual void fallOn(World* w, int x, int y, int z, Entity* e, float dist) {}
    virtual void randomTick(World* w, int x, int y, int z);

    virtual bool shouldTileTick(World*, int, int, int) { return true; }

    virtual void handleRain(World* w, int x, int y, int z) {}

    virtual bool onFertilized(World* w, int x, int y, int z) { return false; }

    virtual bool use(World* w, int x, int y, int z, Player* player) { return false; }

    virtual void attack(World* w, int x, int y, int z, Player* player) {}

    virtual int getPlacedOnFaceDataValue(World* w, int x, int y, int z, int face,
                                         float clickX, float clickY, float clickZ, int itemValue) {
        return itemValue;
    }

    virtual void setPlacedBy(World* w, int x, int y, int z, Player* placer) {}

    virtual int getTileEntityType() { return 0; }

    enum { PUSH_NORMAL = 0, PUSH_DESTROY = 1, PUSH_BLOCK = 2 };
    virtual int getPistonPushReaction();

    virtual void onPlace(World* w, int x, int y, int z) {}
    virtual void onRemove(World* w, int x, int y, int z) {}

    virtual void destroy(World* w, int x, int y, int z, int data) {}

    virtual Drop getResource(int data);
    virtual int  getResourceCount(int data, Random& rng);

    virtual int  getResourceCountForLootBonus(int bonusLevel, int data, Random& rng) { return getResourceCount(data, rng); }
    virtual Drop getResourceWithBonus(int data, Random& rng, int bonusLevel) { return getResource(data); }
    virtual void spawnResources(World* w, int x, int y, int z, int data, Random& rng, float odds = 1.0f,
                                int playerBonusLevel = 0);

    virtual bool isSilkTouchable() const;
    virtual ItemInstance getSilkTouchItemInstance(int data);

    virtual void playerDestroy(World* w, Player* player, int x, int y, int z, int data);

    virtual bool isShearable(const ItemInstance* held) const;

    static void popResource(int x, int y, int z, const ItemInstance& item);

    static void spawnItemAt(int x, int y, int z, const ItemInstance& item);

    static void popExperience(int x, int y, int z, int amount);

    static Tile* tiles[256];

    static bool isEntityTile[256];

    static bool callsOnPlace[256];

    Tile* setDestroyTime(float t) {
        destroySpeed = t;

        if (explosionResistance < t) explosionResistance = t;
        return this;
    }

    Tile* setExplodeable(float r) { explosionResistance = r * 3.0f / 5.0f; return this; }
    Tile* setIndestructible() { return setDestroyTime(-1.0f); }
    Tile* setSoundType(int s) { soundType = (unsigned char)s; return this; }

    Tile* setLightEmission(float f) { lightEmission = (unsigned char)(int)(15 * f); return this; }

    Tile* setLightBlock(int i) { lightBlock = (unsigned char)(i > 15 ? 15 : i); return this; }
    Tile* setFriction(float f) { slipperiness = f; return this; }
    Tile* setTextureName(int tex) { icon = (unsigned char)tex; return this; }

    static void staticCtor();
};

int  doorGetDir(World* w, int x, int y, int z);
bool doorIsOpen(World* w, int x, int y, int z);
void doorSetOpen(World* w, int x, int y, int z, bool open);

#endif
