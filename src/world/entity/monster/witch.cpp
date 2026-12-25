#include "world/entity/monster/witch.h"
#include "world/entity/entity_types.h"
#include "world/entity/throwable.h"
#include "world/item/item.h"
#include "world/item/potion_item.h"
#include "world/level/level.h"
#include "client/renderer/particle.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/arrow_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"
#include <cmath>

enum {
    DRINK_FIRE_RESISTANCE = 16307, DRINK_HEAL = 16341, DRINK_SPEED = 16274,
    THROW_HARM = 32732, THROW_SLOWNESS = 32698, THROW_POISON = 32660, THROW_WEAKNESS = 32696
};

Witch::Witch(Level* level) : Monster(level), drinking(0), drinkTime(0) {
    setSize(0.6f, 1.8f);
    entityRendererId = ER_WITCH_RENDERER;
    runSpeed = 0.25f;
    health = getMaxHealth();

    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, new ArrowAttackGoal(this, 0.25f, ArrowAttackGoal::ATTACK_ARROW, 60));
    goalSelector.addGoal(2, new RandomStrollGoal(this, 0.25f));
    goalSelector.addGoal(3, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(3, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

int Witch::getEntityTypeId() const { return EntityTypes::IdWitch; }

void Witch::aiStep() {
    if (isAlive()) {
        if (drinking) {
            if (drinkTime % 4 == 0 && drinkTime > 0)
                level->playSound(this, "mob.witch.drink", 0.5f, sharedRandom.nextFloat() * 0.1f + 0.9f);
            if (drinkTime-- <= 0) {
                MobEffectInstance fx[MobEffect::NUM_EFFECTS];
                const int n = PotionItem::getMobEffects(drinking, fx);
                drinking = 0;
                for (int i = 0; i < n; i++) addEffect(fx[i]);
            }
        } else {
            int potion = 0;
            Entity* t = getTarget();
            const bool farTarget = t && !hasEffect(MobEffect::MOVEMENT_SPEED) && t->distanceToSqr(this) > 121.0f;
            if (sharedRandom.nextFloat() < 0.15f && isOnFire() && !hasEffect(MobEffect::FIRE_RESISTANCE))
                potion = DRINK_FIRE_RESISTANCE;
            else if (sharedRandom.nextFloat() < 0.05f && health < getMaxHealth())
                potion = DRINK_HEAL;
            else if (farTarget && (sharedRandom.nextFloat() < 0.25f || sharedRandom.nextFloat() < 0.25f))
                potion = DRINK_SPEED;
            if (potion) { drinking = potion; drinkTime = 32; }
        }
        if (sharedRandom.nextFloat() < 7.5e-4f) {
            const int n = sharedRandom.nextInt(35) + 10;
            for (int i = 0; i < n; i++) {
                const float f = sharedRandom.nextFloat() * 0.5f + 0.35f;
                particlesMobSpell(x + sharedRandom.nextGaussian() * 0.13f, bb.y1 + 0.5f + sharedRandom.nextGaussian() * 0.13f,
                                  z + sharedRandom.nextGaussian() * 0.13f, f, 0.0f, f);
            }
        }
    }
    Monster::aiStep();
}

int Witch::getDamageAfterMagicAbsorb(const DamageSource& source, int damage) {
    damage = Monster::getDamageAfterMagicAbsorb(source, damage);
    if (source.getEntity() == this) return 0;
    if (source.isMagic()) damage = (int)(damage * 0.15);
    return damage;
}

void Witch::dropDeathLoot(bool, int looting) {
    static const short kDrops[8] = { ITEM_GLOWSTONE_DUST, ITEM_SUGAR, ITEM_REDSTONE, ITEM_SPIDER_EYE,
                                     ITEM_GLASS_BOTTLE, ITEM_GUNPOWDER, ITEM_STICK, ITEM_STICK };
    const int rolls = sharedRandom.nextInt(3) + 1;
    for (int i = 0; i < rolls; i++) {
        int count = sharedRandom.nextInt(3);
        const int id = kDrops[sharedRandom.nextInt(8)];
        if (looting > 0) count += sharedRandom.nextInt(looting + 1);
        for (int k = 0; k < count; k++) spawnAtLocation(id, 1);
    }
}

void Witch::performRangedAttack(Entity* target, float) {
    if (drinking || !target->isMob()) return;
    Mob* t = (Mob*)target;
    const float dx = t->x + t->xd - x, dz = t->z + t->zd - z;
    const float dy = t->y + t->getHeadHeight() - 1.1f - y;
    const float dist = sqrtf(dx * dx + dz * dz);

    Throwable* potion = new Throwable(level, this, EntityTypes::IdThrownPotion);
    potion->potionValue = THROW_HARM;
    if (dist >= 8.0f && !t->hasEffect(MobEffect::MOVEMENT_SLOWDOWN))
        potion->potionValue = THROW_SLOWNESS;
    else if (t->health >= 8 && !t->hasEffect(MobEffect::POISON))
        potion->potionValue = THROW_POISON;
    else if (dist <= 3.0f && !t->hasEffect(MobEffect::WEAKNESS) && sharedRandom.nextFloat() < 0.25f)
        potion->potionValue = THROW_WEAKNESS;
    potion->shoot(dx, dy + dist * 0.2f, dz, 0.75f, 8.0f);
    level->playSound(this, "mob.witch.throw", 1.0f, 0.8f + sharedRandom.nextFloat() * 0.4f);
    level->addEntity(potion);
}
