#include "world/entity/animal/pig.h"
#include "client/achievements.h"
#include "world/entity/monster/pig_zombie.h"
#include "world/entity/entity_types.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/panic_goal.h"
#include "world/entity/ai/goals/breed_goal.h"
#include "world/entity/ai/goals/tempt_goal.h"
#include "world/entity/ai/goals/controlled_by_player_goal.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/entity/ai/goals/follow_parent_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/level/level.h"
#include "world/entity/player.h"
#include "nbt/compound_tag.h"

static const int PIG_FOODS[] = { ITEM_POTATO, ITEM_CARROT, ITEM_BEETROOT };

static const int PIG_STICK[] = { ITEM_CARROT_ON_A_STICK };

Pig::Pig(Level* level) : Animal(level) {
    setSize(0.9f, 0.9f);
    heightOffset = 0.0f;
    runSpeed = 0.25f;

    getNavigation()->setAvoidWater(true);
    entityRendererId = ER_PIG_RENDERER;
    health = getMaxHealth();

    goalSelector.addGoal(0, new FloatGoal(this));
    goalSelector.addGoal(1, new PanicGoal(this, 0.38f));
    goalSelector.addGoal(2, controlGoal = new ControlledByPlayerGoal(this, 0.34f, 0.25f));
    goalSelector.addGoal(3, new BreedGoal(this, 0.25f));
    goalSelector.addGoal(4, new TemptGoal(this, 0.3f, PIG_STICK, 1));
    goalSelector.addGoal(4, new TemptGoal(this, 0.25f, PIG_FOODS, 3));
    goalSelector.addGoal(5, new FollowParentGoal(this, 0.28f));
    goalSelector.addGoal(6, new RandomStrollGoal(this, 0.25f));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 6.0f));
    goalSelector.addGoal(8, new RandomLookAroundGoal(this));
}

bool Pig::isFood(ItemInstance* item) {
    if (!item) return false;
    return item->id == ITEM_POTATO || item->id == ITEM_CARROT ||
           item->id == ITEM_BEETROOT;
}

AgableMob* Pig::getBreedOffspring(AgableMob*) { return new Pig(level); }

int Pig::getEntityTypeId() const { return EntityTypes::IdPig; }

int Pig::getDeathLoot()          { return onFire > 0 ? ITEM_PORKCHOP_COOKED : ITEM_PORKCHOP_RAW; }

bool Pig::playerInteract() {
    if (Animal::playerInteract()) return true;
    Entity* p = level ? (Entity*)level->player : 0;
    if (p && hasSaddle() && !level->isClientSide && (rider == 0 || rider == p)) {

        p->ride(rider == p ? 0 : this);
        return true;
    }
    return false;
}

void Pig::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    int count = sharedRandom.nextInt(3) + 1 + sharedRandom.nextInt(1 + playerBonusLevel);
    for (int i = 0; i < count; i++)
        spawnAtLocation(isOnFire() ? ITEM_PORKCHOP_COOKED : ITEM_PORKCHOP_RAW, 1);
    if (hasSaddle()) spawnAtLocation(ITEM_SADDLE, 1);
}

void Pig::addAdditonalSaveData(CompoundTag* tag) {
    Animal::addAdditonalSaveData(tag);
    tag->putBoolean("Saddle", hasSaddle());
}

void Pig::readAdditionalSaveData(CompoundTag* tag) {
    Animal::readAdditionalSaveData(tag);
    setSaddle(tag->getBoolean("Saddle"));
}

void Pig::thunderHit() {
    if (!Entity::hasFreeSlot()) return;
    PigZombie* pz = new PigZombie(level);
    pz->moveTo(x, y, z, yRot, xRot);
    level->addEntity(pz);
    remove();
}

bool Pig::canBeControlledByRider() const {
    if (!rider || !level->isLocalPlayer(rider)) return false;
    LocalPlayer* p = (LocalPlayer*)rider;
    ItemInstance* item = p->inventory->getSelected();
    return item && !item->isNull() && item->id == ITEM_CARROT_ON_A_STICK;
}

void Pig::causeFallDamage(float distance) {
    Animal::causeFallDamage(distance);
    if (distance > 5 && rider && rider->isPlayer()) achievementAwardTo(rider, ACH_FLY_PIG);
}
