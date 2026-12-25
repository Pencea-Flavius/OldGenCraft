#include "world/entity/boss/wither_skull.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/mob.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/game_options.h"

WitherSkull::WitherSkull(Level* level) : Fireball(level), dangerous(false) {
    setSize(0.3125f, 0.3125f);
    entityRendererId = ER_WITHER_SKULL_RENDERER;
}

WitherSkull::WitherSkull(Level* level, Mob* mob, float xa, float ya, float za)
    : Fireball(level, mob, xa, ya, za), dangerous(false) {
    setSize(0.3125f, 0.3125f);
    entityRendererId = ER_WITHER_SKULL_RENDERER;
}

int WitherSkull::getEntityTypeId() const { return EntityTypes::IdWitherSkull; }

void WitherSkull::onHit(Entity* hit, const BlockHit*) {
    if (level->isClientSide) return;
    if (hit) {
        Entity* owner = getOwner();
        if (owner && owner->isMob()) {
            if (hit->hurt(DamageSource::mobAttack((Mob*)owner), 8) && !hit->isAlive()) ((Mob*)owner)->heal(5);
        } else {
            hit->hurt(DamageSource::magic, 5);
        }
        if (hit->isMob()) {
            const int seconds = level->getDifficulty() == 2 ? 10 : level->getDifficulty() == 3 ? 40 : 0;
            if (seconds) ((Mob*)hit)->addEffect(MobEffectInstance(MobEffect::WITHER, 20 * seconds, 1));
        }
    }
    worldExplode(level->w, x, y, z, 1, false, false, this, gameRule(RULE_MOB_GRIEFING));
    remove();
}
