
#include "world/entity/falling_tile.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include <cmath>
#include "world/level/tile/heavy_tile.h"
#include "world/level/tile/material.h"
#include "world/entity/local_player.h"

int FallingTile::liveCount = 0;

FallingTile::FallingTile(Level* level)
    : super(level), tile(0), data(0), time(0), dropItem(true), cancelDrop(false), hurtEntities(false),
      fallDamageMax(40), fallDamageAmount(2) {
    init();
}

FallingTile::~FallingTile() { --liveCount; }

FallingTile::FallingTile(Level* level, float px, float py, float pz, int tile, int data)
    : super(level), tile(tile), data(data), time(0), dropItem(true), cancelDrop(false), hurtEntities(false),
      fallDamageMax(40), fallDamageAmount(2) {
    init();
    setPos(px, py, pz);
    xo = xOld = px;
    yo = yOld = py;
    zo = zOld = pz;
}

void FallingTile::init() {
    ++liveCount;
    entityRendererId = ER_FALLINGTILE_RENDERER;
    time = 0;
    blocksBuilding = true;
    setSize(0.98f, 0.98f);
    heightOffset = bbHeight / 2.0f;
    makeStepSound = false;
    xd = yd = zd = 0.0f;
}

static bool inSight(Level* level, float x, float y, float z) {
    const Entity* p = level->nearestPlayer(x, y, z);
    return p && (p->x - x) * (p->x - x) + (p->y - y) * (p->y - y) + (p->z - z) * (p->z - z) < 16 * 16;
}

void FallingTile::tick() {
    if (tile == 0) { remove(); return; }

    xOld = x; yOld = y; zOld = z;
    xo = x; yo = y; zo = z;
    time++;

    yd -= 0.04f;
    move(xd, yd, zd);
    xd *= 0.98f;
    yd *= 0.98f;
    zd *= 0.98f;

    int xt = Mth::floor(x);
    int yt = Mth::floor(y);
    int zt = Mth::floor(z);

    if (time == 1) {

        if (worldBlock(level->w, xt, yt, zt) == tile) {
            worldSetBlockAndData(level->w, xt, yt, zt, BLOCK_AIR, 0);
            worldNotifyNeighborsChanged(level->w, xt, yt, zt);

            if (inSight(level, x, y, z)) worldRebuildRegionNow(level->w, xt, yt, zt, xt, yt, zt, true);
        } else {
            remove();
            return;
        }
    }

    if (onGround) {
        xd *= 0.7f;
        zd *= 0.7f;
        yd *= -0.5f;
        remove();

        if (!cancelDrop && landingMayPlace(xt, yt, zt) && !HeavyTile::isFree(level->w, xt, yt - 1, zt)) {
            worldSetBlockAndData(level->w, xt, yt, zt, (unsigned char)tile, (unsigned char)data);
            worldNotifyNeighborsChanged(level->w, xt, yt, zt);
            if (inSight(level, x, y, z)) worldRebuildRegionNow(level->w, xt, yt, zt, xt, yt, zt, true);
            if (HeavyTile* hv = Tile::tiles[tile]->asHeavyTile()) hv->onLand(level->w, xt, yt, zt, data);
        } else if (dropItem && !cancelDrop) {
            spawnAtLocation(ItemInstance((short)tile, 1, (short)Tile::tiles[tile]->getResource(data).aux), 0);
        }
    } else if ((time > 20 * 5 && (yt < 1 || yt >= WORLD_H)) || time > 20 * 30) {
        if (dropItem) spawnAtLocation(tile, 1);
        remove();
    }
}

bool FallingTile::landingMayPlace(int x, int y, int z) {
    unsigned char target = worldBlock(level->w, x, y, z);
    bool free = target == BLOCK_AIR || target == BLOCK_FIRE || isLiquidId(target) || isReplaceable(target);
    if (!free && tile == BLOCK_ANVIL && &materialOf(target) == &Material::decoration) return true;
    return free && Tile::tiles[tile]->mayPlace(level->w, x, y, z, 1);
}

void FallingTile::causeFallDamage(float distance) {
    if (!hurtEntities) return;
    int dmg = (int)ceilf(distance - 1);
    if (dmg <= 0) return;
    static EntityList entities;
    level->getEntities(this, bb, entities);
    for (int i = 0; i < level->playerCount; i++)
        if (level->players[i]->bb.intersects(bb)) entities.push_back((Entity*)level->players[i]);
    const DamageSource& source = tile == BLOCK_ANVIL ? DamageSource::anvil : DamageSource::fallingBlock;
    int hurt = Mth::floor(dmg * fallDamageAmount);
    if (hurt > fallDamageMax) hurt = fallDamageMax;
    for (size_t i = 0; i < entities.size(); i++) entities[i]->hurt(source, hurt);
    if (tile == BLOCK_ANVIL && sharedRandom.nextFloat() < 0.05f + (dmg * 0.05f)) {
        int damage = data >> 2;
        int dir = data & 3;
        if (++damage > 2) cancelDrop = true;
        else data = dir | (damage << 2);
    }
}

int FallingTile::getEntityTypeId() const { return EntityTypes::IdFallingTile; }

void FallingTile::addAdditonalSaveData(CompoundTag* tag) {
    tag->putByte("Tile", (char)tile);
    tag->putByte("Data", (char)data);
    tag->putByte("Time", (char)time);
    tag->putBoolean("DropItem", dropItem);
    tag->putBoolean("HurtEntities", hurtEntities);
    tag->putFloat("FallHurtAmount", fallDamageAmount);
    tag->putInt("FallHurtMax", fallDamageMax);
}

void FallingTile::readAdditionalSaveData(CompoundTag* tag) {
    tile = (unsigned char)tag->getByte("Tile");
    data = (unsigned char)tag->getByte("Data");
    time = (unsigned char)tag->getByte("Time");
    if (tag->contains("HurtEntities")) {
        hurtEntities = tag->getBoolean("HurtEntities");
        fallDamageAmount = tag->getFloat("FallHurtAmount");
        fallDamageMax = tag->getInt("FallHurtMax");
    } else if (tile == BLOCK_ANVIL) {
        hurtEntities = true;
    }
    if (tag->contains("DropItem")) dropItem = tag->getBoolean("DropItem");
    if (tile == 0) tile = BLOCK_SAND;
}
