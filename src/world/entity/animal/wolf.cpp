#include "client/achievements.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/sit_goal.h"
#include "world/entity/ai/goals/leap_at_target_goal.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/follow_owner_goal.h"
#include "world/entity/ai/goals/breed_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/beg_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/owner_hurt_by_target_goal.h"
#include "world/entity/ai/goals/owner_hurt_target_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/non_tame_random_target_goal.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/food_item.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include "nbt/compound_tag.h"
#include "client/renderer/particle.h"
#include <math.h>

static const float PI = 3.14159265f;

static int clothForDye(int aux) { return ~aux & 0xf; }

Wolf::Wolf(Level* level) : TamableAnimal(level),
    interestedAngle(0), interestedAngleO(0), m_isWet(false), isShaking(false),
    shakeAnim(0), shakeAnimO(0) {
    collarColor = clothForDye(1);
    health = getMaxHealth();
    entityRendererId = ER_WOLF_RENDERER;
    setSize(0.60f, 0.8f);
    heightOffset = 0.0f;
    runSpeed = 0.3f;

    getNavigation()->setAvoidWater(true);
    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, sitGoal, false);
    goalSelector.addGoal(3, new LeapAtTargetGoal(this, 0.4f));
    goalSelector.addGoal(4, new MeleeAttackGoal(this, runSpeed, true));
    goalSelector.addGoal(5, new FollowOwnerGoal(this, runSpeed, 10, 2));
    goalSelector.addGoal(6, new BreedGoal(this, runSpeed));
    goalSelector.addGoal(7, new RandomStrollGoal(this, runSpeed));
    goalSelector.addGoal(8, new BegGoal(this, 8));
    goalSelector.addGoal(9, new LookAtPlayerGoal(this, 8));
    goalSelector.addGoal(9, new RandomLookAroundGoal(this));

    goalSelector2.addGoal(1, new OwnerHurtByTargetGoal(this));
    goalSelector2.addGoal(2, new OwnerHurtTargetGoal(this));
    goalSelector2.addGoal(3, new HurtByTargetGoal(this, 16, true));
    goalSelector2.addGoal(4, new NonTameRandomTargetGoal(this, EntityTypes::IdSheep, 16, 200, false));
}

int Wolf::getEntityTypeId() const { return EntityTypes::IdWolf; }
int Wolf::getCreatureBaseType() const { return EntityTypes::BaseWolf; }

void Wolf::setTarget(Entity* target) {
    TamableAnimal::setTarget(target);
    if (!target || !target->isPlayer()) setAngry(false);
    else if (!isTame()) setAngry(true);
}

int Wolf::getMaxHealth() { return isTame() ? TAME_HEALTH : START_HEALTH; }

const char* Wolf::getAmbientSound() {
    if (isAngry()) return "mob.wolf.growl";
    if (sharedRandom.nextInt(3) == 0) {
        if (isTame() && health < 10) return "mob.wolf.whine";
        return "mob.wolf.panting";
    }
    return "mob.wolf.bark";
}

void Wolf::aiStep() {
    TamableAnimal::aiStep();
    if (!level->isClientSide && m_isWet && !isShaking && getNavigation()->isDone() && onGround) {
        isShaking = true;
        shakeAnim = 0;
        shakeAnimO = 0;
    }

    if (isAngry() && !isTame() && !getTarget())
        if (LocalPlayer* p = level->getNearestAttackablePlayer(this, 16)) setTarget(p);
}

void Wolf::tick() {
    TamableAnimal::tick();

    interestedAngleO = interestedAngle;
    if (isInterested()) interestedAngle = interestedAngle + (1 - interestedAngle) * 0.4f;
    else                interestedAngle = interestedAngle + (0 - interestedAngle) * 0.4f;
    if (isInterested()) lookTime = 10;

    if (isInWaterOrRain()) {
        m_isWet = true;
        isShaking = false;
        shakeAnim = 0;
        shakeAnimO = 0;
    } else if (m_isWet || isShaking) {
        if (isShaking) {
            if (shakeAnim == 0)
                level->playSound(this, "mob.wolf.shake", getSoundVolume(),
                                 (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
            shakeAnimO = shakeAnim;
            shakeAnim += 0.05f;
            if (shakeAnimO >= 2) {
                m_isWet = false;
                isShaking = false;
                shakeAnimO = 0;
                shakeAnim = 0;
            }
            if (shakeAnim > 0.4f) {
                float yt = bb.y0;
                int shakeCount = (int)(sinf((shakeAnim - 0.4f) * PI) * 7.0f);
                for (int i = 0; i < shakeCount; i++) {
                    float xo = (sharedRandom.nextFloat() * 2 - 1) * bbWidth * 0.5f;
                    float zo = (sharedRandom.nextFloat() * 2 - 1) * bbWidth * 0.5f;
                    particlesSplash(x + xo, yt + 0.8f, z + zo, xd, yd, zd);
                }
            }
        }
    }
}

void Wolf::shownStep(bool wet, bool begin) {
    interestedAngleO = interestedAngle;
    interestedAngle += ((isInterested() ? 1 : 0) - interestedAngle) * 0.4f;
    if (begin) { isShaking = true; shakeAnim = shakeAnimO = 0; }
    m_isWet = wet || isShaking;
    if (!isShaking) return;
    shakeAnimO = shakeAnim;
    shakeAnim += 0.05f;
    if (shakeAnimO >= 2) { isShaking = false; shakeAnim = shakeAnimO = 0; }
}

float Wolf::getWetShade(float a) const {
    return 0.75f + ((shakeAnimO + (shakeAnim - shakeAnimO) * a) / 2.0f) * 0.25f;
}

float Wolf::getBodyRollAngle(float a, float offset) const {
    float progress = ((shakeAnimO + (shakeAnim - shakeAnimO) * a) + offset) / 1.8f;
    if (progress < 0) progress = 0;
    else if (progress > 1) progress = 1;
    return sinf(progress * PI) * sinf(progress * PI * 11.0f) * 0.15f * PI;
}

float Wolf::getHeadRollAngle(float a) const {
    return (interestedAngleO + (interestedAngle - interestedAngleO) * a) * 0.15f * PI;
}

float Wolf::getMaxHeadXRot() {
    if (isSitting()) return 20;
    return TamableAnimal::getMaxHeadXRot();
}

bool Wolf::hurt(const DamageSource& source, int dmg) {
    Entity* sourceEntity = source.getEntity();
    sitGoal->wantToSit(false);
    if (sourceEntity && !(sourceEntity->isPlayer() ||
                          sourceEntity->getEntityTypeId() == EntityTypes::IdArrow)) {

        dmg = (dmg + 1) / 2;
    }
    return TamableAnimal::hurt(source, dmg);
}

bool Wolf::doHurtTarget(Entity* target) {
    int damage = isTame() ? 4 : 2;
    return target->hurt(DamageSource::mobAttack(this), damage);
}

void Wolf::tame(const char* owner, bool displayTamingParticles, bool setSitting) {
    setTame(true);
    getNavigation()->stop();
    setTarget(0);
    sitGoal->wantToSit(setSitting);
    health = TAME_HEALTH;
    setOwnerUUID(owner);

    spawnTamingParticles(displayTamingParticles);
}

bool Wolf::playerInteract() {
    LocalPlayer* player = level->player;
    if (!player) return false;
    ItemInstance* item = player->inventory->getSelected();
    if (item && item->isNull()) item = 0;

    if (isTame()) {
        if (item) {
            Item* it = item->getItem();
            if (it && it->isFood()) {
                FoodItem* food = (FoodItem*)it;
                if (food->isMeat()) {
                    if (health < MAX_HEALTH) {
                        heal(food->getNutrition());
                        player->inventory->consumeSelected();
                        return true;
                    }
                    return TamableAnimal::playerInteract();
                }
            } else if (item->id == ITEM_DYE_POWDER) {
                int color = clothForDye(item->data);
                if (color != getCollarColor()) {
                    setCollarColor(color);
                    player->inventory->consumeSelected();
                    return true;
                }
            }
        }
        if (getOwner() == (Mob*)player && !level->isClientSide && !isFood(item)) {
            sitGoal->wantToSit(!isSitting());
            jumping = false;
            getNavigation()->stop();

            TamableAnimal::playerInteract();
            return true;
        }
    } else {
        if (item && item->id == ITEM_BONE && !isAngry()) {
            player->inventory->consumeSelected();
            if (!level->isClientSide) {
                if (sharedRandom.nextInt(3) == 0) {
                    tame(level->currentPlayerName(), true, true);
                    achievementsOnTamedWolf();
                }
                else                              spawnTamingParticles(false);
            }
            return true;
        }

        if (item && isFood(item)) return false;
    }
    return TamableAnimal::playerInteract();
}

float Wolf::getTailAngle() const {
    if (isAngry()) return 0.49f * PI;
    if (m_tame) return (0.55f - (MAX_HEALTH - health) * 0.02f) * PI;
    return 0.20f * PI;
}

bool Wolf::isFood(ItemInstance* item) {
    if (!item || item->isNull()) return false;
    Item* it = item->getItem();
    if (!it || !it->isFood()) return false;
    return ((FoodItem*)it)->isMeat();
}

AgableMob* Wolf::getBreedOffspring(AgableMob*) {

    Wolf* baby = new Wolf(level);
    if (ownerName[0]) baby->tame(ownerName, false, false);
    return baby;
}

bool Wolf::canMate(Animal* animal) {
    if (animal == this) return false;
    if (!isTame()) return false;
    if (animal->getEntityTypeId() != EntityTypes::IdWolf) return false;
    Wolf* partner = (Wolf*)animal;
    if (!partner->isTame()) return false;
    if (partner->isSitting()) return false;
    return isInLove() && partner->isInLove();
}

void Wolf::addAdditonalSaveData(CompoundTag* tag) {
    TamableAnimal::addAdditonalSaveData(tag);
    tag->putBoolean("Angry", isAngry());
    tag->putByte("CollarColor", (char)getCollarColor());
}

void Wolf::readAdditionalSaveData(CompoundTag* tag) {
    TamableAnimal::readAdditionalSaveData(tag);
    setAngry(tag->getBoolean("Angry"));
    if (tag->contains("CollarColor")) setCollarColor(tag->getByte("CollarColor"));
}
