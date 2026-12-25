#include "client/achievements.h"
#include "world/entity/animal/golem.h"
#include "world/entity/animal/snow_man.h"
#include "world/entity/animal/villager_golem.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob_category.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/levelgen/Random.h"
#include "world/level/tile/tile.h"
#include "world/item/item.h"
#include "client/renderer/particle.h"
#include "client/gui/hud.h"

extern Level g_level;

static float nextDouble() { return (float)Entity::sharedRandom.nextDouble(); }

static void giveBack(World* w, int x, int y, int z) {
    const unsigned char id = worldBlock(w, x, y, z);
    if (id) Tile::tiles[id]->spawnResources(w, x, y, z, worldData(w, x, y, z), Entity::sharedRandom);
    worldSetTileUpdate(w, x, y, z, 0, 0);
}

void golemTryBuild(World* w, int x, int y, int z) {
    Level* level = &g_level;
    if (worldBlock(w, x, y - 1, z) == BLOCK_SNOW_BLOCK && worldBlock(w, x, y - 2, z) == BLOCK_SNOW_BLOCK) {
        if (!level->isClientSide) {

            int why = 0;
            if (level->canCreateMore(EntityTypes::IdSnowMan, Level::SPAWN_EGG, &why)) {
                worldSetTileUpdate(w, x, y, z, 0, 0);
                worldSetTileUpdate(w, x, y - 1, z, 0, 0);
                worldSetTileUpdate(w, x, y - 2, z, 0, 0);
                SnowMan* snowMan = new SnowMan(level);
                snowMan->moveTo(x + 0.5f, y - 1.95f, z + 0.5f, 0, 0);
                level->addEntity(snowMan);
            } else {
                giveBack(w, x, y, z);
                giveBack(w, x, y - 1, z);
                giveBack(w, x, y - 2, z);
            }
        }
        for (int i = 0; i < 120; i++)
            particlesSnowShovel(x + nextDouble(), y - 2 + nextDouble() * 2.5f, z + nextDouble(), 0, 0, 0);
    } else if (worldBlock(w, x, y - 1, z) == BLOCK_IRON_BLOCK && worldBlock(w, x, y - 2, z) == BLOCK_IRON_BLOCK) {
        bool xArms = worldBlock(w, x - 1, y - 1, z) == BLOCK_IRON_BLOCK && worldBlock(w, x + 1, y - 1, z) == BLOCK_IRON_BLOCK;
        bool zArms = worldBlock(w, x, y - 1, z - 1) == BLOCK_IRON_BLOCK && worldBlock(w, x, y - 1, z + 1) == BLOCK_IRON_BLOCK;
        if (!(xArms || zArms)) return;
        if (level->isClientSide) return;

        int why = 0;
        if (level->canCreateMore(EntityTypes::IdVillagerGolem, Level::SPAWN_EGG, &why)) {
            worldSetTileUpdate(w, x, y, z, 0, 0);
            worldSetTileUpdate(w, x, y - 1, z, 0, 0);
            worldSetTileUpdate(w, x, y - 2, z, 0, 0);
            if (xArms) {
                worldSetTileUpdate(w, x - 1, y - 1, z, 0, 0);
                worldSetTileUpdate(w, x + 1, y - 1, z, 0, 0);
            } else {
                worldSetTileUpdate(w, x, y - 1, z - 1, 0, 0);
                worldSetTileUpdate(w, x, y - 1, z + 1, 0, 0);
            }
            VillagerGolem* villagerGolem = new VillagerGolem(level);
            villagerGolem->setPlayerCreated(true);
            villagerGolem->moveTo(x + 0.5f, y - 1.95f, z + 0.5f, 0, 0);
            level->addEntity(villagerGolem);
            achievementAward(ACH_BODY_GUARD);

            const int icon = itemFlatIcon(ITEM_SNOWBALL, 0);
            for (int i = 0; i < 120; i++)
                particlesBreakingItem(x + nextDouble(), y - 2 + nextDouble() * 3.9f, z + nextDouble(), icon);
        } else {
            giveBack(w, x, y, z);
            giveBack(w, x, y - 1, z);
            giveBack(w, x, y - 2, z);
            if (xArms) { giveBack(w, x - 1, y - 1, z); giveBack(w, x + 1, y - 1, z); }
            else       { giveBack(w, x, y - 1, z - 1); giveBack(w, x, y - 1, z + 1); }
        }
    }
}
