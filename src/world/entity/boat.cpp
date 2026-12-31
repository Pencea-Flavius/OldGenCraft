
#include "world/entity/boat.h"
#include "client/gamemode/gamemode.h"
#include "client/renderer/particle.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/tile/material.h"
#include "world/item/item.h"
#include "util/mth.h"
#include <cmath>

const float Boat::MAX_SPEED           = 0.35f;
const float Boat::MAX_COLLISION_SPEED = MAX_SPEED * 0.75f;
const float Boat::MIN_ACCELERATION    = 0.07f;
const float Boat::MAX_ACCELERATION    = 0.35f;

int Boat::liveCount = 0;

static const float PIF = 3.14159265f;

void Boat::init() {
    acceleration = MIN_ACCELERATION;
    blocksBuilding = true;
    setSize(1.5f, 0.6f);
    heightOffset = bbHeight / 2.0f;

    makeStepSound = false;
    entityRendererId = ER_BOAT_RENDERER;
    hurtTime = 0; hurtDir = 1; damage = 0;
    liveCount++;
}

Boat::Boat(Level* level) : super(level) { init(); }

Boat::Boat(Level* level, float px, float py, float pz) : super(level) {
    init();
    setPos(px, py + heightOffset, pz);
    xd = yd = zd = 0.0f;
    xo = px; yo = py; zo = pz;

    xOld = x; yOld = y; zOld = z;
}

Boat::~Boat() { liveCount--; }

int Boat::getEntityTypeId() const { return EntityTypes::IdBoat; }
EntityRendererId Boat::queryEntityRenderer() { return ER_BOAT_RENDERER; }

bool Boat::hurt(const DamageSource& source, int hurtDamage) {
    if (removed) return true;

    hurtDir = -hurtDir;
    hurtTime = 10;

    if (rider && rider == source.getEntity()) hurtDamage += 1;

    damage += hurtDamage * 10;
    markHurt();

    Entity* by = source.getEntity();
    if (by && by->isPlayer() && g_gameMode && g_gameMode->isCreative()) damage = 100;

    if (damage > 20 * 2) {
        if (rider) rider->ride(0);
        spawnAtLocation(ITEM_BOAT, 1, 0);
        remove();
    }
    return true;
}

void Boat::tick() {

    xOld = x; yOld = y; zOld = z;

    super::tick();
    if (hurtTime > 0) hurtTime--;
    if (damage > 0) damage--;
    xo = x;
    yo = y;
    zo = z;

    const int steps = 5;
    float waterPercentage = 0;
    for (int i = 0; i < steps; i++) {
        float y0 = bb.y0 + (bb.y1 - bb.y0) * (i + 0) / steps - 2 / 16.0f;
        float y1 = bb.y0 + (bb.y1 - bb.y0) * (i + 1) / steps - 2 / 16.0f;
        AABB bb2(bb.x0, y0, bb.z0, bb.x1, y1, bb.z1);
        if (level->containsLiquid(bb2, Material::water))
            waterPercentage += 1.0f / steps;
    }

    float lastSpeed = sqrtf(xd * xd + zd * zd);
    if (lastSpeed > MAX_COLLISION_SPEED) {
        float xa = cosf(yRot * PIF / 180);
        float za = sinf(yRot * PIF / 180);

        for (int i = 0; i < 1 + lastSpeed * 60; i++) {
            float side = (sharedRandom.nextFloat() * 2 - 1);
            float side2 = (sharedRandom.nextInt(2) * 2 - 1) * 0.7f;
            if (sharedRandom.nextInt(2) == 0) {
                float xx = x - xa * side * 0.8f + za * side2;
                float zz = z - za * side * 0.8f - xa * side2;
                particlesSplash(xx, y - 2 / 16.0f, zz, +xd, yd, +zd);
            } else {
                float xx = x + xa + za * side * 0.7f;
                float zz = z + za - xa * side * 0.7f;
                particlesSplash(xx, y - 2 / 16.0f, zz, +xd, yd, +zd);
            }
        }
    }

    if (waterPercentage < 1) {
        float bob = waterPercentage * 2 - 1;
        yd += 0.04f * bob;
    } else {
        if (yd < 0) yd /= 2;
        yd += 0.007f;
    }

    if (rider) {
        xd += rider->xd * acceleration;
        zd += rider->zd * acceleration;
    }

    float curSpeed = sqrtf(xd * xd + zd * zd);

    if (curSpeed > MAX_SPEED) {
        float ratio = MAX_SPEED / curSpeed;
        xd *= ratio;
        zd *= ratio;
        curSpeed = MAX_SPEED;
    }

    if (curSpeed > lastSpeed && acceleration < MAX_ACCELERATION) {
        acceleration += (MAX_ACCELERATION - acceleration) / 35;
        if (acceleration > MAX_ACCELERATION) acceleration = MAX_ACCELERATION;
    } else {
        acceleration -= (acceleration - MIN_ACCELERATION) / 35;
        if (acceleration < MIN_ACCELERATION) acceleration = MIN_ACCELERATION;
    }

    if (onGround) {
        xd *= 0.5f;
        yd *= 0.5f;
        zd *= 0.5f;
    }
    move(xd, yd, zd);

    if (horizontalCollision && lastSpeed > 0.20f) {
        remove();
        for (int i = 0; i < 3; i++) spawnAtLocation(BLOCK_PLANKS, 1, 0);
        for (int i = 0; i < 2; i++) spawnAtLocation(ITEM_STICK, 1, 0);
    } else {
        xd *= 0.99f;
        yd *= 0.95f;
        zd *= 0.99f;
    }

    xRot = 0;
    float yRotT = yRot;
    float xDiff = xo - x;
    float zDiff = zo - z;
    if (xDiff * xDiff + zDiff * zDiff > 0.001f)
        yRotT = atan2f(zDiff, xDiff) * 180 / PIF;

    float rotDiff = Mth::wrapDegrees(yRotT - yRot);
    if (rotDiff > 20) rotDiff = 20;
    if (rotDiff < -20) rotDiff = -20;

    yRot += rotDiff;

    yRot = fmodf(yRot, 360.0f);
    xRot = fmodf(xRot, 360.0f);

    static EntityList entities;
    level->getEntities(this, bb.grow(0.2f, 0, 0.2f), entities);
    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (e != rider && e->isPushable() && e->getEntityTypeId() == EntityTypes::IdBoat)
            e->push(this);
    }

    for (int i = 0; i < 4; i++) {
        int xx = Mth::floor(x + ((i % 2) - 0.5f) * 0.8f);
        int zz = Mth::floor(z + ((i / 2) - 0.5f) * 0.8f);

        for (int j = 0; j < 2; j++) {
            int yy = Mth::floor(y) + j;
            int tile = level->getTile(xx, yy, zz);
            int data = level->getData(xx, yy, zz);

            if (tile == BLOCK_TOPSNOW) {
                level->setTile(xx, yy, zz, 0);
            } else if (tile == BLOCK_WATERLILY) {
                worldSpawnResources(level->w, xx, yy, zz, BLOCK_WATERLILY, data, 0.3f);
                level->setTile(xx, yy, zz, 0);
            }
        }
    }

    if (rider && rider->removed) { rider->riding = 0; rider = 0; }

    positionRider(false);
}

void Boat::positionRider(bool ) {
    if (!rider) return;

    float xa = cosf(yRot * PIF / 180) * 0.4f;
    float za = sinf(yRot * PIF / 180) * 0.4f;
    rider->setPos(x + xa, y + getRideHeight() + rider->getRidingHeight(), z + za);
}

void Boat::addAdditonalSaveData(CompoundTag*) {}
void Boat::readAdditionalSaveData(CompoundTag*) {}

bool Boat::interact() {
    Entity* player = level ? (Entity*)level->player : 0;
    if (!player) return false;
    if (rider == player) { player->ride(0); return true; }
    if (rider && rider != player && rider->isPlayer()) return true;

    if (rider) rider->riding = 0;
    player->ride(this);
    return true;
}
