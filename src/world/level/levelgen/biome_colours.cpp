
#include "world/level/levelgen/biome_colours.h"

namespace {

struct Row { const char* key; unsigned int grass, foliage; };
const Row kRows[LCE_BIOME_COUNT] = {
    { "Ocean",               0x8eb971u, 0x71a74du },
    { "Plains",              0x91bd59u, 0x77ab2fu },
    { "Desert",              0xbfb755u, 0xaea42au },
    { "ExtremeHills",        0x8ab689u, 0x6da36bu },
    { "Forest",              0x79c05au, 0x59ae30u },
    { "Taiga",               0x82b593u, 0x63a277u },
    { "Swampland",           0x5c694eu, 0x496137u },
    { "River",               0x8eb971u, 0x71a74du },
    { "Hell",                0xbfb755u, 0xaea42au },
    { "Sky",                 0x8eb971u, 0x71a74du },
    { "FrozenOcean",         0x80b497u, 0x60a17bu },
    { "FrozenRiver",         0x80b497u, 0x60a17bu },
    { "IcePlains",           0x80b497u, 0x60a17bu },
    { "IceMountains",        0x80b497u, 0x60a17bu },
    { "MushroomIsland",      0x55c93fu, 0x2bbb0fu },
    { "MushroomIslandShore", 0x55c93fu, 0x2bbb0fu },
    { "Beach",               0x91bd59u, 0x77ab2fu },
    { "DesertHills",         0xbfb755u, 0xaea42au },
    { "ForestHills",         0x79c05au, 0x59ae30u },
    { "TaigaHills",          0x82b593u, 0x63a277u },
    { "ExtremeHillsEdge",    0x8ab689u, 0x6da36bu },
    { "Jungle",              0x53ca37u, 0x29bc05u },
    { "JungleHills",         0x53ca37u, 0x29bc05u },
};

const Row& row(LceBiomeId b) {
    return kRows[(b >= 0 && b < LCE_BIOME_COUNT) ? b : LCE_BIOME_PLAINS];
}
}

unsigned int lceBiomeGrassColour(LceBiomeId b)   { return row(b).grass; }
unsigned int lceBiomeFoliageColour(LceBiomeId b) { return row(b).foliage; }
unsigned int lceBiomeWaterColour(LceBiomeId b)   { return b == LCE_BIOME_SWAMPLAND ? 0xe0ffaeu : 0xffffffu; }

unsigned int lceBlend9(const unsigned int c[9]) {
    int totalRed = 0, totalGreen = 0, totalBlue = 0;
    for (int i = 0; i < 9; i++) {
        totalRed   += (c[i] & 0xff0000) >> 16;
        totalGreen += (c[i] & 0xff00) >> 8;
        totalBlue  += (c[i] & 0xff);
    }
    return (((totalRed / 9) & 0xFF) << 16) | (((totalGreen / 9) & 0xFF) << 8) |
           (((totalBlue / 9) & 0xFF));
}

unsigned int lceGrassColour(LceBiomeAt biomeAt, int x, int z) {
    unsigned int c[9];
    int i = 0;
    for (int oz = -1; oz <= 1; oz++)
        for (int ox = -1; ox <= 1; ox++)
            c[i++] = lceBiomeGrassColour(biomeAt(x + ox, z + oz));
    return lceBlend9(c);
}

unsigned int lceTallGrassColour(LceBiomeAt biomeAt, int x, int z, int data) {
    if (data == LCE_TALLGRASS_DEAD_SHRUB) return 0xffffff;
    return lceBiomeGrassColour(biomeAt(x, z));
}

unsigned int lceLeafColour(LceBiomeAt biomeAt, int x, int z, int data) {
    if ((data & LCE_LEAF_TYPE_MASK) == LCE_LEAF_EVERGREEN) return LCE_FOLIAGE_EVERGREEN;
    if ((data & LCE_LEAF_TYPE_MASK) == LCE_LEAF_BIRCH)     return LCE_FOLIAGE_BIRCH;
    unsigned int c[9];
    int i = 0;
    for (int oz = -1; oz <= 1; oz++)
        for (int ox = -1; ox <= 1; ox++)
            c[i++] = lceBiomeFoliageColour(biomeAt(x + ox, z + oz));
    return lceBlend9(c);
}
