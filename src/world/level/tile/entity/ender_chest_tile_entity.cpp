#include "world/level/tile/entity/ender_chest_tile_entity.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/inventory/player_ender_chest_container.h"
#include <stdlib.h>

static const int EVENT_SET_OPEN_COUNT = 1;

static inline float frand() { return (float)rand() / (float)RAND_MAX; }

EnderChestTileEntity::EnderChestTileEntity()
    : TileEntity(TE_ENDER_CHEST), openness(0), oOpenness(0), openCount(0), tickInterval(0) {
    rendererId = TR_ENDER_CHEST_RENDERER;
}

EnderChestTileEntity::~EnderChestTileEntity() {
    for (int i = 0; i < g_level.playerCount; i++) g_level.players[i]->getEnderChestInventory()->forgetChest(this);
}

void EnderChestTileEntity::tick() {
    TileEntity::tick();

    if (++tickInterval % 20 * 4 == 0) triggerEvent(EVENT_SET_OPEN_COUNT, openCount);

    oOpenness = openness;

    const float speed = 0.10f;
    if (openCount > 0 && openness == 0) {

        level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.chestopen", 0.2f, frand() * 0.1f + 0.9f);
    }
    if ((openCount == 0 && openness > 0) || (openCount > 0 && openness < 1)) {
        const float oldOpen = openness;
        if (openCount > 0) openness += speed;
        else openness -= speed;
        if (openness > 1) openness = 1;
        const float lim = 0.5f;
        if (openness < lim && oldOpen >= lim)
            level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.chestclosed", 0.2f, frand() * 0.1f + 0.9f);
        if (openness < 0) openness = 0;
    }
}

void EnderChestTileEntity::triggerEvent(int b0, int b1) {
    if (b0 == EVENT_SET_OPEN_COUNT) openCount = b1;
}

void EnderChestTileEntity::startOpen() {
    openCount++;
    triggerEvent(EVENT_SET_OPEN_COUNT, openCount);
}

void EnderChestTileEntity::stopOpen() {
    openCount--;
    triggerEvent(EVENT_SET_OPEN_COUNT, openCount);
}

bool EnderChestTileEntity::stillValid(Player* player) {
    if (removed || level->getTileEntity(x, y, z) != this) return false;
    const float dx = player->x - (x + 0.5f), dy = player->y - (y + 0.5f), dz = player->z - (z + 0.5f);
    return dx * dx + dy * dy + dz * dz <= 8 * 8;
}
