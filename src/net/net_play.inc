
enum { SEEN = 256, MOVE_BYTES = 15, REMOTE = 0x40000000, SLOTS = 54, BAG_MAX = 256 * 1024 };
enum { HERE = 99 };
enum { F_FIRE = 1, F_HURT = 2, F_DEAD = 4, F_SWING = 8, F_GROUND = 16, F_SWELL = 32, M_INVISIBLE = 1, M_TEMPER = 2, M_ACTS = 4, M_WET = 8 };
struct Seen { int id; unsigned int hash; short x, y, z; signed char yRot, xRot, head; unsigned char flags, mood; bool here; };
struct Fx { unsigned char kind; unsigned short d; float v[6]; const Session* maker; };
std::vector<Fx> s_fx;
struct Play {

    Seen seen[SEEN];
    int nSeen, pass;
    ItemInstance held;
    bool creative, full;

    unsigned int gear[5], slot[SLOTS];
    bool open;
    int ox, oy, oz;
    int cart;
    int mount;
    bool sat;
    float steerX, steerZ;
    int data;
    bool swing;
    Crack cracks[Level::MAX_TILE_CRACKS + 1];
    unsigned short skinWanted, skinAsked;
    struct Made { int id; unsigned char tag; } made[16];
    int madeAt;
    unsigned int look;
    unsigned int rights; int options, rules; bool rightsTold;
    unsigned char tag;
    std::vector<unsigned char> skinOut, skinIn;
    int skinOutWho, skinOutAt, skinInWho, skinInN;
    std::vector<ItemInstance> was;
    struct Try { int slot; ItemInstance a, b; };
    std::vector<Try> tries;
    std::vector<unsigned char> bag;
    unsigned int bagHash, bagItems;
    std::vector<unsigned char> bagOut;
    size_t bagOutAt;
    bool bagAnswer;
    std::vector<unsigned char> after;
    int bagAsked;
    int hint;
    int lostWait;
};
Play* P = 0;
bool s_acting = false;

LocalPlayer* guestPlayer() { return S->me; }
int guestSlot() { for (int i = 1; i < g_level.playerCount; i++) if (g_level.players[i] == S->me) return i; return 0; }
unsigned int hashOf(const unsigned char* p, int n) {
    unsigned int h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h ? h : 1;
}
struct Tag0 {
    CompoundTag* t;
    explicit Tag0(CompoundTag* t = new CompoundTag()) : t(t) {}
    ~Tag0() { if (t) { t->deleteChildren(); delete t; } }
    Tag0(const Tag0&) = delete;
};

bool tagGood(Tag* t, int depth) {
    if (!t) return true;
    if (depth > 16) return false;
    if (t->getId() == Tag::TAG_List) {
        ListTag* l = (ListTag*)t;
        for (int i = 0; i < l->size(); i++) if (!tagGood(l->get(i), depth + 1)) return false;
    } else if (t->getId() == Tag::TAG_Compound) {
        CompoundTag* c = (CompoundTag*)t;
        if (c->contains("Count") && c->contains("id", Tag::TAG_Short)) {
            const int id = c->getShort("id");
            if (id && (id < 0 || id >= 4096 || !Item::items[id]) && id != 255) return false;
        }
        if (c->contains("Tile", Tag::TAG_Byte)) { const int id = (unsigned char)c->getByte("Tile"); if (id && !Tile::tiles[id]) return false; }
        std::vector<Tag*> all;
        c->getAllTags(all);
        for (Tag* k : all) if (!tagGood(k, depth + 1)) return false;
    }
    return true;
}
CompoundTag* readTag(const unsigned char* p, int n) {
    if (n <= 0) return 0;
    MemReader in(p, n);
    CompoundTag* t = NbtIo::read(&in);
    if (t && (in.failed() || !tagGood(t, 0))) { t->deleteChildren(); delete t; t = 0; }
    return t;
}
bool sayTag(Msg type, const unsigned char* head, int nHead, CompoundTag* t) {
    MemWriter w;
    w.writeBytes(head, nHead);
    NbtIo::write(t, &w);
    if (w.buf.size() > MAX_TAG) return true;
    return say(type, &w.buf[0], (int)w.buf.size());
}
unsigned int itemHash(const ItemInstance* it) {
    if (!it || it->isNull()) return 1;
    Tag0 t;
    it->save(t.t);
    MemWriter w;
    NbtIo::write(t.t, &w);
    return hashOf(&w.buf[0], (int)w.buf.size());
}
bool sayItem(Msg type, int slot, const ItemInstance* it) {
    unsigned char b = (unsigned char)slot;
    Tag0 t;
    if (it && !it->isNull()) it->save(t.t);
    return sayTag(type, &b, 1, t.t);
}
bool readItem(Reader& r, ItemInstance* out) {
    Tag0 t(readTag(r.p, r.n));
    if (!t.t) return false;
    *out = t.t->contains("id") ? ItemInstance::fromTag(t.t) : ItemInstance();
    if (out->isNull() || !out->getItem()) out->setNull();
    return true;
}
ItemInstance* slot0(LocalPlayer* p) { return p->inventory->getItem(p->inventory->firstGridSlot()); }
void setSlot0(LocalPlayer* p, const ItemInstance& it) {
    ItemInstance copy = it;
    if (it.isNull()) p->inventory->clearSlot(p->inventory->firstGridSlot());
    else p->inventory->setItem(p->inventory->firstGridSlot(), &copy);
}

void sayGear(LocalPlayer* p, unsigned int* told = 0, int mate = -1) {
    if (!told) told = P->gear;
    for (int i = 0; i < 5; i++) {
        const ItemInstance* it = i ? p->getArmor(i - 1) : p->inventory->getSelected();
        const unsigned int h = itemHash(it);
        if (h == told[i]) continue;
        const unsigned char head[2] = { (unsigned char)mate, (unsigned char)i };
        Tag0 t;
        if (it && !it->isNull()) it->save(t.t);
        if (mate >= 0 ? sayTag(MATE_GEAR, head, 2, t.t) : sayTag(GEAR, head + 1, 1, t.t)) told[i] = h;
    }
}
bool readGear(Reader& r, LocalPlayer* p) {
    const int slot = r.get<unsigned char>();
    ItemInstance it;
    if (slot > 4 || !readItem(r, &it)) return false;
    if (!p) return true;
    if (slot) { p->setArmor(slot - 1, it.isNull() ? 0 : &it); return true; }
    setSlot0(p, it);
    if (g_netHost) P->held = it;
    return true;
}

int fixed(float v) { return (int)floorf(v * 32.0f + 0.5f); }
signed char speed(float v) { return (signed char)Mth::clamp((int)floorf(v * 100 + 0.5f), -127, 127); }
signed char turn(float deg) { return (signed char)(int)floorf(deg * (256.0f / 360.0f) + 0.5f); }
bool shows(Entity* e) {
    const int t = e->getEntityTypeId();
    if (e->removed || g_level.isLocalPlayer(e) || t == EntityTypes::IdFishingHook || t == 0 || !inTheirs(e->x)) return false;
    const float far = e->isLevelGlobal() ? 400 : 44;
    return fabsf(e->x - S->pose.x) < far && fabsf(e->z - S->pose.z) < far && fabsf(e->x - wireShift()) < 1000 && fabsf(e->z) < 1000 && fabsf(e->y) < 1000;
}
Seen seenNow(Entity* e) {
    Seen s = {};
    s.id = e->entityId;
    s.x = (short)fixed(e->x - wireShift()); s.y = (short)fixed(e->y); s.z = (short)fixed(e->z);
    s.yRot = turn(e->yRot); s.xRot = turn(e->xRot); s.head = s.yRot;
    s.flags = (unsigned char)((e->isOnFire() ? F_FIRE : 0) | (e->onGround ? F_GROUND : 0));
    if (e->isItemEntity()) { s.yRot = speed(e->xd); s.xRot = speed(e->yd); s.head = speed(e->zd); }
    if (e->isMob()) {
        Mob* m = (Mob*)e;
        s.head = turn(m->yHeadRot);
        if (m->hurtTime > 0) s.flags |= F_HURT;
        if (m->health <= 0) s.flags |= F_DEAD;
        if (m->swinging) s.flags |= F_SWING;
        if (m->invisible) s.mood |= M_INVISIBLE;
        bool temper = false, acts = false;
        switch (m->getEntityTypeId()) {
            case EntityTypes::IdCreeper: if (((Creeper*)m)->getSwellDir() > 0) s.flags |= F_SWELL; break;
            case EntityTypes::IdEnderman: temper = ((Enderman*)m)->isCreepy(); break;
            case EntityTypes::IdGhast: temper = ((Ghast*)m)->isCharging(); break;
            case EntityTypes::IdBlaze: temper = ((Blaze*)m)->isCharged(); break;
            case EntityTypes::IdSheep: acts = ((Sheep*)m)->getEatAnimationTick() > 0; break;
            case EntityTypes::IdVillagerGolem: temper = ((VillagerGolem*)m)->getOfferFlowerTick() > 0; acts = ((VillagerGolem*)m)->getAttackAnimationTick() > 0; break;
            case EntityTypes::IdWolf: temper = ((Wolf*)m)->isInterested(); acts = ((Wolf*)m)->shakes(); if (((Wolf*)m)->isWet()) s.mood |= M_WET; break;
        }
        if (temper) s.mood |= M_TEMPER;
        if (acts) s.mood |= M_ACTS;
    }
    if (e->getEntityTypeId() == EntityTypes::IdBoat && ((Boat*)e)->hurtTime > 0) s.flags |= F_HURT;
    if (e->getEntityTypeId() == EntityTypes::IdMinecart && ((Minecart*)e)->hurtTime > 0) s.flags |= F_HURT;
    s.here = true;
    return s;
}

unsigned int lookHash(Entity* e) {
    Tag0 t;
    if (!e->save(t.t)) return 0;
    static const char* const SHORTS[] = { "Fire", "Air", "HurtTime", "DeathTime", "AttackTime" };
    for (const char* k : SHORTS) t.t->putShort(k, 0);
    static const char* const LISTS[] = { "Pos", "Motion", "Rotation", "ActiveEffects", "Items" };
    for (const char* k : LISTS) t.t->put(k, new ListTag());
    t.t->putFloat("FallDistance", 0); t.t->putBoolean("OnGround", false);
    t.t->putInt("Age", e->isBaby()); t.t->putInt("InLove", 0);
    MemWriter w;
    NbtIo::write(t.t, &w);
    return hashOf(&w.buf[0], (int)w.buf.size());
}
}
void entityTagShift(CompoundTag* t, int dx);
namespace {
bool sayEntity(Entity* e) {
    Tag0 t;
    if (!e->save(t.t)) return true;
    if (t.t->contains("Items")) t.t->put("Items", new ListTag());
    if (wireShift()) entityTagShift(t.t, -wireShift());
    unsigned char b[5], *o = b;
    put<int>(o, e->entityId);
    *o = 0;
    for (const Play::Made& m : P->made) if (m.tag && m.id == e->entityId) *o = m.tag;
    return sayTag(SPAWN, b, 5, t.t);
}
void hostEntities() {
    P->pass++;
    for (int i = 0; i < P->nSeen; i++) P->seen[i].here = false;
    unsigned char b[MAX_BODY], *o = b;
    int at = 0, fresh = 0;
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (!shows(e)) continue;
        int k = -1;
        for (int n = 0; n < P->nSeen; n++) { const int j = (at + n) % P->nSeen; if (P->seen[j].id == e->entityId) { k = j; break; } }
        Seen now = seenNow(e);
        if (k < 0) {
            if (P->nSeen >= SEEN || fresh >= 6) continue;
            now.hash = lookHash(e);
            if (!now.hash || S->txN > TX - 4096 || !sayEntity(e)) continue;
            fresh++;
            P->seen[P->nSeen++] = now;
            continue;
        }
        at = k + 1;
        Seen& was = P->seen[k];
        now.hash = was.hash;
        was.here = true;
        const bool shop = e->getEntityTypeId() == EntityTypes::IdVillager && ((Villager*)e)->getTradingPlayer() == (Player*)guestPlayer();
        if (!shop && (!was.hash || ((int)i + P->pass) % 6 == 0)) {
            const unsigned int h = lookHash(e);
            if (h != was.hash && h && S->txN < TX - 4096 && sayEntity(e)) was.hash = now.hash = h;
        }
        if (now.x == was.x && now.y == was.y && now.z == was.z && now.yRot == was.yRot && now.xRot == was.xRot &&
            now.head == was.head && now.flags == was.flags && now.mood == was.mood) continue;
        if (e->isItemEntity() && now.flags == was.flags && (now.yRot || now.xRot || now.head || !e->onGround) && (e->entityId + P->pass) % 10) continue;
        if (o - b > MAX_BODY - MOVE_BYTES) { if (!say(ENTS, b, (int)(o - b))) return; o = b; }
        if (!room((int)(o - b) + MOVE_BYTES)) break;
        put<int>(o, now.id); put<short>(o, now.x); put<short>(o, now.y); put<short>(o, now.z);
        *o++ = (unsigned char)now.yRot; *o++ = (unsigned char)now.xRot; *o++ = (unsigned char)now.head; *o++ = now.flags; *o++ = now.mood;
        was = now;
    }
    if (o > b) say(ENTS, b, (int)(o - b));
    o = b;
    for (int i = 0; i < P->nSeen;) {
        if (P->seen[i].here) { i++; continue; }

        bool alive = false;
        for (size_t k = 0; k < g_level.entities.size() && !alive; k++) alive = g_level.entities[k]->entityId == P->seen[i].id && shows(g_level.entities[k]);
        if (alive) { i++; continue; }
        if (o - b > MAX_BODY - 4 || !room((int)(o - b) + 4)) break;
        put<int>(o, P->seen[i].id);
        memmove(P->seen + i, P->seen + i + 1, (--P->nSeen - i) * sizeof(Seen));
    }
    if (o > b) say(GONE, b, (int)(o - b));
}
Entity* hostFind(int id) {
    if (id == -2) return g_level.players[0];
    if (id <= -3) return -3 - id < NET_GUESTS && s_all[-3 - id] && s_all[-3 - id]->ready ? (Entity*)s_all[-3 - id]->me : 0;
    for (Entity* e : g_level.entities) if (e->entityId == id && !e->removed) return e;
    return 0;
}

Entity* guestFind(int id) {
    const int n = (int)g_level.entities.size();
    for (int i = 0; i < n; i++) {
        const int k = (P->hint + i) % n;
        if (g_level.entities[k]->entityId == (id | REMOTE)) { P->hint = k + 1; return g_level.entities[k]; }
    }
    return 0;
}

bool flies(const Entity* e) {
    const int t = e->getEntityTypeId();
    return t == EntityTypes::IdArrow || t == EntityTypes::IdSnowball || t == EntityTypes::IdThrownEgg || t == EntityTypes::IdThrownEnderpearl ||
           t == EntityTypes::IdThrownExpBottle || t == EntityTypes::IdThrownPotion;
}
bool told(const Entity* e) { return e->invulnerableTime < 0 && !(e->entityId & REMOTE) && (((Entity*)e)->isItemEntity() || flies(e)); }
int& flightTag(Entity* e) { return e->getEntityTypeId() == EntityTypes::IdArrow ? ((Arrow*)e)->life : ((Throwable*)e)->life; }

enum { FLYING = -1000, LANDED = -20 };
void flyTick(Entity* e) {
    e->xo = e->xOld = e->x; e->yo = e->yOld = e->y; e->zo = e->zOld = e->z; e->yRotO = e->yRot; e->xRotO = e->xRot;
    e->tickCount++;
    if (!e->xd && !e->yd && !e->zd) return;
    const int t = e->getEntityTypeId();
    float nx = e->x + e->xd, ny = e->y + e->yd, nz = e->z + e->zd;
    const BlockHit hit = worldClip(&g_world, e->x, e->y, e->z, nx, ny, nz, false, true);
    if (hit.hit) {
        nx = hit.x + hit.clickX; ny = hit.y + hit.clickY; nz = hit.z + hit.clickZ;
        const float dx = nx - e->x, dy = ny - e->y, dz = nz - e->z, far = sqrtf(dx * dx + dy * dy + dz * dz);
        if (t == EntityTypes::IdArrow && far > 1e-6f) { nx -= dx / far * 0.05f; ny -= dy / far * 0.05f; nz -= dz / far * 0.05f; }
        e->setPos(nx, ny, nz);
        e->xd = e->yd = e->zd = 0;
        return;
    }
    const float k = t == EntityTypes::IdArrow ? 0.2f : 1.0f;
    e->yRot += remainderf(atan2f(e->xd, e->zd) * 57.29578f - e->yRot, 360.0f) * k;
    e->xRot += remainderf(atan2f(e->yd, sqrtf(e->xd * e->xd + e->zd * e->zd)) * 57.29578f - e->xRot, 360.0f) * k;
    e->setPos(nx, ny, nz);
    const float slow = e->isInWater() ? 0.80f : 0.99f;
    e->xd *= slow; e->zd *= slow;
    e->yd = e->yd * slow - (t == EntityTypes::IdThrownExpBottle ? 0.07f : t == EntityTypes::IdThrownPotion || t == EntityTypes::IdArrow ? 0.05f : 0.03f);
}

void glideTick(ItemEntity* e) {
    e->xo = e->xOld = e->x; e->yo = e->yOld = e->y; e->zo = e->zOld = e->z;
    e->age++;
    if (e->onGround && !e->xd && !e->yd && !e->zd) return;
    e->updateInWaterState();
    e->glide();
}
void mirrorGone(Entity* e);
bool readTake(Reader r) {
    const int id = r.get<int>(), who = r.get<unsigned char>();
    const bool all = r.get<unsigned char>() != 0;
    if (!r.ok || id < 0) return false;
    Entity* e = guestFind(id);
    if (!e || !e->isItemEntity()) return true;
    LocalPlayer* to = who ? netBody(who - 1) : g_level.players[0];
    if (to && Entity::freeDropSlots() > 0) itemFliesTo((ItemEntity*)e, to);
    if (all) mirrorGone(e);
    return true;
}
void mirrorGone(Entity* e) {
    if (e->rider) { e->rider->riding = 0; e->rider = 0; }
    e->removed = true;
}

void aim(Entity* e, float x, float y, float z, float yRot, float xRot) {
    e->aimX = x; e->aimY = y; e->aimZ = z;
    e->yRideRotA = yRot; e->xRideRotA = xRot;
    e->invulnerableTime = 3;
}
bool guestSpawn(Reader r) {
    const int id = r.get<int>(), tag = r.get<unsigned char>();
    Tag0 t(readTag(r.p, r.n));
    if (!r.ok || id < 0 || id >= REMOTE || !t.t) return false;
    if (Entity* e = guestFind(id)) {
        const float x = e->x, y = e->y, z = e->z, xo = e->xo, yo = e->yo, zo = e->zo, yr = e->yRot, xr = e->xRot;
        const float tx = e->xOld, ty = e->yOld, tz = e->zOld, yRo = e->yRotO, xRo = e->xRotO;
        const float xd = e->xd, yd = e->yd, zd = e->zd;
        const int fire = e->onFire, hurt = e->isMob() ? ((Mob*)e)->hurtTime : 0, dead = e->isMob() ? ((Mob*)e)->deathTime : 0;
        if (e->getEntityTypeId() != t.t->getInt("id") || !e->load(t.t)) { mirrorGone(e); return true; }
        e->setPos(x, y, z);
        e->xo = xo; e->yo = yo; e->zo = zo; e->yRot = yr; e->xRot = xr; e->yRotO = yRo; e->xRotO = xRo;
        e->xOld = tx; e->yOld = ty; e->zOld = tz; e->onFire = fire;
        if (e->isItemEntity() || flies(e)) { e->xd = xd; e->yd = yd; e->zd = zd; }
        if (e->isMob()) { ((Mob*)e)->hurtTime = hurt; ((Mob*)e)->deathTime = dead; }
        return true;
    }
    if (!Entity::hasFreeSlot() || g_level.entities.size() >= SEEN) return true;
    Entity* e = EntityFactory::loadEntity(t.t, &g_level);
    if (!e) return true;
    e->entityId = id | REMOTE;
    aim(e, e->x, e->y, e->z, e->yRot, e->xRot);
    if (e->isItemEntity()) {
        ItemEntity* it = (ItemEntity*)e;
        e->invulnerableTime = 0;
        if (e->onGround && !speed(e->xd) && !speed(e->zd)) e->xd = e->yd = e->zd = 0;
        for (Entity* g : g_level.entities) {
            if (!tag || !told(g) || !g->isItemEntity() || g->removed || ((ItemEntity*)g)->throwTime != tag) continue;
            e->setPos(g->x, g->y, g->z);
            e->xo = g->xo; e->yo = g->yo; e->zo = g->zo; e->xOld = g->xOld; e->yOld = g->yOld; e->zOld = g->zOld;
            e->xd = g->xd; e->yd = g->yd; e->zd = g->zd; e->onGround = g->onGround; e->yRot = e->yRotO = g->yRot;
            it->bobOffs = ((ItemEntity*)g)->bobOffs; it->age = ((ItemEntity*)g)->age;
            g->removed = true;
        }
    } else if (flies(e) && !(e->getEntityTypeId() == EntityTypes::IdArrow && ((Arrow*)e)->inGround)) {
        e->invulnerableTime = FLYING;
        for (Entity* g : g_level.entities) {
            if (!tag || !told(g) || g->getEntityTypeId() != e->getEntityTypeId() || g->removed || flightTag(g) != tag) continue;
            e->setPos(g->x, g->y, g->z);
            e->xo = g->xo; e->yo = g->yo; e->zo = g->zo; e->xOld = g->xOld; e->yOld = g->yOld; e->zOld = g->zOld;
            e->xd = g->xd; e->yd = g->yd; e->zd = g->zd; e->yRot = g->yRot; e->xRot = g->xRot; e->yRotO = g->yRotO; e->xRotO = g->xRotO;
            g->removed = true;
        }
    } else e->xd = e->yd = e->zd = 0;
    if (e->isMob()) { Mob* m = (Mob*)e; m->yBodyRot = m->yBodyRotO = m->yHeadRot = m->yHeadRotO = m->yRot; }
    g_level.addMirror(e);
    return true;
}
bool guestEnts(Reader r) {
    if (r.n % MOVE_BYTES) return false;
    while (r.n) {
        const int id = r.get<int>();
        const float x = r.get<short>() / 32.0f, y = r.get<short>() / 32.0f, z = r.get<short>() / 32.0f;
        const float yRot = r.get<signed char>() * (360.0f / 256.0f), xRot = r.get<signed char>() * (360.0f / 256.0f);
        const float head = r.get<signed char>() * (360.0f / 256.0f);
        const int flags = r.get<unsigned char>(), mood = r.get<unsigned char>();
        Entity* e = guestFind(id);
        if (!e) {
            if (P->lostWait <= 0) { unsigned char b[4], *o = b; put<int>(o, id); say(LOST, b, 4); P->lostWait = 5; }
            continue;
        }
        if (e->isItemEntity()) {
            const float vx = yRot * (256.0f / 36000.0f), vy = xRot * (256.0f / 36000.0f), vz = head * (256.0f / 36000.0f);
            const float off = fabsf(x - e->x) + fabsf(y - e->y) + fabsf(z - e->z);
            const bool lies = (flags & F_GROUND) && !vx && !vy && !vz, lay = e->onGround && !e->xd && !e->yd && !e->zd;
            e->onFire = flags & F_FIRE ? 20 : 0;
            if (lies || off > 0.5f) aim(e, x, y, z, e->yRot, e->xRot);
            if (lies || lay || off > 0.5f) { e->xd = vx; e->yd = vy; e->zd = vz; e->onGround = (flags & F_GROUND) != 0; }
            continue;
        }
        if (e->invulnerableTime < 0 && flies(e) && fabsf(x - e->x) + fabsf(y - e->y) + fabsf(z - e->z) < 24) {
            e->aimX = x; e->aimY = y; e->aimZ = z; e->yRideRotA = yRot; e->xRideRotA = xRot;
            e->onFire = flags & F_FIRE ? 20 : 0;
            continue;
        }
        aim(e, x, y, z, yRot, xRot);
        e->onGround = (flags & F_GROUND) != 0;
        e->onFire = flags & F_FIRE ? 20 : 0;
        if ((flags & F_HURT) && e->getEntityTypeId() == EntityTypes::IdBoat) { Boat* b = (Boat*)e; if (b->hurtTime <= 0) { b->hurtTime = 10; b->hurtDir = -b->hurtDir; b->damage = 20; } }
        if ((flags & F_HURT) && e->getEntityTypeId() == EntityTypes::IdMinecart) { Minecart* c = (Minecart*)e; if (c->hurtTime <= 0) { c->hurtTime = 10; c->hurtDir = -c->hurtDir; c->damage = 20; } }
        if (!e->isMob()) continue;
        Mob* m = (Mob*)e;
        m->invisible = mood & M_INVISIBLE;
        const bool temper = mood & M_TEMPER, acts = mood & M_ACTS;
        switch (m->getEntityTypeId()) {
            case EntityTypes::IdEnderman: ((Enderman*)m)->setCreepy(temper); break;
            case EntityTypes::IdGhast: ((Ghast*)m)->setCharging(temper); break;
            case EntityTypes::IdBlaze: ((Blaze*)m)->setCharged(temper); break;
            case EntityTypes::IdSheep: if (acts && !((Sheep*)m)->getEatAnimationTick()) ((Sheep*)m)->eatStep(true); break;
            case EntityTypes::IdVillagerGolem: {
                VillagerGolem* g = (VillagerGolem*)m;
                if (temper != (g->getOfferFlowerTick() > 0)) g->offerFlower(temper);
                if (acts && !g->getAttackAnimationTick()) g->armStep(true);
            } break;
            case EntityTypes::IdWolf: {
                Wolf* w = (Wolf*)m;
                w->setIsInterested(temper);
                w->shownStep(mood & M_WET, acts && !w->shakes());
            } break;
        }
        m->yRotA = head;
        if ((flags & F_HURT) && m->hurtTime <= 0) { m->hurtTime = m->hurtDuration = 10; m->walkAnimSpeed = 1.5f; }
        if (flags & F_DEAD) m->health = 0;
        if ((flags & F_SWING) && !m->swinging) m->swing();
        if (m->getEntityTypeId() == EntityTypes::IdCreeper) ((Creeper*)m)->setSwellDir(flags & F_SWELL ? 1 : -1);
    }
    return true;
}
void mirrorTick(Entity* e) {
    if (e->isItemEntity() && e->invulnerableTime <= 0) { glideTick((ItemEntity*)e); return; }
    if (e->invulnerableTime < 0 && flies(e)) {
        flyTick(e);
        if (e->xd || e->yd || e->zd) return;
        if (e->invulnerableTime < LANDED) e->invulnerableTime = LANDED;
        else if (!++e->invulnerableTime) aim(e, e->aimX, e->aimY, e->aimZ, e->yRideRotA, e->xRideRotA);
        return;
    }
    e->xo = e->xOld = e->x; e->yo = e->yOld = e->y; e->zo = e->zOld = e->z; e->yRotO = e->yRot; e->xRotO = e->xRot;
    e->tickCount++;
    if (e->invulnerableTime > 0) {
        const float k = 1.0f / e->invulnerableTime--;
        e->setPos(e->x + (e->aimX - e->x) * k, e->y + (e->aimY - e->y) * k, e->z + (e->aimZ - e->z) * k);
        e->yRot += remainderf(e->yRideRotA - e->yRot, 360.0f) * k;
        e->xRot += remainderf(e->xRideRotA - e->xRot, 360.0f) * k;
    }
    e->positionRider(false);
    switch (e->getEntityTypeId()) {
        case EntityTypes::IdPrimedTnt: if (((PrimedTnt*)e)->life > 1) ((PrimedTnt*)e)->life--; break;
        case EntityTypes::IdArrow: if (((Arrow*)e)->shakeTime > 0) ((Arrow*)e)->shakeTime--; break;
        case EntityTypes::IdBoat: { Boat* b = (Boat*)e; if (b->hurtTime > 0) b->hurtTime--; if (b->damage > 0) b->damage--; } break;
        case EntityTypes::IdChicken: ((Chicken*)e)->flapStep(); break;
        case EntityTypes::IdSquid: e->xd = e->x - e->xo; e->yd = e->y - e->yo; e->zd = e->z - e->zo; ((Squid*)e)->swimStep(true); e->xd = e->yd = e->zd = 0; break;
        case EntityTypes::IdSlime: case EntityTypes::IdLavaSlime: ((Slime*)e)->squishStep(); break;
        case EntityTypes::IdSheep: ((Sheep*)e)->eatStep(false); break;
        case EntityTypes::IdVillagerGolem: ((VillagerGolem*)e)->armStep(false); break;
        case EntityTypes::IdWolf: ((Wolf*)e)->shownStep(((Wolf*)e)->isWet(), false); break;
        default: if (e->getEntityTypeId() == EntityTypes::IdMinecart) { Minecart* c = (Minecart*)e; if (c->hurtTime > 0) c->hurtTime--; if (c->damage > 0) c->damage--; }
    }
    if (!e->isMob()) return;
    Mob* m = (Mob*)e;
    if (e->getEntityTypeId() == EntityTypes::IdEnderDragon) ((EnderDragon*)e)->mirrorStep();
    m->yHeadRotO = m->yHeadRot; m->yBodyRotO = m->yBodyRot;
    m->yHeadRot += remainderf(m->yRotA - m->yHeadRot, 360.0f) * 0.4f;
    m->yBodyRot += remainderf(m->yRot - m->yBodyRot, 360.0f) * 0.4f;
    m->updateWalkAnim();
    m->updateAttackAnim();
    if (m->hurtTime > 0) m->hurtTime--;
    if (m->health <= 0 && m->deathTime < 20) m->deathTime++;
    if (m->getEntityTypeId() == EntityTypes::IdCreeper) ((Creeper*)m)->swellTick();
}

void handOver(bool acted) {
    LocalPlayer* p = guestPlayer();
    if (!p) return;
    Inventory* inv = p->inventory;
    const int first = inv->firstGridSlot(), n = inv->getContainerSize();
    for (int i = first + 1; i < n; i++) {
        ItemInstance* it = inv->getItem(i);
        if (!it || it->isNull() || S->txN > TX - 2048 || !sayItem(GIVE, 0, it)) continue;
        inv->clearSlot(i);
    }
    ItemInstance* now = slot0(p);
    const ItemInstance hand = now ? *now : ItemInstance();
    if (acted) {
        if (itemHash(&hand) != itemHash(&P->held)) { sayItem(HAND, 0, &hand); P->held = hand; }
    } else if (!hand.isNull() && (P->held.isNull() || hand.count > P->held.count)) {
        ItemInstance more = hand;
        if (!P->held.isNull()) more.count -= P->held.count;
        if (sayItem(GIVE, 0, &more)) setSlot0(p, P->held);
    }
}
bool hostAct(Reader r) {
    const int kind = r.get<unsigned char>(), id = r.get<int>();
    LocalPlayer* p = guestPlayer();
    Entity* e = id >= 0 || id <= -2 ? hostFind(id) : 0;
    if (e && kind == 2) {
        const float x = r.get<float>(), y = r.get<float>(), z = r.get<float>();
        if (!r.ok || !(fabsf(x) < 8) || !(fabsf(y) < 8) || !(fabsf(z) < 8)) return false;
        if (id >= 0 && e->distanceToSqr(S->pose.x, S->pose.y, S->pose.z) < 40 * 40) { e->xd += x; e->yd += y; e->zd += z; }
        return true;
    }
    if (!r.ok || !p) return r.ok;
    if (e && kind == 1 && e == p->riding && e->getEntityTypeId() == EntityTypes::IdPig) {
        ItemInstance* it = p->inventory->getSelected();
        ControlledByPlayerGoal* go = ((Pig*)e)->getControlGoal();
        if (it && it->id == ITEM_CARROT_ON_A_STICK && it->data + 7 <= Item::items[it->id]->maxDamage && go->canBoost()) {
            go->boost();
            CarrotOnAStickItem::hurtAndReplace(p, 7);
            handOver(true);
        }
        return true;
    }
    if (!e || e->distanceToSqr(S->pose.x, S->pose.y, S->pose.z) > 64) return true;
    if (kind == 1 && !p->isAllowedToInteract(e)) return true;
    Player::Blow blow = {};
    if (kind == 0) {
        const int how = r.get<unsigned char>();
        blow.crit = how & 1; blow.sprint = how & 2;
        blow.more = Mth::clamp((int)r.get<short>(), -64, 64);
        if (!r.ok) return false;
    }
    g_level.setCurrentPlayer(guestSlot());
    s_acting = true;
    const Pose& at = S->pose;
    if (!p->riding) p->setPos(at.x, at.y, at.z);
    p->yRot = at.yRot; p->xRot = at.xRot;
    p->swing();
    if (kind == 0) p->attack(e, &blow);
    else if (e->getEntityTypeId() == EntityTypes::IdVillager) {
        Villager* v = (Villager*)e;
        if (v->isAlive() && !v->isTrading() && !v->isBaby()) {
            v->getOffers(p);
            v->setTradingPlayer(p);
            unsigned char b[6], *o = b;
            put<int>(o, id); put<short>(o, 0);
            if (!sayEntity(v) || !say(TRADE, b, 6)) v->setTradingPlayer(0);
        }
    } else if (!e->isMob()) { if (id >= 0 && !(e->getEntityTypeId() == EntityTypes::IdMinecart && ((Minecart*)e)->isContainer())) e->interact(); }
    else if (e->getEntityTypeId() != EntityTypes::IdTripodCamera) {
        Mob* m = (Mob*)e;
        ItemInstance* it = p->inventory->getSelected();
        if (!m->playerInteract() && it && !it->isNull() && it->getItem()) {
            it->getItem()->interactEnemy(it, m);
            if (it->count <= 0) p->inventory->clearSlot(p->inventory->firstGridSlot());
        }
    }
    s_acting = false;
    g_level.setCurrentPlayer(0);
    for (int i = 0; i < P->nSeen; i++) if (P->seen[i].id == id) P->seen[i].hash = 0;
    handOver(true);
    return true;
}
bool hostMake(Reader r) {
    const int wait = r.get<unsigned char>(), tag = r.get<unsigned char>();
    Tag0 t(readTag(r.p, r.n));
    if (!r.ok || !t.t) return false;
    const int type = t.t->getInt("id");
    if (type == EntityTypes::IdEnderDragon || type == EntityTypes::IdLocalPlayer || !g_worldBuilt || !guestPlayer()) return true;
    if (type != EntityTypes::IdItemEntity && !Entity::hasFreeSlot()) return true;
    if (type != EntityTypes::IdItemEntity && type != EntityTypes::IdArrow && !guestPlayer()->isAllowedToBuild()) return true;
    if (wireShift()) entityTagShift(t.t, wireShift());
    DimScope dim(S->pose.x);
    Entity* e = EntityFactory::loadEntity(t.t, &g_level);
    if (!e) return true;
    if (!(e->distanceToSqr(S->pose.x, S->pose.y, S->pose.z) < 24 * 24)) { delete e; return true; }
    const int me = guestPlayer()->entityId;
    if (type == EntityTypes::IdItemEntity) ((ItemEntity*)e)->throwTime = wait;
    else if (type == EntityTypes::IdArrow) ((Arrow*)e)->ownerId = me;
    else if (flies(e)) ((Throwable*)e)->ownerId = me;
    else if (type == EntityTypes::IdEyeOfEnderSignal) {
        if (g_level.hasStronghold) ((EyeOfEnderSignal*)e)->signalTo((float)(g_level.xStronghold << 4), (int)e->y, (float)(g_level.zStronghold << 4));
    }
    if (type == EntityTypes::IdItemEntity || flies(e)) P->made[P->madeAt++ & 15] = { e->entityId, (unsigned char)tag };
    g_level.addEntity(e);
    return true;
}

void hostTouch(LocalPlayer* p) {
    const int xp = p->totalExperience;
    if (p->takeXpDelay > 0) p->takeXpDelay--;
    if (p->health > 0) {
        static EntityList near;
        g_level.getEntities(p, p->bb.grow(1, 0, 1), near);
        for (Entity* e : near) if (!e->removed) e->playerTouch(p);
    }
    const int got = p->totalExperience - xp;
    if (got > 0) {
        unsigned char b[2], *o = b;
        put<short>(o, (short)(got > 32000 ? 32000 : got));
        say(XP, b, 2);
    }
    if (!p->riding && (p->xd != 0 || p->yd != 0 || p->zd != 0)) {
        unsigned char b[12], *o = b;
        put(o, p->xd); put(o, p->yd); put(o, p->zd);
        if (fabsf(p->xd) + fabsf(p->yd) + fabsf(p->zd) > 0.01f) say(PUSH, b, 12);
    }
    handOver(false);
}

Container* openNow(TileEntity** outTe) {
    if (outTe) *outTe = 0;
    if (P->open && P->cart >= 0) {
        Entity* e = g_level.getEntity(P->cart);
        Minecart* c = e && e->getEntityTypeId() == EntityTypes::IdMinecart ? (Minecart*)e : 0;
        return c && c->isContainer() ? (Container*)c : 0;
    }
    if (!P->open || !settled(P->ox >> 4, P->oz >> 4)) return 0;
    TileEntity* te = g_level.getTileEntity(P->ox, P->oy, P->oz);
    Container* c = hopper::openContainerOf(te);
    if (outTe) *outTe = te;
    return c && c->getContainerSize() <= SLOTS ? c : 0;
}
void slotsKnown(Container* c) {
    P->was.assign(SLOTS, ItemInstance());
    for (int i = 0; i < SLOTS; i++) {
        const ItemInstance* it = i < c->getContainerSize() ? c->getItem(i) : 0;
        if (it && !it->isNull()) P->was[i] = *it;
        P->slot[i] = itemHash(it);
    }
}
void slotsTick() {
    TileEntity* te = 0;
    Container* c = openNow(&te);
    if (!c) { P->open = false; return; }
    const int n = c->getContainerSize();
    for (int i = 0; i < n; i++) {
        const ItemInstance* it = c->getItem(i);
        const unsigned int h = itemHash(it);
        if (h == P->slot[i]) continue;
        if (g_netHost) { if (sayItem(SLOT, i, it)) P->slot[i] = h; continue; }
        if (!room(MAX_TAG) || i >= (int)P->was.size()) continue;

        ItemInstance& a = P->was[i];
        unsigned char b[6], *o = b;
        *o++ = (unsigned char)i; *o++ = (unsigned char)(a.isNull() ? 0 : a.count); put<unsigned int>(o, P->slot[i]);
        Tag0 t;
        if (it && !it->isNull()) it->save(t.t);
        if (!sayTag(SLOT_TRY, b, 6, t.t)) continue;
        P->tries.push_back({ i, a, it ? *it : ItemInstance() });
        a = it ? *it : ItemInstance();
        P->slot[i] = h;
    }
    if (!g_netHost || !te || s_tick % 4) return;
    int v[4] = { 0, 0, 0, 0 };
    if (te->type == TE_FURNACE) { FurnaceTileEntity* f = (FurnaceTileEntity*)te; v[3] = f->litFuel; v[0] = f->litTime; v[1] = f->litDuration; v[2] = f->tickCount; }
    else if (te->type == TE_BREWING_STAND) v[0] = ((BrewingStandTileEntity*)te)->getBrewTime();
    else return;
    const int sum = (v[0] * 31 + v[1]) * 31 + v[2] + v[3] * 7919;
    if (sum == P->data) return;
    P->data = sum;
    unsigned char b[10], *o = b;
    for (int i = 0; i < 3; i++) put<short>(o, (short)v[i]);
    put<int>(o, v[3]);
    say(DATA, b, 10);
}
bool readSlot(Reader r) {
    const int i = r.get<unsigned char>();
    ItemInstance it;
    if (!r.ok || !readItem(r, &it)) return false;
    if (g_netHost) return false;
    if (P->open) slotsTick();
    for (const Play::Try& t : P->tries) if (t.slot == i) return true;
    Container* c = openNow(0);
    if (!c || i >= c->getContainerSize() || i >= (int)P->was.size()) return true;
    c->setItem(i, it.isNull() ? 0 : &it);
    c->setChanged();
    P->slot[i] = itemHash(c->getItem(i));
    P->was[i] = it;
    return true;
}

bool hostSlot(Reader r) {
    const int i = r.get<unsigned char>(), count = r.get<unsigned char>();
    const unsigned int from = r.get<unsigned int>();
    ItemInstance to;
    if (!r.ok || !readItem(r, &to)) return false;
    Container* c = openNow(0);
    bool ok = false;
    if (c && i < c->getContainerSize()) {
        const ItemInstance* at = c->getItem(i);
        const ItemInstance now = at && !at->isNull() ? *at : ItemInstance();
        ItemInstance kind = now.isNull() ? to : now, was = kind;
        was.count = (short)count;
        const int n = (now.isNull() ? 0 : now.count) + (to.isNull() ? 0 : to.count) - count;
        if (itemHash(&now) == from) ok = true;
        else if (itemHash(&was) == from && !kind.isNull() && (to.isNull() || to.matches(&kind)) && n >= 0 && n <= kind.getMaxStackSize()) { ok = true; to = kind; to.count = (short)n; if (!n) to.setNull(); }
        if (ok) { c->setItem(i, to.isNull() ? 0 : &to); c->setChanged(); }
        P->slot[i] = 0;
    }
    if (!ok) S->refused = true;
    const unsigned char b[2] = { (unsigned char)i, ok };
    say(SLOT_IS, b, 2);
    return true;
}

void slotDenied(const ItemInstance& a, const ItemInstance& b) {
    LocalPlayer* me = g_level.players[0];
    ItemInstance out = a, in = b;
    if (!a.isNull() && !b.isNull() && a.matches(&b)) {
        out.count = (short)(a.count > b.count ? a.count - b.count : 0);
        in.count = (short)(b.count > a.count ? b.count - a.count : 0);
    }
    int n = out.isNull() ? 0 : out.count;
    auto take = [&](ItemInstance* it) {
        if (!n || !it || it->isNull() || !it->matches(&out)) return;
        const int k = it->count < n ? it->count : n;
        it->count -= (short)k; n -= k;
        if (it->count <= 0) it->setNull();
    };
    take(LceContainerScreen::s_hand);
    for (int i = me->inventory->getContainerSize() - 1; i >= 0 && n; i--) {
        ItemInstance* at = me->inventory->getItem(i);
        if (!at || at->isNull() || !at->matches(&out)) continue;
        ItemInstance left = *at;
        take(&left);
        if (left.isNull()) me->inventory->clearSlot(i); else me->inventory->setItem(i, &left);
    }
    for (Entity* e : g_level.entities)
        if (n && e->isItemEntity() && !(e->entityId & REMOTE) && !told(e) && !e->removed) { take(&((ItemEntity*)e)->item); if (((ItemEntity*)e)->item.isNull()) e->removed = true; }
    if (in.isNull()) return;
    me->inventory->add(in);
    if (!in.isNull()) me->drop(new ItemInstance(in), false);
}
bool guestSlotIs(Reader r) {
    const int i = r.get<unsigned char>();
    const bool ok = r.get<unsigned char>() != 0;
    if (!r.ok) return false;
    for (size_t k = 0; k < P->tries.size(); k++) {
        if (P->tries[k].slot != i) continue;
        const Play::Try t = P->tries[k];
        P->tries.erase(P->tries.begin() + k);
        if (!ok && g_level.players[0]) slotDenied(t.a, t.b);
        break;
    }
    return true;
}
bool readData(Reader r) {
    const int a = r.get<short>(), b = r.get<short>(), c = r.get<short>(), d = r.get<int>();
    TileEntity* te = 0;
    if (!openNow(&te) || !te) return r.ok;
    if (te->type == TE_FURNACE) { FurnaceTileEntity* f = (FurnaceTileEntity*)te; f->litTime = a; f->litDuration = b; f->tickCount = c; f->litFuel = d; }
    else if (te->type == TE_BREWING_STAND) ((BrewingStandTileEntity*)te)->brewTime = a;
    return r.ok;
}
bool hostOpen(Reader r) {
    P->ox = r.get<short>() + wireShift(); P->oy = r.get<unsigned char>(); P->oz = r.get<short>();
    const float dx = P->ox - S->pose.x, dy = P->oy - S->pose.y, dz = P->oz - S->pose.z;
    P->open = P->oy < WORLD_H && dx * dx + dy * dy + dz * dz < 100 &&
              guestPlayer() && guestPlayer()->isAllowedToUse(Tile::tiles[worldBlock(&g_world, P->ox, P->oy, P->oz)]);
    P->cart = -1;
    if (r.ok && r.n) {
        const int id = r.get<int>();
        Entity* e = id >= 0 ? hostFind(id) : 0;
        P->open = e && guestPlayer() && guestPlayer()->isAllowedToInteract(e) && e->distanceToSqr(S->pose.x, S->pose.y, S->pose.z) < 100;
        P->cart = P->open ? id : -1;
    }
    memset(P->slot, 0, sizeof P->slot);
    P->data = -1;
    return r.ok;
}

bool hostTile(Reader r) {
    const int x = r.get<short>() + wireShift(), y = r.get<unsigned char>(), z = r.get<short>();
    Tag0 t(readTag(r.p, r.n));
    if (!r.ok || !t.t) return false;
    const float dx = x - S->pose.x, dz = z - S->pose.z;
    if (!guestPlayer() || !guestPlayer()->isAllowedToBuild()) return true;
    if (y >= WORLD_H || dx * dx + dz * dz > 144 || !settled(x >> 4, z >> 4)) return true;
    TileEntity* te = g_level.getTileEntity(x, y, z);
    if (!te) return true;
    s_from = s_deaf = S;
    bool ok = true;
    if (te->type == TE_SIGN || te->type == TE_SKULL) {
        t.t->putInt("x", x); t.t->putInt("y", y); t.t->putInt("z", z);
        te->load(t.t);
    } else if (te->type == TE_BEACON) {
        BeaconTileEntity* b = (BeaconTileEntity*)te;
        b->updateShape();
        b->setPrimary(t.t->getInt("Primary")); b->setSecondary(t.t->getInt("Secondary"));
    } else if (te->type == TE_RECORD_PLAYER) {
        const int disc = t.t->getInt("Record"), now = isRecord((short)disc) ? disc : 0;
        int& was = ((RecordPlayerTileEntity*)te)->record;
        if (now != was) { was = now; guiPlayRecord(now ? now - ITEM_RECORD_13 : -1, x, y, z); }
        if (ComparatorTileEntity::count) comparatorSourceChanged(&g_world, x, y, z);
    } else if (te->type == TE_MUSIC) {
        MusicTileEntity* m = (MusicTileEntity*)te;
        m->note = (unsigned char)Mth::clamp((int)t.t->getByte("note"), 0, 24);
        m->playNote(&g_world, x, y, z);
    } else if (te->type == TE_MOB_SPAWNER) {
        Tag0 own;
        te->save(own.t);
        own.t->putString("EntityId", t.t->getString("EntityId"));
        te->load(own.t);
    } else ok = false;
    if (ok) { worldSlot(&g_world, x >> 4, z >> 4)->unsaved = true; netTileChanged(x, y, z); }
    s_from = s_deaf = 0;
    return true;
}

void sayBag(std::vector<unsigned char>& v) { P->bagOut.swap(v); P->bagOutAt = 0; }
bool bagHeld(Msg type, const unsigned char* body, int n) {
    if (!g_netClient || !P || type == BAG || type == PING || (P->bagOut.empty() && P->after.empty())) return false;
    const unsigned char head[HEAD] = { (unsigned char)type, (unsigned char)n, (unsigned char)(n >> 8) };
    P->after.insert(P->after.end(), head, head + HEAD);
    if (n) P->after.insert(P->after.end(), body, body + n);
    return true;
}
void bagPump() {
    while (!P->bagOut.empty() && room(MAX_BODY + 1024)) {
        unsigned char b[MAX_BODY];
        const size_t left = P->bagOut.size() - P->bagOutAt;
        const int n = (int)(left < MAX_BODY - 1 ? left : MAX_BODY - 1);
        const bool last = (size_t)n == left;
        b[0] = (last ? 1 : 0) | (P->bagAnswer ? 2 : 0);
        memcpy(b + 1, &P->bagOut[P->bagOutAt], n);
        if (!say(BAG, b, n + 1)) return;
        P->bagOutAt += n;
        if (last) std::vector<unsigned char>().swap(P->bagOut);
    }
    size_t at = 0;
    while (P->bagOut.empty() && at < P->after.size()) {
        const int n = HEAD + P->after[at + 1] + P->after[at + 2] * 256;
        if (!room(n)) break;
        memcpy(S->tx + S->txN, &P->after[at], n);
        S->txN += n; at += n;
    }
    if (at) P->after.erase(P->after.begin(), P->after.begin() + at);
}
bool readBag(Reader r) {
    const int how = r.get<unsigned char>();
    const bool last = (how & 1) != 0;
    if (!r.ok || P->bag.size() + r.n > BAG_MAX) return false;
    P->bag.insert(P->bag.end(), r.p, r.p + r.n);
    if (!last || g_netClient || s_listen < 0) return true;
    CompoundTag* t = P->bag.empty() ? 0 : readTag(&P->bag[0], (int)P->bag.size());
    std::vector<unsigned char>().swap(P->bag);
    if (!t) return false;

    const float at[5] = { S->pose.x - wireShift(), S->pose.y, S->pose.z, S->pose.yRot, (float)S->dim };
    LevelStorage::netBagKeep(S->name, S->owner, guestPlayer() ? guestPlayer()->m_uiGamePrivileges : P->rights, t, !S->hop && S->ready ? at : 0);
    if (!(how & 2)) return true;

    const unsigned char leaving = g_quitAfterSave;
    S->bagIn = !S->refused || !say(BAG_ASK, &leaving, 1);
    S->refused = false;
    return true;
}

void guestHandIn(bool leaving, bool answer) {
    if (leaving) closeGameScreens();
    if (P->open) slotsTick();
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (!(e->entityId & REMOTE) && !told(e) && !e->removed && !g_level.isLocalPlayer(e) && e->getEntityTypeId() != EntityTypes::IdFishingHook && e->getEntityTypeId()) netEntityTick(e);
    }
    P->bagAsked = 0;
    MemWriter w;
    LevelStorage::netBagWrite(w);
    if (w.buf.size() > BAG_MAX) return;
    const unsigned int h = hashOf(&w.buf[0], (int)w.buf.size());
    if (h == P->bagHash && !answer) return;
    P->bagHash = h;
    P->bagAnswer = answer;
    sayBag(w.buf);
}
void guestBag() {
    if (!S->ready || !P->bagOut.empty()) return;
    if (P->open) slotsTick();
    if (!P->after.empty()) return;
    if (P->bagAsked) { guestHandIn(P->bagAsked == 2, true); bagPump(); return; }
    if (!P->tries.empty()) return;
    if (s_tick % 20) return;
    Inventory* inv = g_level.players[0]->inventory;
    unsigned int h = 1;
    for (int i = 0; i < inv->getContainerSize(); i++) h = h * 16777619u ^ itemHash(inv->getItem(i));
    if (h == P->bagItems && s_tick % 200) return;
    P->bagItems = h;
    guestHandIn(false, false);
}

void rideTick(LocalPlayer* me) {
    if (P->sat && !me->riding) {
        P->sat = false;
        P->mount = -1;
        const unsigned char b = 0;
        say(STEER, &b, 1);
    }
    if (P->mount < 0) { if (me->riding) me->ride(0); P->sat = false; return; }
    if (!me->riding) { Entity* e = guestFind(P->mount); if (!e || e->rider) return; me->ride(e); P->sat = true; }
    if (me->xd == P->steerX && me->zd == P->steerZ) return;
    unsigned char b[9], *o = b;
    *o++ = 1; put(o, me->xd); put(o, me->zd);
    if (say(STEER, b, 9)) { P->steerX = me->xd; P->steerZ = me->zd; }
}
bool guestRide(Reader r) {
    const int id = r.get<int>();
    if (!r.ok || id < -1) return false;
    LocalPlayer* me = g_level.players[0];
    if (P->sat && id != P->mount && me->riding) { me->ride(0); P->sat = false; }
    P->mount = id;
    P->steerX = P->steerZ = 0;
    return true;
}
bool hostSteer(Reader r) {
    LocalPlayer* p = guestPlayer();
    const bool on = r.get<unsigned char>() != 0;
    if (!r.ok) return false;
    if (!on) { if (p && p->riding) { p->ride(0); S->steps = 0; } P->mount = -1; return true; }
    const float x = r.get<float>(), z = r.get<float>();
    if (!r.ok || !(fabsf(x) < 2) || !(fabsf(z) < 2)) return false;
    P->steerX = x; P->steerZ = z;
    return true;
}
bool guestTrade(Reader r) {
    const int id = r.get<int>();
    Entity* e = r.ok ? guestFind(id) : 0;
    LocalPlayer* me = g_level.players[0];
    if (!e || e->getEntityTypeId() != EntityTypes::IdVillager || guiContainerMenuOpen() || me->health <= 0) {
        unsigned char b[6], *o = b;
        put<int>(o, id); put<short>(o, -1);
        say(TRADE, b, 6);
        return r.ok;
    }
    ((Villager*)e)->setTradingPlayer(me);
    guiOpenTrading((Villager*)e);
    return true;
}
bool hostTrade(Reader r) {
    const int id = r.get<int>(), offer = r.get<short>();
    if (!r.ok || offer < -1) return false;
    Entity* e = id >= 0 ? hostFind(id) : 0;
    LocalPlayer* p = guestPlayer();
    if (!e || !p || e->getEntityTypeId() != EntityTypes::IdVillager || ((Villager*)e)->getTradingPlayer() != (Player*)p) return true;
    Villager* v = (Villager*)e;
    if (offer < 0) { v->setTradingPlayer(0); return true; }
    MerchantRecipeList* list = v->getOffers(p);
    if (offer < (int)list->size() && !list->at(offer)->isDeprecated()) v->notifyTrade(list->at(offer));
    return true;
}

void mateFree(int k);

int skinBody(int who) { return g_netHost ? S->place + 1 : who + 1; }
bool saySkin(int who, const char* option) {
    unsigned char b[98], *o = b;
    *o++ = (unsigned char)who; putText(o, option, 96);
    if (!say(SKIN, b, (int)(o - b))) return false;
    P->skinWanted &= (unsigned short)~(1u << who);
    if (P->skinOutWho == who) P->skinOut.clear();
    return true;
}
void skinTick() {
    const char* mine = skinNetOption();
    if (strcmp(mine, S->skinSaid) && saySkin(0, mine)) strcpy(S->skinSaid, mine);
    for (int who = 0; who <= (g_netHost ? 0 : MATES); who++) {
        const unsigned char b = (unsigned char)who;
        if (!(P->skinAsked >> who & 1) && skinNetMissing(skinBody(who)) && say(SKIN_ASK, &b, 1)) P->skinAsked |= (unsigned short)(1u << who);
    }
    for (int who = 0; P->skinWanted && P->skinOut.empty() && who <= NET_GUESTS; who++) {
        if (!(P->skinWanted >> who & 1)) continue;
        const int got = who && !s_all[who - 1] ? -1 : skinNetPack(who, P->skinOut);
        if (!got) continue;
        unsigned char none[5] = { (unsigned char)who, 0, 0, 0, 0 };
        if (got < 0 && !say(SKIN_DATA, none, 5)) return;
        P->skinWanted &= (unsigned short)~(1u << who);
        P->skinOutWho = who; P->skinOutAt = 0;
    }
    while (!P->skinOut.empty() && S->txN < TX / 2) {
        unsigned char b[MAX_BODY], *o = b;
        const int all = (int)P->skinOut.size();
        int n = all - P->skinOutAt;
        if (n > MAX_BODY - 5) n = MAX_BODY - 5;
        *o++ = (unsigned char)P->skinOutWho; put<unsigned short>(o, (unsigned short)all); put<unsigned short>(o, (unsigned short)P->skinOutAt);
        memcpy(o, &P->skinOut[P->skinOutAt], n);
        if (!say(SKIN_DATA, b, n + 5)) break;
        P->skinOutAt += n;
        if (P->skinOutAt == all) std::vector<unsigned char>().swap(P->skinOut);
    }
}
bool readSkin(int type, Reader r) {
    const int who = r.get<unsigned char>();
    if (!r.ok) return false;
    if (type == SKIN_ASK) {
        if (who > (g_netHost ? NET_GUESTS : 0)) return false;
        P->skinWanted |= (unsigned short)(1u << who);
        return true;
    }
    if (who > (g_netHost ? 0 : MATES)) return false;
    if (type == SKIN) {
        char skin[96];
        r.text(skin, sizeof skin);
        if (!r.ok || strstr(skin, "..")) return false;
        if (who && !S->mate[who - 1]) return true;
        if (!who) { strcpy(S->skin, skin); S->skinVer++; }
        P->skinAsked &= (unsigned short)~(1u << who);
        if (P->skinInWho == who) P->skinInN = 0;
        skinNetSet(skinBody(who), skin);
        return true;
    }
    const int all = r.get<unsigned short>(), at = r.get<unsigned short>();
    if (!r.ok || all > SKIN_NET_MAX) return false;
    if (!all) { skinNetGive(skinBody(who), 0, 0); return true; }
    if (!at) { P->skinIn.clear(); P->skinInWho = who; P->skinInN = all; }
    if (!r.n || P->skinInWho != who || P->skinInN != all || at != (int)P->skinIn.size() || at + r.n > all) return true;
    P->skinIn.insert(P->skinIn.end(), r.p, r.p + r.n);
    if ((int)P->skinIn.size() < all) return true;
    skinNetGive(skinBody(who), &P->skinIn[0], all);
    std::vector<unsigned char>().swap(P->skinIn);
    P->skinInN = 0;
    return true;
}

unsigned int lookOf(const LocalPlayer* p) { return (p->effectColor & 0xFFFFFF) | (p->invisible || p->hasInvisiblePrivilege() ? 1u << 24 : 0) | (p->effectsAmbient ? 1u << 25 : 0); }
bool sayLook(int who, unsigned int look) {
    unsigned char b[5], *o = b;
    *o++ = (unsigned char)who; put<unsigned int>(o, look);
    return say(LOOK, b, 5);
}
void lookTick() {
    const unsigned int now = lookOf(g_level.players[0]);
    if (now != P->look && sayLook(0, now)) P->look = now;
}
bool readLook(Reader r) {
    const int who = r.get<unsigned char>();
    const unsigned int look = r.get<unsigned int>();
    if (!r.ok || who > (g_netHost ? 0 : MATES)) return false;
    LocalPlayer* p = g_netHost ? guestPlayer() : !who ? hostBody() : S->mate[who - 1] ? bodyAt(S->mate[who - 1]->body, S->mate[who - 1]->pose) : 0;
    if (p) { p->effectColor = look & 0xFFFFFF; p->invisible = look >> 24 & 1; p->effectsAmbient = look >> 25 & 1; }
    return true;
}

unsigned int ownRights(unsigned int have) {
    const auto bit = [](int p) { return 1u << p; };
    unsigned int own = 0;
    if (have & bit(Player::ePlayerGamePrivilege_CanToggleFly)) own |= bit(Player::ePlayerGamePrivilege_CanFly);
    if (have & bit(Player::ePlayerGamePrivilege_CanToggleClassicHunger)) own |= bit(Player::ePlayerGamePrivilege_ClassicHunger);
    if (have & bit(Player::ePlayerGamePrivilege_CanToggleInvisible)) own |= bit(Player::ePlayerGamePrivilege_Invisible) | bit(Player::ePlayerGamePrivilege_Invulnerable);
    return own;
}
bool hostRights(Reader r) {
    const unsigned int said = r.get<unsigned int>();
    LocalPlayer* p = guestPlayer();
    if (!r.ok || !p) return r.ok;
    const unsigned int own = gameOption(HOST_PRIVILEGES) ? ownRights(p->m_uiGamePrivileges) : 0;
    p->m_uiGamePrivileges = (p->m_uiGamePrivileges & ~own) | (said & own);
    P->rights = said;
    return true;
}
bool guestRights(Reader r) {
    const unsigned int now = r.get<unsigned int>();
    const int options = r.get<int>(), rules = r.get<int>();
    if (!r.ok) return false;
    S->options = options; S->rules = rules;
    LocalPlayer* me = g_level.players[0];
    if (g_worldBuilt) gameOptionsActivate(options, rules, 0);
    if (g_worldBuilt && P->rightsTold && me) gamePrivilegesSay(P->rights, now);
    P->rights = now;
    P->rightsTold = true;
    if (me) me->m_uiGamePrivileges = now;
    return true;
}
void rightsTick() {
    if (g_netClient) {
        LocalPlayer* me = g_level.players[0];
        unsigned char b[4], *o = b;
        if (!P->rightsTold || me->m_uiGamePrivileges == P->rights) return;
        put<unsigned int>(o, me->m_uiGamePrivileges);
        if (say(RIGHTS, b, 4)) P->rights = me->m_uiGamePrivileges;
        return;
    }
    LocalPlayer* p = guestPlayer();
    if (!p || (P->rightsTold && P->rights == p->m_uiGamePrivileges && P->options == gameOptionsBits() && P->rules == gameRulesBits())) return;
    unsigned char b[12], *o = b;
    put<unsigned int>(o, p->m_uiGamePrivileges); put<int>(o, gameOptionsBits()); put<int>(o, gameRulesBits());
    if (!say(RIGHTS, b, 12)) return;
    P->rights = p->m_uiGamePrivileges; P->options = gameOptionsBits(); P->rules = gameRulesBits();
    P->rightsTold = true;
}
void sayEffect(int id, int amp, int ticks, bool ambient) {
    unsigned char b[7], *o = b;
    *o++ = (unsigned char)id; *o++ = (unsigned char)amp; put<int>(o, ticks); *o++ = ambient;
    say(EFFECT, b, 7);
}

enum { FX_BYTES = 12, FX_MOST = 40 };
float fxScale(int kind) { return kind == FX_ENDER || kind == FX_MOB_DEATH || kind == FX_HEART_BURST ? 8 : 64; }
void fxTick() {
    unsigned char b[FX_BYTES * FX_MOST], *o = b;
    if (S->txN > TX / 4) return;
    for (const Fx& f : s_fx) {
        const float dx = f.v[0] - S->pose.x, dy = f.v[1] - S->pose.y, dz = f.v[2] - S->pose.z;
        const float far = f.kind == FX_EXPLOSION || f.kind == FX_LARGE_EXPLODE || f.kind == FX_FIREWORK ? 64 : 16;
        if (f.maker == S || !inTheirs(f.v[0]) || dx * dx + dy * dy + dz * dz > far * far) continue;
        *o++ = f.kind;
        put<short>(o, (short)((f.v[0] - wireShift()) * 8)); put<short>(o, (short)(f.v[1] * 64)); put<short>(o, (short)(f.v[2] * 8));
        for (int i = 3; i < 6; i++) { const int n = (int)floorf(f.v[i] * (f.kind == FX_POTION_SPLASH ? 64 : fxScale(f.kind)) + .5f); *o++ = (unsigned char)(f.kind == FX_POTION_SPLASH ? n : Mth::clamp(n, -127, 127)); }
        put<unsigned short>(o, f.d);
        if (o - b == sizeof b) break;
    }
    if (o > b) say(FX, b, (int)(o - b));
}
bool readFx(Reader r) {
    if (r.n % FX_BYTES || r.n > FX_BYTES * FX_MOST) return false;
    while (r.n) {
        const int kind = r.get<unsigned char>();
        const float x = r.get<short>() / 8.0f, y = r.get<short>() / 64.0f, z = r.get<short>() / 8.0f;
        float v[3];
        for (float& f : v) { const int n = r.get<unsigned char>(); f = (kind == FX_POTION_SPLASH ? n : (signed char)n) / fxScale(kind); }
        const int d = r.get<unsigned short>();
        if (!g_worldBuilt) continue;
        if (kind != FX_FIREWORK) { particlesReplay(&g_world, kind, x, y, z, v[0], v[1], v[2], d); continue; }
        for (Entity* e : g_level.entities)
            if (!e->removed && e->getEntityTypeId() == EntityTypes::IdFireworkRocket && fabsf(e->x - x) + fabsf(e->z - z) < 4 && fabsf(e->y - y) < 12) { particlesFirework(x, y, z, v[0], v[1], v[2], ((FireworkRocket*)e)->firework); break; }
    }
    return true;
}

void crackTick() {
    for (int i = 0; i <= (g_netHost ? (int)Level::MAX_TILE_CRACKS : 0); i++) {
        Crack now = { 0, 0, 0, 255 };
        if (!i) { if (g_mining.active) now = { (short)(g_mining.x - wireShift()), (short)g_mining.z, (unsigned char)g_mining.y, (unsigned char)(g_mining.progress * 10) }; }
        else { const Level::TileCrack& c = g_level.tileCracks[i - 1]; if (c.id && c.id != -1 - S->place) now = { (short)(c.x - wireShift()), (short)c.z, (unsigned char)c.y, (unsigned char)c.progress }; }
        const float dx = now.x + wireShift() - S->pose.x, dy = now.y - S->pose.y, dz = now.z - S->pose.z;
        if (now.stage > 9 || (g_netHost && (!inTheirs((float)(now.x + wireShift())) || dx * dx + dy * dy + dz * dz > 32 * 32))) now = { 0, 0, 0, 255 };
        Crack& was = P->cracks[i];
        if (now.x == was.x && now.y == was.y && now.z == was.z && now.stage == was.stage) continue;
        unsigned char b[7], *o = b;
        *o++ = (unsigned char)i; put<short>(o, now.x); *o++ = now.y; put<short>(o, now.z); *o++ = now.stage;
        if (!say(CRACK, b, 7)) return;
        was = now;
    }
}
bool readCrack(Reader r) {
    const int i = r.get<unsigned char>(), x = r.get<short>() + wireShift(), y = r.get<unsigned char>(), z = r.get<short>();
    int stage = r.get<unsigned char>();
    if (!r.ok || i > (g_netHost ? 0 : (int)Level::MAX_TILE_CRACKS) || y >= WORLD_H) return false;
    const float dx = x - S->pose.x, dy = y - S->pose.y, dz = z - S->pose.z;
    if (g_netHost && dx * dx + dy * dy + dz * dz > 12 * 12) stage = 255;
    g_level.destroyTileProgress(-1 - (g_netHost ? S->place : i), x, y, z, stage > 9 ? -1 : stage);
    return true;
}
bool s_hearing = false;
void sayBroke(int x, int y, int z, int id, int data) {
    const float dx = x - S->pose.x, dy = y - S->pose.y, dz = z - S->pose.z;
    if (g_netHost && (!inTheirs((float)x) || dx * dx + dy * dy + dz * dz > 32 * 32)) return;
    if (S->txN > TX / 2) return;
    unsigned char b[7], *o = b;
    put<short>(o, (short)(x - wireShift())); *o++ = (unsigned char)y; put<short>(o, (short)z); *o++ = (unsigned char)id; *o++ = (unsigned char)data;
    say(BROKE, b, 7);
}
bool readBroke(Reader r) {
    const int x = r.get<short>() + wireShift(), y = r.get<unsigned char>(), z = r.get<short>(), id = r.get<unsigned char>(), data = r.get<unsigned char>() & 15;
    if (!r.ok || y >= WORLD_H) return false;
    if (!id || !Tile::tiles[id] || !g_worldBuilt) return true;
    if (g_netHost) {
        const float dx = x - S->pose.x, dy = y - S->pose.y, dz = z - S->pose.z;
        if (dx * dx + dy * dy + dz * dz > 12 * 12) return true;
        s_deaf = S;
        particlesDestroyBlock(&g_world, x, y, z, (unsigned char)id, (unsigned char)data);
        playTileBreakSound(id, x, y, z);
        s_deaf = 0;
        return true;
    }
    s_hearing = true;
    particlesDestroyBlock(&g_world, x, y, z, (unsigned char)id, (unsigned char)data);
    s_hearing = false;
    return true;
}
void hostMates() {
    for (Session* o : s_all) {
        if (!o) continue;
        Told& t = S->mates[o->place];
        if (o == S || !o->ready || t.id == o->id) continue;
        if (t.id) continue;
        unsigned char b[2 + NAME + 97], *w = b;
        *w++ = (unsigned char)o->place; *w++ = 1;
        putText(w, o->name, NAME); putText(w, o->skin, 96);
        if (!say(MATE, b, (int)(w - b))) return;
        memset(&t, 0, sizeof t);
        t.id = o->id; t.skinVer = o->skinVer;
        sayPose(o->me, true, &t.pose, o->place);
    }
    for (int k = 0; k < NET_GUESTS; k++) {
        Told& t = S->mates[k];
        if (!t.id) continue;
        Session* o = s_all[k];
        if (!o || o->id != t.id) {
            const unsigned char b[2] = { (unsigned char)k, 0 };
            if (say(MATE, b, 2)) t.id = 0;
            continue;
        }
        if (t.look != lookOf(o->me) && sayLook(k + 1, lookOf(o->me))) t.look = lookOf(o->me);
        if (t.skinVer != o->skinVer && saySkin(k + 1, o->skin)) t.skinVer = o->skinVer;
        if (S->txN > TX / 2) continue;
        sayPose(o->me, false, &t.pose, k);
        sayGear(o->me, t.gear, k);
    }
}
bool guestMate(int type, Reader r) {
    const int k = r.get<unsigned char>();
    if (!r.ok || k >= MATES) return false;
    Mate*& m = S->mate[k];
    if (type == MATE) {
        mateFree(k);
        if (!r.get<unsigned char>()) return r.ok;
        char skin[96];
        m = new (std::nothrow) Mate();
        if (!m) return true;
        r.text(m->name, NAME);
        r.text(skin, sizeof skin);
        if (!r.ok || strstr(skin, "..")) return false;
        skinNetSet(k + 2, skin);
        P->skinAsked &= (unsigned short)~(2u << k);
        return true;
    }
    if (!m) return true;
    if (type == MATE_MOVE) { m->steps = 3; return readPose(r, &m->pose); }
    return readGear(r, bodyAt(m->body, m->pose));
}

void playTick() {
    if (!S->ready) return;
    LocalPlayer* me = g_level.players[0];
    rightsTick();
    sayGear(me);
    skinTick();
    lookTick();
    crackTick();
    if (g_netHost) fxTick();
    if (P->open) slotsTick();
    if (g_netHost) {
        LocalPlayer* p = guestPlayer();
        const int on = p && p->riding && !p->riding->removed ? p->riding->entityId : -1;
        if (on != P->mount) {
            unsigned char b[4], *o = b;
            put<int>(o, on);
            if (say(RIDE, b, 4)) { P->mount = on; P->steerX = P->steerZ = 0; }
        }
        if (s_tick % 3 == 0) hostEntities();
        hostMates();
    } else {
        if (P->lostWait > 0) P->lostWait--;
        rideTick(me);
        if (P->open && !guiContainerMenuOpen()) {
            slotsTick();
            P->open = false;
            unsigned char b[5] = { 0, 0, 255, 0, 0 };
            say(OPEN, b, 5);
        }
        guestBag();
    }
}

void dropLine(LocalPlayer* p) { if (p && p->fishing) { FishingHook* h = p->fishing; h->remove(); h->owner = 0; p->fishing = 0; } }
void lineTo(LocalPlayer* p, const Pose& to) {
    if (!(to.flags & LINE) || (to.flags & AWAY)) { dropLine(p); return; }
    if (!p->fishing) {
        if (!Entity::hasFreeSlot()) return;
        FishingHook* h = new FishingHook(&g_level);
        h->shown = true; h->owner = p;
        h->setPos(to.line[0], to.line[1], to.line[2]);
        h->xOld = h->x; h->yOld = h->y; h->zOld = h->z;
        h->toX = h->x; h->toY = h->y; h->toZ = h->z;
        p->fishing = h;
        g_level.addEntity(h);
    }
    p->fishing->toX = to.line[0]; p->fishing->toY = to.line[1]; p->fishing->toZ = to.line[2];
}
int poseFlags(LocalPlayer* p) {
    bool full = true;
    Inventory* inv = p->inventory;
    for (int i = inv->firstGridSlot(); i < inv->getContainerSize() && full; i++) { const ItemInstance* it = inv->getItem(i); full = it && !it->isNull(); }
    return (p->sneaking ? 1 : 0) | (p->health <= 0 ? 2 : 0) | (p->swingOdd ? 4 : 0) | (inv->isCreative() ? 8 : 0) | (full ? 16 : 0) |
           (p->fishing ? LINE : 0) | (p->isUsingItem() ? USING : 0) | (p->isSprinting() && !p->isInWater() ? SPRINT : 0) | (p->sleeping ? ASLEEP : 0) | (p->isOnFire() ? 32 : 0) | (p->hurtTime > 0 ? 64 : 0) |
           (g_netHost && !inTheirs(p->x) ? AWAY : 0) | (g_netHost && p->riding ? SEATED : 0);
}
void poseFlagsTo(LocalPlayer* p, int f, bool& swing) {
    p->sneaking = (f & 1) != 0;
    p->health = f & 2 ? 0 : p->getMaxHealth();
    if (!(f & 2)) p->deathTime = 0;
    else if (p->deathTime < 20) p->deathTime++;
    if (((f & 4) != 0) != swing) { p->swing(); swing = !swing; }
    if (g_netClient) p->riding = f & SEATED ? (Entity*)p : 0;
    p->updateAttackAnim();
    ItemInstance* inHand = p->inventory->getSelected();
    Item* used = f & USING && inHand && !inHand->isNull() ? inHand->getItem() : 0;
    if (!used || !used->getUseAnimation()) p->stopUsingItem();
    else if (!p->isUsingItem() || !p->getUseItem()->matches(inHand)) p->startUsingItem(*inHand, used->getMaxUseDuration());
    else if (p->useItemDuration > 1 && --p->useItemDuration <= 25 && !(p->useItemDuration & 3)) p->spawnEatParticles(inHand, 5);
    if ((f & ASLEEP) && !p->sleeping) { p->bedX = Mth::floor(p->x); p->bedY = Mth::floor(p->y - p->heightOffset); p->bedZ = Mth::floor(p->z); p->sleepCounter = 0; }
    p->sleeping = (f & ASLEEP) != 0;
    p->sleepCounter = (short)(!p->sleeping ? 0 : p->sleepCounter < Player::SLEEP_DURATION ? p->sleepCounter + 1 : p->sleepCounter);
    p->onFire = f & 32 ? 20 : 0;
    if ((f & 64) && p->hurtTime <= 0) p->hurtTime = p->hurtDuration = 10;
    else if (p->hurtTime > 0) p->hurtTime--;
    if (g_netHost && P->creative != ((f & 8) != 0)) {
        P->creative = !P->creative;
        p->inventory->reinit(P->creative);
        setSlot0(p, P->held);
    }
    if (g_netHost) P->full = (f & 16) != 0;
}
