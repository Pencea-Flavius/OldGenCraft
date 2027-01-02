#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/item/spawn_egg_item.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "net/net_game.h"
#include "world/item/item_instance.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/mob_category.h"
#include "client/gui/hud.h"
#include "gpu/item_icons.h"
#include <cstdlib>

extern Level g_level;

SpawnEggItem::SpawnEggItem() : Item(ITEM_SPAWN_EGG) {
    maxStackSize = 64;
}

int SpawnEggItem::getIcon(short ) const { return II_SPAWN_EGG_BASE; }

static void spawnEggRefused(int why) {
    switch (why) {
        case MobCap::TOO_MANY_ANIMALS:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "Pigs, Sheep and Cows has been reached.");
            break;
        case MobCap::TOO_MANY_CHICKENS:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "Chickens in a world has been reached.");
            break;
        case MobCap::TOO_MANY_ENEMIES:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "enemies in a world has been reached.");
            break;
        case MobCap::TOO_MANY_MOOSHROOMS:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "Mooshrooms has been reached.");
            break;
        case MobCap::TOO_MANY_WOLVES:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "Wolves in a world has been reached.");
            break;
        case MobCap::TOO_MANY_SQUID:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "Squid in a world has been reached.");
            break;
        case MobCap::TOO_MANY_BATS:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "Bats in a world has been reached.");
            break;
        case MobCap::TOO_MANY_VILLAGERS:
            hudChatMessage("Can't use Spawn Egg at the moment. The maximum number of "
                           "villagers in a world has been reached.");
            break;
        case MobCap::PEACEFUL:
            hudChatMessage("You can't spawn this creature while the difficulty "
                           "is set to Peaceful.");
            break;
        case MobCap::NO_ROOM:

            hudChatMessage("Can't use Spawn Egg at the moment. There is no room "
                           "left for more entities.");
            break;
    }
}

static const int MAX_ACTIVE_SPAWNERS = 4;
static int activeSpawnersInSection(int x, int y, int z) {
    int n = 0;
    for (TileEntity* te : g_level.tileEntities)
        if (te && !te->removed && te->type == TE_MOB_SPAWNER && (te->x >> 4) == (x >> 4) &&
            (te->y >> 4) == (y >> 4) && (te->z >> 4) == (z >> 4) && !((MobSpawnerTileEntity*)te)->getEntityId().empty())
            n++;
    return n;
}

bool SpawnEggItem::useOn(ItemInstance* item, Player* player, World* world,
                         int x, int y, int z, int face, float, float, float) {
    if (face < 0 || face > 5) return true;

    if (worldBlock(world, x, y, z) == BLOCK_MOB_SPAWNER) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_MOB_SPAWNER && item) {
            MobSpawnerTileEntity* sp = (MobSpawnerTileEntity*)te;
            if (sp->getEntityId().empty() && activeSpawnersInSection(x, y, z) >= MAX_ACTIVE_SPAWNERS) {
                hudChatMessage("Can't use Spawn Egg here. The maximum number of active Monster Spawners "
                               "in this area has been reached.");
                return true;
            }
            if (sp->setEntityType(item->data)) { if (g_netHost || g_netClient) netTileChanged(x, y, z); return true; }
        }
    }

    int nx = x + kFaceNeighbor[face][0];
    int ny = y + kFaceNeighbor[face][1];
    int nz = z + kFaceNeighbor[face][2];

    int mobType = item ? item->data : 0;

    int why = MobCap::OK;
    if (!g_level.canCreateMore(mobType, Level::SPAWN_EGG, &why)) {
        spawnEggRefused(why);
        return true;
    }

    Mob* m = MobFactory::createMob(mobType, &g_level);
    if (!m) {
        spawnEggRefused(MobCap::NO_ROOM);
        return true;
    }

    float yo = (face == F_TOP && isFence(worldBlock(world, x, y, z))) ? 0.5f : 0.0f;
    m->moveTo(nx + 0.5f, (float)ny + yo, nz + 0.5f, (float)(rand() % 360), 0.0f);

    m->setDespawnProtected();
    g_level.addEntity(m);
    m->finalizeMobSpawn();
    if (player) player->inventory->consumeSelected();
    return true;
}
