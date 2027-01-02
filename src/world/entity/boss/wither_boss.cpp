#include "client/achievements.h"
#include "world/entity/boss/wither_boss.h"
#include "world/entity/boss/wither_skull.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/game_options.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "world/item/item.h"
#include "client/renderer/particle.h"
#include "client/gui/hud.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/arrow_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"
#include <cmath>

extern Level g_level;

static const float RAD = 180.0f / Mth::PI;
static const float DEG = Mth::PI / 180.0f;

int WitherBoss::live = 0;

WitherBoss::WitherBoss(Level* level) : Monster(level), invulnerableTicks(0), blockBreakTime(0) {
    live++;
    setSize(0.9f, 4.0f);
    entityRendererId = ER_WITHER_BOSS_RENDERER;
    fireImmune = true;
    runSpeed = 0.6f;
    xpReward = 50;
    health = getMaxHealth();
    for (int i = 0; i < 2; i++) {
        headYaw[i] = headPitch[i] = 0.0f;
        sideTarget[i] = nextHeadUpdate[i] = idleHeadUpdates[i] = 0;
    }
    goalSelector.addGoal(0, new FloatGoal(this));
    goalSelector.addGoal(2, new ArrowAttackGoal(this, 0.6f, ArrowAttackGoal::ATTACK_ARROW, 40, 20.0f));
    goalSelector.addGoal(5, new RandomStrollGoal(this, 0.6f));
    goalSelector.addGoal(6, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(7, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 40.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 30.0f, false));
}

int WitherBoss::getEntityTypeId() const { return EntityTypes::IdWitherBoss; }

void WitherBoss::makeInvulnerable() {
    invulnerableTicks = 220;
    health = getMaxHealth() / 3;
}

Entity* WitherBoss::pickTarget(float rx, float ry, float rz, bool needSight, bool nearest) {
    static EntityList found;
    const AABB box = bb.grow(rx, ry, rz);
    level->getEntities(this, box, found);
    size_t n = 0;
    for (size_t i = 0; i < found.size(); i++) {
        Entity* e = found[i];
        if (e != this && e->isMob() && !e->isPlayer() && e->isAlive() && ((Mob*)e)->getMobType() != UNDEAD &&
            canAttackType(e->getEntityTypeId())) found[n++] = e;
    }
    found.resize(n);
    for (int i = 0; i < level->playerCount; i++) {
        LocalPlayer* p = level->players[i];
        if (p->isAlive() && !p->inventory->isCreative() && p->bb.intersects(box)) found.push_back((Entity*)p);
    }
    if (nearest) {
        Entity* best = 0;
        float bestDist = 0;
        for (size_t i = 0; i < found.size(); i++) {
            const float d = distanceToSqr(found[i]);
            if (!best || d < bestDist) { best = found[i]; bestDist = d; }
        }
        return best;
    }
    for (int tries = 0; tries < 10 && !found.empty(); tries++) {
        const size_t k = sharedRandom.nextInt((int)found.size());
        if (!needSight || canSee(found[k])) return found[k];
        found[k] = found.back();
        found.pop_back();
    }
    return 0;
}

Entity* WitherBoss::findAttackTarget() {
    return invulnerableTicks > 0 ? 0 : pickTarget(30.0f, 4.0f, 30.0f, false, true);
}

void WitherBoss::headPos(int head, float* hx, float* hy, float* hz) {
    if (head <= 0) { *hx = x; *hy = y + 3.0f; *hz = z; return; }
    const float r = (yBodyRot + 180.0f * (head - 1)) * DEG;
    *hx = x + cosf(r) * 1.3f; *hy = y + 2.2f; *hz = z + sinf(r) * 1.3f;
}

static float turnTo(float from, float to, float most) {
    float d = Mth::wrapDegrees(to - from);
    return from + (d > most ? most : d < -most ? -most : d);
}

void WitherBoss::aiStep() {
    const bool alive = isAlive();
    yd *= 0.6f;
    if (Entity* t = alive && invulnerableTicks <= 0 ? getTarget() : 0) {
        const float ty = t->bb.y0;
        if (y < ty || (!isPowered() && y < ty + 5.0f)) {
            if (yd < 0.0f) yd = 0.0f;
            yd += (0.5f - yd) * 0.6f;
        }
        const float dx = t->x - x, dz = t->z - z, dd = dx * dx + dz * dz;
        if (dd > 9.0f) {
            const float d = sqrtf(dd);
            xd += (dx / d * 0.5f - xd) * 0.6f;
            zd += (dz / d * 0.5f - zd) * 0.6f;
        }
    }
    if (xd * xd + zd * zd > 0.05f) yRot = atan2f(zd, xd) * RAD - 90.0f;

    Monster::aiStep();
    if (removed) return;

    for (int i = 0; i < 2; i++) {
        Entity* t = sideTarget[i] ? level->getEntity(sideTarget[i]) : 0;
        if (t) {
            float hx, hy, hz;
            headPos(i + 1, &hx, &hy, &hz);
            const float dx = t->x - hx, dz = t->z - hz;
            const float dy = t->y + t->getHeadHeight() - hy;
            headPitch[i] = turnTo(headPitch[i], -atan2f(dy, sqrtf(dx * dx + dz * dz)) * RAD, 40.0f);
            headYaw[i]   = turnTo(headYaw[i], atan2f(dz, dx) * RAD - 90.0f, 10.0f);
        } else {
            headYaw[i] = turnTo(headYaw[i], yBodyRot, 10.0f);
        }
    }

    const bool powered = isPowered();
    for (int i = 0; i < 3; i++) {
        float hx, hy, hz;
        headPos(i, &hx, &hy, &hz);
        #define SPREAD(s) (sharedRandom.nextGaussian() * (s))
        particlesSmoke(hx + SPREAD(0.3f), hy + SPREAD(0.3f), hz + SPREAD(0.3f));
        if (powered && sharedRandom.nextInt(4) == 0)
            particlesMobSpell(hx + SPREAD(0.3f), hy + SPREAD(0.3f), hz + SPREAD(0.3f), 0.7f, 0.7f, 0.5f);
        if (invulnerableTicks > 0)
            particlesMobSpell(x + SPREAD(1.0f), y + sharedRandom.nextFloat() * 3.3f, z + SPREAD(1.0f), 0.7f, 0.7f, 0.9f);
        #undef SPREAD
    }
}

void WitherBoss::newServerAiStep() {
    if (invulnerableTicks > 0) serverAiMobStep();
    else Monster::newServerAiStep();
}

void WitherBoss::serverAiMobStep() {
    if (invulnerableTicks > 0) {
        if (--invulnerableTicks == 0) {
            worldExplode(level->w, x, y + getHeadHeight(), z, 7.0f, false, false, this, gameRule(RULE_MOB_GRIEFING));

            if (LocalPlayer* p = level->nearestPlayer(x, y, z)) {
                const float dx = x - p->x, dy = y - p->y, dz = z - p->z;
                const float d = sqrtf(dx * dx + dy * dy + dz * dz), k = d > 0.0f ? 2.0f / d : 0.0f;
                level->playSound(p->x + dx * k, p->y + dy * k, p->z + dz * k, "mob.wither.spawn", 1.0f, 1.0f);
            }
        }
        if (tickCount % 10 == 0) heal(10);
        return;
    }
    tickSideHeads();
    if (blockBreakTime > 0 && --blockBreakTime == 0 && gameRule(RULE_MOB_GRIEFING)) breakBlocks();
    if (tickCount % 20 == 0) heal(1);
}

void WitherBoss::tickSideHeads() {
    for (int i = 0; i < 2; i++) {
        if (tickCount < nextHeadUpdate[i]) continue;
        nextHeadUpdate[i] = tickCount + 10 + sharedRandom.nextInt(10);

        if (level->getDifficulty() >= 2 && idleHeadUpdates[i]++ > 15) {
            #define AROUND(c, r) ((c) + (sharedRandom.nextFloat() * 2.0f - 1.0f) * (r))
            shootAt(i + 1, AROUND(x, 10.0f), AROUND(y, 5.0f), AROUND(z, 10.0f), true);
            #undef AROUND
            idleHeadUpdates[i] = 0;
        }
        if (sideTarget[i]) {
            Entity* t = level->getEntity(sideTarget[i]);
            if (t && t->isAlive() && distanceToSqr(t) <= 900.0f && canSee(t) &&
                !(t->isPlayer() && ((Player*)t)->inventory->isCreative())) {
                shootAt(i + 1, t);
                nextHeadUpdate[i] = tickCount + 40 + sharedRandom.nextInt(20);
                idleHeadUpdates[i] = 0;
            } else {
                sideTarget[i] = 0;
            }
        } else if (Entity* t = pickTarget(20.0f, 8.0f, 20.0f, true, false)) {
            sideTarget[i] = t->entityId;
        }
    }
}

void WitherBoss::breakBlocks() {
    World* w = level->w;
    const int bx = Mth::floor(x), by = Mth::floor(y), bz = Mth::floor(z);
    bool any = false;
    for (int dx = -1; dx <= 1; dx++)
    for (int dz = -1; dz <= 1; dz++)
    for (int dy = 0; dy <= 3; dy++) {
        const int cx = bx + dx, cy = by + dy, cz = bz + dz;
        const unsigned char id = worldBlock(w, cx, cy, cz);
        if (id == BLOCK_AIR || id == BLOCK_BEDROCK || id == BLOCK_END_PORTAL || id == BLOCK_END_PORTAL_FRAME) continue;
        const unsigned char data = worldData(w, cx, cy, cz);
        particlesDestroyBlock(w, cx, cy, cz, id, data);
        worldSpawnResources(w, cx, cy, cz, id, data);
        worldSetTileUpdate(w, cx, cy, cz, BLOCK_AIR, 0);
        any = true;
    }
    if (!any) return;
    worldUpdateLights(w);
    worldRebuildRegionNow(w, bx - 1, by, bz - 1, bx + 1, by + 3, bz + 1);
    level->playSound((int)x + 0.5f, (int)y + 0.5f, (int)z + 0.5f, "mob.zombie.woodbreak", 2.0f,
                     (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
}

void WitherBoss::performRangedAttack(Entity* target, float) {
    if (invulnerableTicks <= 0) shootAt(0, target);
}

void WitherBoss::shootAt(int head, Entity* t) {
    const float feet = t->bb.y0, eye = t->y + t->getHeadHeight();
    shootAt(head, t->x, feet + (eye - feet) * 0.5f, t->z, head == 0 && sharedRandom.nextFloat() < 0.001f);
}

void WitherBoss::shootAt(int head, float tx, float ty, float tz, bool dangerous) {
    level->playSound((int)x + 0.5f, (int)y + 0.5f, (int)z + 0.5f, "mob.wither.shoot", 2.0f,
                     (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
    float hx, hy, hz;
    headPos(head, &hx, &hy, &hz);
    WitherSkull* skull = new WitherSkull(level, this, tx - hx, ty - hy, tz - hz);
    skull->dangerous = dangerous;
    skull->setPos(hx, hy, hz);
    skull->xOld = hx; skull->yOld = hy; skull->zOld = hz;
    level->addEntity(skull);
}

bool WitherBoss::hurt(const DamageSource& source, int damage) {
    if (source.is(DamageSource::Drown) || invulnerableTicks > 0) return false;
    if (isPowered()) {
        Entity* direct = source.getDirectEntity();
        if (direct && direct->getEntityTypeId() == EntityTypes::IdArrow) return false;
    }
    Entity* by = source.getEntity();

    if (by && !by->isPlayer() && by->isMob() && ((Mob*)by)->getMobType() == UNDEAD) return false;
    if (blockBreakTime <= 0) blockBreakTime = 20;
    for (int i = 0; i < 2; i++) idleHeadUpdates[i] += 3;
    return Monster::hurt(source, damage);
}

void WitherBoss::dropDeathLoot(bool, int) { spawnAtLocation(ITEM_NETHER_STAR, 1); }

void WitherBoss::addAdditonalSaveData(CompoundTag* tag) {
    Monster::addAdditonalSaveData(tag);
    tag->putInt("Invul", invulnerableTicks);
}

void WitherBoss::readAdditionalSaveData(CompoundTag* tag) {
    Monster::readAdditionalSaveData(tag);
    invulnerableTicks = tag->getInt("Invul");
}

static bool witherSkullAt(World* w, int x, int y, int z) {
    if (worldBlock(w, x, y, z) != BLOCK_SKULL) return false;
    TileEntity* te = g_level.getTileEntity(x, y, z);
    return te && te->type == TE_SKULL && ((SkullTileEntity*)te)->getSkullType() == SKULL_WITHER;
}

void witherTrySummon(World* w, int x, int y, int z) {
    if (y < 2 || g_level.getDifficulty() == 0 || g_level.isClientSide) return;
    for (int axis = 0; axis < 2; axis++) {
        const int ax = axis, az = 1 - axis;
        for (int o = -2; o <= 0; o++) {
            const int x0 = x + ax * o, z0 = z + az * o, mx = x0 + ax, mz = z0 + az;
            bool ok = worldBlock(w, mx, y - 2, mz) == BLOCK_SOUL_SAND;
            for (int i = 0; ok && i < 3; i++)
                ok = worldBlock(w, x0 + ax * i, y - 1, z0 + az * i) == BLOCK_SOUL_SAND &&
                     witherSkullAt(w, x0 + ax * i, y, z0 + az * i);
            if (!ok) continue;

            extern bool g_creativePlayerBreak;
            const bool noDrop = g_creativePlayerBreak;
            g_creativePlayerBreak = true;
            for (int i = 0; i < 3; i++) {
                worldSetTileUpdate(w, x0 + ax * i, y, z0 + az * i, BLOCK_AIR, 0);
                worldSetTileUpdate(w, x0 + ax * i, y - 1, z0 + az * i, BLOCK_AIR, 0);
            }
            worldSetTileUpdate(w, mx, y - 2, mz, BLOCK_AIR, 0);
            g_creativePlayerBreak = noDrop;
            worldUpdateLights(w);
            worldRebuildRegionNow(w, x0, y - 2, z0, x0 + 2 * ax, y, z0 + 2 * az);

            WitherBoss* wither = new WitherBoss(&g_level);
            const float yaw = axis == 0 ? 90.0f : 0.0f;
            wither->moveTo(mx + 0.5f, y - 1.45f, mz + 0.5f, yaw, 0.0f);
            wither->yBodyRot = wither->yBodyRotO = yaw;
            wither->makeInvulnerable();
            g_level.addEntity(wither);
            if (Player* p = (Player*)g_level.nearestPlayer(wither->x, wither->y, wither->z))
                if (fabsf(p->x - wither->x) <= 50.45f && fabsf(p->z - wither->z) <= 50.45f) achievementAwardTo(p, ACH_THE_BEGINNING_SPAWN);
            const int icon = itemFlatIcon(ITEM_SNOWBALL, 0);
            Random& r = Entity::sharedRandom;
            for (int i = 0; i < 120; i++)
                particlesBreakingItem(mx + r.nextFloat(), y - 2 + r.nextFloat() * 3.9f, mz + r.nextFloat(), icon);
            return;
        }
    }
}
