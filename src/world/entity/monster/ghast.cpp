
#include "client/achievements.h"
#include "world/entity/monster/ghast.h"
#include "world/entity/fireball.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/difficulty.h"
#include "world/item/item.h"
#include "util/mth.h"
#include <cmath>

Ghast::Ghast(Level* level) : FlyingMob(level) {

    floatDuration = 0;
    xpReward = 5;
    target = 0;
    retargetTime = 0;
    oCharge = 0;
    charge = 0;
    charging = false;
    xTarget = yTarget = zTarget = 0.0f;

    health = getMaxHealth();
    entityRendererId = ER_GHAST_RENDERER;
    setSize(4, 4);
    fireImmune = true;
    heightOffset = 0.0f;
}

int Ghast::getEntityTypeId() const { return EntityTypes::IdGhast; }
int Ghast::getCreatureBaseType() const { return EntityTypes::BaseEnemy; }

bool Ghast::hurt(const DamageSource& source, int dmg) {
    if (source.is(DamageSource::Fireball)) {
        Entity* by = source.getEntity();
        if (by && by->isPlayer()) {

            FlyingMob::hurt(source, 1000);
            if (achievementsIsLocalPlayer(by)) achievementAward(ACH_GHAST);
            return true;
        }
    }
    return FlyingMob::hurt(source, dmg);
}

void Ghast::updateAi() {
    if (!level->isClientSide && level->getDifficulty() == Difficulty::PEACEFUL) remove();
    checkDespawn();

    oCharge = charge;
    float xd = xTarget - x;
    float yd = yTarget - y;
    float zd = zTarget - z;

    float dd = xd * xd + yd * yd + zd * zd;

    if (dd < 1 * 1 || dd > 60 * 60) {
        xTarget = x + (sharedRandom.nextFloat() * 2 - 1) * 16;
        yTarget = y + (sharedRandom.nextFloat() * 2 - 1) * 16;
        zTarget = z + (sharedRandom.nextFloat() * 2 - 1) * 16;
    }

    if (floatDuration-- <= 0) {
        floatDuration += sharedRandom.nextInt(5) + 2;

        dd = sqrtf(dd);

        if (canReach(xTarget, yTarget, zTarget, dd)) {
            this->xd += xd / dd * 0.1f;
            this->yd += yd / dd * 0.1f;
            this->zd += zd / dd * 0.1f;
        } else {
            xTarget = x;
            yTarget = y;
            zTarget = z;
        }
    }

    if (target && (!level->isLocalPlayer(target) || !target->isAlive())) target = 0;
    if (!target || retargetTime-- <= 0) {
        target = level->getNearestAttackablePlayer(this, 100);
        if (target) retargetTime = 20;
    }

    const float maxDist = 64.0f;
    if (target && ((Entity*)target)->distanceToSqr(this) < maxDist * maxDist) {
        Entity* t = (Entity*)target;
        float xdd = t->x - x;
        float ydd = (t->bb.y0 + t->bbHeight / 2) - (y + bbHeight / 2);
        float zdd = t->z - z;
        yBodyRot = yRot = -atan2f(xdd, zdd) * 180 / Mth::PI;

        if (canSee(t)) {
            if (charge == 10) {

                level->playSound((int)x + 0.5f, (int)y + 0.5f, (int)z + 0.5f, "mob.ghast.charge", 2.0f,
                                 (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
            }
            charge++;
            if (charge == 20) {

                level->playSound((int)x + 0.5f, (int)y + 0.5f, (int)z + 0.5f, "mob.ghast.fireball", 2.0f,
                                 (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
                Fireball* ie = new Fireball(level, this, xdd, ydd, zdd);
                const float d = 4;

                float vx = -sinf(yRot * Mth::PI / 180) * cosf(xRot * Mth::PI / 180);
                float vz =  cosf(yRot * Mth::PI / 180) * cosf(xRot * Mth::PI / 180);
                ie->x = x + vx * d;
                ie->y = y + bbHeight / 2 + 0.5f;
                ie->z = z + vz * d;
                ie->setPos(ie->x, ie->y, ie->z);
                ie->xOld = ie->x; ie->yOld = ie->y; ie->zOld = ie->z;
                level->addEntity(ie);
                charge = -40;
            }
        } else {
            if (charge > 0) charge--;
        }
    } else {
        yBodyRot = yRot = -atan2f(this->xd, this->zd) * 180 / Mth::PI;
        if (charge > 0) charge--;
    }

    charging = charge > 10;
}

bool Ghast::canReach(float , float , float , float dist) {
    float xd = (xTarget - x) / dist;
    float yd = (yTarget - y) / dist;
    float zd = (zTarget - z) / dist;

    AABB b = bb;
    for (int d = 1; d < dist; d++) {
        b = b.cloneMove(xd, yd, zd);
        if (!level->getCubes(this, b).empty()) return false;
    }
    return true;
}

int Ghast::getDeathLoot() { return ITEM_GUNPOWDER; }

void Ghast::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    int count = sharedRandom.nextInt(2) + sharedRandom.nextInt(1 + playerBonusLevel);
    for (int i = 0; i < count; i++) spawnAtLocation(ITEM_GHAST_TEAR, 1);
    count = sharedRandom.nextInt(3) + sharedRandom.nextInt(1 + playerBonusLevel);
    for (int i = 0; i < count; i++) spawnAtLocation(ITEM_GUNPOWDER, 1);
}

bool Ghast::canSpawn() {
    return sharedRandom.nextInt(20) == 0 && FlyingMob::canSpawn() &&
           level->getDifficulty() > Difficulty::PEACEFUL;
}
