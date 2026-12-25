
#ifndef MCPSP_LEVELGEN_STRUCTURE_LEVEL_H
#define MCPSP_LEVELGEN_STRUCTURE_LEVEL_H

#include "world/level/levelgen/gen_random.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/gen_biome_source.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/material.h"

class TileEntity;

namespace structure {

typedef gen::Random Random;

class BiomeSource {
public:
    gen::BiomeSource* src;
    int fixedBiome;
    BiomeSource(gen::BiomeSource* src, int fixedBiome) : src(src), fixedBiome(fixedBiome) {}
    int getBiome(int x, int z) { return fixedBiome >= 0 ? fixedBiome : src->getBiome(x, z); }
    bool containsOnly(int x, int z, int r, const int* allowed, int n) {
        if (fixedBiome < 0) return src->containsOnly(x, z, r, allowed, n);
        for (int i = 0; i < n; i++) if (allowed[i] == fixedBiome) return true;
        return false;
    }
    bool findBiome(int x, int z, int r, const int* allowed, int n, Random* random, int* outX, int* outZ) {
        if (fixedBiome < 0) return src->findBiome(x, z, r, allowed, n, random, outX, outZ);
        for (int i = 0; i < n; i++)
            if (allowed[i] == fixedBiome) {
                *outX = x - r + random->nextInt(r * 2 + 1);
                *outZ = z - r + random->nextInt(r * 2 + 1);
                return true;
            }
        return false;
    }
};

static const int SEA_LEVEL = 63;

class Level {
public:
    World* w;
    long long seed;
    int xzSize;
    int hellScale;
    int seaLevel;

    Level(World* w, long long seed, int xzSize, int hellScale)
        : w(w), seed(seed), xzSize(xzSize), hellScale(hellScale), seaLevel(SEA_LEVEL) {}

    long long getSeed() const { return seed; }
    int  getTile(int x, int y, int z) const { return gen::genTile(w, x, y, z); }
    int  getData(int x, int y, int z) const { return worldData(w, x, y, z); }
    bool isEmptyTile(int x, int y, int z) const { return getTile(x, y, z) == 0; }
    bool isLiquid(int x, int y, int z) const { return materialOf((unsigned char)getTile(x, y, z)).isLiquid(); }
    bool isSolidBlockingTile(int x, int y, int z) const { return isOpaque((unsigned char)getTile(x, y, z)); }
    void setTileAndDataNoUpdate(int x, int y, int z, int id, int data) { gen::genSet(w, x, y, z, id, data); }
    void setTileAndData(int x, int y, int z, int id, int data) { gen::genSet(w, x, y, z, id, data); }
    void setTile(int x, int y, int z, int id) { gen::genSet(w, x, y, z, id, 0); }
    TileEntity* getTileEntity(int x, int y, int z);

    BiomeSource* biomes = 0;
    bool flat = false;
    Random randomFor;

    Random* getRandomFor(int x, int z, int blend) {
        randomFor.setSeed((long long)((unsigned long long)x * 341873128712ULL + (unsigned long long)z * 132897987541ULL) + seed + blend);
        return &randomFor;
    }
    BiomeSource* getBiomeSource() { return biomes; }
    int getBiome(int x, int z) { return biomes->getBiome(x, z); }

    int getSpawnYPosition() const { return flat ? 4 : 64; }

    int getTopSolidBlock(int x, int z) const { return gen::genTopSolidBlock(w, x, z); }
    void setTileNoUpdate(int x, int y, int z, int id) { gen::genSet(w, x, y, z, id, 0); }
};

struct Tile {
    enum {
        stone_Id = BLOCK_STONE,
        netherBrick_Id = BLOCK_NETHER_BRICK,
        netherFence_Id = BLOCK_NETHER_FENCE,
        stairs_netherBricks_Id = BLOCK_STAIRS_NETHER_BRICK,
        lightGem_Id = BLOCK_GLOWSTONE,
        hellSand_Id = BLOCK_SOUL_SAND,
        netherStalk_Id = BLOCK_NETHER_WART,
        mobSpawner_Id = BLOCK_MOB_SPAWNER,
        lava_Id = BLOCK_LAVA,
        chest_Id = BLOCK_CHEST,
        rail_Id = BLOCK_RAIL,
        door_wood_Id = BLOCK_DOOR_WOOD,
        door_iron_Id = BLOCK_DOOR_IRON,
        ladder_Id = BLOCK_LADDER,
        stairs_stone_Id = BLOCK_STAIRS_COBBLESTONE,
        stairs_wood_Id = BLOCK_STAIRS_PLANKS,
        stairs_stoneBrickSmooth_Id = BLOCK_STAIRS_STONE_BRICK,
        stairs_sandstone_Id = BLOCK_STAIRS_SANDSTONE,
        button_Id = 77,
        lever_Id = 69,
        pistonStickyBase_Id = 29,
        pistonBase_Id = 33,
        dispenser_Id = 23,
        tripWireSource_Id = 131,
        diode_off_Id = 93,
        diode_on_Id = 94,

        dirt_Id = BLOCK_DIRT,
        stoneBrick_Id = BLOCK_COBBLESTONE,
        wood_Id = BLOCK_PLANKS,
        sapling_Id = BLOCK_SAPLING,
        water_Id = BLOCK_WATER,
        gravel_Id = BLOCK_GRAVEL,
        treeTrunk_Id = BLOCK_LOG,
        sandStone_Id = BLOCK_SANDSTONE,
        web_Id = BLOCK_COBWEB,
        cloth_Id = BLOCK_WOOL,
        stoneSlab_Id = BLOCK_DOUBLE_SLAB,
        stoneSlabHalf_Id = BLOCK_SLAB,
        tnt_Id = BLOCK_TNT,
        bookshelf_Id = BLOCK_BOOKSHELF,
        mossStone_Id = BLOCK_MOSSY_COBBLE,
        obsidian_Id = BLOCK_OBSIDIAN,
        torch_Id = BLOCK_TORCH,
        redStoneDust_Id = BLOCK_REDSTONE_WIRE,
        workBench_Id = BLOCK_CRAFTING_TABLE,
        crops_Id = BLOCK_WHEAT,
        farmland_Id = BLOCK_FARMLAND,
        furnace_Id = BLOCK_FURNACE,
        pressurePlate_stone_Id = BLOCK_PRESSURE_PLATE_STONE,
        pressurePlate_wood_Id = BLOCK_PRESSURE_PLATE_WOOD,
        button_stone_Id = BLOCK_BUTTON_STONE,
        fence_Id = BLOCK_FENCE,
        monsterStoneEgg_Id = BLOCK_MONSTER_EGG,
        stoneBrickSmooth_Id = BLOCK_STONE_BRICKS,
        ironFence_Id = BLOCK_IRON_BARS,
        thinGlass_Id = BLOCK_GLASS_PANE,
        vine_Id = BLOCK_VINE,
        endPortalFrameTile_Id = 120,
        tripWire_Id = BLOCK_TRIPWIRE,
        carrots_Id = BLOCK_CARROTS,
        potatoes_Id = BLOCK_POTATOES,
    };
};

struct Item {
    enum {
        pickAxe_iron_Id = 257, apple_Id = 260, arrow_Id = 262, coal_Id = 263, diamond_Id = 264,
        ironIngot_Id = 265, goldIngot_Id = 266, sword_iron_Id = 267, bread_Id = 297,
        helmet_iron_Id = 306, chestplate_iron_Id = 307, leggings_iron_Id = 308, boots_iron_Id = 309,
        apple_gold_Id = 322, saddle_Id = 329, redStone_Id = 331, paper_Id = 339, book_Id = 340,
        compass_Id = 345, dye_powder_Id = 351, bone_Id = 352, map_Id = 358,
        seeds_pumpkin_Id = 361, seeds_melon_Id = 362, rotten_flesh_Id = 367, enderPearl_Id = 368,
        emerald_Id = 388, enchantedBook_Id = 403,
    };
};

struct SandStoneTile { enum { TYPE_DEFAULT = SS_DEFAULT, TYPE_HEIROGLYPHS = SS_CHISELED, TYPE_SMOOTHSIDE = SS_SMOOTH }; };
struct SmoothStoneBrickTile { enum { TYPE_DEFAULT = SB_NORMAL, TYPE_MOSSY = SB_MOSSY, TYPE_CRACKED = SB_CRACKED, TYPE_DETAIL = SB_CHISELED }; };
struct StoneSlabTile { enum { STONE_SLAB = DSLAB_STONE, SAND_SLAB = DSLAB_SAND, SMOOTHBRICK_SLAB = DSLAB_SMOOTHBRICK }; };
struct StoneMonsterTile { enum { HOST_STONEBRICK = MONSTER_HOST_STONEBRICK }; };
struct DoorTile { enum { UPPER_BIT = 8 }; };
struct TripWireSourceTile { enum { MASK_ATTACHED = 4 }; };
struct TripWireTile { enum { MASK_ATTACHED = 4 }; };
struct TheEndPortalFrameTile { enum { EYE_BIT = 4 }; };
struct CoalItem { enum { STONE_COAL = 0 }; };
struct DyePowderItem { enum { BLUE = 4, ORANGE = 14, WHITE = 15 }; };
struct RailTile { enum { DIR_FLAT_Z = 0, DIR_FLAT_X = 1 }; };

struct Biome {
    enum {
        ocean = 0, plains = 1, desert = 2, extremeHills = 3, forest = 4, taiga = 5, swampland = 6,
        river = 7, hell = 8, sky = 9, frozenOcean = 10, frozenRiver = 11, iceFlats = 12,
        iceMountains = 13, mushroomIsland = 14, mushroomIslandShore = 15, beaches = 16,
        desertHills = 17, forestHills = 18, taigaHills = 19, smallerExtremeHills = 20,
        jungle = 21, jungleHills = 22,
    };
};

struct LeverTile {
    static int getLeverFacing(int facing) {
        switch (facing) {
        case 0: return 0;
        case 1: return 5;
        case 2: return 4;
        case 3: return 3;
        case 4: return 2;
        case 5: return 1;
        }
        return -1;
    }
};

struct Mth {
    static int nextInt(Random* random, int minInclusive, int maxInclusive) {
        if (minInclusive >= maxInclusive) return minInclusive;
        return random->nextInt(maxInclusive - minInclusive + 1) + minInclusive;
    }
};

struct Math {
    static int _max(int a, int b) { return a > b ? a : b; }
};

static inline bool isDirectionalTile(int id) {
    return id == BLOCK_BED || id == BLOCK_FENCE_GATE || id == Tile::diode_off_Id ||
           id == Tile::diode_on_Id || id == BLOCK_COCOA || id == BLOCK_PUMPKIN || id == BLOCK_PUMPKIN_LIT;
}

struct Direction {
    enum { UNDEFINED = -1, SOUTH = 0, WEST = 1, NORTH = 2, EAST = 3 };
    static const int DIRECTION_OPPOSITE[4];
    static const int STEP_X[4];
    static const int STEP_Z[4];
};

struct Facing {
    enum { DOWN = 0, UP = 1, NORTH = 2, SOUTH = 3, WEST = 4, EAST = 5 };
    static const int OPPOSITE_FACING[6];
};

enum { RAIL_DIR_FLAT_Z = 0, RAIL_DIR_FLAT_X = 1 };

}

#endif
