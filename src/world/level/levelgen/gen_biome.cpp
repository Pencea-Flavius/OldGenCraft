#include "world/level/levelgen/gen_biome.h"

namespace gen {

enum { GRASS = 2, DIRT = 3, SAND = 12, MYCEL = 110 };

#define DEC(tr, fl, gr, db, mu, re, ca, gv, sa, cl, hm, wl) tr, fl, gr, db, mu, re, ca, gv, sa, cl, hm, wl
#define DEFAULTS DEC(0, 2, 1, 0, 0, 0, 0, 1, 3, 1, 0, 0)

const Biome kBiomes[BIOME_COUNT] = {

    { "Ocean",               0.5f,  0.5f, -1.0f, 0.4f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "Plains",              0.8f,  0.4f,  0.1f, 0.3f, GRASS, DIRT,  true,  DEC(-999, 4, 10, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_DEFAULT, EXTRA_NONE },
    { "Desert",              2.0f,  0.0f,  0.1f, 0.2f, SAND,  SAND,  false, DEC(-999, 2, 1, 2, 0, 50, 10, 1, 3, 1, 0, 0), TREES_DEFAULT, EXTRA_DESERT_WELL },
    { "Extreme Hills",       0.2f,  0.3f,  0.3f, 1.5f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_EMERALD },
    { "Forest",              0.7f,  0.8f,  0.1f, 0.3f, GRASS, DIRT,  true,  DEC(10, 2, 2, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_FOREST, EXTRA_NONE },
    { "Taiga",               0.05f, 0.8f,  0.1f, 0.4f, GRASS, DIRT,  true,  DEC(10, 2, 1, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_TAIGA, EXTRA_NONE },
    { "Swampland",           0.8f,  0.9f, -0.2f, 0.1f, GRASS, DIRT,  true,  DEC(2, -999, 1, 1, 8, 10, 0, 1, 3, 1, 0, 4), TREES_SWAMP, EXTRA_NONE },
    { "River",               0.5f,  0.5f, -0.5f, 0.0f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "Hell",                2.0f,  0.0f,  0.1f, 0.3f, GRASS, DIRT,  false, DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "Sky",                 0.5f,  0.5f,  0.1f, 0.3f, GRASS, DIRT,  false, DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "FrozenOcean",         0.0f,  0.5f, -1.0f, 0.5f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "FrozenRiver",         0.0f,  0.5f, -0.5f, 0.0f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "Ice Plains",          0.0f,  0.5f,  0.1f, 0.3f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "Ice Mountains",       0.0f,  0.5f,  0.3f, 1.3f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_NONE },
    { "MushroomIsland",      0.9f,  1.0f,  0.2f, 1.0f, MYCEL, DIRT,  true,  DEC(-100, -100, -100, 0, 1, 0, 0, 1, 3, 1, 1, 0), TREES_DEFAULT, EXTRA_NONE },
    { "MushroomIslandShore", 0.9f,  1.0f, -1.0f, 0.1f, MYCEL, DIRT,  true,  DEC(-100, -100, -100, 0, 1, 0, 0, 1, 3, 1, 1, 0), TREES_DEFAULT, EXTRA_NONE },
    { "Beach",               0.8f,  0.4f,  0.0f, 0.1f, SAND,  SAND,  true,  DEC(-999, 2, 1, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_DEFAULT, EXTRA_NONE },
    { "DesertHills",         2.0f,  0.0f,  0.3f, 0.8f, SAND,  SAND,  false, DEC(-999, 2, 1, 2, 0, 50, 10, 1, 3, 1, 0, 0), TREES_DEFAULT, EXTRA_DESERT_WELL },
    { "ForestHills",         0.7f,  0.8f,  0.3f, 0.7f, GRASS, DIRT,  true,  DEC(10, 2, 2, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_FOREST, EXTRA_NONE },
    { "TaigaHills",          0.05f, 0.8f,  0.3f, 0.8f, GRASS, DIRT,  true,  DEC(10, 2, 1, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_TAIGA, EXTRA_NONE },
    { "Extreme Hills Edge",  0.2f,  0.3f,  0.2f, 0.8f, GRASS, DIRT,  true,  DEFAULTS, TREES_DEFAULT, EXTRA_EMERALD },
    { "Jungle",              1.2f,  0.9f,  0.2f, 0.4f, GRASS, DIRT,  true,  DEC(50, 4, 25, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_JUNGLE, EXTRA_JUNGLE_VINES },
    { "JungleHills",         1.2f,  0.9f,  1.8f, 0.5f, GRASS, DIRT,  true,  DEC(50, 4, 25, 0, 0, 0, 0, 1, 3, 1, 0, 0), TREES_JUNGLE, EXTRA_JUNGLE_VINES },
};

}
