
#ifndef MCPSP_WORLD_LEVEL_LEVELGEN_BIOME_COLOURS_H
#define MCPSP_WORLD_LEVEL_LEVELGEN_BIOME_COLOURS_H

enum LceBiomeId {
    LCE_BIOME_OCEAN = 0, LCE_BIOME_PLAINS = 1, LCE_BIOME_DESERT = 2,
    LCE_BIOME_EXTREME_HILLS = 3, LCE_BIOME_FOREST = 4, LCE_BIOME_TAIGA = 5,
    LCE_BIOME_SWAMPLAND = 6, LCE_BIOME_RIVER = 7, LCE_BIOME_HELL = 8,
    LCE_BIOME_SKY = 9, LCE_BIOME_FROZEN_OCEAN = 10, LCE_BIOME_FROZEN_RIVER = 11,
    LCE_BIOME_ICE_PLAINS = 12, LCE_BIOME_ICE_MOUNTAINS = 13,
    LCE_BIOME_MUSHROOM_ISLAND = 14, LCE_BIOME_MUSHROOM_ISLAND_SHORE = 15,
    LCE_BIOME_BEACH = 16, LCE_BIOME_DESERT_HILLS = 17, LCE_BIOME_FOREST_HILLS = 18,
    LCE_BIOME_TAIGA_HILLS = 19, LCE_BIOME_EXTREME_HILLS_EDGE = 20,
    LCE_BIOME_JUNGLE = 21, LCE_BIOME_JUNGLE_HILLS = 22,
    LCE_BIOME_COUNT
};

typedef LceBiomeId (*LceBiomeAt)(int x, int z);

unsigned int lceBiomeGrassColour(LceBiomeId b);
unsigned int lceBiomeFoliageColour(LceBiomeId b);

unsigned int lceBiomeWaterColour(LceBiomeId b);

static const unsigned int LCE_FOLIAGE_EVERGREEN = 0x619961u;
static const unsigned int LCE_FOLIAGE_BIRCH     = 0x80a755u;

unsigned int lceBlend9(const unsigned int c[9]);

unsigned int lceGrassColour(LceBiomeAt biomeAt, int x, int z);

enum { LCE_TALLGRASS_DEAD_SHRUB = 0, LCE_TALLGRASS_TALL_GRASS = 1, LCE_TALLGRASS_FERN = 2 };
unsigned int lceTallGrassColour(LceBiomeAt biomeAt, int x, int z, int data);

enum { LCE_LEAF_NORMAL = 0, LCE_LEAF_EVERGREEN = 1, LCE_LEAF_BIRCH = 2,
       LCE_LEAF_JUNGLE = 3, LCE_LEAF_TYPE_MASK = 3 };
unsigned int lceLeafColour(LceBiomeAt biomeAt, int x, int z, int data);

#endif
