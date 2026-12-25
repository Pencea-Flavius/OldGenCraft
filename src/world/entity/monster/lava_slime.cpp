
#include "world/entity/monster/lava_slime.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/mob_factory.h"
#include "world/level/level.h"
#include "world/difficulty.h"
#include "world/item/item.h"
#include "client/renderer/particle.h"

LavaSlime::LavaSlime(Level* level) : Slime(level) {
    health = getMaxHealth();
    entityRendererId = ER_LAVASLIME_RENDERER;
    fireImmune = true;
    walkingSpeed = .2f;
}

int LavaSlime::getEntityTypeId() const { return EntityTypes::IdLavaSlime; }

bool LavaSlime::canSpawn() {
    return level->getDifficulty() > Difficulty::PEACEFUL && Mob::canSpawn();
}

int LavaSlime::getArmorValue() { return getSize() * 3; }

void LavaSlime::spawnSquishParticle(float px, float py, float pz) {
    particlesFlame(px, py, pz, 0, 0, 0);
}

Slime* LavaSlime::createChild(int reserve) {
    return (Slime*)MobFactory::createMob(EntityTypes::IdLavaSlime, level, reserve);
}

int LavaSlime::getDeathLoot() { return ITEM_MAGMA_CREAM; }

void LavaSlime::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    int loot = getDeathLoot();
    if (loot > 0 && getSize() > 1) {
        int count = sharedRandom.nextInt(4) - 2;
        if (playerBonusLevel > 0) count += sharedRandom.nextInt(playerBonusLevel + 1);
        for (int i = 0; i < count; i++) spawnAtLocation(loot, 1);
    }
}

int LavaSlime::getJumpDelay() { return Slime::getJumpDelay() * 4; }

void LavaSlime::jumpFromGround() {
    yd = 0.42f + getSize() * .1f;
}

const char* LavaSlime::getSquishSound() {
    return getSize() > 1 ? "mob.magmacube.big" : "mob.magmacube.small";
}
