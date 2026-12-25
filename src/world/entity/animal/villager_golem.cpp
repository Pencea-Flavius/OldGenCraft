#include "world/entity/animal/villager_golem.h"
#include "world/entity/entity_types.h"
#include "world/entity/ai/village/villages.h"
#include "world/entity/ai/move_control.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/move_towards_target_goal.h"
#include "world/entity/ai/goals/move_through_village_goal.h"
#include "world/entity/ai/goals/move_towards_restriction_goal.h"
#include "world/entity/ai/goals/offer_flower_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/defend_village_target_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_type_target_goal.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/pathfinder/path_navigation.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include <math.h>

VillagerGolem::VillagerGolem(Level* level) : Golem(level) {
    health = getMaxHealth();
    entityRendererId = ER_VILLAGER_GOLEM_RENDERER;
    setSize(1.4f, 2.9f);
    heightOffset = 0.0f;

    getNavigation()->setAvoidWater(true);

    goalSelector.addGoal(1, new MeleeAttackGoal(this, 0.25f, true));
    goalSelector.addGoal(2, new MoveTowardsTargetGoal(this, 0.22f, 32));
    goalSelector.addGoal(3, new MoveThroughVillageGoal(this, 0.16f, true));
    goalSelector.addGoal(4, new MoveTowardsRestrictionGoal(this, 0.16f));
    goalSelector.addGoal(5, new OfferFlowerGoal(this));
    goalSelector.addGoal(6, new RandomStrollGoal(this, 0.16f));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 6));
    goalSelector.addGoal(8, new RandomLookAroundGoal(this));

    goalSelector2.addGoal(1, new DefendVillageTargetGoal(this));
    goalSelector2.addGoal(2, new HurtByTargetGoal(this, 16, false));
    goalSelector2.addGoal(3, new NearestTypeTargetGoal(this, NearestTypeTargetGoal::TARGET_MONSTER,
                                                       16, 0, false, true));
}

int VillagerGolem::getEntityTypeId() const { return EntityTypes::IdVillagerGolem; }

void VillagerGolem::serverAiMobStep() {
    if (--villageUpdateInterval <= 0) {
        villageUpdateInterval = 70 + sharedRandom.nextInt(50);
        std::shared_ptr<Village> _village = level->getVillages()->getClosestVillage(
            (int)floorf(x), (int)floorf(y), (int)floorf(z), Villages::MaxDoorDist);
        village = _village;
        if (!_village) clearRestriction();
        else {
            const VillagePos& c = _village->getCenter();

            restrictTo(c.x, c.y, c.z, (int)((float)(int)((float)_village->getRadius()) * 0.6f));
        }
    }
    Golem::serverAiMobStep();
}

void VillagerGolem::aiStep() {
    Golem::aiStep();

    if (attackAnimationTick > 0) --attackAnimationTick;
    if (offerFlowerTick > 0) --offerFlowerTick;

    if (xd * xd + zd * zd > MoveControl::MIN_SPEED_SQR && sharedRandom.nextInt(5) == 0) {
        int xt = (int)floorf(x);
        int yt = (int)floorf(y - 0.2f - heightOffset);
        int zt = (int)floorf(z);
        int t = level->getTile(xt, yt, zt);
        int d = level->getData(xt, yt, zt);
        if (t > 0) {

            particlesTileCrack(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth, bb.y0 + 0.1f,
                               z + (sharedRandom.nextFloat() - 0.5f) * bbWidth,
                               (unsigned char)t, (unsigned char)d,
                               4 * (sharedRandom.nextFloat() - 0.5f), .5f,
                               (sharedRandom.nextFloat() - 0.5f) * 4);
        }
    }
}

bool VillagerGolem::canAttackType(int entityTypeId) {
    if (isPlayerCreated() && entityTypeId == EntityTypes::IdLocalPlayer) return false;
    return Golem::canAttackType(entityTypeId);
}

void VillagerGolem::addAdditonalSaveData(CompoundTag* tag) {
    Golem::addAdditonalSaveData(tag);
    tag->putBoolean("PlayerCreated", isPlayerCreated());
}

void VillagerGolem::readAdditionalSaveData(CompoundTag* tag) {
    Golem::readAdditionalSaveData(tag);
    setPlayerCreated(tag->getBoolean("PlayerCreated"));
}

bool VillagerGolem::doHurtTarget(Entity* target) {
    attackAnimationTick = 10;
    bool hurt = target->hurt(DamageSource::mobAttack(this), 7 + sharedRandom.nextInt(15));
    if (hurt) target->yd += 0.4f;
    level->playSound(this, "mob.irongolem.throw", 1.0f, 1.0f);
    return hurt;
}

void VillagerGolem::offerFlower(bool offer) {
    offerFlowerTick = offer ? 400 : 0;
}

void VillagerGolem::playStepSound(int, int, int, int) {
    level->playSound(this, "mob.irongolem.walk", 1.0f, 1.0f);
}

void VillagerGolem::dropDeathLoot(bool, int) {
    int roses = sharedRandom.nextInt(3);
    for (int i = 0; i < roses; i++) spawnAtLocation(BLOCK_ROSE, 1);
    int iron = 3 + sharedRandom.nextInt(3);
    for (int i = 0; i < iron; i++) spawnAtLocation(ITEM_IRON_INGOT, 1);
}
