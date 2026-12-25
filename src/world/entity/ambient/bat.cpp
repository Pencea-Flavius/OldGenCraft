#include "world/entity/ambient/bat.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include <cmath>

Bat::Bat(Level* level) : Mob(level), hanging(true), hasTarget(false), tx(0), ty(0), tz(0), hangHeadYaw(0) {
    setSize(0.5f, 0.9f);
    heightOffset = 0.0f;
    entityRendererId = ER_BAT_RENDERER;
    health = getMaxHealth();
}

int Bat::getEntityTypeId() const { return EntityTypes::IdBat; }
int Bat::getCreatureBaseType() const { return EntityTypes::BaseAmbient; }

const char* Bat::getAmbientSound() {
    return hanging && sharedRandom.nextInt(4) != 0 ? 0 : "mob.bat.idle";
}

bool Bat::solidAbove() {
    return level->isSolidBlockingTile(Mth::floor(x), (int)y + 1, Mth::floor(z));
}

void Bat::takeOff() {
    hanging = false;
    level->playSound((int)x + 0.5f, (int)y + 0.5f, (int)z + 0.5f, "mob.bat.takeoff", 0.05f,
                     (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
}

void Bat::tick() {
    Mob::tick();
    if (removed) return;
    if (hanging) {
        xd = yd = zd = 0.0f;
        setPos(x, floorf(y) + 1.0f - bbHeight, z);
        yHeadRot = hangHeadYaw;
    } else {
        yd *= 0.6f;
    }
}

void Bat::updateAi() {
    noActionTime++;
    checkDespawn();
    if (removed) return;
    xxa = 0.0f;
    yya = hanging ? 0.0f : 0.5f;

    if (hanging) {
        if (!solidAbove()) { takeOff(); return; }
        if (sharedRandom.nextInt(200) == 0) hangHeadYaw = (float)sharedRandom.nextInt(360);
        if (level->getNearestPlayer(x, y, z, 4.0f)) takeOff();
        return;
    }

    const int bx = (int)x, by = (int)y, bz = (int)z;
    if (hasTarget && (ty < 1 || level->getTile(tx, ty, tz) != BLOCK_AIR)) hasTarget = false;
    const int ddx = tx - bx, ddy = ty - by, ddz = tz - bz;
    if (!hasTarget || sharedRandom.nextInt(30) == 0 || ddx * ddx + ddy * ddy + ddz * ddz < 4) {
        tx = bx + sharedRandom.nextInt(7) - sharedRandom.nextInt(7);
        ty = by + sharedRandom.nextInt(6) - 2;
        tz = bz + sharedRandom.nextInt(7) - sharedRandom.nextInt(7);
        hasTarget = true;
    }
    const float dx = tx + 0.5f - x, dy = ty + 0.1f - y, dz = tz + 0.5f - z;
    #define SIGN(v) ((v) > 0 ? 1.0f : (v) < 0 ? -1.0f : 0.0f)
    xd += (SIGN(dx) * 0.5f - xd) * 0.1f;
    yd += (SIGN(dy) * 0.7f - yd) * 0.1f;
    zd += (SIGN(dz) * 0.5f - zd) * 0.1f;
    #undef SIGN
    yRot += Mth::wrapDegrees(atan2f(zd, xd) * 180.0f / Mth::PI - 90.0f - yRot);
    if (sharedRandom.nextInt(100) == 0 && solidAbove()) hanging = true;
}

bool Bat::hurt(const DamageSource& source, int damage) {
    hanging = false;
    return Mob::hurt(source, damage);
}

bool Bat::canSpawn() {
    const int yt = Mth::floor(bb.y0);
    if (yt >= 63 || sharedRandom.nextBoolean()) return false;
    if (lightRawAt(level->w, Mth::floor(x), yt, Mth::floor(z)) > sharedRandom.nextInt(4)) return false;
    return Mob::canSpawn();
}

void Bat::addAdditonalSaveData(CompoundTag* tag) {
    Mob::addAdditonalSaveData(tag);
    tag->putByte("BatFlags", hanging ? 1 : 0);
}

void Bat::readAdditionalSaveData(CompoundTag* tag) {
    Mob::readAdditionalSaveData(tag);
    hanging = (tag->getByte("BatFlags") & 1) != 0;
}
