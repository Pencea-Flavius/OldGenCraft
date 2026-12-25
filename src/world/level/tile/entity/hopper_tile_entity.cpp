#include "world/level/tile/entity/hopper_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/entity/brewing_stand_tile_entity.h"
#include "world/entity/entity_types.h"
#include "world/entity/item_entity.h"
#include "world/entity/minecart.h"
#include "world/item/bucket_item.h"
#include "world/item/item.h"
#include "world/level/chunk/chunk.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"

int HopperTileEntity::count = 0;

static const int STEP_X[6] = { 0, 0, 0, 0, -1, 1 }, STEP_Y[6] = { -1, 1, 0, 0, 0, 0 }, STEP_Z[6] = { 0, 0, -1, 1, 0, 0 };
static const int OPPOSITE[6] = { 1, 0, 3, 2, 5, 4 };

namespace hopper {

Container* containerOf(TileEntity* te) {
    if (!te) return 0;
    switch (te->type) {
        case TE_CHEST:         return (ChestTileEntity*)te;
        case TE_FURNACE:       return (FurnaceTileEntity*)te;
        case TE_BREWING_STAND: return (BrewingStandTileEntity*)te;
        case TE_TRAP: case TE_DROPPER: case TE_HOPPER: return (DispenserTileEntity*)te;
    }
    return 0;
}

Container* openContainerOf(TileEntity* te) {
    if (te && te->type == TE_CHEST && !((ChestTileEntity*)te)->canOpen()) return 0;
    return containerOf(te);
}

bool canInsert(TileEntity* te, int slot, const ItemInstance& item, int side) {
    if (!te) return true;
    if (te->type == TE_FURNACE) {
        if (slot == FurnaceTileEntity::SLOT_RESULT) return false;
        if (slot == FurnaceTileEntity::SLOT_FUEL)   return side != 1 && FurnaceTileEntity::isFuel(item);
        return side == 1;
    }
    if (te->type == TE_BREWING_STAND) {
        if (slot == BrewingStandTileEntity::INGREDIENT_SLOT)
            return side == 1 && item.getItem() && item.getItem()->hasPotionBrewingFormula();
        return side != 1 && (item.id == ITEM_POTION || item.id == ITEM_GLASS_BOTTLE);
    }
    return true;
}

bool canExtract(TileEntity* te, int slot, const ItemInstance& item, int side) {
    if (!te) return true;
    if (te->type == TE_FURNACE) {
        if (side != 0) return side == 1 ? slot == FurnaceTileEntity::SLOT_INGREDIENT : slot == FurnaceTileEntity::SLOT_FUEL;
        if (slot == FurnaceTileEntity::SLOT_FUEL) return item.id == ITEM_BUCKET && item.data == BUCKET_EMPTY;
        return slot == FurnaceTileEntity::SLOT_RESULT;
    }
    if (te->type == TE_BREWING_STAND) return (slot == BrewingStandTileEntity::INGREDIENT_SLOT) == (side == 1);
    return true;
}

bool insert(Container* c, TileEntity* te, ItemInstance& item, int side) {
    bool moved = false;
    const int n = c->getContainerSize();
    int limit = item.getMaxStackSize();
    if (limit > c->getMaxStackSize()) limit = c->getMaxStackSize();
    for (int i = 0; i < n && item.count > 0; i++) {
        if (!canInsert(te, i, item, side)) continue;
        ItemInstance* there = c->getItem(i);
        if (!there || there->isNull()) {
            ItemInstance put = item;
            if (put.count > limit) put.count = (short)limit;
            item.count -= put.count;
            c->setItem(i, &put);
            moved = true;
        } else if (there->count < limit && there->matches(&item)) {
            int room = limit - there->count;
            if (room > item.count) room = item.count;
            there->count += room;
            item.count -= room;
            c->setChanged();
            moved = true;
        }
    }
    if (moved && te && te->type == TE_HOPPER) ((HopperTileEntity*)te)->cooldown = HopperTileEntity::MOVE_ITEM_SPEED;
    return moved;
}

bool pullOne(Container* from, TileEntity* fromTe, Container* to, TileEntity* toTe) {
    const int n = from->getContainerSize();

    const bool backwards = fromTe && fromTe->type == TE_FURNACE;
    for (int k = 0; k < n; k++) {
        const int i = backwards ? n - 1 - k : k;
        ItemInstance* it = from->getItem(i);
        if (!it || it->isNull() || !canExtract(fromTe, i, *it, 0)) continue;
        ItemInstance one = *it;
        one.count = 1;
        if (!insert(to, toTe, one, -1)) continue;
        from->removeItem(i, 1);
        return true;
    }
    return false;
}

int signalOf(Container* c) {
    if (!c) return 0;
    const int n = c->getContainerSize();
    int used = 0;
    float fill = 0;
    for (int i = 0; i < n; i++) {
        ItemInstance* it = c->getItem(i);
        if (!it || it->isNull()) continue;
        int limit = it->getMaxStackSize();
        if (limit > c->getMaxStackSize()) limit = c->getMaxStackSize();
        fill += (float)it->count / (float)limit;
        used++;
    }
    return Mth::floor(fill / (float)n * 14.0f) + (used > 0 ? 1 : 0);
}

static HopperTileEntity* at(int x, int y, int z) {
    if (g_level.getTile(x, y, z) != BLOCK_HOPPER) return 0;
    TileEntity* te = g_level.findTileEntity(x, y, z);
    return te && te->type == TE_HOPPER ? (HopperTileEntity*)te : 0;
}

unsigned int itemMoves = 0, cartMoves = 0;

Minecart* cartAt(Level* level, int x, int y, int z, const Entity* except) {
    static EntityList carts;
    level->getEntitiesOfType(EntityTypes::IdMinecart, AABB((float)x, (float)y, (float)z, x + 1.0f, y + 1.0f, z + 1.0f), carts);
    Minecart* found = 0;
    int odds = 1;
    for (size_t i = 0; i < carts.size(); i++) {
        Minecart* m = (Minecart*)carts[i];
        if (m->removed || !m->isContainer() || m == except) continue;
        if (Entity::sharedRandom.nextInt(odds++) == 0) found = m;
    }
    return found;
}

bool takeDrop(Level* level, const AABB& box, Container* to, TileEntity* toTe, bool* seen) {
    static EntityList drops;
    level->getEntitiesOfType(EntityTypes::IdItemEntity, box, drops);
    for (size_t i = 0; i < drops.size(); i++) {
        ItemEntity* e = (ItemEntity*)drops[i];
        if (e->removed) continue;
        if (seen) *seen = true;
        if (!insert(to, toTe, e->item, -1)) continue;
        if (e->item.count <= 0) e->remove();
        return true;
    }
    return false;
}

struct Cells { int x0, y0, z0, x1, y1, z1; };

static bool moved(const AABB& bb, unsigned int& key, Cells& c) {
    c.x0 = Mth::floor(bb.x0); c.x1 = Mth::floor(bb.x1);
    c.y0 = Mth::floor(bb.y0); c.y1 = Mth::floor(bb.y1);
    c.z0 = Mth::floor(bb.z0); c.z1 = Mth::floor(bb.z1);
    unsigned int k = (unsigned)(c.x0 & 0x7FF) | (unsigned)(c.z0 & 0x7FF) << 11 | (unsigned)(c.y0 & 0xFF) << 22;
    k = k * 8 + (unsigned)((c.x1 != c.x0) | (c.z1 != c.z0) << 1) + 1 + (k >> 29) * 0x9E3779B1u;
    if (!k) k = 1;
    if (k == key) return false;
    key = k;
    return true;
}

void announceItem(const AABB& bb, unsigned int& key) {
    Cells c;
    if (!HopperTileEntity::count) { key = 0; return; }
    if (!moved(bb, key, c)) return;
    itemMoves++;
    for (int x = c.x0; x <= c.x1; x++)
        for (int z = c.z0; z <= c.z1; z++)
            for (int y = c.y0 - 1; y <= c.y0; y++)
                if (HopperTileEntity* h = at(x, y, z)) h->itemsAbove = h->poked = true;
}

void announceCart(const AABB& bb, unsigned int& key) {
    Cells c;
    if (!HopperTileEntity::count) { key = 0; return; }
    if (!moved(bb, key, c)) return;
    cartMoves++;
    for (int x = c.x0; x <= c.x1; x++)
        for (int z = c.z0; z <= c.z1; z++)
            for (int y = c.y0; y <= c.y1; y++)
                for (int f = 0; f < 6; f++)
                    if (HopperTileEntity* h = at(x + STEP_X[f], y + STEP_Y[f], z + STEP_Z[f])) h->cartNear = h->poked = true;
}

}

HopperTileEntity::HopperTileEntity()
    : super(TE_HOPPER, HOPPER_SIZE), cooldown(0), itemsAbove(true), cartNear(true), poked(false),
      dst(0), src(0), epoch(0), knownFacing(-1), failed(false), ownMod(0), dstMod(0), srcMod(0) { count++; }
HopperTileEntity::~HopperTileEntity() { count--; }

void HopperTileEntity::refreshNeighbours(int facing) {

    dst = level->findTileEntity(x + STEP_X[facing], y + STEP_Y[facing], z + STEP_Z[facing]);
    src = level->findTileEntity(x, y + 1, z);
    if (!hopper::containerOf(dst)) dst = 0;
    if (!hopper::containerOf(src)) src = 0;
    epoch = containerEpoch;
    knownFacing = facing;
    failed = false;
}

void HopperTileEntity::tick() {
    if (cooldown > 0 && --cooldown > 0) return;
    if (failed && !poked && epoch == containerEpoch && modCount == ownMod &&
        (!dst || dst->modCount == dstMod) && (!src || src->modCount == srcMod)) return;
    const int data = getData();
    if (data & 8) return;
    const int facing = (data & 7) > 5 ? 0 : data & 7;
    if (epoch != containerEpoch || facing != knownFacing) refreshNeighbours(facing);
    poked = false;
    if (tryMove()) { cooldown = MOVE_ITEM_SPEED; failed = false; return; }
    failed = true;
    ownMod = modCount;
    dstMod = dst ? dst->modCount : 0;
    srcMod = src ? src->modCount : 0;
}

bool HopperTileEntity::tryMove() {
    const bool out = pushOut(knownFacing);
    return pullIn() || out;
}

bool HopperTileEntity::pushOut(int facing) {
    Container* c = hopper::openContainerOf(dst);
    TileEntity* te = c ? dst : 0;
    if (!c && cartNear) c = hopper::cartAt(level, x + STEP_X[facing], y + STEP_Y[facing], z + STEP_Z[facing], 0);
    if (!c) return false;
    for (int i = 0; i < size; i++) {
        ItemInstance* it = container.getItem(i);
        if (!it || it->isNull()) continue;
        ItemInstance one = *it;
        one.count = 1;
        if (!hopper::insert(c, te, one, OPPOSITE[facing])) continue;
        removeItem(i, 1);
        return true;
    }
    return false;
}

bool HopperTileEntity::pullIn() {
    if (Container* c = hopper::openContainerOf(src)) return hopper::pullOne(c, src, this, this);
    if (cartNear) {
        if (Minecart* m = hopper::cartAt(level, x, y + 1, z, 0)) return hopper::pullOne(m, 0, this, this);

        cartNear = hopper::cartAt(level, x + STEP_X[knownFacing], y + STEP_Y[knownFacing], z + STEP_Z[knownFacing], 0) != 0;
    }
    if (!itemsAbove) return false;

    itemsAbove = false;
    return hopper::takeDrop(level, AABB((float)x, y + 0.625f, (float)z, x + 1.0f, y + 2.0f, z + 1.0f), this, this, &itemsAbove);
}

bool HopperTileEntity::save(CompoundTag* tag) {
    if (!super::save(tag)) return false;
    tag->putInt("TransferCooldown", cooldown);
    return true;
}
void HopperTileEntity::load(CompoundTag* tag) {
    super::load(tag);
    cooldown = tag->getInt("TransferCooldown");
}
