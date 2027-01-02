
#include "net/net_game.h"
#include "client/achievements.h"
#include "world/level/game_options.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/level/tile/tile.h"
#include "util/prof.h"
#include "world/entity/mob.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/storage/chunk_entities.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/entity/ai/look_control.h"
#include "world/entity/ai/move_control.h"
#include "world/entity/ai/jump_control.h"
#include "world/entity/ai/body_control.h"
#include "world/entity/ai/sensing.h"
#include "world/level/pathfinder/path_navigation.h"
#include "client/player/physics.h"

float mobAiRange() {
    extern float g_viewDist;
    return (g_viewDist <= 16.0f) ? 32.0f : 48.0f;
}

bool mobSeenToTheEdge(const Entity* e) {
#if defined(PLATFORM_PS2) || defined(PLATFORM_GC)
    (void)e;
    return false;
#else
#if defined(PLATFORM_PSP)
    extern int g_lowMemPsp;
    if (g_lowMemPsp) return false;
#endif
    const int id = e->getEntityTypeId();
    return id == EntityTypes::IdGhast || id == EntityTypes::IdEnderDragon;
#endif
}
#include "client/player/player_state.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"
#include "world/entity/monster/creeper.h"
#include "world/entity/item_entity.h"
#include "world/entity/entity_types.h"
#include "world/item/item.h"
#include "world/item/armor_item.h"
#include "client/renderer/particle.h"
#include "client/gui/hud.h"
#include "util/mth.h"
#include "world/entity/experience_orb.h"
#include "world/entity/animal/tamable_animal.h"
#include <cmath>
#include <vector>

extern World g_world;

static inline int ifloor(float v) { int i = (int)v; return (v < 0 && v != i) ? i - 1 : i; }

Mob::Mob(Level* level)
:   Entity(level),
    xxa(0), yya(0), yRotA(0), flying(false), jumping(false),

    flyingSpeed(0.02f), walkingSpeed(0.1f), flySlowdown(1.0f), defaultLookAngle(0.0f),
    health(10), lastHealth(0), lastHurt(0),
    hurtTime(0), hurtDuration(0), deathTime(0), attackTime(0), lastHurtByPlayerTime(0), noJumpDelay(0),
    invulnerableDuration(20), dmgSpill(0), hurtDir(0), noActionTime(0),
    yHeadRot(0), yHeadRotO(0), yBodyRot(0), yBodyRotO(0),
    walkAnimSpeed(0), walkAnimSpeedO(0),
    walkAnimPos(0), walkAnimPosO(0),
    run(0), oRun(0), animStep(0), animStepO(0), lookTime(0),
    attackAnim(0), oAttackAnim(0), swingTime(-1), swinging(false), swingOdd(false),
    lastHurtByMobId(0), lastHurtByMobTime(0), lastHurtMobId(0), attackTargetId(0),
    speed(0.7f), ambientSoundTime(0)
{
    fromSpawner = false;
    blocksBuilding = true;
    footSize = 0.5f;
    health = getMaxHealth();

    lookControl = new LookControl(this);
    moveControl = new MoveControl(this);
    jumpControl = new JumpControl(this);
    bodyControl = new BodyControl(this);
    navigation  = new PathNavigation(this, level, 16.0f);
    sensing     = new Sensing(this);
}

Mob::~Mob() {
    delete lookControl; delete moveControl; delete jumpControl;
    delete bodyControl; delete navigation;  delete sensing;
    clearGear();
}

void Mob::clearGear() {
    if (!gear) return;
    for (int i = 0; i < 5; i++) delete gear->item[i];
    delete gear;
    gear = 0;
}

void Mob::setGear(int slot, const ItemInstance& item) {
    if (!gear) {
        if (item.isNull()) return;
        gear = new MobGear;
        for (int i = 0; i < 5; i++) { gear->item[i] = 0; gear->drop[i] = 0.085f; }
    }
    delete gear->item[slot];
    gear->item[slot] = item.isNull() ? 0 : new ItemInstance(item);
}

int Mob::gearSlotFor(const ItemInstance& item) {
    if (item.id == BLOCK_PUMPKIN || item.id == ITEM_SKULL) return 4;
    const Item* i = item.getItem();
    return i && i->isArmor() ? 4 - ((const ArmorItem*)i)->getSlot() : 0;
}

int Mob::getEquipmentSlots(ItemInstance** out) {
    if (!gear) return 0;
    for (int i = 0; i < 4; i++) out[i] = gear->item[4 - i];
    return 4;
}

int Mob::getArmorValue() {
    int v = 0;
    for (int i = 1; gear && i < 5; i++)
        if (gear->item[i] && gear->item[i]->getItem() && gear->item[i]->getItem()->isArmor())
            v += ((ArmorItem*)gear->item[i]->getItem())->getDefense();
    return v;
}

void Mob::rollPickUpLoot() {
    static const float P[4] = { 0.0f, 0.1f, 0.15f, 0.45f };
    canPickUpLoot = sharedRandom.nextFloat() < P[level->getDifficulty() & 3];
}

void Mob::wearRandomArmor() {
    static const float P[4] = { 0.0f, 0.0f, 0.05f, 0.07f };
    const int difficulty = level->getDifficulty() & 3;
    if (sharedRandom.nextFloat() >= P[difficulty]) return;
    static const short HELMET[5] = { ITEM_HELMET_CLOTH, ITEM_HELMET_GOLD, ITEM_HELMET_CHAIN, ITEM_HELMET_IRON, ITEM_HELMET_DIAMOND };
    int kind = sharedRandom.nextInt(2);
    for (int i = 0; i < 3; i++) if (sharedRandom.nextFloat() < 0.095f) kind++;
    const float stop = difficulty == 3 ? 0.1f : 0.25f;
    for (int slot = 4; slot >= 1; slot--) {
        if (slot < 4 && sharedRandom.nextFloat() < stop) break;
        if (!getGear(slot)) setGear(slot, ItemInstance((short)(HELMET[kind] + 4 - slot), 1, 0));
    }
}

void Mob::enchantGear() {
    static const float HAND[4] = { 0.0f, 0.0f, 0.1f, 0.2f }, WORN[4] = { 0.0f, 0.0f, 0.25f, 0.5f };
    const int difficulty = level->getDifficulty() & 3;
    for (int slot = 0; slot < 5; slot++)
        if (getGear(slot) && sharedRandom.nextFloat() < (slot ? WORN : HAND)[difficulty])
            EnchantmentHelper::enchantItem(sharedRandom, *getGear(slot), 5 + difficulty * sharedRandom.nextInt(6));
}

void Mob::pickUpLoot() {
    if (!canPickUpLoot || health <= 0 || ((tickCount + entityId) % 5) || !gameRule(RULE_MOB_GRIEFING)) return;
    static EntityList near;
    level->getEntitiesOfType(EntityTypes::IdItemEntity, bb.grow(1.0f, 0.0f, 1.0f), near);
    for (size_t i = 0; i < near.size(); i++) {
        ItemEntity* drop = (ItemEntity*)near[i];
        if (drop->removed || drop->item.isNull()) continue;
        const ItemInstance found = drop->item;
        const int slot = gearSlotFor(found);
        const ItemInstance* have = getGear(slot);
        if (have) {
            const Item *a = found.getItem(), *b = have->getItem();
            const bool ka = a && (slot ? a->isArmor() : a->isWeapon()), kb = b && (slot ? b->isArmor() : b->isWeapon());
            if (!ka) continue;
            if (kb) {
                const int va = slot ? ((const ArmorItem*)a)->getDefense() : a->getAttackDamage(this);
                const int vb = slot ? ((const ArmorItem*)b)->getDefense() : b->getAttackDamage(this);
                if (va != vb ? va < vb : !(found.data > have->data || (found.hasTag() && !have->hasTag()))) continue;
            }
            if (sharedRandom.nextFloat() - 0.1f < gear->drop[slot]) {
                const ItemInstance old = *have;
                spawnAtLocation(old, 0);
            }
        }
        setGear(slot, found);
        gear->drop[slot] = 2.0f;
        persistenceRequired = true;
        level->playSound(this, "random.pop", 0.2f,
                         ((sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.7f + 1.0f) * 2.0f);
        drop->remove();
    }
}

void Mob::dropGear(bool killedByPlayer, int looting) {
    for (int slot = 0; gear && slot < 5; slot++) {
        ItemInstance* item = gear->item[slot];
        const bool pickedUp = gear->drop[slot] > 1.0f;
        if (!item || !(killedByPlayer || pickedUp)) continue;
        if (sharedRandom.nextFloat() - looting * 0.01f >= gear->drop[slot]) continue;
        const int most = item->getItem() ? item->getItem()->getMaxDamage() : 0;
        if (!pickedUp && most > 0) {
            const int k = most - 25 > 1 ? most - 25 : 1;
            int d = most - sharedRandom.nextInt(sharedRandom.nextInt(k) + 1);
            if (d > k) d = k;
            item->data = (short)(d < 1 ? 1 : d);
        }
        spawnAtLocation(*item, 0);
        setGear(slot, ItemInstance());
    }
}

void Mob::setLastHurtByMob(Mob* m) {
    lastHurtByMobId   = m ? m->entityId : 0;
    lastHurtByMobTime = m ? 60 : 0;
}

Entity* Mob::getTarget() {
    if (!attackTargetId) return 0;
    Entity* e = level->getEntity(attackTargetId);

    if (!e || !e->isAlive() ||
        (e->isPlayer() && ((Player*)e)->inventory->isCreative())) { attackTargetId = 0; return 0; }
    return e;
}

Mob* Mob::getLastHurtByMob() {
    if (!lastHurtByMobId) return 0;
    Entity* e = level->getEntity(lastHurtByMobId);
    if (!e || !e->isAlive() || !e->isMob()) { setLastHurtByMob(0); return 0; }
    return (Mob*)e;
}

Mob* Mob::getLastHurtMob() {
    if (!lastHurtMobId) return 0;
    Entity* e = level->getEntity(lastHurtMobId);
    if (!e || !e->isAlive() || !e->isMob()) { lastHurtMobId = 0; return 0; }
    return (Mob*)e;
}

PathNavigation* Mob::getNavigation() {
    return riding && riding->getEntityTypeId() == EntityTypes::IdChicken ? ((Mob*)riding)->navigation : navigation;
}

void Mob::newServerAiStep() {
    noActionTime++;
    checkDespawn();
    if (removed) return;
    jumping = false;
    PROF_MOB_PART(PMOB_GOALS, goalSelector2.tick(); goalSelector.tick());
    PROF_MOB_PART(PMOB_NAV, navigation->tick());
    serverAiMobStep();
    moveControl->tick();
    lookControl->tick();
    jumpControl->tick();
}

bool Mob::isFreeM(float dx, float dy, float dz) {
    float x0 = x - bbWidth * 0.5f + dx, x1 = x + bbWidth * 0.5f + dx;
    float y0 = y - heightOffset + dy,      y1 = y0 + bbHeight;
    float z0 = z - bbWidth * 0.5f + dz, z1 = z + bbWidth * 0.5f + dz;
    for (int X = ifloor(x0); X < ifloor(x1 + 1.0f); X++)
    for (int Z = ifloor(z0); Z < ifloor(z1 + 1.0f); Z++)
    for (int Y = ifloor(y0); Y < ifloor(y1 + 1.0f); Y++) {
        unsigned char blk = worldBlock(&g_world, X, Y, Z);
        if (isLiquidId(blk)) return false;
        BlockAABB boxes[TILE_MAX_BOXES];
        int num = getBlockAABBs(&g_world, X, Y, Z, boxes);
        for (int i = 0; i < num; i++) {
            if (x0 < boxes[i].x1 && x1 > boxes[i].x0 &&
                y0 < boxes[i].y1 && y1 > boxes[i].y0 &&
                z0 < boxes[i].z1 && z1 > boxes[i].z0) {
                return false;
            }
        }
    }
    return true;
}

unsigned char Mob::bodyBlock() {
    return worldBlock(&g_world, ifloor(x), ifloor(y - heightOffset + 0.4f), ifloor(z));
}

bool Mob::onLadder() {
    int px = (int)floorf(x);
    int pz = (int)floorf(z);
    unsigned char b0 = worldBlock(&g_world, px, (int)floorf(y - heightOffset), pz);
    unsigned char b1 = worldBlock(&g_world, px, (int)floorf(y - heightOffset + 1.0f), pz);

    return isLadder(b0) || isLadder(b1) || isVine(b0) || isVine(b1);
}

void Mob::travel(float xs, float yf) {

    bool inWater = isInWater(), inLava = inWater ? false : isInLava();
    if (inWater) {
        float yo = y;
        moveRelative(xs, yf, useNewAi() ? 0.04f : 0.02f);
        move(xd, yd, zd);
        xd *= 0.80f; yd *= 0.80f; zd *= 0.80f;
        yd -= 0.02f;
        if (horizontalCollision && isFreeM(xd, yd + 0.6f - y + yo, zd))
            yd = 0.3f;
    } else if (inLava) {
        float yo = y;
        moveRelative(xs, yf, 0.02f);
        move(xd, yd, zd);
        xd *= 0.50f; yd *= 0.50f; zd *= 0.50f;
        yd -= 0.02f;
        if (horizontalCollision && isFreeM(xd, yd + 0.6f - y + yo, zd))
            yd = 0.3f;
    } else {

        float friction = 0.91f;
        if (onGround) {
            unsigned char under = worldBlock(&g_world, (int)floorf(x),
                                             (int)floorf(bb.y0 - 0.5f), (int)floorf(z));
            friction = (under == BLOCK_AIR) ? 0.546f
                                            : Tile::tiles[under]->slipperiness * 0.91f;
        }
        float f3 = friction * friction * friction;
        float friction2 = (0.6f * 0.6f * 0.91f * 0.91f * 0.6f * 0.91f) / f3;

        moveRelative(xs, yf, onGround ? (useNewAi() ? getSpeed() : walkingSpeed) * getWalkingSpeedModifier() * friction2
                                      : flyingSpeed);

        bool ladder = onLadder();
        if (ladder) {
            fallDistance = 0.0f;
            if (yd < -0.15f) yd = -0.15f;

            if (isSneaking() && yd < 0.0f) yd = 0.0f;
        }

        move(xd, yd, zd);

        if (horizontalCollision && ladder) {
            yd = 0.2f;
        }

        yd -= 0.08f;
        yd *= 0.98f;

        const float hdrag = friction * flySlowdown;
        xd *= hdrag;
        zd *= hdrag;
    }
}

static const float MOB_RADDEG = 180.0f / 3.14159265f;

float Mob::getVoicePitch() {
    float base = isBaby() ? 1.5f : 1.0f;
    return (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + base;
}

void Mob::playAmbientSound() {
    const char* ambient = getAmbientSound();
    if (ambient) level->playSound(this, ambient, getSoundVolume(), getVoicePitch());
}

void Mob::baseTick() {
    Entity::baseTick();
    if (lastHurtByPlayerTime > 0) lastHurtByPlayerTime--;

    if (((ambientSoundTime++ & 15) == 0) && (rand() % 2000) < ambientSoundTime) {
        ambientSoundTime = -getAmbientSoundInterval();
        playAmbientSound();
    }

    if (isAlive() && isInWall()) hurt(DamageSource::inWall, 1);

    if (isAlive() && !isWaterMob() && !hasEffect(MobEffect::WATER_BREATHING) &&
        isWaterId(worldBlock(&g_world, (int)floorf(x),
                             (int)floorf(y + bbHeight * 0.85f), (int)floorf(z)))) {

        airSupply = decreaseAirSupply(airSupply);
        if (airSupply == -20) {
            airSupply = 0;
            for (int i = 0; i < 8; i++) {
                float ox = sharedRandom.nextFloat() - sharedRandom.nextFloat();
                float oy = sharedRandom.nextFloat() - sharedRandom.nextFloat();
                float oz = sharedRandom.nextFloat() - sharedRandom.nextFloat();
                particlesBubble(x + ox, y + oy, z + oz, xd, yd, zd);
            }
            hurt(DamageSource::drown, 2);
        }
        onFire = 0;
    } else {
        airSupply = TOTAL_AIR_SUPPLY;
    }

    if (attackTime > 0) attackTime--;
    if (hurtTime > 0) hurtTime--;
    if (invulnerableTime > 0) invulnerableTime--;
    if (health <= 0) tickDeath();
    animStepO = animStep;
    yBodyRotO = yBodyRot;
    yHeadRotO = yHeadRot;

    sensing->clear();

    if (lastHurtByMobId > 0) {
        if (lastHurtByMobTime <= 0) setLastHurtByMob(0);
        else                        lastHurtByMobTime--;
    }

    tickEffects();
}

void Mob::tickEffects() {
    for (std::map<int, MobEffectInstance>::iterator it = activeEffects.begin();
         it != activeEffects.end();) {
        if (!it->second.tick(this)) {
            MobEffectInstance gone = it->second;
            activeEffects.erase(it++);
            onEffectRemoved(gone);
        } else {
            ++it;
        }
    }
    if (effectsDirty) {
        if (activeEffects.empty()) {
            effectColor = 0;
            effectsAmbient = false;
            invisible = false;
        } else {
            const MobEffectInstance* values[MobEffect::NUM_EFFECTS];
            int n = 0;
            for (std::map<int, MobEffectInstance>::iterator it = activeEffects.begin();
                 it != activeEffects.end() && n < MobEffect::NUM_EFFECTS; ++it)
                values[n++] = &it->second;
            effectColor = mobEffectsColor(values, n);
            effectsAmbient = true;
            for (int i = 0; i < n; i++) effectsAmbient = effectsAmbient && values[i]->ambient;
            invisible = hasEffect(MobEffect::INVISIBILITY);
        }
        effectsDirty = false;
    }
    if (isPlayer()) { FxQuiet own; effectSwirl(); }
    else effectSwirl();
}
void Mob::effectSwirl() {

    if (effectColor > 0 && (invisible ? sharedRandom.nextInt(15) == 0 : sharedRandom.nextBoolean()) &&
        (!effectsAmbient || sharedRandom.nextInt(5) == 0)) {
        float red   = (float)((effectColor >> 16) & 0xff) / 255.0f;
        float green = (float)((effectColor >> 8) & 0xff) / 255.0f;
        float blue  = (float)(effectColor & 0xff) / 255.0f;
        particlesMobSpell(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth,
                          y + sharedRandom.nextFloat() * bbHeight - heightOffset,
                          z + (sharedRandom.nextFloat() - 0.5f) * bbWidth, red, green, blue);
    }
}

void Mob::removeAllEffects() {
    for (std::map<int, MobEffectInstance>::iterator it = activeEffects.begin();
         it != activeEffects.end();) {
        MobEffectInstance gone = it->second;
        activeEffects.erase(it++);
        onEffectRemoved(gone);
    }
}

MobEffectInstance* Mob::getEffect(int id) {
    std::map<int, MobEffectInstance>::iterator it = activeEffects.find(id);
    return it == activeEffects.end() ? 0 : &it->second;
}

void Mob::addEffect(const MobEffectInstance& newEffect) {
    if (g_netHost && isPlayer() && netEffect(this, newEffect)) return;
    if (!canBeAffected(newEffect)) return;
    std::map<int, MobEffectInstance>::iterator it = activeEffects.find(newEffect.id);
    if (it != activeEffects.end()) {
        it->second.update(newEffect);
        onEffectUpdated(it->second);
    } else {
        MobEffectInstance& added = activeEffects[newEffect.id] = newEffect;
        onEffectAdded(added);
    }
}

void Mob::removeEffect(int id) {
    std::map<int, MobEffectInstance>::iterator it = activeEffects.find(id);
    if (it == activeEffects.end()) return;
    MobEffectInstance gone = it->second;
    activeEffects.erase(it);
    onEffectRemoved(gone);
}

bool Mob::canBeAffected(const MobEffectInstance& newEffect) {
    if (getMobType() == UNDEAD) {
        int id = newEffect.id;
        if (id == MobEffect::REGENERATION || id == MobEffect::POISON) return false;
    }
    return true;
}

float Mob::getWalkingSpeedModifier() {
    float speed = 1.0f;
    if (MobEffectInstance* e = getEffect(MobEffect::MOVEMENT_SPEED))
        speed *= 1.0f + .2f * (e->amplifier + 1);
    if (MobEffectInstance* e = getEffect(MobEffect::MOVEMENT_SLOWDOWN))
        speed *= 1.0f - .15f * (e->amplifier + 1);
    return speed;
}

void Mob::updateWalkAnim() {
    walkAnimSpeedO = walkAnimSpeed;
    float amp = (isOnFire() || hurtTime > 0) ? 1.5f : 1.0f;
    if (!onGround && yd > 0.0f) amp *= 0.35f;
    float xxd = x - xo, zzd = z - zo;
    float wst = sqrtf(xxd * xxd + zzd * zzd) * 4.0f;
    if (wst > 1.0f) wst = 1.0f;
    if (wst <= 0.0f) {
        float turn = fabsf(yBodyRot - yBodyRotO) * 0.15f;
        wst = (turn > 0.5f) ? 0.5f : turn;
    }
    walkAnimSpeed += (wst * amp - walkAnimSpeed) * 0.4f;
    walkAnimPosO = walkAnimPos;
    walkAnimPos += walkAnimSpeed;
}

void Mob::outOfWorld() {
    hurt(DamageSource::outOfWorld, 4);
}

void Mob::jumpFromGround() {
    yd = 0.42f;
    if (MobEffectInstance* jump = getEffect(MobEffect::JUMP)) yd += (jump->amplifier + 1) * 0.1f;
}

int Mob::getMaxFallDistance() {
    if (!getTarget()) return 3;
    const int risk = (int)(health - getMaxHealth() * 0.33f) - (3 - level->getDifficulty()) * 4;
    return 3 + (risk > 0 ? risk : 0);
}

void Mob::causeFallDamage(float dist) {
    if (MobEffectInstance* jump = getEffect(MobEffect::JUMP)) dist -= jump->amplifier + 1;
    int d = (int)ceilf(dist - 3.0f);
    if (d <= 0) return;
    level->playSound(this, d > 4 ? "damage.fallbig" : "damage.fallsmall", 0.75f, 1.0f);
    hurt(DamageSource::fall, d);

    int xt = ifloor(x), yt = ifloor(y - 0.2f - heightOffset), zt = ifloor(z);
    int t = level->getTile(xt, yt, zt);
    if (t > 0) level->playLandSound(this, xt, yt, zt, t);
}

bool Mob::canSee(Entity* e) {
    if (!e) return false;
    float ay = (y - heightOffset) + bbHeight * 0.85f;
    float by = (e->y - e->heightOffset) + e->bbHeight * 0.85f;
    return !worldClip(level->w, x, ay, z, e->x, by, e->z, false, false).hit;
}

void Mob::tickDeath() {
    deathTime++;
    if (deathTime > TicksPerSecond) {
        dropDeathExperience();

        particlesMobDeath(x, y - heightOffset, z, bbWidth, bbHeight);
        remove();
    }
}

void Mob::checkDespawn() {
    if (persistenceRequired) { noActionTime = 0; return; }
    const LocalPlayer* p = level->nearestPlayer(x, y, z);
    if (!p) return;
    float pdx = p->x - x;
    float pdy = p->y - y;
    float pdz = p->z - z;
    float sd = pdx * pdx + pdy * pdy + pdz * pdz;
    bool removeIfFar = removeWhenFarAway();
    if (removeIfFar && sd > 96.0f * 96.0f) { remove(); return; }
    if (noActionTime > 30 * 20 && sharedRandom.nextInt(800) == 0 &&
        removeIfFar && sd > 32.0f * 32.0f)
        remove();
    else if (sd < 32.0f * 32.0f || getCreatureBaseType() == EntityTypes::BaseEnemy)
        noActionTime = 0;
}

static const int EXTRA_WANDER_MAX = 3, EXTRA_WANDER_TICKS = 20 * 30;
static int s_extraIds[EXTRA_WANDER_MAX], s_extraDir[EXTRA_WANDER_MAX], s_extraCount = 0, s_extraTicks = 0;

void Mob::tickExtraWandering(Level* level) {
    if (++s_extraTicks % EXTRA_WANDER_TICKS) return;
    censusForget(EXTRA_WANDER_MAX);
    int last = s_extraCount ? s_extraIds[s_extraCount - 1] : -1;
    s_extraCount = 0;

    for (int wrap = 0; s_extraCount < EXTRA_WANDER_MAX && wrap < 2; ) {
        int next = 0x7FFFFFFF, dir = 0;
        for (size_t i = 0; i < level->entities.size(); i++) {
            Entity* e = level->entities[i];
            if (e->removed || e->entityId <= last || e->entityId >= next || !e->isDespawnProtected()
                || !level->canTickAt(e->x, e->z)) continue;
            bool taken = false;
            for (int k = 0; k < s_extraCount; k++) taken |= s_extraIds[k] == e->entityId;
            if (taken) continue;
            next = e->entityId;

            dir = (next + s_extraTicks / EXTRA_WANDER_TICKS) & 3;
            const LocalPlayer* p = level->nearestPlayer(e->x, e->y, e->z);
            const float dx = p ? e->x - p->x : 0, dz = p ? e->z - p->z : 0;
            if (dx * dx + dz * dz > 64.0f * 64.0f) dir = (dx > 0) | (dz > 0) << 1;
        }
        if (next == 0x7FFFFFFF) { wrap++; last = -1; continue; }
        s_extraDir[s_extraCount] = dir;
        s_extraIds[s_extraCount++] = last = next;
    }
}

int Mob::extraWanderQuadrant() const {
    for (int k = 0; k < s_extraCount; k++)
        if (s_extraIds[k] == entityId) return s_extraDir[k];
    return -1;
}

void Mob::lookAt(Entity* e, float yMax, float xMax) {
    float xd = e->x - x;
    float yd;
    float zd = e->z - z;
    if (e->isMob()) {
        Mob* mob = (Mob*)e;
        yd = (y + getHeadHeight()) - (mob->y + mob->getHeadHeight());
    } else {
        yd = (e->bb.y0 + e->bb.y1) / 2 - (y + getHeadHeight());
    }
    float sd = sqrtf(xd * xd + zd * zd);
    float yRotD = atan2f(zd, xd) * 180 / 3.14159265f - 90;
    float xRotD = -(atan2f(yd, sd) * 180 / 3.14159265f);
    xRot = -Mth::clampRotate(xRot, xRotD, xMax);
    yRot = Mth::clampRotate(yRot, yRotD, yMax);
}

void Mob::updateAi() {
    noActionTime++;
    checkDespawn();
    if (removed) return;
    xxa = 0; yya = 0;

    const LocalPlayer* p = level->nearestPlayer(x, y, z);
    if (lookTime <= 0 && p && sharedRandom.nextFloat() < 0.02f) {
        float dx = p->x - x, dz = p->z - z;
        if (dx * dx + dz * dz < 64.0f) lookTime = 10 + sharedRandom.nextInt(20);
    }
    if (lookTime > 0 && p) {
        lookTime--;
        float dx = p->x - x, dz = p->z - z;
        float want = atan2f(dz, dx) * MOB_RADDEG - 90.0f;
        float diff = want - yRot;
        while (diff < -180.0f) diff += 360.0f;
        while (diff >= 180.0f) diff -= 360.0f;
        if (diff >  10.0f) diff =  10.0f;
        if (diff < -10.0f) diff = -10.0f;
        yRot += diff;
    } else {
        if (sharedRandom.nextFloat() < 0.05f)
            yRotA = (sharedRandom.nextFloat() - 0.5f) * 20.0f;
        yRot += yRotA;
    }
    xRot = defaultLookAngle;

    applySwimUrge();
}

void Mob::applySwimUrge() {
    if (sharedRandom.nextFloat() < 0.8f && (isInWater() || isInLava())) jumping = true;
}

void Mob::aiStep() {
    if (noJumpDelay > 0) noJumpDelay--;

    bool farAway = false;
    if (const LocalPlayer* p = level->nearestPlayer(x, y, z)) {
        float ddx = x - p->x, ddy = y - p->y, ddz = z - p->z;
        float range = mobAiRange();
        extern float g_viewDist;
        if (mobSeenToTheEdge(this)) range = fmaxf(range, g_viewDist * 1.5f + 8.0f);
        farAway = (ddx * ddx + ddy * ddy + ddz * ddz) > range * range
                  && extraWanderQuadrant() < 0;
    }

    if (isImmobile() || farAway) {

        if (farAway) { noActionTime++; checkDespawn(); if (removed) return; }
        jumping = false; xxa = 0; yya = 0; yRotA = 0;

        if (farAway) applySwimUrge();
    } else if (!level->isClientSide) {

        PROF_MOB_PART(PMOB_AI, if (useNewAi()) newServerAiStep(); else updateAi());
    }

    if (!useNewAi()) yHeadRot = yRot;

    bool inWater = isInWater(), inLava = inWater ? false : isInLava();

    if (jumping) {
        if (inWater || inLava) yd += 0.04f;
        else if (onGround && noJumpDelay == 0) {
            jumpFromGround();
            noJumpDelay = 10;
        }
    } else {
        noJumpDelay = 0;
    }

    xxa *= 0.98f; yya *= 0.98f; yRotA *= 0.9f;

    bool atRest = false;
    if (farAway && onGround && !inWater && !inLava &&
        fabsf(xd) < 0.003f && fabsf(zd) < 0.003f && yd <= 0.0f) {
        const unsigned char under = worldBlock(&g_world, (int)floorf(x),
                                               (int)floorf(bb.y0 - 0.01f), (int)floorf(z));
        atRest = isSolidPhys(under);
    }
    if (atRest) {
        xd = zd = 0.0f;
        yd = 0.0f;
    } else {
        float nf = flyingSpeed;
        flyingSpeed *= getWalkingSpeedModifier();
        PROF_MOB_PART(PMOB_TRAVEL, travel(xxa, yya));
        flyingSpeed = nf;
    }

    if (!farAway && pushesOthers()) PROF_MOB_PART(PMOB_PUSH, {
        AABB region = bb.grow(0.2f, 0.0f, 0.2f);

        static std::vector<Entity*> nearby;
        level->getEntities(this, region, nearby);
        for (unsigned int i = 0; i < nearby.size(); i++)
            if (nearby[i] && nearby[i]->isPushable()) nearby[i]->push(this);

        for (int i = 0; i < level->playerCount; i++) {
            Entity* p = level->players[i];
            if (region.intersects(p->bb.x0, p->bb.y0, p->bb.z0, p->bb.x1, p->bb.y1, p->bb.z1))
                p->push(this);
        }
    });
}

static const int MOB_SWING_DUR = 6;
void Mob::updateAttackAnim() {
    oAttackAnim = attackAnim;
    if (swinging) {
        swingTime++;
        if (swingTime >= MOB_SWING_DUR) { swingTime = 0; swinging = false; }
    } else {
        swingTime = 0;
    }
    attackAnim = (float)swingTime / (float)MOB_SWING_DUR;
}

void Mob::swing() {
    if (!swinging || swingTime >= MOB_SWING_DUR / 2 || swingTime < 0) {
        swingTime = -1;
        swinging = true;
        swingOdd = !swingOdd;
    }
}

void Mob::rideTick() {
    Entity::rideTick();
    oRun = run;
    run = 0;
    fallDistance = 0;
}

void Mob::tick() {
    xOld = x; yOld = y; zOld = z;
    updateAttackAnim();
    PROF_MOB_PART(PMOB_BASE, Entity::tick());
    aiStep();

    float mdx = x - xo, mdz = z - zo;
    float sideDist = sqrtf(mdx * mdx + mdz * mdz);
    float yBodyRotT = yBodyRot;
    float walkSpeed = 0.0f;
    oRun = run;
    float tRun = 0.0f;
    if (sideDist > 0.05f) {
        tRun = 1.0f;
        walkSpeed = sideDist * 3.0f;
        yBodyRotT = atan2f(mdz, mdx) * MOB_RADDEG - 90.0f;
    }
    if (!onGround) tRun = 0.0f;
    run += (tRun - run) * 0.3f;

    if (useNewAi()) {
        bodyControl->clientTick();
    } else {
        float yBodyRotD = yBodyRotT - yBodyRot;
        while (yBodyRotD < -180.0f) yBodyRotD += 360.0f;
        while (yBodyRotD >= 180.0f) yBodyRotD -= 360.0f;
        yBodyRot += yBodyRotD * 0.3f;

        float headDiff = yRot - yBodyRot;
        while (headDiff < -180.0f) headDiff += 360.0f;
        while (headDiff >= 180.0f) headDiff -= 360.0f;
        bool behind = headDiff < -90.0f || headDiff >= 90.0f;
        if (headDiff < -75.0f) headDiff = -75.0f;
        if (headDiff >= 75.0f) headDiff = 75.0f;
        yBodyRot = yRot - headDiff;
        if (headDiff * headDiff > 50.0f * 50.0f) yBodyRot += headDiff * 0.2f;
        if (behind) walkSpeed *= -1.0f;
    }

    while (yHeadRot - yHeadRotO < -180.0f) yHeadRotO -= 360.0f;
    while (yHeadRot - yHeadRotO >= 180.0f) yHeadRotO += 360.0f;
    while (yRot - yRotO < -180.0f) yRotO -= 360.0f;
    while (yRot - yRotO >= 180.0f) yRotO += 360.0f;
    while (yBodyRot - yBodyRotO < -180.0f) yBodyRotO -= 360.0f;
    while (yBodyRot - yBodyRotO >= 180.0f) yBodyRotO += 360.0f;
    while (xRot - xRotO < -180.0f) xRotO -= 360.0f;
    while (xRot - xRotO >= 180.0f) xRotO += 360.0f;

    updateWalkAnim();
    animStep += walkSpeed;

    if (rider) positionRider(false);
}

bool Mob::hurt(const DamageSource& source, int dmg) {
    if (level->isClientSide) return false;
    noActionTime = 0;
    if (health <= 0) return false;
    if (source.isFire() && hasEffect(MobEffect::FIRE_RESISTANCE)) return false;
    walkAnimSpeed = 1.5f;
    bool sound = true;
    if (invulnerableTime > invulnerableDuration / 2) {
        if (dmg <= lastHurt) return false;
        actuallyHurt(source, dmg - lastHurt);
        lastHurt = dmg;
        sound = false;
    } else {
        lastHurt = dmg;
        lastHealth = health;
        invulnerableTime = invulnerableDuration;
        actuallyHurt(source, dmg);
        hurtTime = hurtDuration = 10;
    }

    Entity* sourceEntity = source.getEntity();
    if (Entity* by = sourceEntity) {
        if (by->isMob()) setLastHurtByMob((Mob*)by);
        if (level->isLocalPlayer(by)) lastHurtByPlayerTime = 60;
        else if (by->getEntityTypeId() == EntityTypes::IdWolf && ((TamableAnimal*)by)->isTame())
            lastHurtByPlayerTime = 60;
    }

    hurtDir = 0;
    if (sound) {
        if (!source.is(DamageSource::Drown) && !source.is(DamageSource::ControlledExplosion)) markHurt();
        if (sourceEntity != 0) {
            float sxd = sourceEntity->x - x, szd = sourceEntity->z - z;
            while (sxd * sxd + szd * szd < 0.0001f) {
                sxd = (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.01f;
                szd = (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.01f;
            }
            hurtDir = atan2f(szd, sxd) * MOB_RADDEG - yRot;
            knockback(sourceEntity, dmg, sxd, szd);
        } else {
            hurtDir = (float)((int)(sharedRandom.nextFloat() * 2.0f) * 180);
        }
    }

    if (health <= 0) {
        if (sound) level->playSound(this, getDeathSound(), getSoundVolume(), getVoicePitch());
        die(source);
    } else {
        if (sound) level->playSound(this, getHurtSound(), getSoundVolume(), getVoicePitch());
    }
    return true;
}

void Mob::actuallyHurt(const DamageSource& source, int dmg) {
    dmg = getDamageAfterArmorAbsorb(source, dmg);
    dmg = getDamageAfterMagicAbsorb(source, dmg);
    health -= dmg;
}

int Mob::getDamageAfterMagicAbsorb(const DamageSource& source, int damage) {
    if (MobEffectInstance* e = getEffect(MobEffect::DAMAGE_RESISTANCE)) {
        int absorbValue = (e->amplifier + 1) * 5;
        int absorb = 25 - absorbValue;
        int v = damage * absorb + dmgSpill;
        damage = v / 25;
        dmgSpill = v % 25;
    }

    ItemInstance* worn[MAX_EQUIPMENT_SLOTS];
    if (damage <= 0 || !getEquipmentSlots(worn)) return damage;
    int enchantmentArmor = EnchantmentHelper::getDamageProtection(this, source);
    if (enchantmentArmor > 20) enchantmentArmor = 20;
    if (enchantmentArmor > 0) {
        const int v = damage * (25 - enchantmentArmor) + dmgSpill;
        damage = v / 25;
        dmgSpill = v % 25;
    }
    return damage;
}

int Mob::getDamageAfterArmorAbsorb(const DamageSource& source, int damage) {
    if (source.isBypassArmor()) return damage;
    int absorb = 25 - getArmorValue();
    int v = damage * absorb + dmgSpill;
    hurtArmor(damage);
    damage = v / 25;
    dmgSpill = v % 25;
    return damage;
}

void Mob::knockback(Entity* , int , float kxd, float kzd) {
    float len = sqrtf(kxd * kxd + kzd * kzd);
    float dd = (len > 0.0001f) ? 1.0f / len : 0.0f;
    const float pow = 0.4f;
    xd *= 0.5f; yd *= 0.5f; zd *= 0.5f;
    xd -= kxd * dd * pow;
    yd += 0.4f;
    zd -= kzd * dd * pow;
    if (yd > 0.4f) yd = 0.4f;
}

void Mob::die(const DamageSource& source) {

    Entity* sourceEntity = source.getEntity();
    if (sourceEntity) sourceEntity->awardKillScore(this, 0);
    if (sourceEntity) sourceEntity->killed(this);

    if (sourceEntity && sourceEntity->isPlayer()) achievementsOnKilled(this, sourceEntity, source.getDirectEntity());
    if (!level->isClientSide) {

        int playerBonus = 0;
        if (sourceEntity && sourceEntity->isPlayer())
            playerBonus = EnchantmentHelper::getKillingLootBonus((Player*)sourceEntity);

        if (!isBaby() && gameRule(RULE_MOB_LOOT)) {
            dropDeathLoot(lastHurtByPlayerTime > 0, playerBonus);
            dropGear(lastHurtByPlayerTime > 0, playerBonus);
            if (lastHurtByPlayerTime > 0) {
                int rareLoot = sharedRandom.nextInt(200) - playerBonus;
                if (rareLoot < 5) dropRareDeathLoot((rareLoot <= 0) ? 1 : 0);
            }
        }
    }

    if (!level->isClientSide) {
        const int skull = getSkullType();
        Entity* ex = g_explosionSource;
        if (skull >= 0 && ex && ex != (Entity*)this && ex->getEntityTypeId() == EntityTypes::IdCreeper) {
            Creeper* c = (Creeper*)ex;
            if (c->isPowered() && c->canDropHead()) {
                c->headDropped();
                spawnAtLocation(ItemInstance(ITEM_SKULL, 1, (short)skull), 0.0f);
            }
        }
    }
}

void Mob::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    int loot = getDeathLoot();
    if (loot > 0) {
        int count = sharedRandom.nextInt(3);
        if (playerBonusLevel > 0) count += sharedRandom.nextInt(playerBonusLevel + 1);
        for (int i = 0; i < count; i++) spawnAtLocation(loot, 1);
    }
}

void Mob::breakItem(const ItemInstance& item) {
    level->playSound(this, "random.break", 0.8f, 0.8f + sharedRandom.nextFloat() * 0.4f);

    particlesEat(x, y + getHeadHeight(), z, yRot, xRot, itemFlatIcon(item.id, (unsigned char)item.data), 5);
}

void Mob::heal(int amount) {
    if (g_netHost && isPlayer() && netHeal(this, amount)) return;
    if (health <= 0) return;
    health += amount;
    if (health > getMaxHealth()) health = getMaxHealth();
}

void Mob::animateHurt() { hurtTime = hurtDuration = 10; hurtDir = 0; }
bool Mob::isAlive() { return !removed && health > 0; }

void Mob::addAdditonalSaveData(CompoundTag* tag) {
    tag->putShort("Health", (short)health);
    tag->putShort("HurtTime", (short)hurtTime);
    tag->putShort("DeathTime", (short)deathTime);
    tag->putShort("AttackTime", (short)attackTime);
    if (fromSpawner) tag->putBoolean("FromSpawner", true);
    if (canPickUpLoot) tag->putBoolean("CanPickUpLoot", true);
    if (persistenceRequired) tag->putBoolean("PersistenceRequired", true);
    if (gear) {
        ListTag* list = new ListTag("Equipment");
        for (int i = 0; i < 5; i++) {
            CompoundTag* t = new CompoundTag();
            if (gear->item[i]) gear->item[i]->save(t);
            t->putFloat("DropChance", gear->drop[i]);
            list->add(t);
        }
        tag->put("Equipment", list);
    }

    if (!activeEffects.empty()) {
        ListTag* listTag = new ListTag("ActiveEffects");
        for (std::map<int, MobEffectInstance>::iterator it = activeEffects.begin();
             it != activeEffects.end(); ++it) {
            CompoundTag* t = new CompoundTag();
            t->putByte("Id", (char)it->second.id);
            t->putByte("Amplifier", (char)it->second.amplifier);
            t->putInt("Duration", it->second.duration);
            t->putByte("Ambient", (char)it->second.ambient);
            listTag->add(t);
        }
        tag->put("ActiveEffects", listTag);
    }
}

void Mob::readAdditionalSaveData(CompoundTag* tag) {
    health = tag->getShort("Health");
    hurtTime = tag->getShort("HurtTime");
    deathTime = tag->getShort("DeathTime");
    attackTime = tag->getShort("AttackTime");
    fromSpawner = tag->getBoolean("FromSpawner");
    canPickUpLoot = tag->getBoolean("CanPickUpLoot");
    persistenceRequired = tag->getBoolean("PersistenceRequired");
    if (tag->contains("Equipment")) {
        ListTag* list = tag->getList("Equipment");
        for (int i = 0; i < 5 && i < list->size(); i++) {
            CompoundTag* t = (CompoundTag*)list->get(i);
            setGear(i, t && t->contains("id") ? ItemInstance::fromTag(t) : ItemInstance());
            if (gear && t) gear->drop[i] = t->getFloat("DropChance");
        }
    }

    if (tag->contains("ActiveEffects")) {
        ListTag* effects = tag->getList("ActiveEffects");
        for (int i = 0; i < effects->size(); i++) {
            CompoundTag* t = (CompoundTag*)effects->get(i);
            if (!t) continue;
            int id = (unsigned char)t->getByte("Id");
            if (!MobEffect::get(id)) continue;
            activeEffects[id] = MobEffectInstance(id, t->getInt("Duration"),
                                                  (unsigned char)t->getByte("Amplifier"), t->getByte("Ambient") != 0);
        }
    }
}

bool Mob::canSpawn() {
    return level->isUnobstructed(bb)
        && level->getCubes(this, bb).empty()
        && !level->containsAnyLiquid(bb);
}

void Mob::dropDeathExperience() {
    if (level->isClientSide) return;
    if (!(lastHurtByPlayerTime > 0 || isAlwaysExperienceDropper())) return;
    if (isBaby()) return;
    if (!gameRule(RULE_MOB_LOOT)) return;
    ExperienceOrb::spawnOrbs(level, x, y, z, getExperienceReward());
}
