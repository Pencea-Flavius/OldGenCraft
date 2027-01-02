
#include "net/net_game.h"
#include "client/achievements.h"
#include "world/entity/item_entity.h"
#include "world/level/tile/entity/hopper_tile_entity.h"
#include "world/level/tile/tile.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include "client/player/player_state.h"
#include "world/inventory/inventory.h"
#include "client/gui/game_hints.h"

extern World g_world;

static const int LIFETIME = 5 * 60 * 20;

ItemEntity::ItemEntity(Level* level)
    : super(level), item(), age(0), throwTime(0),
      bobOffs(sharedRandom.nextFloat() * Mth::PI * 2.0f),
      tickCount(0), health(5), lifeTime(LIFETIME) {
    entityRendererId = ER_ITEM_RENDERER;
    setSize(0.25f, 0.25f);
    heightOffset = bbHeight / 2.0f;
    makeStepSound = false;
}

ItemEntity::ItemEntity(Level* level, float x, float y, float z, const ItemInstance& item)
    : super(level), item(item), age(0), throwTime(0),
      bobOffs(sharedRandom.nextFloat() * Mth::PI * 2.0f),
      tickCount(0), health(5), lifeTime(LIFETIME) {
    entityRendererId = ER_ITEM_RENDERER;
    setSize(0.25f, 0.25f);
    heightOffset = bbHeight / 2.0f;
    setPos(x, y, z);
    xOld = xo = this->x; yOld = yo = this->y; zOld = zo = this->z;

    yRot = sharedRandom.nextFloat() * 360.0f;
    xd = sharedRandom.nextFloat() * 0.2f - 0.1f;
    yd = 0.2f;
    zd = sharedRandom.nextFloat() * 0.2f - 0.1f;
    makeStepSound = false;
}

void ItemEntity::tick() {

    xOld = x; yOld = y; zOld = z;

    super::tick();

    if (throwTime > 0) throwTime--;
    xo = x; yo = y; zo = z;
    glide();

    if (!removed) hopper::announceItem(bb, hopperKey);
    if (throwTime == 0) tryPlayerPickup();

    if (throwTime == 0 && !removed && item.isStackable() && (age % 20) == 0)
        tryMergeNearby();

    tickCount++;
    age++;
    if (age >= lifeTime) remove();
}

void ItemEntity::glide() {
    yd -= 0.04f;
    if (!g_netClient && isLavaId(worldBlock(level->w, Mth::floor(x), Mth::floor(y), Mth::floor(z)))) {
        yd = 0.2f;
        xd = (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f;
        zd = (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f;
        level->playSound(this, "random.fizz", 0.4f, 2.0f + sharedRandom.nextFloat() * 0.4f);
    }
    checkInTile(x, y, z);
    move(xd, yd, zd);

    float friction = 0.98f;
    if (onGround) {
        int under = level->getTile((int)floorf(x), (int)floorf(bb.y0) - 1, (int)floorf(z));
        friction = (under <= 0) ? 0.588f
                                : Tile::tiles[under]->slipperiness * 0.98f;
    }
    xd *= friction;
    yd *= 0.98f;
    zd *= friction;
    if (onGround) yd *= -0.5f;
}

void ItemEntity::tryMergeNearby() {

    static EntityList drops;
    g_level.getEntitiesOfType(EntityTypes::IdItemEntity, bb.grow(0.75f, 0.75f, 0.75f), drops);
    for (unsigned int i = 0; i < drops.size(); ++i) {
        Entity* e = drops[i];
        if (e == this) continue;
        ItemEntity* o = (ItemEntity*)e;
        if (o->throwTime > 0) continue;
        if (!o->item.matches(&item)) continue;
        if (o->item.count + item.count > item.getMaxStackSize()) continue;
        float dx = o->x - x, dy = o->y - y, dz = o->z - z;
        if (dx * dx + dy * dy + dz * dz > 0.75f * 0.75f) continue;

        ItemEntity* big   = (o->item.count > item.count) ? o : this;
        ItemEntity* small = (big == this) ? o : this;
        big->item.count += small->item.count;
        if (small->age < big->age) big->age = small->age;
        small->remove();
        return;
    }
}

namespace drops {

struct Waiting { ItemInstance item; float x, y, z; int born; };
#if defined(PLATFORM_PC)
static const int QUEUE = 1024;
#else
static const int QUEUE = 256;
#endif
static Waiting s_q[QUEUE];
static int s_n = 0;
static const int KEEP = 8;

static bool rubble(const ItemInstance& it) {
    if (it.hasTag()) return false;
    switch (it.id) {
        case BLOCK_STONE: case BLOCK_COBBLESTONE: case BLOCK_DIRT: case BLOCK_GRASS: case BLOCK_SAND: case BLOCK_SANDSTONE:
        case BLOCK_GRAVEL: case BLOCK_NETHERRACK: case BLOCK_END_STONE: case ITEM_SEEDS_WHEAT: case ITEM_SNOWBALL: return true;
    }
    return false;
}
static int now() { return (int)g_world.time; }
static float dist2(float ax, float ay, float az, float bx, float by, float bz) {
    return (ax - bx) * (ax - bx) + (ay - by) * (ay - by) + (az - bz) * (az - bz);
}

static void pour(ItemInstance& from, ItemInstance& to) {
    if (!to.isStackable() || !to.matches(&from)) return;
    int n = to.getMaxStackSize() - to.count;
    if (n > from.count) n = from.count;
    if (n > 0) { to.count += n; from.count -= n; }
}
static void removeAt(int i) {
    s_n--;
    if (i != s_n) s_q[i] = s_q[s_n];
    s_q[s_n].item.setNull();
}
static void queue(ItemInstance item, float x, float y, float z, int age) {
    const int born = now() - age;
    for (int i = 0; i < s_n && item.count > 0; i++) {
        if (dist2(s_q[i].x, s_q[i].y, s_q[i].z, x, y, z) > 8.0f * 8.0f) continue;
        const int before = item.count;
        pour(item, s_q[i].item);
        if (item.count != before && born > s_q[i].born) s_q[i].born = born;
    }
    if (item.count <= 0) return;
    if (s_n == QUEUE) {
        int out = -1;
        for (int i = 0; i < s_n; i++)
            if (rubble(s_q[i].item) && (out < 0 || s_q[i].born < s_q[out].born)) out = i;
        if (out < 0 && rubble(item)) return;
        if (out < 0) { out = 0; for (int i = 1; i < s_n; i++) if (s_q[i].born < s_q[out].born) out = i; }
        removeAt(out);
    }
    Waiting& w = s_q[s_n++];
    w.item = item; w.x = x; w.y = y; w.z = z; w.born = born;
}

bool take(ItemEntity* e) {
    const int freeN = Entity::freeDropSlots(), all = Entity::dropPoolSize();
    if (freeN > all / 2) return false;
    static EntityList near;
    g_level.getEntitiesOfType(EntityTypes::IdItemEntity, e->bb.grow(3.0f, 3.0f, 3.0f), near);
    for (size_t i = 0; i < near.size() && e->item.count > 0; i++) {
        ItemEntity* o = (ItemEntity*)near[i];
        if (o == e || o->removed) continue;
        const int before = e->item.count;
        pour(e->item, o->item);
        if (e->item.count != before && e->age < o->age) o->age = e->age;
    }
    if (e->item.count > 0) {
        if (freeN >= KEEP) return false;

        if (!rubble(e->item)) {
            ItemEntity* out = 0;
            for (size_t i = 0; i < g_level.entities.size(); i++) {
                Entity* o = g_level.entities[i];
                if (o->removed || o->getEntityTypeId() != EntityTypes::IdItemEntity || !rubble(((ItemEntity*)o)->item)) continue;
                if (!out || ((ItemEntity*)o)->age > out->age) out = (ItemEntity*)o;
            }
            if (out) { queue(out->item, out->x, out->y, out->z, out->age); out->remove(); }
        }
        queue(e->item, e->x, e->y, e->z, e->age);
    }
    delete e;
    return true;
}

void settle() {
    for (int i = 0; i < s_n; ) if (now() - s_q[i].born >= LIFETIME) removeAt(i); else i++;
    while (s_n && Entity::freeDropSlots() > KEEP) {
        int best = 0;
        bool bestRubble = true;
        float bestD = 0;
        for (int i = 0; i < s_n; i++) {
            const bool r = rubble(s_q[i].item);
            const LocalPlayer* p = g_level.nearestPlayer(s_q[i].x, s_q[i].y, s_q[i].z);
            const float d = p ? dist2(s_q[i].x, s_q[i].y, s_q[i].z, p->x, p->y, p->z) : 0;
            if (i && (r != bestRubble ? r : d >= bestD)) continue;
            best = i; bestRubble = r; bestD = d;
        }
        const Waiting w = s_q[best];
        removeAt(best);
        ItemEntity* e = new ItemEntity(&g_level, w.x, w.y, w.z, w.item);
        e->age = now() - w.born;
        e->throwTime = 10;
        g_level.addEntity(e);
    }
}

static bool in(const Waiting& w, int cx, int cz) { return (Mth::floor(w.x) >> 4) == cx && (Mth::floor(w.z) >> 4) == cz; }
int  waiting() { return s_n; }
bool anyIn(int cx, int cz) { for (int i = 0; i < s_n; i++) if (in(s_q[i], cx, cz)) return true; return false; }
void saveChunk(int cx, int cz, void (*put)(CompoundTag*, void*), void* arg) {
    for (int i = 0; i < s_n; i++) {
        if (!in(s_q[i], cx, cz)) continue;
        ItemEntity e(&g_level, s_q[i].x, s_q[i].y, s_q[i].z, s_q[i].item);
        e.age = now() - s_q[i].born;
        CompoundTag* t = new CompoundTag();
        if (e.save(t)) put(t, arg); else delete t;
    }
}
void dropChunk(int cx, int cz) { for (int i = 0; i < s_n; ) if (in(s_q[i], cx, cz)) removeAt(i); else i++; }
void clear() { while (s_n) removeAt(s_n - 1); }
}

class TakeAnimationEntity : public ItemEntity {
    int life;
    float startX, startY, startZ;
    LocalPlayer* taker;
public:
    TakeAnimationEntity(Level* level, ItemEntity* srcItem, LocalPlayer* taker)
        : ItemEntity(level), taker(taker) {
        item = srcItem->item;

        setPos(srcItem->x, srcItem->y, srcItem->z);
        xo = xOld = x; yo = yOld = y; zo = zOld = z;
        startX = x;
        startY = y;
        startZ = z;
        bobOffs = srcItem->bobOffs;
        age = srcItem->age;
        noPhysics = true;
        life = 0;
    }

    virtual void tick() override {
        xOld = x; yOld = y; zOld = z;
        xo = x; yo = y; zo = z;

        life++;
        if (life > 3) {
            remove();
            return;
        }

        bool there = g_level.isLocalPlayer(taker);
        for (int i = 0; g_netClient && i < NET_BODIES && !there; i++) there = netBody(i) == taker;
        if (!there) {
            remove();
            return;
        }

        float time = (float)life / 3.0f;
        time = time * time;

        setPos(startX + (taker->x - startX) * time,
               startY + ((taker->y - 0.5f) - startY) * time,
               startZ + (taker->z - startZ) * time);
        age++;
    }

    virtual int getEntityTypeId() const override { return 0; }
    virtual void addAdditonalSaveData(CompoundTag* tag) override {}
};

void itemFliesTo(ItemEntity* e, LocalPlayer* taker) {
    ItemEntity* t = new TakeAnimationEntity(&g_level, e, taker);
    if (g_netClient) g_level.addMirror(t); else g_level.addEntity(t);
}

void ItemEntity::tryPlayerPickup() {
    for (int i = 0; i < g_level.playerCount && !removed; i++) if (!i || !g_netHost || !netGuestFull(g_level.players[i])) tryPickupBy(g_level.players[i]);
}

void ItemEntity::tryPickupBy(LocalPlayer* p) {
    if (p->health <= 0) return;
    const bool guest = g_netHost && p != g_level.players[0];
    const float px = guest ? p->aimX : p->x, pz = guest ? p->aimZ : p->z;
    float feet = (guest ? p->aimY : p->y) - PLAYER_EYE;
    float r    = PLAYER_W * 0.5f + 1.0f;
    if (x >= px - r && x <= px + r &&
        z >= pz - r && z <= pz + r &&
        y >= feet && y <= feet + PLAYER_H) {

        Inventory* inv = p->inventory;
        ItemInstance stack(item);
        const int before = stack.count;
        bool taken = inv->add(stack) || stack.count < before;

        if (!taken && inv->isCreative()) { stack.count = 0; taken = true; }
        if (!taken) return;
        if (!g_netHost || p == g_level.players[0]) {
            int anyAux = 0, thisAux = 0;
            for (int k = 0; k < inv->getContainerSize(); ++k) {
                const ItemInstance* it = inv->getItem(k);
                if (!it || it->isNull() || it->id != item.id) continue;
                anyAux += it->count;
                if (it->data == item.data) thisAux += it->count;
            }
            hintsOnTake(item.id, item.data, anyAux, thisAux);
        }
        if (!g_netHost || p == g_level.players[0]) achievementsOnPickup(item.id, item.data);
        level->playSound(this, "random.pop", 0.3f,
                         ((sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.7f + 1.0f) * 2.0f);
        itemFliesTo(this, p);
        item.count = stack.count;
        if (g_netHost) netTook(this, p);
        if (item.count <= 0) remove();
    }
}

bool ItemEntity::hurt(const DamageSource& source, int damage) {

    if (item.id == ITEM_NETHER_STAR && (source.msg == DamageSource::Explosion || source.msg == DamageSource::ControlledExplosion)) return false;
    if (g_netClient) return false;
    markHurt();
    health -= damage;
    if (health <= 0) remove();
    return false;
}

void ItemEntity::burn(int dmg) { hurt(DamageSource::inFire, dmg); }

bool Entity::checkInTile(float px, float py, float pz) {
    int xTile = Mth::floor(px);
    int yTile = Mth::floor(py);
    int zTile = Mth::floor(pz);

    float dx = px - xTile;
    float dy = py - yTile;
    float dz = pz - zTile;

    if (isOpaque(worldBlock(level->w, xTile, yTile, zTile))) {
        bool west  = !isOpaque(worldBlock(level->w, xTile - 1, yTile, zTile));
        bool east  = !isOpaque(worldBlock(level->w, xTile + 1, yTile, zTile));
        bool up    = !isOpaque(worldBlock(level->w, xTile, yTile - 1, zTile));
        bool down  = !isOpaque(worldBlock(level->w, xTile, yTile + 1, zTile));
        bool north = !isOpaque(worldBlock(level->w, xTile, yTile, zTile - 1));
        bool south = !isOpaque(worldBlock(level->w, xTile, yTile, zTile + 1));

        int dir = -1;
        float closest = 9999.0f;
        if (west  && dx < closest)     { closest = dx;     dir = 0; }
        if (east  && 1 - dx < closest) { closest = 1 - dx; dir = 1; }
        if (up    && dy < closest)     { closest = dy;     dir = 2; }
        if (down  && 1 - dy < closest) { closest = 1 - dy; dir = 3; }
        if (north && dz < closest)     { closest = dz;     dir = 4; }
        if (south && 1 - dz < closest) {                   dir = 5; }

        float speed = sharedRandom.nextFloat() * 0.2f + 0.1f;
        if (dir == 0) xd = -speed;
        if (dir == 1) xd = +speed;
        if (dir == 2) yd = -speed;
        if (dir == 3) yd = +speed;
        if (dir == 4) zd = -speed;
        if (dir == 5) zd = +speed;
    }
    return false;
}

void ItemEntity::addAdditonalSaveData(CompoundTag* tag) {
    tag->putShort("Health", (short)(health & 0xff));
    tag->putShort("Age", (short)age);
    CompoundTag* it = new CompoundTag();
    item.save(it);
    tag->put("Item", it);
}

void ItemEntity::readAdditionalSaveData(CompoundTag* tag) {
    health = tag->getShort("Health") & 0xff;
    age    = tag->getShort("Age");
    if (CompoundTag* it = tag->getCompound("Item")) item.load(it);
}

bool ItemEntity::isItemEntity()        { return true; }

bool ItemEntity::updateInWaterState() { return level->isInWater(this, bb); }
int  ItemEntity::getEntityTypeId() const { return EntityTypes::IdItemEntity; }
int  ItemEntity::getLifeTime() const   { return lifeTime; }
