#include "world/item/item.h"
#include "world/item/tile_item.h"
#include "world/item/bucket_item.h"
#include "world/item/simple_item.h"
#include "world/item/ender_eye_item.h"
#include "world/item/digger_item.h"
#include "world/item/weapon_item.h"
#include "world/item/hoe_item.h"
#include "world/item/food_item.h"
#include "world/item/armor_item.h"
#include "world/item/seed_item.h"
#include "world/item/hanging_entity_item.h"
#include "world/item/skull_item.h"
#include "world/item/sign_item.h"
#include "world/item/dye_powder_item.h"
#include "world/item/bow_item.h"
#include "world/item/fishing_rod_item.h"
#include "world/item/spawn_egg_item.h"
#include "world/item/shears_item.h"
#include "world/item/clock_item.h"
#include "world/item/compass_item.h"
#include "world/item/map_item.h"
#include "world/item/minecart_item.h"
#include "world/item/boat_item.h"
#include "world/entity/minecart.h"
#include "world/item/saddle_item.h"
#include "world/item/record_item.h"
#include "world/item/potion_item.h"
#include "world/item/alchemy/potion_brewing.h"
#include "world/item/enchantment/enchantment.h"
#include "world/item/book_item.h"
#include "world/item/enchanted_book_item.h"
#include "world/item/fireworks_item.h"
#include "world/entity/entity_types.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"

Item* Item::items[4096];

void WeaponItem::use(ItemInstance* item, Player* player, World*) {
    player->startUsingItem(*item, getMaxUseDuration());
}

void WeaponItem::hurtEnemy(ItemInstance*, Mob*, Player* attacker) {
    attacker->inventory->hurtSelected(1);
}
bool WeaponItem::mineBlock(ItemInstance*, World*, int, int, int, int, Player* player) {
    player->inventory->hurtSelected(2);
    return true;
}
void DiggerItem::hurtEnemy(ItemInstance*, Mob*, Player* attacker) {
    attacker->inventory->hurtSelected(2);
}
bool DiggerItem::mineBlock(ItemInstance*, World*, int, int, int, int, Player* player) {
    player->inventory->hurtSelected(1);
    return true;
}
bool ShearsItem::mineBlock(ItemInstance* item, World* world, int blockId,
                           int x, int y, int z, Player* player) {

    if (blockId != BLOCK_LEAVES && blockId != BLOCK_COBWEB && blockId != BLOCK_TALLGRASS &&
        blockId != BLOCK_VINE && blockId != BLOCK_TRIPWIRE)
        return Item::mineBlock(item, world, blockId, x, y, z, player);
    player->inventory->hurtSelected(1);
    return true;
}

extern const unsigned short g_itemUseDescriptionIds[256];

Item::Item(short id) : id(id), maxStackSize(64), maxDamage(0),
                       useDescriptionId(id >= 256 && id < 512 ? g_itemUseDescriptionIds[id - 256] : 0) {
    items[id] = this;
}

const Item::Tier Item::Tier::WOOD   (0, 59,   2, 0, 15);
const Item::Tier Item::Tier::STONE  (1, 131,  4, 1, 5);
const Item::Tier Item::Tier::IRON   (2, 250,  6, 2, 14);
const Item::Tier Item::Tier::EMERALD(3, 1561, 8, 3, 10);
const Item::Tier Item::Tier::GOLD   (0, 32,  12, 0, 22);

bool Item::isFoil(const ItemInstance* item) const { return item && item->isEnchanted(); }
int Item::Tier::getTierItemId() const {
    if (this == &WOOD)  return BLOCK_PLANKS;
    if (this == &STONE) return BLOCK_COBBLESTONE;
    if (this == &GOLD)  return ITEM_GOLD_INGOT;
    if (this == &IRON)  return ITEM_IRON_INGOT;
    if (this == &EMERALD) return ITEM_DIAMOND;
    return -1;
}

int  Item::getRarityColor(const ItemInstance& item) const { return item.isEnchanted() ? RARITY_RARE : RARITY_COMMON; }

static inline int ic(int col, int row) { return col + row * 16; }

void Item::initItems() {
    for (int i = 0; i < 4096; i++) items[i] = nullptr;
    Enchantment::staticCtor();

    for (int i = 1; i < 256; i++) new TileItem(i);

    new ShovelItem (ITEM_SHOVEL_IRON,     Tier::IRON,    ic(2, 5));
    new PickaxeItem(ITEM_PICKAXE_IRON,    Tier::IRON,    ic(2, 6));
    new HatchetItem(ITEM_HATCHET_IRON,    Tier::IRON,    ic(2, 7));
    new WeaponItem (ITEM_SWORD_IRON,      Tier::IRON,    ic(2, 4));
    new ShovelItem (ITEM_SHOVEL_WOOD,     Tier::WOOD,    ic(0, 5));
    new PickaxeItem(ITEM_PICKAXE_WOOD,    Tier::WOOD,    ic(0, 6));
    new HatchetItem(ITEM_HATCHET_WOOD,    Tier::WOOD,    ic(0, 7));
    new WeaponItem (ITEM_SWORD_WOOD,      Tier::WOOD,    ic(0, 4));
    new ShovelItem (ITEM_SHOVEL_STONE,    Tier::STONE,   ic(1, 5));
    new PickaxeItem(ITEM_PICKAXE_STONE,   Tier::STONE,   ic(1, 6));
    new HatchetItem(ITEM_HATCHET_STONE,   Tier::STONE,   ic(1, 7));
    new WeaponItem (ITEM_SWORD_STONE,     Tier::STONE,   ic(1, 4));
    new ShovelItem (ITEM_SHOVEL_DIAMOND,  Tier::EMERALD, ic(3, 5));
    new PickaxeItem(ITEM_PICKAXE_DIAMOND, Tier::EMERALD, ic(3, 6));
    new HatchetItem(ITEM_HATCHET_DIAMOND, Tier::EMERALD, ic(3, 7));
    new WeaponItem (ITEM_SWORD_DIAMOND,   Tier::EMERALD, ic(3, 4));
    new ShovelItem (ITEM_SHOVEL_GOLD,     Tier::GOLD,    ic(4, 5));
    new PickaxeItem(ITEM_PICKAXE_GOLD,    Tier::GOLD,    ic(4, 6));
    new HatchetItem(ITEM_HATCHET_GOLD,    Tier::GOLD,    ic(4, 7));
    new WeaponItem (ITEM_SWORD_GOLD,      Tier::GOLD,    ic(4, 4));
    new HoeItem(ITEM_HOE_WOOD,    Tier::WOOD,    ic(0, 8));
    new HoeItem(ITEM_HOE_STONE,   Tier::STONE,   ic(1, 8));
    new HoeItem(ITEM_HOE_IRON,    Tier::IRON,    ic(2, 8));
    new HoeItem(ITEM_HOE_DIAMOND, Tier::EMERALD, ic(3, 8));
    new HoeItem(ITEM_HOE_GOLD,    Tier::GOLD,    ic(4, 8));

    new ArmorItem(ITEM_HELMET_CLOTH,     ArmorItem::CLOTH,   ArmorItem::SLOT_HEAD,  ic(0, 0));
    new ArmorItem(ITEM_CHESTPLATE_CLOTH, ArmorItem::CLOTH,   ArmorItem::SLOT_TORSO, ic(0, 1));
    new ArmorItem(ITEM_LEGGINGS_CLOTH,   ArmorItem::CLOTH,   ArmorItem::SLOT_LEGS,  ic(0, 2));
    new ArmorItem(ITEM_BOOTS_CLOTH,      ArmorItem::CLOTH,   ArmorItem::SLOT_FEET,  ic(0, 3));
    new ArmorItem(ITEM_HELMET_CHAIN,     ArmorItem::CHAIN,   ArmorItem::SLOT_HEAD,  ic(1, 0));
    new ArmorItem(ITEM_CHESTPLATE_CHAIN, ArmorItem::CHAIN,   ArmorItem::SLOT_TORSO, ic(1, 1));
    new ArmorItem(ITEM_LEGGINGS_CHAIN,   ArmorItem::CHAIN,   ArmorItem::SLOT_LEGS,  ic(1, 2));
    new ArmorItem(ITEM_BOOTS_CHAIN,      ArmorItem::CHAIN,   ArmorItem::SLOT_FEET,  ic(1, 3));
    new ArmorItem(ITEM_HELMET_IRON,      ArmorItem::IRON,    ArmorItem::SLOT_HEAD,  ic(2, 0));
    new ArmorItem(ITEM_CHESTPLATE_IRON,  ArmorItem::IRON,    ArmorItem::SLOT_TORSO, ic(2, 1));
    new ArmorItem(ITEM_LEGGINGS_IRON,    ArmorItem::IRON,    ArmorItem::SLOT_LEGS,  ic(2, 2));
    new ArmorItem(ITEM_BOOTS_IRON,       ArmorItem::IRON,    ArmorItem::SLOT_FEET,  ic(2, 3));
    new ArmorItem(ITEM_HELMET_DIAMOND,   ArmorItem::DIAMOND, ArmorItem::SLOT_HEAD,  ic(3, 0));
    new ArmorItem(ITEM_CHESTPLATE_DIAMOND,ArmorItem::DIAMOND,ArmorItem::SLOT_TORSO, ic(3, 1));
    new ArmorItem(ITEM_LEGGINGS_DIAMOND, ArmorItem::DIAMOND, ArmorItem::SLOT_LEGS,  ic(3, 2));
    new ArmorItem(ITEM_BOOTS_DIAMOND,    ArmorItem::DIAMOND, ArmorItem::SLOT_FEET,  ic(3, 3));
    new ArmorItem(ITEM_HELMET_GOLD,      ArmorItem::GOLD,    ArmorItem::SLOT_HEAD,  ic(4, 0));
    new ArmorItem(ITEM_CHESTPLATE_GOLD,  ArmorItem::GOLD,    ArmorItem::SLOT_TORSO, ic(4, 1));
    new ArmorItem(ITEM_LEGGINGS_GOLD,    ArmorItem::GOLD,    ArmorItem::SLOT_LEGS,  ic(4, 2));
    new ArmorItem(ITEM_BOOTS_GOLD,       ArmorItem::GOLD,    ArmorItem::SLOT_FEET,  ic(4, 3));

    new FoodItem(ITEM_APPLE,           4, false, ic(10, 0), .3f);
    new FoodItem(ITEM_BREAD,           5, false, ic(9,  2), .6f);
    new BowlFoodItem(ITEM_MUSHROOM_STEW, 6,       ic(8,  4));
    new FoodItem(ITEM_PORKCHOP_RAW,    3, true,  ic(7,  5), .3f);
    new FoodItem(ITEM_PORKCHOP_COOKED, 8, true,  ic(8,  5), .8f);

    new FoodItem(ITEM_FISH_RAW,        2, false, ic(9,  5), .3f);
    new FoodItem(ITEM_FISH_COOKED,     5, false, ic(10, 5), .6f);
    new FoodItem(ITEM_MELON,           2, false, ic(13, 6), .3f);
    new FoodItem(ITEM_BEEF_RAW,        3, true,  ic(9,  6), .3f);
    new FoodItem(ITEM_BEEF_COOKED,     8, true,  ic(10, 6), .8f);
    (new FoodItem(ITEM_CHICKEN_RAW,    2, true,  ic(9,  7), .3f))->setEatEffect(MobEffect::HUNGER, 30, 0, .3f);
    new FoodItem(ITEM_CHICKEN_COOKED,  6, true,  ic(10, 7), .6f);

    new SeedFoodItem(ITEM_CARROT,      4, .6f, BLOCK_CARROTS,  ic(8, 7));
    new SeedFoodItem(ITEM_POTATO,      1, .3f, BLOCK_POTATOES, ic(7, 7));
    new FoodItem(ITEM_POTATO_BAKED,    6, false, ic(6, 7), .6f);

    (new FoodItem(ITEM_POTATO_POISONOUS, 2, false, ic(6, 8), .3f))->setEatEffect(MobEffect::POISON, 5, 0, .6f);
    new FoodItem(ITEM_PUMPKIN_PIE,     8, false, ic(8, 9), .3f);

    (new GoldenAppleItem(ITEM_GOLDEN_APPLE, 4, 1.2f, ic(11, 0)))->setCanAlwaysEat()
        ->setEatEffect(MobEffect::REGENERATION, 5, 0, 1.0f);
    new FoodItem(ITEM_COOKIE,          2, false, ic(12, 5), .1f);
    (new FoodItem(ITEM_ROTTEN_FLESH,   4, true,  ic(11, 5), .1f))->setEatEffect(MobEffect::HUNGER, 30, 0, .8f);
    new FoodItem(ITEM_BEETROOT,        1, false, ic(1, 12), .6f);

    new BowlFoodItem(ITEM_BEETROOT_SOUP, 8,   ic(3, 12));

    new SimpleItem(ITEM_ARROW,          ic(5, 2));
    new SimpleItem(ITEM_COAL,           ic(7, 0));
    new SimpleItem(ITEM_DIAMOND,        ic(7, 3));
    new SimpleItem(ITEM_EMERALD,        ic(10, 11));
    new SimpleItem(ITEM_IRON_INGOT,     ic(7, 1));
    new SimpleItem(ITEM_GOLD_INGOT,     ic(7, 2));
    new SimpleItem(ITEM_STICK,          ic(5, 3), 64, 0, true);
    new SimpleItem(ITEM_BOWL,           ic(7, 4));
    new TileItem(ITEM_STRING, BLOCK_TRIPWIRE, ic(8, 0));
    new SimpleItem(ITEM_FEATHER,        ic(8, 1));
    new SimpleItem(ITEM_GUNPOWDER,      ic(8, 2));
    new SimpleItem(ITEM_WHEAT,          ic(9, 1));
    new SimpleItem(ITEM_FLINT,          ic(6, 0));
    new SimpleItem(ITEM_LEATHER,        ic(7, 6));
    new SimpleItem(ITEM_BRICK,          ic(6, 1));
    new SimpleItem(ITEM_CLAY,           ic(9, 3));
    new WaterLilyItem(BLOCK_WATERLILY);
    new SlabItem(BLOCK_SLAB, BLOCK_DOUBLE_SLAB);
    new SlabItem(BLOCK_WOOD_SLAB, BLOCK_WOOD_SLAB_DOUBLE);
    new TileItem(ITEM_REEDS, BLOCK_REEDS, ic(11, 1));
    new SimpleItem(ITEM_PAPER,          ic(10, 3));
    new BookItem(ITEM_BOOK,             ic(11, 3));
    new SimpleItem(ITEM_SLIMEBALL,      ic(14, 1));

    new MinecartItem(ITEM_MINECART, Minecart::RIDEABLE);

    new SaddleItem(ITEM_SADDLE);

    new BoatItem(ITEM_BOAT);
    new MinecartItem(ITEM_MINECART_CHEST, Minecart::CHEST);
    new MinecartItem(ITEM_MINECART_FURNACE, Minecart::FURNACE);
    new MinecartItem(ITEM_MINECART_TNT, Minecart::TNT);
    new MinecartItem(ITEM_MINECART_HOPPER, Minecart::HOPPER);

    new CompassItem(ITEM_COMPASS);
    new ClockItem(ITEM_CLOCK);

    new MapItem(ITEM_MAP);
    new SimpleItem(ITEM_GLOWSTONE_DUST, ic(9, 4));

    new TileItem(ITEM_REDSTONE, BLOCK_REDSTONE_WIRE, ic(8, 3));

    new TileItem(ITEM_REPEATER, BLOCK_REPEATER_OFF, ic(6, 5));
    new TileItem(ITEM_COMPARATOR, BLOCK_COMPARATOR, ic(5, 9));
    new SimpleItem(ITEM_BONE,           ic(12, 1), 64, 0, true);
    new BucketItem(ITEM_BUCKET);
    new SimpleItem(ITEM_SUGAR,          ic(13, 0));

    (new TileItem(ITEM_CAKE, BLOCK_CAKE, ic(13, 1)))->maxStackSize = 1;

    new TileItem(ITEM_FLOWER_POT, BLOCK_FLOWER_POT, ic(13, 11));
    new SimpleItem(ITEM_NETHER_BRICK,   ic(5, 9));
    new SimpleItem(ITEM_NETHER_QUARTZ,  ic(5, 10));

    new SimpleItem(ITEM_BLAZE_ROD,      ic(12, 6), 64, 0, true);
    new SimpleItem(ITEM_GHAST_TEAR,     ic(11, 7));
    new SimpleItem(ITEM_GOLD_NUGGET,    ic(12, 7));
    new SimpleItem(ITEM_SPECKLED_MELON, ic(9, 8));
    new SimpleItem(ITEM_BLAZE_POWDER,   ic(13, 9));
    new SimpleItem(ITEM_MAGMA_CREAM,    ic(13, 10));

    new EnderEyeItem(ITEM_EYE_OF_ENDER, ic(11, 9));

    new FlintAndSteelItem(ITEM_FLINT_AND_STEEL, ic(5, 0));
    new FireChargeItem(ITEM_FIRE_CHARGE, ic(14, 2));
    new ShearsItem(ITEM_SHEARS,          ic(13, 5));
    new SimpleItem(ITEM_EGG,             ic(12, 0), 16);
    new SimpleItem(ITEM_SNOWBALL,        ic(14, 0), 16);

    new SimpleItem(ITEM_ENDER_PEARL,     ic(11, 6), 16);
    new SimpleItem(ITEM_EXP_BOTTLE,      ic(11, 10));
    new EnchantedBookItem(ITEM_ENCHANTED_BOOK, ic(15, 12));

    new WrittenBookItem(ITEM_WRITABLE_BOOK, ic(11, 11));
    new WrittenBookItem(ITEM_WRITTEN_BOOK, ic(12, 11));
    new NetherStarItem(ITEM_NETHER_STAR, ic(9, 11));
    new FireworksItem(ITEM_FIREWORKS, ic(9, 12));
    new SimpleItem(ITEM_FIREWORKS_CHARGE, ic(10, 12));
    new DoorItem(ITEM_DOOR_WOOD_ITEM, BLOCK_DOOR_WOOD, ic(11, 2));
    new DoorItem(ITEM_DOOR_IRON_ITEM, BLOCK_DOOR_IRON, ic(12, 2));
    new BedItem (ITEM_BED_ITEM,       BLOCK_BED,       ic(13, 2));
    new SimpleItem(ITEM_CAMERA,          ic(0, 14), 1);

    new SeedItem(ITEM_SEEDS_WHEAT, BLOCK_WHEAT, ic(9, 0));
    new SeedItem(ITEM_SEEDS_MELON, BLOCK_MELON_STEM, ic(14, 3));

    new SeedItem(ITEM_SEEDS_PUMPKIN,   BLOCK_PUMPKIN_STEM, ic(13, 3));

    new SeedItem(ITEM_NETHER_WART,     BLOCK_NETHER_WART,  ic(13, 7), BLOCK_SOUL_SAND);
    new SeedItem(ITEM_SEEDS_BEETROOT,  BLOCK_BEETROOT,     ic(2, 12));
    new HangingEntityItem(ITEM_PAINTING, EntityTypes::IdPainting, ic(10, 1));

    new HangingEntityItem(ITEM_ITEM_FRAME, EntityTypes::IdItemFrame, ic(14, 12));

    new SkullItem(ITEM_SKULL);
    new SignItem(ITEM_SIGN, ic(10, 2));
    new DyePowderItem(ITEM_DYE_POWDER);
    new BowItem(ITEM_BOW);

    new FishingRodItem(ITEM_FISHING_ROD);
    new CarrotOnAStickItem(ITEM_CARROT_ON_A_STICK);
    new SpawnEggItem();

    for (int id = ITEM_RECORD_13; id <= ITEM_RECORD_WHERE_ARE_WE_NOW; id++) new RecordItem((short)id);

    new PotionItem(ITEM_POTION);
    new BottleItem(ITEM_GLASS_BOTTLE);

    (new FoodItem(ITEM_SPIDER_EYE, 2, false, ic(11, 8), .8f))->setEatEffect(MobEffect::POISON, 5, 0, 1.0f);
    new SimpleItem(ITEM_FERMENTED_SPIDER_EYE, ic(10, 8));

    new TileItem(ITEM_BREWING_STAND, BLOCK_BREWING_STAND, ic(12, 10));
    new TileItem(ITEM_CAULDRON, BLOCK_CAULDRON, ic(12, 9));

    new FoodItem(ITEM_GOLDEN_CARROT, 6, false, ic(6, 9), 1.2f);

    items[ITEM_GUNPOWDER]->setPotionBrewingFormula(PotionBrewing::MOD_GUNPOWDER);
    items[ITEM_REDSTONE]->setPotionBrewingFormula(PotionBrewing::MOD_REDSTONE);
    items[ITEM_GLOWSTONE_DUST]->setPotionBrewingFormula(PotionBrewing::MOD_GLOWSTONE);
    items[ITEM_SUGAR]->setPotionBrewingFormula(PotionBrewing::MOD_SUGAR);
    items[ITEM_GHAST_TEAR]->setPotionBrewingFormula(PotionBrewing::MOD_GHASTTEARS);
    items[ITEM_NETHER_WART]->setPotionBrewingFormula(PotionBrewing::MOD_NETHERWART);
    items[ITEM_SPIDER_EYE]->setPotionBrewingFormula(PotionBrewing::MOD_SPIDEREYE);
    items[ITEM_FERMENTED_SPIDER_EYE]->setPotionBrewingFormula(PotionBrewing::MOD_FERMENTEDEYE);
    items[ITEM_BLAZE_POWDER]->setPotionBrewingFormula(PotionBrewing::MOD_BLAZEPOWDER);
    items[ITEM_MAGMA_CREAM]->setPotionBrewingFormula(PotionBrewing::MOD_MAGMACREAM);
    items[ITEM_SPECKLED_MELON]->setPotionBrewingFormula(PotionBrewing::MOD_SPECKLEDMELON);
    items[ITEM_GOLDEN_CARROT]->setPotionBrewingFormula(PotionBrewing::MOD_GOLDENCARROT);

    static const short stacked[] = {
        BLOCK_WOOL, BLOCK_CARPET, BLOCK_LOG, BLOCK_PLANKS, BLOCK_MONSTER_EGG, BLOCK_STONE_BRICKS,
        BLOCK_SANDSTONE, BLOCK_QUARTZ_BLOCK, BLOCK_SLAB, BLOCK_DOUBLE_SLAB, BLOCK_WOOD_SLAB,
        BLOCK_WOOD_SLAB_DOUBLE, BLOCK_SAPLING, BLOCK_LEAVES, BLOCK_VINE, BLOCK_TALLGRASS,
        BLOCK_COBBLE_WALL, BLOCK_ANVIL,
        ITEM_COAL, ITEM_DYE_POWDER, ITEM_GOLDEN_APPLE, ITEM_POTION, ITEM_SPAWN_EGG, ITEM_SKULL,
    };
    for (unsigned i = 0; i < sizeof(stacked) / sizeof(stacked[0]); i++)
        if (items[stacked[i]]) items[stacked[i]]->stackedByData = true;
}
