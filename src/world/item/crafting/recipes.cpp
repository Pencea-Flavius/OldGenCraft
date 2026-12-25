
#include "world/item/crafting/recipes.h"
#include "world/item/item.h"
#include "world/item/bucket_item.h"
#include "world/item/dye_powder_item.h"
#include <cstring>

 Recipes* Recipes::instance = nullptr;

Recipes* Recipes::getInstance() {
    if (!instance) instance = new Recipes();
    return instance;
}

Recipes::~Recipes() {
    for (unsigned int i = 0; i < recipes.size(); ++i) delete recipes[i];
}

enum { SLAB_STONE = 0, SLAB_SAND = 1, SLAB_WOOD = 2, SLAB_COBBLE = 3,
       SLAB_BRICK = 4, SLAB_SMOOTHBRICK = 5, SLAB_NETHERBRICK = 6, SLAB_QUARTZ = 7 };
enum { SANDSTONE_PLAIN = 0, SANDSTONE_HEIROGLYPHS = 1, SANDSTONE_SMOOTHSIDE = 2 };
enum { COAL_CHARCOAL = 1 };

void Recipes::addShapedRows(const ItemInstance& result, const char* const* rows, int height,
                            std::initializer_list<Type> types) {
    int width = (int)strlen(rows[0]);
    ItemInstance* ids = new ItemInstance[width * height];
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            char ch = rows[y][x];
            for (std::initializer_list<Type>::const_iterator t = types.begin(); t != types.end(); ++t)
                if (t->c == ch) { ids[x + y * width] = t->ing; break; }
        }
    recipes.push_back(new ShapedRecipe(width, height, ids, result));
}

void Recipes::addShapedRecipe(const ItemInstance& result, const char* r0,
                              std::initializer_list<Type> types) {
    const char* rows[1] = { r0 };
    addShapedRows(result, rows, 1, types);
}
void Recipes::addShapedRecipe(const ItemInstance& result, const char* r0, const char* r1,
                              std::initializer_list<Type> types) {
    const char* rows[2] = { r0, r1 };
    addShapedRows(result, rows, 2, types);
}
void Recipes::addShapedRecipe(const ItemInstance& result, const char* r0, const char* r1, const char* r2,
                              std::initializer_list<Type> types) {
    const char* rows[3] = { r0, r1, r2 };
    addShapedRows(result, rows, 3, types);
}

void Recipes::addShapelessRecipe(const ItemInstance& result,
                                 std::initializer_list<ItemInstance> ingredients) {
    recipes.push_back(new ShapelessRecipe(result,
        std::vector<ItemInstance>(ingredients.begin(), ingredients.end())));
}

Recipes::Recipes() {

    {
        static const char* const shapes[4][3] = {
            { "XXX", " # ", " # " },
            { "X",   "#",   "#"   },
            { "XX",  "X#",  " #"  },
            { "XX",  " #",  " #"  },
        };
        const short materialIds[5] = { BLOCK_PLANKS, BLOCK_COBBLESTONE,
                                       ITEM_IRON_INGOT, ITEM_DIAMOND, ITEM_GOLD_INGOT };
        const short map[4][5] = {
            { ITEM_PICKAXE_WOOD, ITEM_PICKAXE_STONE, ITEM_PICKAXE_IRON, ITEM_PICKAXE_DIAMOND, ITEM_PICKAXE_GOLD },
            { ITEM_SHOVEL_WOOD,  ITEM_SHOVEL_STONE,  ITEM_SHOVEL_IRON,  ITEM_SHOVEL_DIAMOND,  ITEM_SHOVEL_GOLD  },
            { ITEM_HATCHET_WOOD, ITEM_HATCHET_STONE, ITEM_HATCHET_IRON, ITEM_HATCHET_DIAMOND, ITEM_HATCHET_GOLD },
            { ITEM_HOE_WOOD,     ITEM_HOE_STONE,     ITEM_HOE_IRON,     ITEM_HOE_DIAMOND,     ITEM_HOE_GOLD     },
        };
        for (int m = 0; m < 5; ++m)
            for (int t = 0; t < 4; ++t) {
                Type mat = (materialIds[m] < 256) ? TILE('X', materialIds[m]) : ITEM('X', materialIds[m]);
                addShapedRecipe(ItemInstance(map[t][m], 1, 0),
                                shapes[t][0], shapes[t][1], shapes[t][2],
                                { ITEM('#', ITEM_STICK), mat });
            }

        addShapedRecipe(ItemInstance(ITEM_SHEARS, 1, 0),
                        " #",
                        "# ", { ITEM('#', ITEM_IRON_INGOT) });
    }

    {
        const short materialIds[5] = { BLOCK_PLANKS, BLOCK_COBBLESTONE,
                                       ITEM_IRON_INGOT, ITEM_DIAMOND, ITEM_GOLD_INGOT };
        const short swords[5] = { ITEM_SWORD_WOOD, ITEM_SWORD_STONE, ITEM_SWORD_IRON,
                                  ITEM_SWORD_DIAMOND, ITEM_SWORD_GOLD };
        for (int m = 0; m < 5; ++m) {
            Type mat = (materialIds[m] < 256) ? TILE('X', materialIds[m]) : ITEM('X', materialIds[m]);
            addShapedRecipe(ItemInstance(swords[m], 1, 0),
                            "X",
                            "X",
                            "#", { ITEM('#', ITEM_STICK), mat });
        }

        addShapedRecipe(ItemInstance(ITEM_BOW, 1, 0),
                        " #X",
                        "# X",
                        " #X", { ITEM('X', ITEM_STRING), ITEM('#', ITEM_STICK) });

        addShapedRecipe(ItemInstance(ITEM_FISHING_ROD, 1, 0),
                        "  #",
                        " #X",
                        "# X", { ITEM('#', ITEM_STICK), ITEM('X', ITEM_STRING) });

        addShapedRecipe(ItemInstance(ITEM_CARROT_ON_A_STICK, 1, 0),
                        "# ",
                        " X", { ITEM('#', ITEM_FISHING_ROD), ITEM('X', ITEM_CARROT) });

        addShapedRecipe(ItemInstance(ITEM_ARROW, 4, 0),
                        "X",
                        "#",
                        "Y", { ITEM('Y', ITEM_FEATHER), ITEM('X', ITEM_FLINT), ITEM('#', ITEM_STICK) });

        addShapedRecipe(ItemInstance(ITEM_CAMERA, 1, 0),
                        "GPG",
                        "GRG",
                        "S S", { ITEM('G', ITEM_GOLD_INGOT), TILE('P', BLOCK_GLASS_PANE),
                                 ITEM('R', ITEM_REDSTONE),   ITEM('S', ITEM_STICK) });
    }

    {
        struct { short block; short item; short itemAux; } map[] = {
            { BLOCK_GOLD_BLOCK,    ITEM_GOLD_INGOT, 0 },
            { BLOCK_IRON_BLOCK,    ITEM_IRON_INGOT, 0 },
            { BLOCK_DIAMOND_BLOCK, ITEM_DIAMOND,    0 },
            { BLOCK_EMERALD_BLOCK, ITEM_EMERALD,    0 },
            { BLOCK_LAPIS_BLOCK,   ITEM_DYE_POWDER,   DyePowderItem::BLUE },

            { BLOCK_HAY_BLOCK,     ITEM_WHEAT,      0 },

            { BLOCK_COAL_BLOCK,    ITEM_COAL,       0 },
        };
        for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); ++i) {
            addShapedRecipe(ItemInstance(map[i].block, 1, 0),
                            "###",
                            "###",
                            "###", { INST('#', map[i].item, map[i].itemAux) });
            addShapedRecipe(ItemInstance(map[i].item, 9, map[i].itemAux),
                            "#", { TILE('#', map[i].block) });
        }
    }

    addShapelessRecipe(ItemInstance(ITEM_MUSHROOM_STEW, 1, 0),
        { ItemInstance(BLOCK_MUSHROOM_BROWN, 1, 0), ItemInstance(BLOCK_MUSHROOM_RED, 1, 0),
          ItemInstance(ITEM_BOWL, 1, 0) });

    addShapedRecipe(ItemInstance(BLOCK_MELON, 1, 0),
                    "MMM",
                    "MMM",
                    "MMM", { ITEM('M', ITEM_MELON) });

    addShapedRecipe(ItemInstance(ITEM_SEEDS_MELON, 1, 0),
                    "M", { ITEM('M', ITEM_MELON) });

    addShapedRecipe(ItemInstance(ITEM_SEEDS_PUMPKIN, 4, 0),
                    "M", { TILE('M', BLOCK_PUMPKIN) });

    addShapelessRecipe(ItemInstance(ITEM_PUMPKIN_PIE, 1, 0),
        { ItemInstance(BLOCK_PUMPKIN, 1, 0), ItemInstance(ITEM_SUGAR, 1, 0),
          ItemInstance(ITEM_EGG, 1, 0) });

    addShapelessRecipe(ItemInstance(ITEM_BEETROOT_SOUP, 1, 0),
        { ItemInstance(ITEM_BEETROOT, 1, 0), ItemInstance(ITEM_BEETROOT, 1, 0),
          ItemInstance(ITEM_BEETROOT, 1, 0), ItemInstance(ITEM_BEETROOT, 1, 0),
          ItemInstance(ITEM_BEETROOT, 1, 0), ItemInstance(ITEM_BEETROOT, 1, 0),
          ItemInstance(ITEM_BOWL, 1, 0) });

    addShapedRecipe(ItemInstance(ITEM_GOLDEN_APPLE, 1, 0),
                    "###",
                    "#X#",
                    "###", { ITEM('#', ITEM_GOLD_NUGGET), ITEM('X', ITEM_APPLE) });
    addShapedRecipe(ItemInstance(ITEM_GOLDEN_APPLE, 1, 1),
                    "###",
                    "#X#",
                    "###", { TILE('#', BLOCK_GOLD_BLOCK), ITEM('X', ITEM_APPLE) });

    addShapedRecipe(ItemInstance(ITEM_COOKIE, 8, 0),
                    "#X#", { INST('X', ITEM_DYE_POWDER, DyePowderItem::BROWN), ITEM('#', ITEM_WHEAT) });

    addShapedRecipe(ItemInstance(ITEM_GOLDEN_CARROT, 1, 0),
                    "###",
                    "#X#",
                    "###", { ITEM('#', ITEM_GOLD_NUGGET), ITEM('X', ITEM_CARROT) });
    addShapelessRecipe(ItemInstance(ITEM_FERMENTED_SPIDER_EYE, 1, 0),
        { ItemInstance(ITEM_SPIDER_EYE, 1, 0), ItemInstance(BLOCK_MUSHROOM_BROWN, 1, 0), ItemInstance(ITEM_SUGAR, 1, 0) });

    addShapelessRecipe(ItemInstance(ITEM_SPECKLED_MELON, 1, 0),
        { ItemInstance(ITEM_MELON, 1, 0), ItemInstance(ITEM_GOLD_NUGGET, 1, 0) });
    addShapelessRecipe(ItemInstance(ITEM_BLAZE_POWDER, 2, 0),
        { ItemInstance(ITEM_BLAZE_ROD, 1, 0) });
    addShapelessRecipe(ItemInstance(ITEM_MAGMA_CREAM, 1, 0),
        { ItemInstance(ITEM_BLAZE_POWDER, 1, 0), ItemInstance(ITEM_SLIMEBALL, 1, 0) });

    addShapedRecipe(ItemInstance(ITEM_GLASS_BOTTLE, 3, 0),
                    "# #",
                    " # ", { TILE('#', BLOCK_GLASS) });
    addShapedRecipe(ItemInstance(ITEM_CAULDRON, 1, 0),
                    "# #",
                    "# #",
                    "###", { ITEM('#', ITEM_IRON_INGOT) });
    addShapedRecipe(ItemInstance(ITEM_BREWING_STAND, 1, 0),
                    " B ",
                    "###", { TILE('#', BLOCK_COBBLESTONE), ITEM('B', ITEM_BLAZE_ROD) });

    addShapelessRecipe(ItemInstance(ITEM_EYE_OF_ENDER, 1, 0),
        { ItemInstance(ITEM_ENDER_PEARL, 1, 0), ItemInstance(ITEM_BLAZE_POWDER, 1, 0) });

    addShapedRecipe(ItemInstance(BLOCK_CHEST, 1, 0),
                    "###",
                    "# #",
                    "###", { TILE('#', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(BLOCK_ENDER_CHEST, 1, 0),
                    "###",
                    "#E#",
                    "###", { TILE('#', BLOCK_OBSIDIAN), ITEM('E', ITEM_EYE_OF_ENDER) });

    addShapedRecipe(ItemInstance(BLOCK_FURNACE, 1, 0),
                    "###",
                    "# #",
                    "###", { TILE('#', BLOCK_COBBLESTONE) });

    addShapedRecipe(ItemInstance(BLOCK_CRAFTING_TABLE, 1, 0),
                    "##",
                    "##", { TILE('#', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(BLOCK_COBBLE_WALL, 6, WALL_COBBLE),
                    "###",
                    "###", { TILE('#', BLOCK_COBBLESTONE) });
    addShapedRecipe(ItemInstance(BLOCK_COBBLE_WALL, 6, WALL_MOSSY),
                    "###",
                    "###", { TILE('#', BLOCK_MOSSY_COBBLE) });

    addShapedRecipe(ItemInstance(BLOCK_SANDSTONE, 1, 0),
                    "##",
                    "##", { TILE('#', BLOCK_SAND) });

    addShapedRecipe(ItemInstance(BLOCK_SANDSTONE, 4, SANDSTONE_SMOOTHSIDE),
                    "##",

                    "##", { INST('#', BLOCK_SANDSTONE, SANDSTONE_PLAIN) });

    addShapedRecipe(ItemInstance(BLOCK_SANDSTONE, 1, SANDSTONE_HEIROGLYPHS),
                    "#",
                    "#", { INST('#', BLOCK_SLAB, SLAB_SAND) });

    addShapedRecipe(ItemInstance(BLOCK_STONE_BRICKS, 4, 0),
                    "##",
                    "##", { TILE('#', BLOCK_STONE) });

    addShapedRecipe(ItemInstance(BLOCK_GLASS_PANE, 16, 0),
                    "###",
                    "###", { TILE('#', BLOCK_GLASS) });

    addShapedRecipe(ItemInstance(BLOCK_NETHER_BRICK, 1, 0),
                    "NN",
                    "NN", { ITEM('N', ITEM_NETHER_BRICK) });

    addShapedRecipe(ItemInstance(BLOCK_QUARTZ_BLOCK, 1, 0),
                    "NN",
                    "NN", { ITEM('N', ITEM_NETHER_QUARTZ) });

    addShapedRecipe(ItemInstance(BLOCK_QUARTZ_BLOCK, 2, QZ_PILLAR),
                    "#",
                    "#", { INST('#', BLOCK_QUARTZ_BLOCK, QZ_DEFAULT) });

    addShapedRecipe(ItemInstance(BLOCK_QUARTZ_BLOCK, 1, QZ_CHISELED),
                    "#",
                    "#", { INST('#', BLOCK_SLAB, SLAB_QUARTZ) });

    {
        static const char* const shapes[4][3] = {
            { "XXX", "X X", 0     },
            { "X X", "XXX", "XXX" },
            { "XXX", "X X", "X X" },
            { "X X", "X X", 0     },
        };
        const short materialIds[4] = { ITEM_LEATHER, ITEM_IRON_INGOT, ITEM_DIAMOND, ITEM_GOLD_INGOT };
        const short map[4][4] = {
            { ITEM_HELMET_CLOTH,     ITEM_HELMET_IRON,     ITEM_HELMET_DIAMOND,     ITEM_HELMET_GOLD     },
            { ITEM_CHESTPLATE_CLOTH, ITEM_CHESTPLATE_IRON, ITEM_CHESTPLATE_DIAMOND, ITEM_CHESTPLATE_GOLD },
            { ITEM_LEGGINGS_CLOTH,   ITEM_LEGGINGS_IRON,   ITEM_LEGGINGS_DIAMOND,   ITEM_LEGGINGS_GOLD   },
            { ITEM_BOOTS_CLOTH,      ITEM_BOOTS_IRON,      ITEM_BOOTS_DIAMOND,      ITEM_BOOTS_GOLD      },
        };
        for (int m = 0; m < 4; ++m)
            for (int t = 0; t < 4; ++t) {
                if (shapes[t][2])
                    addShapedRecipe(ItemInstance(map[t][m], 1, 0),
                                    shapes[t][0], shapes[t][1], shapes[t][2],
                                    { ITEM('X', materialIds[m]) });
                else
                    addShapedRecipe(ItemInstance(map[t][m], 1, 0),
                                    shapes[t][0], shapes[t][1],
                                    { ITEM('X', materialIds[m]) });
            }
    }

    for (int i = 0; i < 16; ++i) {
        if (i == DyePowderItem::WHITE) continue;
        addShapelessRecipe(ItemInstance(BLOCK_WOOL, 1, clothData(i)),
            { ItemInstance(ITEM_DYE_POWDER, 1, (short)i), ItemInstance(BLOCK_WOOL, 1, 0) });
    }

    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::YELLOW),
        { ItemInstance(BLOCK_FLOWER, 1, 0) });

    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::RED),
        { ItemInstance(BLOCK_ROSE, 1, 0) });

    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 3, DyePowderItem::WHITE),
        { ItemInstance(ITEM_BONE, 1, 0) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::PINK),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::RED), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::ORANGE),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::RED), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::YELLOW) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::LIME),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::GREEN), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::GRAY),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLACK), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::SILVER),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::GRAY), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE) });

    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 3, DyePowderItem::SILVER),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLACK), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE),
          ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE) });

    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::LIGHT_BLUE),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLUE), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::CYAN),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLUE), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::GREEN) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::PURPLE),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLUE), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::RED) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 2, DyePowderItem::MAGENTA),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::PURPLE), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::PINK) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 3, DyePowderItem::MAGENTA),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLUE), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::RED),
          ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::PINK) });
    addShapelessRecipe(ItemInstance(ITEM_DYE_POWDER, 4, DyePowderItem::MAGENTA),
        { ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLUE), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::RED),
          ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::RED),  ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::WHITE) });

    addShapedRecipe(ItemInstance(ITEM_PAPER, 3, 0),
                    "###", { ITEM('#', ITEM_REEDS) });

    addShapelessRecipe(ItemInstance(ITEM_BOOK, 1, 0),
        { ItemInstance(ITEM_PAPER, 1, 0), ItemInstance(ITEM_PAPER, 1, 0),
          ItemInstance(ITEM_PAPER, 1, 0), ItemInstance(ITEM_LEATHER, 1, 0) });

    addShapedRecipe(ItemInstance(BLOCK_FENCE, 2, 0),
                    "###",
                    "###", { ITEM('#', ITEM_STICK) });

    addShapedRecipe(ItemInstance(BLOCK_NETHER_FENCE, 6, 0),
                    "###",
                    "###", { TILE('#', BLOCK_NETHER_BRICK) });

    addShapedRecipe(ItemInstance(BLOCK_FENCE_GATE, 1, 0),
                    "#W#",
                    "#W#", { ITEM('#', ITEM_STICK), TILE('W', BLOCK_PLANKS) });

    addShapelessRecipe(ItemInstance(ITEM_WRITABLE_BOOK, 1, 0),
        { ItemInstance(ITEM_BOOK, 1, 0), ItemInstance(ITEM_DYE_POWDER, 1, DyePowderItem::BLACK), ItemInstance(ITEM_FEATHER, 1, 0) });

    addShapedRecipe(ItemInstance(ITEM_FIREWORKS, 1, 0),
                    "P", "G", { ITEM('P', ITEM_PAPER), ITEM('G', ITEM_GUNPOWDER) });
    addShapedRecipe(ItemInstance(ITEM_FIREWORKS_CHARGE, 1, 0),
                    "G", "D", " ", { ITEM('G', ITEM_GUNPOWDER), INST('D', ITEM_DYE_POWDER, Recipe::ANY_AUX_VALUE) });
    addShapedRecipe(ItemInstance(BLOCK_BOOKSHELF, 1, 0),
                    "###",
                    "XXX",
                    "###", { TILE('#', BLOCK_PLANKS), ITEM('X', ITEM_BOOK) });

    addShapedRecipe(ItemInstance(BLOCK_SNOW_BLOCK, 1, 0),
                    "##",
                    "##", { ITEM('#', ITEM_SNOWBALL) });

    addShapedRecipe(ItemInstance(BLOCK_TOPSNOW, 6, 0),
                    "###", { TILE('#', BLOCK_SNOW_BLOCK) });

    addShapedRecipe(ItemInstance(BLOCK_CLAY, 1, 0),
                    "##",
                    "##", { ITEM('#', ITEM_CLAY) });

    addShapedRecipe(ItemInstance(BLOCK_BRICKS, 1, 0),
                    "##",
                    "##", { ITEM('#', ITEM_BRICK) });

    addShapedRecipe(ItemInstance(BLOCK_GLOWSTONE, 1, 0),
                    "##",
                    "##", { ITEM('#', ITEM_GLOWSTONE_DUST) });

    addShapedRecipe(ItemInstance(BLOCK_WOOL, 1, 0),
                    "##",
                    "##", { ITEM('#', ITEM_STRING) });

    addShapedRecipe(ItemInstance(BLOCK_TNT, 1, 0),
                    "X#X",
                    "#X#",
                    "X#X", { ITEM('X', ITEM_GUNPOWDER), TILE('#', BLOCK_SAND) });

    addShapedRecipe(ItemInstance(BLOCK_SLAB, 6, SLAB_COBBLE),
                    "###", { TILE('#', BLOCK_COBBLESTONE) });
    addShapedRecipe(ItemInstance(BLOCK_SLAB, 6, SLAB_STONE),
                    "###", { TILE('#', BLOCK_STONE) });
    addShapedRecipe(ItemInstance(BLOCK_SLAB, 6, SLAB_SAND),
                    "###", { INST('#', BLOCK_SANDSTONE, SANDSTONE_PLAIN) });

    for (short sp = 0; sp < 4; ++sp)
        addShapedRecipe(ItemInstance(BLOCK_WOOD_SLAB, 6, sp),
                        "###", { INST('#', BLOCK_PLANKS, sp) });
    addShapedRecipe(ItemInstance(BLOCK_SLAB, 6, SLAB_BRICK),
                    "###", { TILE('#', BLOCK_BRICKS) });

    for (short c = 0; c < 16; ++c)
        addShapedRecipe(ItemInstance(BLOCK_CARPET, 3, c),
                        "##", { INST('#', BLOCK_WOOL, c) });
    addShapedRecipe(ItemInstance(BLOCK_SLAB, 6, SLAB_SMOOTHBRICK),
                    "###", { TILE('#', BLOCK_STONE_BRICKS) });

    addShapedRecipe(ItemInstance(BLOCK_SLAB, 6, SLAB_NETHERBRICK),
                    "###", { TILE('#', BLOCK_NETHER_BRICK) });

    addShapedRecipe(ItemInstance(BLOCK_SLAB, 6, SLAB_QUARTZ),
                    "###", { TILE('#', BLOCK_QUARTZ_BLOCK) });

    addShapedRecipe(ItemInstance(BLOCK_LADDER, 3, 0),
                    "# #",
                    "###",
                    "# #", { ITEM('#', ITEM_STICK) });

    addShapedRecipe(ItemInstance(ITEM_DOOR_WOOD_ITEM, 1, 0),
                    "##",
                    "##",
                    "##", { TILE('#', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(ITEM_DOOR_IRON_ITEM, 1, 0),
                    "##",
                    "##",
                    "##", { ITEM('#', ITEM_IRON_INGOT) });

    addShapedRecipe(ItemInstance(BLOCK_TRAPDOOR, 2, 0),
                    "###",
                    "###", { TILE('#', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(ITEM_SIGN, 3, 0),
                    "###",
                    "###",
                    " X ", { TILE('#', BLOCK_PLANKS), ITEM('X', ITEM_STICK) });

    addShapedRecipe(ItemInstance(ITEM_CAKE, 1, 0),
                    "AAA",
                    "BEB",
                    "CCC", { INST('A', ITEM_BUCKET, BUCKET_MILK), ITEM('B', ITEM_SUGAR),
                             ITEM('C', ITEM_WHEAT), ITEM('E', ITEM_EGG) });

    addShapedRecipe(ItemInstance(ITEM_SUGAR, 1, 0),
                    "#", { ITEM('#', ITEM_REEDS) });

    for (short sp = 0; sp < 4; ++sp)
        addShapedRecipe(ItemInstance(BLOCK_PLANKS, 4, sp),
                        "#", { INST('#', BLOCK_LOG, sp) });

    addShapedRecipe(ItemInstance(ITEM_STICK, 4, 0),
                    "#",
                    "#", { TILE('#', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(BLOCK_TORCH, 4, 0),
                    "X",
                    "#", { ITEM('X', ITEM_COAL), ITEM('#', ITEM_STICK) });

    addShapedRecipe(ItemInstance(BLOCK_PUMPKIN_LIT, 1, 0),
                    "A",
                    "B", { TILE('A', BLOCK_PUMPKIN), TILE('B', BLOCK_TORCH) });

    addShapedRecipe(ItemInstance(BLOCK_TORCH, 4, 0),
                    "X",
                    "#", { INST('X', ITEM_COAL, COAL_CHARCOAL), ITEM('#', ITEM_STICK) });

    addShapedRecipe(ItemInstance(ITEM_BOWL, 4, 0),
                    "# #",
                    " # ", { TILE('#', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(ITEM_BUCKET, 1, BUCKET_EMPTY),
                    "# #",
                    " # ", { ITEM('#', ITEM_IRON_INGOT) });

    addShapedRecipe(ItemInstance(ITEM_FLINT_AND_STEEL, 1, 0),
                    "A ",
                    " B", { ITEM('A', ITEM_IRON_INGOT), ITEM('B', ITEM_FLINT) });

    addShapedRecipe(ItemInstance(BLOCK_RAIL, 16, 0),
                    "X X",
                    "X#X",
                    "X X", { ITEM('#', ITEM_STICK), ITEM('X', ITEM_IRON_INGOT) });

    addShapedRecipe(ItemInstance(BLOCK_GOLDEN_RAIL, 6, 0),
                    "X X",
                    "X#X",
                    "XRX", { ITEM('#', ITEM_STICK), ITEM('X', ITEM_GOLD_INGOT),
                             ITEM('R', ITEM_REDSTONE) });

    addShapedRecipe(ItemInstance(ITEM_MINECART, 1, 0),
                    "# #",
                    "###", { ITEM('#', ITEM_IRON_INGOT) });

    addShapedRecipe(ItemInstance(BLOCK_LEVER, 1, 0),
                    "X",
                    "#", { TILE('#', BLOCK_COBBLESTONE), ITEM('X', ITEM_STICK) });
    addShapedRecipe(ItemInstance(BLOCK_REDSTONE_TORCH_ON, 1, 0),
                    "X",
                    "#", { ITEM('#', ITEM_STICK), ITEM('X', ITEM_REDSTONE) });
    addShapedRecipe(ItemInstance(ITEM_REPEATER, 1, 0),
                    "#X#",
                    "III", { TILE('#', BLOCK_REDSTONE_TORCH_ON), ITEM('X', ITEM_REDSTONE),
                             TILE('I', BLOCK_STONE) });
    addShapedRecipe(ItemInstance(BLOCK_BUTTON_STONE, 1, 0),
                    "#", { TILE('#', BLOCK_STONE) });
    addShapedRecipe(ItemInstance(BLOCK_BUTTON_WOOD, 1, 0),
                    "#", { TILE('#', BLOCK_PLANKS) });
    addShapedRecipe(ItemInstance(BLOCK_PRESSURE_PLATE_WOOD, 1, 0),
                    "##", { TILE('#', BLOCK_PLANKS) });
    addShapedRecipe(ItemInstance(BLOCK_PRESSURE_PLATE_STONE, 1, 0),
                    "##", { TILE('#', BLOCK_STONE) });
    addShapedRecipe(ItemInstance(BLOCK_DETECTOR_RAIL, 6, 0),
                    "X X",
                    "X#X",
                    "XRX", { ITEM('X', ITEM_IRON_INGOT), ITEM('R', ITEM_REDSTONE),
                             TILE('#', BLOCK_PRESSURE_PLATE_STONE) });
    addShapedRecipe(ItemInstance(BLOCK_DISPENSER, 1, 0),
                    "###",
                    "#X#",
                    "#R#", { TILE('#', BLOCK_COBBLESTONE), ITEM('X', ITEM_BOW), ITEM('R', ITEM_REDSTONE) });
    addShapedRecipe(ItemInstance(BLOCK_PISTON, 1, 0),
                    "TTT",
                    "#X#",
                    "#R#", { TILE('#', BLOCK_COBBLESTONE), ITEM('X', ITEM_IRON_INGOT),
                             ITEM('R', ITEM_REDSTONE), TILE('T', BLOCK_PLANKS) });
    addShapedRecipe(ItemInstance(BLOCK_PISTON_STICKY, 1, 0),
                    "S",
                    "P", { ITEM('S', ITEM_SLIMEBALL), TILE('P', BLOCK_PISTON) });
    addShapedRecipe(ItemInstance(BLOCK_TRIPWIRE_HOOK, 2, 0),
                    "I",
                    "S",
                    "#", { TILE('#', BLOCK_PLANKS), ITEM('S', ITEM_STICK), ITEM('I', ITEM_IRON_INGOT) });
    addShapedRecipe(ItemInstance(BLOCK_NOTEBLOCK, 1, 0),
                    "###",
                    "#X#",
                    "###", { TILE('#', BLOCK_PLANKS), ITEM('X', ITEM_REDSTONE) });

    addShapedRecipe(ItemInstance(BLOCK_JUKEBOX, 1, 0),
                    "###",
                    "#X#",
                    "###", { TILE('#', BLOCK_PLANKS), ITEM('X', ITEM_DIAMOND) });
    addShapedRecipe(ItemInstance(BLOCK_REDSTONE_LAMP, 1, 0),
                    " R ",
                    "RGR",
                    " R ", { ITEM('R', ITEM_REDSTONE), TILE('G', BLOCK_GLOWSTONE) });

    addShapedRecipe(ItemInstance(BLOCK_TRAPPED_CHEST, 1, 0),
                    "#-", { TILE('#', BLOCK_CHEST), TILE('-', BLOCK_TRIPWIRE_HOOK) });
    addShapedRecipe(ItemInstance(BLOCK_ACTIVATOR_RAIL, 6, 0),
                    "XSX",
                    "X#X",
                    "XSX", { ITEM('X', ITEM_IRON_INGOT), ITEM('S', ITEM_STICK), TILE('#', BLOCK_REDSTONE_TORCH_ON) });
    addShapedRecipe(ItemInstance(ITEM_COMPARATOR, 1, 0),
                    " # ",
                    "#X#",
                    "III", { TILE('#', BLOCK_REDSTONE_TORCH_ON), ITEM('X', ITEM_NETHER_QUARTZ), TILE('I', BLOCK_STONE) });
    addShapedRecipe(ItemInstance(BLOCK_PRESSURE_PLATE_GOLD, 1, 0),
                    "##", { ITEM('#', ITEM_GOLD_INGOT) });
    addShapedRecipe(ItemInstance(BLOCK_PRESSURE_PLATE_IRON, 1, 0),
                    "##", { ITEM('#', ITEM_IRON_INGOT) });
    addShapedRecipe(ItemInstance(BLOCK_DAYLIGHT_SENSOR, 1, 0),
                    "GGG",
                    "QQQ",
                    "WWW", { TILE('G', BLOCK_GLASS), ITEM('Q', ITEM_NETHER_QUARTZ), TILE('W', BLOCK_WOOD_SLAB) });
    addShapedRecipe(ItemInstance(BLOCK_HOPPER, 1, 0),
                    "I I",
                    "ICI",
                    " I ", { ITEM('I', ITEM_IRON_INGOT), TILE('C', BLOCK_CHEST) });
    addShapedRecipe(ItemInstance(BLOCK_BEACON, 1, 0),
                    "GGG",
                    "GSG",
                    "OOO", { TILE('G', BLOCK_GLASS), ITEM('S', ITEM_NETHER_STAR), TILE('O', BLOCK_OBSIDIAN) });
    addShapedRecipe(ItemInstance(BLOCK_DROPPER, 1, 0),
                    "###",
                    "# #",
                    "#R#", { TILE('#', BLOCK_COBBLESTONE), ITEM('R', ITEM_REDSTONE) });
    addShapedRecipe(ItemInstance(BLOCK_REDSTONE_BLOCK, 1, 0),
                    "###",
                    "###",
                    "###", { ITEM('#', ITEM_REDSTONE) });
    addShapedRecipe(ItemInstance(ITEM_REDSTONE, 9, 0),
                    "#", { TILE('#', BLOCK_REDSTONE_BLOCK) });

    addShapedRecipe(ItemInstance(ITEM_MINECART_CHEST, 1, 0),
                    "A",
                    "B", { TILE('A', BLOCK_CHEST), ITEM('B', ITEM_MINECART) });

    addShapedRecipe(ItemInstance(ITEM_MINECART_FURNACE, 1, 0),
                    "A",
                    "B", { TILE('A', BLOCK_FURNACE), ITEM('B', ITEM_MINECART) });

    addShapedRecipe(ItemInstance(ITEM_MINECART_TNT, 1, 0),
                    "A",
                    "B", { TILE('A', BLOCK_TNT), ITEM('B', ITEM_MINECART) });
    addShapedRecipe(ItemInstance(ITEM_MINECART_HOPPER, 1, 0),
                    "A",
                    "B", { TILE('A', BLOCK_HOPPER), ITEM('B', ITEM_MINECART) });

    addShapedRecipe(ItemInstance(ITEM_BOAT, 1, 0),
                    "# #",
                    "###", { TILE('#', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(ITEM_CLOCK, 1, 0),
                    " # ",
                    "#X#",
                    " # ", { ITEM('#', ITEM_GOLD_INGOT), ITEM('X', ITEM_REDSTONE) });

    addShapelessRecipe(ItemInstance(ITEM_FIRE_CHARGE, 3, 0),
        { ItemInstance(ITEM_GUNPOWDER, 1, 0), ItemInstance(ITEM_BLAZE_POWDER, 1, 0),
          ItemInstance(ITEM_COAL, 1, 0) });
    addShapelessRecipe(ItemInstance(ITEM_FIRE_CHARGE, 3, 0),
        { ItemInstance(ITEM_GUNPOWDER, 1, 0), ItemInstance(ITEM_BLAZE_POWDER, 1, 0),
          ItemInstance(ITEM_COAL, 1, COAL_CHARCOAL) });

    addShapedRecipe(ItemInstance(ITEM_COMPASS, 1, 0),
                    " # ",
                    "#X#",
                    " # ", { ITEM('#', ITEM_IRON_INGOT), ITEM('X', ITEM_REDSTONE) });

    addShapedRecipe(ItemInstance(ITEM_MAP, 1, 0),
                    "###",
                    "#X#",
                    "###", { ITEM('#', ITEM_PAPER), ITEM('X', ITEM_COMPASS) });

    addShapedRecipe(ItemInstance(ITEM_BREAD, 1, 0),
                    "###", { ITEM('#', ITEM_WHEAT) });

    {
        static const short kStairOf[4] = { BLOCK_STAIRS_PLANKS, BLOCK_STAIRS_SPRUCE,
                                           BLOCK_STAIRS_BIRCH,  BLOCK_STAIRS_JUNGLE };
        for (short sp = 0; sp < 4; ++sp)
            addShapedRecipe(ItemInstance(kStairOf[sp], 4, 0),
                            "#  ",
                            "## ",
                            "###", { INST('#', BLOCK_PLANKS, sp) });
    }

    addShapedRecipe(ItemInstance(BLOCK_STAIRS_COBBLESTONE, 4, 0),
                    "#  ",
                    "## ",
                    "###", { TILE('#', BLOCK_COBBLESTONE) });

    addShapedRecipe(ItemInstance(BLOCK_STAIRS_BRICK, 4, 0),
                    "#  ",
                    "## ",
                    "###", { TILE('#', BLOCK_BRICKS) });

    addShapedRecipe(ItemInstance(BLOCK_STAIRS_STONE_BRICK, 4, 0),
                    "#  ",
                    "## ",
                    "###", { TILE('#', BLOCK_STONE_BRICKS) });

    addShapedRecipe(ItemInstance(BLOCK_STAIRS_NETHER_BRICK, 4, 0),
                    "#  ",
                    "## ",
                    "###", { TILE('#', BLOCK_NETHER_BRICK) });

    addShapedRecipe(ItemInstance(BLOCK_STAIRS_QUARTZ, 4, 0),
                    "#  ",
                    "## ",
                    "###", { TILE('#', BLOCK_QUARTZ_BLOCK) });

    addShapedRecipe(ItemInstance(BLOCK_STAIRS_SANDSTONE, 4, 0),
                    "#  ",
                    "## ",
                    "###", { INST('#', BLOCK_SANDSTONE, SANDSTONE_PLAIN) });

    addShapedRecipe(ItemInstance(ITEM_PAINTING, 1, 0),
                    "###",
                    "#X#",
                    "###", { ITEM('#', ITEM_STICK), TILE('X', BLOCK_WOOL) });

    addShapedRecipe(ItemInstance(ITEM_ITEM_FRAME, 1, 0),
                    "###",
                    "#X#",
                    "###", { ITEM('#', ITEM_STICK), ITEM('X', ITEM_LEATHER) });

    addShapedRecipe(ItemInstance(ITEM_GOLD_INGOT, 1, 0),
                    "###",
                    "###",
                    "###", { ITEM('#', ITEM_GOLD_NUGGET) });
    addShapedRecipe(ItemInstance(ITEM_GOLD_NUGGET, 9, 0),
                    "#", { ITEM('#', ITEM_GOLD_INGOT) });

    addShapedRecipe(ItemInstance(ITEM_FLOWER_POT, 1, 0),
                    "# #",
                    " # ", { ITEM('#', ITEM_BRICK) });

    addShapedRecipe(ItemInstance(ITEM_BED_ITEM, 1, 0),
                    "###",
                    "XXX", { TILE('#', BLOCK_WOOL), TILE('X', BLOCK_PLANKS) });

    addShapedRecipe(ItemInstance(BLOCK_ENCHANTMENT_TABLE, 1, 0),
                    " B ",
                    "D#D",
                    "###", { TILE('#', BLOCK_OBSIDIAN), ITEM('B', ITEM_BOOK), ITEM('D', ITEM_DIAMOND) });
    addShapedRecipe(ItemInstance(BLOCK_ANVIL, 1, 0),
                    "III",
                    " i ",
                    "iii", { TILE('I', BLOCK_IRON_BLOCK), ITEM('i', ITEM_IRON_INGOT) });

    addShapedRecipe(ItemInstance(BLOCK_IRON_BARS, 16, 0),
                    "###",
                    "###", { ITEM('#', ITEM_IRON_INGOT) });
}
