
void comparatorSourceChanged(World* w, int x, int y, int z) {
    const int from = worldBlock(w, x, y, z);
    for (int f = 2; f < 6; f++) {
        int cx = x + redstone::SX[f], cz = z + redstone::SZ[f];
        if (worldBlock(w, cx, y, cz) != BLOCK_COMPARATOR) {
            if (!redstone::solidBlocking(w, cx, y, cz)) continue;
            cx += redstone::SX[f]; cz += redstone::SZ[f];
            if (worldBlock(w, cx, y, cz) != BLOCK_COMPARATOR) continue;
        }
        Tile::tiles[BLOCK_COMPARATOR]->neighborChanged(w, cx, y, cz, from);
    }
}

struct RedstoneBlockTile : Tile {
    RedstoneBlockTile(unsigned char i) : Tile(i, Material::metal) {}
    bool isSignalSource() { return true; }
    bool getSignal(World*, int, int, int, int) { return true; }
};

struct WeightedPlateTile : PressurePlateTile {
    const int maxWeight;
    WeightedPlateTile(unsigned char i, int maxWeight)
        : PressurePlateTile(i, Material::metal, everything), maxWeight(maxWeight) {}
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(id == BLOCK_PRESSURE_PLATE_GOLD ? TEX_blockGold : TEX_blockIron, col, row);
    }
    int getTickDelay() { return 10; }

    int strengthHere(int x, int y, int z) {
        const float b = 2 / 16.0f;
        static EntityList drops;
        g_level.getEntitiesOfType(EntityTypes::IdItemEntity, AABB(x + b, y, z + b, x + 1 - b, y + 0.25f, z + 1 - b), drops);
        int n = 0;
        for (size_t i = 0; i < drops.size(); i++) n += ((ItemEntity*)drops[i])->item.count;
        if (n > maxWeight) n = maxWeight;
        return (n * 15 + maxWeight - 1) / maxWeight;
    }
    void check(World* w, int x, int y, int z, int was) {
        const int now = strengthHere(x, y, z);
        if (now != was) {
            worldSetData(w, x, y, z, (unsigned char)now);
            worldUpdateNeighborsAt(w, x, y, z, id);
            worldUpdateNeighborsAt(w, x, y - 1, z, id);
            if (!now != !was) {
                worldRebuildAroundNow(w, x, y, z);
                redstone::click(x, y, z, 0.1f, now ? 0.6f : 0.5f);
            }
        }
        if (now) worldScheduleTick(w, x, y, z, id, getTickDelay());
    }
    void tick(World* w, int x, int y, int z) {
        const int was = worldData(w, x, y, z);
        if (was > 0) check(w, x, y, z, was);
    }
    void entityInside(World* w, int x, int y, int z, Entity* e) {

        if (e && e->isItemEntity() && worldData(w, x, y, z) == 0) check(w, x, y, z, 0);
    }
    int getSignalStrength(World* w, int x, int y, int z, int) { return worldData(w, x, y, z); }
    int getDirectStrength(World* w, int x, int y, int z, int dir) { return dir == 1 ? worldData(w, x, y, z) : 0; }
};

struct DaylightSensorTile : Tile {
    DaylightSensorTile(unsigned char i) : Tile(i, Material::wood, false) {
        shape = SHAPE_REDSTONE_BLOCK; cube = false; scheduledTick = true;
    }
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(f == F_TOP ? TEX_daylightDetector_top : TEX_daylightDetector_side, col, row);
    }
    int getTickDelay() { return 20; }
    void onPlace(World* w, int x, int y, int z) { scheduleNext(w, x, y, z); }
    void scheduleNext(World* w, int x, int y, int z) {
        if (dimHasCeiling()) return;
        worldScheduleTick(w, x, y, z, id, 20 - (int)(w->time % 20));
    }
    static int strengthOf(int sky, float timeOfDay) {
        const float PI = 3.14159265f;
        float a = timeOfDay * 2 * PI;
        a += ((a < PI ? 0.0f : 2 * PI) - a) * 0.2f;
        int s = (int)floorf(sky * cosf(a) + 0.5f);
        return s < 0 ? 0 : s > 15 ? 15 : s;
    }
    void tick(World* w, int x, int y, int z) {
        const int was = worldData(w, x, y, z);
        const int now = strengthOf(lightLayerGet(w, 0, x, y, z) - g_skyDarken, worldTimeOfDay(w->dayTime, 1.0f));
        if (now != was) {
            worldSetData(w, x, y, z, (unsigned char)now);
            worldUpdateNeighborsAt(w, x, y, z, id);
        }
        scheduleNext(w, x, y, z);
    }
    bool isSignalSource() { return true; }
    bool getSignal(World* w, int x, int y, int z, int) { return worldData(w, x, y, z) > 0; }
    int getSignalStrength(World* w, int x, int y, int z, int) { return worldData(w, x, y, z); }
};

struct ComparatorTile : DiodeTile {
    static const int SUBTRACT = 4, POWERED = 8;
    ComparatorTile(unsigned char i) : DiodeTile(i, false) {}
    int getTileEntityType() { return TE_COMPARATOR; }
    void animateTick(World*, int, int, int) {}
    void getTexture(unsigned char data, int face, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (face == F_TOP) setTex((data & POWERED) ? TEX_comparator_lit : TEX_comparator, col, row);
        else DiodeTile::getTexture(data, face, col, row, tint);
    }
    static ComparatorTileEntity* cte(int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        return te && te->type == TE_COMPARATOR ? (ComparatorTileEntity*)te : 0;
    }

    static int inputFace(int data) { static const int F[4] = { 3, 4, 2, 5 }; return F[data & DIRECTION_MASK]; }
    static int opposite(int face) { return face ^ 1; }

    static int inputStrength(World* w, int x, int y, int z, int data) {
        const int f = inputFace(data);
        int bx = x + redstone::SX[f], bz = z + redstone::SZ[f];
        int in = redstone::strengthFrom(w, bx, y, bz, f);
        unsigned char b = worldBlock(w, bx, y, bz);
        if (b == BLOCK_REDSTONE_WIRE && worldData(w, bx, y, bz) > in) in = worldData(w, bx, y, bz);
        if (!b) return in;
        int seen = Tile::tiles[b]->getAnalogOutput(w, bx, y, bz);
        if (seen < 0 && in < 15 && redstone::solidBlocking(w, bx, y, bz)) {
            bx += redstone::SX[f]; bz += redstone::SZ[f];
            b = worldBlock(w, bx, y, bz);
            if (b) seen = Tile::tiles[b]->getAnalogOutput(w, bx, y, bz);
        }
        return seen < 0 ? in : seen;
    }
    static int sideStrength(World* w, int x, int y, int z, int data) {
        const int f = inputFace(data);
        int best = 0;
        for (int k = 0; k < 2; k++) {
            const int s = (f < 4 ? 4 : 2) + k;
            const int sx = x + redstone::SX[s], sz = z + redstone::SZ[s];
            const unsigned char b = worldBlock(w, sx, y, sz);
            if (!b || !Tile::tiles[b]->isSignalSource()) continue;
            const int p = b == BLOCK_REDSTONE_WIRE ? worldData(w, sx, y, sz)
                                                   : Tile::tiles[b]->getDirectStrength(w, sx, y, sz, s);
            if (p > best) best = p;
        }
        return best;
    }

    static int outputOf(int data, int in, int side, bool* lit) {
        *lit = in >= 15 || (in > 0 && (side == 0 || in >= side));
        if (!(data & SUBTRACT)) return in;
        return in > side ? in - side : 0;
    }
    static int calculate(World* w, int x, int y, int z, int data, bool* lit) {
        const int in = inputStrength(w, x, y, z, data);
        return outputOf(data, in, in ? sideStrength(w, x, y, z, data) : 0, lit);
    }

    void neighborChanged(World* w, int x, int y, int z, int) {
        if (!canSurvive(w, x, y, z)) { redstone::popTile(w, x, y, z); return; }
        const int data = worldData(w, x, y, z);
        const ComparatorTileEntity* t = cte(x, y, z);
        if (!t) return;
        bool lit;
        const int out = calculate(w, x, y, z, data, &lit);
        if (out != t->output || lit != ((data & POWERED) != 0)) worldScheduleTick(w, x, y, z, id, 2);
    }
    void tick(World* w, int x, int y, int z) { refresh(w, x, y, z); }
    void refresh(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        ComparatorTileEntity* t = cte(x, y, z);
        if (!t) return;
        bool lit;
        const int out = calculate(w, x, y, z, data, &lit), was = t->output;
        t->output = out;
        if (was == out && (data & SUBTRACT) && lit == ((data & POWERED) != 0)) return;
        if (lit != ((data & POWERED) != 0)) worldSetData(w, x, y, z, (unsigned char)(data ^ POWERED));
        else if (was == out) return;
        notifyOutput(w, x, y, z, data);
    }

    void notifyOutput(World* w, int x, int y, int z, int data) {
        const int f = opposite(inputFace(data));
        const int ox = x + redstone::SX[f], oz = z + redstone::SZ[f];
        worldNeighborChanged(w, ox, y, oz, id);
        for (int k = 0; k < 6; k++)
            if (k != opposite(f)) worldNeighborChanged(w, ox + redstone::SX[k], y + redstone::SY[k], oz + redstone::SZ[k], id);
    }
    bool use(World* w, int x, int y, int z, Player*) {
        const int data = worldData(w, x, y, z) ^ SUBTRACT;
        redstone::click(x, y, z, 0.5f, (data & SUBTRACT) ? 0.55f : 0.5f);
        worldSetData(w, x, y, z, (unsigned char)data);
        refresh(w, x, y, z);
        return true;
    }
    void setPlacedBy(World* w, int x, int y, int z, Player* by) {
        if (!by) return;
        const int dir = (((int)floorf(by->yRot * 4 / 360 + 0.5f) & 3) + 2) % 4;
        worldSetData(w, x, y, z, (unsigned char)dir);
        bool lit;
        calculate(w, x, y, z, dir, &lit);
        if (lit) worldScheduleTick(w, x, y, z, id, 1);
    }
    void onPlace(World* w, int x, int y, int z) {
        g_level.setTileEntity(x, y, z, TileEntityFactory::createTileEntity(TE_COMPARATOR));
        updateAll(w, x, y, z);
    }
    void onRemove(World* w, int x, int y, int z) {
        g_level.removeTileEntity(x, y, z);
        notifyOutput(w, x, y, z, worldData(w, x, y, z));
    }
    void destroy(World*, int, int, int, int) {}

    int getSignalStrength(World* w, int x, int y, int z, int dir) {
        const int data = worldData(w, x, y, z);
        if (!(data & POWERED) || dir != inputFace(data)) return 0;
        const ComparatorTileEntity* t = cte(x, y, z);
        return t ? t->output : 0;
    }
    int getDirectStrength(World* w, int x, int y, int z, int dir) { return getSignalStrength(w, x, y, z, dir); }
    bool getSignal(World* w, int x, int y, int z, int dir) { return getSignalStrength(w, x, y, z, dir) > 0; }
    bool getDirectSignal(World* w, int x, int y, int z, int dir) { return getSignalStrength(w, x, y, z, dir) > 0; }
    Drop getResource(int) { return { ITEM_COMPARATOR, 1, 0 }; }
};

struct TrappedChestTile : ChestTile {
    TrappedChestTile(unsigned char i) : ChestTile(i) {}
    static int viewers(int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (!te || te->type != TE_CHEST) return 0;
        const int n = ((ChestTileEntity*)te)->openStateOwner()->openCount;
        return n > 15 ? 15 : n;
    }
    bool isSignalSource() { return true; }
    int getSignalStrength(World*, int x, int y, int z, int) { return viewers(x, y, z); }
    int getDirectStrength(World*, int x, int y, int z, int dir) { return dir == 1 ? viewers(x, y, z) : 0; }
    bool getSignal(World*, int x, int y, int z, int) { return viewers(x, y, z) > 0; }
    bool getDirectSignal(World*, int x, int y, int z, int dir) { return dir == 1 && viewers(x, y, z) > 0; }
};

struct HopperTile : EntityTile {
    static const int LOCKED = 8;
    HopperTile(unsigned char i) : EntityTile(i, Material::metal, false) { shape = SHAPE_REDSTONE; cube = false; }
    int getTileEntityType() { return TE_HOPPER; }
    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(f == F_TOP ? TEX_hopper_top : TEX_hopper, col, row);
    }

    int getAABB(const World*, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        const float t = 0.125f;
        const float B[5][6] = {
            { 0, 0, 0, 1, 0.625f, 1 },
            { 0, 0, 0, t, 1, 1 }, { 0, 0, 0, 1, 1, t },
            { 1 - t, 0, 0, 1, 1, 1 }, { 0, 0, 1 - t, 1, 1, 1 },
        };
        for (int i = 0; i < 5; i++)
            out[i] = BlockAABB{ x + B[i][0], y + B[i][1], z + B[i][2], x + B[i][3], y + B[i][4], z + B[i][5] };
        return 5;
    }
    int getPlacedOnFaceDataValue(World*, int, int, int, int f, float, float, float, int) {
        const int face = redstone::lceFace(f) ^ 1;
        return face == 1 ? 0 : face;
    }
    HopperTileEntity* hte(int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        return te && te->type == TE_HOPPER ? (HopperTileEntity*)te : 0;
    }
    void updateLock(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        const bool lock = worldHasNeighborSignal(w, x, y, z);
        if (lock != ((data & LOCKED) != 0)) worldSetData(w, x, y, z, (unsigned char)(data ^ LOCKED));
    }
    void onPlace(World* w, int x, int y, int z) { EntityTile::onPlace(w, x, y, z); updateLock(w, x, y, z); }
    void setPlacedBy(World* w, int x, int y, int z, Player*) { updateLock(w, x, y, z); }
    void neighborChanged(World* w, int x, int y, int z, int) { updateLock(w, x, y, z); }
    bool use(World*, int x, int y, int z, Player*) {
        if (HopperTileEntity* t = hte(x, y, z)) guiOpenContainer(t);
        return true;
    }
    void onRemove(World* w, int x, int y, int z) {
        if (HopperTileEntity* t = hte(x, y, z)) spillHandfuls(t, x, y, z);
        EntityTile::onRemove(w, x, y, z);
    }
};

struct DropperTile : DispenserTile {
    static const int TRIGGERED = 8;
    DropperTile(unsigned char i) : DispenserTile(i) {}
    int getTileEntityType() { return TE_DROPPER; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        const int dir = data & 7;
        if (redstone::lceFace(f) != dir) { DispenserTile::getTexture(data, f, col, row, tint); return; }
        *tint = 0xFFFFFFFFu;
        setTex(dir < 2 ? TEX_dropper_front_vertical : TEX_dropper_front, col, row);
    }

    void neighborChanged(World* w, int x, int y, int z, int) {
        const bool on = worldHasNeighborSignal(w, x, y, z) || worldHasNeighborSignal(w, x, y + 1, z);
        const int data = worldData(w, x, y, z);
        if (on == ((data & TRIGGERED) != 0)) return;
        if (on) worldScheduleTick(w, x, y, z, id, getTickDelay());
        worldSetData(w, x, y, z, (unsigned char)(data ^ TRIGGERED));
    }
    void tick(World* w, int x, int y, int z) {
        DispenserTileEntity* t = trap(x, y, z);
        if (!t) return;
        const int slot = t->getRandomSlot();
        if (slot < 0) { sound(x, y, z, "random.click", 1.2f); return; }
        const int f = worldData(w, x, y, z) & 7;
        if (f > 5) return;
        const int dx = redstone::SX[f], dy = redstone::SY[f], dz = redstone::SZ[f];
        TileEntity* te = g_level.findTileEntity(x + dx, y + dy, z + dz);
        if (Container* c = hopper::openContainerOf(te)) {
            ItemInstance one = *t->getItem(slot);
            one.count = 1;
            if (hopper::insert(c, te, one, f ^ 1)) t->removeItem(slot, 1);
            return;
        }
        ItemInstance one = t->removeItem(slot, 1);
        const float xp = x + 0.5f + dx * 0.7f, yp = y + 0.5f + dy * 0.7f, zp = z + 0.5f + dz * 0.7f;
        throwItem(one, 6, dx, dz, xp, yp, zp);
        sound(x, y, z, "random.click", 1.0f);
        shootSmoke(xp, yp, zp, dx, dz);
    }
};

struct BeaconTile : EntityTile {
    BeaconTile(unsigned char i) : EntityTile(i, Material::glass, false) { shape = SHAPE_REDSTONE_BLOCK;
        cube = false; }
    int getTileEntityType() { return TE_BEACON; }
    bool use(World*, int x, int y, int z, Player*) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (te && te->type == TE_BEACON) guiOpenBeacon((BeaconTileEntity*)te);
        return true;
    }
};

static void registerRedstone15Tiles() {
    reg((new BaseRailTile(BLOCK_ACTIVATOR_RAIL))->setDestroyTime(0.7f)->setSoundType(SOUND_METAL));
    reg((new DropperTile(BLOCK_DROPPER))->setDestroyTime(3.5f)->setSoundType(SOUND_STONE));
    reg((new TrappedChestTile(BLOCK_TRAPPED_CHEST))->setDestroyTime(2.5f)->setSoundType(SOUND_WOOD));
    reg((new WeightedPlateTile(BLOCK_PRESSURE_PLATE_GOLD, 64))->setTextureName(TEX_blockGold)->setDestroyTime(0.5f)->setSoundType(SOUND_WOOD));
    reg((new WeightedPlateTile(BLOCK_PRESSURE_PLATE_IRON, 640))->setTextureName(TEX_blockIron)->setDestroyTime(0.5f)->setSoundType(SOUND_WOOD));
    reg((new ComparatorTile(BLOCK_COMPARATOR))->setTextureName(TEX_comparator)->setDestroyTime(0.0f)->setSoundType(SOUND_WOOD));
    reg((new DaylightSensorTile(BLOCK_DAYLIGHT_SENSOR))->setTextureName(TEX_daylightDetector_side)->setDestroyTime(0.2f)->setSoundType(SOUND_WOOD));
    reg((new RedstoneBlockTile(BLOCK_REDSTONE_BLOCK))->setTextureName(TEX_blockRedstone)->setDestroyTime(5.0f)->setExplodeable(10)->setSoundType(SOUND_METAL));
    reg((new HopperTile(BLOCK_HOPPER))->setTextureName(TEX_hopper)->setDestroyTime(3.0f)->setExplodeable(8)->setSoundType(SOUND_WOOD));
    reg((new BeaconTile(BLOCK_BEACON))->setTextureName(TEX_beacon)->setDestroyTime(3.0f)->setLightEmission(1.0f)->setSoundType(SOUND_STONE));
}
