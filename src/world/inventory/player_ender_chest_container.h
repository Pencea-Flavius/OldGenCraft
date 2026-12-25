
#ifndef MCPSP_WORLD_INVENTORY_PLAYER_ENDER_CHEST_CONTAINER_H
#define MCPSP_WORLD_INVENTORY_PLAYER_ENDER_CHEST_CONTAINER_H

#include "world/inventory/filling_container.h"

class EnderChestTileEntity;
class ListTag;

class PlayerEnderChestContainer : public FillingContainer {
public:
    PlayerEnderChestContainer();

    void setActiveChest(EnderChestTileEntity* chest) { activeChest = chest; }

    void forgetChest(EnderChestTileEntity* chest) { if (activeChest == chest) activeChest = 0; }

    void setItemsByTag(ListTag* enderItemsList);
    ListTag* createTag();

    std::string getName() const { return "Ender Chest"; }
    bool stillValid(Player* player);
    void startOpen();
    void stopOpen();

private:
    EnderChestTileEntity* activeChest;
};

#endif
