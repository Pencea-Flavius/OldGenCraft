
#include "world/entity/flying_mob.h"
#include "world/level/world.h"
#include "world/level/tile/tile.h"
#include "util/mth.h"

extern World g_world;

static float groundFriction(FlyingMob* m) {
    float friction = 0.6f * 0.91f;
    int t = worldBlock(&g_world, Mth::floor(m->x), Mth::floor(m->bb.y0) - 1, Mth::floor(m->z));
    if (t > 0) friction = Tile::tiles[t]->slipperiness * 0.91f;
    return friction;
}

void FlyingMob::travel(float xa, float ya) {
    if (isInWater()) {
        moveRelative(xa, ya, 0.02f);
        move(xd, yd, zd);
        xd *= 0.80f;
        yd *= 0.80f;
        zd *= 0.80f;
    } else if (isInLava()) {
        moveRelative(xa, ya, 0.02f);
        move(xd, yd, zd);
        xd *= 0.50f;
        yd *= 0.50f;
        zd *= 0.50f;
    } else {
        float friction = onGround ? groundFriction(this) : 0.91f;
        float friction2 = (0.6f * 0.6f * 0.91f * 0.91f * 0.6f * 0.91f) / (friction * friction * friction);
        moveRelative(xa, ya, (onGround ? 0.1f * friction2 : 0.02f));

        friction = onGround ? groundFriction(this) : 0.91f;
        move(xd, yd, zd);

        xd *= friction;
        yd *= friction;
        zd *= friction;
    }
}
