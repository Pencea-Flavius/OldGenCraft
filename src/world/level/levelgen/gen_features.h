
#ifndef MCPSP_LEVELGEN_GEN_FEATURES_H
#define MCPSP_LEVELGEN_GEN_FEATURES_H

struct World;
namespace gen { class Random; }

namespace gen {

unsigned char genTile(World* w, int x, int y, int z);
void genSet(World* w, int x, int y, int z, int id, int data = 0);
int genHeightmap(World* w, int x, int z);
int genTopSolidBlock(World* w, int x, int z);
int genTopRainBlock(World* w, int x, int z);

bool treeFeature(World* w, Random& r, int x, int y, int z, int baseHeight, int trunkType, int leafType, bool jungle);
bool birchFeature(World* w, Random& r, int x, int y, int z);
bool spruceFeature(World* w, Random& r, int x, int y, int z);
bool pineFeature(World* w, Random& r, int x, int y, int z);
bool swampTreeFeature(World* w, Random& r, int x, int y, int z);
bool groundBushFeature(World* w, Random& r, int x, int y, int z, int trunkType, int leafType);
bool hugeMushroomFeature(World* w, Random& r, int x, int y, int z, int forcedType = -1);

bool lakeFeature(World* w, Random& r, int x, int y, int z, int tile);

bool oreFeature(World* w, Random& r, int x, int y, int z, int tile, int count, int target = 1);
bool sandFeature(World* w, Random& r, int x, int y, int z, int radius, int tile);
bool clayFeature(World* w, Random& r, int x, int y, int z, int radius);
bool springFeature(World* w, Random& r, int x, int y, int z, int tile);

enum { ORE_PARTS = 7 };
void decorateOres(World* w, Random& r, int xo, int zo, int part);

bool flowerFeature(World* w, Random& r, int x, int y, int z, int tile);
bool tallGrassFeature(World* w, Random& r, int x, int y, int z, int type);
bool deadBushFeature(World* w, Random& r, int x, int y, int z);
bool reedsFeature(World* w, Random& r, int x, int y, int z);
bool cactusFeature(World* w, Random& r, int x, int y, int z);
bool pumpkinFeature(World* w, Random& r, int x, int y, int z);
bool vinesFeature(World* w, Random& r, int x, int y, int z);
bool waterlilyFeature(World* w, Random& r, int x, int y, int z);

bool shouldFreeze(World* w, int x, int y, int z, float temperature);
bool shouldSnow(World* w, int x, int y, int z, float temperature);

}

bool treeMegaJungle(World* w, gen::Random& random, int x, int y, int z, int baseHeight);
bool treeFancyOak(World* w, gen::Random& random, int x, int y, int z, bool fromGen);
bool treeFancyOakReference(World* w, gen::Random& random, int x, int y, int z, bool fromGen);
bool desertWellFeature(World* w, gen::Random& random, int x, int y, int z);

#endif
