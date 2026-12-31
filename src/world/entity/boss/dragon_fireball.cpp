#include "world/entity/boss/dragon_fireball.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/local_player.h"
#include "world/damagesource/damage_source.h"
#include "world/level/level.h"
#include "client/renderer/particle.h"
#include <math.h>
#include <vector>

const float DragonFireball::SPLASH_RANGE = 4.0f;
const float DragonFireball::SPLASH_RANGE_SQ = DragonFireball::SPLASH_RANGE * DragonFireball::SPLASH_RANGE;

DragonFireball::DragonFireball(Level* level) : Fireball(level) {
    setSize(5 / 16.0f, 5 / 16.0f);
    entityRendererId = ER_FIREBALL_RENDERER;
}

DragonFireball::DragonFireball(Level* level, Mob* mob, float xa, float ya, float za) : Fireball(level, mob, xa, ya, za) {
    setSize(5 / 16.0f, 5 / 16.0f);
    entityRendererId = ER_FIREBALL_RENDERER;
}

DragonFireball::DragonFireball(Level* level, float x, float y, float z, float xa, float ya, float za)
    : Fireball(level, x, y, z, xa, ya, za) {
    setSize(5 / 16.0f, 5 / 16.0f);
    entityRendererId = ER_FIREBALL_RENDERER;
}

int DragonFireball::getEntityTypeId() const { return EntityTypes::IdDragonFireball; }

void DragonFireball::addTrailParticle(float px, float py, float pz, float xa, float ya, float za) {
    particlesDragonBreath(px, py, pz, xa, ya, za);
}

void DragonFireball::onHit(Entity* hitEntity, const BlockHit*) {

    const AABB aoe = bb.grow(SPLASH_RANGE, SPLASH_RANGE / 2, SPLASH_RANGE);
    static std::vector<Entity*> es;
    level->getEntities(this, aoe, es);
    for (int i = 0; i < level->playerCount; i++) {
        LocalPlayer* p = level->players[i];
        if (!p->removed && p->bb.intersects(aoe)) es.push_back(p);
    }
    for (size_t i = 0; i < es.size(); i++) {
        Entity* e = es[i];
        if (!e->isMob()) continue;
        const float dist = distanceToSqr(e);
        if (dist < SPLASH_RANGE_SQ) {
            float scale = 1.0f - (sqrtf(dist) / SPLASH_RANGE);
            if (e == hitEntity) scale = 1;
            e->hurt(DamageSource::dragonbreath, (int)(8 * scale));
        }
    }
    dragonFireballSplash(floorf(x + 0.5f), floorf(y + 0.5f), floorf(z + 0.5f));
    remove();
}

void dragonFireballSplash(float xp, float yp, float zp) {
    const float PI = 3.14159265f;
    for (int i = 0; i < 200; i++) {
        const float dist = (float)Entity::sharedRandom.nextDouble() * DragonFireball::SPLASH_RANGE;
        const float angle = (float)Entity::sharedRandom.nextDouble() * PI * 2;
        const float xs = cosf(angle) * dist;
        const float ys = 0.01f + (float)Entity::sharedRandom.nextDouble() * 0.5f;
        const float zs = sinf(angle) * dist;
        particlesDragonBreath(xp + xs * 0.1f, yp + 0.3f, zp + zs * 0.1f, xs, ys, zs, dist);
    }
}
