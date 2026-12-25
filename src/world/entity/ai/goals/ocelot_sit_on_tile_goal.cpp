#include "world/entity/ai/goals/ocelot_sit_on_tile_goal.h"
#include "world/entity/ai/goals/sit_goal.h"
#include "world/entity/animal/ozelot.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/level/tile/entity/chest_tile_entity.h"

static const double SIT_CHANCE = 0.0065f;

OcelotSitOnTileGoal::OcelotSitOnTileGoal(Ozelot* ocelot, float speed)
:   ocelot(ocelot), speed(speed), _tick(0), tryTicks(0), maxTicks(0), tileX(0), tileY(0), tileZ(0) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_JUMP);
}

bool OcelotSitOnTileGoal::canUse() {
    return ocelot->isTame() && !ocelot->isSitting() &&
           Entity::sharedRandom.nextDouble() <= SIT_CHANCE && findNearestTile();
}

bool OcelotSitOnTileGoal::canContinueToUse() {
    return _tick <= maxTicks && tryTicks <= GIVE_UP_TICKS &&
           isValidTarget(ocelot->level, tileX, tileY, tileZ);
}

void OcelotSitOnTileGoal::start() {
    ocelot->getNavigation()->moveTo((float)tileX + 0.5f, tileY + 1, (float)tileZ + 0.5f, speed);
    _tick = 0;
    tryTicks = 0;
    Random& r = Entity::sharedRandom;
    maxTicks = r.nextInt(r.nextInt(SIT_TICKS) + SIT_TICKS) + SIT_TICKS;
    ocelot->getSitGoal()->wantToSit(false);
}

void OcelotSitOnTileGoal::stop() { ocelot->setSitting(false); }

void OcelotSitOnTileGoal::tick() {
    _tick++;
    ocelot->getSitGoal()->wantToSit(false);
    if (ocelot->distanceToSqr(tileX, tileY + 1, tileZ) > 1) {
        ocelot->setSitting(false);
        ocelot->getNavigation()->moveTo((float)tileX + 0.5f, tileY + 1, (float)tileZ + 0.5f, speed);
        tryTicks++;
    } else if (!ocelot->isSitting()) {
        ocelot->setSitting(true);
    } else {
        tryTicks--;
    }
}

bool OcelotSitOnTileGoal::findNearestTile() {
    int y = (int)ocelot->y;
    double distSqr = 2147483647.0;

    for (int x = (int)ocelot->x - SEARCH_RANGE; x < ocelot->x + SEARCH_RANGE; x++) {
        for (int z = (int)ocelot->z - SEARCH_RANGE; z < ocelot->z + SEARCH_RANGE; z++) {
            if (isValidTarget(ocelot->level, x, y, z) && ocelot->level->getTile(x, y + 1, z) == 0) {
                double dist = ocelot->distanceToSqr(x, y, z);
                if (dist < distSqr) {
                    tileX = x; tileY = y; tileZ = z;
                    distSqr = dist;
                }
            }
        }
    }
    return distSqr < 2147483647.0;
}

bool OcelotSitOnTileGoal::isValidTarget(Level* level, int x, int y, int z) {
    int tile = level->getTile(x, y, z);
    int data = level->getData(x, y, z);

    if (tile == BLOCK_CHEST || tile == BLOCK_TRAPPED_CHEST) {
        ChestTileEntity* chest = (ChestTileEntity*)level->getTileEntity(x, y, z);
        if (chest && chest->openCount < 1) return true;
    } else if (tile == BLOCK_FURNACE_LIT) {
        return true;
    } else if (tile == BLOCK_BED && !(data & 8)) {
        return true;
    }
    return false;
}
