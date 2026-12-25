
struct TheEndPortalFrameTile : Tile {
    static const int EYE_BIT = 4;
    explicit TheEndPortalFrameTile(unsigned char i) : Tile(i, Material::glass, false) {
        shape = SHAPE_PORTAL_FRAME;
        cube = false;
    }
    static bool hasEye(int data) { return (data & EYE_BIT) != 0; }

    void getTexture(unsigned char, int f, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        setTex(f == F_TOP ? TEX_endframe_top : f == F_DOWN ? TEX_whiteStone : TEX_endframe_side, col, row);
    }

    int getAABB(const World* w, int x, int y, int z, BlockAABB out[TILE_MAX_BOXES]) {
        out[0].x0 = (float)x; out[0].y0 = (float)y; out[0].z0 = (float)z;
        out[0].x1 = x + 1.0f; out[0].y1 = y + 13.0f / 16; out[0].z1 = z + 1.0f;
        if (!hasEye(worldData(w, x, y, z))) return 1;
        out[1].x0 = x + 5.0f / 16; out[1].y0 = y + 13.0f / 16; out[1].z0 = z + 5.0f / 16;
        out[1].x1 = x + 11.0f / 16; out[1].y1 = y + 1.0f;      out[1].z1 = z + 11.0f / 16;
        return 2;
    }
    int getAnalogOutput(World* w, int x, int y, int z) { return hasEye(worldData(w, x, y, z)) ? 15 : 0; }

    Drop getResource(int) { Drop d = { 0, 0, 0 }; return d; }

    void setPlacedBy(World* w, int x, int y, int z, Player* by) {
        if (!by) return;
        const int dir = (((Mth::floor(by->yRot * 4 / 360 + 0.5f)) & 3) + 2) % 4;
        worldSetData(w, x, y, z, (unsigned char)dir);
    }
};

bool g_endPortalAllowAnywhere = false;

struct TheEndPortalTile : EntityTile {
    explicit TheEndPortalTile(unsigned char i) : EntityTile(i, Material::portal, false) {
        shape = SHAPE_INVISIBLE;
        cube = false;
        solidPhys = false;
    }
    int getTileEntityType() { return TE_END_PORTAL; }
    int getAABB(const World*, int, int, int, BlockAABB*) { return 0; }
    int getResourceCount(int, Random&) { return 0; }

    void entityInside(World*, int, int y, int, Entity* e) {
        if (!e || e->riding || e->rider || !e->isPlayer()) return;

        if (e->bb.y0 >= y + 12 / 16.0f) return;
        int px = 0, pz = 0;
        if (g_dimension == DIM_OVERWORLD && !g_level.hasStrongholdEndPortal &&
            structuresStrongholdEndPortal(&px, &pz)) {
            g_level.xStrongholdEndPortal = px;
            g_level.zStrongholdEndPortal = pz;
            g_level.hasStrongholdEndPortal = true;
        }
        ((Player*)e)->changeDimension(DIM_END);
    }

    void animateTick(World*, int xt, int yt, int zt) {
        particlesEndPortal(xt + animRand(), yt + 0.8f, zt + animRand());
    }

    void onPlace(World* w, int x, int y, int z) {
        if (!g_endPortalAllowAnywhere && g_dimension != DIM_OVERWORLD) {
            worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
            return;
        }
        EntityTile::onPlace(w, x, y, z);
    }
};

struct EnderChestTile : EntityTile {
    explicit EnderChestTile(unsigned char i) : EntityTile(i, Material::stone, false) {
        shape = SHAPE_CHEST;
        cube = false;
    }
    int getTileEntityType() { return TE_ENDER_CHEST; }

    void getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
        *tint = 0xFFFFFFFFu;
        setTex(TEX_obsidian, col, row);
    }
    Drop getResource(int) { Drop d = { BLOCK_OBSIDIAN, 8, 0 }; return d; }
    int getResourceCount(int, Random&) { return 8; }
    bool isSilkTouchable() const { return true; }

    void setPlacedBy(World* w, int x, int y, int z, Player* by) {
        if (by) worldSetData(w, x, y, z, (unsigned char)facingFromYaw(by->yRot));
    }

    bool use(World* w, int x, int y, int z, Player* player) {
        PlayerEnderChestContainer* container = player ? player->getEnderChestInventory() : 0;
        TileEntity* te = g_level.getTileEntity(x, y, z);
        if (!container || !te || te->type != TE_ENDER_CHEST) return true;
        if (redstone::solidBlocking(w, x, y + 1, z)) return true;
        container->setActiveChest((EnderChestTileEntity*)te);
        guiOpenContainer(container);
        return true;
    }

    void animateTick(World*, int xt, int yt, int zt) {
        for (int i = 0; i < 3; i++) {
            float y = yt + animRand();
            const int flipX = (rand() % 2) * 2 - 1;
            const int flipZ = (rand() % 2) * 2 - 1;
            float xa = (animRand() - 0.5f) * 0.125f;
            float ya = (animRand() - 0.5f) * 0.125f;
            float za = (animRand() - 0.5f) * 0.125f;
            const float z = zt + 0.5f + 0.25f * flipZ;
            za = (animRand() * 1) * flipZ;
            const float x = xt + 0.5f + 0.25f * flipX;
            xa = (animRand() * 1) * flipX;
            particlesEnder(x, y, z, xa, ya, za);
        }
    }
};

struct EggTile : Tile {
    explicit EggTile(unsigned char i) : Tile(i, Material::egg, false) {
        shape = SHAPE_EGG;
        cube = false;
        scheduledTick = true;
    }
    int getTickDelay() { return 3; }
    void onPlace(World* w, int x, int y, int z) { worldScheduleTick(w, x, y, z, id, getTickDelay()); }
    void neighborChanged(World* w, int x, int y, int z) { worldScheduleTick(w, x, y, z, id, getTickDelay()); }
    void tick(World* w, int x, int y, int z) { checkSlide(w, x, y, z); }
    void checkSlide(World* w, int x, int y, int z) {
        if (HeavyTile::isFree(w, x, y - 1, z) && y >= 0) {
            if (HeavyTile::dropsInstantly(w, x, y, z, id)) return;
            if (!Entity::hasFreeSlot()) { worldScheduleTick(w, x, y, z, id, getTickDelay()); return; }
            g_level.addEntity(new FallingTile(&g_level, x + 0.5f, y + 0.5f, z + 0.5f, id, worldData(w, x, y, z)));
        }
    }
    bool use(World* w, int x, int y, int z, Player*) { teleport(w, x, y, z); return true; }
    void attack(World* w, int x, int y, int z, Player*) { teleport(w, x, y, z); }
    void teleport(World* w, int x, int y, int z) {
        if (worldBlock(w, x, y, z) != id) return;
        for (int i = 0; i < 1000; i++) {
            const int xt = x + rand() % 16 - rand() % 16;
            const int yt = y + rand() % 8 - rand() % 8;
            const int zt = z + rand() % 16 - rand() % 16;
            if (worldBlock(w, xt, yt, zt) == BLOCK_AIR) {
                worldSetTileUpdate(w, xt, yt, zt, id, worldData(w, x, y, z));
                worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
                generateTeleportParticles(xt, yt, zt, x - xt, y - yt, z - zt);
                return;
            }
        }
    }

    static void generateTeleportParticles(int xt, int yt, int zt, int deltaX, int deltaY, int deltaZ) {
        for (int j = 0; j < 128; j++) {
            const float d = animRand();
            const float xa = (animRand() - 0.5f) * 0.2f;
            const float ya = (animRand() - 0.5f) * 0.2f;
            const float za = (animRand() - 0.5f) * 0.2f;
            const float x = xt + deltaX * d + (animRand() - 0.5f) * 1 + 0.5f;
            const float y = yt + deltaY * d + animRand() * 1 - 0.5f;
            const float z = zt + deltaZ * d + (animRand() - 0.5f) * 1 + 0.5f;
            particlesEnder(x, y, z, xa, ya, za);
        }
    }
};
