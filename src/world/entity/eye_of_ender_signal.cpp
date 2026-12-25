#include "world/entity/eye_of_ender_signal.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/item_entity.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "client/renderer/particle.h"
#include "client/gui/hud.h"
#include <math.h>

static const float PI = 3.14159265358979f;

EyeOfEnderSignal::EyeOfEnderSignal(Level* level)
    : Entity(level), tx(0), ty(0), tz(0), life(0), surviveAfterDeath(false) {
    entityRendererId = ER_SNOWBALL_RENDERER;
    setSize(0.25f, 0.25f);
}

EyeOfEnderSignal::EyeOfEnderSignal(Level* level, float x, float y, float z)
    : Entity(level), tx(0), ty(0), tz(0), life(0), surviveAfterDeath(false) {
    entityRendererId = ER_SNOWBALL_RENDERER;
    setSize(0.25f, 0.25f);
    setPos(x, y, z);
    heightOffset = 0;
}

int EyeOfEnderSignal::getEntityTypeId() const { return EntityTypes::IdEyeOfEnderSignal; }

bool EyeOfEnderSignal::getSpriteItem(short* id, short* data) const {
    *id = ITEM_EYE_OF_ENDER;
    *data = 0;
    return true;
}

void EyeOfEnderSignal::signalTo(float txIn, int tyIn, float tzIn) {
    const float dx = txIn - x, dz = tzIn - z;
    const float dist = sqrtf(dx * dx + dz * dz);
    if (dist > 12) {
        tx = x + (dx / dist) * 12;
        tz = z + (dz / dist) * 12;
        ty = y + 8;
    } else {
        tx = txIn;
        ty = (float)tyIn;
        tz = tzIn;
    }
    life = 0;
    surviveAfterDeath = sharedRandom.nextInt(5) > 0;
}

void EyeOfEnderSignal::lerpMotion(float xdIn, float ydIn, float zdIn) {
    xd = xdIn; yd = ydIn; zd = zdIn;
    if (xRotO == 0 && yRotO == 0) {
        const float sd = sqrtf(xd * xd + zd * zd);
        yRotO = yRot = atan2f(xd, zd) * 180 / PI;
        xRotO = xRot = atan2f(yd, sd) * 180 / PI;
    }
}

void EyeOfEnderSignal::tick() {
    xOld = x; yOld = y; zOld = z;
    super::tick();

    x += xd;
    y += yd;
    z += zd;

    const float sd = sqrtf(xd * xd + zd * zd);
    yRot = atan2f(xd, zd) * 180 / PI;
    xRot = atan2f(yd, sd) * 180 / PI;
    while (xRot - xRotO < -180) xRotO -= 360;
    while (xRot - xRotO >= 180) xRotO += 360;
    while (yRot - yRotO < -180) yRotO -= 360;
    while (yRot - yRotO >= 180) yRotO += 360;
    xRot = xRotO + (xRot - xRotO) * 0.2f;
    yRot = yRotO + (yRot - yRotO) * 0.2f;

    {
        const float dx = tx - x, dz = tz - z;
        const float tdist = sqrtf(dx * dx + dz * dz);
        const float angle = atan2f(dz, dx);
        float tspeed = sd + (tdist - sd) * .0025f;
        if (tdist < 1) {
            tspeed *= .8f;
            yd *= .8f;
        }
        xd = cosf(angle) * tspeed;
        zd = sinf(angle) * tspeed;
        if (y < ty) yd = yd + (1 - yd) * .015f;
        else        yd = yd + (-1 - yd) * .015f;
    }

    const float s = 1 / 4.0f;
    if (isInWater()) {
        for (int i = 0; i < 4; i++) particlesBubble(x - xd * s, y - yd * s, z - zd * s, xd, yd, zd);
    } else {
        particlesEnder(x - xd * s + (float)sharedRandom.nextDouble() * .6f - .3f, y - yd * s - .5f,
                       z - zd * s + (float)sharedRandom.nextDouble() * .6f - .3f, xd, yd, zd);
    }

    setPos(x, y, z);
    life++;
    if (life > TicksPerSecond * 4) {
        remove();
        if (surviveAfterDeath) {
            level->addEntity(new ItemEntity(level, x, y, z, ItemInstance(ITEM_EYE_OF_ENDER, 1, 0)));
        } else {

            eyeOfEnderDeathParticles((int)floorf(x + 0.5f), (int)floorf(y + 0.5f), (int)floorf(z + 0.5f));
        }
    }
}

void eyeOfEnderDeathParticles(int x, int y, int z) {
    const float xp = x + 0.5f, yp = (float)y, zp = z + 0.5f;
    const int icon = itemFlatIcon(ITEM_EYE_OF_ENDER, 0);
    for (int i = 0; i < 8; i++)
        particlesBreakingItem(xp, yp, zp, icon, Entity::sharedRandom.nextGaussian() * 0.15f,
                              (float)Entity::sharedRandom.nextDouble() * 0.2f,
                              Entity::sharedRandom.nextGaussian() * .15f);
    for (float a = 0; a < PI * 2.0f; a += PI * 0.05f) {
        particlesEnder(xp + cosf(a) * 5, yp - .4f, zp + sinf(a) * 5, cosf(a) * -5, 0, sinf(a) * -5);
        particlesEnder(xp + cosf(a) * 5, yp - .4f, zp + sinf(a) * 5, cosf(a) * -7, 0, sinf(a) * -7);
    }
}
