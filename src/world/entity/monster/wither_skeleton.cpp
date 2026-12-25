#include "world/entity/monster/wither_skeleton.h"
#include "world/entity/entity_types.h"
#include "world/entity/item_entity.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"

WitherSkeleton::WitherSkeleton(Level* level) : Monster(level) {
    setSize(0.72f, 2.34f);
    entityRendererId = ER_WITHER_SKELETON_RENDERER;
    fireImmune = true;
    runSpeed = 0.25f;
    attackDamage = 4;
    setGear(0, ItemInstance(ITEM_SWORD_STONE, 1, 0));
    health = getMaxHealth();

    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(4, new MeleeAttackGoal(this, EntityTypes::IdLocalPlayer, 0.31f, false));
    goalSelector.addGoal(5, new RandomStrollGoal(this, 0.25f));
    goalSelector.addGoal(6, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(6, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

void WitherSkeleton::finalizeMobSpawn() { rollPickUpLoot(); }

void WitherSkeleton::aiStep() {
    pickUpLoot();
    Monster::aiStep();
}

int WitherSkeleton::getEntityTypeId() const { return EntityTypes::IdWitherSkeleton; }

bool WitherSkeleton::doHurtTarget(Entity* target) {
    if (!Monster::doHurtTarget(target)) return false;
    if (target->isMob()) ((Mob*)target)->addEffect(MobEffectInstance(MobEffect::WITHER, 200, 0));
    return true;
}

void WitherSkeleton::dropDeathLoot(bool, int looting) {
    int count = sharedRandom.nextInt(3 + looting) - 1;
    for (int i = 0; i < count; i++) spawnAtLocation(ITEM_COAL, 1);
    count = sharedRandom.nextInt(3 + looting);
    for (int i = 0; i < count; i++) spawnAtLocation(ITEM_BONE, 1);
}

void WitherSkeleton::dropRareDeathLoot(int) {
    spawnAtLocation(ItemInstance(ITEM_SKULL, 1, SKULL_WITHER), 0);
}
