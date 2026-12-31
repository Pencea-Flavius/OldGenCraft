#ifndef MCPSP_WORLD_LEVEL_TILE_TILE_GUI_HOOKS_H
#define MCPSP_WORLD_LEVEL_TILE_TILE_GUI_HOOKS_H

class SignTileEntity;
class FurnaceTileEntity;
class Container;
class Villager;
class BrewingStandTileEntity;
class BeaconTileEntity;

void guiOpenSignEditor(SignTileEntity* te);
void guiOpenFurnace(FurnaceTileEntity* te);
void guiOpenContainer(Container* c);
void guiOpenCrafting(int x, int y, int z);
void guiChatMessage(const char* msg);

void guiPlayRecord(int disc, int x, int y, int z);

void guiOpenBrewingStand(BrewingStandTileEntity* te);
void guiOpenBeacon(BeaconTileEntity* te);

void guiOpenEnchanting(int x, int y, int z);

void guiOpenEndPoem();
void guiOpenRepairing(int x, int y, int z);
void guiOpenFireworks();
void guiOpenBook();

void guiOpenTrading(Villager* v);

bool guiContainerMenuOpen();

const char* guiPlayerName(const void* who);

#endif
