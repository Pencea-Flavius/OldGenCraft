
#include "platform/sys.h"
#include "world/level/game_options.h"
#include "world/entity/local_player.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/tile/tile.h"
#include "world/level/levelgen/Random.h"
#include "world/entity/item_entity.h"
#include "world/entity/experience_orb.h"

void Tile::popResource(int x, int y, int z, const ItemInstance& item) {
    if (!gameRule(RULE_TILE_DROPS)) return;
    spawnItemAt(x, y, z, item);
}

void Tile::spawnItemAt(int x, int y, int z, const ItemInstance& item) {
    const float s = 0.7f;
    float xo = (rand() / (float)RAND_MAX) * s + (1 - s) * 0.5f;
    float yo = (rand() / (float)RAND_MAX) * s + (1 - s) * 0.5f;
    float zo = (rand() / (float)RAND_MAX) * s + (1 - s) * 0.5f;
    ItemEntity* e = new ItemEntity(&g_level, x + xo, y + yo, z + zo, item);
    e->throwTime = 10;
    g_level.addEntity(e);
}

void Tile::popExperience(int x, int y, int z, int amount) {
    ExperienceOrb::spawnOrbs(&g_level, x + .5f, y + .5f, z + .5f, amount);
}

void worldSpawnResources(World* w, int x, int y, int z, unsigned char id, int data, float odds,
                         int playerBonusLevel) {

    if (g_level.isClientSide) return;

    static Random rng((long)sysTimeUs());
    Tile::tiles[id]->spawnResources(w, x, y, z, data, rng, odds, playerBonusLevel);
}
