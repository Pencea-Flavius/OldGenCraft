
#include "world/level/game_options.h"
#include "world/entity/fireball.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/mob.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/fire.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"
#include "util/mth.h"
#include <cmath>

static const float RAD = 180.0f / Mth::PI;
static const float DEG = Mth::PI / 180.0f;

void Fireball::_init() {
    xTile = -1;
    yTile = -1;
    zTile = -1;
    lastTile = 0;
    inGround = false;
    flightTime = 0;

    life = 0;
    ownerId = 0;
    xPower = 0.0f;
    yPower = 0.0f;
    zPower = 0.0f;
    entityRendererId = ER_FIREBALL_RENDERER;
}

void Fireball::setPower(float xa, float ya, float za) {
    float dd = sqrtf(xa * xa + ya * ya + za * za);
    if (dd == 0.0f) {
        xPower = yPower = zPower = 0.0f;
    } else {
        xPower = xa / dd * 0.10f;
        yPower = ya / dd * 0.10f;
        zPower = za / dd * 0.10f;
    }
}

Fireball::Fireball(Level* level) : Entity(level) {
    _init();
    setSize(16 / 16.0f, 16 / 16.0f);
}

bool Fireball::shouldRenderAtSqrDistance(float distance) {
    float size = (bb.x1 - bb.x0 + bb.y1 - bb.y0 + bb.z1 - bb.z0) / 3.0f * 4;
    size *= 64.0f;
    return distance < size * size;
}

Fireball::Fireball(Level* level, float x, float y, float z, float xa, float ya, float za) : Entity(level) {
    _init();
    setSize(16 / 16.0f, 16 / 16.0f);
    moveTo(x, y, z, yRot, xRot);
    setPos(x, y, z);
    setPower(xa, ya, za);
}

Fireball::Fireball(Level* level, Mob* mob, float xa, float ya, float za) : Entity(level) {
    _init();
    ownerId = mob->entityId;
    setSize(16 / 16.0f, 16 / 16.0f);
    moveTo(mob->x, mob->y, mob->z, mob->yRot, mob->xRot);
    setPos(x, y, z);
    heightOffset = 0;

    xd = yd = zd = 0.0f;

    xa += sharedRandom.nextGaussian() * 0.4f;
    ya += sharedRandom.nextGaussian() * 0.4f;
    za += sharedRandom.nextGaussian() * 0.4f;
    setPower(xa, ya, za);
}

int Fireball::getEntityTypeId() const { return EntityTypes::IdFireball; }

void Fireball::addTrailParticle(float px, float py, float pz, float xa, float ya, float za) {
    particlesSmoke(px, py, pz, xa, ya, za);
}

Entity* Fireball::getOwner() const {
    return ownerId ? level->getEntity(ownerId) : 0;
}

void Fireball::tick() {
    xOld = x; yOld = y; zOld = z;

    if (!level->isClientSide) {
        if ((ownerId != 0 && !getOwner()) || y < 0 || y >= WORLD_H ||
            !worldChunkSettled(level->w, (int)x >> 4, (int)z >> 4)) {
            remove();
            return;
        }

        const WorldBox in = worldBoxAt((int)x);
        if (x <= in.x0 || x >= in.x1 - 1 || z <= in.z0 || z >= in.z1 - 1) {
            remove();
            return;
        }
    }

    baseTick();

    if (shouldBurn()) setOnFire(1);

    if (inGround) {
        int tile = worldBlock(level->w, xTile, yTile, zTile);
        if (tile == lastTile) {
            life++;
            if (life == TicksPerSecond * 30) remove();
            return;
        } else {
            inGround = false;
            xd *= sharedRandom.nextFloat() * 0.2f;
            yd *= sharedRandom.nextFloat() * 0.2f;
            zd *= sharedRandom.nextFloat() * 0.2f;
            life = 0;
            flightTime = 0;
        }
    } else {
        flightTime++;
    }

    BlockHit tileHit = worldClip(level->w, x, y, z, x + xd, y + yd, z + zd, false);
    float tx = x + xd, ty = y + yd, tz = z + zd;
    if (tileHit.hit) {
        tx = tileHit.x + tileHit.clickX;
        ty = tileHit.y + tileHit.clickY;
        tz = tileHit.z + tileHit.clickZ;
    }
    Entity* hitEntity = 0;
    float sx = tx - x, sy = ty - y, sz = tz - z;
    float dist = sqrtf(sx * sx + sy * sy + sz * sz);
    if (dist > 1e-6f) {
        float ux = sx / dist, uy = sy / dist, uz = sz / dist;
        static EntityList objects;
        level->getEntities(this, bb.expand(xd, yd, zd).grow(1, 1, 1), objects);
        float nearest = 0, t;
        const float rr = 0.3f;
        for (size_t i = 0; i < objects.size(); i++) {
            Entity* e = objects[i];
            if (e->removed || !e->isPickable() || e->entityId == ownerId) continue;
            if (e->bb.grow(rr, rr, rr).clip(x, y, z, ux, uy, uz, dist, t) &&
                (t < nearest || nearest == 0)) {
                hitEntity = e;
                nearest = t;
            }
        }

        for (int i = 0; i < level->playerCount; i++) {
        LocalPlayer* p = level->players[i];
        if (p->isAlive() && p->entityId != ownerId &&
            p->bb.grow(rr, rr, rr).clip(x, y, z, ux, uy, uz, dist, t) &&
            (t < nearest || nearest == 0)) {
            hitEntity = p;
            nearest = t;
        }
        }
    }

    if (hitEntity) onHit(hitEntity, 0);
    else if (tileHit.hit) onHit(0, &tileHit);

    x += xd;
    y += yd;
    z += zd;

    float sd = sqrtf(xd * xd + zd * zd);
    yRot = atan2f(xd, zd) * RAD;
    xRot = atan2f(yd, sd) * RAD;

    while (xRot - xRotO < -180) xRotO -= 360;
    while (xRot - xRotO >= 180) xRotO += 360;
    while (yRot - yRotO < -180) yRotO -= 360;
    while (yRot - yRotO >= 180) yRotO += 360;

    xRot = xRotO + (xRot - xRotO) * 0.2f;
    yRot = yRotO + (yRot - yRotO) * 0.2f;

    float inertia = getInertia();
    if (isInWater()) {
        for (int i = 0; i < 4; i++) {
            float s = 1 / 4.0f;
            particlesBubble(x - xd * s, y - yd * s, z - zd * s, xd, yd, zd);
        }
        inertia = 0.80f;
    }

    xd += xPower;
    yd += yPower;
    zd += zPower;
    xd *= inertia;
    yd *= inertia;
    zd *= inertia;

    if (!level->isClientSide) {
        if (fabsf(xd) < 0.002f && fabsf(yd) < 0.002f && fabsf(zd) < 0.002f) {
            xd = yd = zd = 0.0f;
            remove();
        }
    }

    addTrailParticle(x, y + 0.5f, z, 0, 0.01f, 0);

    setPos(x, y, z);
}

void Fireball::onHit(Entity* hitEntity, const BlockHit* ) {
    if (!level->isClientSide) {
        if (hitEntity) hitEntity->hurt(DamageSource::fireball(this, getOwner()), 6);

        worldExplode(level->w, x, y, z, 1, false, true, 0, gameRule(RULE_MOB_GRIEFING));

        remove();
    }
}

void Fireball::addAdditonalSaveData(CompoundTag* tag) {
    tag->putShort("xTile", (short)xTile);
    tag->putShort("yTile", (short)yTile);
    tag->putShort("zTile", (short)zTile);
    tag->putByte("inTile", (char)lastTile);
    tag->putByte("inGround", (char)(inGround ? 1 : 0));
    tag->put("direction", floatList(xd, yd, zd));
}

void Fireball::readAdditionalSaveData(CompoundTag* tag) {
    xTile = tag->getShort("xTile");
    yTile = tag->getShort("yTile");
    zTile = tag->getShort("zTile");
    lastTile = tag->getByte("inTile") & 0xff;
    inGround = tag->getByte("inGround") == 1;

    if (tag->contains("direction")) {
        ListTag* d = tag->getList("direction");
        xd = d->getFloat(0);
        yd = d->getFloat(1);
        zd = d->getFloat(2);
    } else {
        remove();
    }
}

bool Fireball::hurt(const DamageSource& source, int ) {
    markHurt();

    Entity* e = source.getEntity();
    if (e) {

        if (e->isMob()) {
            float lx, ly, lz;
            const float cp = cosf(e->xRot * DEG), sp = sinf(e->xRot * DEG);
            const float cy = cosf(e->yRot * DEG), sy = sinf(e->yRot * DEG);
            if (level->isLocalPlayer(e)) {

                lx = -cp * sy; ly = sp; lz = cp * cy;
            } else {

                lx = -cp * sy; ly = -sp; lz = cp * cy;
            }
            xd = lx;
            yd = ly;
            zd = lz;
            xPower = xd * 0.1f;
            yPower = yd * 0.1f;
            zPower = zd * 0.1f;
            ownerId = e->entityId;
        }
        return true;
    }
    return false;
}

SmallFireball::SmallFireball(Level* level) : Fireball(level) {
    setSize(5 / 16.0f, 5 / 16.0f);
    entityRendererId = ER_SMALL_FIREBALL_RENDERER;
}

SmallFireball::SmallFireball(Level* level, Mob* mob, float xa, float ya, float za)
    : Fireball(level, mob, xa, ya, za) {
    setSize(5 / 16.0f, 5 / 16.0f);
    entityRendererId = ER_SMALL_FIREBALL_RENDERER;
}

SmallFireball::SmallFireball(Level* level, float x, float y, float z, float xa, float ya, float za)
    : Fireball(level, x, y, z, xa, ya, za) {
    setSize(5 / 16.0f, 5 / 16.0f);
    entityRendererId = ER_SMALL_FIREBALL_RENDERER;
}

int SmallFireball::getEntityTypeId() const { return EntityTypes::IdSmallFireball; }

void SmallFireball::onHit(Entity* hitEntity, const BlockHit* tileHit) {
    if (!level->isClientSide) {
        if (hitEntity) {
            if (!hitEntity->isFireImmune() && hitEntity->hurt(DamageSource::fireball(this, getOwner()), 5)) hitEntity->setOnFire(5);
        } else if (tileHit) {
            int tileX = tileHit->x + kFaceNeighbor[tileHit->face][0];
            int tileY = tileHit->y + kFaceNeighbor[tileHit->face][1];
            int tileZ = tileHit->z + kFaceNeighbor[tileHit->face][2];

            if (worldBlock(level->w, tileX, tileY, tileZ) == BLOCK_AIR &&
                fireMayPlace(level->w, tileX, tileY, tileZ))
                firePlace(level->w, tileX, tileY, tileZ);
        }
        remove();
    }
}
