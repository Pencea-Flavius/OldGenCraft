
namespace redstone {

inline bool solidBlocking(World* w, int x, int y, int z) {
    Tile* t = Tile::tiles[worldBlock(w, x, y, z)];
    return t->material->isSolidBlocking() && t->cube && !t->isSignalSource();
}

inline int lceFace(int f) {
    switch (f) {
        case F_DOWN: return 0; case F_TOP: return 1;
        case F_BACK: return 2; case F_FORWARD: return 3;
        case F_LEFT: return 4; case F_RIGHT: return 5;
    }
    return 1;
}

inline void click(int x, int y, int z, float yOff, float pitch) {
    g_level.playSound(x + 0.5f, y + yOff, z + 0.5f, "random.click", 0.3f, pitch);
}

inline void popTile(World* w, int x, int y, int z) {
    worldSpawnResources(w, x, y, z, worldBlock(w, x, y, z), worldData(w, x, y, z));
    worldSetTileUpdate(w, x, y, z, 0, 0);
}

const int SX[6] = { 0, 0, 0, 0, -1, 1 }, SY[6] = { -1, 1, 0, 0, 0, 0 }, SZ[6] = { 0, 0, -1, 1, 0, 0 };

int strengthFrom(World* w, int x, int y, int z, int dir) {
    const unsigned char t = worldBlock(w, x, y, z);
    if (t == 0) return 0;
    if (!solidBlocking(w, x, y, z)) return Tile::tiles[t]->getSignalStrength(w, x, y, z, dir);
    int best = 0;
    for (int f = 0; f < 6 && best < 15; f++) {
        const int nx = x + SX[f], ny = y + SY[f], nz = z + SZ[f];
        const unsigned char n = worldBlock(w, nx, ny, nz);
        if (!n) continue;
        const int p = Tile::tiles[n]->getDirectStrength(w, nx, ny, nz, f);
        if (p > best) best = p;
    }
    return best;
}

}

struct RedStoneDustTile : Tile {
    bool shouldSignal = true;

    RedStoneDustTile(unsigned char i) : Tile(i, Material::decoration, false) {
        shape = SHAPE_REDSTONE; cube = false; solidPhys = false;
    }
    void animateTick(World* w, int x, int y, int z) { particlesRedstoneAnimate(w, x, y, z, id); }
    int getAABB(const World*, int, int, int, BlockAABB[3]) { return 0; }
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(TEX_redstoneDust_cross, col, row);
    }
    bool mayPlace(World* w, int x, int y, int z) {
        return ::isTopSolidBlocking(w, x, y - 1, z) || worldBlock(w, x, y - 1, z) == BLOCK_GLOWSTONE;
    }
    bool mayPlace(World* w, int x, int y, int z, int) { return Tile::mayPlace(w, x, y, z) && mayPlace(w, x, y, z); }
    bool canSurvive(World* w, int x, int y, int z) { return mayPlace(w, x, y, z); }

    static void shapeChanged(World* w, int x, int y, int z) {
        if (worldBlock(w, x, y, z) == BLOCK_REDSTONE_WIRE && worldData(w, x, y, z) > 0)
            wire::notifyReach(w, x, y, z);
    }

    static void diagonalShapes(World* w, int x, int y, int z) {
        static const int SX[4] = { -1, 1, 0, 0 }, SZ[4] = { 0, 0, -1, 1 };
        const bool aboveSolid = redstone::solidBlocking(w, x, y + 1, z);
        for (int i = 0; i < 4; i++) {
            const int xt = x + SX[i], zt = z + SZ[i];
            if (!redstone::solidBlocking(w, xt, y, zt)) shapeChanged(w, xt, y - 1, zt);
            if (!aboveSolid) shapeChanged(w, xt, y + 1, zt);
        }
    }

    void onPlace(World* w, int x, int y, int z) {

        wire::onWireAdded(w, x, y, z);
        diagonalShapes(w, x, y, z);
    }

    void onRemove(World* w, int x, int y, int z) {

        const bool wasPowered = worldData(w, x, y, z) > 0;
        wire::onWireRemoved(w, x, y, z);
        if (wasPowered) wire::notifyReach(w, x, y, z);
        diagonalShapes(w, x, y, z);
    }

    static bool canReshape(int type) {
        if (type <= 0 || type == BLOCK_REDSTONE_WIRE ||
            type == BLOCK_REPEATER_OFF || type == BLOCK_REPEATER_ON) return true;
        Tile* t = Tile::tiles[type & 0xFF];
        return t->isSignalSource() || (t->material->isSolidBlocking() && t->cube);
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        if (!mayPlace(w, x, y, z)) { redstone::popTile(w, x, y, z); return; }
        const int before = worldData(w, x, y, z);
        wire::onWireUpdated(w, x, y, z);
        if (worldBlock(w, x, y, z) != BLOCK_REDSTONE_WIRE) return;
        const int after = worldData(w, x, y, z);

        const bool told = before != after && (after <= 1 || before < after - 1);
        if (after > 0 && !told && canReshape(type)) wire::notifyReach(w, x, y, z);
    }

    Drop getResource(int) { return { ITEM_REDSTONE, 1, 0 }; }

    bool getDirectSignal(World* w, int x, int y, int z, int dir) {
        if (!shouldSignal) return false;
        return getSignal(w, x, y, z, dir);
    }

    int getSignalStrength(World* w, int x, int y, int z, int dir) { return getSignal(w, x, y, z, dir) ? worldData(w, x, y, z) : 0; }
    int getDirectStrength(World* w, int x, int y, int z, int dir) { return getDirectSignal(w, x, y, z, dir) ? worldData(w, x, y, z) : 0; }

    static bool shouldConnectTo(World* w, int x, int y, int z, int direction) {
        const unsigned char t = worldBlock(w, x, y, z);
        if (t == BLOCK_REDSTONE_WIRE) return true;
        if (t == 0) return false;
        if (t == BLOCK_REPEATER_OFF || t == BLOCK_REPEATER_ON) {
            static const int OPP[4] = { 2, 3, 0, 1 };
            const int data = worldData(w, x, y, z);
            return direction == (data & 3) || direction == OPP[data & 3];
        }
        return Tile::tiles[t]->isSignalSource() && direction != -1;
    }
    static bool shouldReceivePowerFrom(World* w, int x, int y, int z, int direction) {
        if (shouldConnectTo(w, x, y, z, direction)) return true;
        if (worldBlock(w, x, y, z) == BLOCK_REPEATER_ON)
            return direction == (worldData(w, x, y, z) & 3);
        return false;
    }

    bool getSignal(World* w, int x, int y, int z, int dir) {
        using namespace redstone;
        if (!shouldSignal) return false;
        if (worldData(w, x, y, z) == 0) return false;
        if (dir == 1) return true;

        bool wc = shouldReceivePowerFrom(w, x - 1, y, z, 1) || (!solidBlocking(w, x - 1, y, z) && shouldReceivePowerFrom(w, x - 1, y - 1, z, -1));
        bool ec = shouldReceivePowerFrom(w, x + 1, y, z, 3) || (!solidBlocking(w, x + 1, y, z) && shouldReceivePowerFrom(w, x + 1, y - 1, z, -1));
        bool nc = shouldReceivePowerFrom(w, x, y, z - 1, 2) || (!solidBlocking(w, x, y, z - 1) && shouldReceivePowerFrom(w, x, y - 1, z - 1, -1));
        bool sc = shouldReceivePowerFrom(w, x, y, z + 1, 0) || (!solidBlocking(w, x, y, z + 1) && shouldReceivePowerFrom(w, x, y - 1, z + 1, -1));
        if (!solidBlocking(w, x, y + 1, z)) {
            if (solidBlocking(w, x - 1, y, z) && shouldReceivePowerFrom(w, x - 1, y + 1, z, -1)) wc = true;
            if (solidBlocking(w, x + 1, y, z) && shouldReceivePowerFrom(w, x + 1, y + 1, z, -1)) ec = true;
            if (solidBlocking(w, x, y, z - 1) && shouldReceivePowerFrom(w, x, y + 1, z - 1, -1)) nc = true;
            if (solidBlocking(w, x, y, z + 1) && shouldReceivePowerFrom(w, x, y + 1, z + 1, -1)) sc = true;
        }
        if (!nc && !ec && !wc && !sc && (dir >= 2 && dir <= 5)) return true;
        if (dir == 2 && nc && (!wc && !ec)) return true;
        if (dir == 3 && sc && (!wc && !ec)) return true;
        if (dir == 4 && wc && (!nc && !sc)) return true;
        if (dir == 5 && ec && (!nc && !sc)) return true;
        return false;
    }

    bool isSignalSource() { return shouldSignal; }
};

int wireExternalPower(World* w, int x, int y, int z) {
    RedStoneDustTile* dust = (RedStoneDustTile*)Tile::tiles[BLOCK_REDSTONE_WIRE];
    dust->shouldSignal = false;
    int power = 0;
    if (worldHasNeighborSignal(w, x, y, z)) {
        for (int f = 0; f < 6 && power < 15; f++) {
            const int p = redstone::strengthFrom(w, x + redstone::SX[f], y + redstone::SY[f], z + redstone::SZ[f], f);
            if (p > power) power = p;
        }
    }
    dust->shouldSignal = true;
    return power;
}
void wirePop(World* w, int x, int y, int z) { redstone::popTile(w, x, y, z); }

struct NotGateTile : TorchTile {
    bool on;

    void animateTick(World* w, int x, int y, int z) { if (on) particlesRedstoneAnimate(w, x, y, z, id); }

    struct Toggle { int x, y, z; long long when; };
    static std::vector<Toggle> recentToggles;
    static const int RECENT_TOGGLE_TIMER = 20 * 3;
    static const int MAX_RECENT_TOGGLES = 8;

    NotGateTile(unsigned char i, bool on) : TorchTile(i), on(on) {
        scheduledTick = true;
        shape = SHAPE_REDSTONE;
    }

    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(on ? TEX_redtorch_lit : TEX_redtorch, col, row);
    }
    int getTickDelay() { return 2; }

    static bool isToggledTooFrequently(World* w, int x, int y, int z, bool add) {
        if (add) recentToggles.push_back(Toggle{ x, y, z, (long long)w->time });
        int count = 0;
        for (size_t i = 0; i < recentToggles.size(); i++) {
            const Toggle& t = recentToggles[i];
            if (t.x == x && t.y == y && t.z == z) {
                if (++count >= MAX_RECENT_TOGGLES) return true;
            }
        }
        return false;
    }

    void updateAll(World* w, int x, int y, int z) {
        worldUpdateNeighborsAt(w, x, y - 1, z, id);
        worldUpdateNeighborsAt(w, x, y + 1, z, id);
        worldUpdateNeighborsAt(w, x - 1, y, z, id);
        worldUpdateNeighborsAt(w, x + 1, y, z, id);
        worldUpdateNeighborsAt(w, x, y, z - 1, id);
        worldUpdateNeighborsAt(w, x, y, z + 1, id);
    }

    void onPlace(World* w, int x, int y, int z)  {
        if (worldData(w, x, y, z) == 0) TorchTile::onPlace(w, x, y, z);
        if (on) updateAll(w, x, y, z);
    }
    void onRemove(World* w, int x, int y, int z) { if (on) updateAll(w, x, y, z); }

    bool getSignal(World* w, int x, int y, int z, int face) {
        if (!on) return false;
        const int dir = worldData(w, x, y, z);
        if (dir == 5 && face == 1) return false;
        if (dir == 3 && face == 3) return false;
        if (dir == 4 && face == 2) return false;
        if (dir == 1 && face == 5) return false;
        if (dir == 2 && face == 4) return false;
        return true;
    }

    bool hasNeighborSignal(World* w, int x, int y, int z) {
        const int dir = worldData(w, x, y, z);
        if (dir == 5 && worldGetSignal(w, x, y - 1, z, 0)) return true;
        if (dir == 3 && worldGetSignal(w, x, y, z - 1, 2)) return true;
        if (dir == 4 && worldGetSignal(w, x, y, z + 1, 3)) return true;
        if (dir == 1 && worldGetSignal(w, x - 1, y, z, 4)) return true;
        if (dir == 2 && worldGetSignal(w, x + 1, y, z, 5)) return true;
        return false;
    }

    void tick(World* w, int x, int y, int z) {
        const bool neighborSignal = hasNeighborSignal(w, x, y, z);
        while (!recentToggles.empty() &&
               (long long)w->time - recentToggles.front().when > RECENT_TOGGLE_TIMER)
            recentToggles.erase(recentToggles.begin());

        if (on) {
            if (neighborSignal) {
                worldSetTileUpdate(w, x, y, z, BLOCK_REDSTONE_TORCH_OFF, worldData(w, x, y, z));
                if (isToggledTooFrequently(w, x, y, z, true)) {

                    Random& r = Entity::sharedRandom;
                    g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.fizz", 0.5f,
                                      2.6f + (r.nextFloat() - r.nextFloat()) * 0.8f);
                    for (int i = 0; i < 5; i++)
                        particlesSmoke(x + r.nextFloat() * 0.6f + 0.2f, y + r.nextFloat() * 0.6f + 0.2f,
                                       z + r.nextFloat() * 0.6f + 0.2f, 0, 0, 0);
                }
            }
        } else {
            if (!neighborSignal && !isToggledTooFrequently(w, x, y, z, false))
                worldSetTileUpdate(w, x, y, z, BLOCK_REDSTONE_TORCH_ON, worldData(w, x, y, z));
        }
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        TorchTile::neighborChanged(w, x, y, z, type);
        if (worldBlock(w, x, y, z) != id) return;
        worldScheduleTick(w, x, y, z, id, getTickDelay());
    }

    bool getDirectSignal(World* w, int x, int y, int z, int face) {
        if (face == 0) return getSignal(w, x, y, z, face);
        return false;
    }
    Drop getResource(int) { return { BLOCK_REDSTONE_TORCH_ON, 1, 0 }; }
    bool isSignalSource() { return true; }
};
std::vector<NotGateTile::Toggle> NotGateTile::recentToggles;

struct LeverTile : Tile {
    LeverTile(unsigned char i) : Tile(i, Material::decoration, false) {
        shape = SHAPE_REDSTONE; cube = false; solidPhys = false;
    }
    int getAABB(const World*, int, int, int, BlockAABB[3]) { return 0; }
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(TEX_lever, col, row);
    }
    bool mayPlace(World* w, int x, int y, int z, int f) {
        using namespace redstone;
        if (!Tile::mayPlace(w, x, y, z)) return false;
        const int face = lceFace(f);
        if (face == 0 && solidBlocking(w, x, y + 1, z)) return true;
        if (face == 1 && ::isTopSolidBlocking(w, x, y - 1, z)) return true;
        if (face == 2 && solidBlocking(w, x, y, z + 1)) return true;
        if (face == 3 && solidBlocking(w, x, y, z - 1)) return true;
        if (face == 4 && solidBlocking(w, x + 1, y, z)) return true;
        if (face == 5 && solidBlocking(w, x - 1, y, z)) return true;
        return false;
    }
    bool mayPlace(World* w, int x, int y, int z) {
        using namespace redstone;
        if (solidBlocking(w, x - 1, y, z)) return true;
        if (solidBlocking(w, x + 1, y, z)) return true;
        if (solidBlocking(w, x, y, z - 1)) return true;
        if (solidBlocking(w, x, y, z + 1)) return true;
        if (::isTopSolidBlocking(w, x, y - 1, z)) return true;
        if (solidBlocking(w, x, y + 1, z)) return true;
        return false;
    }
    bool canSurvive(World*, int, int, int) { return true; }
    int getPlacedOnFaceDataValue(World* w, int x, int y, int z, int f, float, float, float, int itemValue) {
        using namespace redstone;
        const int oldFlip = itemValue & 8;
        int dir = -1;
        const int face = lceFace(f);
        if (face == 0 && solidBlocking(w, x, y + 1, z)) dir = 0;
        if (face == 1 && ::isTopSolidBlocking(w, x, y - 1, z)) dir = 5;
        if (face == 2 && solidBlocking(w, x, y, z + 1)) dir = 4;
        if (face == 3 && solidBlocking(w, x, y, z - 1)) dir = 3;
        if (face == 4 && solidBlocking(w, x + 1, y, z)) dir = 2;
        if (face == 5 && solidBlocking(w, x - 1, y, z)) dir = 1;
        return dir + oldFlip;
    }

    void neighborChanged(World* w, int x, int y, int z, int) {
        using namespace redstone;
        if (!mayPlace(w, x, y, z)) { popTile(w, x, y, z); return; }
        const int dir = worldData(w, x, y, z) & 7;
        bool replace = false;
        if (!solidBlocking(w, x - 1, y, z) && dir == 1) replace = true;
        if (!solidBlocking(w, x + 1, y, z) && dir == 2) replace = true;
        if (!solidBlocking(w, x, y, z - 1) && dir == 3) replace = true;
        if (!solidBlocking(w, x, y, z + 1) && dir == 4) replace = true;
        if (!::isTopSolidBlocking(w, x, y - 1, z) && dir == 5) replace = true;
        if (!::isTopSolidBlocking(w, x, y - 1, z) && dir == 6) replace = true;
        if (!solidBlocking(w, x, y + 1, z) && dir == 0) replace = true;
        if (!solidBlocking(w, x, y + 1, z) && dir == 7) replace = true;
        if (replace) popTile(w, x, y, z);
    }

    void updateAround(World* w, int x, int y, int z, int dir) {
        worldUpdateNeighborsAt(w, x, y, z, id);
        if (dir == 1) worldUpdateNeighborsAt(w, x - 1, y, z, id);
        else if (dir == 2) worldUpdateNeighborsAt(w, x + 1, y, z, id);
        else if (dir == 3) worldUpdateNeighborsAt(w, x, y, z - 1, id);
        else if (dir == 4) worldUpdateNeighborsAt(w, x, y, z + 1, id);
        else if (dir == 5 || dir == 6) worldUpdateNeighborsAt(w, x, y - 1, z, id);
        else if (dir == 0 || dir == 7) worldUpdateNeighborsAt(w, x, y + 1, z, id);
    }

    void attack(World* w, int x, int y, int z, Player* p) { use(w, x, y, z, p); }

    bool use(World* w, int x, int y, int z, Player*) {
        const int data = worldData(w, x, y, z);
        const int dir = data & 7;
        const int open = 8 - (data & 8);
        worldSetData(w, x, y, z, (unsigned char)(dir + open));
        worldRebuildAroundNow(w, x, y, z);
        redstone::click(x, y, z, 0.5f, open > 0 ? 0.6f : 0.5f);
        updateAround(w, x, y, z, dir);
        return true;
    }

    void onRemove(World* w, int x, int y, int z) {

        const int data = worldData(w, x, y, z);
        if ((data & 8) > 0) updateAround(w, x, y, z, data & 7);
    }

    bool getSignal(World* w, int x, int y, int z, int) { return (worldData(w, x, y, z) & 8) > 0; }
    bool getDirectSignal(World* w, int x, int y, int z, int dir) {
        const int data = worldData(w, x, y, z);
        if ((data & 8) == 0) return false;
        const int myDir = data & 7;
        if (myDir == 0 && dir == 0) return true;
        if (myDir == 7 && dir == 0) return true;
        if (myDir == 6 && dir == 1) return true;
        if (myDir == 5 && dir == 1) return true;
        if (myDir == 4 && dir == 2) return true;
        if (myDir == 3 && dir == 3) return true;
        if (myDir == 2 && dir == 4) return true;
        if (myDir == 1 && dir == 5) return true;
        return false;
    }
    bool isSignalSource() { return true; }
    Drop getResource(int) { return { (short)id, 1, 0 }; }
};

struct ButtonTile : Tile {
    bool sensitive;
    ButtonTile(unsigned char i, bool sensitive, const Material& m) : Tile(i, m, false), sensitive(sensitive) {
        shape = SHAPE_REDSTONE_BLOCK; cube = false; solidPhys = false; scheduledTick = true;
    }
    int getAABB(const World*, int, int, int, BlockAABB[3]) { return 0; }
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(id == BLOCK_BUTTON_WOOD ? TEX_wood : TEX_stone, col, row);
    }
    int getTickDelay() { return sensitive ? 30 : 20; }

    bool mayPlace(World* w, int x, int y, int z, int f) {
        using namespace redstone;
        if (!Tile::mayPlace(w, x, y, z)) return false;
        const int face = lceFace(f);
        if (face == 2 && solidBlocking(w, x, y, z + 1)) return true;
        if (face == 3 && solidBlocking(w, x, y, z - 1)) return true;
        if (face == 4 && solidBlocking(w, x + 1, y, z)) return true;
        if (face == 5 && solidBlocking(w, x - 1, y, z)) return true;
        return false;
    }
    bool mayPlace(World* w, int x, int y, int z) {
        using namespace redstone;
        return solidBlocking(w, x - 1, y, z) || solidBlocking(w, x + 1, y, z) ||
               solidBlocking(w, x, y, z - 1) || solidBlocking(w, x, y, z + 1);
    }
    bool canSurvive(World*, int, int, int) { return true; }

    int findFace(World* w, int x, int y, int z) {
        using namespace redstone;
        if (solidBlocking(w, x - 1, y, z)) return 1;
        if (solidBlocking(w, x + 1, y, z)) return 2;
        if (solidBlocking(w, x, y, z - 1)) return 3;
        if (solidBlocking(w, x, y, z + 1)) return 4;
        return 1;
    }
    int getPlacedOnFaceDataValue(World* w, int x, int y, int z, int f, float, float, float, int) {
        using namespace redstone;

        int dir = worldData(w, x, y, z);
        const int oldFlip = dir & 8;
        const int face = lceFace(f);
        if (face == 2 && solidBlocking(w, x, y, z + 1)) dir = 4;
        else if (face == 3 && solidBlocking(w, x, y, z - 1)) dir = 3;
        else if (face == 4 && solidBlocking(w, x + 1, y, z)) dir = 2;
        else if (face == 5 && solidBlocking(w, x - 1, y, z)) dir = 1;
        else dir = findFace(w, x, y, z);
        return dir + oldFlip;
    }

    void neighborChanged(World* w, int x, int y, int z, int) {
        using namespace redstone;
        if (!mayPlace(w, x, y, z)) { popTile(w, x, y, z); return; }
        const int dir = worldData(w, x, y, z) & 7;
        bool replace = false;
        if (!solidBlocking(w, x - 1, y, z) && dir == 1) replace = true;
        if (!solidBlocking(w, x + 1, y, z) && dir == 2) replace = true;
        if (!solidBlocking(w, x, y, z - 1) && dir == 3) replace = true;
        if (!solidBlocking(w, x, y, z + 1) && dir == 4) replace = true;
        if (replace) popTile(w, x, y, z);
    }

    void updateNeighbours(World* w, int x, int y, int z, int dir) {
        worldUpdateNeighborsAt(w, x, y, z, id);
        if (dir == 1) worldUpdateNeighborsAt(w, x - 1, y, z, id);
        else if (dir == 2) worldUpdateNeighborsAt(w, x + 1, y, z, id);
        else if (dir == 3) worldUpdateNeighborsAt(w, x, y, z - 1, id);
        else if (dir == 4) worldUpdateNeighborsAt(w, x, y, z + 1, id);
        else worldUpdateNeighborsAt(w, x, y - 1, z, id);
    }

    bool use(World* w, int x, int y, int z, Player*) {
        const int data = worldData(w, x, y, z);
        const int dir = data & 7;
        const int open = 8 - (data & 8);
        if (open == 0) return true;
        worldSetData(w, x, y, z, (unsigned char)(dir + open));
        worldRebuildAroundNow(w, x, y, z);
        redstone::click(x, y, z, 0.5f, 0.6f);
        updateNeighbours(w, x, y, z, dir);
        worldScheduleTick(w, x, y, z, id, getTickDelay());
        return true;
    }

    void onRemove(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        if ((data & 8) > 0) updateNeighbours(w, x, y, z, data & 7);
    }

    bool getSignal(World* w, int x, int y, int z, int) { return (worldData(w, x, y, z) & 8) > 0; }
    bool getDirectSignal(World* w, int x, int y, int z, int dir) {
        const int data = worldData(w, x, y, z);
        if ((data & 8) == 0) return false;
        const int myDir = data & 7;
        if (myDir == 5 && dir == 1) return true;
        if (myDir == 4 && dir == 2) return true;
        if (myDir == 3 && dir == 3) return true;
        if (myDir == 2 && dir == 4) return true;
        if (myDir == 1 && dir == 5) return true;
        return false;
    }
    bool isSignalSource() { return true; }

    void tick(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        if ((data & 8) == 0) return;
        if (sensitive) {
            checkPressed(w, x, y, z);
        } else {
            worldSetData(w, x, y, z, (unsigned char)(data & 7));
            updateNeighbours(w, x, y, z, data & 7);
            redstone::click(x, y, z, 0.5f, 0.5f);
            worldRebuildAroundNow(w, x, y, z);
        }
    }

    void entityInside(World* w, int x, int y, int z, Entity*) {
        if (!sensitive) return;
        if ((worldData(w, x, y, z) & 8) != 0) return;
        checkPressed(w, x, y, z);
    }

    void checkPressed(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        const int dir = data & 7;
        const bool wasPressed = (data & 8) != 0;
        float b[3][6];
        tileShapeBoxes(w, x, y, z, id, (unsigned char)data, b);
        static EntityList arrows;
        g_level.getEntitiesOfType(EntityTypes::IdArrow, AABB(b[0][0], b[0][1], b[0][2], b[0][3], b[0][4], b[0][5]), arrows);
        const bool shouldBePressed = !arrows.empty();

        if (shouldBePressed && !wasPressed) {
            worldSetData(w, x, y, z, (unsigned char)(dir | 8));
            updateNeighbours(w, x, y, z, dir);
            worldRebuildAroundNow(w, x, y, z);
            redstone::click(x, y, z, 0.5f, 0.6f);
        }
        if (!shouldBePressed && wasPressed) {
            worldSetData(w, x, y, z, (unsigned char)dir);
            updateNeighbours(w, x, y, z, dir);
            worldRebuildAroundNow(w, x, y, z);
            redstone::click(x, y, z, 0.5f, 0.5f);
        }
        if (shouldBePressed) worldScheduleTick(w, x, y, z, id, getTickDelay());
    }
    Drop getResource(int) { return { (short)id, 1, 0 }; }
};

struct PressurePlateTile : Tile {
    enum Sensitivity { everything, mobs, players };
    Sensitivity sensitivity;
    PressurePlateTile(unsigned char i, const Material& m, Sensitivity s) : Tile(i, m, false), sensitivity(s) {
        shape = SHAPE_REDSTONE_BLOCK; cube = false; solidPhys = false; scheduledTick = true;
    }
    int getAABB(const World*, int, int, int, BlockAABB[3]) { return 0; }
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(id == BLOCK_PRESSURE_PLATE_WOOD ? TEX_wood : TEX_stone, col, row);
    }
    int getTickDelay() { return 20; }
    int getPistonPushReaction() { return PUSH_DESTROY; }
    bool mayPlace(World* w, int x, int y, int z) {
        return ::isTopSolidBlocking(w, x, y - 1, z) || isFence(worldBlock(w, x, y - 1, z));
    }
    bool mayPlace(World* w, int x, int y, int z, int) { return Tile::mayPlace(w, x, y, z) && mayPlace(w, x, y, z); }
    bool canSurvive(World* w, int x, int y, int z) { return mayPlace(w, x, y, z); }

    void neighborChanged(World* w, int x, int y, int z, int) {
        if (!::isTopSolidBlocking(w, x, y - 1, z) && !isFence(worldBlock(w, x, y - 1, z)))
            redstone::popTile(w, x, y, z);
    }

    void tick(World* w, int x, int y, int z) {
        if (worldData(w, x, y, z) == 0) return;
        checkPressed(w, x, y, z);
    }

    void entityInside(World* w, int x, int y, int z, Entity*) {
        if (worldData(w, x, y, z) == 1) return;
        checkPressed(w, x, y, z);
    }

    void checkPressed(World* w, int x, int y, int z) {
        const bool wasPressed = worldData(w, x, y, z) == 1;
        const float b = 2 / 16.0f;
        AABB box(x + b, y, z + b, x + 1 - b, y + 0.25f, z + 1 - b);
        static EntityList entities;
        g_level.getEntities(0, box, entities);
        bool shouldBePressed = false;
        for (size_t i = 0; i < entities.size() && !shouldBePressed; i++) {
            Entity* e = entities[i];
            if (!e->triggersPlates()) continue;
            if (sensitivity == everything) shouldBePressed = true;
            else if (sensitivity == mobs) shouldBePressed = e->isMob();
            else shouldBePressed = e->isPlayer();
        }

        Entity* p = (Entity*)g_level.player;
        if (!shouldBePressed && p && !p->removed && p->bb.intersects(box)) shouldBePressed = true;

        if (shouldBePressed && !wasPressed) {
            worldSetData(w, x, y, z, 1);
            worldUpdateNeighborsAt(w, x, y, z, id);
            worldUpdateNeighborsAt(w, x, y - 1, z, id);
            worldRebuildAroundNow(w, x, y, z);
            redstone::click(x, y, z, 0.1f, 0.6f);
        }
        if (!shouldBePressed && wasPressed) {
            worldSetData(w, x, y, z, 0);
            worldUpdateNeighborsAt(w, x, y, z, id);
            worldUpdateNeighborsAt(w, x, y - 1, z, id);
            worldRebuildAroundNow(w, x, y, z);
            redstone::click(x, y, z, 0.1f, 0.5f);
        }
        if (shouldBePressed) worldScheduleTick(w, x, y, z, id, getTickDelay());
    }

    void onRemove(World* w, int x, int y, int z) {
        if (worldData(w, x, y, z) > 0) {
            worldUpdateNeighborsAt(w, x, y, z, id);
            worldUpdateNeighborsAt(w, x, y - 1, z, id);
        }
    }

    bool getSignal(World* w, int x, int y, int z, int) { return worldData(w, x, y, z) > 0; }
    bool getDirectSignal(World* w, int x, int y, int z, int dir) {
        if (worldData(w, x, y, z) == 0) return false;
        return dir == 1;
    }
    bool isSignalSource() { return true; }
    Drop getResource(int) { return { (short)id, 1, 0 }; }
};

struct DiodeTile : Tile {
    bool on;
    static const int DIRECTION_MASK = 3, DELAY_MASK = 12, DELAY_SHIFT = 2;
    DiodeTile(unsigned char i, bool on) : Tile(i, Material::decoration, false), on(on) {
        shape = SHAPE_REDSTONE; cube = false; scheduledTick = true;
    }
    void animateTick(World* w, int x, int y, int z) { if (on) particlesRedstoneAnimate(w, x, y, z, id); }
    static int delayTicks(int delay) { static const int DELAYS[4] = { 1, 2, 3, 4 }; return DELAYS[delay & 3]; }

    void getTexture(unsigned char, int face, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        if (face == F_DOWN) { setTex(on ? TEX_redtorch_lit : TEX_redtorch, col, row); return; }
        if (face == F_TOP)  { setTex(on ? TEX_repeater_lit : TEX_repeater, col, row); return; }
        setTex(TEX_stoneslab_top, col, row);
    }
    bool mayPlace(World* w, int x, int y, int z) {
        if (!::isTopSolidBlocking(w, x, y - 1, z)) return false;
        return Tile::mayPlace(w, x, y, z);
    }
    bool canSurvive(World* w, int x, int y, int z) { return ::isTopSolidBlocking(w, x, y - 1, z); }

    bool getSourceSignal(World* w, int x, int y, int z, int data) {
        switch (data & DIRECTION_MASK) {
            case 0: return worldGetSignal(w, x, y, z + 1, 3) || (worldBlock(w, x, y, z + 1) == BLOCK_REDSTONE_WIRE && worldData(w, x, y, z + 1) > 0);
            case 2: return worldGetSignal(w, x, y, z - 1, 2) || (worldBlock(w, x, y, z - 1) == BLOCK_REDSTONE_WIRE && worldData(w, x, y, z - 1) > 0);
            case 3: return worldGetSignal(w, x + 1, y, z, 5) || (worldBlock(w, x + 1, y, z) == BLOCK_REDSTONE_WIRE && worldData(w, x + 1, y, z) > 0);
            case 1: return worldGetSignal(w, x - 1, y, z, 4) || (worldBlock(w, x - 1, y, z) == BLOCK_REDSTONE_WIRE && worldData(w, x - 1, y, z) > 0);
        }
        return false;
    }

    void tick(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        const bool sourceOn = getSourceSignal(w, x, y, z, data);
        if (on && !sourceOn) {
            worldSetTileUpdate(w, x, y, z, BLOCK_REPEATER_OFF, (unsigned char)data);
        } else if (!on) {
            worldSetTileUpdate(w, x, y, z, BLOCK_REPEATER_ON, (unsigned char)data);
            if (!sourceOn) {
                const int delay = (data & DELAY_MASK) >> DELAY_SHIFT;
                worldScheduleTick(w, x, y, z, BLOCK_REPEATER_ON, delayTicks(delay) * 2);
            }
        }
    }

    bool getDirectSignal(World* w, int x, int y, int z, int dir) { return getSignal(w, x, y, z, dir); }
    bool getSignal(World* w, int x, int y, int z, int facing) {
        if (!on) return false;
        const int dir = worldData(w, x, y, z) & DIRECTION_MASK;
        if (dir == 0 && facing == 3) return true;
        if (dir == 1 && facing == 4) return true;
        if (dir == 2 && facing == 2) return true;
        if (dir == 3 && facing == 5) return true;
        return false;
    }

    void updateAll(World* w, int x, int y, int z) {
        worldUpdateNeighborsAt(w, x + 1, y, z, id);
        worldUpdateNeighborsAt(w, x - 1, y, z, id);
        worldUpdateNeighborsAt(w, x, y, z + 1, id);
        worldUpdateNeighborsAt(w, x, y, z - 1, id);
        worldUpdateNeighborsAt(w, x, y - 1, z, id);
        worldUpdateNeighborsAt(w, x, y + 1, z, id);
    }

    void neighborChanged(World* w, int x, int y, int z, int) {
        if (!canSurvive(w, x, y, z)) {
            redstone::popTile(w, x, y, z);
            updateAll(w, x, y, z);
            return;
        }
        const int data = worldData(w, x, y, z);
        const bool sourceOn = getSourceSignal(w, x, y, z, data);
        const int delay = (data & DELAY_MASK) >> DELAY_SHIFT;
        if ((on && !sourceOn) || (!on && sourceOn))
            worldScheduleTick(w, x, y, z, id, delayTicks(delay) * 2);
    }

    bool use(World* w, int x, int y, int z, Player*) {
        const int data = worldData(w, x, y, z);
        int delay = (data & DELAY_MASK) >> DELAY_SHIFT;
        delay = ((delay + 1) << DELAY_SHIFT) & DELAY_MASK;
        worldSetData(w, x, y, z, (unsigned char)(delay | (data & DIRECTION_MASK)));
        worldRebuildAroundNow(w, x, y, z);
        return true;
    }

    bool isSignalSource() { return true; }

    void setPlacedBy(World* w, int x, int y, int z, Player* by) {
        if (!by) return;
        const int dir = (((int)floorf(by->yRot * 4 / 360 + 0.5f) & 3) + 2) % 4;
        worldSetData(w, x, y, z, (unsigned char)dir);
        if (getSourceSignal(w, x, y, z, dir)) worldScheduleTick(w, x, y, z, id, 1);
    }

    void onPlace(World* w, int x, int y, int z) { updateAll(w, x, y, z); }

    void destroy(World* w, int x, int y, int z, int) { if (on) updateAll(w, x, y, z); }

    Drop getResource(int) { return { ITEM_REPEATER, 1, 0 }; }
};

struct RedlightTile : Tile {
    bool isLit;
    RedlightTile(unsigned char i, bool lit) : Tile(i, Material::buildable_glass), isLit(lit) { scheduledTick = true; }
    void react(World* w, int x, int y, int z) {
        if (isLit && !worldHasNeighborSignal(w, x, y, z))
            worldScheduleTick(w, x, y, z, id, 4);
        else if (!isLit && worldHasNeighborSignal(w, x, y, z))
            worldSetTileUpdate(w, x, y, z, BLOCK_REDSTONE_LAMP_LIT, 0);
    }
    void onPlace(World* w, int x, int y, int z) { react(w, x, y, z); }
    void neighborChanged(World* w, int x, int y, int z, int) { react(w, x, y, z); }
    void tick(World* w, int x, int y, int z) {
        if (isLit && !worldHasNeighborSignal(w, x, y, z))
            worldSetTileUpdate(w, x, y, z, BLOCK_REDSTONE_LAMP, 0);
    }
    Drop getResource(int) { return { BLOCK_REDSTONE_LAMP, 1, 0 }; }
};

struct MusicTile : EntityTile {
    MusicTile(unsigned char i) : EntityTile(i, Material::wood) {}
    int getTileEntityType() { return TE_MUSIC; }
    MusicTileEntity* mte(int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        return (te && te->type == TE_MUSIC) ? (MusicTileEntity*)te : 0;
    }
    void neighborChanged(World* w, int x, int y, int z, int) {
        const bool signal = worldHasNeighborSignal(w, x, y, z);
        MusicTileEntity* m = mte(x, y, z);
        if (m && m->on != signal) {
            if (signal) m->playNote(w, x, y, z);
            m->on = signal;
        }
    }
    bool use(World* w, int x, int y, int z, Player*) {
        MusicTileEntity* m = mte(x, y, z);
        if (m) { m->tune(); m->playNote(w, x, y, z); if (g_netHost || g_netClient) netTileChanged(x, y, z); }
        return true;
    }
    void attack(World* w, int x, int y, int z, Player*) {
        MusicTileEntity* m = mte(x, y, z);
        if (m) { m->playNote(w, x, y, z); if (g_netClient) netTileChanged(x, y, z); }
    }
    void triggerEvent(World*, int x, int y, int z, int i, int note) {
        const float pitch = (float)pow(2, (note - 12) / 12.0);
        const char* snd;
        switch (i) {
            case 1:  snd = "note.bd"; break;
            case 2:  snd = "note.snare"; break;
            case 3:  snd = "note.hat"; break;
            case 4:  snd = "note.bassattack"; break;
            default: snd = "note.harp"; break;
        }
        g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, snd, 3, pitch);
        particlesNote(x + 0.5f, y + 1.2f, z + 0.5f, note / 24.0f);
    }
};

struct DetectorRailTile : BaseRailTile {
    DetectorRailTile(unsigned char i) : BaseRailTile(i) { scheduledTick = true; }
    int getTickDelay() { return 20; }
    bool isSignalSource() { return true; }
    void getTexture(unsigned char data, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex((data & 8) ? TEX_detectorRail_on : TEX_detectorRail, col, row);
    }
    void entityInside(World* w, int x, int y, int z, Entity*) {
        const int data = worldData(w, x, y, z);
        if ((data & 8) != 0) return;
        checkPressed(w, x, y, z, data);
    }
    void tick(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        if ((data & 8) == 0) return;
        checkPressed(w, x, y, z, data);
    }
    bool getSignal(World* w, int x, int y, int z, int) { return (worldData(w, x, y, z) & 8) != 0; }
    bool getDirectSignal(World* w, int x, int y, int z, int facing) {
        if ((worldData(w, x, y, z) & 8) == 0) return false;
        return facing == 1;
    }

    int getAnalogOutput(World* w, int x, int y, int z) {
        if (!(worldData(w, x, y, z) & 8)) return 0;
        const float b = 2 / 16.0f;
        EntityList carts;
        g_level.getEntitiesOfType(EntityTypes::IdMinecart, AABB(x + b, y, z + b, x + 1 - b, y + 1 - b, z + 1 - b), carts);
        for (size_t i = 0; i < carts.size(); i++)
            if (((Minecart*)carts[i])->isContainer()) return hopper::signalOf((Minecart*)carts[i]);
        return 0;
    }
    void checkPressed(World* w, int x, int y, int z, int currentData) {
        const bool wasPressed = (currentData & 8) != 0;
        const float b = 2 / 16.0f;
        static EntityList carts;
        g_level.getEntitiesOfType(EntityTypes::IdMinecart, AABB(x + b, y, z + b, x + 1 - b, y + 1 - b, z + 1 - b), carts);
        const bool shouldBePressed = !carts.empty();

        struct Tell { World* w; int x, y, z; ~Tell() { if (ComparatorTileEntity::count) comparatorSourceChanged(w, x, y, z); } }
            tell = { w, x, y, z };
        if (shouldBePressed && !wasPressed) {
            worldSetData(w, x, y, z, (unsigned char)(currentData | 8));
            worldUpdateNeighborsAt(w, x, y, z, id);
            worldUpdateNeighborsAt(w, x, y - 1, z, id);
            worldRebuildAroundNow(w, x, y, z);
        }
        if (!shouldBePressed && wasPressed) {
            worldSetData(w, x, y, z, (unsigned char)(currentData & 7));
            worldUpdateNeighborsAt(w, x, y, z, id);
            worldUpdateNeighborsAt(w, x, y - 1, z, id);
            worldRebuildAroundNow(w, x, y, z);
        }
        if (shouldBePressed) worldScheduleTick(w, x, y, z, id, getTickDelay());
    }
};

static void spillHandfuls(Container* t, int x, int y, int z) {
    Random& r = Entity::sharedRandom;
    for (int i = 0; i < t->getContainerSize(); i++) {
        ItemInstance* item = t->getItem(i);
        if (!item || item->isNull()) continue;
        float xo = r.nextFloat() * 0.8f + 0.1f, yo = r.nextFloat() * 0.8f + 0.1f, zo = r.nextFloat() * 0.8f + 0.1f;
        int left = item->count;
        while (left > 0) {
            int count = r.nextInt(21) + 10;
            if (count > left) count = left;
            left -= count;
            ItemInstance some = *item;
            some.count = (short)count;
            ItemEntity* ie = new ItemEntity(&g_level, x + xo, y + yo, z + zo, some);
            const float pow = 0.05f;
            ie->xd = r.nextGaussian() * pow;
            ie->yd = r.nextGaussian() * pow + 0.2f;
            ie->zd = r.nextGaussian() * pow;
            g_level.addEntity(ie);
        }
        t->setItem(i, 0);
    }
}

static int pistonNewFacing(int x, int y, int z, Player* p);

struct DispenserTile : EntityTile {
    enum { REMOVE_ITEM, DISPENSE_ITEM, LEAVE_ITEM };
    static const int MAX_DISPENSABLE_PROJECTILES = 300;
    static const int MAX_DISPENSABLE_FIREBALLS = 200;
    static const int MAX_CONSOLE_MINECARTS = 40;
    static const int MAX_XBOX_BOATS = 40;

    DispenserTile(unsigned char i) : EntityTile(i, Material::stone) { scheduledTick = true; }
    int getTileEntityType() { return TE_TRAP; }
    int getTickDelay() { return 4; }

    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        const int face = redstone::lceFace(f), dir = data & 7;
        if (face == dir) { setTex((dir == 0 || dir == 1) ? TEX_dispenser_front_vertical : TEX_dispenser_front, col, row); return; }
        if (dir == 0 || dir == 1 || face == 0 || face == 1) { setTex(TEX_furnace_top, col, row); return; }
        setTex(TEX_furnace_side, col, row);
    }

    DispenserTileEntity* trap(int x, int y, int z) {
        TileEntity* te = g_level.getTileEntity(x, y, z);
        return (te && te->type == getTileEntityType()) ? (DispenserTileEntity*)te : 0;
    }

    void onPlace(World* w, int x, int y, int z) {
        EntityTile::onPlace(w, x, y, z);
        recalcLockDirAwayFromSolid(w, x, y, z);
    }
    void setPlacedBy(World* w, int x, int y, int z, Player* by) {
        if (!by) return;
        worldSetData(w, x, y, z, (unsigned char)pistonNewFacing(x, y, z, by));
    }

    bool use(World*, int x, int y, int z, Player*) {
        DispenserTileEntity* t = trap(x, y, z);
        if (t) guiOpenContainer(t);
        return true;
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        if (type > 0 && Tile::tiles[type]->isSignalSource()) {
            if (worldHasNeighborSignal(w, x, y, z) || worldHasNeighborSignal(w, x, y + 1, z))
                worldScheduleTick(w, x, y, z, id, getTickDelay());
        }
    }
    void tick(World* w, int x, int y, int z) {
        if (worldHasNeighborSignal(w, x, y, z) || worldHasNeighborSignal(w, x, y + 1, z))
            fireArrow(w, x, y, z);
    }

    static void sound(int x, int y, int z, const char* name, float pitch) {
        g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, name, 1.0f, pitch);
    }
    static int countTypes(const int* ids, int n) {
        int c = 0;
        for (int i = 0; i < n; i++) c += g_level.countInstanceOfType(ids[i]);
        return c;
    }
    static int projectiles() {

        static const int P[] = { EntityTypes::IdArrow, EntityTypes::IdSnowball, EntityTypes::IdThrownEgg,
                                 EntityTypes::IdThrownEnderpearl, EntityTypes::IdThrownPotion,
                                 EntityTypes::IdThrownExpBottle };
        return countTypes(P, 6);
    }

    static void shoot(Entity* e, float dx, float dy, float dz, float power, float accuracy) {
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        dx /= dist; dy /= dist; dz /= dist;
        Random& r = Entity::sharedRandom;
        dx += r.nextGaussian() * 0.0075f * accuracy;
        dy += r.nextGaussian() * 0.0075f * accuracy;
        dz += r.nextGaussian() * 0.0075f * accuracy;
        e->xd = dx * power; e->yd = dy * power; e->zd = dz * power;
        e->yRot = e->yRotO = atan2f(e->xd, e->zd) * 180.0f / 3.14159265f;
        e->xRot = e->xRotO = atan2f(e->yd, sqrtf(e->xd * e->xd + e->zd * e->zd)) * 180.0f / 3.14159265f;
    }

    static void clearSlotOf(DispenserTileEntity* t, const ItemInstance* item) {
        for (int i = 0; i < t->getContainerSize(); i++) if (t->getItem(i) == item) t->setItem(i, 0);
    }

    static void throwItem(const ItemInstance& item, int accuracy, int xd, int zd, float xp, float yp, float zp) {
        Random& r = Entity::sharedRandom;
        ItemEntity* ie = new ItemEntity(&g_level, xp, yp - 0.3f, zp, item);
        float pow = (float)r.nextDouble() * 0.1f + 0.2f;
        ie->xd = xd * pow; ie->yd = .2f; ie->zd = zd * pow;
        ie->xd += r.nextGaussian() * 0.0075f * accuracy;
        ie->yd += r.nextGaussian() * 0.0075f * accuracy;
        ie->zd += r.nextGaussian() * 0.0075f * accuracy;
        g_level.addEntity(ie);
    }

    static void shootSmoke(float xp, float yp, float zp, int xd, int zd) {
        Random& r = Entity::sharedRandom;
        for (int i = 0; i < 10; i++) {
            float pow = (float)r.nextDouble() * 0.2f + 0.01f;
            float xs = xp + xd * 0.01f + ((float)r.nextDouble() - 0.5f) * zd * 0.5f;
            float ys = yp + ((float)r.nextDouble() - 0.5f) * 0.5f;
            float zs = zp + zd * 0.01f + ((float)r.nextDouble() - 0.5f) * xd * 0.5f;
            particlesSmoke(xs, ys, zs, xd * pow + r.nextGaussian() * 0.01f,
                           -0.03f + r.nextGaussian() * 0.01f, zd * pow + r.nextGaussian() * 0.01f);
        }
    }

    void fireArrow(World* w, int x, int y, int z) {
        const int f = worldData(w, x, y, z) & 7, accuracy = 6;
        const int xd = f > 5 ? -1 : redstone::SX[f], yd = f > 5 ? 0 : redstone::SY[f], zd = f > 5 ? 0 : redstone::SZ[f];
        DispenserTileEntity* t = trap(x, y, z);
        if (!t) return;
        const int slot = t->getRandomSlot();
        if (slot < 0) { sound(x, y, z, "random.click", 1.2f); return; }
        const float xp = x + xd * 0.6f + 0.5f, yp = y + yd * 0.6f + 0.5f, zp = z + zd * 0.6f + 0.5f;
        ItemInstance* item = t->getItem(slot);
        const int result = dispenseItem(w, t, item, x, y, z, xd, yd, zd, xp, yp, zp);
        if (result == REMOVE_ITEM) {
            t->removeItem(slot, 1);
        } else if (result == DISPENSE_ITEM) {
            ItemInstance one = t->removeItem(slot, 1);
            throwItem(one, accuracy, xd, zd, xp, yp, zp);
            sound(x, y, z, "random.click", 1.0f);
        }
        shootSmoke(xp, yp, zp, xd, zd);
    }

    int dispenseItem(World* w, DispenserTileEntity* t, ItemInstance* item, int x, int y, int z,
                     int xd, int yd, int zd, float xp, float yp, float zp) {
        const float power = 1.1f;
        const int accuracy = 6;
        switch (item->id) {
            case ITEM_ARROW:
                if (projectiles() < MAX_DISPENSABLE_PROJECTILES) {
                    Arrow* arrow = new Arrow(&g_level);
                    arrow->setPos(xp, yp, zp); arrow->xOld = xp; arrow->yOld = yp; arrow->zOld = zp;
                    shoot(arrow, xd, yd + .1f, zd, power * 1.5f, accuracy);
                    arrow->pickup = Arrow::PICKUP_ALLOWED;
                    g_level.addEntity(arrow);
                    sound(x, y, z, "random.bow", 1.2f);
                    return REMOVE_ITEM;
                }
                sound(x, y, z, "random.click", 1.2f);
                return LEAVE_ITEM;
            case ITEM_EGG:
            case ITEM_SNOWBALL:
                if (projectiles() < MAX_DISPENSABLE_PROJECTILES) {
                    Throwable* th = new Throwable(&g_level, item->id == ITEM_EGG ? EntityTypes::IdThrownEgg
                                                                                 : EntityTypes::IdSnowball);
                    th->setPos(xp, yp, zp); th->xOld = xp; th->yOld = yp; th->zOld = zp;
                    th->shoot(xd, yd + .1f, zd, power, (float)accuracy);
                    g_level.addEntity(th);
                    sound(x, y, z, "random.bow", 1.2f);
                    return REMOVE_ITEM;
                }
                sound(x, y, z, "random.click", 1.2f);
                return LEAVE_ITEM;

            case ITEM_FIREWORKS:
                if (!Entity::hasFreeSlot()) return LEAVE_ITEM;
                g_level.addEntity(new FireworkRocket(&g_level, x + 0.5f + xd, y + 0.2f + yd, z + 0.5f + zd, *item));
                sound(x, y, z, "random.bow", 1.2f);
                return REMOVE_ITEM;

            case ITEM_POTION:
            case ITEM_EXP_BOTTLE:
                if (projectiles() < MAX_DISPENSABLE_PROJECTILES) {
                    if (item->id == ITEM_EXP_BOTTLE || PotionItem::isThrowable(item->data)) {
                        Throwable* th = new Throwable(&g_level, item->id == ITEM_EXP_BOTTLE ? EntityTypes::IdThrownExpBottle
                                                                                            : EntityTypes::IdThrownPotion);
                        if (item->id == ITEM_POTION) th->potionValue = item->data;
                        th->setPos(xp, yp, zp); th->xOld = xp; th->yOld = yp; th->zOld = zp;
                        th->shoot(xd, yd + .1f, zd, power * 1.25f, accuracy * .5f);
                        g_level.addEntity(th);
                        sound(x, y, z, "random.bow", 1.2f);
                    } else {
                        ItemInstance one = *item; one.count = 1;
                        throwItem(one, accuracy, xd, zd, xp, yp, zp);
                        sound(x, y, z, "random.click", 1.0f);
                    }
                    return REMOVE_ITEM;
                }
                sound(x, y, z, "random.click", 1.2f);
                return LEAVE_ITEM;
            case ITEM_FIRE_CHARGE:
                if (g_level.countInstanceOfType(EntityTypes::IdSmallFireball) < MAX_DISPENSABLE_FIREBALLS) {
                    Random& r = Entity::sharedRandom;
                    g_level.addEntity(new SmallFireball(&g_level, xp + xd * .3f, yp + yd * .3f, zp + zd * .3f,
                                                        xd + r.nextGaussian() * .05f, yd + r.nextGaussian() * .05f,
                                                        zd + r.nextGaussian() * .05f));
                    g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "mob.ghast.fireball", 1.0f,
                                      (r.nextFloat() - r.nextFloat()) * 0.2f + 1.0f);
                    return REMOVE_ITEM;
                }
                sound(x, y, z, "random.click", 1.2f);
                return LEAVE_ITEM;
            case ITEM_SPAWN_EGG: {

                Mob* mob = g_level.canCreateMore(item->data, Level::SPAWN_EGG) ? MobFactory::createMob(item->data, &g_level) : 0;
                if (mob) {
                    mob->moveTo(xp + xd * 0.4f, yp - 0.3f + yd * 0.4f, zp + zd * 0.4f, Entity::sharedRandom.nextFloat() * 360, 0);
                    mob->finalizeMobSpawn();
                    g_level.addEntity(mob);
                    sound(x, y, z, "random.bow", 1.2f);
                    return REMOVE_ITEM;
                }
                sound(x, y, z, "random.click", 1.2f);
                return LEAVE_ITEM;
            }
            case ITEM_BUCKET: {
                if (item->data == BLOCK_WATER || item->data == BLOCK_LAVA) {
                    if (BucketItem::emptyBucket(w, item->data, x + xd, y + yd, z + zd)) {
                        item->data = BUCKET_EMPTY; item->count = 1;
                        return LEAVE_ITEM;
                    }
                    return DISPENSE_ITEM;
                }
                if (item->data != BUCKET_EMPTY) return DISPENSE_ITEM;
                const int xt = x + xd, yt = y + yd, zt = z + zd;
                const unsigned char b = worldBlock(w, xt, yt, zt);
                const int data = worldData(w, xt, yt, zt);
                const int filled = (isWaterId(b) && data == 0) ? BLOCK_WATER : (isLavaId(b) && data == 0) ? BLOCK_LAVA : 0;
                if (!filled) return DISPENSE_ITEM;
                worldSetTileUpdate(w, xt, yt, zt, 0, 0);
                if (--item->count == 0) {
                    item->data = (short)filled; item->count = 1;
                } else if (t->addItem(ItemInstance(ITEM_BUCKET, 1, (short)filled)) < 0) {
                    throwItem(ItemInstance(ITEM_BUCKET, 1, (short)filled), 6, xd, zd, xp, yp, zp);
                }
                return LEAVE_ITEM;
            }
            case ITEM_MINECART:
            case ITEM_MINECART_CHEST:
            case ITEM_MINECART_FURNACE:
            case ITEM_MINECART_TNT:
            case ITEM_MINECART_HOPPER: {
                float cx = x + (xd < 0 ? xd * 0.8f : xd * 1.8f) + abs(yd + zd) * 0.5f;
                float cz = z + (zd < 0 ? zd * 0.8f : zd * 1.8f) + abs(xd + yd) * 0.5f;
                float cy;
                if (isRail(worldBlock(w, x + xd, y + yd, z + zd))) cy = y + yd + 0.5f;
                else if (worldBlock(w, x + xd, y + yd, z + zd) == 0 && isRail(worldBlock(w, x + xd, y + yd - 1, z + zd))) cy = y + yd - 0.5f;
                else return DISPENSE_ITEM;
                if (g_level.countInstanceOfType(EntityTypes::IdMinecart) < MAX_CONSOLE_MINECARTS) {
                    const int type = item->id == ITEM_MINECART_CHEST ? Minecart::CHEST
                                   : item->id == ITEM_MINECART_FURNACE ? Minecart::FURNACE
                                   : item->id == ITEM_MINECART_TNT ? Minecart::TNT
                                   : item->id == ITEM_MINECART_HOPPER ? Minecart::HOPPER : Minecart::RIDEABLE;
                    g_level.addEntity(new Minecart(&g_level, cx, cy, cz, type));
                    sound(x, y, z, "random.click", 1.0f);
                    return REMOVE_ITEM;
                }
                return DISPENSE_ITEM;
            }

            case ITEM_FLINT_AND_STEEL: {
                const int xt = x + xd, yt = y + yd, zt = z + zd;
                const unsigned char b = worldBlock(w, xt, yt, zt);
                if (b == BLOCK_AIR) {
                    if (fireMayPlace(w, xt, yt, zt)) firePlace(w, xt, yt, zt);
                    item->hurt(1, 0);
                    if (item->count <= 0) clearSlotOf(t, item);
                } else if (b == BLOCK_TNT) {
                    worldPrimeTnt(w, xt, yt, zt, 80);
                } else {
                    sound(x, y, z, "random.click", 1.2f);
                    return LEAVE_ITEM;
                }
                sound(x, y, z, "random.click", 1.0f);
                return LEAVE_ITEM;
            }
            case ITEM_DYE_POWDER: {
                if (item->data != DyePowderItem::WHITE) return DISPENSE_ITEM;
                const int xt = x + xd, yt = y + yd, zt = z + zd;
                const bool grew = Item::items[ITEM_DYE_POWDER]->useOn(item, 0, w, xt, yt, zt, F_TOP, 0.5f, 0.5f, 0.5f);
                sound(x, y, z, "random.click", grew ? 1.0f : 1.2f);
                return grew ? REMOVE_ITEM : LEAVE_ITEM;
            }
            case BLOCK_TNT:
                if (!gameOption(HOST_TNT) || !Entity::hasFreeSlot()) return DISPENSE_ITEM;
                tntSpawnPrimed(w, x + xd, y + yd, z + zd, 80, false);
                sound(x, y, z, "random.click", 1.0f);
                return REMOVE_ITEM;
            case ITEM_BOAT: {
                float bx = x + (xd < 0 ? xd * 0.8f : xd * 1.8f) + abs(yd + zd) * 0.5f;
                float bz = z + (zd < 0 ? zd * 0.8f : zd * 1.8f) + abs(xd + yd) * 0.5f;
                float by = 0;
                bool launch = false;
                if (isWaterId(worldBlock(w, x + xd, y + yd, z + zd))) { launch = true; by = y + yd + 1.0f; }
                else if (worldBlock(w, x + xd, y + yd, z + zd) == 0 && isWaterId(worldBlock(w, x + xd, y + yd - 1, z + zd))) { launch = true; by = (float)(y + yd); }
                if (launch && g_level.countInstanceOfType(EntityTypes::IdBoat) < MAX_XBOX_BOATS) {
                    g_level.addEntity(new Boat(&g_level, bx, by, bz));
                    sound(x, y, z, "random.click", 1.0f);
                    return REMOVE_ITEM;
                }
                return DISPENSE_ITEM;
            }
        }
        if (item->getItem() && item->getItem()->isArmor() && dressSomeone(*item, AABB(x + xd, y + yd, z + zd, x + xd + 1, y + yd + 1, z + zd + 1))) {
            sound(x, y, z, "random.click", 1.0f);
            return REMOVE_ITEM;
        }
        return DISPENSE_ITEM;
    }

    static bool dressSomeone(const ItemInstance& item, const AABB& box) {
        ItemInstance one = item;
        one.count = 1;
        const int slot = Mob::gearSlotFor(item);
        LocalPlayer* p = g_level.player;
        if (p && p->isAlive() && p->bb.intersects(box) && p->armor[4 - slot].isNull()) {
            p->armor[4 - slot] = one;
            return true;
        }
        static EntityList near;
        g_level.getEntities(p, box, near);
        for (size_t i = 0; i < near.size(); i++) {
            if (!near[i]->isMob() || !near[i]->isAlive()) continue;
            Mob* m = (Mob*)near[i];
            if (!m->canPickUpLoot || m->getGear(slot)) continue;
            m->setGear(slot, one);
            m->gear->drop[slot] = 2.0f;
            return true;
        }
        return false;
    }

    void onRemove(World* w, int x, int y, int z) {
        if (DispenserTileEntity* t = trap(x, y, z)) spillHandfuls(t, x, y, z);
        EntityTile::onRemove(w, x, y, z);
    }
};

namespace piston {
const int STEP_X[6] = { 0, 0, 0, 0, -1, 1 }, STEP_Y[6] = { -1, 1, 0, 0, 0, 0 }, STEP_Z[6] = { 0, 0, -1, 1, 0, 0 };
const int OPPOSITE[6] = { 1, 0, 3, 2, 5, 4 };
const int EXTENDED_BIT = 8, STICKY_BIT = 8, UNDEFINED_FACING = 7, MAX_PUSH_DEPTH = 12;
const int TRIGGER_EXTEND = 0, TRIGGER_CONTRACT = 1;

struct Event { int x, y, z; unsigned char id, what, facing; };
std::vector<Event> events;
void tileEvent(int x, int y, int z, int id, int what, int facing) {
    for (size_t i = 0; i < events.size(); i++) {
        const Event& e = events[i];
        if (e.x == x && e.y == y && e.z == z && e.id == id && e.what == what && e.facing == facing) return;
    }
    events.push_back(Event{ x, y, z, (unsigned char)id, (unsigned char)what, (unsigned char)facing });
}
bool ignoreUpdate = false;
inline bool isExtended(int data) { return (data & EXTENDED_BIT) != 0; }

void placeMoving(World* w, int x, int y, int z, int data, int block, int blockData, int facing,
                 bool extending, bool source) {

    worldSetBlockAndData(w, x, y, z, BLOCK_PISTON_MOVING, (unsigned char)data);
    g_level.setTileEntity(x, y, z, new PistonPieceEntity(block, blockData, facing, extending, source));
}
PistonPieceEntity* pieceAt(int x, int y, int z) {
    TileEntity* te = g_level.findTileEntity(x, y, z);
    return (te && te->type == TE_PISTON) ? (PistonPieceEntity*)te : 0;
}
}

bool pistonMovingAABB(World* w, int x, int y, int z, int tile, float progress, int facing, AABB* out) {
    if (tile == 0 || tile == BLOCK_PISTON_MOVING) return false;
    BlockAABB b[3];
    if (Tile::tiles[tile]->getAABB(w, x, y, z, b) <= 0) return false;
    float x0 = b[0].x0, y0 = b[0].y0, z0 = b[0].z0, x1 = b[0].x1, y1 = b[0].y1, z1 = b[0].z1;
    using namespace piston;
    if (STEP_X[facing] < 0) x0 -= STEP_X[facing] * progress; else x1 -= STEP_X[facing] * progress;
    if (STEP_Y[facing] < 0) y0 -= STEP_Y[facing] * progress; else y1 -= STEP_Y[facing] * progress;
    if (STEP_Z[facing] < 0) z0 -= STEP_Z[facing] * progress; else z1 -= STEP_Z[facing] * progress;
    *out = AABB(x0, y0, z0, x1, y1, z1);
    return true;
}

static int pistonNewFacing(int x, int y, int z, Player* p) {
    if (fabsf(p->x - x) < 2 && fabsf(p->z - z) < 2) {

        const float py = p->y + 1.82f - p->heightOffset;
        if (py - y > 2) return 1;
        if (y - py > 0) return 0;
    }
    const int i = (int)floorf(p->yRot * 4.0f / 360.0f + 0.5f) & 3;
    if (i == 0) return 2;
    if (i == 1) return 5;
    if (i == 2) return 3;
    return 4;
}

struct PistonBaseTile : Tile {
    bool isSticky;
    PistonBaseTile(unsigned char i, bool sticky) : Tile(i, Material::piston, false), isSticky(sticky) {
        shape = SHAPE_PISTON; cube = false;
    }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        const int facing = data & 7, face = redstone::lceFace(f);
        if (facing > 5)           setTex(isSticky ? TEX_piston_top_sticky : TEX_piston_top, col, row);
        else if (face == facing)  setTex(piston::isExtended(data) ? TEX_piston_inner_top : (isSticky ? TEX_piston_top_sticky : TEX_piston_top), col, row);
        else if (face == piston::OPPOSITE[facing]) setTex(TEX_piston_bottom, col, row);
        else                      setTex(TEX_piston_side, col, row);
    }

    void setPlacedBy(World* w, int x, int y, int z, Player* by) {
        if (!by) return;
        worldSetData(w, x, y, z, (unsigned char)pistonNewFacing(x, y, z, by));
        if (!piston::ignoreUpdate) checkIfExtend(w, x, y, z);
    }
    void neighborChanged(World* w, int x, int y, int z, int) {
        if (!piston::ignoreUpdate) checkIfExtend(w, x, y, z);
    }
    void onPlace(World* w, int x, int y, int z) {
        if (!g_level.findTileEntity(x, y, z) && !piston::ignoreUpdate) checkIfExtend(w, x, y, z);
    }

    void checkIfExtend(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        const int facing = data & 7;
        if (facing == piston::UNDEFINED_FACING) return;
        const bool extend = getNeighborSignal(w, x, y, z, facing);
        if (extend && !piston::isExtended(data)) {
            if (canPush(w, x, y, z, facing)) piston::tileEvent(x, y, z, id, piston::TRIGGER_EXTEND, facing);
        } else if (!extend && piston::isExtended(data)) {
            piston::tileEvent(x, y, z, id, piston::TRIGGER_CONTRACT, facing);
        }
    }

    static bool getNeighborSignal(World* w, int x, int y, int z, int facing) {
        if (facing != 0 && worldGetSignal(w, x, y - 1, z, 0)) return true;
        if (facing != 1 && worldGetSignal(w, x, y + 1, z, 1)) return true;
        if (facing != 2 && worldGetSignal(w, x, y, z - 1, 2)) return true;
        if (facing != 3 && worldGetSignal(w, x, y, z + 1, 3)) return true;
        if (facing != 5 && worldGetSignal(w, x + 1, y, z, 5)) return true;
        if (facing != 4 && worldGetSignal(w, x - 1, y, z, 4)) return true;
        if (worldGetSignal(w, x, y, z, 0)) return true;
        if (worldGetSignal(w, x, y + 2, z, 1)) return true;
        if (worldGetSignal(w, x, y + 1, z - 1, 2)) return true;
        if (worldGetSignal(w, x, y + 1, z + 1, 3)) return true;
        if (worldGetSignal(w, x - 1, y + 1, z, 4)) return true;
        if (worldGetSignal(w, x + 1, y + 1, z, 5)) return true;
        return false;
    }

    static bool isPushable(World* w, int block, int cx, int cy, int cz, bool allowDestroyable) {
        if (block == BLOCK_OBSIDIAN) return false;
        if (block == BLOCK_PISTON || block == BLOCK_PISTON_STICKY) {
            if (piston::isExtended(worldData(w, cx, cy, cz))) return false;
        } else {
            if (Tile::tiles[block]->destroySpeed < 0) return false;
            if (Tile::tiles[block]->getPistonPushReaction() == PUSH_BLOCK) return false;
            if (!allowDestroyable && Tile::tiles[block]->getPistonPushReaction() == PUSH_DESTROY) return false;
        }
        if (Tile::isEntityTile[block]) return false;
        return true;
    }

    static bool outside(int cx, int cy, int cz) {
        if (cy <= 0 || cy >= WORLD_H - 1) return true;
        const WorldBox in = worldBoxAt(cx);
        return cx <= in.x0 || cx >= in.x1 - 1 || cz <= in.z0 || cz >= in.z1 - 1;
    }

    static bool canPush(World* w, int sx, int sy, int sz, int facing) {
        using namespace piston;
        int cx = sx + STEP_X[facing], cy = sy + STEP_Y[facing], cz = sz + STEP_Z[facing];
        for (int i = 0; i < MAX_PUSH_DEPTH + 1; i++) {
            if (outside(cx, cy, cz)) return false;
            const int block = worldBlock(w, cx, cy, cz);
            if (block == 0) break;
            if (!isPushable(w, block, cx, cy, cz, true)) return false;
            if (Tile::tiles[block]->getPistonPushReaction() == PUSH_DESTROY) break;
            if (i == MAX_PUSH_DEPTH) return false;
            cx += STEP_X[facing]; cy += STEP_Y[facing]; cz += STEP_Z[facing];
        }
        return true;
    }

    bool createPush(World* w, int sx, int sy, int sz, int facing) {
        using namespace piston;
        int cx = sx + STEP_X[facing], cy = sy + STEP_Y[facing], cz = sz + STEP_Z[facing];
        for (int i = 0; i < MAX_PUSH_DEPTH + 1; i++) {
            if (outside(cx, cy, cz)) return false;
            const int block = worldBlock(w, cx, cy, cz);
            if (block == 0) break;
            if (!isPushable(w, block, cx, cy, cz, true)) return false;
            if (Tile::tiles[block]->getPistonPushReaction() == PUSH_DESTROY) {
                worldSpawnResources(w, cx, cy, cz, (unsigned char)block, worldData(w, cx, cy, cz));
                worldSetTileUpdate(w, cx, cy, cz, 0, 0);
                break;
            }
            if (i == MAX_PUSH_DEPTH) return false;
            cx += STEP_X[facing]; cy += STEP_Y[facing]; cz += STEP_Z[facing];
        }
        while (cx != sx || cy != sy || cz != sz) {
            const int nx = cx - STEP_X[facing], ny = cy - STEP_Y[facing], nz = cz - STEP_Z[facing];
            const int block = worldBlock(w, nx, ny, nz);
            const int data = worldData(w, nx, ny, nz);
            if (block == id && nx == sx && ny == sy && nz == sz) {
                const int d = facing | (isSticky ? STICKY_BIT : 0);
                placeMoving(w, cx, cy, cz, d, BLOCK_PISTON_HEAD, d, facing, true, false);
            } else {
                placeMoving(w, cx, cy, cz, data, block, data, facing, true, false);
            }
            cx = nx; cy = ny; cz = nz;
        }
        return true;
    }

    void triggerEvent(World* w, int x, int y, int z, int param1, int facing) {
        using namespace piston;

        if ((worldData(w, x, y, z) & 7) != facing) return;

        if (getNeighborSignal(w, x, y, z, facing) != (param1 == TRIGGER_EXTEND)) return;

        {
            const int ex = x + STEP_X[facing] * 2, ey = y + STEP_Y[facing] * 2, ez = z + STEP_Z[facing] * 2;
            worldRebuildRegionNow(w, x < ex ? x : ex, y < ey ? y : ey, z < ez ? z : ez,
                                     x > ex ? x : ex, y > ey ? y : ey, z > ez ? z : ez, true, false);
        }
        ignoreUpdate = true;
        worldSetDataNoUpdate(w, x, y, z, (unsigned char)(param1 == TRIGGER_EXTEND ? (facing | EXTENDED_BIT) : facing));
        Random& r = Entity::sharedRandom;

        if (param1 == TRIGGER_EXTEND) {
            if (createPush(w, x, y, z, facing)) {
                worldSetData(w, x, y, z, (unsigned char)(facing | EXTENDED_BIT));
                g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "tile.piston.out", 0.5f, r.nextFloat() * 0.25f + 0.6f);
            } else {
                worldSetDataNoUpdate(w, x, y, z, (unsigned char)facing);
            }
        } else if (param1 == TRIGGER_CONTRACT) {
            PistonPieceEntity* prev = pieceAt(x + STEP_X[facing], y + STEP_Y[facing], z + STEP_Z[facing]);
            if (prev) prev->finalTick();

            placeMoving(w, x, y, z, facing, id, facing, facing, false, true);

            if (isSticky) {
                const int twoX = x + STEP_X[facing] * 2, twoY = y + STEP_Y[facing] * 2, twoZ = z + STEP_Z[facing] * 2;
                int block = worldBlock(w, twoX, twoY, twoZ);
                int blockData = worldData(w, twoX, twoY, twoZ);
                bool pistonPiece = false;
                if (block == BLOCK_PISTON_MOVING) {
                    PistonPieceEntity* ppe = pieceAt(twoX, twoY, twoZ);
                    if (ppe && ppe->getFacing() == facing && ppe->isExtending()) {

                        block = ppe->getId(); blockData = ppe->getData();
                        ppe->finalTick();
                        pistonPiece = true;
                    }
                }
                if (!pistonPiece && block > 0 && isPushable(w, block, twoX, twoY, twoZ, false) &&
                    (Tile::tiles[block]->getPistonPushReaction() == PUSH_NORMAL ||
                     block == BLOCK_PISTON || block == BLOCK_PISTON_STICKY)) {
                    const int ax = x + STEP_X[facing], ay = y + STEP_Y[facing], az = z + STEP_Z[facing];
                    placeMoving(w, ax, ay, az, blockData, block, blockData, facing, false, false);
                    ignoreUpdate = false;
                    worldSetTileUpdate(w, twoX, twoY, twoZ, 0, 0);
                    ignoreUpdate = true;
                    x = ax; y = ay; z = az;
                } else if (!pistonPiece) {
                    ignoreUpdate = false;
                    worldSetTileUpdate(w, x + STEP_X[facing], y + STEP_Y[facing], z + STEP_Z[facing], 0, 0);
                    ignoreUpdate = true;
                }
            } else {
                ignoreUpdate = false;
                worldSetTileUpdate(w, x + STEP_X[facing], y + STEP_Y[facing], z + STEP_Z[facing], 0, 0);
                ignoreUpdate = true;
            }
            g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "tile.piston.in", 0.5f, r.nextFloat() * 0.15f + 0.6f);
        }
        ignoreUpdate = false;
    }

    int getAABB(const World*, int x, int y, int z, BlockAABB out[3]) {
        out[0] = BlockAABB{ (float)x, (float)y, (float)z, x + 1.0f, y + 1.0f, z + 1.0f };
        return 1;
    }
    int getPistonPushReaction() { return PUSH_NORMAL; }
};

void worldRunTileEvents(World* w) {
    std::vector<piston::Event>& q = piston::events;
    for (size_t i = 0; i < q.size(); i++) {
        const piston::Event e = q[i];
        if (worldBlock(w, e.x, e.y, e.z) == e.id) Tile::tiles[e.id]->triggerEvent(w, e.x, e.y, e.z, e.what, e.facing);
    }
    q.clear();
}
void worldClearTileEvents() { piston::events.clear(); }

struct PistonExtensionTile : Tile {
    PistonExtensionTile(unsigned char i) : Tile(i, Material::piston, false) { shape = SHAPE_PISTON; cube = false; }
    void getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        const int facing = data & 7, face = redstone::lceFace(f);
        if (face == facing) setTex((data & piston::STICKY_BIT) ? TEX_piston_top_sticky : TEX_piston_top, col, row);
        else if (facing < 6 && face == piston::OPPOSITE[facing]) setTex(TEX_piston_top, col, row);
        else setTex(TEX_piston_side, col, row);
    }
    bool mayPlace(World*, int, int, int) { return false; }
    bool mayPlace(World*, int, int, int, int) { return false; }
    Drop getResource(int) { return { 0, 0, 0 }; }

    void onRemove(World* w, int x, int y, int z) {
        const int data = worldData(w, x, y, z);
        const int facing = piston::OPPOSITE[data & 7];
        x += piston::STEP_X[facing]; y += piston::STEP_Y[facing]; z += piston::STEP_Z[facing];
        const int t = worldBlock(w, x, y, z);
        if (t == BLOCK_PISTON || t == BLOCK_PISTON_STICKY) {
            const int bdata = worldData(w, x, y, z);
            if (piston::isExtended(bdata) && (bdata & 7) == (data & 7)) {
                worldSpawnResources(w, x, y, z, (unsigned char)t, bdata);
                worldSetTileUpdate(w, x, y, z, 0, 0);
            }
        }
    }
    void neighborChanged(World* w, int x, int y, int z, int type) {
        const int facing = worldData(w, x, y, z) & 7;
        const int bx = x - piston::STEP_X[facing], by = y - piston::STEP_Y[facing], bz = z - piston::STEP_Z[facing];
        const int tile = worldBlock(w, bx, by, bz);

        if ((tile != BLOCK_PISTON && tile != BLOCK_PISTON_STICKY) || (worldData(w, bx, by, bz) & 7) != facing) worldSetTileUpdate(w, x, y, z, 0, 0);
        else Tile::tiles[tile]->neighborChanged(w, bx, by, bz, type);
    }
};

struct PistonMovingPiece : Tile {
    PistonMovingPiece(unsigned char i) : Tile(i, Material::piston, false) { shape = SHAPE_INVISIBLE; cube = false; }
    bool mayPlace(World*, int, int, int) { return false; }
    bool mayPlace(World*, int, int, int, int) { return false; }
    Drop getResource(int) { return { 0, 0, 0 }; }
    void onRemove(World*, int x, int y, int z) {
        PistonPieceEntity* pe = piston::pieceAt(x, y, z);
        if (pe) pe->finalTick();
        else g_level.removeTileEntity(x, y, z);
    }
    bool use(World* w, int x, int y, int z, Player*) {
        if (!g_level.findTileEntity(x, y, z)) { worldSetTileUpdate(w, x, y, z, 0, 0); return true; }
        return false;
    }

    void spawnResources(World* w, int x, int y, int z, int, Random&, float, int) {
        PistonPieceEntity* pe = piston::pieceAt(x, y, z);
        if (pe) worldSpawnResources(w, x, y, z, (unsigned char)pe->getId(), pe->getData());
    }
    int getAABB(const World* w, int x, int y, int z, BlockAABB out[3]) {
        PistonPieceEntity* pe = piston::pieceAt(x, y, z);
        if (!pe) return 0;
        float progress = pe->getProgress(0);
        if (pe->isExtending()) progress = 1.0f - progress;
        AABB box;
        if (!pistonMovingAABB((World*)w, x, y, z, pe->getId(), progress, pe->getFacing(), &box)) return 0;
        out[0] = BlockAABB{ box.x0, box.y0, box.z0, box.x1, box.y1, box.z1 };
        return 1;
    }
};

namespace tripwire {
static const int STEP_X[4] = { 0, -1, 0, 1 }, STEP_Z[4] = { 1, 0, -1, 0 };
static const int OPPOSITE[4] = { 2, 3, 0, 1 };

static const int W_POWERED = 0x1, W_SUSPENDED = 0x2, W_ATTACHED = 0x4, W_DISARMED = 0x8;

static const int S_DIR = 0x3, S_ATTACHED = 0x4, S_POWERED = 0x8;
static const int WIRE_DIST_MIN = 1, WIRE_DIST_MAX = 2 + 40;
}

struct TripWireSourceTile : Tile {
    TripWireSourceTile(unsigned char i) : Tile(i, Material::decoration, false) {
        shape = SHAPE_REDSTONE; cube = false; solidPhys = false; scheduledTick = true;
        randomTicks = true;
    }
    int getAABB(const World*, int, int, int, BlockAABB[3]) { return 0; }
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(TEX_tripWireSource, col, row);
    }
    int getTickDelay() { return 10; }

    bool mayPlace(World* w, int x, int y, int z, int f) {
        using namespace redstone;
        if (!Tile::mayPlace(w, x, y, z)) return false;
        const int face = lceFace(f);
        if (face == 2 && solidBlocking(w, x, y, z + 1)) return true;
        if (face == 3 && solidBlocking(w, x, y, z - 1)) return true;
        if (face == 4 && solidBlocking(w, x + 1, y, z)) return true;
        if (face == 5 && solidBlocking(w, x - 1, y, z)) return true;
        return false;
    }
    bool mayPlace(World* w, int x, int y, int z) {
        using namespace redstone;
        return solidBlocking(w, x - 1, y, z) || solidBlocking(w, x + 1, y, z) ||
               solidBlocking(w, x, y, z - 1) || solidBlocking(w, x, y, z + 1);
    }
    bool canSurvive(World*, int, int, int) { return true; }

    int getPlacedOnFaceDataValue(World* w, int x, int y, int z, int f, float, float, float, int) {
        using namespace redstone;
        int dir = 0;
        const int face = lceFace(f);
        if (face == 2 && solidBlocking(w, x, y, z + 1)) dir = 2;
        if (face == 3 && solidBlocking(w, x, y, z - 1)) dir = 0;
        if (face == 4 && solidBlocking(w, x + 1, y, z)) dir = 1;
        if (face == 5 && solidBlocking(w, x - 1, y, z)) dir = 3;
        return dir;
    }

    void setPlacedBy(World* w, int x, int y, int z, Player*) {
        calculateState(w, x, y, z, id, worldData(w, x, y, z), false, -1, 0);
    }

    void neighborChanged(World* w, int x, int y, int z, int type) {
        using namespace redstone;
        if (type == id) return;
        if (!mayPlace(w, x, y, z)) { popTile(w, x, y, z); return; }
        const int dir = worldData(w, x, y, z) & tripwire::S_DIR;
        bool replace = false;
        if (!solidBlocking(w, x - 1, y, z) && dir == 3) replace = true;
        if (!solidBlocking(w, x + 1, y, z) && dir == 1) replace = true;
        if (!solidBlocking(w, x, y, z - 1) && dir == 0) replace = true;
        if (!solidBlocking(w, x, y, z + 1) && dir == 2) replace = true;
        if (replace) popTile(w, x, y, z);
    }

    void calculateState(World* w, int x, int y, int z, int id_, int data, bool canUpdate,
                        int wireSource, int wireSourceData) {
        using namespace tripwire;
        const int dir = data & S_DIR;
        const bool wasAttached = (data & S_ATTACHED) == S_ATTACHED;
        const bool wasPowered = (data & S_POWERED) == S_POWERED;
        bool attached = id_ == BLOCK_TRIPWIRE_HOOK;
        bool powered = false;
        const bool suspended = !::isTopSolidBlocking(w, x, y - 1, z);
        const int stepX = STEP_X[dir], stepZ = STEP_Z[dir];
        int receiverPos = 0;
        int wiresData[WIRE_DIST_MAX];

        for (int i = 1; i < WIRE_DIST_MAX; i++) {
            const int xx = x + stepX * i, zz = z + stepZ * i;
            const int tile = worldBlock(w, xx, y, zz);
            if (tile == BLOCK_TRIPWIRE_HOOK) {
                if ((worldData(w, xx, y, zz) & S_DIR) == OPPOSITE[dir]) receiverPos = i;
                break;
            } else if (tile == BLOCK_TRIPWIRE || i == wireSource) {
                const int wireData = i == wireSource ? wireSourceData : worldData(w, xx, y, zz);
                const bool wireArmed = (wireData & W_DISARMED) != W_DISARMED;
                const bool wirePowered = (wireData & W_POWERED) == W_POWERED;
                const bool wireSuspended = (wireData & W_SUSPENDED) == W_SUSPENDED;
                attached &= wireSuspended == suspended;
                powered |= wireArmed && wirePowered;
                wiresData[i] = wireData;
                if (i == wireSource) {
                    worldScheduleTick(w, x, y, z, id_, getTickDelay());
                    attached &= wireArmed;
                }
            } else {
                wiresData[i] = -1;
                attached = false;
            }
        }

        attached &= receiverPos > WIRE_DIST_MIN;
        powered &= attached;
        const int state = (attached ? S_ATTACHED : 0) | (powered ? S_POWERED : 0);
        data = dir | state;

        if (receiverPos > 0) {
            const int xx = x + stepX * receiverPos, zz = z + stepZ * receiverPos;
            const int opposite = OPPOSITE[dir];
            worldSetData(w, xx, y, zz, (unsigned char)(opposite | state));
            notifyNeighbors(w, xx, y, zz, opposite);
            playSound(xx, y, zz, attached, powered, wasAttached, wasPowered);
        }
        playSound(x, y, z, attached, powered, wasAttached, wasPowered);

        if (id_ > 0) {
            worldSetData(w, x, y, z, (unsigned char)data);
            if (canUpdate) notifyNeighbors(w, x, y, z, dir);
        }

        if (wasAttached != attached) {
            for (int i = 1; i < receiverPos; i++) {
                const int xx = x + stepX * i, zz = z + stepZ * i;
                int wireData = wiresData[i];
                if (wireData < 0) continue;
                if (attached) wireData |= W_ATTACHED;
                else          wireData &= ~W_ATTACHED;
                worldSetData(w, xx, y, zz, (unsigned char)wireData);
            }
        }
    }

    void tick(World* w, int x, int y, int z) {
        calculateState(w, x, y, z, id, worldData(w, x, y, z), true, -1, 0);
    }
    void randomTick(World* w, int x, int y, int z) { tick(w, x, y, z); }

    static void playSound(int x, int y, int z, bool attached, bool powered, bool wasAttached, bool wasPowered) {
        if (powered && !wasPowered)        g_level.playSound(x + 0.5f, y + 0.1f, z + 0.5f, "random.click", 0.4f, 0.6f);
        else if (!powered && wasPowered)   g_level.playSound(x + 0.5f, y + 0.1f, z + 0.5f, "random.click", 0.4f, 0.5f);
        else if (attached && !wasAttached) g_level.playSound(x + 0.5f, y + 0.1f, z + 0.5f, "random.click", 0.4f, 0.7f);
        else if (!attached && wasAttached)
            g_level.playSound(x + 0.5f, y + 0.1f, z + 0.5f, "random.bowhit", 0.4f,
                              1.2f / (Entity::sharedRandom.nextFloat() * 0.2f + 0.9f));
    }

    void notifyNeighbors(World* w, int x, int y, int z, int dir) {
        worldUpdateNeighborsAt(w, x, y, z, id);
        if (dir == 3)      worldUpdateNeighborsAt(w, x - 1, y, z, id);
        else if (dir == 1) worldUpdateNeighborsAt(w, x + 1, y, z, id);
        else if (dir == 0) worldUpdateNeighborsAt(w, x, y, z - 1, id);
        else if (dir == 2) worldUpdateNeighborsAt(w, x, y, z + 1, id);
    }

    void onRemove(World* w, int x, int y, int z) {

        const int data = worldData(w, x, y, z);
        const bool attached = (data & tripwire::S_ATTACHED) == tripwire::S_ATTACHED;
        const bool powered = (data & tripwire::S_POWERED) == tripwire::S_POWERED;
        if (attached || powered) calculateState(w, x, y, z, 0, data, false, -1, 0);
        if (powered) notifyNeighbors(w, x, y, z, data & tripwire::S_DIR);
    }

    bool getSignal(World* w, int x, int y, int z, int) {
        return (worldData(w, x, y, z) & tripwire::S_POWERED) == tripwire::S_POWERED;
    }
    bool getDirectSignal(World* w, int x, int y, int z, int dir) {
        const int data = worldData(w, x, y, z);
        if ((data & tripwire::S_POWERED) != tripwire::S_POWERED) return false;
        const int myDir = data & tripwire::S_DIR;
        if (myDir == 2 && dir == 2) return true;
        if (myDir == 0 && dir == 3) return true;
        if (myDir == 1 && dir == 4) return true;
        if (myDir == 3 && dir == 5) return true;
        return false;
    }
    bool isSignalSource() { return true; }
    Drop getResource(int) { return { (short)id, 1, 0 }; }
};

struct TripWireTile : Tile {
    TripWireTile(unsigned char i) : Tile(i, Material::decoration, false) {
        shape = SHAPE_REDSTONE; cube = false; solidPhys = false; scheduledTick = true;
        randomTicks = true;
    }
    int getAABB(const World*, int, int, int, BlockAABB[3]) { return 0; }
    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu; setTex(TEX_tripWire, col, row);
    }
    int getTickDelay() { return 20; }
    Drop getResource(int) { return { ITEM_STRING, 1, 0 }; }

    void neighborChanged(World* w, int x, int y, int z, int) {
        const int data = worldData(w, x, y, z);
        const bool wasSuspended = (data & tripwire::W_SUSPENDED) == tripwire::W_SUSPENDED;
        const bool isSuspended = !::isTopSolidBlocking(w, x, y - 1, z);
        if (wasSuspended != isSuspended) redstone::popTile(w, x, y, z);
    }

    void onPlace(World* w, int x, int y, int z) {
        const int data = ::isTopSolidBlocking(w, x, y - 1, z) ? 0 : tripwire::W_SUSPENDED;
        worldSetData(w, x, y, z, (unsigned char)data);
        updateSource(w, x, y, z, data);
    }
    void onRemove(World* w, int x, int y, int z) {
        updateSource(w, x, y, z, worldData(w, x, y, z) | tripwire::W_POWERED);
    }

    static void updateSource(World* w, int x, int y, int z, int data) {
        using namespace tripwire;
        for (int dir = 0; dir < 2; dir++) {
            for (int i = 1; i < WIRE_DIST_MAX; i++) {
                const int xx = x + STEP_X[dir] * i, zz = z + STEP_Z[dir] * i;
                const int tile = worldBlock(w, xx, y, zz);
                if (tile == BLOCK_TRIPWIRE_HOOK) {
                    const int sourceData = worldData(w, xx, y, zz);
                    if ((sourceData & S_DIR) == OPPOSITE[dir])
                        ((TripWireSourceTile*)Tile::tiles[BLOCK_TRIPWIRE_HOOK])
                            ->calculateState(w, xx, y, zz, tile, sourceData, true, i, data);
                    break;
                } else if (tile != BLOCK_TRIPWIRE) {
                    break;
                }
            }
        }
    }

    void entityInside(World* w, int x, int y, int z, Entity*) {
        if ((worldData(w, x, y, z) & tripwire::W_POWERED) == tripwire::W_POWERED) return;
        checkPressed(w, x, y, z);
    }
    void tick(World* w, int x, int y, int z) {
        if ((worldData(w, x, y, z) & tripwire::W_POWERED) != tripwire::W_POWERED) return;
        checkPressed(w, x, y, z);
    }
    void randomTick(World* w, int x, int y, int z) { tick(w, x, y, z); }

    void checkPressed(World* w, int x, int y, int z) {
        int data = worldData(w, x, y, z);
        const bool wasPressed = (data & tripwire::W_POWERED) == tripwire::W_POWERED;

        float b[3][6];
        tileShapeBoxes(w, x, y, z, id, (unsigned char)data, b);
        AABB box(b[0][0], b[0][1], b[0][2], b[0][3], b[0][4], b[0][5]);
        static EntityList entities;
        g_level.getEntities(0, box, entities);
        bool shouldBePressed = false;
        for (size_t i = 0; i < entities.size() && !shouldBePressed; i++) shouldBePressed = entities[i]->triggersPlates();

        Entity* p = (Entity*)g_level.player;
        if (!shouldBePressed && p && !p->removed && p->bb.intersects(box)) shouldBePressed = true;

        if (shouldBePressed && !wasPressed) data |= tripwire::W_POWERED;
        if (!shouldBePressed && wasPressed) data &= ~tripwire::W_POWERED;
        if (shouldBePressed != wasPressed) {
            worldSetData(w, x, y, z, (unsigned char)data);
            updateSource(w, x, y, z, data);
        }
        if (shouldBePressed) worldScheduleTick(w, x, y, z, id, getTickDelay());
    }
};

static void registerRedstoneTiles() {
    reg((new RedStoneDustTile(BLOCK_REDSTONE_WIRE))->setTextureName(TEX_redstoneDust_cross)->setDestroyTime(0.0f)->setSoundType(SOUND_STONE));
    reg((new NotGateTile(BLOCK_REDSTONE_TORCH_OFF, false))->setTextureName(TEX_redtorch)->setDestroyTime(0.0f)->setSoundType(SOUND_WOOD));
    reg((new NotGateTile(BLOCK_REDSTONE_TORCH_ON, true))->setTextureName(TEX_redtorch_lit)->setDestroyTime(0.0f)->setLightEmission(8 / 16.0f)->setSoundType(SOUND_WOOD));
    reg((new LeverTile(BLOCK_LEVER))->setTextureName(TEX_lever)->setDestroyTime(0.5f)->setSoundType(SOUND_WOOD));
    reg((new ButtonTile(BLOCK_BUTTON_STONE, false, Material::decoration))->setTextureName(TEX_stone)->setDestroyTime(0.5f)->setSoundType(SOUND_STONE));
    reg((new ButtonTile(BLOCK_BUTTON_WOOD, true, Material::decoration))->setTextureName(TEX_wood)->setDestroyTime(0.5f)->setSoundType(SOUND_WOOD));
    reg((new PressurePlateTile(BLOCK_PRESSURE_PLATE_STONE, Material::stone, PressurePlateTile::mobs))->setTextureName(TEX_stone)->setDestroyTime(0.5f)->setSoundType(SOUND_STONE));
    reg((new PressurePlateTile(BLOCK_PRESSURE_PLATE_WOOD, Material::wood, PressurePlateTile::everything))->setTextureName(TEX_wood)->setDestroyTime(0.5f)->setSoundType(SOUND_WOOD));
    reg((new DiodeTile(BLOCK_REPEATER_OFF, false))->setTextureName(TEX_repeater)->setDestroyTime(0.0f)->setSoundType(SOUND_WOOD));
    reg((new DiodeTile(BLOCK_REPEATER_ON, true))->setTextureName(TEX_repeater_lit)->setDestroyTime(0.0f)->setLightEmission(10 / 16.0f)->setSoundType(SOUND_WOOD));
    reg((new DetectorRailTile(BLOCK_DETECTOR_RAIL))->setDestroyTime(0.7f)->setSoundType(SOUND_METAL));
    reg((new PistonBaseTile(BLOCK_PISTON_STICKY, true))->setDestroyTime(0.5f)->setSoundType(SOUND_STONE));
    reg((new PistonBaseTile(BLOCK_PISTON, false))->setDestroyTime(0.5f)->setSoundType(SOUND_STONE));
    reg((new PistonExtensionTile(BLOCK_PISTON_HEAD))->setDestroyTime(0.5f)->setSoundType(SOUND_STONE));
    reg((new PistonMovingPiece(BLOCK_PISTON_MOVING))->setDestroyTime(-1.0f));
    reg((new DispenserTile(BLOCK_DISPENSER))->setDestroyTime(3.5f)->setSoundType(SOUND_STONE));
    reg((new MusicTile(BLOCK_NOTEBLOCK))->setTextureName(TEX_musicBlock)->setDestroyTime(0.8f));
    reg((new TripWireSourceTile(BLOCK_TRIPWIRE_HOOK))->setTextureName(TEX_tripWireSource));
    reg((new TripWireTile(BLOCK_TRIPWIRE))->setTextureName(TEX_tripWire));
    reg((new RedlightTile(BLOCK_REDSTONE_LAMP, false))->setTextureName(TEX_redstoneLight)->setDestroyTime(0.3f)->setSoundType(SOUND_GLASS));
    reg((new RedlightTile(BLOCK_REDSTONE_LAMP_LIT, true))->setTextureName(TEX_redstoneLight_lit)->setDestroyTime(0.3f)->setLightEmission(1.0f)->setSoundType(SOUND_GLASS));
}

static void markRedstoneOnPlace() {
    static const unsigned char IDS[] = {
        BLOCK_REDSTONE_WIRE, BLOCK_REDSTONE_TORCH_OFF, BLOCK_REDSTONE_TORCH_ON, BLOCK_LEVER,
        BLOCK_BUTTON_STONE, BLOCK_BUTTON_WOOD, BLOCK_PRESSURE_PLATE_STONE, BLOCK_PRESSURE_PLATE_WOOD,
        BLOCK_REPEATER_OFF, BLOCK_REPEATER_ON, BLOCK_REDSTONE_LAMP, BLOCK_REDSTONE_LAMP_LIT,
        BLOCK_PISTON, BLOCK_PISTON_STICKY, BLOCK_PISTON_HEAD, BLOCK_PISTON_MOVING,
        BLOCK_TRIPWIRE_HOOK, BLOCK_TRIPWIRE,
        BLOCK_PRESSURE_PLATE_GOLD, BLOCK_PRESSURE_PLATE_IRON, BLOCK_DAYLIGHT_SENSOR,
    };
    for (unsigned i = 0; i < sizeof(IDS); i++) Tile::callsOnPlace[IDS[i]] = true;
}
