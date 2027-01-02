
#include "world/level/local_players.h"
#include "world/level/game_options.h"
#include "world/entity/entity_types.h"
#include "platform/audio/sound.h"
#include "world/level/dimension.h"
#include "client/player/player.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile_shapes.h"
#include "world/difficulty.h"
#include "world/food/food_constants.h"
#include "world/item/item.h"
#include "client/gamemode/gamemode.h"
#include "client/player/player_state.h"
#include "client/renderer/item_hand.h"
#include "client/renderer/particle.h"
#include "world/inventory/inventory.h"
#include "world/level/tile/redstone_ore.h"
#include <cmath>
#include <cstdlib>

void LocalPlayer::changeDimension(int dim) { playerChangeDimension(dim); }
#include "platform/input.h"
#include "client/gui/screens/control_scheme.h"

extern World g_world;

bool  g_lookCatchUp = false;
int   g_autoJump = 1;
int   g_autoSwim = 1;

int g_fineAim = 1;
PLAYER_STATE(g_fineAim)
float g_sensitivity = 1.0f;

float g_analogDeadzone = 0.20f;

#if defined(PLATFORM_PS2)
bool g_looseSticks = true;
#else
bool g_looseSticks = false;
#endif
static float stickAxis(float v, float full) {
    const float dz = g_analogDeadzone, a = fabsf(v);
    if (a < dz) return 0.0f;
    if (!g_looseSticks) return v;
    if (full < dz + 0.3f) full = dz + 0.3f;
    const float o = (a - dz) / (full - dz);
    return o >= 1.0f ? (v < 0 ? -1.0f : 1.0f) : v < 0 ? -o : o;
}
int   g_southpaw = 0;
PLAYER_STATE(g_southpaw)
int   g_invertY = 0;
PLAYER_STATE(g_invertY)

static float stickLook(float v) {
#if defined(PLATFORM_PC)
    return v;
#else
    if (g_sensitivity <= 0.0f) return 0.0f;
    const float t = v * g_sensitivity;
    return t * fabsf(t) / g_sensitivity;
#endif
}

static const float WALK_FULL = 20000.0f / 32767.0f, LOOK_FULL = 0.85f;

void LocalPlayer::stickFrame(unsigned char lx, unsigned char ly, unsigned char rx, unsigned char ry, float ticks) {
    if (!g_looseSticks) return;
    const bool swapped = controlSchemeSwapped(controlSchemeActive());
    const unsigned char h = swapped ? lx : rx, v = swapped ? ly : ry, walk = swapped ? ry : ly;
    if (stickAxis((128 - (int)walk) / 127.0f, WALK_FULL) == 0.0f) stickLetGo = true;
    if (sleeping || (!h && !v)) return;
    if (ticks > 2.0f) ticks = 2.0f;
    const float turn = 7.5f * g_sensitivity * ticks;
    const float dy = turn * stickLook(stickAxis(((int)h - 128) / 127.0f, LOOK_FULL));
    float x = xRot + (g_invertY ? -turn : turn) * stickLook(stickAxis((128 - (int)v) / 127.0f, LOOK_FULL));
    x = x > 89.0f ? 89.0f : x < -89.0f ? -89.0f : x;
    yRot += dy; yRotO += dy;
    xRotO += x - xRot; xRot = x;
}

LocalPlayer::LocalPlayer(Level* level) : Player(level) {
    setSize(PLAYER_W, PLAYER_H);
    heightOffset = PLAYER_EYE;
    entityRendererId = ER_DEFAULT_RENDERER;
}

void LocalPlayer::setSprinting(bool value) {
    Player::setSprinting(value);
    if (value == false) sprintTime = 0;
    else sprintTime = SPRINT_DURATION;
}

float LocalPlayer::getFieldOfViewModifier() {
    float targetFov = 1.0f;
    if (flying) targetFov *= 1.1f;
    targetFov *= ((walkingSpeed * getWalkingSpeedModifier()) / 0.1f + 1) / 2;

    if (isUsingItem() && getUseItem()->id == ITEM_BOW) {
        float scale = (float)getTicksUsingItem() / 20.0f;
        if (scale > 1.0f) scale = 1.0f;
        else              scale *= scale;
        targetFov *= 1.0f - scale * 0.15f;
    }
    return targetFov;
}

void LocalPlayer::aiStep(unsigned int btn, unsigned char lx, unsigned char ly,
                         unsigned char rx, unsigned char ry) {
    const float LOOK = 7.5f * g_sensitivity;

    const bool onMount = riding && !riding->removed;
    if (riding && riding->removed) riding = 0;

    if (sprintTime > 0) {
        sprintTime--;
        if (sprintTime == 0) {
            setSprinting(false);
        }
    }
    if (sprintTriggerTime > 0) sprintTriggerTime--;

    sleepTick();
    if (sleeping) {
        xo = x; yo = y; zo = z;
        yRotO = yRot; xRotO = xRot;
        walkDistO = walkDist;
        oBob = bob; oTilt = tilt;
        xBobO = xBob; yBobO = yBob;
        yBodyRotO = yBodyRot; walkAnimSpeedO = walkAnimSpeed; walkAnimPosO = walkAnimPos;
        xd = yd = zd = 0.0f;
        return;
    }

    xo = x; yo = y; zo = z;
    yRotO = yRot; xRotO = xRot;

    oPortalTime = portalTime;
    if (isInsidePortal) {
        if (riding) ride(0);
        else {
            if (portalTime == 0)
                soundPlay("portal.trigger", 1.0f, (rand() / (float)RAND_MAX) * 0.4f + 0.8f);
            portalTime += 1 / 80.0f;
            if (portalTime >= 1) {
                portalTime = 1;
                changingDimensionDelay = 10;
                playerRequestDimensionChange(g_dimension == DIM_NETHER ? DIM_OVERWORLD : DIM_NETHER);
            }
        }
        isInsidePortal = false;
    } else if (hasEffect(MobEffect::CONFUSION) &&
               getEffect(MobEffect::CONFUSION)->duration > TicksPerSecond * 3) {

        portalTime += 1 / 150.0f;
        if (portalTime > 1) portalTime = 1;
    } else {
        if (portalTime > 0) portalTime -= 1 / 20.0f;
        if (portalTime < 0) portalTime = 0;
    }
    if (changingDimensionDelay > 0) changingDimensionDelay--;

    fovModO = fovMod;
    fovMod += (getFieldOfViewModifier() - fovMod) * 0.5f;

    if (attackTime > 0)       attackTime--;
    if (hurtTime > 0)         hurtTime--;
    if (invulnerableTime > 0) invulnerableTime--;

    if (lastHurtByMobId > 0) {
        if (lastHurtByMobTime <= 0) setLastHurtByMob(0);
        else                        lastHurtByMobTime--;
    }

    if (health <= 0 && deathTime < 20) {
        deathTime++;
        if (deathTime == 20) {
            dropDeathExperience();
            particlesMobDeath(x, y - heightOffset, z, bbWidth, bbHeight);
        }
    }

    {
        const bool wet = updateInWaterState();
        if (wet && !wasInWater && canCreateParticles()) doWaterSplashEffect();

        if (wet) { fallDistance = 0.0f; onFire = 0; }
        wasInWater = wet;
    }
    {

        if (isInLava()) { lavaHurt(); fallDistance *= .5f; }

        if (onFire > 0) { if (onFire % 20 == 0) hurt(DamageSource::onFire, 1); onFire--; }

        if (onFire > 1 && ((g_gameMode && g_gameMode->isCreative()) || hasInvulnerablePrivilege())) onFire = 1;

        if (isAlive() && isInWall()) hurt(DamageSource::inWall, 1);

        if (isAlive() && y < -64.0f) outOfWorld();

        if (level->getDifficulty() == Difficulty::PEACEFUL && isAlive() && health < getMaxHealth() &&
            gameRule(RULE_NATURAL_REGEN)) {
            static int s_regenTick = 0;
            PLAYER_STATE(s_regenTick)
            if (++s_regenTick >= 12 * 20) { s_regenTick = 0; heal(1); }
        }

        if (isAlive()) foodData.tick(this);

        inventory->tick(this);

        tickEffects();
        g_nightVision = hasEffect(MobEffect::NIGHT_VISION);
    }

    const bool swapped = controlSchemeSwapped(controlSchemeActive());
    const float aFull = swapped ? LOOK_FULL : WALK_FULL, bFull = swapped ? WALK_FULL : LOOK_FULL;
    const float aH = stickAxis(((int)lx - 128) / 127.0f, aFull), aV = stickAxis((128 - (int)ly) / 127.0f, aFull);

    static const float LOOK_TAP_FRAC   = 0.30f;
    static const int   LOOK_RAMP_TICKS = 6;
    const unsigned int yawBtn   = btn & (BTN_SQUARE | BTN_CIRCLE);
    const unsigned int pitchBtn = btn & (BTN_TRIANGLE | BTN_CROSS);
    static unsigned int s_lastLookBtn[2] = {0, 0};
    PLAYER_STATE(s_lastLookBtn)
    static int          s_lookHeld[2]    = {0, 0};
    PLAYER_STATE(s_lookHeld)
    float lookRamp[2];
    const unsigned int axisBtn[2] = { yawBtn, pitchBtn };
    for (int a = 0; a < 2; a++) {
        if (axisBtn[a] != s_lastLookBtn[a]) { s_lastLookBtn[a] = axisBtn[a]; s_lookHeld[a] = 0; }
        else if (axisBtn[a] && s_lookHeld[a] < LOOK_RAMP_TICKS) s_lookHeld[a]++;
        lookRamp[a] = (axisBtn[a] && g_fineAim)
            ? LOOK_TAP_FRAC + (1.0f - LOOK_TAP_FRAC) * (float)s_lookHeld[a] / LOOK_RAMP_TICKS
            : 1.0f;
    }

    float bBtnH = 0.0f, bBtnV = 0.0f;
    if (btn & BTN_CIRCLE)   bBtnH += 1.0f;
    if (btn & BTN_SQUARE)   bBtnH -= 1.0f;
    if (btn & BTN_TRIANGLE) bBtnV += 1.0f;
    if (btn & BTN_CROSS)    bBtnV -= 1.0f;

    float bStkH = 0.0f, bStkV = 0.0f;
    if (rx || ry) {
        bStkH = stickAxis(((int)rx - 128) / 127.0f, bFull);
        bStkV = stickAxis((128 - (int)ry) / 127.0f, bFull);
    }

    float lookH, lookV, moveH, moveV;
    if (swapped) {
        lookH = g_looseSticks ? 0.0f : stickLook(aH);
        lookV = g_looseSticks ? 0.0f : stickLook(aV);
        moveH = bBtnH + bStkH;
        moveV = bBtnV + bStkV;
    } else {
        lookH = bBtnH * lookRamp[0] + (g_looseSticks ? 0.0f : stickLook(bStkH));
        lookV = bBtnV * lookRamp[1] + (g_looseSticks ? 0.0f : stickLook(bStkV));
        moveH = aH;
        moveV = aV;
    }
    if (moveH >  1.0f) moveH =  1.0f; else if (moveH < -1.0f) moveH = -1.0f;
    if (moveV >  1.0f) moveV =  1.0f; else if (moveV < -1.0f) moveV = -1.0f;

    if (g_lookCatchUp) lookH = lookV = 0.0f;
    yRot += LOOK * lookH;
    xRot += (g_invertY ? -LOOK : LOOK) * lookV;
    if (xRot >  89.0f) xRot =  89.0f;
    if (xRot < -89.0f) xRot = -89.0f;

    float xs = -moveH;
    float yf =  moveV;

    bool jumping = (btn & BTN_START) != 0 || autoJumpTime > 0;

    const bool inWater = isInWater();
    if (g_autoSwim && inWater && yf > 0.0f && !onMount) jumping = true;

    const bool inLiquid = inWater || isInLava();

    flySlowdown = 1.0f;

    if (flying && !(g_gameMode && g_gameMode->isCreative()) && !isAllowedToFly()) flying = false;
    if (flying) {

        float ax = xs < 0.0f ? -xs : xs, af = yf < 0.0f ? -yf : yf;
        if (ax > af) af = ax;
        if (af < 0.01f) flySlowdown = 0.75f;

        if (btn & BTN_START) yd += 0.15f;
        if (btn & BTN_DOWN)  yd -= 0.15f;
    }

    static bool s_jumpEatenByDismount = false;
    PLAYER_STATE(s_jumpEatenByDismount)
    if (!(btn & BTN_START)) s_jumpEatenByDismount = false;

    static int s_heldSinceBoarding = 0;
    PLAYER_STATE(s_heldSinceBoarding)
    s_heldSinceBoarding = onMount ? s_heldSinceBoarding & btn : btn;
    const int pressed = btn & ~s_heldSinceBoarding;

    if (onMount) {
        if (pressed & BTN_START) { ride(0); s_jumpEatenByDismount = true; }
    } else if (jumping) {
        if (inLiquid)                            yd += 0.04f;
        else if (onGround && !s_jumpEatenByDismount) jumpFromGround();
    }

    xs *= 0.98f; yf *= 0.98f;

    bool downNow = (btn & BTN_DOWN) != 0;

    if (flying) sneaking = false;
#if defined(PLATFORM_ANDROID)
    else if (inputTouchActive()) sneaking = downNow;
#endif
    else if (downNow && !prevSneakBtn) sneaking = !sneaking;
    prevSneakBtn = downNow;

    if (riding) { if ((pressed & BTN_DOWN) && !flying) ride(0); sneaking = false; }
    if (sneaking) { xs *= 0.3f; yf *= 0.3f; }

    if (isUsingItem()) { xs *= 0.2f; yf *= 0.2f; }
    if (isUsingItem()) sprintTriggerTime = 0;

    walkDistO = walkDist;

    xxa = xs; yya = yf;

    const float cw = 0.6f * 0.35f;
    float py = bb.y0 + 0.5f;
    checkInTile(x - cw, py, z + cw);
    checkInTile(x - cw, py, z - cw);
    checkInTile(x + cw, py, z - cw);
    checkInTile(x + cw, py, z + cw);

    {
        const float runTreshold = 0.8f;
        const float inputYa = yf / 0.98f;

        if (stickLetGo && sprintTriggerTime > 0) sprintTriggerRegisteredReturn = true;
        const bool wasRunning = lastInputYa >= runTreshold && !stickLetGo;
        stickLetGo = false;
        lastInputYa = inputYa;

        bool enoughFoodToSprint = foodData.getFoodLevel() > FoodConstants::MAX_FOOD * FoodConstants::FOOD_SATURATION_LOW;

        if ((g_gameMode && g_gameMode->isCreative()) || isAllowedToFly()) enoughFoodToSprint = true;

        if ((onGround || flying) && !isSprinting() && enoughFoodToSprint && !isUsingItem()) {
            if (!wasRunning && inputYa >= runTreshold) {
                if (sprintTriggerTime == 0) {
                    sprintTriggerTime = 7;
                    sprintTriggerRegisteredReturn = false;
                } else {
                    if (sprintTriggerRegisteredReturn) {
                        setSprinting(true);
                        sprintTriggerTime = 0;
                        sprintTriggerRegisteredReturn = false;
                    }
                }
            } else if ((sprintTriggerTime > 0) && (inputYa == 0.0f)) {
                sprintTriggerRegisteredReturn = true;
            }
        }
        if (isSneaking()) sprintTriggerTime = 0;

        if (isSprinting() && (inputYa < runTreshold || !enoughFoodToSprint)) {
            setSprinting(false);
        }
    }
    float wx0 = x, wz0 = z;

    if (onMount && riding) {

        xd = yd = zd = 0.0f;
        onGround = true;
        travel(xs, yf);
        onGround = true;
        fallDistance = 0.0f;

        if (riding->getEntityTypeId() == EntityTypes::IdPig) {
            yBodyRot = ((Mob*)riding)->yBodyRot;
            while (yBodyRot - yBodyRotO < -180) yBodyRotO -= 360;
            while (yBodyRot - yBodyRotO >= 180) yBodyRotO += 360;
        } else {
            applyRideRotation();
        }
    } else {
        travel(xs, yf);
    }

    if (isSprinting() && !isInWater() && canCreateParticles()) {
        sprintDust(xd, zd);
    }

    if (flying && isSprinting()) {
        const float DEG = Mth::PI / 180.0f;
        const float cp = cosf(xRot * DEG), sp = sinf(xRot * DEG);
        const float cy = cosf(yRot * DEG), sy = sinf(yRot * DEG);
        float flyX = (-cp * sy) * lastInputYa;
        float flyY = sp * lastInputYa;
        float flyZ = (cp * cy) * lastInputYa;
        float scale = ((float)(SPRINT_DURATION - sprintTime)) / 10.0f;
        scale = scale * scale;
        if (scale > 1.0f) scale = 1.0f;
        flyX *= scale;
        flyY *= scale;
        flyZ *= scale;
        move(flyX, flyY, flyZ);
        fallDistance = 0.0f;
    }

    walkingSpeed = 0.1f;
    flyingSpeed  = 0.02f;
    if (isSprinting()) {
        walkingSpeed += 0.1f * 0.3f;
        flyingSpeed  += 0.02f * 0.3f;
    }

    float wdx = x - wx0, wdz = z - wz0;
    float distSq = wdx * wdx + wdz * wdz;

    {
        static std::vector<Entity*> nearby;
        level->getEntities(this, bb.grow(0.2f, 0.0f, 0.2f), nearby);
        for (unsigned int i = 0; i < nearby.size(); i++)
            if (nearby[i] && nearby[i]->isPushable()) nearby[i]->push(this);
    }

    yBodyRotO = yBodyRot; walkAnimSpeedO = walkAnimSpeed;

    float limbTgt = sqrtf(distSq) * 4.0f;
    if (limbTgt > 1.0f) limbTgt = 1.0f;
    walkAnimSpeed += (limbTgt - walkAnimSpeed) * 0.4f;
    walkAnimPosO = walkAnimPos;
    walkAnimPos += walkAnimSpeed;

    const float RADDEG = 180.0f / 3.14159265f;
    float bxd = x - xo, bzd = z - zo;
    float sideDist = sqrtf(bxd * bxd + bzd * bzd);
    float yBodyRotT = yBodyRot;
    if (sideDist > 0.05f) yBodyRotT = atan2f(-bxd, bzd) * RADDEG;
    extern float g_attackAnim;
    if (g_attackAnim > 0.0f) yBodyRotT = yRot;
    float yBodyRotD = yBodyRotT - yBodyRot;
    while (yBodyRotD < -180.0f) yBodyRotD += 360.0f;
    while (yBodyRotD >= 180.0f) yBodyRotD -= 360.0f;
    yBodyRot += yBodyRotD * 0.3f;
    float headDiff = yRot - yBodyRot;
    while (headDiff < -180.0f) headDiff += 360.0f;
    while (headDiff >= 180.0f) headDiff -= 360.0f;
    if (headDiff < -75.0f) headDiff = -75.0f;
    if (headDiff >= 75.0f) headDiff = 75.0f;
    yBodyRot = yRot - headDiff;
    if (headDiff * headDiff > 50.0f * 50.0f) yBodyRot += headDiff * 0.2f;

    oBob = bob; oTilt = tilt;
    float tBob = xd * xd + zd * zd;
    if (tBob > 0.00001f) { tBob = sqrtf(tBob); if (tBob > 0.1f) tBob = 0.1f; }
    else                 { tBob = 0.0f; }
    if (!onGround) tBob = 0.0f;
    float tTilt = atanf(-yd * 0.2f) * 15.0f;
    if (onGround) tTilt = 0.0f;
    bob  += (tBob  - bob)  * 0.4f;
    tilt += (tTilt - tilt) * 0.8f;
    if (onMount) bob = 0.0f;

    xCloakO = xCloak; yCloakO = yCloak; zCloakO = zCloak;
    {
        float xca = x - xCloak, yca = y - yCloak, zca = z - zCloak;
        const float m = 10.0f;
        if (xca > m || xca < -m) xCloakO = xCloak = x;
        if (zca > m || zca < -m) zCloakO = zCloak = z;
        if (yca > m || yca < -m) yCloakO = yCloak = y;
        xCloak += xca * 0.25f;
        zCloak += zca * 0.25f;
        yCloak += yca * 0.25f;
    }

    xBobO = xBob; yBobO = yBob;
    xBob += (xRot - xBob) * 0.5f;
    yBob += (yRot - yBob) * 0.5f;

    itemHandTick();

    if (onGround) {
        int fx = (int)floorf(x);
        int fy = (int)floorf(y - PLAYER_EYE - 0.2f);
        int fz = (int)floorf(z);

        unsigned char under = worldBlock(&g_world, fx, fy, fz);
        if (under == BLOCK_ORE_REDSTONE || under == BLOCK_ORE_REDSTONE_LIT)
            redstoneOreInteract(&g_world, fx, fy, fz);
    }

    if (isAlive() && !hasEffect(MobEffect::WATER_BREATHING) &&
        isWaterId(worldBlock(&g_world, (int)floorf(x), (int)floorf(y), (int)floorf(z)))) {
        airSupply = decreaseAirSupply(airSupply);
        if (airSupply == -20) {
            airSupply = 0;
            for (int i = 0; i < 8 && canCreateParticles(); i++) {
                float ox = (float)rand() / RAND_MAX - (float)rand() / RAND_MAX;
                float oy = (float)rand() / RAND_MAX - (float)rand() / RAND_MAX;
                float oz = (float)rand() / RAND_MAX - (float)rand() / RAND_MAX;
                particlesBubble(x + ox, y + oy, z + oz, xd, yd, zd);
            }
            hurt(DamageSource::drown, 2);
        }
        clearFire();
    } else {
        airSupply = 300;
    }

    if (takeXpDelay > 0) takeXpDelay--;
    if (health > 0) {
        static EntityList touching;
        level->getEntities(this, bb.grow(1, 0, 1), touching);
        for (size_t i = 0; i < touching.size(); i++)
            if (!touching[i]->removed) touching[i]->playerTouch(this);
    }

    if (isUsingItem()) {
        ItemInstance* sel = inventory->getSelected();
        if (sel && item.matches(sel)) {
            --useItemDuration;

            if (useItemDuration <= 25 && (useItemDuration & 3) == 0)
                spawnEatParticles(sel, 5);
            if (useItemDuration == 0) completeUsingItem();
        } else {
            stopUsingItem();
        }
    }
}

void LocalPlayer::move(float xa, float ya, float za) {

    if (autoJumpTime > 0) autoJumpTime--;

    const float prevX = x, prevZ = z;
    Entity::move(xa, ya, za);

    extern int g_autoJump;

    if (autoJumpTime > 0 || !g_autoJump || sneaking || flying || !onGround || riding) return;

    if ((int)floorf(prevX * 2.0f) == (int)floorf(x * 2.0f) &&
        (int)floorf(prevZ * 2.0f) == (int)floorf(z * 2.0f)) return;

    const float dist = sqrtf(xa * xa + za * za);
    if (dist < 0.0001f) return;
    const float px = x + xa / dist, pz = z + za / dist;
    const int ax = (int)floorf(px);
    const int az = (int)floorf(pz);

    const float eye = bb.y0 + heightOffset;
    const int stepY = (int)floorf(eye - 1.0f);
    const unsigned char step = worldBlock(&g_world, ax, stepY, az);
    const unsigned char stepData = worldData(&g_world, ax, stepY, az);

    if (!isSolidPhys(step)) return;
    if (isSolidPhys(worldBlock(&g_world, ax, (int)floorf(eye), az)) ||
        isSolidPhys(worldBlock(&g_world, ax, (int)floorf(eye + 1.0f), az))) return;
    if (!autoJumpable(step, stepData)) return;

    const float halfW = bbWidth * 0.5f;
    BlockAABB cb[TILE_MAX_BOXES];
    const int nBox = Tile::tiles[step]->getAABB(&g_world, ax, stepY, az, cb);
    bool inTheWay = false;
    float top = -1e9f;
    for (int i = 0; i < nBox; i++)
        if (px >= cb[i].x0 - halfW && px <= cb[i].x1 + halfW &&
            pz >= cb[i].z0 - halfW && pz <= cb[i].z1 + halfW) {
            inTheWay = true;
            if (cb[i].y1 > top) top = cb[i].y1;
        }
    if (!inTheWay) return;

    if (top - bb.y0 <= footSize) return;

    autoJumpTime = 1;
}

void LocalPlayer::doWaterSplashEffect() {
    Entity::doWaterSplashEffect();

    float surf = floorf(bb.y0) + 1.0f;
    int n = 1 + (int)(bbWidth * 20.0f);
    for (int i = 0; i < n; i++) {
        float xo = (sharedRandom.nextFloat() * 2.0f - 1.0f) * bbWidth;
        float zo = (sharedRandom.nextFloat() * 2.0f - 1.0f) * bbWidth;
        particlesSplash(x + xo, surf, z + zo, xd, 0.0f, zd);
    }
}

#include "world/entity/item_entity.h"
#include "util/mth.h"
#include "client/gui/game_hints.h"

void LocalPlayer::die(const DamageSource& source) {

    stopSleepInBed(true, false);

    stopUsingItem();

    auto dropOnDeath = [this](const ItemInstance& it) { drop(new ItemInstance(it), true); };

    if (!inventory->isCreative() && !gameRule(RULE_KEEP_INVENTORY)) {

        for (int i = inventory->firstGridSlot(); i < inventory->getContainerSize(); ++i) {
            ItemInstance* it = inventory->getItem(i);
            if (it && !it->isNull()) dropOnDeath(*it);
            inventory->clearSlot(i);
        }

        for (int i = 0; i < NUM_ARMOR; ++i) {
            ItemInstance* it = getArmor(i);
            if (!it) continue;
            dropOnDeath(*it);
            setArmor(i, nullptr);
        }
    }

    yd = 0.1f;
    xd = -cosf((hurtDir + yRot) * Mth::PI / 180.0f) * 0.1f;
    zd = -sinf((hurtDir + yRot) * Mth::PI / 180.0f) * 0.1f;
    Mob::die(source);
}

void LocalPlayer::checkInTile(float px, float py, float pz) {
    int xt = Mth::floor(px), yt = Mth::floor(py), zt = Mth::floor(pz);

    if (!level->hasChunksAt(xt - 1, yt, zt - 1, xt + 1, yt + 1, zt + 1)) return;
    float xf = px - xt, zf = pz - zt;
    if (!level->isSolidBlockingTile(xt, yt, zt) && !level->isSolidBlockingTile(xt, yt + 1, zt)) return;
    bool west  = !level->isSolidBlockingTile(xt - 1, yt, zt) && !level->isSolidBlockingTile(xt - 1, yt + 1, zt);
    bool east  = !level->isSolidBlockingTile(xt + 1, yt, zt) && !level->isSolidBlockingTile(xt + 1, yt + 1, zt);
    bool north = !level->isSolidBlockingTile(xt, yt, zt - 1) && !level->isSolidBlockingTile(xt, yt + 1, zt - 1);
    bool south = !level->isSolidBlockingTile(xt, yt, zt + 1) && !level->isSolidBlockingTile(xt, yt + 1, zt + 1);
    int dir = -1;
    float closest = 9999.0f;
    if (west  && xf < closest)        { closest = xf;        dir = 0; }
    if (east  && 1 - xf < closest)    { closest = 1 - xf;    dir = 1; }
    if (north && zf < closest)        { closest = zf;        dir = 4; }
    if (south && 1 - zf < closest)    { closest = 1 - zf;    dir = 5; }
    const float speed = 0.1f;
    if (dir == 0) xd = -speed;
    if (dir == 1) xd = +speed;
    if (dir == 4) zd = -speed;
    if (dir == 5) zd = +speed;
}

void LocalPlayer::onEffectAdded(MobEffectInstance& e)   { Player::onEffectAdded(e);   hintsOnEffectChanged(e.id, false); }
void LocalPlayer::onEffectUpdated(MobEffectInstance& e) { Player::onEffectUpdated(e); hintsOnEffectChanged(e.id, false); }
void LocalPlayer::onEffectRemoved(MobEffectInstance& e) { Player::onEffectRemoved(e); hintsOnEffectChanged(e.id, true); }

void LocalPlayer::sprintDust(float xd, float zd) {
    int xt = Mth::floor(x);
    int yt = Mth::floor(bb.y0 - 0.2f);
    int zt = Mth::floor(z);
    int t = level->getTile(xt, yt, zt);
    int d = level->getData(xt, yt, zt);
    if (t > 0) {
        particlesTileCrack(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth, bb.y0 + 0.1f,
                           z + (sharedRandom.nextFloat() - 0.5f) * bbWidth,
                           (unsigned char)t, (unsigned char)d, -xd * 4, 1.5f, -zd * 4);
    }
}
