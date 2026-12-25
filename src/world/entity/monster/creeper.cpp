#include "world/level/game_options.h"
#include "world/entity/monster/creeper.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/entity/player.h"
#include "world/entity/local_player.h"
#include "world/entity/arrow.h"
#include "world/inventory/inventory.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/swell_goal.h"
#include "world/entity/ai/goals/avoid_player_goal.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"

Creeper::Creeper(Level* level)
:   Monster(level), swell(0), oldSwell(0), swellDir(-1), powered(false), headsDropped(0) {
    setSize(0.6f, 1.8f);
    entityRendererId = ER_CREEPER_RENDERER;

    runSpeed = 0.25f;
    health = getMaxHealth();

    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, new SwellGoal(this));

    goalSelector.addGoal(3, new AvoidPlayerGoal(this, EntityTypes::IdOcelot, 6, 0.25f, 0.30f));

    goalSelector.addGoal(4, new MeleeAttackGoal(this, 0.25f, false));
    goalSelector.addGoal(5, new RandomStrollGoal(this, 0.20f));
    goalSelector.addGoal(6, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(6, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new NearestAttackableTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new HurtByTargetGoal(this, 16.0f));
}

int Creeper::getEntityTypeId() const { return EntityTypes::IdCreeper; }
void Creeper::causeFallDamage(float dist) {
    Monster::causeFallDamage(dist);
    swell += (int)(dist * 1.5f);
    if (swell > MAX_SWELL - 5) swell = MAX_SWELL - 5;
}
int Creeper::getDeathLoot()          { return ITEM_GUNPOWDER; }

void Creeper::die(const DamageSource& source) {
    Monster::die(source);
    if (level->isClientSide) return;
    Entity* by = source.getEntity();
    Entity* direct = source.getDirectEntity();
    const bool skeleton = by ? by->getEntityTypeId() == EntityTypes::IdSkeleton
                             : (direct && direct->getEntityTypeId() == EntityTypes::IdArrow &&
                                ((Arrow*)direct)->ownerType == EntityTypes::IdSkeleton);
    if (skeleton)
        spawnAtLocation(ITEM_RECORD_13 + sharedRandom.nextInt(12), 1);
}

void Creeper::tick() {
    oldSwell = swell;
    Monster::tick();
    if (removed) return;

    if (!useNewAi() && attackTargetId == 0 && swellDir == 1) swellDir = -1;

    if (swellDir > 0) {

        if (swell == 0) level->playSound(this, "random.fuse", 1.0f, 0.5f);
        if (++swell >= MAX_SWELL) {

            swell = MAX_SWELL;
            if (!isAlive()) return;

            remove();

            worldExplode(level->w, x, y, z, powered ? 6.0f : 3.0f, isInWater(), false, this,
                         gameRule(RULE_MOB_GRIEFING));
        }
        return;
    }
    if (swell > 0 && --swell < 0) swell = 0;
}

void Creeper::thunderHit() {
    Monster::thunderHit();
    powered = true;
}

void Creeper::addAdditonalSaveData(CompoundTag* tag) {
    Monster::addAdditonalSaveData(tag);
    if (powered) tag->putByte("powered", 1);
}

void Creeper::readAdditionalSaveData(CompoundTag* tag) {
    Monster::readAdditionalSaveData(tag);
    powered = tag->getByte("powered") != 0;
}

float Creeper::getSwelling(float a) const {
    return (oldSwell + (swell - oldSwell) * a) / (float)(MAX_SWELL - 2);
}

void Creeper::checkHurtTarget(Entity* target, float d) {

    if (swellDir == 2) return;

    if ((swellDir <= 0 && d < 3.0f) || (swellDir > 0 && d < 7.0f)) {
        swellDir = 1;
        holdGround = true;
    } else {
        swellDir = -1;
    }
}

void Creeper::checkCantSeeTarget(Entity* target, float d) {

    if (swellDir != 2) swellDir = -1;
    Monster::checkCantSeeTarget(target, d);
}

bool Creeper::playerInteract() {
    ItemInstance* sel = g_level.player->inventory->getSelected();
    if (!sel || sel->id != ITEM_FLINT_AND_STEEL) return Monster::playerInteract();
    if (!level->isClientSide && swellDir != 2) {

        level->playSound(g_level.player->x + 0.5f, g_level.player->y + 0.5f,
                         g_level.player->z + 0.5f, "fire.ignite",
                         1.0f, sharedRandom.nextFloat() * 0.4f + 0.8f);
        swellDir = 2;
    }

    g_level.player->inventory->hurtSelected(1);
    return true;
}
