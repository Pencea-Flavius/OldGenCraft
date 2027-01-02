#include "client/achievements.h"
#include "world/entity/monster/zombie.h"
#include "world/entity/entity_types.h"
#include "world/item/item.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/break_door_goal.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"
#include "world/entity/ai/goals/nearest_type_target_goal.h"
#include "world/entity/ai/goals/move_towards_restriction_goal.h"
#include "world/entity/ai/goals/move_through_village_goal.h"
#include "world/entity/npc/villager.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/effect/mob_effect.h"
#include "world/level/chunk/chunk.h"
#include "world/difficulty.h"
#include "world/entity/animal/chicken.h"
#include "world/entity/mob_factory.h"
#include "world/level/level.h"
#include "nbt/compound_tag.h"

void Zombie::addZombieGoals(float speed, int meleeType, bool alertOthers) {
    goalSelector.addGoal(0, new FloatGoal(this));

    goalSelector.addGoal(2, new MeleeAttackGoal(this, meleeType, speed, false));
    goalSelector.addGoal(6, new RandomStrollGoal(this, speed));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(7, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f, alertOthers));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

Zombie::Zombie(Level* level) : Monster(level), baby(false) {
    setSize(0.6f, 1.8f);
    entityRendererId = ER_ZOMBIE_RENDERER;
    runSpeed = 0.23f;
    attackDamage = 4;
    health = getMaxHealth();
    addZombieGoals(0.23f, EntityTypes::IdLocalPlayer, true);

    goalSelector.addGoal(3, new MeleeAttackGoal(this, EntityTypes::IdVillager, 0.23f, true));
    goalSelector.addGoal(4, new MoveTowardsRestrictionGoal(this, 0.23f));
    goalSelector.addGoal(5, new MoveThroughVillageGoal(this, 0.23f, false));
    goalSelector2.addGoal(2, new NearestTypeTargetGoal(this, EntityTypes::IdVillager, 16.0f, 0, false));

    getNavigation()->setCanOpenDoors(true);
    goalSelector.addGoal(1, new BreakDoorGoal(this));
}

Zombie::Zombie(Level* level, int rendererId) : Monster(level), baby(false) {
    setSize(0.6f, 1.8f);
    entityRendererId = (EntityRendererId)rendererId;
    runSpeed = 0.23f;
    attackDamage = 4;
    health = getMaxHealth();

    addZombieGoals(0.2236f, 0, false);
}

void Zombie::aiStep() {

    if (!isBaby()) updateSunburn();
    pickUpLoot();
    Monster::aiStep();
}

int Zombie::getEntityTypeId() const { return EntityTypes::IdZombie; }

void Zombie::setBaby(bool b) {
    baby = b;

    const float s = baby ? 0.5f : 1.0f;
    setSize(0.6f * s, 1.8f * s);
    setPos(x, y, z);
}

float Zombie::getWalkingSpeedModifier() {
    return Monster::getWalkingSpeedModifier() * (isBaby() ? 1.5f : 1.0f);
}

void Zombie::finalizeMobSpawn() {
    rollPickUpLoot();
    if (getEntityTypeId() != EntityTypes::IdZombie) { enchantGear(); return; }
    if (sharedRandom.nextFloat() < 0.05f) setVillager(true);
    wearRandomArmor();
    if (sharedRandom.nextFloat() < (level->getDifficulty() == Difficulty::HARD ? 0.05f : 0.01f))
        setGear(0, ItemInstance(sharedRandom.nextInt(3) == 0 ? ITEM_SWORD_IRON : ITEM_SHOVEL_IRON, 1, 0));
    enchantGear();
    if (sharedRandom.nextFloat() >= 0.05f) return;
    setBaby(true);
    if (sharedRandom.nextFloat() < 0.05f) {
        static EntityList near;
        level->getEntities(this, bb.grow(5.0f, 3.0f, 5.0f), near);
        for (size_t i = 0; i < near.size(); i++) {
            Entity* e = near[i];
            if (e->removed || e->rider || e->getEntityTypeId() != EntityTypes::IdChicken) continue;
            Chicken* chicken = (Chicken*)e;
            chicken->setChickenJockey(true);
            ride(chicken);
            return;
        }
    } else if (sharedRandom.nextFloat() < 0.05f) {
        Mob* m = MobFactory::createMob(EntityTypes::IdChicken, level, 0);
        if (!m) return;
        Chicken* chicken = (Chicken*)m;
        chicken->moveTo(x, y - heightOffset, z, yRot, 0.0f);
        chicken->setChickenJockey(true);
        level->addEntity(chicken);
        ride(chicken);
    }
}

bool Zombie::doHurtTarget(Entity* target) {
    if (!Monster::doHurtTarget(target)) return false;
    const int d = level->getDifficulty();
    if (!getCarriedItem() && isOnFire() && sharedRandom.nextFloat() < d * 0.3f) target->setOnFire(2 * d);
    return true;
}

void Zombie::addAdditonalSaveData(CompoundTag* tag) {
    Monster::addAdditonalSaveData(tag);
    if (isBaby()) tag->putBoolean("IsBaby", true);
    if (isVillager()) tag->putBoolean("IsVillager", true);
    tag->putInt("ConversionTime", isConverting() ? villagerConversionTime : -1);
}

void Zombie::readAdditionalSaveData(CompoundTag* tag) {
    Monster::readAdditionalSaveData(tag);
    if (tag->getBoolean("IsBaby")) setBaby(true);
    if (tag->getBoolean("IsVillager")) setVillager(true);
    if (tag->contains("ConversionTime") && tag->getInt("ConversionTime") > -1)
        startConverting(tag->getInt("ConversionTime"));
}

void Zombie::tick() {
    if (!level->isClientSide && isConverting()) {
        int amount = getConversionProgress();
        villagerConversionTime -= amount;
        if (villagerConversionTime <= 0) {
            finishConversion();
            return;
        }
    }
    Monster::tick();
}

void Zombie::killed(Mob* mob) {
    Monster::killed(mob);

    if (level->getDifficulty() >= Difficulty::NORMAL && mob->getEntityTypeId() == EntityTypes::IdVillager) {
        if (!level->canCreateMore(EntityTypes::IdZombie, Level::SPAWN_EGG)) return;
        if (level->getDifficulty() == Difficulty::NORMAL && sharedRandom.nextBoolean()) return;

        Zombie* zombie = (Zombie*)MobFactory::createMob(EntityTypes::IdZombie, level);
        if (!zombie) return;
        zombie->moveTo(mob->x, mob->y, mob->z, mob->yRot, mob->xRot);
        mob->remove();
        zombie->finalizeMobSpawn();
        zombie->setVillager(true);
        if (mob->isBaby()) zombie->setBaby(true);
        level->addEntity(zombie);

        level->playSound((float)(int)x + 0.5f, (float)(int)y + 0.5f, (float)(int)z + 0.5f, "mob.zombie.infect",
                         2.0f, (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
    }
}

bool Zombie::playerInteract() {
    Player* player = (Player*)level->player;
    if (!player) return false;
    ItemInstance* item = player->inventory->getSelected();

    if (item && !item->isNull() && item->id == ITEM_GOLDEN_APPLE && item->data == 0 &&
        isVillager() && hasEffect(MobEffect::WEAKNESS)) {
        player->inventory->consumeSelected();
        if (!level->isClientSide)
            startConverting(sharedRandom.nextInt(VILLAGER_CONVERSION_WAIT_MAX - VILLAGER_CONVERSION_WAIT_MIN + 1) +
                            VILLAGER_CONVERSION_WAIT_MIN);
            achievementAward(ACH_ZOMBIE_DOCTOR);
        return true;
    }
    return false;
}

void Zombie::startConverting(int time) {
    villagerConversionTime = time;
    converting = true;

    removeEffect(MobEffect::WEAKNESS);

    int amp = level->getDifficulty() - 1;
    addEffect(MobEffectInstance(MobEffect::DAMAGE_BOOST, time, amp < 0 ? amp : 0));

    level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "mob.zombie.remedy",
                     1 + sharedRandom.nextFloat(), sharedRandom.nextFloat() * 0.7f + 0.3f);
}

void Zombie::finishConversion() {

    Villager* villager = (Villager*)MobFactory::createMob(EntityTypes::IdVillager, level, 0);
    if (!villager) return;
    villager->moveTo(x, y, z, yRot, xRot);
    villager->finalizeMobSpawn();
    villager->setRewardPlayersInVillage();
    if (isBaby()) villager->setAge(-20 * 60 * 20);
    remove();
    level->addEntity(villager);

    villager->addEffect(MobEffectInstance(MobEffect::CONFUSION, 20 * 10, 0));

    level->playSound((float)(int)x + 0.5f, (float)(int)y + 0.5f, (float)(int)z + 0.5f, "mob.zombie.unfect",
                     2.0f, (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
}

int Zombie::getConversionProgress() {
    int amount = 1;
    if (sharedRandom.nextFloat() < 0.01f) {
        int specialBlocksCount = 0;
        for (int xx = (int)x - SPECIAL_BLOCK_RADIUS; xx < (int)x + SPECIAL_BLOCK_RADIUS && specialBlocksCount < MAX_SPECIAL_BLOCKS_COUNT; xx++)
            for (int yy = (int)y - SPECIAL_BLOCK_RADIUS; yy < (int)y + SPECIAL_BLOCK_RADIUS && specialBlocksCount < MAX_SPECIAL_BLOCKS_COUNT; yy++)
                for (int zz = (int)z - SPECIAL_BLOCK_RADIUS; zz < (int)z + SPECIAL_BLOCK_RADIUS && specialBlocksCount < MAX_SPECIAL_BLOCKS_COUNT; zz++) {
                    int tile = level->getTile(xx, yy, zz);
                    if (tile == BLOCK_IRON_BARS || tile == BLOCK_BED) {
                        if (sharedRandom.nextFloat() < 0.3f) amount++;
                        specialBlocksCount++;
                    }
                }
    }
    return amount;
}

int Zombie::getDeathLoot() { return ITEM_ROTTEN_FLESH; }

void Zombie::dropRareDeathLoot(int ) {
    switch (sharedRandom.nextInt(3)) {
        case 0: spawnAtLocation(ITEM_IRON_INGOT, 1); break;
        case 1: spawnAtLocation(ITEM_CARROT, 1); break;
        case 2: spawnAtLocation(ITEM_POTATO, 1); break;
    }
}
