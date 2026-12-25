#include "world/level/tile/entity/enchantment_table_entity.h"
#include "world/level/level.h"
#include "world/entity/entity.h"
#include "util/mth.h"
#include <cmath>

EnchantmentTableEntity::EnchantmentTableEntity()
    : TileEntity(TE_ENCHANTMENT_TABLE), time(0), flip(0), oFlip(0), flipT(0), flipA(0),
      open(0), oOpen(0), rot(0), oRot(0), tRot(0) {
    rendererId = TR_ENCHANTMENT_TABLE_RENDERER;
}

void EnchantmentTableEntity::tick() {
    oOpen = open;
    oRot = rot;
    Entity* player = level->getNearestPlayer(x + 0.5f, y + 0.5f, z + 0.5f, 3);
    if (player) {
        float xd = player->x - (x + 0.5f);
        float zd = player->z - (z + 0.5f);
        tRot = atan2f(zd, xd);
        open += 0.1f;
        if (open < 0.5f || random.nextInt(40) == 0) {
            float old = flipT;
            do {
                flipT += random.nextInt(4) - random.nextInt(4);
            } while (old == flipT);
        }
    } else {
        tRot += 0.02f;
        open -= 0.1f;
    }
    const float PI = Mth::PI;
    while (rot >= PI) rot -= PI * 2;
    while (rot < -PI) rot += PI * 2;
    while (tRot >= PI) tRot -= PI * 2;
    while (tRot < -PI) tRot += PI * 2;
    float rotDir = tRot - rot;
    while (rotDir >= PI) rotDir -= PI * 2;
    while (rotDir < -PI) rotDir += PI * 2;
    rot += rotDir * 0.4f;
    if (open < 0) open = 0;
    if (open > 1) open = 1;
    time++;
    oFlip = flip;
    float diff = (flipT - flip) * 0.4f;
    const float max = 0.2f;
    if (diff < -max) diff = -max;
    if (diff > +max) diff = +max;
    flipA += (diff - flipA) * 0.9f;
    flip = flip + flipA;
}
