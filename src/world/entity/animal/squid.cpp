
#include "world/entity/animal/squid.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/levelgen/gen_level_source.h"
#include "world/item/item.h"
#include "world/item/dye_powder_item.h"
#include "world/entity/item_entity.h"
#include "util/mth.h"
#include <cmath>

static const float PIF = 3.14159265f;

Squid::Squid(Level* level) : WaterAnimal(level) {
    health = getMaxHealth();

    xBodyRot = xBodyRotO = 0.0f;
    zBodyRot = zBodyRotO = 0.0f;
    tentacleMovement = oldTentacleMovement = 0.0f;
    tentacleAngle = oldTentacleAngle = 0.0f;
    speed = 0.0f;
    tentacleSpeed = 0.0f;
    rotateSpeed = 0.0f;
    tx = ty = tz = 0.0f;

    entityRendererId = ER_SQUID_RENDERER;
    setSize(0.95f, 0.95f);
    heightOffset = 0.0f;
    tentacleSpeed = 1 / (sharedRandom.nextFloat() + 1) * 0.2f;
}

int Squid::getEntityTypeId() const { return EntityTypes::IdSquid; }

void Squid::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    int count = sharedRandom.nextInt(3 + playerBonusLevel) + 1;
    for (int i = 0; i < count; i++) spawnAtLocation(ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLACK), 0.0f);
}

void Squid::aiStep() { WaterAnimal::aiStep(); swimStep(false); }
void Squid::swimStep(bool shown) {
    xBodyRotO = xBodyRot;
    zBodyRotO = zBodyRot;

    oldTentacleMovement = tentacleMovement;
    oldTentacleAngle = tentacleAngle;

    tentacleMovement += tentacleSpeed;
    if (tentacleMovement > PIF * 2.0f) {
        tentacleMovement -= PIF * 2.0f;
        if (sharedRandom.nextInt(10) == 0) tentacleSpeed = 1 / (sharedRandom.nextFloat() + 1) * 0.2f;
    }

    if (isInWater()) {
        if (tentacleMovement < PIF) {
            float tentacleScale = tentacleMovement / PIF;
            tentacleAngle = sinf(tentacleScale * tentacleScale * PIF) * PIF * 0.25f;

            if (tentacleScale > .75f) {
                speed = 1.0f;
                rotateSpeed = 1.0f;
            } else {
                rotateSpeed = rotateSpeed * 0.8f;
            }
        } else {
            tentacleAngle = 0.0f;
            speed = speed * 0.9f;
            rotateSpeed = rotateSpeed * 0.99f;
        }

        if (!shown) {
            xd = tx * speed;
            yd = ty * speed;
            zd = tz * speed;
        }

        float horizontalMovement = sqrtf(xd * xd + zd * zd);

        yBodyRot += ((-atan2f(xd, zd) * 180 / PIF) - yBodyRot) * 0.1f;
        yRot = yBodyRot;
        zBodyRot = zBodyRot + PIF * rotateSpeed * 1.5f;
        xBodyRot += ((-atan2f(horizontalMovement, yd) * 180 / PIF) - xBodyRot) * 0.1f;
    } else {
        tentacleAngle = Mth::abs(sinf(tentacleMovement)) * PIF * 0.25f;

        if (!shown) {

            xd = 0.0f;
            yd -= 0.08f;
            yd *= 0.98f;
            zd = 0.0f;
        }

        xBodyRot += (-90 - xBodyRot) * 0.02f;
    }
}

void Squid::travel(float , float ) {
    move(xd, yd, zd);
}

void Squid::updateAi() {
    noActionTime++;

    if (noActionTime > 20 * 5) {
        tx = ty = tz = 0;
    } else if (sharedRandom.nextInt(50) == 0 || !wasInWater || (tx == 0 && ty == 0 && tz == 0)) {
        float angle = sharedRandom.nextFloat() * PIF * 2.0f;
        tx = cosf(angle) * 0.2f;
        ty = -0.1f + sharedRandom.nextFloat() * 0.2f;
        tz = sinf(angle) * 0.2f;
    }
    checkDespawn();
}

bool Squid::canSpawn() {
    return y > 45 && y < gen::LevelSource::SEA_LEVEL && WaterAnimal::canSpawn();
}
