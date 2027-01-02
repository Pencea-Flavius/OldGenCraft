#include "client/achievements.h"
#include "net/net_game.h"
#include "world/entity/throwable.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/animal/chicken.h"
#include "world/entity/mob.h"
#include "world/entity/local_player.h"
#include "client/player/player_state.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/particle.h"
#include "util/mth.h"
#include <cmath>
#include "client/gui/hud.h"
#include "gpu/item_icons.h"
#include "world/entity/experience_orb.h"
#include "world/item/potion_item.h"
#include "world/effect/mob_effect.h"
#include "nbt/compound_tag.h"

static const float RAD = 180.0f / Mth::PI;
static const float DEG = Mth::PI / 180.0f;

void Throwable::configure(int t) {
    type = t;
    setSize(0.25f, 0.25f);
    if (t == EntityTypes::IdThrownEgg) {
        itemId = ITEM_EGG;      entityRendererId = ER_THROWNEGG_RENDERER;
    } else if (t == EntityTypes::IdThrownEnderpearl) {

        itemId = ITEM_ENDER_PEARL; entityRendererId = ER_SNOWBALL_RENDERER;
    } else if (t == EntityTypes::IdThrownExpBottle) {

        itemId = ITEM_EXP_BOTTLE; entityRendererId = ER_SNOWBALL_RENDERER;
    } else if (t == EntityTypes::IdThrownPotion) {

        itemId = ITEM_POTION; entityRendererId = ER_SNOWBALL_RENDERER;
    } else {
        itemId = ITEM_SNOWBALL; entityRendererId = ER_SNOWBALL_RENDERER;
    }
}

Entity* Throwable::getOwner() const { return ownerId ? level->getEntity(ownerId) : 0; }

Throwable::Throwable(Level* level, int t) : super(level), ownerId(0), life(0) {
    configure(t);
}

Throwable::Throwable(Level* level, Mob* owner, int t) : super(level), ownerId(0), life(0) {
    configure(t);
    ownerId = owner->entityId;

    float yaw = owner->yRot;
    float px = owner->x - cosf(yaw * DEG) * 0.16f;
    float py = owner->y + owner->getHeadHeight() - 0.1f;
    float pz = owner->z - sinf(yaw * DEG) * 0.16f;
    setPos(px, py, pz);
    xOld = x; yOld = y; zOld = z;
    setRot(yaw, owner->xRot);
}

Throwable::Throwable(Level* level, float px, float py, float pz,
                     float yaw, float pitch, int t, int potion) : super(level), ownerId(0), life(0) {
    configure(t);
    potionValue = potion;
    if (level->player) ownerId = level->player->entityId;

    float cy = cosf(yaw * DEG),   sy = sinf(yaw * DEG);
    float cp = cosf(pitch * DEG), sp = sinf(pitch * DEG);

    px -= cy * 0.16f;
    py -= 0.1f;
    pz -= sy * 0.16f;
    setPos(px, py, pz);
    xOld = x; yOld = y; zOld = z;

    if (t == EntityTypes::IdThrownExpBottle)
        shoot(-cp * sy, sinf((pitch + 20.0f) * DEG), cp * cy, 0.7f);
    else if (t == EntityTypes::IdThrownPotion)
        shoot(-cp * sy, sinf((pitch + 20.0f) * DEG), cp * cy, 0.5f);
    else
        shoot(-cp * sy, sp, cp * cy, 1.5f);
}

void Throwable::shoot(float dx, float dy, float dz, float power, float inaccuracy) {
    float dist = Mth::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist >= 0.001f) { dx /= dist; dy /= dist; dz /= dist; }
    else { dx = dy = dz = 0.0f; }

    dx += sharedRandom.nextGaussian() * 0.0075f * inaccuracy;
    dy += sharedRandom.nextGaussian() * 0.0075f * inaccuracy;
    dz += sharedRandom.nextGaussian() * 0.0075f * inaccuracy;

    xd = dx * power; yd = dy * power; zd = dz * power;
    float sd = Mth::sqrt(xd * xd + zd * zd);
    yRot = yRotO = atan2f(xd, zd) * RAD;
    xRot = xRotO = atan2f(yd, sd) * RAD;
}

void Throwable::addAdditonalSaveData(CompoundTag* tag) {
    if (type == EntityTypes::IdThrownPotion) tag->putInt("potionValue", potionValue);
}
void Throwable::readAdditionalSaveData(CompoundTag* tag) {
    if (type == EntityTypes::IdThrownPotion) potionValue = tag->getInt("potionValue");
}

void Throwable::splashPotion(Entity* hitEntity) {
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    int n = PotionItem::getMobEffects(potionValue, fx);
    if (n > 0) {
        static const float SPLASH_RANGE = 4.0f;
        static EntityList near;
        level->getEntities(this, bb.grow(SPLASH_RANGE, SPLASH_RANGE / 2, SPLASH_RANGE), near);

        for (int i = 0; i < level->playerCount; i++)
            if (level->players[i]->isAlive() &&
                level->players[i]->bb.intersects(bb.grow(SPLASH_RANGE, SPLASH_RANGE / 2, SPLASH_RANGE)))
                near.push_back((Entity*)level->players[i]);
        Entity* owner = getOwner();
        for (size_t i = 0; i < near.size(); i++) {
            if (!near[i]->isMob()) continue;
            Mob* e = (Mob*)near[i];
            float dist = distanceToSqr(e);
            if (dist >= SPLASH_RANGE * SPLASH_RANGE) continue;
            double scale = 1.0 - (sqrt(dist) / SPLASH_RANGE);
            if (e == hitEntity) scale = 1;
            for (int k = 0; k < n; k++) {
                const MobEffect* effect = MobEffect::get(fx[k].id);
                if (effect->instantenous) {
                    effect->applyInstantenousEffect(owner, e, fx[k].amplifier, scale);
                } else {
                    int duration = (int)(scale * (double)fx[k].duration + .5);
                    if (duration > 20) e->addEffect(MobEffectInstance(fx[k].id, duration, fx[k].amplifier));
                    if (fx[k].id == MobEffect::POISON && e->getEntityTypeId() == EntityTypes::IdWitch)
                        achievementAwardTo(owner, ACH_TASTE_OF_YOUR_OWN_MEDICINE);
                }
            }
        }
    }

    const float ex = roundf(x), ey = roundf(y), ez = roundf(z);
    particlesPotionSplash(ex, ey, ez, II_POTION_BOTTLE, (unsigned int)PotionItem::getColor(potionValue));
    level->playSound(ex + 0.5f, ey + 0.5f, ez + 0.5f, "random.glass", 1.0f,
                     sharedRandom.nextFloat() * 0.1f + 0.9f);
    remove();
}

void Throwable::onHit() {

    if (type == EntityTypes::IdThrownExpBottle) {
        const float ex = roundf(x), ey = roundf(y), ez = roundf(z);
        particlesPotionSplash(ex, ey, ez, II_POTION_BOTTLE, 0x385dc6);
        level->playSound(ex + 0.5f, ey + 0.5f, ez + 0.5f, "random.glass", 1.0f,
                         sharedRandom.nextFloat() * 0.1f + 0.9f);
        ExperienceOrb::spawnOrbs(level, x, y, z, 3 + sharedRandom.nextInt(5) + sharedRandom.nextInt(5));
        remove();
        return;
    }

    if (type == EntityTypes::IdThrownEnderpearl) {
        for (int i = 0; i < 32; i++)
            particlesEnder(x, y + sharedRandom.nextFloat() * 2, z,
                           sharedRandom.nextGaussian(), 0, sharedRandom.nextGaussian());
        LocalPlayer* p = 0;
        for (int i = 0; i < level->playerCount; i++) if (level->players[i]->entityId == ownerId) p = level->players[i];
        if (p && p->isAlive()) {

            const float jx = p->x - x, jz = p->z - z;
            if (jx * jx + jz * jz > 100.0f * 100.0f) achievementAwardTo(p, ACH_BEAM_ME_UP);
            p->setPos(x, y + PLAYER_EYE, z);
            p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
            p->fallDistance = 0;
            if (g_netHost) netMovedGuest(p);
            p->hurt(DamageSource::fall, 5);
        }
        remove();
        return;
    }
    if (type == EntityTypes::IdThrownEgg && sharedRandom.nextInt(8) == 0) {
        int count = sharedRandom.nextInt(32) == 0 ? 4 : 1;
        for (int i = 0; i < count; i++) {
            Chicken* c = new Chicken(level);
            c->setAge(-24000);
            c->moveTo(x, y, z, yRot, 0.0f);
            c->setDespawnProtected();
            level->addEntity(c);
        }
    }
    particlesThrowPoof(x, y, z, itemFlatIcon(itemId, 0));
    remove();
}

void Throwable::tick() {
    xOld = x; yOld = y; zOld = z;
    baseTick();

    float nx = x + xd, ny = y + yd, nz = z + zd;
    BlockHit tileHit = worldClip(level->w, x, y, z, nx, ny, nz, false, true);
    if (tileHit.hit) {
        nx = tileHit.x + tileHit.clickX;
        ny = tileHit.y + tileHit.clickY;
        nz = tileHit.z + tileHit.clickZ;
    }
    float sxd = nx - x, syd = ny - y, szd = nz - z;
    float dist = Mth::sqrt(sxd * sxd + syd * syd + szd * szd);

    static EntityList candidates;
    level->getEntities(this, bb.expand(xd, yd, zd).grow(0.3f, 0.3f, 0.3f), candidates);
    if (dist > 1e-6f) {
        float ux = sxd / dist, uy = syd / dist, uz = szd / dist;
        Entity* hitEntity = 0; float nearest = 0.0f, t;
        for (size_t ei = 0; ei < candidates.size(); ei++) {
            Entity* e = candidates[ei];
            if (e->removed || !e->isPickable()) continue;

            if (e->entityId == ownerId && life < 5) continue;
            if (e->bb.grow(0.3f, 0.3f, 0.3f).clip(x, y, z, ux, uy, uz, dist, t) &&
                (!hitEntity || t < nearest)) { hitEntity = e; nearest = t; }
        }

        for (int i = 0; i < level->playerCount; i++) {
            LocalPlayer* p = level->players[i];
            if (!p->isAlive() || (ownerId == p->entityId && life < 5)) continue;
            float pf = p->y - PLAYER_EYE;
            AABB pbb(p->x - PLAYER_W * 0.5f, pf, p->z - PLAYER_W * 0.5f,
                     p->x + PLAYER_W * 0.5f, pf + PLAYER_H, p->z + PLAYER_W * 0.5f);
            if (pbb.grow(0.3f, 0.3f, 0.3f).clip(x, y, z, ux, uy, uz, dist, t) &&
                (!hitEntity || t < nearest)) { hitEntity = (Entity*)p; nearest = t; }
        }
        if (hitEntity) {

            int damage = (type == EntityTypes::IdSnowball &&
                          hitEntity->getEntityTypeId() == EntityTypes::IdBlaze) ? 3 : 0;
            if (type == EntityTypes::IdThrownExpBottle) {}
            else if (type == EntityTypes::IdThrownPotion) { splashPotion(hitEntity); return; }
            else hitEntity->hurt(DamageSource::thrown(this, getOwner()), damage);
            onHit();
            return;
        }
    }
    if (tileHit.hit) {
        if (type == EntityTypes::IdThrownPotion) splashPotion(0);
        else onHit();
        return;
    }

    x += xd; y += yd; z += zd;
    float sd = Mth::sqrt(xd * xd + zd * zd);
    yRot = atan2f(xd, zd) * RAD;
    xRot = atan2f(yd, sd) * RAD;

    float inertia = 0.99f;
    if (isInWater()) {
        inertia = 0.80f;
        for (int i = 0; i < 4; i++) {
            float s = 0.25f;
            particlesBubble(x - xd * s, y - yd * s, z - zd * s, xd, yd, zd);
        }
    }
    xd *= inertia; yd *= inertia; zd *= inertia;

    yd -= (type == EntityTypes::IdThrownExpBottle) ? 0.07f : (type == EntityTypes::IdThrownPotion) ? 0.05f : 0.03f;
    setPos(x, y, z);

    if (++life >= 60 * TicksPerSecond) remove();
}
