
#ifndef MCPSP_CLIENT_RENDERER_TILEENTITY_TILE_ENTITY_RENDERER_H
#define MCPSP_CLIENT_RENDERER_TILEENTITY_TILE_ENTITY_RENDERER_H

class Level;

void renderAllTileEntities(Level* level, float a);

unsigned int tileEntityLightColor(Level* level, int x, int y, int z);

class ChestTileEntity;

void renderChestTile(ChestTileEntity* chest, float a);
class MobSpawnerTileEntity;

void renderMobSpawner(MobSpawnerTileEntity* spawner, float a);
class SkullTileEntity;

void renderSkullTile(SkullTileEntity* skull, float a);

void renderSkullModel(int type, float rotDeg, unsigned int col, const float* toWorld = 0);
class PistonPieceEntity;
void renderPistonPiece(PistonPieceEntity* e, float a);
class SignTileEntity;

void renderSign(SignTileEntity* sign, float a);
void signRendererFree();
class EnchantmentTableEntity;

void renderEnchantTable(EnchantmentTableEntity* table, float a);
class BeaconTileEntity;

void renderBeacon(BeaconTileEntity* te, float a);
class TheEndPortalTileEntity;

void renderEndPortalTile(TheEndPortalTileEntity* e, float a);

void bookModelRender(float time, float ff1, float ff2, float open, unsigned int col, bool mirrored);

void renderPistonLanded();

void mobSpawnerRendererFree();

const struct Texture* chestModelTexture();
const struct Texture* trappedChestModelTexture(bool dbl = false);

class EnderChestTileEntity;
void renderEnderChestTile(EnderChestTileEntity* chest, float a);
const struct Texture* enderChestModelTexture();

struct ChunkVertex;
int chestBuildHeldMesh(ChunkVertex* out);

struct Texture;

Texture* signBoardTexture();

#endif
