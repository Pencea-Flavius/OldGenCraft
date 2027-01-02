
#include "world/entity/experience_orb.h"
#include "world/entity/fishing_hook.h"
#include "net/net_game.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/item_entity.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/weather.h"
#include "world/level/tile/material.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include <cmath>

static const float PI_F = 3.14159265f;

void FishingHook::_init() {
    shown = false; toX = toY = toZ = 0;
    xTile = -1;
    yTile = -1;
    zTile = -1;
    lastTile = 0;
    inGround = false;
    shakeTime = 0;
    flightTime = 0;
    nibble = 0;
    hookedInId = 0;
    owner = 0;
    life = 0;
    setSize(0.25f, 0.25f);
    entityRendererId = ER_FISHING_HOOK_RENDERER;
}

FishingHook::FishingHook(Level* level) : super(level) {
    _init();
}

FishingHook::FishingHook(Level* level, Player* mob) : super(level) {
    _init();
    this->owner = mob;
    this->moveTo(mob->x, mob->y, mob->z, mob->yRot, mob->xRot);
    x -= cosf(yRot / 180 * PI_F) * 0.16f;
    y -= 0.1f;
    z -= sinf(yRot / 180 * PI_F) * 0.16f;
    this->setPos(x, y, z);
    xOld = x; yOld = y; zOld = z;
    this->heightOffset = 0;

    float speed = 0.4f;
    xd = (-sinf(yRot / 180 * PI_F) * cosf(xRot / 180 * PI_F)) * speed;
    zd = (cosf(yRot / 180 * PI_F) * cosf(xRot / 180 * PI_F)) * speed;

    yd = (sinf(xRot / 180 * PI_F)) * speed;
    shoot(xd, yd, zd, 1.5f, 1);
}

FishingHook::~FishingHook() {
    if (owner && level && (shown || level->isLocalPlayer(owner)) && owner->fishing == this) owner->fishing = 0;
}

int FishingHook::getEntityTypeId() const { return EntityTypes::IdFishingHook; }

void FishingHook::shoot(float xd, float yd, float zd, float pow, float uncertainty) {
    float dist = sqrtf(xd * xd + yd * yd + zd * zd);
    xd /= dist;
    yd /= dist;
    zd /= dist;
    xd += (sharedRandom.nextGaussian()) * 0.0075f * uncertainty;
    yd += (sharedRandom.nextGaussian()) * 0.0075f * uncertainty;
    zd += (sharedRandom.nextGaussian()) * 0.0075f * uncertainty;
    xd *= pow;
    yd *= pow;
    zd *= pow;
    this->xd = xd;
    this->yd = yd;
    this->zd = zd;
    float sd = sqrtf(xd * xd + zd * zd);
    yRotO = this->yRot = atan2f(xd, zd) * 180 / PI_F;
    xRotO = this->xRot = atan2f(yd, sd) * 180 / PI_F;
    life = 0;
}

void FishingHook::tick() {
    xOld = x; yOld = y; zOld = z;
    if (shown) { setPos(x + (toX - x) / 3, y + (toY - y) / 3, z + (toZ - z) / 3); return; }
    super::tick();

    if (!level->isClientSide) {
        ItemInstance* selectedItem = owner ? owner->inventory->getSelected() : 0;

        if (!owner || owner->removed || !owner->isAlive() || !selectedItem || selectedItem->isNull() ||
            selectedItem->id != ITEM_FISHING_ROD || this->distanceToSqr(owner) > 32 * 32) {
            remove();
            return;
        }

        if (hookedInId != 0) {
            Entity* hookedIn = level->getEntity(hookedInId);
            if (!hookedIn || hookedIn->removed) hookedInId = 0;
            else {
                x = hookedIn->x;
                y = hookedIn->bb.y0 + hookedIn->bbHeight * 0.8f;
                z = hookedIn->z;
                setPos(x, y, z);
                return;
            }
        }
    }

    if (shakeTime > 0) shakeTime--;

    if (inGround) {
        int tile = level->getTile(xTile, yTile, zTile);
        if (tile != lastTile) {
            life++;
            if (life == 20 * 60) remove();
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

    float tx = x + xd, ty = y + yd, tz = z + zd;
    BlockHit res = worldClip(level->w, x, y, z, tx, ty, tz, false, false);
    if (res.hit) {
        tx = res.x + res.clickX;
        ty = res.y + res.clickY;
        tz = res.z + res.clickZ;
    }

    Entity* hitEntity = 0;
    static EntityList objects;
    level->getEntities(this, bb.expand(xd, yd, zd).grow(1, 1, 1), objects);
    float sxd = tx - x, syd = ty - y, szd = tz - z;
    float segLen = sqrtf(sxd * sxd + syd * syd + szd * szd);
    float nearest = 0;
    if (segLen > 1e-6f) {
        float ux = sxd / segLen, uy = syd / segLen, uz = szd / segLen;
        for (size_t i = 0; i < objects.size(); i++) {
            Entity* e = objects[i];
            if (!e->isPickable() || (e == (Entity*)owner && flightTime < 5)) continue;
            float rr = 0.3f;
            float dd;
            if (e->bb.grow(rr, rr, rr).clip(x, y, z, ux, uy, uz, segLen, dd)) {
                if (dd < nearest || nearest == 0) {
                    hitEntity = e;
                    nearest = dd;
                }
            }
        }
    }

    if (hitEntity) {
        if (hitEntity->hurt(DamageSource::thrown(this, (Entity*)owner), 0)) {
            hookedInId = hitEntity->entityId;
        }
    } else if (res.hit) {
        inGround = true;
    }
    if (inGround) return;

    move(xd, yd, zd);
    float sd = sqrtf(xd * xd + zd * zd);
    yRot = atan2f(xd, zd) * 180 / PI_F;
    xRot = atan2f(yd, sd) * 180 / PI_F;

    while (xRot - xRotO < -180)
        xRotO -= 360;
    while (xRot - xRotO >= 180)
        xRotO += 360;
    while (yRot - yRotO < -180)
        yRotO -= 360;
    while (yRot - yRotO >= 180)
        yRotO += 360;

    xRot = xRotO + (xRot - xRotO) * 0.2f;
    yRot = yRotO + (yRot - yRotO) * 0.2f;

    float inertia = 0.92f;
    if (onGround || horizontalCollision) {
        inertia = 0.5f;
    }
    int steps = 5;
    float waterPercentage = 0;
    for (int i = 0; i < steps; i++) {
        float y0 = bb.y0 + (bb.y1 - bb.y0) * (i + 0) / steps - 2 / 16.0f + 2 / 16.0f;
        float y1 = bb.y0 + (bb.y1 - bb.y0) * (i + 1) / steps - 2 / 16.0f + 2 / 16.0f;
        AABB bb2(bb.x0, y0, bb.z0, bb.x1, y1, bb.z1);
        if (level->containsLiquid(bb2, Material::water)) {
            waterPercentage += 1.0f / steps;
        }
    }

    if (waterPercentage > 0) {
        if (nibble > 0) {
            nibble--;
        } else {
            int nibbleOdds = 500;
            if (weatherIsRainingAt(level->w, Mth::floor(x), Mth::floor(y) + 1, Mth::floor(z))) nibbleOdds = 300;

            if (sharedRandom.nextInt(nibbleOdds) == 0) {
                nibble = sharedRandom.nextInt(30) + 10;
                yd -= 0.2f;
                level->playSound(this, "random.splash", 0.25f,
                                 1 + (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.4f);
                float yt = (float)Mth::floor(bb.y0);
                for (int i = 0; i < 1 + bbWidth * 20; i++) {
                    float xo = (sharedRandom.nextFloat() * 2 - 1) * bbWidth;
                    float zo = (sharedRandom.nextFloat() * 2 - 1) * bbWidth;
                    particlesBubble(x + xo, yt + 1, z + zo, xd, yd - sharedRandom.nextFloat() * 0.2f, zd);
                }
                for (int i = 0; i < 1 + bbWidth * 20; i++) {
                    float xo = (sharedRandom.nextFloat() * 2 - 1) * bbWidth;
                    float zo = (sharedRandom.nextFloat() * 2 - 1) * bbWidth;
                    particlesSplash(x + xo, yt + 1, z + zo, xd, yd, zd);
                }
            }
        }
    }

    if (nibble > 0) {
        yd -= sharedRandom.nextFloat() * sharedRandom.nextFloat() * sharedRandom.nextFloat() * 0.2f;
    }

    float bob = waterPercentage * 2 - 1;
    yd += 0.04f * bob;
    if (waterPercentage > 0) {
        inertia *= 0.9f;
        yd *= 0.8f;
    }

    xd *= inertia;
    yd *= inertia;
    zd *= inertia;

    setPos(x, y, z);
}

void FishingHook::addAdditonalSaveData(CompoundTag* tag) {
    tag->putShort("xTile", (short)xTile);
    tag->putShort("yTile", (short)yTile);
    tag->putShort("zTile", (short)zTile);
    tag->putByte("inTile", (char)lastTile);
    tag->putByte("shake", (char)shakeTime);
    tag->putByte("inGround", (char)(inGround ? 1 : 0));
}

void FishingHook::readAdditionalSaveData(CompoundTag* tag) {
    xTile = tag->getShort("xTile");
    yTile = tag->getShort("yTile");
    zTile = tag->getShort("zTile");
    lastTile = tag->getByte("inTile") & 0xff;
    shakeTime = tag->getByte("shake") & 0xff;
    inGround = tag->getByte("inGround") == 1;
}

int FishingHook::retrieve() {
    if (level->isClientSide) return 0;

    int dmg = 0;
    Entity* hookedIn = hookedInId ? level->getEntity(hookedInId) : 0;
    if (hookedIn) {
        float xa = owner->x - x;
        float ya = owner->y - y;
        float za = owner->z - z;

        float dist = sqrtf(xa * xa + ya * ya + za * za);
        float speed = 0.1f;
        hookedIn->xd += xa * speed;
        hookedIn->yd += ya * speed + sqrtf(dist) * 0.08f;
        hookedIn->zd += za * speed;
        if (g_netClient) netPull(hookedIn, xa * speed, ya * speed + sqrtf(dist) * 0.08f, za * speed);
        dmg = 3;
    } else if (nibble > 0) {
        ItemEntity* ie = new ItemEntity(level, x, y, z, ItemInstance(ITEM_FISH_RAW, 1, 0));
        float xa = owner->x - x;
        float ya = owner->y - y;
        float za = owner->z - z;

        float dist = sqrtf(xa * xa + ya * ya + za * za);
        float speed = 0.1f;
        ie->xd = xa * speed;
        ie->yd = ya * speed + sqrtf(dist) * 0.08f;
        ie->zd = za * speed;
        level->addEntity(ie);

        ExperienceOrb::spawnOne(owner->level, owner->x, owner->y + 0.5f, owner->z + 0.5f,
                                sharedRandom.nextInt(3) + 1);
        dmg = 1;
    }
    if (inGround) dmg = 2;

    remove();
    return dmg;
}

void FishingHook::remove() {
    super::remove();
    if (owner && owner->fishing == this) owner->fishing = 0;
}
