#include "client/achievements.h"
#include "world/entity/animal/ozelot.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/entity/ai/move_control.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/sit_goal.h"
#include "world/entity/ai/goals/tempt_goal.h"
#include "world/entity/ai/goals/avoid_player_goal.h"
#include "world/entity/ai/goals/follow_owner_goal.h"
#include "world/entity/ai/goals/ocelot_sit_on_tile_goal.h"
#include "world/entity/ai/goals/leap_at_target_goal.h"
#include "world/entity/ai/goals/ozelot_attack_goal.h"
#include "world/entity/ai/goals/breed_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/non_tame_random_target_goal.h"
#include "world/inventory/inventory.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/pathfinder/path_navigation.h"
#include "nbt/compound_tag.h"
#include <math.h>

static const int OZELOT_FOODS[] = { ITEM_FISH_RAW };

Ozelot::Ozelot(Level* level) : TamableAnimal(level) {
    health = getMaxHealth();
    entityRendererId = ER_OZELOT_RENDERER;
    setSize(0.6f, 0.8f);
    heightOffset = 0.0f;

    runSpeed = WALK_SPEED;

    getNavigation()->setAvoidWater(true);
    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, sitGoal, false);
    goalSelector.addGoal(3, temptGoal = new TemptGoal(this, SNEAK_SPEED, OZELOT_FOODS, 1, true), false);
    goalSelector.addGoal(4, new AvoidPlayerGoal(this, EntityTypes::IdLocalPlayer, 16, WALK_SPEED, SPRINT_SPEED));
    goalSelector.addGoal(5, new FollowOwnerGoal(this, FOLLOW_SPEED, 10, 5));
    goalSelector.addGoal(6, new OcelotSitOnTileGoal(this, SPRINT_SPEED));
    goalSelector.addGoal(7, new LeapAtTargetGoal(this, 0.3f));
    goalSelector.addGoal(8, new OzelotAttackGoal(this));
    goalSelector.addGoal(9, new BreedGoal(this, WALK_SPEED));
    goalSelector.addGoal(10, new RandomStrollGoal(this, WALK_SPEED));
    goalSelector.addGoal(11, new LookAtPlayerGoal(this, 10));

    goalSelector2.addGoal(1, new NonTameRandomTargetGoal(this, EntityTypes::IdChicken, 14, 750, false));
}

Ozelot::~Ozelot() { delete temptGoal; }

int Ozelot::getEntityTypeId() const { return EntityTypes::IdOcelot; }

void Ozelot::serverAiMobStep() {
    if (getMoveControl()->hasWanted()) {
        float speed = getMoveControl()->getSpeed();
        if (speed == SNEAK_SPEED)       { sneaking = true;  sprinting = false; }
        else if (speed == SPRINT_SPEED) { sneaking = false; sprinting = true;  }
        else                            { sneaking = false; sprinting = false; }
    } else {
        sneaking = false;
        sprinting = false;
    }
}

bool Ozelot::removeWhenFarAway() { return Animal::removeWhenFarAway() && !isTame(); }

const char* Ozelot::getAmbientSound() {
    if (isTame()) {
        if (isInLove()) return "mob.cat.purr";
        if (sharedRandom.nextInt(4) == 0) return "mob.cat.purreow";
        return "mob.cat.meow";
    }
    return 0;
}

bool Ozelot::doHurtTarget(Entity* target) { return target->hurt(DamageSource::mobAttack(this), 3); }

bool Ozelot::hurt(const DamageSource& source, int dmg) {
    sitGoal->wantToSit(false);
    return TamableAnimal::hurt(source, dmg);
}

bool Ozelot::playerInteract() {
    LocalPlayer* player = level->player;
    if (!player) return false;
    ItemInstance* item = player->inventory->getSelected();
    if (item && item->isNull()) item = 0;
    if (isTame()) {
        if (getOwner() == (Mob*)player && !level->isClientSide && !isFood(item)) {
            sitGoal->wantToSit(!isSitting());
            TamableAnimal::playerInteract();
            return true;
        }
    } else {
        if (temptGoal->isRunning() && item && item->id == ITEM_FISH_RAW &&
            player->distanceToSqr(this) < 3 * 3) {
            player->inventory->consumeSelected();
            if (!level->isClientSide) {
                if (sharedRandom.nextInt(3) == 0) {
                    setTame(true);
                    setCatType(1 + sharedRandom.nextInt(3));
                    setOwnerUUID(level->currentPlayerName());
                    achievementAward(ACH_LION_TAMER);
                    spawnTamingParticles(true);
                    sitGoal->wantToSit(true);
                } else {
                    spawnTamingParticles(false);
                }
            }
            return true;
        }
    }
    return TamableAnimal::playerInteract();
}

AgableMob* Ozelot::getBreedOffspring(AgableMob*) {

    Ozelot* offspring = new Ozelot(level);
    if (isTame()) {
        offspring->setOwnerUUID(getOwnerUUID());
        offspring->setTame(true);
        offspring->setCatType(getCatType());
    }
    return offspring;
}

bool Ozelot::isFood(ItemInstance* item) {
    return item && !item->isNull() && item->id == ITEM_FISH_RAW;
}

bool Ozelot::canMate(Animal* animal) {
    if (animal == this) return false;
    if (!isTame()) return false;
    if (animal->getEntityTypeId() != EntityTypes::IdOcelot) return false;
    Ozelot* partner = (Ozelot*)animal;
    if (!partner->isTame()) return false;
    return isInLove() && partner->isInLove();
}

bool Ozelot::canSpawn() {

    if (sharedRandom.nextInt(3) == 0) return false;
    if (Mob::canSpawn()) {
        int xt = (int)floorf(x);
        int yt = (int)floorf(bb.y0);
        int zt = (int)floorf(z);
        if (yt < 63) return false;
        int tile = level->getTile(xt, yt - 1, zt);
        if (tile == BLOCK_GRASS || tile == BLOCK_LEAVES) return true;
    }
    return false;
}

void Ozelot::addAdditonalSaveData(CompoundTag* tag) {
    TamableAnimal::addAdditonalSaveData(tag);
    tag->putInt("CatType", getCatType());
}

void Ozelot::readAdditionalSaveData(CompoundTag* tag) {
    TamableAnimal::readAdditionalSaveData(tag);
    if (isTame()) setCatType(tag->getInt("CatType"));
    else          setCatType(TYPE_OZELOT);
}
