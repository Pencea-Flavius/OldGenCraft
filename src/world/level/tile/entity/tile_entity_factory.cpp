#include "world/level/tile/entity/tile_entity_factory.h"
#include "world/level/tile/entity/tile_entity.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "world/level/tile/entity/music_tile_entity.h"
#include "world/level/tile/entity/dispenser_tile_entity.h"
#include "world/level/tile/entity/piston_piece_entity.h"
#include "world/level/tile/entity/record_player_tile_entity.h"
#include "world/level/tile/entity/brewing_stand_tile_entity.h"
#include "world/level/tile/entity/enchantment_table_entity.h"
#include "world/level/tile/entity/end_portal_tile_entity.h"
#include "world/level/tile/entity/ender_chest_tile_entity.h"
#include "world/level/tile/entity/hopper_tile_entity.h"
#include "world/level/tile/entity/beacon_tile_entity.h"
#include "world/level/tile/entity/comparator_tile_entity.h"
#include "nbt/compound_tag.h"

namespace TileEntityFactory {

TileEntity* createTileEntity(int type) {
    switch (type) {
        case TE_SIGN:    return new SignTileEntity();
        case TE_CHEST:   return new ChestTileEntity();
        case TE_FURNACE: return new FurnaceTileEntity();
        case TE_MOB_SPAWNER: return new MobSpawnerTileEntity();
        case TE_SKULL:       return new SkullTileEntity();
        case TE_MUSIC:       return new MusicTileEntity();
        case TE_TRAP:        return new DispenserTileEntity();
        case TE_PISTON:      return new PistonPieceEntity();
        case TE_RECORD_PLAYER: return new RecordPlayerTileEntity();
        case TE_BREWING_STAND: return new BrewingStandTileEntity();
        case TE_ENCHANTMENT_TABLE: return new EnchantmentTableEntity();
        case TE_END_PORTAL:  return new TheEndPortalTileEntity();
        case TE_ENDER_CHEST: return new EnderChestTileEntity();
        case TE_HOPPER:      return new HopperTileEntity();
        case TE_DROPPER:     return new DispenserTileEntity(TE_DROPPER);
        case TE_COMPARATOR:  return new ComparatorTileEntity();
        case TE_BEACON:      return new BeaconTileEntity();
    }
    return 0;
}

TileEntity* loadTileEntity(CompoundTag* tag, Level* level) {
    if (!tag || !tag->contains("id")) return 0;
    TileEntity* te = createTileEntity(tag->getInt("id"));
    if (te) {
        te->level = level;
        te->load(tag);
    }
    return te;
}

}
