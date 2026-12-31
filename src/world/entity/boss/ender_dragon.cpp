#include "world/level/game_options.h"
#include "world/entity/boss/ender_dragon.h"
#include "world/entity/boss/ender_crystal.h"
#include "world/entity/boss/dragon_fireball.h"
#include "world/entity/experience_orb.h"
#include "world/entity/local_player.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/damagesource/damage_source.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/dimension.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include <math.h>
#include <stdlib.h>

static const float PI = 3.14159265358979f;
const float EnderDragon::SITTING_ALLOWED_DAMAGE_PERCENTAGE = 0.25f;

static const int SEA_LEVEL = 128 / 2 - 1;

extern bool g_endPortalAllowAnywhere;

EnderDragon::EnderDragon(Level* level)
    : BossMob(level), oFlapTime(0), flapTime(0), dragonDeathTime(0),
      xTarget(0), yTarget(0), zTarget(0), posPointer(-1), newTarget(false), inWall(false),
      m_fireballCharge(0), m_holdingPatternAngle(0.0f), m_holdingPatternClockwise(true),
      m_actionTicks(0), m_sittingDamageReceived(0), m_remainingCrystalsCount(CRYSTAL_COUNT),
      m_flameAttacks(0), m_iGrowlTimer(100), m_headYRot(0.0), m_acidArea(-4, -10, -3, 6, 3, 3),
      m_nodesBuilt(false), m_hasPath(false), action(e_EnderdragonAction_HoldingPattern),
      attackTargetId(0), nearestCrystalId(0) {
    entityRendererId = ER_ENDER_DRAGON_RENDERER;
    for (int i = 0; i < positionsLength; i++) positions[i][0] = positions[i][1] = positions[i][2] = 0;
    for (int i = 0; i < 24; i++) m_nodeAdjacency[i] = 0;

    head.bind(this, "head", 6, 6);
    neck.bind(this, "neck", 6, 6);
    body.bind(this, "body", 8, 8);
    tail1.bind(this, "tail", 4, 4);
    tail2.bind(this, "tail", 4, 4);
    tail3.bind(this, "tail", 4, 4);
    wing1.bind(this, "wing", 4, 4);
    wing2.bind(this, "wing", 4, 4);
    BossMobPart* parts[8] = { &head, &neck, &body, &tail1, &tail2, &tail3, &wing1, &wing2 };
    for (int i = 0; i < 8; i++) subEntities.push_back(parts[i]);

    maxHealth = 200;
    health = maxHealth;
    setSize(16, 8);
    noPhysics = true;
    fireImmune = true;
    yTarget = 100;
}

int EnderDragon::getEntityTypeId() const { return EntityTypes::IdEnderDragon; }

Entity* EnderDragon::attackTarget() const { return level->getEntity(attackTargetId); }
Entity* EnderDragon::getNearestCrystal() const { return level->getEntity(nearestCrystalId); }

Entity* EnderDragon::nearestPlayer(float px, float py, float pz, float maxDist, float maxYDist) const {
    Entity* best = 0;
    float bestDist = 0;
    for (int i = 0; i < level->playerCount; i++) {
        LocalPlayer* p = level->players[i];
        if (!p->isAlive()) continue;
        if (maxYDist > 0 && fabsf(p->y - py) > maxYDist) continue;
        const float dist = p->distanceToSqr(px, py, pz);
        if ((maxDist < 0 || dist < maxDist * maxDist) && (!best || dist < bestDist)) { best = p; bestDist = dist; }
    }
    return best;
}

void EnderDragon::entitiesIn(const AABB& box, std::vector<Entity*>& out) {
    level->getEntities(this, box, out);
    for (int i = 0; i < level->playerCount; i++) {
        LocalPlayer* p = level->players[i];
        if (!p->removed && p->bb.intersects(box)) out.push_back(p);
    }
}

int EnderDragon::podiumX() { return dimShiftX(DIM_END); }

void EnderDragon::viewVector(float out[3]) {
    const float RAD = PI / 180.0f;
    const float yCos = cosf(-yRot * RAD - PI);
    const float ySin = sinf(-yRot * RAD - PI);
    const float xCos = -cosf(-xRot * RAD);
    const float xSin = sinf(-xRot * RAD);
    out[0] = ySin * xCos; out[1] = xSin; out[2] = yCos * xCos;
}

static void normalize(float v[3]) {
    const float d = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (d < 1.0e-4f) { v[0] = v[1] = v[2] = 0; return; }
    v[0] /= d; v[1] /= d; v[2] /= d;
}

static void yRotVec(float v[3], float a) {
    const float c = cosf(a), s = sinf(a);
    const float x = v[0] * c + v[2] * s, z = v[2] * c - v[0] * s;
    v[0] = x; v[2] = z;
}

void EnderDragon::getLatencyPos(float result[3], int step, float a) {
    if (health <= 0) a = 0;
    a = 1 - a;
    const int p0 = (posPointer - step * 1) & 63;
    const int p1 = (posPointer - step * 1 - 1) & 63;

    double yr0 = positions[p0][0];
    double yrd = Mth::wrapDegrees((float)(positions[p1][0] - yr0));
    result[0] = (float)(yr0 + yrd * a);
    yr0 = positions[p0][1];
    yrd = positions[p1][1] - yr0;
    result[1] = (float)(yr0 + yrd * a);
    result[2] = (float)(positions[p0][2] + (positions[p1][2] - positions[p0][2]) * a);
}

void EnderDragon::aiStep() {

    {
        const float flap = cosf(flapTime * PI * 2);
        const float oldFlap = cosf(oFlapTime * PI * 2);
        if (oldFlap <= -0.3f && flap >= -0.3f)
            level->playSound(x, y, z, "mob.enderdragon.wings", 1, 0.8f + sharedRandom.nextFloat() * .3f, 100.0f);
        if (!sitting()) {
            m_iGrowlTimer--;
            if (m_iGrowlTimer < 0) {
                level->playSound(x, y, z, "mob.enderdragon.growl", 0.5f, 0.8f + sharedRandom.nextFloat() * .3f, 100.0f);
                m_iGrowlTimer = 200 + (sharedRandom.nextInt(200));
            }
        }
    }

    oFlapTime = flapTime;

    if (health <= 0) {
        const float xo = (sharedRandom.nextFloat() - 0.5f) * 8;
        const float yo = (sharedRandom.nextFloat() - 0.5f) * 4;
        const float zo = (sharedRandom.nextFloat() - 0.5f) * 8;
        particlesLargeExplode(x + xo, y + 2 + yo, z + zo);
        return;
    }

    checkCrystals();

    float flapSpeed = 0.2f / (sqrtf(xd * xd + zd * zd) * 10.0f + 1);
    flapSpeed *= powf(2.0f, yd);
    if (sitting())   flapTime += 0.1f;
    else if (inWall) flapTime += flapSpeed * 0.5f;
    else             flapTime += flapSpeed;

    yRot = Mth::wrapDegrees(yRot);

    if (posPointer < 0)
        for (int i = 0; i < positionsLength; i++) { positions[i][0] = yRot; positions[i][1] = y; }
    if (++posPointer == positionsLength) posPointer = 0;
    positions[posPointer][0] = yRot;
    positions[posPointer][1] = y;

    if (action == e_EnderdragonAction_Landing || (action == e_EnderdragonAction_Sitting_Flaming && tickCount % 2 == 0)) {
        float vN[3];
        getHeadLookVector(1, vN);
        normalize(vN);
        yRotVec(vN, -PI / 4);
        for (unsigned int i = 0; i < 8; ++i) {
            if (action == e_EnderdragonAction_Landing) {
                float xP = head.x, yP = head.bb.y0 + head.bbHeight / 2, zP = head.z;
                xP += (sharedRandom.nextBoolean() ? 1 : -1) * sharedRandom.nextFloat() / 2;
                yP += (sharedRandom.nextBoolean() ? 1 : -1) * sharedRandom.nextFloat() / 2;
                zP += (sharedRandom.nextBoolean() ? 1 : -1) * sharedRandom.nextFloat() / 2;
                particlesDragonBreath(xP, yP, zP, (-vN[0] * 0.08f) + xd, (-vN[1] * 0.3f) + yd, (-vN[2] * 0.08f) + zd);
            } else {
                const float yVelocity = 0.6f, xzVelocity = 0.08f;
                for (unsigned int j = 0; j < 6; ++j) {
                    float xP = head.x, yP = head.bb.y0 + head.bbHeight / 2, zP = head.z;
                    xP += (sharedRandom.nextBoolean() ? 1 : -1) * sharedRandom.nextFloat() / 2;
                    yP += (sharedRandom.nextBoolean() ? 1 : -1) * sharedRandom.nextFloat() / 2;
                    zP += (sharedRandom.nextBoolean() ? 1 : -1) * sharedRandom.nextFloat() / 2;
                    particlesDragonBreath(xP, yP, zP, -vN[0] * xzVelocity * j, -vN[1] * yVelocity, -vN[2] * xzVelocity * j);
                }
            }
            yRotVec(vN, PI / (2 * 8));
        }
    } else if (action == e_EnderdragonAction_Sitting_Attacking) {

        level->playSound(x, y, z, "mob.enderdragon.growl", 0.5f, 0.8f + sharedRandom.nextFloat() * .3f, 100.0f);
    }

    {
        double xdd = xTarget - x;
        double ydd = yTarget - y;
        double zdd = zTarget - z;
        const double dist = xdd * xdd + ydd * ydd + zdd * zdd;

        if (action == e_EnderdragonAction_Sitting_Flaming) {
            --m_actionTicks;
            if (m_actionTicks <= 0) {
                if (m_flameAttacks >= SITTING_FLAME_ATTACKS_COUNT) {
                    setSynchedAction(e_EnderdragonAction_Takeoff);
                    newTarget = true;
                } else {
                    setSynchedAction(e_EnderdragonAction_Sitting_Scanning);
                    Entity* t = nearestPlayer(x, y, z, SITTING_ATTACK_VIEW_RANGE, SITTING_ATTACK_Y_VIEW_RANGE);
                    attackTargetId = t ? t->entityId : 0;
                }
            }
        } else if (action == e_EnderdragonAction_Sitting_Scanning) {
            Entity* t = nearestPlayer(x, y, z, SITTING_ATTACK_VIEW_RANGE, SITTING_ATTACK_Y_VIEW_RANGE);
            attackTargetId = t ? t->entityId : 0;
            ++m_actionTicks;
            if (t) {
                if (m_actionTicks > SITTING_SCANNING_IDLE_TICKS / 4) {
                    setSynchedAction(e_EnderdragonAction_Sitting_Attacking);
                    m_actionTicks = ATTACK_TICKS;
                }
            } else if (m_actionTicks >= SITTING_SCANNING_IDLE_TICKS) {
                setSynchedAction(e_EnderdragonAction_Takeoff);
                newTarget = true;
            }
        } else if (action == e_EnderdragonAction_Sitting_Attacking) {
            --m_actionTicks;
            if (m_actionTicks <= 0) {
                ++m_flameAttacks;
                setSynchedAction(e_EnderdragonAction_Sitting_Flaming);
                Entity* t = nearestPlayer(x, y, z, SITTING_ATTACK_VIEW_RANGE, SITTING_ATTACK_Y_VIEW_RANGE);
                attackTargetId = t ? t->entityId : 0;
                m_actionTicks = FLAME_TICKS;
            }
        } else if (!newTarget && action == e_EnderdragonAction_Takeoff) {
            const int eggHeight = level->getTopSolidBlock(podiumX(), PODIUM_Z_POS);
            const float d = distanceToSqr(podiumX(), eggHeight, PODIUM_Z_POS);
            if (d > (10.0f * 10.0f)) setSynchedAction(e_EnderdragonAction_HoldingPattern);
        } else if (newTarget || ((action != e_EnderdragonAction_Landing && dist < 10 * 10) || dist < 1) ||
                   dist > 150 * 150 || horizontalCollision || verticalCollision) {
            findNewTarget();
        }

        if (action == e_EnderdragonAction_Sitting_Flaming || action == e_EnderdragonAction_Landing) {
            if (m_actionTicks < (FLAME_TICKS - 10)) {
                static std::vector<Entity*> targets;
                entitiesIn(m_acidArea, targets);
                for (size_t i = 0; i < targets.size(); i++)
                    if (targets[i]->isMob()) targets[i]->hurt(DamageSource::dragonbreath, 2);
            }
        }

        if (action == e_EnderdragonAction_Sitting_Flaming || action == e_EnderdragonAction_Sitting_Attacking)
            yRotA = 0;

        if (action == e_EnderdragonAction_Sitting_Flaming) {

        } else if (action == e_EnderdragonAction_Sitting_Scanning) {
            Entity* t = attackTarget();
            if (t) {
                float aim[3] = { t->x - x, 0, t->z - z };
                normalize(aim);
                float dir[3] = { sinf(yRot * PI / 180), 0, -cosf(yRot * PI / 180) };
                normalize(dir);
                const float dot = dir[0] * aim[0] + dir[1] * aim[1] + dir[2] * aim[2];
                float angleDegs = acosf(dot) * 180 / PI;
                angleDegs = angleDegs + 0.5f;
                if (angleDegs < 0 || angleDegs > 10) {
                    const double xdd2 = t->x - head.x;
                    const double zdd2 = t->z - head.z;
                    const double yRotT = (180) - atan2(xdd2, zdd2) * 180 / PI;
                    double yRotD = Mth::wrapDegrees((float)(yRotT - yRot));
                    if (yRotD > 50) yRotD = 50;
                    if (yRotD < -50) yRotD = -50;
                    const double xd2 = xTarget - x;
                    const double zd2 = zTarget - z;
                    yRotA *= 0.80f;
                    const float rotSpeed = (float)sqrt(xd2 * xd2 + zd2 * zd2) * 1 + 1;
                    double distToTarget = sqrt(xd2 * xd2 + zd2 * zd2) * 1 + 1;
                    if (distToTarget > 40) distToTarget = 40;
                    yRotA += (float)(yRotD * ((0.7f / distToTarget) / rotSpeed));

                    const float SCAN_MAX_STEP = 20.0f;
                    const float rest = Mth::wrapDegrees((float)(yRotT - yRot));
                    float step = yRotA;
                    if (step > SCAN_MAX_STEP) step = SCAN_MAX_STEP;
                    if (step < -SCAN_MAX_STEP) step = -SCAN_MAX_STEP;
                    if (step * rest < 0) { step = 0; yRotA = 0; }
                    else if (fabsf(step) > fabsf(rest)) { step = rest; yRotA = 0; }
                    else yRotA = step;
                    yRot = Mth::wrapDegrees(yRot + step);
                } else {
                    yRotA = 0;
                }
            }
        } else if (action == e_EnderdragonAction_Sitting_Attacking) {
        } else {
            Entity* t = attackTarget();
            if (action == e_EnderdragonAction_StrafePlayer && t && m_hasPath && m_currentPath.isDone()) {
                xTarget = t->x;
                zTarget = t->z;
                const double xd2 = xTarget - x;
                const double zd2 = zTarget - z;
                const double sd = sqrt(xd2 * xd2 + zd2 * zd2);
                double ho = 0.4f + sd / 80.0f - 1;
                if (ho > 10) ho = 10;
                yTarget = t->bb.y0 + ho;
            }
            ydd = ydd / (sqrt(xdd * xdd + zdd * zdd));
            float max = 0.6f;
            if (action == e_EnderdragonAction_Landing) max = 1.5f;
            if (ydd < -max) ydd = -max;
            if (ydd > max) ydd = max;
            yd += (float)(ydd) * 0.1f;
            while (yRot < -180) yRot += 180 * 2;
            while (yRot >= 180) yRot -= 180 * 2;

            const double yRotT = (180) - atan2(xdd, zdd) * 180 / PI;
            double yRotD = yRotT - yRot;
            while (yRotD < -180) yRotD += 180 * 2;
            while (yRotD >= 180) yRotD -= 180 * 2;
            if (yRotD > 50) yRotD = 50;
            if (yRotD < -50) yRotD = -50;

            float aim[3] = { (float)(xTarget - x), (float)(yTarget - y), (float)(zTarget - z) };
            normalize(aim);
            float dir[3] = { sinf(yRot * PI / 180), yd, -cosf(yRot * PI / 180) };
            normalize(dir);
            float dot = (dir[0] * aim[0] + dir[1] * aim[1] + dir[2] * aim[2] + 0.5f) / 1.5f;
            if (dot < 0) dot = 0;

            yRotA *= 0.80f;

            const float rotSpeed = sqrtf(xd * xd + zd * zd) * 1 + 1;
            double distToTarget = sqrt(xd * xd + zd * zd) * 1 + 1;
            if (distToTarget > 40) distToTarget = 40;
            if (action == e_EnderdragonAction_Landing) yRotA += (float)(yRotD * (distToTarget / rotSpeed));
            else                                       yRotA += (float)(yRotD * ((0.7f / distToTarget) / rotSpeed));
            yRot += yRotA * 0.1f;

            const float span = (float)(2.0f / (distToTarget + 1));
            const float speed = 0.06f;
            moveRelative(0, -1, speed * (dot * span + (1 - span)));
            if (inWall) move(xd * 0.8f, yd * 0.8f, zd * 0.8f);
            else        move(xd, yd, zd);

            float actual[3] = { xd, yd, zd };
            normalize(actual);
            float slide = (actual[0] * dir[0] + actual[1] * dir[1] + actual[2] * dir[2] + 1) / 2.0f;
            slide = 0.8f + 0.15f * slide;
            xd *= slide;
            zd *= slide;
            yd *= 0.91f;
        }
    }

    yBodyRot = yRot;

    head.bbWidth = head.bbHeight = 1;
    neck.bbWidth = neck.bbHeight = 3;
    tail1.bbWidth = tail1.bbHeight = 2;
    tail2.bbWidth = tail2.bbHeight = 2;
    tail3.bbWidth = tail3.bbHeight = 2;
    body.bbHeight = 3;
    body.bbWidth = 5;
    wing1.bbHeight = 2;
    wing1.bbWidth = 4;
    wing2.bbHeight = 3;
    wing2.bbWidth = 4;

    const float tilt = (float)getTilt(1) / 180.0f * PI;
    const float ccTilt = cosf(tilt);

    const float ssTilt = sinf(tilt);

    const float rot1 = yRot * PI / 180;
    const float ss1 = sinf(rot1);
    const float cc1 = cosf(rot1);

    body.tick();
    body.moveTo(x + ss1 * 0.5f, y, z - cc1 * 0.5f, 0, 0);
    wing1.tick();
    wing1.moveTo(x + cc1 * 4.5f, y + 2, z + ss1 * 4.5f, 0, 0);
    wing2.tick();
    wing2.moveTo(x - cc1 * 4.5f, y + 2, z - ss1 * 4.5f, 0, 0);

    if (hurtTime == 0) {
        static std::vector<Entity*> es;
        entitiesIn(wing1.bb.grow(4, 2, 4).cloneMove(0, -2, 0), es); knockBack(es);
        entitiesIn(wing2.bb.grow(4, 2, 4).cloneMove(0, -2, 0), es); knockBack(es);
        entitiesIn(neck.bb.grow(1, 1, 1), es); hurtEntities(es);
        entitiesIn(head.bb.grow(1, 1, 1), es); hurtEntities(es);
    }

    float p1[3];
    getLatencyPos(p1, 5, 1);
    {
        const double yRotDiff = getHeadYRotDiff(1);
        const float ss = sinf((float)((yRot + yRotDiff) * PI / 180 - yRotA * 0.01f));
        const float cc = cosf((float)((yRot + yRotDiff) * PI / 180 - yRotA * 0.01f));
        head.tick();
        neck.tick();
        const double yOffset = getHeadYOffset(1);
        head.moveTo(x + ss * 6.5f * ccTilt, (float)(y + yOffset + ssTilt * 6.5f), z - cc * 6.5f * ccTilt, 0, 0);
        neck.moveTo(x + ss * 5.5f * ccTilt, (float)(y + yOffset + ssTilt * 5.5f), z - cc * 5.5f * ccTilt, 0, 0);
        const float acidX = x + ss * 9.5f * ccTilt;
        const float acidY = (float)(y + yOffset + ssTilt * 10.5f);
        const float acidZ = z - cc * 9.5f * ccTilt;
        m_acidArea = AABB(acidX - 5, acidY - 17, acidZ - 5, acidX + 5, acidY + 4, acidZ + 5);
    }

    for (int i = 0; i < 3; i++) {
        BossMobPart* part = i == 0 ? &tail1 : i == 1 ? &tail2 : &tail3;
        float p0[3];
        getLatencyPos(p0, 12 + i * 2, 1);
        const float rot = yRot * PI / 180 + rotWrap(p0[0] - p1[0]) * PI / 180 * (1);
        const float ss = sinf(rot);
        const float cc = cosf(rot);
        const float dd1 = 1.5f;
        const float dd = (i + 1) * 2.0f;
        part->tick();
        part->moveTo(x - (ss1 * dd1 + ss * dd) * ccTilt, y + (p0[1] - p1[1]) * 1 - (dd + dd1) * ssTilt + 1.5f,
                     z + (cc1 * dd1 + cc * dd) * ccTilt, 0, 0);
    }

    {
        const double maxDist = 64.0f;
        Entity* t = attackTarget();
        if (action == e_EnderdragonAction_StrafePlayer && t && t->distanceToSqr(this) < maxDist * maxDist) {
            if (canSee(t)) {
                m_fireballCharge++;
                float aim[3] = { t->x - x, 0, t->z - z };
                normalize(aim);
                float dir[3] = { sinf(yRot * PI / 180), 0, -cosf(yRot * PI / 180) };
                normalize(dir);
                const float dot = dir[0] * aim[0] + dir[1] * aim[1] + dir[2] * aim[2];
                float angleDegs = acosf(dot) * 180 / PI;
                angleDegs = angleDegs + 0.5f;
                if (m_fireballCharge >= 20 && (angleDegs >= 0 && angleDegs < 10)) {
                    const float d = 1;
                    float v[3];
                    viewVector(v);
                    const float startingX = head.x - v[0] * d;
                    const float startingY = head.y + head.bbHeight / 2 + 0.5f;
                    const float startingZ = head.z - v[2] * d;
                    const float xdd = t->x - startingX;
                    const float ydd = (t->bb.y0 + t->bbHeight / 2) - (startingY + head.bbHeight / 2);
                    const float zdd = t->z - startingZ;

                    level->playSound((int)x + 0.5f, (int)y + 0.5f, (int)z + 0.5f, "mob.ghast.fireball", 2.0f,
                                     (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
                    if (Entity::hasFreeSlot()) {
                        DragonFireball* ie = new DragonFireball(level, this, xdd, ydd, zdd);
                        ie->setPos(startingX, startingY, startingZ);
                        level->addEntity(ie);
                    }
                    m_fireballCharge = 0;
                    if (m_hasPath) while (!m_currentPath.isDone()) m_currentPath.next();
                    newTarget = true;
                    findNewTarget();
                }
            } else if (m_fireballCharge > 0) {
                m_fireballCharge--;
            }
        } else if (m_fireballCharge > 0) {
            m_fireballCharge--;
        }
    }

    inWall = checkWalls(head.bb) | checkWalls(neck.bb) | checkWalls(body.bb);
}

void EnderDragon::checkCrystals() {
    if (nearestCrystalId) {
        Entity* c = getNearestCrystal();
        if (!c || c->removed) {
            hurt(&head, DamageSource::explosion, 10);
            nearestCrystalId = 0;
        } else if (tickCount % 10 == 0) {
            if (health < maxHealth) health++;
        }
    }

    if (sharedRandom.nextInt(10) == 0) {
        const float maxDist = 32;
        static std::vector<Entity*> crystals;
        level->getEntitiesOfType(EntityTypes::IdEnderCrystal, bb.grow(maxDist, maxDist, maxDist), crystals);
        Entity* crystal = 0;
        double nearest = 1.0e30;
        for (size_t i = 0; i < crystals.size(); i++) {
            const double d = crystals[i]->distanceToSqr(this);
            if (d < nearest) { nearest = d; crystal = crystals[i]; }
        }
        nearestCrystalId = crystal ? crystal->entityId : 0;
    }
}

void EnderDragon::knockBack(const std::vector<Entity*>& entities) {
    const double xm = (body.bb.x0 + body.bb.x1) / 2;
    const double zm = (body.bb.z0 + body.bb.z1) / 2;
    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (!e->isMob()) continue;
        const double xd2 = e->x - xm;
        const double zd2 = e->z - zm;
        const double dd = xd2 * xd2 + zd2 * zd2;
        e->push((float)(xd2 / dd * 4), 0.2f, (float)(zd2 / dd * 4));
    }
}

void EnderDragon::hurtEntities(const std::vector<Entity*>& entities) {
    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (e->isMob()) e->hurt(DamageSource::mobAttack(this), 10);
    }
}

void EnderDragon::findNewTarget() {
    Entity* playerNearestToEgg = 0;

    switch (action) {
    case e_EnderdragonAction_Takeoff:
    case e_EnderdragonAction_HoldingPattern:
        if (!newTarget && m_hasPath && m_currentPath.isDone()) {

            const int eggHeight = Mth::Max(SEA_LEVEL + 5, level->getTopSolidBlock(podiumX(), PODIUM_Z_POS));
            playerNearestToEgg = nearestPlayer(podiumX(), eggHeight, PODIUM_Z_POS, 64.0f);
            double dist = 64.0f;
            if (playerNearestToEgg) {
                dist = playerNearestToEgg->distanceToSqr(podiumX(), eggHeight, PODIUM_Z_POS);
                dist /= (8 * 8 * 8);
            }
            if (sharedRandom.nextInt(m_remainingCrystalsCount + 3) == 0) {
                setSynchedAction(e_EnderdragonAction_LandingApproach);
            } else if (playerNearestToEgg && (sharedRandom.nextInt((int)fabs(dist) + 2) == 0 ||
                                              sharedRandom.nextInt(m_remainingCrystalsCount + 2) == 0)) {

                setSynchedAction(e_EnderdragonAction_StrafePlayer);
            }
        }
        break;
    case e_EnderdragonAction_StrafePlayer:

        if (!m_hasPath || (m_currentPath.isDone() && newTarget)) setSynchedAction(e_EnderdragonAction_HoldingPattern);
        break;
    case e_EnderdragonAction_Landing: {
        m_flameAttacks = 0;
        setSynchedAction(e_EnderdragonAction_Sitting_Scanning);
        Entity* t = nearestPlayer(x, y, z, SITTING_ATTACK_VIEW_RANGE, SITTING_ATTACK_Y_VIEW_RANGE);
        attackTargetId = t ? t->entityId : 0;
        m_actionTicks = 0;
        break;
    }
    default:
        break;
    }

    newTarget = false;

    if (action == e_EnderdragonAction_StrafePlayer && playerNearestToEgg) {
        attackTargetId = playerNearestToEgg->entityId;
        strafeAttackTarget();
    } else if (action == e_EnderdragonAction_LandingApproach) {

        if (!m_hasPath || m_currentPath.isDone()) {
            const int currentNodeIndex = findClosestNode();

            const int eggHeight = Mth::Max(SEA_LEVEL + 5, level->getTopSolidBlock(podiumX(), PODIUM_Z_POS));
            playerNearestToEgg = nearestPlayer(podiumX(), eggHeight, PODIUM_Z_POS, 128.0f);
            int targetNodeIndex = 0;
            if (playerNearestToEgg) {
                float aim[3] = { playerNearestToEgg->x - podiumX(), 0, playerNearestToEgg->z };
                normalize(aim);
                targetNodeIndex = findClosestNode(podiumX() - aim[0] * 40, 105.0, -aim[2] * 40);
            } else {
                targetNodeIndex = findClosestNode(podiumX() + 40.0, eggHeight, 0.0);
            }
            Node finalNode(podiumX(), eggHeight, PODIUM_Z_POS);
            m_hasPath = findPath(currentNodeIndex, targetNodeIndex, &finalNode);

            if (m_hasPath) m_currentPath.next();
        }
        m_actionTicks = 0;
        navigateToNextPathNode();
        if (m_hasPath && m_currentPath.isDone()) setSynchedAction(e_EnderdragonAction_Landing);
    } else if (sitting()) {

    } else {

        if (!m_hasPath || m_currentPath.isDone()) {
            const int currentNodeIndex = findClosestNode();
            int targetNodeIndex = currentNodeIndex;
            if (action == e_EnderdragonAction_Takeoff) {
                float v[3];
                getHeadLookVector(1, v);
                targetNodeIndex = findClosestNode(podiumX() - v[0] * 40, 105.0, -v[2] * 40);
            } else {
                if (sharedRandom.nextInt(8) == 0) {
                    m_holdingPatternClockwise = !m_holdingPatternClockwise;
                    targetNodeIndex = targetNodeIndex + 6;
                }
                if (m_holdingPatternClockwise) targetNodeIndex = targetNodeIndex + 1;
                else targetNodeIndex = targetNodeIndex - 1;
            }
            if (m_remainingCrystalsCount <= 0) {

                targetNodeIndex -= 12;
                targetNodeIndex = targetNodeIndex & 7;
                targetNodeIndex += 12;
            } else {

                targetNodeIndex = targetNodeIndex % 12;
                if (targetNodeIndex < 0) targetNodeIndex += 12;
            }
            m_hasPath = findPath(currentNodeIndex, targetNodeIndex);
            if (m_hasPath) m_currentPath.next();
        }
        navigateToNextPathNode();
        if (action != e_EnderdragonAction_StrafePlayer) attackTargetId = 0;
    }
}

float EnderDragon::rotWrap(double d) {
    while (d >= 180) d -= 360;
    while (d < -180) d += 360;
    return (float)d;
}

bool EnderDragon::checkWalls(const AABB& box) {
    const int x0 = Mth::floor(box.x0), y0 = Mth::floor(box.y0), z0 = Mth::floor(box.z0);
    const int x1 = Mth::floor(box.x1), y1 = Mth::floor(box.y1), z1 = Mth::floor(box.z1);
    bool hitWall = false, destroyedTile = false;
    World* w = level->w;
    for (int xx = x0; xx <= x1; xx++)
        for (int yy = y0; yy <= y1; yy++)
            for (int zz = z0; zz <= z1; zz++) {
                if (!worldReady(w, xx, zz)) continue;
                const int t = worldBlock(w, xx, yy, zz);
                if (t == BLOCK_AIR || t == BLOCK_FIRE) {
                } else if (t == BLOCK_OBSIDIAN || t == BLOCK_END_STONE || t == BLOCK_BEDROCK ||
                           !gameRule(RULE_MOB_GRIEFING)) {

                    hitWall = true;
                } else {
                    destroyedTile = true;
                    worldSetTileUpdate(w, xx, yy, zz, BLOCK_AIR, 0);
                }
            }
    if (destroyedTile) {
        worldUpdateLights(w);
        const float px = box.x0 + (box.x1 - box.x0) * sharedRandom.nextFloat();
        const float py = box.y0 + (box.y1 - box.y0) * sharedRandom.nextFloat();
        const float pz = box.z0 + (box.z1 - box.z0) * sharedRandom.nextFloat();
        particlesLargeExplode(px, py, pz);
    }
    return hitWall;
}

bool EnderDragon::hurt(BossMobPart* part, const DamageSource& source, int damage) {
    if (part != &head) damage = damage / 4 + 1;

    Entity* by = source.getEntity();
    if (source.is(DamageSource::Explosion) || (by && by->isPlayer())) {
        const int healthBefore = health;
        reallyHurt(source, damage);

        if (health <= 0 && !sitting()) {
            health = 1;
            if (setSynchedAction(e_EnderdragonAction_LandingApproach)) {
                if (m_hasPath) while (!m_currentPath.isDone()) m_currentPath.next();
                findNewTarget();
            }
        }

        if (sitting()) {
            m_sittingDamageReceived += healthBefore - health;
            if (m_sittingDamageReceived > (SITTING_ALLOWED_DAMAGE_PERCENTAGE * getMaxHealth())) {
                m_sittingDamageReceived = 0;
                setSynchedAction(e_EnderdragonAction_Takeoff);
                newTarget = true;
            }
        }
    }
    return true;
}

void EnderDragon::tickDeath() {
    if (!sitting()) {
        health = 1;
        return;
    }

    dragonDeathTime++;
    if (dragonDeathTime >= 180 && dragonDeathTime <= 200) {
        const float xo = (sharedRandom.nextFloat() - 0.5f) * 8;
        const float yo = (sharedRandom.nextFloat() - 0.5f) * 4;
        const float zo = (sharedRandom.nextFloat() - 0.5f) * 8;
        particlesExplosion(level->w, x + xo, y + 2 + yo, z + zo);
    }
    if (dragonDeathTime > 150 && dragonDeathTime % 5 == 0) ExperienceOrb::spawnOrbs(level, x, y, z, 1000);
    if (dragonDeathTime == 1) enderDragonDeathSound(x, y, z);
    move(0, 0.1f, 0);
    yBodyRot = yRot += 20.0f;

    if (dragonDeathTime == 200) {
        ExperienceOrb::spawnOrbs(level, x, y, z, 2000);

        int xo = 5 + sharedRandom.nextInt(2) * 2 - 1;
        int zo = 5 + sharedRandom.nextInt(2) * 2 - 1;
        if (sharedRandom.nextInt(2) == 0) xo = 0;
        else zo = 0;
        (void)xo; (void)zo;
        spawnExitPortal(podiumX(), 0);
        remove();
    }
}

void enderDragonDeathSound(float x, float y, float z) {
    LocalPlayer* p = g_level.nearestPlayer(x, y, z);
    if (!p) return;
    const float dx = x - p->x, dy = y - p->y, dz = z - p->z;
    const float len = sqrtf(dx * dx + dy * dy + dz * dz);
    float sx = p->x, sy = p->y, sz = p->z;
    if (len > 0) { sx += (dx / len) * 2; sy += (dy / len) * 2; sz += (dz / len) * 2; }
    g_level.playSound(sx, sy, sz, "mob.enderdragon.end", 5.0f, 1.0f);
}

void EnderDragon::spawnExitPortal(int px, int pz) {
    World* w = level->w;
    const int py = SEA_LEVEL;
    g_endPortalAllowAnywhere = true;
    const int r = 4;
    for (int yy = py - 1; yy <= py + 32; yy++)
        for (int xx = px - r; xx <= px + r; xx++)
            for (int zz = pz - r; zz <= pz + r; zz++) {
                const double xd2 = xx - px, zd2 = zz - pz;
                const double d = sqrt(xd2 * xd2 + zd2 * zd2);
                if (d <= r - 0.5) {
                    if (yy < py) {
                        if (!(d > r - 1 - 0.5)) worldSetTileUpdate(w, xx, yy, zz, BLOCK_BEDROCK, 0);
                    } else if (yy > py) {
                        worldSetTileUpdate(w, xx, yy, zz, BLOCK_AIR, 0);
                    } else {
                        worldSetTileUpdate(w, xx, yy, zz, d > r - 1 - 0.5 ? BLOCK_BEDROCK : BLOCK_END_PORTAL, 0);
                    }
                }
            }
    worldSetTileUpdate(w, px, py + 0, pz, BLOCK_BEDROCK, 0);
    worldSetTileUpdate(w, px, py + 1, pz, BLOCK_BEDROCK, 0);
    worldSetTileUpdate(w, px, py + 2, pz, BLOCK_BEDROCK, 0);
    worldSetTileUpdate(w, px - 1, py + 2, pz, BLOCK_TORCH, 0);
    worldSetTileUpdate(w, px + 1, py + 2, pz, BLOCK_TORCH, 0);
    worldSetTileUpdate(w, px, py + 2, pz - 1, BLOCK_TORCH, 0);
    worldSetTileUpdate(w, px, py + 2, pz + 1, BLOCK_TORCH, 0);
    worldSetTileUpdate(w, px, py + 3, pz, BLOCK_BEDROCK, 0);
    worldSetTileUpdate(w, px, py + 4, pz, BLOCK_DRAGON_EGG, 0);

    for (int yy = py - 5; yy < py - 1; yy++)
        for (int xx = px - (r - 1); xx <= px + (r - 1); xx++)
            for (int zz = pz - (r - 1); zz <= pz + (r - 1); zz++)
                if (worldBlock(w, xx, yy, zz) == BLOCK_AIR) worldSetTileUpdate(w, xx, yy, zz, BLOCK_END_STONE, 0);
    g_endPortalAllowAnywhere = false;
    worldUpdateLights(w);
}

bool EnderDragon::setSynchedAction(EEnderdragonAction a, bool force) {
    bool validTransition = false;
    switch (action) {
    case e_EnderdragonAction_HoldingPattern:
        validTransition = a == e_EnderdragonAction_StrafePlayer || a == e_EnderdragonAction_LandingApproach;
        break;
    case e_EnderdragonAction_StrafePlayer:
        validTransition = a == e_EnderdragonAction_HoldingPattern || a == e_EnderdragonAction_LandingApproach;
        break;
    case e_EnderdragonAction_LandingApproach:
        validTransition = a == e_EnderdragonAction_Landing;
        break;
    case e_EnderdragonAction_Landing:
        validTransition = a == e_EnderdragonAction_Sitting_Flaming || a == e_EnderdragonAction_Sitting_Scanning;
        break;
    case e_EnderdragonAction_Takeoff:
        validTransition = a == e_EnderdragonAction_HoldingPattern;
        break;
    case e_EnderdragonAction_Sitting_Flaming:
        validTransition = a == e_EnderdragonAction_Sitting_Scanning || a == e_EnderdragonAction_Sitting_Attacking ||
                          a == e_EnderdragonAction_Takeoff;
        break;
    case e_EnderdragonAction_Sitting_Scanning:
        validTransition = a == e_EnderdragonAction_Sitting_Flaming || a == e_EnderdragonAction_Sitting_Attacking ||
                          a == e_EnderdragonAction_Takeoff;
        break;
    case e_EnderdragonAction_Sitting_Attacking:
        validTransition = a == e_EnderdragonAction_Sitting_Flaming || a == e_EnderdragonAction_Sitting_Scanning ||
                          a == e_EnderdragonAction_Takeoff;
        break;
    }
    if (force || validTransition) action = a;
    return force || validTransition;
}

void EnderDragon::handleCrystalDestroyed(const DamageSource& source) {
    static std::vector<Entity*> crystals;
    const AABB tempBB(podiumX(), 84.0f, PODIUM_Z_POS, podiumX() + 1.0f, 85.0f, PODIUM_Z_POS + 1.0f);
    level->getEntitiesOfType(EntityTypes::IdEnderCrystal, tempBB.grow(48, 40, 48), crystals);

    m_remainingCrystalsCount = (int)crystals.size();
    if (m_remainingCrystalsCount < 0) m_remainingCrystalsCount = 0;

    if (m_remainingCrystalsCount % 2 == 0) {
        if (setSynchedAction(e_EnderdragonAction_LandingApproach)) {
            if (m_hasPath) while (!m_currentPath.isDone()) m_currentPath.next();
            m_actionTicks = 1;
        }
    } else {
        Entity* by = source.getEntity();
        if (by && by->isPlayer() && setSynchedAction(e_EnderdragonAction_StrafePlayer)) {
            attackTargetId = by->entityId;
            strafeAttackTarget();
        }
    }
}

void EnderDragon::strafeAttackTarget() {
    Entity* t = attackTarget();
    if (!t) return;
    const int currentNodeIndex = findClosestNode();
    const int targetNodeIndex = findClosestNode(t->x, t->y, t->z);
    const int finalXTarget = (int)t->x;
    const int finalZTarget = (int)t->z;
    const double xd2 = finalXTarget - x;
    const double zd2 = finalZTarget - z;
    const double sd = sqrt(xd2 * xd2 + zd2 * zd2);
    double ho = 0.4f + sd / 80.0f - 1;
    if (ho > 10) ho = 10;
    const int finalYTarget = (int)(t->bb.y0 + ho);
    Node finalNode(finalXTarget, finalYTarget, finalZTarget);
    m_hasPath = findPath(currentNodeIndex, targetNodeIndex, &finalNode);
    if (m_hasPath) {

        m_currentPath.next();
        navigateToNextPathNode();
    }
}

void EnderDragon::navigateToNextPathNode() {
    if (!m_hasPath || m_currentPath.isDone()) return;
    const Node* curr = m_currentPath.currentPos();
    m_currentPath.next();
    xTarget = curr->x;
    if (action == e_EnderdragonAction_LandingApproach && m_currentPath.isDone()) {

        yTarget = curr->y;
    } else {
        do {
            yTarget = curr->y + sharedRandom.nextFloat() * 20;
        } while (yTarget < (curr->y));
    }
    zTarget = curr->z;
}

int EnderDragon::findClosestNode() {

    if (!m_nodesBuilt) {
        for (int i = 0; i < 24; ++i) {
            int yAdjustment = 5;
            int multiplier = i;
            int nodeX, nodeZ;
            if (i < 12) {
                nodeX = (int)(60 * cosf(2 * (-PI + (PI / 12) * multiplier)));
                nodeZ = (int)(60 * sinf(2 * (-PI + (PI / 12) * multiplier)));
            } else if (i < 20) {
                multiplier -= 12;
                nodeX = (int)(40 * cosf(2 * (-PI + (PI / 8) * multiplier)));
                nodeZ = (int)(40 * sinf(2 * (-PI + (PI / 8) * multiplier)));
                yAdjustment += 10;
            } else {
                multiplier -= 20;
                nodeX = (int)(20 * cosf(2 * (-PI + (PI / 4) * multiplier)));
                nodeZ = (int)(20 * sinf(2 * (-PI + (PI / 4) * multiplier)));
            }

            const int nodeY = Mth::Max((SEA_LEVEL + 10), level->getTopSolidBlock(podiumX() + nodeX, nodeZ) + yAdjustment);
            m_nodes[i] = Node(podiumX() + nodeX, nodeY, nodeZ);
        }
        static const int kAdj[24] = {
            (1<<11) | (1<<1) | (1<<12),
            (1<<0) | (1<<2) | (1<<13),
            (1<<1) | (1<<3) | (1<<13),
            (1<<2) | (1<<4) | (1<<14),
            (1<<3) | (1<<5) | (1<<15),
            (1<<4) | (1<<6) | (1<<15),
            (1<<5) | (1<<7) | (1<<16),
            (1<<6) | (1<<8) | (1<<17),
            (1<<7) | (1<<9) | (1<<17),
            (1<<8) | (1<<10) | (1<<18),
            (1<<9) | (1<<11) | (1<<19),
            (1<<10) | (1<<0) | (1<<19),
            (1<<0) | (1<<13) | (1<<20) | (1<<19),
            (1<<1) | (1<<2) | (1<<14) | (1<<21) | (1<<20) | (1<<12),
            (1<<3) | (1<<15) | (1<<21) | (1<<13),
            (1<<4) | (1<<5) | (1<<16) | (1<<22) | (1<<21) | (1<<14),
            (1<<6) | (1<<17) | (1<<22) | (1<<15),
            (1<<7) | (1<<8) | (1<<18) | (1<<23) | (1<<22) | (1<<16),
            (1<<9) | (1<<19) | (1<<23) | (1<<17),
            (1<<10) | (1<<11) | (1<<12) | (1<<20) | (1<<23) | (1<<18),
            (1<<12) | (1<<13) | (1<<21) | (1<<22) | (1<<23) | (1<<19),
            (1<<14) | (1<<15) | (1<<22) | (1<<23) | (1<<20) | (1<<13),
            (1<<15) | (1<<16) | (1<<17) | (1<<23) | (1<<20) | (1<<21),
            (1<<17) | (1<<18) | (1<<19) | (1<<20) | (1<<21) | (1<<22),
        };
        for (int i = 0; i < 24; i++) m_nodeAdjacency[i] = kAdj[i];
        m_nodesBuilt = true;
    }
    return findClosestNode(x, y, z);
}

int EnderDragon::findClosestNode(double tX, double tY, double tZ) {
    float closestDist = 100.0f;
    int closestIndex = 0;
    Node currentPos((int)floor(tX), (int)floor(tY), (int)floor(tZ));

    const int startIndex = m_remainingCrystalsCount <= 0 ? 12 : 0;
    for (int i = startIndex; i < 24; ++i) {
        if (!m_nodesBuilt) break;
        const float d = m_nodes[i].distanceTo(&currentPos);
        if (d < closestDist) { closestDist = d; closestIndex = i; }
    }
    return closestIndex;
}

bool EnderDragon::findPath(int startIndex, int endIndex, Node* finalNode) {
    if (!m_nodesBuilt) findClosestNode();
    for (int i = 0; i < 24; ++i) {
        Node* n = &m_nodes[i];
        n->closed = false;
        n->f = 0; n->g = 0; n->h = 0;
        n->cameFrom = 0;
        n->heapIdx = -1;
    }
    Node* from = &m_nodes[startIndex];
    Node* to = &m_nodes[endIndex];
    from->g = 0;
    from->h = from->distanceTo(to);
    from->f = from->h;
    openSet.clear();
    openSet.insert(from);
    Node* closest = from;
    const int minimumNodeIndex = m_remainingCrystalsCount <= 0 ? 12 : 0;

    while (!openSet.isEmpty()) {
        Node* xn = openSet.pop();
        if (*xn == *to) {
            if (finalNode) { finalNode->cameFrom = to; to = finalNode; }
            reconstructPath(from, to);
            return true;
        }
        if (xn->distanceTo(to) < closest->distanceTo(to)) closest = xn;
        xn->closed = true;
        const int xIndex = (int)(xn - m_nodes);
        for (int i = minimumNodeIndex; i < 24; i++) {
            if (!(m_nodeAdjacency[xIndex] & (1 << i))) continue;
            Node* yn = &m_nodes[i];
            if (yn->closed) continue;
            const float tentative_g_score = xn->g + xn->distanceTo(yn);
            if (!yn->inOpenSet() || tentative_g_score < yn->g) {
                yn->cameFrom = xn;
                yn->g = tentative_g_score;
                yn->h = yn->distanceTo(to);
                if (yn->inOpenSet()) {
                    openSet.changeCost(yn, yn->g + yn->h);
                } else {
                    yn->f = yn->g + yn->h;
                    openSet.insert(yn);
                }
            }
        }
    }
    if (closest == from) return false;
    if (finalNode) { finalNode->cameFrom = closest; closest = finalNode; }
    reconstructPath(from, closest);
    return true;
}

void EnderDragon::reconstructPath(Node*, Node* to) {
    int count = 1;
    Node* n = to;
    while (n->cameFrom) { count++; n = n->cameFrom; }
    Node* nodes[32];
    if (count > 32) count = 32;
    n = to;
    int k = count;
    nodes[--k] = n;
    while (n->cameFrom && k > 0) { n = n->cameFrom; nodes[--k] = n; }
    m_currentPath.copyNodes(nodes, count);
}

void EnderDragon::addAdditonalSaveData(CompoundTag* entityTag) {
    entityTag->putShort("RemainingCrystals", (short)m_remainingCrystalsCount);
    entityTag->putInt("DragonState", (int)action);
    BossMob::addAdditonalSaveData(entityTag);
}

void EnderDragon::readAdditionalSaveData(CompoundTag* tag) {
    m_remainingCrystalsCount = tag->getShort("RemainingCrystals");
    if (!tag->contains("RemainingCrystals")) m_remainingCrystalsCount = CRYSTAL_COUNT;
    if (tag->contains("DragonState")) setSynchedAction((EEnderdragonAction)tag->getInt("DragonState"), true);
    BossMob::readAdditionalSaveData(tag);
}

float EnderDragon::getTilt(float a) {
    float pa[3], pb[3];
    getLatencyPos(pa, 5, a);
    getLatencyPos(pb, 10, a);
    return (pa[1] - pb[1]) * 10;
}

double EnderDragon::getHeadYOffset(float) {
    if (sitting()) return -1.0;
    float p1[3], p0[3];
    getLatencyPos(p1, 5, 1);
    getLatencyPos(p0, 0, 1);
    return (p0[1] - p1[1]) * 1;
}

double EnderDragon::getHeadYRotDiff(float) { return 0.0; }

double EnderDragon::getHeadPartYOffset(int partIndex, const float bodyPos[3], const float partPos[3]) {
    if (action == e_EnderdragonAction_Landing || action == e_EnderdragonAction_Takeoff) {
        const int eggHeight = level->getTopSolidBlock(podiumX(), PODIUM_Z_POS);
        float dist = sqrtf(distanceToSqr(podiumX(), eggHeight, PODIUM_Z_POS)) / 4;
        if (dist < 1.0f) dist = 1.0f;
        return partIndex / dist;
    }
    if (sitting()) return partIndex;
    if (partIndex == 6) return 0.0;
    return partPos[1] - bodyPos[1];
}

double EnderDragon::getHeadPartYRotDiff(int, const float bodyPos[3], const float partPos[3]) {
    return partPos[0] - bodyPos[0];
}

void EnderDragon::getHeadLookVector(float, float out[3]) {
    if (action == e_EnderdragonAction_Landing || action == e_EnderdragonAction_Takeoff) {
        const int eggHeight = level->getTopSolidBlock(podiumX(), PODIUM_Z_POS);
        float dist = sqrtf(distanceToSqr(podiumX(), eggHeight, PODIUM_Z_POS)) / 4;
        if (dist < 1.0f) dist = 1.0f;

        const float yOffset = 6.0f / dist;
        const float xRotTemp = xRot;
        const float rotScale = 1.5f;
        xRot = -yOffset * rotScale * 5.0f;
        viewVector(out);
        xRot = xRotTemp;
    } else if (sitting()) {
        const float xRotTemp = xRot;
        const float rotScale = 1.5f;
        xRot = -6.0f * rotScale * 5.0f;
        viewVector(out);
        xRot = xRotTemp;
    } else {
        viewVector(out);
    }
}
