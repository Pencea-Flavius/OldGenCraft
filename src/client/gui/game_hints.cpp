
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif
#include "render/render_manager.h"
#include "platform/sys.h"
#include "client/gui/game_hints.h"
#include "client/gui/strings.h"
#include "world/entity/entity_types.h"

#include <cstdio>
#include <cstring>

#include "platform/input.h"

int g_hints = 1;

void optionsSaveLater();

int craftScreenGroup();
int craftScreenSelectedItem();
extern int g_hideGui;

namespace {

#ifndef HINTS_NOW_MS
unsigned int HINTS_NOW_MS() { return (unsigned int)(sysTimeUs64() / 1000); }
#endif

enum eTutorial_Hint {
    e_Tutorial_Hint_Always_On, e_Tutorial_Hint_Hold_To_Mine, e_Tutorial_Hint_Tool_Damaged,
    e_Tutorial_Hint_Swim_Up, e_Tutorial_Hint_Unused_2, e_Tutorial_Hint_Unused_3,
    e_Tutorial_Hint_Unused_4, e_Tutorial_Hint_Unused_5, e_Tutorial_Hint_Unused_6,
    e_Tutorial_Hint_Unused_7, e_Tutorial_Hint_Unused_8, e_Tutorial_Hint_Unused_9,
    e_Tutorial_Hint_Unused_10, e_Tutorial_Hint_Rock, e_Tutorial_Hint_Stone, e_Tutorial_Hint_Planks,
    e_Tutorial_Hint_Sapling, e_Tutorial_Hint_Unbreakable, e_Tutorial_Hint_Water,
    e_Tutorial_Hint_Lava, e_Tutorial_Hint_Sand, e_Tutorial_Hint_Gravel, e_Tutorial_Hint_Gold_Ore,
    e_Tutorial_Hint_Iron_Ore, e_Tutorial_Hint_Coal_Ore, e_Tutorial_Hint_Tree_Trunk,
    e_Tutorial_Hint_Leaves, e_Tutorial_Hint_Glass, e_Tutorial_Hint_Lapis_Ore,
    e_Tutorial_Hint_Lapis_Block, e_Tutorial_Hint_Dispenser, e_Tutorial_Hint_Sandstone,
    e_Tutorial_Hint_Note_Block, e_Tutorial_Hint_Powered_Rail, e_Tutorial_Hint_Detector_Rail,
    e_Tutorial_Hint_Tall_Grass, e_Tutorial_Hint_Wool, e_Tutorial_Hint_Flower,
    e_Tutorial_Hint_Mushroom, e_Tutorial_Hint_Gold_Block, e_Tutorial_Hint_Iron_Block,
    e_Tutorial_Hint_Stone_Slab, e_Tutorial_Hint_Red_Brick, e_Tutorial_Hint_Tnt,
    e_Tutorial_Hint_Bookshelf, e_Tutorial_Hint_Moss_Stone, e_Tutorial_Hint_Obsidian,
    e_Tutorial_Hint_Torch, e_Tutorial_Hint_MobSpawner, e_Tutorial_Hint_Chest,
    e_Tutorial_Hint_Redstone, e_Tutorial_Hint_Diamond_Ore, e_Tutorial_Hint_Diamond_Block,
    e_Tutorial_Hint_Crafting_Table, e_Tutorial_Hint_Crops, e_Tutorial_Hint_Farmland,
    e_Tutorial_Hint_Furnace, e_Tutorial_Hint_Sign, e_Tutorial_Hint_Door_Wood,
    e_Tutorial_Hint_Ladder, e_Tutorial_Hint_Stairs_Stone, e_Tutorial_Hint_Rail,
    e_Tutorial_Hint_Lever, e_Tutorial_Hint_PressurePlate, e_Tutorial_Hint_Door_Iron,
    e_Tutorial_Hint_Redstone_Ore, e_Tutorial_Hint_Redstone_Torch, e_Tutorial_Hint_Button,
    e_Tutorial_Hint_Snow, e_Tutorial_Hint_Ice, e_Tutorial_Hint_Cactus, e_Tutorial_Hint_Clay,
    e_Tutorial_Hint_Sugarcane, e_Tutorial_Hint_Record_Player, e_Tutorial_Hint_Pumpkin,
    e_Tutorial_Hint_Hell_Rock, e_Tutorial_Hint_Hell_Sand, e_Tutorial_Hint_Glowstone,
    e_Tutorial_Hint_Portal, e_Tutorial_Hint_Pumpkin_Lit, e_Tutorial_Hint_Cake,
    e_Tutorial_Hint_Redstone_Repeater, e_Tutorial_Hint_Trapdoor, e_Tutorial_Hint_Piston,
    e_Tutorial_Hint_Sticky_Piston, e_Tutorial_Hint_Monster_Stone_Egg,
    e_Tutorial_Hint_Stone_Brick_Smooth, e_Tutorial_Hint_Huge_Mushroom, e_Tutorial_Hint_Iron_Fence,
    e_Tutorial_Hint_Thin_Glass, e_Tutorial_Hint_Melon, e_Tutorial_Hint_Vine,
    e_Tutorial_Hint_Fence_Gate, e_Tutorial_Hint_Mycel, e_Tutorial_Hint_Water_Lily,
    e_Tutorial_Hint_Nether_Brick, e_Tutorial_Hint_Nether_Fence, e_Tutorial_Hint_Nether_Stalk,
    e_Tutorial_Hint_Enchant_Table, e_Tutorial_Hint_Brewing_Stand, e_Tutorial_Hint_Cauldron,
    e_Tutorial_Hint_End_Portal, e_Tutorial_Hint_End_Portal_Frame, e_Tutorial_Hint_Squid,
    e_Tutorial_Hint_Cow, e_Tutorial_Hint_Sheep, e_Tutorial_Hint_Chicken, e_Tutorial_Hint_Pig,
    e_Tutorial_Hint_Wolf, e_Tutorial_Hint_Creeper, e_Tutorial_Hint_Skeleton, e_Tutorial_Hint_Spider,
    e_Tutorial_Hint_Zombie, e_Tutorial_Hint_Pig_Zombie, e_Tutorial_Hint_Ghast,
    e_Tutorial_Hint_Slime, e_Tutorial_Hint_Enderman, e_Tutorial_Hint_Silverfish,
    e_Tutorial_Hint_Cave_Spider, e_Tutorial_Hint_MushroomCow, e_Tutorial_Hint_SnowMan,
    e_Tutorial_Hint_IronGolem, e_Tutorial_Hint_EnderDragon, e_Tutorial_Hint_Blaze,
    e_Tutorial_Hint_Lava_Slime, e_Tutorial_Hint_Ozelot, e_Tutorial_Hint_Villager,
    e_Tutorial_Hint_Item_Shovel, e_Tutorial_Hint_Item_Hatchet, e_Tutorial_Hint_Item_Pickaxe,
    e_Tutorial_Hint_Item_Flint_And_Steel, e_Tutorial_Hint_Item_Apple, e_Tutorial_Hint_Item_Bow,
    e_Tutorial_Hint_Item_Arrow, e_Tutorial_Hint_Item_Coal, e_Tutorial_Hint_Item_Diamond,
    e_Tutorial_Hint_Item_Iron_Ingot, e_Tutorial_Hint_Item_Gold_Ingot, e_Tutorial_Hint_Item_Sword,
    e_Tutorial_Hint_Item_Stick, e_Tutorial_Hint_Item_Bowl, e_Tutorial_Hint_Item_Mushroom_Stew,
    e_Tutorial_Hint_Item_String, e_Tutorial_Hint_Item_Feather, e_Tutorial_Hint_Item_Sulphur,
    e_Tutorial_Hint_Item_Hoe, e_Tutorial_Hint_Item_Seeds, e_Tutorial_Hint_Item_Wheat,
    e_Tutorial_Hint_Item_Bread, e_Tutorial_Hint_Item_Helmet, e_Tutorial_Hint_Item_Chestplate,
    e_Tutorial_Hint_Item_Leggings, e_Tutorial_Hint_Item_Boots, e_Tutorial_Hint_Item_Flint,
    e_Tutorial_Hint_Item_Porkchop_Raw, e_Tutorial_Hint_Item_Porkchop_Cooked,
    e_Tutorial_Hint_Item_Painting, e_Tutorial_Hint_Item_Apple_Gold, e_Tutorial_Hint_Item_Sign,
    e_Tutorial_Hint_Item_Door_Wood, e_Tutorial_Hint_Item_Bucket_Empty,
    e_Tutorial_Hint_Item_Bucket_Water, e_Tutorial_Hint_Item_Bucket_Lava,
    e_Tutorial_Hint_Item_Minecart, e_Tutorial_Hint_Item_Saddle, e_Tutorial_Hint_Item_Door_Iron,
    e_Tutorial_Hint_Item_Redstone, e_Tutorial_Hint_Item_Snowball, e_Tutorial_Hint_Item_Boat,
    e_Tutorial_Hint_Item_Leather, e_Tutorial_Hint_Item_Milk, e_Tutorial_Hint_Item_Brick,
    e_Tutorial_Hint_Item_Clay, e_Tutorial_Hint_Item_Reeds, e_Tutorial_Hint_Item_Paper,
    e_Tutorial_Hint_Item_Book, e_Tutorial_Hint_Item_Slimeball, e_Tutorial_Hint_Item_Minecart_Chest,
    e_Tutorial_Hint_Item_Minecart_Furnace, e_Tutorial_Hint_Item_Egg, e_Tutorial_Hint_Item_Compass,
    e_Tutorial_Hint_Item_Clock, e_Tutorial_Hint_Item_Yellow_Dust, e_Tutorial_Hint_Item_Fish_Raw,
    e_Tutorial_Hint_Item_Fish_Cooked, e_Tutorial_Hint_Item_Dye_Powder, e_Tutorial_Hint_Item_Bone,
    e_Tutorial_Hint_Item_Sugar, e_Tutorial_Hint_Item_Cake, e_Tutorial_Hint_Item_Diode,
    e_Tutorial_Hint_Item_Cookie, e_Tutorial_Hint_Item_Map, e_Tutorial_Hint_Item_Record,
    e_Tutorial_Hint_White_Stone, e_Tutorial_Hint_Dragon_Egg, e_Tutorial_Hint_RedstoneLamp,
    e_Tutorial_Hint_Cocoa, e_Tutorial_Hint_EmeraldOre, e_Tutorial_Hint_EmeraldBlock,
    e_Tutorial_Hint_EnderChest, e_Tutorial_Hint_TripwireSource, e_Tutorial_Hint_Tripwire,
    e_Tutorial_Hint_CobblestoneWall, e_Tutorial_Hint_Flowerpot, e_Tutorial_Hint_Anvil,
    e_Tutorial_Hint_QuartzOre, e_Tutorial_Hint_QuartzBlock, e_Tutorial_Hint_WoolCarpet,
    e_Tutorial_Hint_Potato, e_Tutorial_Hint_Carrot, e_Tutorial_Hint_Item_Unused_18,
    e_Tutorial_Hint_Item_Unused_19, e_Tutorial_Hint_Item_Unused_20, e_Tutorial_Hint_Item_Max,
};

const unsigned int HINT_DELAY_MS   = 14000;
const unsigned int DISPLAY_MS      = 7000;
const unsigned int MIN_DISPLAY_MS  = 2000;
const int MAX_MINE_REPEATS         = 20;

enum { H_DIGGER, H_HOLD_TO_MINE, H_NO_INGREDIENTS, H_TOOL_DAMAGED, H_LOOK_TILE, H_LOOK_ENTITY, H_SWIM_UP, H_AREA };

struct HintDef {
    unsigned char state;
    unsigned char type;
    unsigned char id;
    unsigned short descId;
    unsigned short titleId;
    signed char iconOverride;
    short iconItem;
    signed char iData, iDataOverride;
    unsigned char n;
    short a[9];
};

#define BASIC(st, ty, h, d) { st, ty, h, d, 0, -1, 0, -1, -1, 0, {0} }

#define LOOK_TILE(h, icon, d, dov, n, ...) \
    { HINT_STATE_GAMEPLAY, H_LOOK_TILE, h, 0, 0, (signed char)((icon) >= 0 ? 0 : (icon)), \
      (short)((icon) >= 0 ? (icon) : 0), d, dov, n, {__VA_ARGS__} }
#define LOOK_ENTITY(h, d, t, type) { HINT_STATE_GAMEPLAY, H_LOOK_ENTITY, h, d, t, -1, 0, -1, -1, 1, {type} }
#define DIGGER(h, d, ...) { HINT_STATE_GAMEPLAY, H_DIGGER, h, d, 0, -1, 0, -1, -1, 5, {__VA_ARGS__} }

const HintDef kHints[] = {
    BASIC(HINT_STATE_GAMEPLAY, H_HOLD_TO_MINE, e_Tutorial_Hint_Hold_To_Mine, IDS_TUTORIAL_HINT_HOLD_TO_MINE),
    BASIC(HINT_STATE_GAMEPLAY, H_TOOL_DAMAGED, e_Tutorial_Hint_Tool_Damaged, IDS_TUTORIAL_HINT_TOOL_DAMAGED),
    BASIC(HINT_STATE_GAMEPLAY, H_SWIM_UP,      e_Tutorial_Hint_Swim_Up,      IDS_TUTORIAL_HINT_SWIM_UP),

    LOOK_TILE(e_Tutorial_Hint_Rock, -1, -1, -1, 1, 1),
    LOOK_TILE(e_Tutorial_Hint_Stone, -1, -1, -1, 1, 4),
    LOOK_TILE(e_Tutorial_Hint_Planks, -1, -1, -1, 1, 5),
    LOOK_TILE(e_Tutorial_Hint_Sapling, -1, -1, -1, 1, 6),
    LOOK_TILE(e_Tutorial_Hint_Unbreakable, -1, -1, -1, 1, 7),
    LOOK_TILE(e_Tutorial_Hint_Water, -1, -1, -1, 2, 8, 9),
    LOOK_TILE(e_Tutorial_Hint_Lava, -1, -1, -1, 2, 10, 11),
    LOOK_TILE(e_Tutorial_Hint_Sand, -1, -1, -1, 1, 12),
    LOOK_TILE(e_Tutorial_Hint_Gravel, -1, -1, -1, 1, 13),
    LOOK_TILE(e_Tutorial_Hint_Gold_Ore, -1, -1, -1, 1, 14),
    LOOK_TILE(e_Tutorial_Hint_Iron_Ore, -1, -1, -1, 1, 15),
    LOOK_TILE(e_Tutorial_Hint_Coal_Ore, -1, -1, -1, 1, 16),
    LOOK_TILE(e_Tutorial_Hint_Tree_Trunk, -1, -1, -1, 1, 17),
    LOOK_TILE(e_Tutorial_Hint_Leaves, -1, -1, -1, 1, 18),
    LOOK_TILE(e_Tutorial_Hint_Glass, -1, -1, -1, 1, 20),
    LOOK_TILE(e_Tutorial_Hint_Lapis_Ore, -1, -1, -1, 1, 21),
    LOOK_TILE(e_Tutorial_Hint_Lapis_Block, -1, -1, -1, 1, 22),
    LOOK_TILE(e_Tutorial_Hint_Dispenser, -1, -1, -1, 1, 23),
    LOOK_TILE(e_Tutorial_Hint_Sandstone, -1, 0, -1, 1, 24),
    LOOK_TILE(e_Tutorial_Hint_Sandstone, -1, 1, -1, 1, 24),
    LOOK_TILE(e_Tutorial_Hint_Sandstone, -1, 2, -1, 1, 24),
    LOOK_TILE(e_Tutorial_Hint_Note_Block, -1, -1, -1, 1, 25),
    LOOK_TILE(e_Tutorial_Hint_Powered_Rail, -1, -1, -1, 1, 27),
    LOOK_TILE(e_Tutorial_Hint_Detector_Rail, -1, -1, -1, 1, 28),
    LOOK_TILE(e_Tutorial_Hint_Tall_Grass, -1, 0, -1, 1, 31),
    LOOK_TILE(e_Tutorial_Hint_Tall_Grass, -1, 1, -1, 1, 31),
    LOOK_TILE(e_Tutorial_Hint_Tall_Grass, -1, 2, -1, 1, 31),
    LOOK_TILE(e_Tutorial_Hint_Wool, -1, -1, -1, 1, 35),
    LOOK_TILE(e_Tutorial_Hint_Flower, -1, -1, -1, 2, 37, 38),
    LOOK_TILE(e_Tutorial_Hint_Mushroom, -1, -1, -1, 2, 39, 40),
    LOOK_TILE(e_Tutorial_Hint_Gold_Block, -1, -1, -1, 1, 41),
    LOOK_TILE(e_Tutorial_Hint_Iron_Block, -1, -1, -1, 1, 42),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 0, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 1, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 2, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 3, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 4, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 5, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 6, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 7, -1, 2, 44, 43),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 2, -1, 2, 158, 157),
    LOOK_TILE(e_Tutorial_Hint_Stone_Slab, -1, 1, -1, 2, 158, 157),
    LOOK_TILE(e_Tutorial_Hint_Red_Brick, -1, -1, -1, 1, 45),
    LOOK_TILE(e_Tutorial_Hint_Tnt, -1, -1, -1, 1, 46),
    LOOK_TILE(e_Tutorial_Hint_Bookshelf, -1, -1, -1, 1, 47),
    LOOK_TILE(e_Tutorial_Hint_Moss_Stone, -1, -1, -1, 1, 48),
    LOOK_TILE(e_Tutorial_Hint_Obsidian, -1, -1, -1, 1, 49),
    LOOK_TILE(e_Tutorial_Hint_Torch, -1, -1, -1, 1, 50),
    LOOK_TILE(e_Tutorial_Hint_MobSpawner, -1, -1, -1, 1, 52),
    LOOK_TILE(e_Tutorial_Hint_Chest, -1, -1, -1, 1, 54),
    LOOK_TILE(e_Tutorial_Hint_Redstone, 331, -1, -1, 1, 55),
    LOOK_TILE(e_Tutorial_Hint_Diamond_Ore, -1, -1, -1, 1, 56),
    LOOK_TILE(e_Tutorial_Hint_Diamond_Block, -1, -1, -1, 1, 57),
    LOOK_TILE(e_Tutorial_Hint_Crafting_Table, -1, -1, -1, 1, 58),
    LOOK_TILE(e_Tutorial_Hint_Crops, -1, -1, 7, 1, 59),
    LOOK_TILE(e_Tutorial_Hint_Farmland, -1, -1, -1, 1, 60),
    LOOK_TILE(e_Tutorial_Hint_Furnace, -1, -1, -1, 2, 61, 62),
    LOOK_TILE(e_Tutorial_Hint_Sign, 323, -1, -1, 2, 63, 68),
    LOOK_TILE(e_Tutorial_Hint_Door_Wood, 324, -1, -1, 1, 64),
    LOOK_TILE(e_Tutorial_Hint_Ladder, -1, -1, -1, 1, 65),
    LOOK_TILE(e_Tutorial_Hint_Stairs_Stone, -1, -1, -1, 9, 67, 108, 109, 53, 134, 135, 114, 128, 156),
    LOOK_TILE(e_Tutorial_Hint_Rail, -1, -1, -1, 1, 66),
    LOOK_TILE(e_Tutorial_Hint_Lever, -1, -1, -1, 1, 69),
    LOOK_TILE(e_Tutorial_Hint_PressurePlate, -1, -1, -1, 2, 70, 72),
    LOOK_TILE(e_Tutorial_Hint_Door_Iron, 330, -1, -1, 1, 71),
    LOOK_TILE(e_Tutorial_Hint_Redstone_Ore, -1, -1, -1, 2, 73, 74),
    LOOK_TILE(e_Tutorial_Hint_Redstone_Torch, -1, -1, -1, 2, 75, 76),
    LOOK_TILE(e_Tutorial_Hint_Button, -1, -1, -1, 2, 77, 143),
    LOOK_TILE(e_Tutorial_Hint_Snow, -1, -1, -1, 1, 80),
    LOOK_TILE(e_Tutorial_Hint_Ice, -1, -1, -1, 1, 79),
    LOOK_TILE(e_Tutorial_Hint_Cactus, -1, -1, -1, 1, 81),
    LOOK_TILE(e_Tutorial_Hint_Clay, -1, -1, -1, 1, 82),
    LOOK_TILE(e_Tutorial_Hint_Sugarcane, -1, -1, -1, 1, 83),
    LOOK_TILE(e_Tutorial_Hint_Record_Player, -1, -1, -1, 1, 84),
    LOOK_TILE(e_Tutorial_Hint_Pumpkin, -1, -1, 0, 1, 86),
    LOOK_TILE(e_Tutorial_Hint_Hell_Rock, -1, -1, -1, 1, 87),
    LOOK_TILE(e_Tutorial_Hint_Hell_Sand, -1, -1, -1, 1, 88),
    LOOK_TILE(e_Tutorial_Hint_Glowstone, -1, -1, -1, 1, 89),
    LOOK_TILE(e_Tutorial_Hint_Portal, -1, -1, -1, 1, 90),
    LOOK_TILE(e_Tutorial_Hint_Pumpkin_Lit, -1, -1, 0, 1, 91),
    LOOK_TILE(e_Tutorial_Hint_Cake, -1, -1, -1, 1, 92),
    LOOK_TILE(e_Tutorial_Hint_Redstone_Repeater, 356, -1, -1, 2, 94, 93),
    LOOK_TILE(e_Tutorial_Hint_Trapdoor, -1, -1, -1, 1, 96),
    LOOK_TILE(e_Tutorial_Hint_Piston, -1, -1, -1, 1, 33),
    LOOK_TILE(e_Tutorial_Hint_Sticky_Piston, -1, -1, -1, 1, 29),
    LOOK_TILE(e_Tutorial_Hint_Monster_Stone_Egg, -1, -1, -1, 1, 97),
    LOOK_TILE(e_Tutorial_Hint_Stone_Brick_Smooth, -1, -1, -1, 1, 98),
    LOOK_TILE(e_Tutorial_Hint_Huge_Mushroom, -1, -1, -1, 2, 99, 100),
    LOOK_TILE(e_Tutorial_Hint_Iron_Fence, -1, -1, -1, 1, 101),
    LOOK_TILE(e_Tutorial_Hint_Thin_Glass, -1, -1, -1, 1, 102),
    LOOK_TILE(e_Tutorial_Hint_Melon, -1, -1, -1, 1, 103),
    LOOK_TILE(e_Tutorial_Hint_Vine, -1, -1, -1, 1, 106),
    LOOK_TILE(e_Tutorial_Hint_Fence_Gate, -1, -1, -1, 1, 107),
    LOOK_TILE(e_Tutorial_Hint_Mycel, -1, -1, -1, 1, 110),
    LOOK_TILE(e_Tutorial_Hint_Water_Lily, -1, -1, -1, 1, 111),
    LOOK_TILE(e_Tutorial_Hint_Nether_Brick, -1, -1, -1, 1, 112),
    LOOK_TILE(e_Tutorial_Hint_Nether_Fence, -1, -1, -1, 1, 113),
    LOOK_TILE(e_Tutorial_Hint_Nether_Stalk, -1, -1, -1, 1, 115),
    LOOK_TILE(e_Tutorial_Hint_Enchant_Table, -1, -1, -1, 1, 116),
    LOOK_TILE(e_Tutorial_Hint_Brewing_Stand, 379, -1, -1, 1, 117),
    LOOK_TILE(e_Tutorial_Hint_Cauldron, 380, -1, -1, 1, 118),
    LOOK_TILE(e_Tutorial_Hint_End_Portal, -2, -1, -1, 1, 119),
    LOOK_TILE(e_Tutorial_Hint_End_Portal_Frame, -1, -1, -1, 1, 120),
    LOOK_TILE(e_Tutorial_Hint_White_Stone, -1, -1, -1, 1, 121),
    LOOK_TILE(e_Tutorial_Hint_Dragon_Egg, -1, -1, -1, 1, 122),
    LOOK_TILE(e_Tutorial_Hint_RedstoneLamp, -1, -1, -1, 2, 123, 124),
    LOOK_TILE(e_Tutorial_Hint_Cocoa, -1, -1, -1, 1, 127),
    LOOK_TILE(e_Tutorial_Hint_EmeraldOre, -1, -1, -1, 1, 129),
    LOOK_TILE(e_Tutorial_Hint_EmeraldBlock, -1, -1, -1, 1, 133),
    LOOK_TILE(e_Tutorial_Hint_EnderChest, -1, -1, -1, 1, 130),
    LOOK_TILE(e_Tutorial_Hint_TripwireSource, -1, -1, -1, 1, 131),
    LOOK_TILE(e_Tutorial_Hint_Tripwire, 287, -1, -1, 1, 132),
    LOOK_TILE(e_Tutorial_Hint_CobblestoneWall, -1, 0, -1, 1, 139),
    LOOK_TILE(e_Tutorial_Hint_CobblestoneWall, -1, 1, -1, 1, 139),
    LOOK_TILE(e_Tutorial_Hint_Flowerpot, 390, -1, -1, 1, 140),
    LOOK_TILE(e_Tutorial_Hint_Anvil, -1, -1, -1, 1, 145),
    LOOK_TILE(e_Tutorial_Hint_QuartzOre, -1, -1, -1, 1, 153),
    LOOK_TILE(e_Tutorial_Hint_QuartzBlock, -1, 0, -1, 1, 155),
    LOOK_TILE(e_Tutorial_Hint_QuartzBlock, -1, 1, -1, 1, 155),
    LOOK_TILE(e_Tutorial_Hint_QuartzBlock, -1, 2, -1, 1, 155),
    LOOK_TILE(e_Tutorial_Hint_QuartzBlock, -1, 3, -1, 1, 155),
    LOOK_TILE(e_Tutorial_Hint_QuartzBlock, -1, 4, -1, 1, 155),
    LOOK_TILE(e_Tutorial_Hint_WoolCarpet, -1, -1, -1, 1, 171),
    LOOK_TILE(e_Tutorial_Hint_Potato, -1, -1, 7, 1, 142),
    LOOK_TILE(e_Tutorial_Hint_Carrot, -1, -1, 7, 1, 141),

    LOOK_ENTITY(e_Tutorial_Hint_Squid, IDS_DESC_SQUID, IDS_SQUID, EntityTypes::IdSquid),
    LOOK_ENTITY(e_Tutorial_Hint_Cow, IDS_DESC_COW, IDS_COW, EntityTypes::IdCow),
    LOOK_ENTITY(e_Tutorial_Hint_Sheep, IDS_DESC_SHEEP, IDS_SHEEP, EntityTypes::IdSheep),
    LOOK_ENTITY(e_Tutorial_Hint_Chicken, IDS_DESC_CHICKEN, IDS_CHICKEN, EntityTypes::IdChicken),
    LOOK_ENTITY(e_Tutorial_Hint_Pig, IDS_DESC_PIG, IDS_PIG, EntityTypes::IdPig),
    LOOK_ENTITY(e_Tutorial_Hint_Wolf, IDS_DESC_WOLF, IDS_WOLF, EntityTypes::IdWolf),
    LOOK_ENTITY(e_Tutorial_Hint_Creeper, IDS_DESC_CREEPER, IDS_CREEPER, EntityTypes::IdCreeper),
    LOOK_ENTITY(e_Tutorial_Hint_Skeleton, IDS_DESC_SKELETON, IDS_SKELETON, EntityTypes::IdSkeleton),
    LOOK_ENTITY(e_Tutorial_Hint_Spider, IDS_DESC_SPIDER, IDS_SPIDER, EntityTypes::IdSpider),
    LOOK_ENTITY(e_Tutorial_Hint_Zombie, IDS_DESC_ZOMBIE, IDS_ZOMBIE, EntityTypes::IdZombie),
    LOOK_ENTITY(e_Tutorial_Hint_Pig_Zombie, IDS_DESC_PIGZOMBIE, IDS_PIGZOMBIE, EntityTypes::IdPigZombie),
    LOOK_ENTITY(e_Tutorial_Hint_Ghast, IDS_DESC_GHAST, IDS_GHAST, EntityTypes::IdGhast),
    LOOK_ENTITY(e_Tutorial_Hint_Slime, IDS_DESC_SLIME, IDS_SLIME, EntityTypes::IdSlime),
    LOOK_ENTITY(e_Tutorial_Hint_Enderman, IDS_DESC_ENDERMAN, IDS_ENDERMAN, EntityTypes::IdEnderman),
    LOOK_ENTITY(e_Tutorial_Hint_Silverfish, IDS_DESC_SILVERFISH, IDS_SILVERFISH, EntityTypes::IdSilverfish),
    LOOK_ENTITY(e_Tutorial_Hint_Cave_Spider, IDS_DESC_CAVE_SPIDER, IDS_CAVE_SPIDER, EntityTypes::IdCaveSpider),
    LOOK_ENTITY(e_Tutorial_Hint_MushroomCow, IDS_DESC_MUSHROOM_COW, IDS_MUSHROOM_COW, EntityTypes::IdMushroomCow),
    LOOK_ENTITY(e_Tutorial_Hint_SnowMan, IDS_DESC_SNOWMAN, IDS_SNOWMAN, EntityTypes::IdSnowMan),
    LOOK_ENTITY(e_Tutorial_Hint_IronGolem, IDS_DESC_IRONGOLEM, IDS_IRONGOLEM, EntityTypes::IdVillagerGolem),
    LOOK_ENTITY(e_Tutorial_Hint_EnderDragon, IDS_DESC_ENDERDRAGON, IDS_ENDERDRAGON, EntityTypes::IdEnderDragon),
    LOOK_ENTITY(e_Tutorial_Hint_Blaze, IDS_DESC_BLAZE, IDS_BLAZE, EntityTypes::IdBlaze),
    LOOK_ENTITY(e_Tutorial_Hint_Lava_Slime, IDS_DESC_LAVA_SLIME, IDS_LAVA_SLIME, EntityTypes::IdLavaSlime),
    LOOK_ENTITY(e_Tutorial_Hint_Ozelot, IDS_DESC_OZELOT, IDS_OZELOT, EntityTypes::IdOcelot),
    LOOK_ENTITY(e_Tutorial_Hint_Villager, IDS_DESC_VILLAGER, IDS_VILLAGER, EntityTypes::IdVillager),

    DIGGER(e_Tutorial_Hint_Item_Shovel,  IDS_TUTORIAL_HINT_DIGGER_ITEM_SHOVEL,  269, 273, 256, 284, 277),
    DIGGER(e_Tutorial_Hint_Item_Hatchet, IDS_TUTORIAL_HINT_DIGGER_ITEM_HATCHET, 271, 275, 258, 286, 279),
    DIGGER(e_Tutorial_Hint_Item_Pickaxe, IDS_TUTORIAL_HINT_DIGGER_ITEM_PICKAXE, 270, 274, 257, 285, 278),
    BASIC(HINT_STATE_CRAFTING,     H_NO_INGREDIENTS, e_Tutorial_Hint_Always_On, IDS_TUTORIAL_HINT_CRAFT_NO_INGREDIENTS),
    BASIC(HINT_STATE_CRAFTING_3X3, H_NO_INGREDIENTS, e_Tutorial_Hint_Always_On, IDS_TUTORIAL_HINT_CRAFT_NO_INGREDIENTS),

    BASIC(HINT_STATE_GAMEPLAY, H_AREA, e_Tutorial_Hint_Always_On, IDS_TUTORIAL_HINT_MINECART),
    BASIC(HINT_STATE_GAMEPLAY, H_AREA, e_Tutorial_Hint_Always_On, IDS_TUTORIAL_HINT_BOAT),
    BASIC(HINT_STATE_GAMEPLAY, H_AREA, e_Tutorial_Hint_Always_On, IDS_TUTORIAL_HINT_FISHING),
};

const short kAreas[][6] = {
    { 21, 72, -95, 28, 78, -91 },
    { 22, 62, -29, 29, 80, -24 },
    { 31, 62, -37, 34, 80, -28 },
};
const int HINT_COUNT = (int)(sizeof(kHints) / sizeof(kHints[0]));

const unsigned char kAreaHintComplete[] = { HINT_STATE_RIDING_MINECART, HINT_STATE_RIDING_BOAT, HINT_STATE_FISHING };

#include "client/gui/tutorial_lessons.inc"

unsigned char s_done[(HALFWAY_BIT + 1 + 7) / 8];
bool s_alive[HINT_COUNT];
bool s_full = false;
int  s_state = HINT_STATE_GAMEPLAY;
bool s_hintDisplayed = false;
unsigned int s_lastHintDisplayedTime = 0, s_lastMessageTime = 0;

int  s_mineCounter = 0, s_mineLastTile = -1;
bool s_mineHintNeeded = true;

struct Msg {
    unsigned short descId;
    short descTile;
    unsigned short titleId;
    short titleTile, titleAux;
    short icon, iconAux;
    bool forceDisplay, delay;
    bool noFade;
    unsigned short promptId;
    bool replaceCurrent;
    bool reminder;
};
bool s_haveLast = false; int s_lastState = 0; Msg s_last;
bool s_popup = false; unsigned int s_popupAt = 0; Msg s_shown;
int  s_areaShown = -1;
unsigned int s_firstTickTime = 0;
bool s_hasTickedOnce = false;

bool s_removed[TASK_COUNT], s_tActive[TASK_COUNT], s_tShownMin[TASK_COUNT];
bool s_tConfirm[TASK_COUNT], s_tCancel[TASK_COUNT], s_tDone[TASK_COUNT];
unsigned char s_tMask[TASK_COUNT];
bool s_stateChanged = false;
bool s_sessionDone[HINT_STATE_COUNT];
unsigned char s_progress = 0;
bool s_fullComplete = false;
int  s_preMenuState = HINT_STATE_GAMEPLAY;
bool s_areaChanged[AREA_STATE_COUNT], s_areaDone[AREA_STATE_COUNT];
unsigned char s_areaFrom[AREA_STATE_COUNT];
bool s_failing = false;
bool s_reminders = false;
HintsPlayer s_player; bool s_havePlayer = false; int s_lastSlot = -1;
unsigned int s_heldNow = 0, s_pressedNow = 0;
int  s_lastHeld = -1, s_lastRiding = 0;
float s_lastYaw = 0.0f, s_lastPitch = 0.0f;

bool hintsOn() {
    return s_full || (g_hints && !g_hideGui);
}

bool sameContent(const Msg& a, const Msg& b) {
    return a.descId == b.descId && a.promptId == b.promptId && a.descTile == b.descTile && a.titleId == b.titleId &&
           a.titleTile == b.titleTile && a.titleAux == b.titleAux && a.icon == b.icon &&
           a.iconAux == b.iconAux;
}

bool setMessage(const Msg* m) {
    if (m && !m->forceDisplay && !m->reminder && s_haveLast && s_lastState == s_state && sameContent(*m, s_last))
        return false;
    if (m) {
        s_lastState = s_state;
        if (!m->replaceCurrent) s_lastMessageTime = HINTS_NOW_MS();
        s_shown = *m; s_popup = true; s_popupAt = HINTS_NOW_MS();
        s_last = *m; s_haveLast = true;
    } else {
        s_popup = false; s_haveLast = false;
    }
    return true;
}

bool getCompleted(int id) { return (s_done[id >> 3] >> (7 - (id & 7))) & 1; }
void setCompleted(int id) { s_done[id >> 3] |= (unsigned char)(1 << (7 - (id & 7))); optionsSaveLater(); }

void setHintCompleted(int def) {
    int id = kHints[def].id;
    if (id == e_Tutorial_Hint_Always_On) return;
    s_alive[def] = false;
    setCompleted(id);
}

bool setMessage(int def, const Msg& m) {
    unsigned int time = HINTS_NOW_MS();
    if ((m.forceDisplay || hintsOn()) &&
        (!m.delay ||
         (s_hintDisplayed && (time - s_lastHintDisplayedTime) > HINT_DELAY_MS) ||
         (!s_hintDisplayed && (time - s_lastMessageTime) > MIN_DISPLAY_MS))) {
        if (setMessage(&m)) {
            s_lastHintDisplayedTime = time;
            s_hintDisplayed = true;
            if (def >= 0) setHintCompleted(def);
            return true;
        }
    }
    return false;
}

Msg textMsg(unsigned short descId) {
    Msg m; memset(&m, 0, sizeof(m));
    m.descId = descId; m.descTile = -1; m.titleTile = -1; m.icon = -1;
    return m;
}

bool live(int i, int type) { return s_alive[i] && kHints[i].state == s_state && kHints[i].type == type; }

bool holds(const HintDef& h, int v) {
    for (int k = 0; k < h.n; k++) if (h.a[k] == v) return true;
    return false;
}

bool isMenuState(int st) {
    return st == HINT_STATE_CRAFTING || st == HINT_STATE_MENU ||
           (st >= HINT_STATE_CRAFTING_3X3 && st <= HINT_STATE_TRADING);
}

bool isStateCompleted(int st) { return s_full ? s_sessionDone[st] : getCompleted(STATE_BIT0 + st); }
void setStateCompleted(int st) { s_sessionDone[st] = true; setCompleted(STATE_BIT0 + st); }

int currentTask(int st) {
    for (int i = 0; i < TASK_COUNT; i++) if (kTasks[i].state == st && !s_removed[i]) return i;
    return -1;
}

bool inBox(const short* b, float x, float y, float z, float in) {
    return x > b[0] + in && x < b[3] - in && y > b[1] + in && y < b[4] - in && z > b[2] + in && z < b[5] - in;
}

float boxDist(const short* b, float x, float y, float z) {
    float dx = x < b[0] ? b[0] - x : x > b[3] ? x - b[3] : 0.0f;
    float dy = y < b[1] ? b[1] - y : y > b[4] ? y - b[4] : 0.0f;
    float dz = z < b[2] ? b[2] - z : z > b[5] ? z - b[5] : 0.0f;
    return dx * dx + dy * dy + dz * dz;
}

bool wallUp() {
    if (!s_full) return false;
    for (int i = 0; i < TASK_COUNT; i++) if (kTasks[i].type == T_AREA && !s_removed[i]) return true;
    return false;
}

const unsigned int ACT_DROP_BIT = 0x04000000u;
bool gameplayKey(int key) {
    if (key == TK_A) return (s_heldNow & BTN_START) != 0;
    if (key == TK_B) return (s_heldNow & (BTN_UP | ACT_DROP_BIT)) != 0;
    return false;
}

void setTaskMessage(int t, bool withPrompt, bool replaceCurrent, bool reminder = false) {
    Msg m = textMsg(kTasks[t].desc);
    if (withPrompt) m.promptId = kTasks[t].prompt;
    m.noFade = !(kTasks[t].flags & F_FADE);
    m.replaceCurrent = replaceCurrent;
    m.reminder = reminder;
    if (!m.descId) {

        s_popup = false;
        s_last = m; s_haveLast = true; s_lastState = s_state;
        return;
    }
    setMessage(&m);
}

bool taskCompleted(int i) {
    const TaskDef& k = kTasks[i];
    switch (k.type) {
    case T_CHOICE:
        if (isMenuState(s_state)) return s_tConfirm[i] || s_tCancel[i];
        if (s_player.underWater) return false;
        if (gameplayKey(TK_A)) s_tConfirm[i] = true;
        if (gameplayKey(TK_B)) s_tCancel[i] = true;
        return s_tConfirm[i] || s_tCancel[i];
    case T_INFO:
        if (s_hintDisplayed || !s_tActive[i] || !s_tShownMin[i]) return false;
        if (isMenuState(s_state)) return s_tConfirm[i];
        if (s_player.underWater) return false;
        if (gameplayKey(k.key)) s_tConfirm[i] = true;
        return s_tConfirm[i];
    case T_LOOK: case T_MOVE:
        return s_tMask[i] == 3;
    case T_FLAG_SET: s_progress |= (unsigned char)k.a; return true;
    case T_FLAG_ON:  return (s_progress & k.a) == k.a;
    case T_FULL_ACTIVE: case T_AREA: return s_tActive[i];
    case T_XUI_GROUP: return craftScreenGroup() == k.a;
    case T_XUI_ITEM:  return craftScreenSelectedItem() == k.a;
    default: return s_tDone[i];
    }
}

void activate(int i) {
    s_tActive[i] = true;
    s_lastYaw = s_player.yRot; s_lastPitch = s_player.xRot;
}

void completeTask(int i) {
    const TaskDef& k = kTasks[i];
    int act = C_NONE;
    if (k.type == T_CHOICE && s_tCancel[i]) act = k.action;
    if (k.type == T_FULL_ACTIVE && s_fullComplete) act = k.action;
    s_removed[i] = true;
    if (k.flags & F_SET_HALFWAY) setCompleted(HALFWAY_BIT);
    if (act == C_COMPLETE_STATE) {

        for (int j = 0; j < TASK_COUNT; j++)
            if (kTasks[j].state == k.state && (!k.group || kTasks[j].group == k.group)) s_removed[j] = true;
    } else if (act == C_JUMP_TO_LAST) {
        int last = -1;
        for (int j = 0; j < TASK_COUNT; j++) if (kTasks[j].state == k.state && !s_removed[j]) last = j;
        for (int j = 0; j < TASK_COUNT; j++) if (kTasks[j].state == k.state && j != last) s_removed[j] = true;
    }
}

void changeState(int ns);

void taskTick(bool menuOpen) {
    const unsigned int now = HINTS_NOW_MS();
    if (s_hintDisplayed && (now - s_lastMessageTime) > DISPLAY_MS) s_hintDisplayed = false;
    if (!s_hasTickedOnce) return;

    if (s_full && s_havePlayer) {
        for (int c = 0; c < AREA_STATE_COUNT; c++) {
            if (s_areaDone[c]) continue;
            const int target = kAreaStates[c].state;
            if (isStateCompleted(target)) { s_areaDone[c] = true; continue; }
            const bool inside = inBox(kNamedAreas[kAreaStates[c].area], s_player.x, s_player.y, s_player.z, 0.0f);
            if (!s_areaChanged[c] && s_state == HINT_STATE_GAMEPLAY && inside) {
                s_areaChanged[c] = true;
                s_areaFrom[c] = (unsigned char)s_state;
                changeState(target);
            } else if (s_areaChanged[c] && !inside) {
                s_areaChanged[c] = false;
                changeState(s_areaFrom[c]);
            }
        }
    }

    const bool failing = s_state == HINT_STATE_GAMEPLAY && s_havePlayer && wallUp() &&
                         !inBox(kNamedAreas[AR_TUTORIAL], s_player.x, s_player.y, s_player.z, 2.0f);
    bool changed = s_stateChanged || failing != s_failing;
    s_stateChanged = false;
    s_failing = failing;
    const int st = s_state;

    if (!failing) {
        bool isCurrent = true;
        for (int i = 0; i < TASK_COUNT; i++) {
            if (kTasks[i].state != st || s_removed[i]) continue;
            if (!isCurrent && !(kTasks[i].flags & F_PRECOMPLETE)) continue;
            isCurrent = false;
            const bool minTimeOk = !(kTasks[i].flags & F_SHOWMIN) ||
                                   (s_tActive[i] && (now - s_lastMessageTime) > MIN_DISPLAY_MS);
            if (minTimeOk && taskCompleted(i)) {
                completeTask(i);
                const int c = currentTask(st);
                if (c >= 0) {
                    activate(c);
                    if (kTasks[c].flags & F_PRECOMPLETE) isCurrent = true;
                } else {
                    setStateCompleted(st);
                }
                changed = true;
            } else if ((kTasks[i].flags & F_SHOWMIN) && s_tActive[i] && (now - s_lastMessageTime) > MIN_DISPLAY_MS) {
                s_tShownMin[i] = true;
                if (!s_hintDisplayed) setTaskMessage(i, true, true);
            }
        }
        const int c = currentTask(st);
        if (c >= 0 && !s_tActive[c]) { activate(c); changed = true; }
    }

    if (s_full && !s_fullComplete && currentTask(HINT_STATE_GAMEPLAY) < 0) s_fullComplete = true;

    const int cur = failing ? -1 : currentTask(st);
    if (changed || (cur >= 0 && !s_hintDisplayed && (!s_haveLast || s_last.descId != kTasks[cur].desc))) {
        if (failing) {
            Msg m = textMsg(IDS_TUTORIAL_CONSTRAINT_TUTORIAL_AREA);
            m.noFade = true;
            setMessage(&m);
            s_reminders = false;
        } else if (cur >= 0) {
            setTaskMessage(cur, s_tShownMin[cur], false);
            s_reminders = (kTasks[cur].flags & F_REMIND) != 0;
        } else {
            setMessage((const Msg*)0);
            s_reminders = false;
        }
    }

    if (!failing && cur >= 0 && s_reminders && kTasks[cur].desc &&
        (now - s_lastMessageTime) > DISPLAY_MS + 13000) {
        setTaskMessage(cur, s_tShownMin[cur], false, true);
    }
    s_heldNow = s_pressedNow = 0;

    if (st != HINT_STATE_GAMEPLAY && currentTask(st) < 0 &&
        (st == HINT_STATE_FISHING || !menuOpen) && !isMenuState(st))
        changeState(HINT_STATE_GAMEPLAY);
}

void changeState(int ns) {
    if (ns == s_state || !hintsOn()) return;

    if (ns != HINT_STATE_GAMEPLAY && !isMenuState(ns) && currentTask(ns) < 0) return;

    {
        const int chainState = isMenuState(s_state) ? s_preMenuState : s_state;
        const bool invOpen   = ns == HINT_STATE_INVENTORY || ns == HINT_STATE_CREATIVE_INV;
        const bool craftOpen = ns == HINT_STATE_CRAFTING || ns == HINT_STATE_CREATIVE_INV;
        int seen = 0;
        for (int j = 0; j < TASK_COUNT && seen < 4; j++) {
            const TaskDef& k = kTasks[j];
            if (k.state != chainState || s_removed[j]) continue;
            ++seen;
            if (k.type == T_STATE_CHANGE && k.a == ns) { s_tDone[j] = true; break; }
            if ((k.type == T_INV_KEY && invOpen) || (k.type == T_CRAFT_KEY && craftOpen)) { s_tDone[j] = true; continue; }

            if (k.type == T_FLAG_SET || s_tDone[j]) continue;
            break;
        }
    }
    setMessage((const Msg*)0);
    s_state = ns;
    s_stateChanged = true;
    s_hintDisplayed = false;
    s_areaShown = -1;
}

template <class F> void firstAnswer(F answer) {
    for (int i = 0; i < HINT_COUNT; i++) {
        if (!s_alive[i] || kHints[i].state != s_state) continue;
        int desc = answer(i);
        if (desc > 0) { setMessage(i, textMsg((unsigned short)desc)); return; }
    }
}

}

void hintsInit(bool fullTutorial) {
    s_full = fullTutorial;
    for (int i = 0; i < HINT_COUNT; i++)
        s_alive[i] = kHints[i].type == H_AREA ? fullTutorial
                   : kHints[i].id == e_Tutorial_Hint_Always_On || !getCompleted(kHints[i].id);
    s_state = HINT_STATE_GAMEPLAY;
    s_hintDisplayed = false;
    s_lastHintDisplayedTime = s_lastMessageTime = 0;
    s_mineCounter = 0; s_mineLastTile = -1; s_mineHintNeeded = true;
    s_haveLast = false; s_popup = false; s_areaShown = -1;
    s_firstTickTime = 0; s_hasTickedOnce = false;

    memset(s_sessionDone, 0, sizeof(s_sessionDone));
    const bool halfway = getCompleted(HALFWAY_BIT);
    for (int i = 0; i < TASK_COUNT; i++) {
        const TaskDef& k = kTasks[i];
        bool in = true;
        if (k.flags & F_FULL)     in = fullTutorial;
        if (k.flags & F_NOT_FULL) in = !fullTutorial && !isStateCompleted(k.state);
        if (k.flags & F_BASE)     in = fullTutorial || !isStateCompleted(k.state);
        if (k.flags & F_HALFWAY)     in = in && halfway;
        if (k.flags & F_NOT_HALFWAY) in = in && !halfway;
        s_removed[i] = !in;
        s_tActive[i] = s_tShownMin[i] = s_tConfirm[i] = s_tCancel[i] = s_tDone[i] = false;
        s_tMask[i] = 0;
    }
    s_stateChanged = false;
    s_progress = 0;
    s_fullComplete = false;
    s_preMenuState = HINT_STATE_GAMEPLAY;
    memset(s_areaChanged, 0, sizeof(s_areaChanged));
    memset(s_areaDone, 0, sizeof(s_areaDone));
    s_failing = false;
    s_reminders = false;
    s_havePlayer = false;
    s_heldNow = s_pressedNow = 0;
    s_lastHeld = -1; s_lastRiding = 0; s_lastSlot = -1;
}

void hintsTick(const HintsPlayer& p) {
    s_player = p;
    s_havePlayer = true;

    if (!s_hasTickedOnce) {
        unsigned int time = HINTS_NOW_MS();
        if (s_firstTickTime == 0) s_firstTickTime = time;
        else if (time - s_firstTickTime > 1500) s_hasTickedOnce = true;
        if (!s_hasTickedOnce) return;
    }

    int area = 0, inArea = -1;
    for (int i = 0; i < HINT_COUNT; i++) {
        if (kHints[i].type != H_AREA) continue;
        const int a = area++;
        if (!live(i, H_AREA)) continue;
        if (isStateCompleted(kAreaHintComplete[a])) { s_alive[i] = false; continue; }
        const short* b = kAreas[a];
        if (p.x > b[0] && p.x < b[3] && p.y > b[1] && p.y < b[4] && p.z > b[2] && p.z < b[5])
            inArea = i;
    }

    if (s_popup && s_areaShown >= 0 && s_areaShown != inArea) { setMessage((const Msg*)0); s_areaShown = -1; }
    if (!s_hintDisplayed && hintsOn()) {
        for (int i = 0; i < HINT_COUNT; i++) {
            const bool swim = live(i, H_SWIM_UP) && p.underWater;
            if (!swim && i != inArea) continue;
            Msg m = textMsg(kHints[i].descId);
            m.forceDisplay = true;
            m.noFade = i == inArea;
            if (setMessage(i, m) && i == inArea) s_areaShown = i;
            break;
        }
    }

    if (p.heldItem != s_lastHeld) {
        s_lastHeld = p.heldItem;
        if (s_state == HINT_STATE_GAMEPLAY || s_state == HINT_STATE_FISHING)
            changeState(p.heldItem == 346 ? HINT_STATE_FISHING : HINT_STATE_GAMEPLAY);
    }

    if (p.riding != s_lastRiding) {
        if (s_lastRiding && !p.riding) changeState(HINT_STATE_GAMEPLAY);
        else if (!s_lastRiding) changeState(p.riding == 1 ? HINT_STATE_RIDING_MINECART : HINT_STATE_RIDING_BOAT);
        s_lastRiding = p.riding;
    }

    if (!p.creative && p.food < 18 - 1) changeState(HINT_STATE_FOOD_BAR);

    const bool slotMoved = s_lastSlot >= 0 && p.slot != s_lastSlot;
    s_lastSlot = p.slot;

    const int c = s_state == HINT_STATE_GAMEPLAY ? currentTask(HINT_STATE_GAMEPLAY) : -1;
    if (c >= 0 && s_tActive[c]) {
        switch (kTasks[c].type) {
        case T_LOOK: {
            float dy = p.yRot - s_lastYaw, dp = p.xRot - s_lastPitch;
            if (dy > 1.0f || dy < -1.0f) s_tMask[c] |= 2;
            if (dp > 1.0f || dp < -1.0f) s_tMask[c] |= 1;
            break;
        }
        case T_MOVE:
            if (p.yya != 0.0f) s_tMask[c] |= 1;
            if (p.xxa != 0.0f) s_tMask[c] |= 2;
            break;
        case T_JUMP:      if (s_heldNow & BTN_START) s_tDone[c] = true; break;
        case T_MINE:      if (s_heldNow & BTN_RTRIGGER) s_tDone[c] = true; break;
        case T_SCROLL:    if ((s_pressedNow & (BTN_LEFT | BTN_RIGHT)) || slotMoved) s_tDone[c] = true; break;
        default: break;
        }
    }
}

void hintsOnLookAt(int id, int iData) {

    if (s_hintDisplayed || !s_hasTickedOnce) return;
    for (int i = 0; i < HINT_COUNT; i++) {
        if (!live(i, H_LOOK_TILE)) continue;
        const HintDef& h = kHints[i];

        if (!(id > 0 && id < 256 && (h.iData == -1 || h.iData == iData) && holds(h, id))) continue;
        Msg m = textMsg(0);
        m.delay = true;
        int aux = 0;
        if (h.iconOverride == 0) {
            m.icon = h.iconItem;
        } else if (h.iconOverride == -1) {
            m.icon = (short)id;
            aux = h.iDataOverride > -1 ? h.iDataOverride : iData;
        }
        m.iconAux = (short)aux;
        m.descTile = (short)id;
        m.titleTile = (short)id; m.titleAux = (short)aux;
        if (setMessage(i, m)) break;
    }

    if (s_state == HINT_STATE_GAMEPLAY && id == 26) changeState(HINT_STATE_BED);
}

void hintsOnLookAtEntity(int type) {
    if (s_hintDisplayed || !s_hasTickedOnce) return;
    for (int i = 0; i < HINT_COUNT; i++) {
        if (!live(i, H_LOOK_ENTITY) || kHints[i].a[0] != type) continue;
        Msg m = textMsg(kHints[i].descId);
        m.titleId = kHints[i].titleId;
        m.delay = true;
        if (setMessage(i, m)) break;
    }
}

void hintsStartDestroyBlock(int itemId, int tile, float speed) {
    firstAnswer([&](int i) -> int {
        const HintDef& h = kHints[i];
        if (h.type == H_HOLD_TO_MINE) {
            int r = -1;
            if (tile == s_mineLastTile && s_mineHintNeeded) {
                if (++s_mineCounter > MAX_MINE_REPEATS) r = h.descId;
            } else {
                s_mineCounter = 0;
            }
            s_mineLastTile = tile;
            return r;
        }
        if (h.type == H_DIGGER && itemId > 0 && holds(h, itemId) && speed == 1.0f)
            return h.descId;
        return -1;
    });
}

void hintsDestroyBlock(int tile) {
    for (int i = 0; i < HINT_COUNT; i++)
        if (live(i, H_HOLD_TO_MINE) && tile == s_mineLastTile && s_mineCounter > 0)
            s_mineHintNeeded = false;
}

void hintsItemDamaged() {
    firstAnswer([&](int i) { return kHints[i].type == H_TOOL_DAMAGED ? (int)kHints[i].descId : -1; });
}

void hintsAttack(int itemId, bool isMob) {

    firstAnswer([&](int i) {
        return kHints[i].type == H_DIGGER && itemId > 0 && holds(kHints[i], itemId) && isMob
             ? (int)IDS_TUTORIAL_HINT_ATTACK_WITH_TOOL : -1;
    });
}

void hintsCreateItemSelected(bool canMake) {
    firstAnswer([&](int i) {
        return kHints[i].type == H_NO_INGREDIENTS && !canMake ? (int)kHints[i].descId : -1;
    });
}

void hintsChangeState(int state) {

    if (isMenuState(state) && !isMenuState(s_state)) s_preMenuState = s_state;
    changeState(state);
}

unsigned int hintsMenuInput(unsigned int pressed) {
    const int st = s_state;
    const int t = isMenuState(st) ? currentTask(st) : -1;
    if (t < 0 || !s_tActive[t]) return 0;
    const TaskDef& k = kTasks[t];
    if (k.type != T_CHOICE && k.type != T_INFO) return 0;
    const unsigned int key = k.key == TK_A ? BTN_CROSS : k.key == TK_B ? BTN_CIRCLE : BTN_SQUARE;
#if defined(PLATFORM_ANDROID)

    if (inputTouchActive() && !(pressed & BTN_LESSON) && key != BTN_CIRCLE) return 0;
#endif
#if defined(PLATFORM_3DS)
    if (ctrTapped() && key != BTN_CIRCLE) return 0;
#endif

    if (!s_hintDisplayed && s_tShownMin[t]) {
        if (k.type == T_CHOICE) {
            if (pressed & BTN_CROSS)       s_tConfirm[t] = true;
            else if (pressed & BTN_CIRCLE) s_tCancel[t] = true;
        } else if (pressed & key) {
            s_tConfirm[t] = true;
        }
    }

    if (!(k.flags & F_CONSTRAINED)) return 0;
    return key | (k.type == T_CHOICE ? (unsigned int)BTN_CIRCLE : 0u);
}

unsigned int hintsGameplayInput(unsigned int pressed, unsigned int held) {
    s_heldNow = held;
    s_pressedNow = pressed;
    const int t = isMenuState(s_state) ? -1 : currentTask(s_state);
    if (t < 0 || !s_tActive[t] || s_failing) return 0;
    const TaskDef& k = kTasks[t];
    if ((k.type != T_CHOICE && k.type != T_INFO) || !(k.flags & F_CONSTRAINED)) return 0;

    if (s_hintDisplayed || s_player.underWater) return 0;
    return BTN_START | (k.type == T_CHOICE ? (BTN_UP | ACT_DROP_BIT) : 0u);
}

bool hintsCanMoveTo(float ox, float oy, float oz, float x, float y, float z) {
    if (s_state != HINT_STATE_GAMEPLAY || !wallUp()) return true;
    const short* b = kNamedAreas[AR_TUTORIAL];
    if (inBox(b, x, y, z, 2.0f)) return true;
    if (inBox(b, x, y, z, 0.0f)) return true;
    return boxDist(b, x, y, z) < boxDist(b, ox, oy, oz);
}

bool hintsFreezeTime() { return s_full && !s_fullComplete; }

void hintsOnTake(int id, int aux, int countAny, int countThis) {
    for (int i = 0; i < TASK_COUNT; i++) {
        const TaskDef& k = kTasks[i];
        if (s_removed[i] || k.type != T_PICKUP || id != k.a) continue;
        if ((k.c == -1 && countAny >= k.b) || (k.c == aux && countThis >= k.b)) s_tDone[i] = true;
    }
}

void hintsOnCrafted(int id, int aux) {
    for (int i = 0; i < TASK_COUNT; i++) {
        const TaskDef& k = kTasks[i];
        if (s_removed[i] || k.type != T_CRAFT) continue;
        bool found = false;
        if (k.list) {
            for (const short* l = k.list; *l != -1; l += 2)
                if (l[0] == id && (l[1] == -1 || l[1] == aux)) { found = true; break; }
        } else {
            found = k.a == id && (k.b == -1 || k.b == aux);
        }
        if (found && ++s_tMask[i] >= k.c) s_tDone[i] = true;
    }
}

void hintsUseItem(int id) {
    for (int i = 0; i < TASK_COUNT; i++)
        if (!s_removed[i] && kTasks[i].state == s_state && kTasks[i].type == T_USE_ITEM && kTasks[i].a == id)
            s_tDone[i] = true;
}

void hintsUseItemOn(int tileId) {
    for (int i = 0; i < TASK_COUNT; i++) {
        const TaskDef& k = kTasks[i];
        if (s_removed[i] || k.state != s_state || k.type != T_USE_TILE) continue;
        if (!(k.flags & F_PRECOMPLETE) && !s_tActive[i]) continue;
        if (k.a == tileId) s_tDone[i] = true;
    }
}

void hintsCompleteUsingItem(int id) {

    for (int i = 0; i < TASK_COUNT; i++) {
        const TaskDef& k = kTasks[i];
        if (s_removed[i] || k.type != T_EAT) continue;
        if (k.state != s_state && k.state != HINT_STATE_GAMEPLAY) continue;
        if (!s_tActive[i] && !(k.flags & F_PRECOMPLETE)) continue;
        for (const short* l = k.list; *l != -1; l++)
            if (*l == id) { s_tDone[i] = true; break; }
    }
}

void hintsOnEffectChanged(int effectId, bool removed) {
    for (int i = 0; i < TASK_COUNT; i++)
        if (!s_removed[i] && kTasks[i].state == s_state && kTasks[i].type == T_EFFECT && kTasks[i].a == effectId)
            s_tDone[i] = !removed;
}

void hintsWhatsThis(int itemId, int aux) {

    Msg m = textMsg(0);
    m.descTile = (short)itemId;
    m.titleTile = (short)itemId; m.titleAux = (short)aux;
    m.icon = (short)itemId; m.iconAux = (short)aux;
    m.forceDisplay = true;
    setMessage(-1, m);
}

bool hintsPopupUp() {

    static bool s_slid = false;
    static unsigned int s_goneAt = 0;
    const unsigned int now = HINTS_NOW_MS();

    const bool vis = s_popup && isMenuState(s_lastState) && s_lastState == s_state &&
                     (s_shown.noFade || (now - s_popupAt) < DISPLAY_MS);
    if (vis) { s_slid = true; s_goneAt = now; }
    else if (s_slid && now - s_goneAt >= 500) s_slid = false;
    return s_slid;
}

void hintsCompletionGet(char* out, int outSize) {
    int n = 0;
    for (int i = 0; i < (int)sizeof(s_done) && n + 2 < outSize; i++)
        n += snprintf(out + n, outSize - n, "%02x", s_done[i]);
    out[n] = '\0';
}

void hintsCompletionSet(const char* hex) {
    memset(s_done, 0, sizeof(s_done));
    for (int i = 0; i < (int)sizeof(s_done) && hex[0] && hex[1]; i++, hex += 2) {
        unsigned int v;
        if (sscanf(hex, "%2x", &v) != 1) break;
        s_done[i] = (unsigned char)v;
    }
}

#ifndef HINTS_HOST_TEST
#include "client/gui/hud.h"
#include "client/gui/screens/screen.h"
#if defined(PLATFORM_ANDROID)
#include "platform/android/android.h"
#endif
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/control_scheme.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "gpu/ui_alpha.h"
#include "gpu/button_icons.h"
#include "gpu/gui_atlas.h"
#include <cmath>
#include <string>
#include "world/level/tile/tile.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/level/chunk/chunk.h"
#include "world/item/crafting/craft_groups.h"

static_assert(ACT_DROP == 0x04000000u, "ACT_DROP_BIT mirrors control_scheme.h");
static_assert(LCE_GROUP_STRUCTURE == 0 && LCE_GROUP_TOOL == 1, "GROUP_* mirror craft_groups.h");

#if defined(PLATFORM_3DS)
extern bool g_new3ds;
#endif
namespace {

#if defined(SCHEME_STICK)
}
extern int g_wiiRemoteMap, g_wiiPad;
namespace {
bool remoteTwo() { return ::g_wiiRemoteMap && ::g_wiiPad >= 2; }
#endif
bool actionIcon(unsigned int logical, ButtonIcon* icon) {
#if defined(SCHEME_STICK)
    if (remoteTwo() && (logical == ACT_DROP || logical == BTN_SELECT)) return false;
#endif
    ButtonHint bh;
    if (!hudHint(&bh, logical, "")) return false;
    *icon = bh.icon;
    return true;
}
bool s_asMenu = false;
bool tokenIcon(char c, ButtonIcon* icon) {

    const bool menu = s_asMenu || isMenuState(s_state);
    switch (c) {
    case '\x02': return actionIcon(BTN_RTRIGGER, icon);
    case '\x03': return actionIcon(BTN_START, icon);
    case '\x04': return actionIcon(BTN_LTRIGGER, icon);
    case '\x0e': return actionIcon(ACT_INVENTORY, icon);
    case '\x0f': return actionIcon(ACT_CRAFT, icon);
    case '\x18':
        if (controlSchemeIsPadLayout()) { *icon = BTN_ICON_RSTICK; return true; }
        if (actionIcon(BTN_TRIANGLE, icon)) return true;
        *icon = BTN_ICON_ANALOG; return true;
    case '\x19':
        *icon = controlSchemeIsPadLayout() ? BTN_ICON_LSTICK : BTN_ICON_ANALOG; return true;
    case '\x05':
        *icon = controlSchemeIsPadLayout() ? BTN_ICON_LSTICK : BTN_ICON_ANALOG_TILT; return true;
    case '\x1a': return actionIcon(BTN_LEFT, icon);
    case '\x1b': return actionIcon(BTN_RIGHT, icon);
    case '\x10':
        if (!menu) return actionIcon(BTN_START, icon);
        *icon = menuFaceHint(true, "").icon;  return true;
    case '\x11':
        if (!menu) return actionIcon(BTN_UP, icon) || actionIcon(ACT_DROP, icon);
        *icon = menuFaceHint(false, "").icon; return true;
    case '\x12': *icon = BTN_ICON_SQUARE;              return true;
    case '\x13': *icon = BTN_ICON_TRIANGLE;            return true;
    case '\x14': *icon = menuShoulderIcon(false);      return true;
    case '\x15': case '\x16': *icon = menuShoulderIcon(true); return true;
    case '\x17': *icon = BTN_ICON_DPAD;                return true;

    case '\x0c': return actionIcon(BTN_DOWN, icon);
    case '\x1e': return actionIcon(BTN_UP, icon) || actionIcon(ACT_DROP, icon);
    case '\x1f': return actionIcon(BTN_SELECT, icon);
    }
    return false;
}

const char* tokenWord(char c);

const char* buttonWord(unsigned int logical) {
#if defined(SCHEME_STICK)
    if (remoteTwo() && (logical == ACT_DROP || logical == BTN_UP)) return "C + 1";
    if (remoteTwo() && logical == BTN_SELECT) return "C + HOME";
#endif
#if defined(PLATFORM_XBOX)
    switch (controlSchemeButtonFor(logical)) {
    case BTN_TRIANGLE: return "Y"; case BTN_CIRCLE: return "B";
    case BTN_CROSS:    return "A"; case BTN_SQUARE: return "X";
    case BTN_SELECT:   return "Back";
    case BTN_L1:       return "White"; case BTN_R1: return "Black";
    }
#endif
    switch (controlSchemeButtonFor(logical)) {
    case BTN_LTRIGGER: return "L";        case BTN_RTRIGGER: return "R";
    case BTN_TRIANGLE: return "Triangle"; case BTN_CIRCLE:   return "Circle";
    case BTN_CROSS:    return "Cross";    case BTN_SQUARE:   return "Square";
    case BTN_UP:       return "Up";       case BTN_DOWN:     return "Down";
    case BTN_LEFT:     return "Left";     case BTN_RIGHT:    return "Right";
    case BTN_START:    return "Start";    case BTN_SELECT:   return "Select";
    case BTN_L1:       return "L1";       case BTN_R1:       return "R1";
    }
    return "?";
}
const char* tokenWord(char c) {
    switch (c) {
    case '\x02': return buttonWord(BTN_RTRIGGER);
    case '\x03': return buttonWord(BTN_START);
    case '\x04': return buttonWord(BTN_LTRIGGER);
    case '\x0c': return buttonWord(BTN_DOWN);
    case '\x1e': return buttonWord(controlSchemeButtonFor(BTN_UP) ? BTN_UP : ACT_DROP);
    case '\x1f': return buttonWord(BTN_SELECT);
    case '\x0e': return "L+R";
    case '\x0f': return "L+R, L";
    case '\x10': return s_asMenu || isMenuState(s_state) ? "Cross" : buttonWord(BTN_START);
    case '\x11': return s_asMenu || isMenuState(s_state) ? "Circle" : buttonWord(BTN_UP);
    }
    return "?";
}

#if defined(PLATFORM_ANDROID)

const char* const kTouchWords[][2] = {

    { "press\x03 twice quickly to fly, and again to stop. While flying, hold\x03 to go up and\x0c to go down.",
      "tap the jump button twice quickly to fly. While flying, the top and bottom buttons on the right take you up and down, and two taps on the middle one stop you flying." },
    { "Press\x1e to drop the item in your hand. Hold it to drop the whole stack.",
      "Hold your finger on a space of the quick select bar to throw what is in it." },
    { "Press and hold\x1f in a world to open Game Info.", "Hold your finger on the pause button in a world to open Game Info." },
    { "Press\x0c to sneak", "Tap the diamond button twice to sneak" },
    { "pressing\x12 over the piece", "holding your finger on the piece" },
    { "To exit the boat, point the cursor at it and press\x04 .", "To get out, tap Leave Boat." },
    { "To exit the minecart, point the cursor at it and press\x04 .", "To get out, tap Leave Minecart." },
    { "To enter the minecart, point the cursor at it and press\x04", "To enter the minecart, hold your finger on it" },
    { "point the cursor at water and press\x04", "tap the water" }, { "point the cursor at it and press\x04 .", "tap it." },
    { "point the cursor at it and press\x04", "tap it" }, { "Use\x04 while pointing at the boat", "Hold your finger on the boat" },
    { "Use\x04 on the button", "Tap the button" }, { "Press\x04 while pointing at it at night", "Tap it at night" },
    { "by pointing at a water source and pressing\x04", "by tapping a water source" },
    { "Point the crosshair at the crafting table and press\x04", "Tap the crafting table" },
    { "point the crosshair where you want it and use\x04", "tap where you want it" },
    { "move the pointer over the item and press\x16 .", "tap the item, then What's This?" },
    { "If you move the pointer outside the edge of the interface with an item on the pointer, you can", "If you tap outside the interface with an item in hand, you" },
    { "The pointer will automatically move over a space in the use row. You can place it down using\x10. Once you have placed the item, the pointer will return to the item list where you can select another item.",
      "Tap a space in the quick select bar to put it there, then pick another item from the list." },
    { "Move this item with the pointer over another space in the inventory and place it down using\x10", "Tap another space in the inventory to put this item there" },
    { "With multiple items on the pointer", "With multiple items in hand" }, { "Use\x17 to move the pointer. ", "" },
    { "pick an item under the pointer", "pick up an item" }, { "using \x19", "using the arrows" },
    { "\nPress\x10", "\nTap here" }, { "\nPress\x11 now", "\nTap Exit now" }, { "\nPress\x11", "\nTap here" },
    { "\nPress\x12", "\nTap here" },
    { "Press\x11 now", "Tap Exit now" }, { "Press\x10", "Tap it again" }, { "press\x10", "tap it again" },
    { "using\x10", "with a tap" }, { "use\x10", "tap" }, { "Use\x10", "Tap" },
    { "press\x12", "tap Clear Quick Select" }, { "or you can use\x12", "or you can hold your finger on it" },
    { "or\x12", "or hold your finger there" }, { "use\x13", "tap twice" }, { "press\x16", "tap What's This?" },
    { "using\x14 and\x15", "by tapping them" }, { "Press\x14 and\x15", "Tap the tabs" },
    { "Use\x17 to move the pointer", "Your finger moves the pointer" }, { "use\x17 to select", "tap" },
    { "Use\x17 to change to", "Tap" },
    { "using\x19 and\x18", "using the arrows and dragging on the screen" }, { "Use\x18", "Drag on the screen" },
    { "Use\x1a and\x1b", "Tap the quick select bar" }, { "push\x05 forward", "tap the forward arrow" },
    { "Hold\x02", "Hold your finger on a block" }, { "Hold \x02", "Hold your finger on a block " },
    { "pressing\x04", "tapping it" }, { "Press\x04", "Tap" }, { "press\x04", "tap it" },
    { "Use\x04", "Tap" }, { "use\x04", "tap" }, { "hold\x04", "hold your finger on the screen" },
    { "\x03", " the jump button" }, { "\x0e", " the inventory button" }, { "\x0f", " the crafting button" },
    { "\x05 forward", " the forward arrow" }, { "\x19", " the arrows" },
};

const char* touchWords(const char* p, std::string& out, unsigned int* keys, int* nKeys) {
    out.clear();
    while (p && *p) {
        size_t len = 0;
        for (const auto& w : kTouchWords) {
            len = strlen(w[0]);
            if (strncmp(p, w[0], len)) { len = 0; continue; }
            out += w[1];
            if (!strcmp(w[1], "\nTap here") && *nKeys < 4)
                keys[(*nKeys)++] = p[len - 1] == '\x10' ? BTN_CROSS : p[len - 1] == '\x11' ? BTN_CIRCLE : BTN_SQUARE;
            break;
        }
        if (len) p += len; else out += *p++;
    }
    return out.c_str();
}
#endif

struct Inline { ButtonIcon icon; bool shank; };
const float SHANK = 9.0f;

int expand(const char* from, char* text, char* measure, int n, int cap, Inline* inl, int& nIcons, int max,
           short& textIcon, short& textIconAux) {
    int spaceW = lceTextWidth(" ", LCE_TEXT_1);
    if (spaceW < 1) spaceW = 4;

    static char fill = 0;
    if (!fill) {
        int best = 1 << 30;
        for (const char* c = "-=+*#oaeunhW"; *c; c++) {
            const char one[2] = { *c, 0 };
            const int cw = lceTextWidth(one, LCE_TEXT_1);
            if (cw >= spaceW && cw < best) { best = cw; fill = *c; }
        }
        if (!fill) fill = 'W';
    }
    for (const char* p = from; p && *p && n < cap - 40; p++) {
        ButtonIcon icon;
        if (*p == '\x1c') {
            const char* q = p + 1;
            int id = 0, aux = 0;
            while (*q >= '0' && *q <= '9') id = id * 10 + (*q++ - '0');
            if (*q == ':') { ++q; while (*q >= '0' && *q <= '9') aux = aux * 10 + (*q++ - '0'); }
            if (textIcon < 0) { textIcon = (short)id; textIconAux = (short)aux; }
            while (*q && *q != '\x1d') ++q;
            p = *q ? q : q - 1;
            continue;
        }

        auto addInline = [&](ButtonIcon bi, bool shank, bool lead) {
            const int w = shank ? (int)SHANK : (int)buttonIconRect(bi, false).w;
            const int k = (w + 1 + spaceW - 1) / spaceW;
            if (lead) { text[n] = measure[n] = ' '; n++; }
            text[n] = '\x02'; measure[n] = fill; n++;
            for (int i = 0; i < k; i++) { text[n] = ' '; measure[n] = fill; n++; }
            inl[nIcons].icon = bi; inl[nIcons].shank = shank; nIcons++;
        };
        if (*p == '\x01') {
            if (nIcons < max) addInline(BTN_ICON_DPAD, true, true);
            continue;
        }
        const bool token = (*p >= '\x02' && *p <= '\x05') || *p == '\x0e' || *p == '\x0f' ||
                           (*p >= '\x10' && *p <= '\x1b') || *p == '\x0c' || *p == '\x1e' || *p == '\x1f';
        if (!token) { text[n] = measure[n] = *p; n++; continue; }
        if (g_btnIconsHave && (*p == '\x18' || *p == '\x19' || *p == '\x05') && nIcons < max - 4) {

            const bool look = *p == '\x18';
#if defined(PLATFORM_3DS)
            if (controlSchemeIsStylus(controlSchemeActive())) {
                if (look == controlSchemeSwapped(controlSchemeActive())) { addInline(BTN_ICON_ANALOG, false, true); continue; }
                const int w = snprintf(text + n, cap - n, g_new3ds ? " the C-Stick" : " the stylus");
                memcpy(measure + n, text + n, w);
                n += w;
                continue;
            }
#endif
            if (controlSchemeIsPadLayout()) {
                addInline(look ? BTN_ICON_RSTICK : BTN_ICON_LSTICK, false, true);
            } else if (look == controlSchemeSwapped(controlSchemeActive())) {
                addInline(*p == '\x05' ? BTN_ICON_ANALOG_TILT : BTN_ICON_ANALOG, false, true);
            } else {

                static const unsigned int kLook[4] = { BTN_TRIANGLE, BTN_CROSS,
                                                       BTN_SQUARE, BTN_CIRCLE };
                for (int d = 0; d < 4; d++)
                    if (actionIcon(kLook[d], &icon)) addInline(icon, false, d == 0);
            }
        } else if (g_btnIconsHave && nIcons < max && tokenIcon(*p, &icon)) {
            addInline(icon, false, true);
        } else if (g_btnIconsHave && nIcons < max - 3 && (*p == '\x0e' || *p == '\x0f')) {

            addInline(BTN_ICON_L, false, true);
            text[n] = measure[n] = '+'; n++;
            addInline(BTN_ICON_R, false, false);
            if (*p == '\x0f') {
                text[n] = measure[n] = ','; n++;
                addInline(BTN_ICON_L, false, true);
            }
        } else {
            const int w = snprintf(text + n, cap - n, " %s", tokenWord(*p));
            memcpy(measure + n, text + n, w);
            n += w;
        }
    }
    return n;
}
}

int hintsButtons(const char* src, char* text, char* measure, int cap, ButtonIcon* icons, int max) {
#if defined(PLATFORM_ANDROID)
    std::string words;
    unsigned int keys[4]; int nKeys = 0;
    if (inputTouchActive()) src = touchWords(src, words, keys, &nKeys);
#endif
    static Inline inl[64];
    if (max > 64) max = 64;
    int nIcons = 0;
    short id = -1, aux = 0;
    s_asMenu = true;
    const int n = expand(src, text, measure, 0, cap, inl, nIcons, max, id, aux);
    s_asMenu = false;
    text[n] = measure[n] = '\0';
    for (int i = 0; i < nIcons; i++) icons[i] = inl[i].icon;
    return nIcons;
}

void hintsDraw(MenuState& s) {
#if defined(PLATFORM_ANDROID)
    const float panelW = g_openPanelW;
    g_openPanelW = 0.0f;
#endif

    Screen* o = overlayScreen();
    if (o) {
        const int st = o->tutorialState();
        hintsChangeState(st >= 0 ? st : HINT_STATE_MENU);
    } else if (isMenuState(s_state)) {
        hintsChangeState(s_preMenuState);
    }
    taskTick(o != 0);
    if (!s_popup) return;
    const unsigned int age = HINTS_NOW_MS() - s_popupAt;
    if (!s_shown.noFade && age >= DISPLAY_MS) { s_popup = false; return; }
    extern bool g_photoPending, g_paused, g_deadScreen, g_gameInfoOpen;
    if (g_photoPending || g_paused || g_deadScreen || g_gameInfoOpen) return;

    const char* src;
    if (s_shown.descTile >= 256) {
        const Item* it = Item::items[s_shown.descTile];
        ItemInstance inst(s_shown.descTile, 1, s_shown.titleAux);
        src = it ? getString(it->getUseDescriptionId(&inst)) : 0;
    } else if (s_shown.descTile >= 0) {
        const Tile* tile = Tile::tiles[s_shown.descTile];
        src = tile ? getString(tile->getUseDescriptionId()) : 0;
    } else {
        src = getString(s_shown.descId);
    }

    if (!src && s_shown.descTile > 0) {
        const char* d = getBlockDescription(s_shown.descTile, (unsigned char)s_shown.titleAux);
        if (d && strcmp(d, getBlockName(s_shown.descTile, s_shown.titleAux)) != 0) src = d;
    }
    if (!src) return;
    const char* prompt = s_shown.promptId ? getString(s_shown.promptId) : 0;

    const char* reminder = s_shown.reminder ? getString(IDS_TUTORIAL_REMINDER) : 0;
#if defined(PLATFORM_ANDROID)
    unsigned int tapKeys[4]; int nTapKeys = 0, tapAt = 0;
    if (inputTouchActive()) {
        static std::string words[2];
        src = touchWords(src, words[0], tapKeys, &nTapKeys);
        if (prompt) prompt = touchWords(prompt, words[1], tapKeys, &nTapKeys);
    }
#endif
    static char text[1024], measure[1024];
    Inline inl[16];
    int n = 0, nIcons = 0;
    short textIcon = -1, textIconAux = 0;
    for (const char* from : { reminder, src, prompt })
        n = expand(from, text, measure, n, (int)sizeof(text), inl, nIcons, 16, textIcon, textIconAux);
    text[n] = measure[n] = '\0';

    const short popIcon = s_shown.icon >= 0 ? s_shown.icon : textIcon;
    const short popAux  = s_shown.icon >= 0 ? s_shown.iconAux : textIconAux;
    const char* title = s_shown.titleTile >= 0 ? getBlockName(s_shown.titleTile, s_shown.titleAux)
                                               : getString(s_shown.titleId);

    extern bool g_tradingOpen;

    const bool corner = UI_BIG && o && (o == &craftScreen() || (g_tradingOpen && o == &lceTradingScreen()) || o == &lceCreativeScreen());
    float X = HINT_POPUP_X;
    const float W = HINT_POPUP_W, PAD = 9.0f, ICON = 32.0f;
    float Y = hudPocket() ? 58.0f + floorf(g_hudBossShift) : 23.0f;
    if (corner) {
        int sx, sy;
        g_renderer.UiSpare(&sx, &sy);
        Y = 4.0f - sy;
    } else if (UI_BIG && lcePointerScreenUp() && ((LceContainerScreen*)o)->narrow()) Y = ((LceContainerScreen*)o)->top();

    struct UiTopRight {
        explicit UiTopRight(bool on) {
            int sx = 0, sy = 0;
            if (on) g_renderer.UiSpare(&sx, &sy);
            g_renderer.UiShift(sx / 2, -g_renderer.UiEdge(sy, 16));
        }
        ~UiTopRight() { g_renderer.UiShift(0, 0); }
    } uiTopRight(
#if defined(PLATFORM_ANDROID)
                 panelW <= 0.0f &&
#endif
                 !corner && (o == 0 || s_state == HINT_STATE_CRAFTING || s_state == HINT_STATE_CRAFTING_3X3 ||
                 s_state == HINT_STATE_CREATIVE_INV));
    const float textW = W - 2.0f * PAD;

    static LceTextLine wrapped[32];
    static char wrappedText[sizeof(measure)];
    static int lines = -1;
    if (lines < 0 || strcmp(wrappedText, measure) != 0) {
        strcpy(wrappedText, measure);
        lines = lceWrapLines(measure, textW, wrapped, 32);
    }

    float lineH[32], textH = 0.0f;
    for (int i = 0, ic = 0; i < lines; i++) {
        const char* p = text + (wrapped[i].p - measure);
        float tall = 0.0f;
        for (int k = 0; k < wrapped[i].n; k++)
            if (p[k] == '\x02' && ic < nIcons) {
                const Inline& in = inl[ic++];
                tall = fmaxf(tall, in.shank ? SHANK : buttonIconRect(in.icon, false).h);
            }
        lineH[i] = fmaxf(LCE_LINE_H, tall + 2.0f);
        textH += lineH[i];
    }
    const bool hasTitle = title && *title;
    const float h = PAD + (hasTitle ? LCE_LINE_H + 4.0f : 0.0f) + textH +
                    (popIcon >= 0 ? ICON + 4.0f : 0.0f) + PAD;

    if (Y + h > UI_HINTS_Y - 2.0f) Y = fmaxf(4.0f, UI_HINTS_Y - 2.0f - h);
#if defined(PLATFORM_ANDROID)

    if (panelW > 0.0f && !guiPanelMakesRoom(panelW)) {
        int sw, sh; float l, t, r, b;
        androidScreen(&sw, &sh);
        glesToCanvas(0, 0, &l, &t); glesToCanvas((float)sw, (float)sh, &r, &b);
        const float beside = 240.0f + floorf(panelW / 2.0f) + 8.0f;
        X = floorf(fminf(beside, r - 4.0f - W));
        if (X < beside) Y = ceilf(t) + 4.0f;
    }
#endif

    g_renderer.StateSetDepthTestEnable(false);
    const unsigned int left = DISPLAY_MS - age;
    g_uiAlpha = !s_shown.noFade && left < 500 ? (unsigned char)(255 * left / 500) : 255;
    lceTextPanel(X, Y, W, h);
    float y = Y + PAD;
    if (hasTitle) { lceText(X + PAD, y, title, LCE_WHITE, LCE_TEXT_1); y += LCE_LINE_H + 4.0f; }
    for (int i = 0, ic = 0; i < lines; y += lineH[i], i++) {
        const char* p = text + (wrapped[i].p - measure);
        const char* end = p + wrapped[i].n;
        const float ty = floorf(y + (lineH[i] - LCE_LINE_H) * 0.5f);
#if defined(PLATFORM_ANDROID)
        if (tapAt < nTapKeys && !strncmp(p, "Tap here", 8)) {
            const unsigned int key = tapKeys[tapAt++];
            inputTouchHint(X, y, W, lineH[i], isMenuState(s_state) ? menuFaceSwap(key) | BTN_LESSON : key);
        }
#endif
        float x = X + PAD;
        for (const char* q = p; ; q++) {
            if (q < end && *q != '\x02') continue;
            LceTextLine run = { p, (short)(q - p) };
            x += lceDrawLine(x, ty, run, LCE_WHITE, true);
            if (q >= end) break;
            if (ic < nIcons) {
                const Inline& in = inl[ic++];
                if (in.shank) {

                    textureBind(&s.guiAtlas);
                    spriteDraw(&s.guiAtlas, x, floorf(ty + (LCE_TEXT_H - SHANK) * 0.5f), SHANK, SHANK,
                               LA_H_FOOD_FULL, 0xFFFFFFFFu);
                } else {
                    const ButtonIconRect r = buttonIconRect(in.icon, false);
                    buttonIconDraw(in.icon, x, floorf(ty + (LCE_TEXT_H - r.h) * 0.5f));
                }
            }
            p = q + 1;
        }
    }
    y += 4.0f;
    if (popIcon >= 0) {

        short icon = popIcon, aux = popAux;
        if (icon == BLOCK_DOUBLE_SLAB)           { icon = BLOCK_SLAB;      aux &= 7; }
        else if (icon == BLOCK_WOOD_SLAB_DOUBLE) { icon = BLOCK_WOOD_SLAB; aux &= 7; }
        drawBlockIcon(icon, aux, floorf(X + (W - ICON) * 0.5f), floorf(y), ICON);
    }
    g_uiAlpha = 255;
    g_renderer.StateSetDepthTestEnable(true);
}
#endif
