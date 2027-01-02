#include "client/achievements.h"
#include "world/level/tile/entity/beacon_tile_entity.h"
#include "world/level/level.h"
#include "net/net_game.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/effect/mob_effect.h"
#include "world/entity/local_player.h"
#include "world/item/item.h"
#include "nbt/compound_tag.h"

const unsigned char BeaconTileEntity::POWERS[4][2] = {
    { MobEffect::MOVEMENT_SPEED, MobEffect::DIG_SPEED },
    { MobEffect::DAMAGE_RESISTANCE, MobEffect::JUMP },
    { MobEffect::DAMAGE_BOOST, 0 },
    { MobEffect::REGENERATION, 0 },
};

BeaconTileEntity::BeaconTileEntity()
    : TileEntity(TE_BEACON), levels(0), active(false), primary(0), secondary(0), grown(0), grownAt(0) {
    rendererId = TR_BEACON_RENDERER;
}

void BeaconTileEntity::tick() {
    if (level->w->time % 80 != 0) return;
    const int before = levels;

    const World* w = level->w;
    if (worldReady(w, x - 4, z - 4) && worldReady(w, x + 4, z - 4) && worldReady(w, x - 4, z + 4) && worldReady(w, x + 4, z + 4))
        updateShape();
    else active = levels > 0;
    if (g_netHost && levels != before) netTileChanged(x, y, z);
    applyEffects();

    if (Player* p = (Player*)level->nearestPlayer(x, y, z))
        if (levels == 4 && before < 4 && fabsf(p->x - x) <= 10.5f && fabsf(p->z - z) <= 10.5f && p->y >= y - 9 && p->y <= y + 7)
            achievementAwardTo(p, ACH_BEACONATOR);
}

void BeaconTileEntity::updateShape() {
    World* w = level->w;
    levels = 0;
    if (worldCanSeeSky(w, x, y + 1, z))
        for (int n = 1; n <= 4 && y - n >= 0; n++) {
            for (int bx = x - n; bx <= x + n; bx++)
                for (int bz = z - n; bz <= z + n; bz++) {
                    const int id = worldBlock(w, bx, y - n, bz);
                    if (id != BLOCK_EMERALD_BLOCK && id != BLOCK_GOLD_BLOCK && id != BLOCK_DIAMOND_BLOCK &&
                        id != BLOCK_IRON_BLOCK) goto done;
                }
            levels = n;
        }
done:
    active = levels > 0;
}

void BeaconTileEntity::applyEffects() {
    if (!active || primary <= 0) return;
    for (int i = 0; i < level->playerCount; i++) applyEffects(level->players[i]);
}

void BeaconTileEntity::applyEffects(Player* p) {
    if (!p->isAlive()) return;
    const float r = (float)(levels * 10 + 10);
    if (p->bb.x1 <= x - r || p->bb.x0 >= x + 1 + r || p->bb.z1 <= z - r || p->bb.z0 >= z + 1 + r ||
        p->bb.y1 <= y - r) return;
    const bool strong = levels >= 4 && primary == secondary;
    p->addEffect(MobEffectInstance(primary, 180, strong ? 1 : 0, true));
    if (levels >= 4 && !strong && secondary > 0) p->addEffect(MobEffectInstance(secondary, 180, 0, true));
}

void BeaconTileEntity::setPrimary(int effect) {
    primary = 0;
    for (int n = 0; n < levels && n < 3; n++)
        for (int i = 0; i < 2; i++)
            if (effect && POWERS[n][i] == effect) primary = effect;
}

void BeaconTileEntity::setSecondary(int effect) {
    secondary = 0;
    if (levels < 4) return;
    for (int n = 0; n < 4; n++)
        for (int i = 0; i < 2; i++)
            if (effect && POWERS[n][i] == effect) secondary = effect;
}

bool BeaconTileEntity::isPayment(int itemId) {
    return itemId == ITEM_EMERALD || itemId == ITEM_DIAMOND || itemId == ITEM_GOLD_INGOT || itemId == ITEM_IRON_INGOT;
}

float BeaconTileEntity::beam() {
    if (!active) return 0.0f;
    const long now = level->w->time, gone = now - grownAt;
    grownAt = now;
    if (gone > 1) grown = gone >= 40 ? 0.0f : grown - gone / 40.0f;
    if (grown < 0.0f) grown = 0.0f;
    grown += 0.025f;
    if (grown > 1.0f) grown = 1.0f;
    return grown;
}

bool BeaconTileEntity::save(CompoundTag* tag) {
    if (!TileEntity::save(tag)) return false;
    tag->putInt("Primary", primary);
    tag->putInt("Secondary", secondary);
    tag->putInt("Levels", levels);
    return true;
}

void BeaconTileEntity::load(CompoundTag* tag) {
    TileEntity::load(tag);
    primary = tag->getInt("Primary");
    secondary = tag->getInt("Secondary");
    levels = tag->getInt("Levels");
    active = levels > 0;
    if (!MobEffect::get(primary)) primary = 0;
    if (!MobEffect::get(secondary)) secondary = 0;
}
