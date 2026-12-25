
#include "world/item/enchantment/enchantment_helper.h"
#include "world/item/enchantment/thorns_enchantment.h"
#include "world/level/weather.h"
#include "world/entity/monster/monster.h"
#include "world/entity/local_player.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/difficulty.h"
#include "world/inventory/inventory.h"
#include "client/renderer/particle.h"
#include <cmath>

Monster::Monster(Level* level)
:   PathfinderMob(level),
    attackDamage(2),
    sunburnCounter(0),
    frozenTicks(0)
{
    entityRendererId = ER_HUMANOID_RENDERER;
    heightOffset = 0.0f;
    xpReward = 5;
}

void Monster::updateSunburn() {
    if (fireImmune) return;

    if (((++sunburnCounter) & 1) == 0) return;
    if (level->isClientSide) return;

    if (!worldIsDay()) return;

    float br = getBrightness(1.0f);
    if (br <= 0.5f) return;
    int xt = (int)floorf(x);
    int yt = (int)floorf(y - heightOffset);
    int zt = (int)floorf(z);
    if (!worldCanSeeSky(level->w, xt, yt, zt)) return;

    if (ItemInstance* helmet = getGear(4)) {
        const int most = helmet->getItem() ? helmet->getItem()->getMaxDamage() : 0;
        if (most > 0 && sharedRandom.nextFloat() * 30.0f < (br - 0.4f) * 4.0f) {
            helmet->data += (short)sharedRandom.nextInt(2);
            if (helmet->data >= most) {
                breakItem(*helmet);
                setGear(4, ItemInstance());
            }
        }
        return;
    }
    setOnFire(8);
    for (int i = 0; i < 2; i++) {
        float ox = x + sharedRandom.nextFloat() * bbWidth * 2.0f - bbWidth;
        float oy = (y - heightOffset) + sharedRandom.nextFloat() * bbHeight;
        float oz = z + sharedRandom.nextFloat() * bbWidth * 2.0f - bbWidth;
        particlesSmoke(ox, oy, oz);
    }
}

static const int DESPAWN_FROZEN = 5 * 60 * 20;

void Monster::tick() {
    PathfinderMob::tick();

    if (!level->isClientSide && level->getDifficulty() == Difficulty::PEACEFUL) { remove(); return; }

    if (level->player) {
        float dx = x - level->player->x, dy = y - level->player->y, dz = z - level->player->z;
        if (dx * dx + dy * dy + dz * dz > mobAiRange() * mobAiRange()) {
            if (++frozenTicks >= DESPAWN_FROZEN && !persistenceRequired) remove();
        } else {
            frozenTicks = 0;
        }
    }
}

bool Monster::hurt(const DamageSource& source, int damage) {
    if (!PathfinderMob::hurt(source, damage)) return false;
    Entity* sourceEntity = source.getEntity();
    if (sourceEntity && (rider == sourceEntity || riding == sourceEntity)) return true;
    if (sourceEntity != this) attackTargetId = sourceEntity ? sourceEntity->entityId : 0;
    return true;
}

int Monster::getCreatureBaseType() const { return EntityTypes::BaseEnemy; }

Entity* Monster::findAttackTarget() {

    LocalPlayer* p = level->getNearestAttackablePlayer(this, 16);
    if (p && canSee((Entity*)p)) return (Entity*)p;
    return 0;
}

bool Monster::canSpawn() {
    return isDarkEnoughToSpawn() && Mob::canSpawn();
}

bool Monster::isDarkEnoughToSpawn() {
    int xt = (int)floorf(x);
    int yt = (int)floorf(bb.y0);
    int zt = (int)floorf(z);

    int sky = lightSkyGet(level->w, xt, yt, zt) - g_skyDarken;
    if (sky < 0) sky = 0;
    if (sky > sharedRandom.nextInt(32)) return false;

    int br = lightRawAt(level->w, xt, yt, zt);

    if (weatherIsThundering(level->w)) {
        int sky10 = lightSkyGet(level->w, xt, yt, zt) - 10;
        int blk = lightBlockGet(level->w, xt, yt, zt);
        br = sky10 > blk ? sky10 : blk;
    }
    return br <= sharedRandom.nextInt(8);
}

void Monster::aiStep() {

    if (getBrightness(1.0f) > 0.5f) noActionTime += 2;
    Mob::aiStep();
}

bool Monster::doHurtTarget(Entity* target) {
    swing();

    int dmg = getMeleeDamage();
    if (ItemInstance* w = getCarriedItem()) dmg += w->getItem() ? w->getItem()->getAttackDamage(target) : 0;
    if (MobEffectInstance* e = getEffect(MobEffect::DAMAGE_BOOST)) dmg += (3 << e->amplifier);
    if (MobEffectInstance* e = getEffect(MobEffect::WEAKNESS))     dmg -= (2 << e->amplifier);
    int push = 0;
    if (target->isMob()) {
        dmg += EnchantmentHelper::getDamageBonus(this, (Mob*)target);
        push = EnchantmentHelper::getKnockbackBonus(this, (Mob*)target);
    }
    bool didHurt = target->hurt(DamageSource::mobAttack(this), dmg);
    if (didHurt) {
        if (push > 0) {
            const float yaw = yRot * 3.14159265f / 180.0f;
            target->push(-sinf(yaw) * push * 0.5f, 0.1f, cosf(yaw) * push * 0.5f);
            xd *= 0.6f; zd *= 0.6f;
        }
        int fireAspect = EnchantmentHelper::getFireAspect(this);
        if (fireAspect > 0) target->setOnFire(fireAspect * 4);
        if (target->isMob()) ThornsEnchantment::doThornsAfterAttack(this, (Mob*)target, sharedRandom);
    }
    return didHurt;
}

void Monster::checkHurtTarget(Entity* target, float distance) {

    if (attackTime <= 0 && distance < 2.0f &&
        target->bb.y1 > bb.y0 && target->bb.y0 < bb.y1) {
        attackTime = getAttackTime();
        doHurtTarget(target);
    }
}

float Monster::getWalkTargetValue(int x, int y, int z) {
    return 0.5f - level->getBrightness(x, y, z);
}
