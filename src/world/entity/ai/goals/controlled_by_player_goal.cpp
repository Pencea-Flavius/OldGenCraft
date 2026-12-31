
#include "world/entity/ai/goals/controlled_by_player_goal.h"
#include "world/entity/path_finder_mob.h"
#include "world/entity/ai/jump_control.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/entity/animal/pig.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/tile/tile.h"
#include "world/level/pathfinder/node.h"
#include "world/level/pathfinder/path_finder.h"
#include "world/item/fishing_rod_item.h"
#include "client/player/player_state.h"
#include "client/gamemode/gamemode.h"
#include "util/mth.h"
#include <cmath>

static const float PI_F = 3.14159265f;

ControlledByPlayerGoal::ControlledByPlayerGoal(Mob* mob, float maxSpeed, float walkSpeed)
:   mob(mob), maxSpeed(maxSpeed), walkSpeed(walkSpeed),
    speed(0), boosting(false), boostTime(0), boostTimeTotal(0) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_JUMP | CONTROL_LOOK);
}

void ControlledByPlayerGoal::start() {
    speed = 0;

    if (mob->getSpeed() < walkSpeed) mob->setSpeed(walkSpeed);

    ((PathfinderMob*)mob)->getNavigation()->stop();
}

void ControlledByPlayerGoal::stop() {
    boosting = false;
    speed = 0;
}

bool ControlledByPlayerGoal::canUse() {
    LocalPlayer* player = mob->level->isLocalPlayer(mob->rider) ? (LocalPlayer*)mob->rider : 0;
    return mob->isAlive() && player && (boosting || ((Pig*)mob)->canBeControlledByRider());
}

void ControlledByPlayerGoal::tick() {
    LocalPlayer* player = (LocalPlayer*)mob->rider;
    if (!mob->level->isLocalPlayer(player)) return;
    PathfinderMob* pig = (PathfinderMob*)mob;

    float yrd = Mth::wrapDegrees(player->yRot - mob->yRot) * 0.5f;
    if (yrd > 5) yrd = 5;
    if (yrd < -5) yrd = -5;

    mob->yRot = Mth::wrapDegrees(mob->yRot + yrd);
    if (speed < maxSpeed) speed += (maxSpeed - speed) * 0.01f;
    if (speed > maxSpeed) speed = maxSpeed;

    int x = Mth::floor(mob->x);
    int y = Mth::floor(mob->y);
    int z = Mth::floor(mob->z);
    float moveSpeed = speed;
    if (boosting) {
        if (boostTime++ > boostTimeTotal) {
            boosting = false;
        }
        moveSpeed += moveSpeed * 1.15f * sinf((float)boostTime / boostTimeTotal * PI_F);
    }

    float friction = 0.91f;
    if (mob->onGround) {
        friction = 0.6f * 0.91f;
        int t = mob->level->getTile(x, y, z);
        if (t > 0) {
            friction = Tile::tiles[t]->slipperiness * 0.91f;
        }
    }
    float friction2 = (0.6f * 0.6f * 0.91f * 0.91f * 0.6f * 0.91f) / (friction * friction * friction);
    float sn = sinf(pig->yRot * PI_F / 180);
    float cs = cosf(pig->yRot * PI_F / 180);
    float aproxSpeed = pig->getSpeed() * friction2;
    float dist = (float)((int)moveSpeed > 1 ? (int)moveSpeed : 1);
    dist = aproxSpeed / dist;
    float normMoveSpeed = moveSpeed * dist;
    float xa = -(normMoveSpeed * sn);
    float za = normMoveSpeed * cs;

    if (fabsf(xa) > fabsf(za)) {
        if (xa < 0) xa -= mob->bbWidth / 2.0f;
        if (xa > 0) xa += mob->bbWidth / 2.0f;
        za = 0;
    } else {
        xa = 0;
        if (za < 0) za -= mob->bbWidth / 2.0f;
        if (za > 0) za += mob->bbWidth / 2.0f;
    }

    int xt = Mth::floor(mob->x + xa);
    int zt = Mth::floor(mob->z + za);

    const Node size(Mth::floor(mob->bbWidth + 1), Mth::floor(mob->bbHeight + PLAYER_H + 1),
                    Mth::floor(mob->bbWidth + 1));

    if (x != xt || z != zt) {

        if (PathFinder::isFree(mob->level, xt, y, zt, &size, false, true) == PathFinder::TYPE_BLOCKED
            && PathFinder::isFree(mob->level, x, y + 1, z, &size, false, true) == PathFinder::TYPE_OPEN
            && PathFinder::isFree(mob->level, xt, y + 1, zt, &size, false, true) == PathFinder::TYPE_OPEN) {
            pig->getJumpControl()->jump();
        }
    }

    const bool instabuild = g_gameMode && g_gameMode->isCreative();
    if (!instabuild && speed >= maxSpeed * 0.5f && Entity::sharedRandom.nextFloat() < 0.006f && !boosting) {
        ItemInstance* carriedItem = player->inventory->getSelected();
        if (carriedItem && !carriedItem->isNull() && carriedItem->id == ITEM_CARROT_ON_A_STICK) {

            CarrotOnAStickItem::hurtAndReplace(player, 1);
        }
    }

    mob->travel(0, moveSpeed);
}

bool ControlledByPlayerGoal::isBoosting() {
    return boosting;
}

void ControlledByPlayerGoal::boost() {
    boosting = true;
    boostTime = 0;
    boostTimeTotal = Entity::sharedRandom.nextInt(MAX_BOOST_TIME + MIN_BOOST_TIME + 1) + MIN_BOOST_TIME;
}

bool ControlledByPlayerGoal::canBoost() {
    return !isBoosting() && speed > maxSpeed * 0.3f;
}
