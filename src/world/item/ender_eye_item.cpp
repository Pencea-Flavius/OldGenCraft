#include "world/item/ender_eye_item.h"
#include "world/item/item_instance.h"
#include "world/entity/eye_of_ender_signal.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/level/tile/entity/comparator_tile_entity.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/dimension.h"
#include "world/level/chunk/chunk.h"
#include "world/direction.h"
#include "client/renderer/particle.h"
#include <stdlib.h>

static const int EYE_BIT = 4;
static inline bool hasEye(int data) { return (data & EYE_BIT) != 0; }
static inline float rnd() { return (float)rand() / (float)RAND_MAX; }

bool EnderEyeItem::useOn(ItemInstance* instance, Player*, World* level, int x, int y, int z, int,
                         float, float, float) {
    const int targetType = worldBlock(level, x, y, z);
    const int targetData = worldData(level, x, y, z);
    if (targetType != BLOCK_END_PORTAL_FRAME || hasEye(targetData)) return false;

    worldSetData(level, x, y, z, (unsigned char)(targetData + EYE_BIT));
    if (ComparatorTileEntity::count) comparatorSourceChanged(level, x, y, z);
    instance->count--;

    for (int i = 0; i < 16; i++) {
        const float xp = x + (5.0f + rnd() * 6.0f) / 16.0f;
        const float yp = y + 13.0f / 16.0f;
        const float zp = z + (5.0f + rnd() * 6.0f) / 16.0f;
        particlesSmoke(xp, yp, zp, 0, 0, 0);
    }

    const int direction = targetData & 3;

    int min = 0, max = 0;
    bool firstFound = false, valid = true;
    const int rightHandDirection = Direction::DIRECTION_CLOCKWISE[direction];
    for (int offset = -2; offset <= 2; offset++) {
        const int testX = x + Direction::STEP_X[rightHandDirection] * offset;
        const int testZ = z + Direction::STEP_Z[rightHandDirection] * offset;
        if (worldBlock(level, testX, y, testZ) == BLOCK_END_PORTAL_FRAME) {
            if (!hasEye(worldData(level, testX, y, testZ))) { valid = false; break; }
            max = offset;
            if (!firstFound) { min = offset; firstFound = true; }
        }
    }

    if (valid && max == min + 2) {

        for (int offset = min; offset <= max; offset++) {
            int testX = x + Direction::STEP_X[rightHandDirection] * offset;
            int testZ = z + Direction::STEP_Z[rightHandDirection] * offset;
            testX += Direction::STEP_X[direction] * 4;
            testZ += Direction::STEP_Z[direction] * 4;
            if (worldBlock(level, testX, y, testZ) != BLOCK_END_PORTAL_FRAME ||
                !hasEye(worldData(level, testX, y, testZ))) { valid = false; break; }
        }

        for (int side = (min - 1); side <= (max + 1); side += 4) {
            for (int offset = 1; offset <= 3; offset++) {
                int testX = x + Direction::STEP_X[rightHandDirection] * side;
                int testZ = z + Direction::STEP_Z[rightHandDirection] * side;
                testX += Direction::STEP_X[direction] * offset;
                testZ += Direction::STEP_Z[direction] * offset;
                if (worldBlock(level, testX, y, testZ) != BLOCK_END_PORTAL_FRAME ||
                    !hasEye(worldData(level, testX, y, testZ))) { valid = false; break; }
            }
        }
        if (valid) {

            for (int px = min; px <= max; px++)
                for (int pz = 1; pz <= 3; pz++) {
                    int targetX = x + Direction::STEP_X[rightHandDirection] * px;
                    int targetZ = z + Direction::STEP_Z[rightHandDirection] * px;
                    targetX += Direction::STEP_X[direction] * pz;
                    targetZ += Direction::STEP_Z[direction] * pz;
                    worldSetTileUpdate(level, targetX, y, targetZ, BLOCK_END_PORTAL, 0);
                }
            worldUpdateLights(level);
        }
    }
    return true;
}

void EnderEyeItem::use(ItemInstance* instance, Player* player, World* world) {
    const BlockHit hr = worldPick(world, player->x, player->y, player->z, player->yRot, player->xRot, 5.0f);
    if (hr.hit && worldBlock(world, hr.x, hr.y, hr.z) == BLOCK_END_PORTAL_FRAME) return;

    if (g_dimension != DIM_OVERWORLD || !g_level.hasStronghold) return;
    if (!Entity::hasFreeSlot()) return;

    EyeOfEnderSignal* eye = new EyeOfEnderSignal(&g_level, player->x, player->y, player->z);
    eye->signalTo((float)(g_level.xStronghold << 4), (int)player->y, (float)(g_level.zStronghold << 4));
    g_level.addEntity(eye);

    g_level.playSound(player, "random.bow", 0.5f, 0.4f / (rnd() * 0.4f + 0.8f));

    g_level.playSound((float)(int)player->x, (float)(int)player->y, (float)(int)player->z, "random.bow", 1.0f, 1.2f);
    if (!player->inventory->isCreative()) instance->count--;
}
