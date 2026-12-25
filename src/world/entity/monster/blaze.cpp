
#include "world/entity/monster/blaze.h"
#include "world/entity/fireball.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/level/level.h"
#include "world/item/item.h"
#include "client/renderer/particle.h"
#include "util/mth.h"
#include <cmath>

Blaze::Blaze(Level* level) : Monster(level) {
    health = getMaxHealth();
    entityRendererId = ER_BLAZE_RENDERER;

    fireImmune = true;
    attackDamage = 6;
    xpReward = 10;

    allowedHeightOffset = 0.5f;
    nextHeightOffsetChangeTick = 0;
    attackCounter = 0;
    charged = false;
}

int Blaze::getEntityTypeId() const { return EntityTypes::IdBlaze; }

void Blaze::aiStep() {
    if (!level->isClientSide) {
        if (isInWaterOrRain()) hurt(DamageSource::drown, 1);

        nextHeightOffsetChangeTick--;
        if (nextHeightOffsetChangeTick <= 0) {
            nextHeightOffsetChangeTick = TicksPerSecond * 5;
            allowedHeightOffset = .5f + sharedRandom.nextGaussian() * 3;
        }

        Entity* t = getTarget();
        if (t && (t->y + t->getHeadHeight()) > (this->y + getHeadHeight() + allowedHeightOffset)) {
            yd = yd + (.3f - yd) * .3f;
        }
    }

    if (sharedRandom.nextInt(24) == 0) {
        level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "fire.fire", 1 + sharedRandom.nextFloat(),
                         sharedRandom.nextFloat() * 0.7f + 0.3f);
    }

    if (!onGround && yd < 0) yd *= 0.6f;

    for (int i = 0; i < 2; i++) {
        particlesLargeSmoke(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth,
                            y + sharedRandom.nextFloat() * bbHeight,
                            z + (sharedRandom.nextFloat() - 0.5f) * bbWidth);
    }

    Monster::aiStep();
}

void Blaze::checkHurtTarget(Entity* target, float d) {
    if (attackTime <= 0 && d < 2.0f && target->bb.y1 > bb.y0 && target->bb.y0 < bb.y1) {
        attackTime = 20;
        doHurtTarget(target);
    } else if (d < 30) {
        float xd = target->x - x;
        float yd = (target->bb.y0 + target->bbHeight / 2) - (y + bbHeight / 2);
        float zd = target->z - z;

        if (attackTime == 0) {
            attackCounter++;
            if (attackCounter == 1) {
                attackTime = TicksPerSecond * 3;
                setCharged(true);
            } else if (attackCounter <= 4) {
                attackTime = TicksPerSecond / 3;
            } else {
                attackTime = TicksPerSecond * 5;
                attackCounter = 0;
                setCharged(false);
            }

            if (attackCounter > 1) {
                float sqd = sqrtf(d) * .5f;

                for (int i = 0; i < 1; i++) {
                    SmallFireball* ie = new SmallFireball(level, this,
                        xd + sharedRandom.nextGaussian() * sqd, yd, zd + sharedRandom.nextGaussian() * sqd);
                    ie->y = y + bbHeight / 2 + 0.5f;
                    ie->setPos(ie->x, ie->y, ie->z);
                    ie->xOld = ie->x; ie->yOld = ie->y; ie->zOld = ie->z;
                    level->addEntity(ie);
                }
            }
        }
        yRot = atan2f(zd, xd) * 180 / Mth::PI - 90;

        holdGround = true;
    }
}

int Blaze::getDeathLoot() { return ITEM_BLAZE_ROD; }

void Blaze::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    if (wasKilledByPlayer) {
        int count = sharedRandom.nextInt(2 + playerBonusLevel);
        for (int i = 0; i < count; i++) spawnAtLocation(ITEM_BLAZE_ROD, 1);

        count = sharedRandom.nextInt(3 + playerBonusLevel);
        for (int i = 0; i < count; i++) spawnAtLocation(ITEM_GLOWSTONE_DUST, 1);
    }
}
