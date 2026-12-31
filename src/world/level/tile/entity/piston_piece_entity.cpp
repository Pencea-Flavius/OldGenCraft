#include "world/level/tile/entity/piston_piece_entity.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/direction.h"
#include "world/entity/entity.h"
#include "world/entity/local_player.h"
#include "nbt/compound_tag.h"

void pistonLandedBlock(int x, int y, int z, int id, int data);

bool pistonMovingAABB(World* w, int x, int y, int z, int tile, float progress, int facing, AABB* out);

static const int STEP_X[6] = { 0, 0, 0, 0, -1, 1 }, STEP_Y[6] = { -1, 1, 0, 0, 0, 0 }, STEP_Z[6] = { 0, 0, -1, 1, 0, 0 };

PistonPieceEntity::PistonPieceEntity()
    : TileEntity(TE_PISTON), id(0), data(0), facing(0), extending(false), sourcePiston(false),
      progress(0), progressO(0) { rendererId = TR_PISTON_RENDERER; }

PistonPieceEntity::PistonPieceEntity(int id, int data, int facing, bool extending, bool isSourcePiston)
    : TileEntity(TE_PISTON), id(id), data(data), facing(facing), extending(extending),
      sourcePiston(isSourcePiston), progress(0), progressO(0) { rendererId = TR_PISTON_RENDERER; }

float PistonPieceEntity::getXOff(float a) const {
    return extending ? (getProgress(a) - 1.0f) * STEP_X[facing] : (1.0f - getProgress(a)) * STEP_X[facing];
}
float PistonPieceEntity::getYOff(float a) const {
    return extending ? (getProgress(a) - 1.0f) * STEP_Y[facing] : (1.0f - getProgress(a)) * STEP_Y[facing];
}
float PistonPieceEntity::getZOff(float a) const {
    return extending ? (getProgress(a) - 1.0f) * STEP_Z[facing] : (1.0f - getProgress(a)) * STEP_Z[facing];
}

void PistonPieceEntity::moveCollidedEntities(float p, float amount) {
    if (extending) p = 1.0f - p;
    else           p = p - 1.0f;
    AABB box;
    if (!pistonMovingAABB(level->w, x, y, z, id, p, facing, &box)) return;
    static EntityList entities;
    level->getEntities(0, box, entities);

    for (int i = 0; i < level->playerCount; i++) {
        Entity* pl = (Entity*)level->players[i];
        if (!pl->removed && pl->bb.intersects(box)) entities.push_back(pl);
    }
    std::vector<Entity*> collisionHolder(entities.begin(), entities.end());
    for (size_t i = 0; i < collisionHolder.size(); i++)
        collisionHolder[i]->move(amount * STEP_X[facing], amount * STEP_Y[facing], amount * STEP_Z[facing]);
}

static void putBack(PistonPieceEntity* pe) {
    Level* lvl = pe->level;
    const int px = pe->x, py = pe->y, pz = pe->z, pid = pe->getId(), pdata = pe->getData();
    pe->setRemoved();
    lvl->removeTileEntity(px, py, pz);
    if (worldBlock(lvl->w, px, py, pz) == BLOCK_PISTON_MOVING)
        worldSetTileUpdate(lvl->w, px, py, pz, (unsigned char)pid, (unsigned char)pdata);

    worldRebuildRegionNow(lvl->w, px, py, pz, px, py, pz, false);

    const int now = worldBlock(lvl->w, px, py, pz);
    if (now != 0 && now != BLOCK_PISTON_MOVING) pistonLandedBlock(px, py, pz, now, worldData(lvl->w, px, py, pz));
}

void PistonPieceEntity::finalTick() {
    if (progressO < 1 && level) {
        progressO = progress = 1;
        putBack(this);
    }
}

void PistonPieceEntity::tick() {
    progressO = progress;
    if (progressO >= 1) {
        moveCollidedEntities(1, 4 / 16.f);
        putBack(this);
        return;
    }
    progress += .5f;
    if (progress >= 1) progress = 1;
    if (extending) moveCollidedEntities(progress, (progress - progressO) + 1.0f / 16.0f);
}

bool PistonPieceEntity::save(CompoundTag* tag) {
    if (!super::save(tag)) return false;
    tag->putInt("blockId", id);
    tag->putInt("blockData", data);
    tag->putInt("facing", facing);
    tag->putFloat("progress", progressO);
    tag->putBoolean("extending", extending);
    return true;
}

void PistonPieceEntity::load(CompoundTag* tag) {
    super::load(tag);
    id = tag->getInt("blockId");
    data = tag->getInt("blockData");
    facing = tag->getInt("facing");
    progressO = progress = tag->getFloat("progress");
    extending = tag->getBoolean("extending");
}
