#include "world/entity/minecart.h"
#include "world/level/tile/tile.h"
#include "net/net_game.h"
#include "client/achievements.h"
#include "world/level/game_options.h"
#include "world/level/weather.h"
#include "world/entity/player.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "world/food/food_constants.h"
#include "world/inventory/inventory.h"
#include "world/entity/entity_types.h"
#include "world/entity/item_entity.h"
#include "world/level/level.h"
#include "world/difficulty.h"
#include "client/gamemode/gamemode.h"
#include "client/renderer/particle.h"
#include "client/gui/hud.h"
#include "world/item/item.h"
#include "util/mth.h"
#include "world/level/chunk/chunk.h"
#include <cmath>
#include "world/entity/experience.h"
#include "world/entity/animal/wolf.h"
#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/item/enchantment/thorns_enchantment.h"
#include "world/level/tile/material.h"
#include "world/level/world.h"
#include "world/inventory/player_ender_chest_container.h"
#include <stdlib.h>

Player::Player(Level* level)
    : Mob(level), inventory(new Inventory(true)),
      enderChestInventory(new PlayerEnderChestContainer()), fishing(0),
      bob(0), oBob(0), tilt(0), oTilt(0),
      xCloak(0), yCloak(0), zCloak(0), xCloakO(0), yCloakO(0), zCloakO(0),
      xBob(0), yBob(0), xBobO(0), yBobO(0),
      useItemDuration(0),
      score(0), experienceLevel(0), totalExperience(0), experienceProgress(0.0f), takeXpDelay(0),
      sleeping(false), sleepCounter(0), bedX(0), bedY(0), bedZ(0),
      respawnX(0), respawnY(-1), respawnZ(0) {}

Player::~Player() { delete inventory; delete enderChestInventory; }

int  Player::getEntityTypeId() const { return EntityTypes::IdLocalPlayer; }
const char* Player::getName() const { return guiPlayerName(this); }

bool Player::hurt(const DamageSource& source, int dmg) {

    Entity* by = source.getEntity();
    if (by && by != this && by->getEntityTypeId() == EntityTypes::IdLocalPlayer &&
        (gameOption(HOST_NO_PVP) || !((Player*)by)->isAllowedToAttackPlayers())) return false;
    if (g_netHost && netHurtGuest(this, source, dmg)) {
        if (by && by->isMob() && health > 0 && !inventory->isCreative()) directAllTameWolvesOnTarget((Mob*)by, false);
        return true;
    }
    const bool creative = g_gameMode && g_gameMode->isCreative();

    if (hasInvulnerablePrivilege() || (creative && !source.isBypassInvul())) return false;

    if (source.is(DamageSource::Fall) && (creative || isAllowedToFly()) && flying) return false;
    noActionTime = 0;
    if (health <= 0) return false;
    if (isSleeping() && !level->isClientSide) stopSleepInBed(true, true);
    if (source.scalesWithDifficulty()) {
        int diff = level->getDifficulty();
        if (diff == Difficulty::PEACEFUL) dmg = 0;
        if (diff == Difficulty::EASY)     dmg = dmg / 2 + 1;
        if (diff == Difficulty::HARD)     dmg = dmg * 3 / 2;
    }
    if (dmg == 0) return false;
    Entity* attacker = source.getEntity();
    if (attacker && attacker->isMob()) directAllTameWolvesOnTarget((Mob*)attacker, false);
    return Mob::hurt(source, dmg);
}

void Player::directAllTameWolvesOnTarget(Mob* target, bool skipSitting) {
    const int t = target->getEntityTypeId();
    if (t == EntityTypes::IdCreeper || t == EntityTypes::IdGhast) return;
    if (t == EntityTypes::IdWolf && target->isTame() && target->getOwner() == (Mob*)this) return;
    if (target->isPlayer()) return;
    static EntityList wolves;
    level->getEntitiesOfType(EntityTypes::IdWolf, AABB(x, y, z, x + 1, y + 1, z + 1).grow(16, 4, 16), wolves);
    for (size_t i = 0; i < wolves.size(); i++) {
        Wolf* wolf = (Wolf*)wolves[i];
        if (wolf->isTame() && wolf->getTarget() == 0 && wolf->getOwner() == (Mob*)this) {
            if (!skipSitting || !wolf->isSitting()) {
                wolf->setSitting(false);
                wolf->setTarget(target);
            }
        }
    }
}

void Player::travel(float xs, float yf) {
    const float preX = x, preY = y, preZ = z;
    travelInner(xs, yf);
    checkMovementStatistiscs(x - preX, y - preY, z - preZ);
}

void Player::travelInner(float xs, float yf) {
    if (!flying) { Mob::travel(xs, yf); return; }

    const float yd0 = yd, fly0 = flyingSpeed;
    flyingSpeed = 0.05f;
    Mob::travel(xs, yf);
    yd = yd0 * 0.6f;
    flyingSpeed = fly0;
}

void Player::causeFallDamage(float dist) {
    if (MobEffectInstance* jump = getEffect(MobEffect::JUMP)) dist -= jump->amplifier + 1;
    int dmg = (int)ceilf(dist - 3.0f);
    if (dmg <= 0) return;
    level->playSound(this, dmg > 4 ? "damage.fallbig" : "damage.fallsmall", 0.75f, 1.0f);
    int xt = Mth::floor(x), yt = Mth::floor(y - 0.2f - heightOffset), zt = Mth::floor(z);
    int t = level->getTile(xt, yt, zt);
    if (t > 0) level->playLandSound(this, xt, yt, zt, t);
    hurt(DamageSource::fall, dmg);
}

void Player::drop(ItemInstance* item) { drop(item, false); }

void Player::drop(ItemInstance* item, bool randomly) {
    if (item == 0) return;
    if (item->isNull()) { delete item; return; }

    ItemEntity* thrown = new ItemEntity(level, x, y - 0.3f + getHeadHeight(), z, *item);
    delete item;
    thrown->throwTime = 20 * 2;

    if (randomly) {
        float pow = sharedRandom.nextFloat() * 0.5f;
        float dir = sharedRandom.nextFloat() * Mth::PI * 2.0f;
        thrown->xd = -sinf(dir) * pow;
        thrown->zd =  cosf(dir) * pow;
        thrown->yd = 0.2f;
    } else {

        const float D2R = Mth::PI / 180.0f;
        const float cy = cosf(yRot * D2R), sy = sinf(yRot * D2R);
        const float cp = cosf(xRot * D2R), sp = sinf(xRot * D2R);
        float pow = 0.3f;
        thrown->xd = -cp * sy * pow;
        thrown->zd =  cp * cy * pow;
        thrown->yd =  sp * pow + 0.1f;
        pow = 0.02f;
        float dir = sharedRandom.nextFloat() * Mth::PI * 2.0f;
        pow *= sharedRandom.nextFloat();
        thrown->xd += cosf(dir) * pow;
        thrown->yd += (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.1f;
        thrown->zd += sinf(dir) * pow;
    }
    level->addEntity(thrown);
}

void Player::addAdditonalSaveData(CompoundTag* ) {}

unsigned int Player::getPlayerGamePrivilege(unsigned int privs, int privilege) {
    if (privilege == ePlayerGamePrivilege_All) return privs;
    if (privilege < ePlayerGamePrivilege_MAX) return privs & (1u << privilege);
    return 0;
}

void Player::setPlayerGamePrivilege(unsigned int& privs, int privilege, unsigned int value) {
    if (privilege == ePlayerGamePrivilege_All) {
        privs = value;
    } else if (privilege == ePlayerGamePrivilege_HOST) {
        if (value == 0) {
            setPlayerGamePrivilege(privs, ePlayerGamePrivilege_Op, 0);
        } else {
            setPlayerGamePrivilege(privs, ePlayerGamePrivilege_Op, 1);
            setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanToggleInvisible, 1);
            setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanToggleFly, 1);
            setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanToggleClassicHunger, 1);
            setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanTeleport, 1);
        }
    } else if (privilege < ePlayerGamePrivilege_MAX) {
        if (value != 0) {
            privs |= (1u << privilege);
        } else {

            switch (privilege) {
                case ePlayerGamePrivilege_CanToggleInvisible:
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_Invisible, 0);
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_Invulnerable, 0);
                    break;
                case ePlayerGamePrivilege_CanToggleFly:
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanFly, 0);
                    break;
                case ePlayerGamePrivilege_CanToggleClassicHunger:
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_ClassicHunger, 0);
                    break;
                case ePlayerGamePrivilege_Op:
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanToggleInvisible, 0);
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanToggleFly, 0);
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanToggleClassicHunger, 0);
                    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanTeleport, 0);
                    break;
            }
            privs &= ~(1u << privilege);
        }
    }
}

void Player::enableAllPlayerPrivileges(unsigned int& privs, bool enable) {
    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CannotMine, enable ? 0 : 1);
    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CannotBuild, enable ? 0 : 1);
    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CannotAttackPlayers, enable ? 0 : 1);
    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CannotAttackAnimals, enable ? 0 : 1);
    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanUseDoorsAndSwitches, enable ? 1 : 0);
    setPlayerGamePrivilege(privs, ePlayerGamePrivilege_CanUseContainers, enable ? 1 : 0);
}

static bool untrusted(const Player* p, int privilege) { return gameOption(HOST_NO_TRUST) && p->getPlayerGamePrivilege(privilege) != 0; }
bool Player::isAllowedToUse(const Tile* tile) const {
    if (!tile || !gameOption(HOST_NO_TRUST)) return true;
    switch (tile->id) {
        case BLOCK_DOOR_WOOD: case BLOCK_BUTTON_STONE: case BLOCK_BUTTON_WOOD: case BLOCK_LEVER: case BLOCK_FENCE_GATE: case BLOCK_TRAPDOOR:
            return getPlayerGamePrivilege(ePlayerGamePrivilege_CanUseDoorsAndSwitches) != 0;
        case BLOCK_CHEST: case BLOCK_FURNACE: case BLOCK_FURNACE_LIT: case BLOCK_DISPENSER: case BLOCK_BREWING_STAND:
        case BLOCK_ENCHANTMENT_TABLE: case BLOCK_CRAFTING_TABLE: case BLOCK_ANVIL: case BLOCK_ENDER_CHEST:
            return getPlayerGamePrivilege(ePlayerGamePrivilege_CanUseContainers) != 0;
    }
    return !getPlayerGamePrivilege(ePlayerGamePrivilege_CannotBuild);
}
bool Player::isAllowedToUse(const ItemInstance* item) const {
    if (!item || item->isNull() || !untrusted(this, ePlayerGamePrivilege_CannotBuild)) return true;
    Item* it = item->getItem();
    return it && (it->isFood() || item->id == ITEM_BOW || it->getUseAnimation() == 3);
}

bool Player::isAllowedToInteract(Entity* target) const {
    const int type = target->getEntityTypeId();
    if (type == EntityTypes::IdMinecart)
        return !gameOption(HOST_NO_TRUST) || getPlayerGamePrivilege(ePlayerGamePrivilege_CanUseContainers) || !((Minecart*)target)->isContainer();
    return (type != EntityTypes::IdSheep && type != EntityTypes::IdItemFrame) || isAllowedToBuild();
}
bool Player::isAllowedToMine() const { return !untrusted(this, ePlayerGamePrivilege_CannotMine); }
bool Player::isAllowedToBuild() const { return isAllowedToMine() && !untrusted(this, ePlayerGamePrivilege_CannotBuild); }
bool Player::isAllowedToAttackPlayers() const { return !hasInvisiblePrivilege() && !untrusted(this, ePlayerGamePrivilege_CannotAttackPlayers); }
bool Player::isAllowedToAttackAnimals() const { return !untrusted(this, ePlayerGamePrivilege_CannotAttackAnimals); }
bool Player::isAllowedToHurtEntity(Entity* target) const {
    switch (target->getEntityTypeId()) {
        case EntityTypes::IdPainting: case EntityTypes::IdItemFrame: case EntityTypes::IdBoat: case EntityTypes::IdMinecart: return isAllowedToMine();
    }
    return true;
}

bool Player::isAllowedToFly() const {
    return gameOption(HOST_PRIVILEGES) && getPlayerGamePrivilege(ePlayerGamePrivilege_CanFly) != 0;
}

bool Player::isAllowedToIgnoreExhaustion() const {
    return (gameOption(HOST_PRIVILEGES) && getPlayerGamePrivilege(ePlayerGamePrivilege_ClassicHunger) != 0) ||
           (isAllowedToFly() && flying);
}

bool Player::hasInvisiblePrivilege() const {
    return gameOption(HOST_PRIVILEGES) && getPlayerGamePrivilege(ePlayerGamePrivilege_Invisible) != 0;
}
bool Player::hasInvulnerablePrivilege() const {
    return gameOption(HOST_PRIVILEGES) && getPlayerGamePrivilege(ePlayerGamePrivilege_Invulnerable) != 0;
}
void Player::readAdditionalSaveData(CompoundTag* ) {}

void Player::jumpFromGround() {
    Mob::jumpFromGround();
    if (isSprinting()) {
        float rr = yRot * Mth::PI / 180;
        xd -= sinf(rr) * 0.2f;
        zd += cosf(rr) * 0.2f;
    }
    if (isSprinting()) {
        causeFoodExhaustion(FoodConstants::EXHAUSTION_SPRINT_JUMP);
    } else {
        causeFoodExhaustion(FoodConstants::EXHAUSTION_JUMP);
    }
}

void Player::checkMovementStatistiscs(float dx, float dy, float dz) {
    if (riding != 0) {
        return;
    }

    if (isWaterId((unsigned char)level->getTile(Mth::floor(x), Mth::floor(y), Mth::floor(z)))) {
        int distance = (int)roundf(sqrtf(dx * dx + dy * dy + dz * dz) * 100.0f);
        if (distance > 0) {
            causeFoodExhaustion(FoodConstants::EXHAUSTION_SWIM * distance * .01f);
        }
    } else if (isInWater()) {
        int horizontalDistance = (int)roundf(sqrtf(dx * dx + dz * dz) * 100.0f);
        if (horizontalDistance > 0) {
            causeFoodExhaustion(FoodConstants::EXHAUSTION_SWIM * horizontalDistance * .01f);
        }
    } else if (onLadder()) {

    } else if (onGround) {
        int horizontalDistance = (int)roundf(sqrtf(dx * dx + dz * dz) * 100.0f);
        if (horizontalDistance > 0) {
            if (isSprinting()) {
                causeFoodExhaustion(FoodConstants::EXHAUSTION_SPRINT * horizontalDistance * .01f);
            } else {
                causeFoodExhaustion(FoodConstants::EXHAUSTION_WALK * horizontalDistance * .01f);
            }
        }
    }
}

void Player::causeFoodExhaustion(float amount) {

    if (isAllowedToIgnoreExhaustion() || (isAllowedToFly() && flying)) return;
    if (flying) return;
    if ((g_gameMode && g_gameMode->isCreative()) || hasInvulnerablePrivilege()) return;
    if (!level->isClientSide) {
        foodData.addExhaustion(amount);
    }
}

bool Player::canEat(bool magicalItem) {
    return (magicalItem || foodData.needsFood()) && !(g_gameMode && g_gameMode->isCreative()) &&
           !hasInvulnerablePrivilege();
}

void Player::actuallyHurt(const DamageSource& source, int dmg) {
    if (!source.isBypassArmor() && isBlocking()) dmg = (1 + dmg) >> 1;
    dmg = getDamageAfterArmorAbsorb(source, dmg);
    dmg = getDamageAfterMagicAbsorb(source, dmg);
    causeFoodExhaustion(source.getFoodExhaustion());
    health -= dmg;
}

bool Player::canDestroy(int tileId) {
    if (materialOf((unsigned char)tileId).isAlwaysDestroyable()) return true;
    ItemInstance* item = inventory->getSelected();
    if (item && !item->isNull() && item->getItem()) return item->getItem()->canDestroySpecial(tileId);
    return false;
}

float Player::getDestroySpeed(int tileId) {
    float speed = 1.0f;
    ItemInstance* item = inventory->getSelected();
    if (item && !item->isNull() && item->getItem()) speed *= item->getItem()->getDestroySpeed(tileId);
    int efficiency = EnchantmentHelper::getDiggingBonus(this);
    if (efficiency > 0 && canDestroy(tileId)) speed += (efficiency * efficiency + 1);
    if (MobEffectInstance* e = getEffect(MobEffect::DIG_SPEED))    speed *= 1.0f + (e->amplifier + 1) * .2f;
    if (MobEffectInstance* e = getEffect(MobEffect::DIG_SLOWDOWN)) speed *= 1.0f - (e->amplifier + 1) * .2f;
    if (isUnderWater() && !EnchantmentHelper::hasWaterWorkerBonus(this)) speed /= 5;
    return speed;
}

bool Player::isUnderWater() {
    float yp = y + getHeadHeight();
    int xt = Mth::floor(x), yt = Mth::floor(yp), zt = Mth::floor(z);
    if (!isWaterId(worldBlock(level->w, xt, yt, zt))) return false;
    float hh = liquidTileHeight(worldData(level->w, xt, yt, zt)) - 1 / 9.0f;
    return yp < yt + 1 - hh;
}

int Player::decreaseAirSupply(int currentSupply) {
    int oxygenBonus = EnchantmentHelper::getOxygenBonus(this);
    if (oxygenBonus > 0 && sharedRandom.nextInt(oxygenBonus + 1) > 0) return currentSupply;
    return Mob::decreaseAirSupply(currentSupply);
}

#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

const int BED_HEAD_OFF[4][2] = { { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 0 } };

bool bedFindStandUpPosition(World* w, int x, int y, int z, int dir, int* ox, int* oy, int* oz) {
    for (int step = 0; step <= 1; step++) {
        int bx = x - BED_HEAD_OFF[dir][0] * step;
        int bz = z - BED_HEAD_OFF[dir][1] * step;
        for (int xi = bx - 1; xi <= bx + 1; xi++)
            for (int zi = bz - 1; zi <= bz + 1; zi++)
                if (isSolidPhys(worldBlock(w, xi, y - 1, zi)) &&
                    worldBlock(w, xi, y, zi) == BLOCK_AIR &&
                    worldBlock(w, xi, y + 1, zi) == BLOCK_AIR) {
                    *ox = xi; *oy = y; *oz = zi;
                    return true;
                }
    }
    return false;
}

bool Player::checkBed() {
    return level->getTile(bedX, bedY, bedZ) == BLOCK_BED;
}

int Player::startSleepInBed(int bx, int by, int bz) {
    if (isSleeping() || !isAlive()) return BED_OTHER_PROBLEM;
    if (Mth::abs(x - (bx + 0.5f)) > 3.0f ||
        Mth::abs((y - heightOffset) - by) > 4.0f ||
        Mth::abs(z - (bz + 0.5f)) > 3.0f) return BED_TOO_FAR_AWAY;
    if (worldIsDay()) return BED_NOT_POSSIBLE_NOW;

    {
        static EntityList monsters;
        AABB region(bx + 0.5f - 8.0f, by + 0.5f - 5.0f, bz + 0.5f - 8.0f,
                    bx + 0.5f + 8.0f, by + 0.5f + 5.0f, bz + 0.5f + 8.0f);
        if (level->getEntitiesOfClass(EntityTypes::BaseEnemy, region, monsters))
            return BED_NOT_SAFE;
    }
    int data = level->getData(bx, by, bz);
    int dir = data & 3;
    float xo2 = 0.5f, zo2 = 0.5f;
    switch (dir) {
        case 0: zo2 = 0.9f; break;
        case 1: xo2 = 0.1f; break;
        case 2: zo2 = 0.1f; break;
        case 3: xo2 = 0.9f; break;
    }

    setPos(bx + xo2, by + 0.5625f + heightOffset, bz + zo2);

    sleeping = true;
    sleepCounter = 0;
    bedX = bx; bedY = by; bedZ = bz;
    xd = yd = zd = 0.0f;
    return BED_OK;
}

void Player::stopSleepInBed(bool forcefulWakeUp, bool ) {
    if (!isSleeping()) return;
    World* w = level->w;
    if (level->getTile(bedX, bedY, bedZ) == BLOCK_BED) {

        worldSetData(w, bedX, bedY, bedZ, (unsigned char)(level->getData(bedX, bedY, bedZ) & ~4));
        int dir = level->getData(bedX, bedY, bedZ) & 3;
        int sx, sy, sz;
        if (!bedFindStandUpPosition(w, bedX, bedY, bedZ, dir, &sx, &sy, &sz)) {
            sx = bedX; sy = bedY + 1; sz = bedZ;
        }
        setPos(sx + 0.5f, sy + 0.1f + heightOffset, sz + 0.5f);

        setRespawnPosition(sx, sy, sz);
    }
    sleeping = false;
    sleepCounter = forcefulWakeUp ? 0 : SLEEP_DURATION;

}

void Player::nightPasses() {
    if (g_netClient || worldIsDay() || !isSleepingLongEnough()) return;
    for (int i = 0; i < level->playerCount; i++) {
        const Player* q = (Player*)level->players[i];
        if (!q->isSleepingLongEnough() && dimAtX((int)q->x) == g_dimension) return;
    }
    World* w = level->w;

    if (gameRule(RULE_DAYLIGHT_CYCLE)) {
        long nt = w->dayTime + TICKS_PER_DAY;
        w->dayTime = nt - (nt % TICKS_PER_DAY);
    }
    if (!gameRule(RULE_WEATHER_FIXED)) weatherStop(w);
    for (int i = 0; i < level->playerCount; i++) {
        Player* q = (Player*)level->players[i];
        if (i < level->localCount()) q->stopSleepInBed(false, true);
        else { q->sleeping = false; q->sleepCounter = 0; }
    }
    netAwake();
}

void Player::sleepTick() {
    if (sleeping) {
        sleepCounter++;
        if (sleepCounter > SLEEP_DURATION) sleepCounter = SLEEP_DURATION;
        if (!checkBed()) { stopSleepInBed(true, false); return; }
        nightPasses();
        if (!sleeping) return;
        if (worldIsDay()) stopSleepInBed(false, true);
    } else if (sleepCounter > 0) {
        sleepCounter++;
        if (sleepCounter >= SLEEP_DURATION + 10) sleepCounter = 0;
    }
}

#include "world/item/armor_item.h"
#include "client/gui/game_hints.h"

int Player::getEquipmentSlots(ItemInstance** out) {
    for (int i = 0; i < NUM_ARMOR; i++) out[i] = getArmor(i);
    return NUM_ARMOR;
}

ItemInstance* Player::getCarriedItem() {
    ItemInstance* sel = inventory->getSelected();
    return (sel && !sel->isNull()) ? sel : 0;
}

ItemInstance* Player::getArmor(int slot) {
    if (slot < 0 || slot >= NUM_ARMOR) return nullptr;
    if (armor[slot].isNull()) return nullptr;
    return &armor[slot];
}

Player::Blow Player::blow() {
    Blow b = { fallDistance > 0 && !onGround && !onLadder() && !isInWater() && !hasEffect(MobEffect::BLINDNESS) && riding == 0, isSprinting(), 0 };
    if (MobEffectInstance* e = getEffect(MobEffect::DAMAGE_BOOST)) b.more += (3 << e->amplifier);
    if (MobEffectInstance* e = getEffect(MobEffect::WEAKNESS))     b.more -= (2 << e->amplifier);
    return b;
}
void Player::attack(Entity* entity, const Blow* told) {
    if (!isAllowedToHurtEntity(entity)) return;
    if (g_netClient) {
        netUse(entity, true);
        if (isSprinting() && entity->isMob() && entity->isAlive()) { xd *= 0.6f; zd *= 0.6f; setSprinting(false); }
        return;
    }
    if (!entity->isAttackable()) return;
    const Blow how = told ? *told : blow();
    int dmg = inventory->getAttackDamage(entity) + how.more;
    int knockback = 0;
    int magicBoost = 0;
    Mob* mob = entity->isMob() ? (Mob*)entity : 0;
    if (mob) {
        magicBoost = EnchantmentHelper::getDamageBonus(this, mob);
        knockback += EnchantmentHelper::getKnockbackBonus(this, mob);
    }
    if (how.sprint) knockback += 1;
    if (dmg <= 0 && magicBoost <= 0) return;

    const bool bCrit = how.crit && mob != 0;
    if (bCrit) dmg += sharedRandom.nextInt(dmg / 2 + 2);
    dmg += magicBoost;
    bool setOnFireTemporarily = false;
    int fireAspect = EnchantmentHelper::getFireAspect(this);
    if (mob && fireAspect > 0 && !entity->isOnFire()) {
        setOnFireTemporarily = true;
        entity->setOnFire(1);
    }
    bool wasHurt = entity->hurt(DamageSource::playerAttack(this), dmg);
    if (wasHurt) {
        if (dmg >= 18 && g_level.isLocalPlayer(this)) achievementAward(ACH_OVERKILL);
        if (knockback > 0) {
            entity->push(-sinf(yRot * Mth::PI / 180) * knockback * .5f, 0.1f,
                          cosf(yRot * Mth::PI / 180) * knockback * .5f);
            xd *= 0.6f;
            zd *= 0.6f;
            setSprinting(false);
        }
        if (bCrit) { particlesCritEmitter(entity->entityId, false); netCrit(entity, false); }
        if (magicBoost > 0) { particlesCritEmitter(entity->entityId, true); netCrit(entity, true); }
        setLastHurtMob(entity);
        if (mob) ThornsEnchantment::doThornsAfterAttack(this, mob, sharedRandom);
    }
    ItemInstance* item = inventory->getSelected();
    if (item && !item->isNull() && item->getItem() && mob) {
        item->getItem()->hurtEnemy(item, mob, this);
    }
    if (mob) {
        if (entity->isAlive()) directAllTameWolvesOnTarget(mob, true);

        if (fireAspect > 0 && wasHurt) entity->setOnFire(fireAspect * 4);
        else if (setOnFireTemporarily) entity->clearFire();
    }
    causeFoodExhaustion(FoodConstants::EXHAUSTION_ATTACK);
}

bool Player::isBlocking() const {
    Item* used = isUsingItem() ? item.getItem() : 0;
    return used && used->getUseAnimation() == 3;
}

int Player::getTicksUsingItem() const {
    if (!isUsingItem()) return 0;
    Item* used = item.getItem();
    return used ? used->getMaxUseDuration() - useItemDuration : 0;
}

void Player::startUsingItem(const ItemInstance& used, int duration) {

    if (item.matches(&used) && item.count == used.count) return;
    item = used;
    useItemDuration = duration;
}

void Player::stopUsingItem() {
    item.setNull();
    useItemDuration = 0;

}

void Player::releaseUsingItem() {
    if (!item.isNull()) {
        Item* used = item.getItem();
        if (used) used->releaseUsing(&item, this, useItemDuration);
    }
    stopUsingItem();
}

void Player::completeUsingItem() {
    if (item.isNull()) return;
    if (g_level.isLocalPlayer(this)) hintsCompleteUsingItem(item.id);
    if (g_level.isLocalPlayer(this)) achievementsOnFoodEaten(item.id, item.data, foodData.getFoodLevel());
    spawnEatParticles(&item, 10);

    ItemInstance* selected = inventory->getSelected();
    bool sameStack = selected && item.matches(selected);
    Item* used = item.getItem();
    if (used) used->useTimeDepleted(&item, this);
    if (sameStack) {

        if (item.isNull())                        inventory->consumeSelected();
        else if (item.id != selected->id)         inventory->replaceSelected(item.id, (unsigned char)item.data);
        else                                      *selected = item;
    }
    stopUsingItem();
}

void Player::spawnEatParticles(const ItemInstance* used, int count) {
    if (!used || used->isNull()) return;
    Item* usedItem = used->getItem();
    int anim = usedItem ? usedItem->getUseAnimation() : 0;
    if (anim == 2) {
        level->playSound(this, "random.drink", 0.5f, (rand() / (float)RAND_MAX) * 0.1f + 0.9f);
        return;
    }
    if (anim != 1) return;
    int iconCell = itemFlatIcon(used->id, (unsigned char)used->data);

    particlesEat(x, y + getHeadHeight(), z, yRot, xRot, iconCell, count);

    float r1 = rand() / (float)RAND_MAX, r2 = rand() / (float)RAND_MAX;
    level->playSound(this, "random.eat", 0.5f + 0.5f * (rand() % 2), (r1 - r2) * 0.2f + 1.0f);
}

void Player::setArmor(int slot, const ItemInstance* item) {
    if (slot < 0 || slot >= NUM_ARMOR) return;
    if (!item) armor[slot].setNull();
    else       armor[slot] = *item;
}

static bool isArmorItem(const ItemInstance& it) {
    if (it.isNull()) return false;
    Item* item = it.getItem();
    return item && item->isArmor();
}

int Player::getArmorValue() {
    int val = 0;
    for (int i = 0; i < NUM_ARMOR; i++)
        if (isArmorItem(armor[i]))
            val += ((ArmorItem*)armor[i].getItem())->getDefense();
    return val;
}

void Player::hurtArmor(int dmg) {
    dmg = dmg / 4; if (dmg < 1) dmg = 1;
    for (int i = 0; i < NUM_ARMOR; i++) {
        if (!isArmorItem(armor[i])) continue;
        armor[i].hurt(dmg, this);
        if (armor[i].count == 0) armor[i].setNull();
    }
}

void Player::increaseXp(int i) {
    score += i;
    const int before = experienceLevel;
    xpAdd(experienceLevel, experienceProgress, totalExperience, i);

    if (experienceLevel / 5 > before / 5 && (!lastLevelUpTick || level->w->time - lastLevelUpTick > 100)) {
        level->playSound(this, "random.levelup", (experienceLevel > 30 ? 1.0f : experienceLevel / 30.0f) * 0.75f, 1.0f);
        lastLevelUpTick = level->w->time;
    }
}

void Player::withdrawExperienceLevels(int amount) {
    experienceLevel -= amount;
    if (experienceLevel < 0) experienceLevel = 0;
}

int Player::getXpNeededForNextLevel() const { return xpNeededForNextLevel(experienceLevel); }
