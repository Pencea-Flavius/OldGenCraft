
#ifndef MCPSP_LEVELGEN_GEN_BIOME_H
#define MCPSP_LEVELGEN_GEN_BIOME_H

namespace gen {

enum BiomeId {
    BIOME_OCEAN = 0, BIOME_PLAINS = 1, BIOME_DESERT = 2, BIOME_EXTREME_HILLS = 3,
    BIOME_FOREST = 4, BIOME_TAIGA = 5, BIOME_SWAMPLAND = 6, BIOME_RIVER = 7,
    BIOME_HELL = 8, BIOME_SKY = 9, BIOME_FROZEN_OCEAN = 10, BIOME_FROZEN_RIVER = 11,
    BIOME_ICE_FLATS = 12, BIOME_ICE_MOUNTAINS = 13, BIOME_MUSHROOM_ISLAND = 14,
    BIOME_MUSHROOM_SHORE = 15, BIOME_BEACH = 16, BIOME_DESERT_HILLS = 17,
    BIOME_FOREST_HILLS = 18, BIOME_TAIGA_HILLS = 19, BIOME_EXTREME_HILLS_EDGE = 20,
    BIOME_JUNGLE = 21, BIOME_JUNGLE_HILLS = 22,
    BIOME_COUNT = 23
};

enum TreeKind { TREES_DEFAULT, TREES_FOREST, TREES_TAIGA, TREES_SWAMP, TREES_JUNGLE };

enum DecorateExtra { EXTRA_NONE, EXTRA_DESERT_WELL, EXTRA_JUNGLE_VINES, EXTRA_EMERALD };

struct Biome {
    const char* name;
    float temperature, downfall;
    float depth, scale;
    unsigned char topMaterial, material;
    bool hasRain;

    int treeCount, flowerCount, grassCount, deadBushCount, mushroomCount, reedsCount,
        cactusCount, gravelCount, sandCount, clayCount, hugeMushrooms, waterlilyCount;
    TreeKind trees;
    DecorateExtra extra;

    bool hasSnow() const { return hasRain && temperature < 0.15f; }
};

extern const Biome kBiomes[BIOME_COUNT];

inline const Biome& biome(int id) {
    return kBiomes[(id >= 0 && id < BIOME_COUNT) ? id : BIOME_PLAINS];
}

}

#endif
