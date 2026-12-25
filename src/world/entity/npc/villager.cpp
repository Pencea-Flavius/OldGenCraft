
#include "world/entity/npc/villager.h"
#include "world/entity/ai/village/villages.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/avoid_player_goal.h"
#include "world/entity/ai/goals/trade_with_player_goal.h"
#include "world/entity/ai/goals/look_at_trading_player_goal.h"
#include "world/entity/ai/goals/move_indoors_goal.h"
#include "world/entity/ai/goals/restrict_open_door_goal.h"
#include "world/entity/ai/goals/open_door_goal.h"
#include "world/entity/ai/goals/move_towards_restriction_goal.h"
#include "world/entity/ai/goals/make_love_goal.h"
#include "world/entity/ai/goals/take_flower_goal.h"
#include "world/entity/ai/goals/play_goal.h"
#include "world/entity/ai/goals/interact_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob_factory.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/player.h"
#include "world/item/enchanted_book_item.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/effect/mob_effect.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/trading/merchant_recipe.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "client/gui/strings.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include <cstdlib>

Villager::Villager(Level* level, int profession) : AgableMob(level), profession(profession) {
    entityRendererId = ER_VILLAGER_RENDERER;
    health = getMaxHealth();
    setSize(.6f, 1.8f);
    runSpeed = 0.5f;

    getNavigation()->setCanOpenDoors(true);
    getNavigation()->setAvoidWater(true);

    goalSelector.addGoal(0, new FloatGoal(this));
    goalSelector.addGoal(1, new AvoidPlayerGoal(this, EntityTypes::IdZombie, 8, 0.3f, 0.35f));
    goalSelector.addGoal(1, new TradeWithPlayerGoal(this));
    goalSelector.addGoal(1, new LookAtTradingPlayerGoal(this));
    goalSelector.addGoal(2, new MoveIndoorsGoal(this));
    goalSelector.addGoal(3, new RestrictOpenDoorGoal(this));
    goalSelector.addGoal(4, new OpenDoorGoal(this, true));
    goalSelector.addGoal(5, new MoveTowardsRestrictionGoal(this, 0.3f));
    goalSelector.addGoal(6, new MakeLoveGoal(this));
    goalSelector.addGoal(7, new TakeFlowerGoal(this));
    goalSelector.addGoal(8, new PlayGoal(this, 0.32f));
    goalSelector.addGoal(9, new InteractGoal(this, EntityTypes::IdLocalPlayer, 3, 1.f));
    goalSelector.addGoal(9, new InteractGoal(this, EntityTypes::IdVillager, 5, 0.02f));
    goalSelector.addGoal(9, new RandomStrollGoal(this, 0.3f));
    goalSelector.addGoal(10, new LookAtPlayerGoal(this, (int)Level::ANY_MOB, 8));
}

Villager::~Villager() { delete offers; }

int Villager::getEntityTypeId() const { return EntityTypes::IdVillager; }

Player* Villager::getTradingPlayer() const {
    Entity* e = tradingPlayerId ? level->getEntity(tradingPlayerId) : 0;
    return (e && e->isAlive()) ? (Player*)e : 0;
}

void Villager::setTradingPlayer(Player* player) { tradingPlayerId = player ? player->entityId : 0; }

void Villager::serverAiMobStep() {
    if (--villageUpdateInterval <= 0) {
        Villages* villages = level->getVillages();
        villages->queryUpdateAround(Mth::floor(x), Mth::floor(y), Mth::floor(z));
        villageUpdateInterval = 70 + sharedRandom.nextInt(50);

        std::shared_ptr<Village> _village = villages->getClosestVillage(Mth::floor(x), Mth::floor(y), Mth::floor(z), Villages::MaxDoorDist);
        village = _village;
        if (!_village) clearRestriction();
        else {
            const VillagePos& center = _village->getCenter();
            restrictTo(center.x, center.y, center.z, (int)((float)_village->getRadius() * 0.6f));
            if (rewardPlayersOnFirstVillage) {
                rewardPlayersOnFirstVillage = false;
                _village->rewardAllPlayers(5);
            }
        }
    }

    if (!isTrading() && updateMerchantTimer > 0) {
        updateMerchantTimer--;
        if (updateMerchantTimer <= 0) {
            if (addRecipeOnUpdate) {

                if (offers->size() > 0) {
                    for (std::vector<MerchantRecipe*>::iterator it = offers->begin(); it != offers->end(); ++it) {
                        MerchantRecipe* recipe = *it;
                        if (recipe->isDeprecated())
                            recipe->increaseMaxUses(sharedRandom.nextInt(6) + sharedRandom.nextInt(6) + 2);
                    }
                }
                addOffers(1);
                addRecipeOnUpdate = false;

                std::shared_ptr<Village> v = village.lock();
                if (v && !lastPlayerTradeName.empty()) {
                    addParticlesAroundSelf(PARTICLE_HAPPY);
                    v->modifyStanding(lastPlayerTradeName, 1);
                }
            }
            addEffect(MobEffectInstance(MobEffect::REGENERATION, 20 * 10, 0));
        }
    }

    AgableMob::serverAiMobStep();
}

bool Villager::playerInteract() {
    Player* player = (Player*)level->player;
    if (!player) return false;
    ItemInstance* item = player->inventory->getSelected();
    bool holdingSpawnEgg = item && !item->isNull() && item->id == ITEM_SPAWN_EGG;

    if (!holdingSpawnEgg && isAlive() && !isTrading() && !isBaby()) {
        if (!level->isClientSide) {

            setTradingPlayer(player);
            guiOpenTrading(this);
        }
        return true;
    }
    return AgableMob::playerInteract();
}

void Villager::addAdditonalSaveData(CompoundTag* tag) {
    AgableMob::addAdditonalSaveData(tag);
    tag->putInt("Profession", getProfession());
    tag->putInt("Riches", riches);
    if (offers) tag->putCompound("Offers", offers->createTag());
}

void Villager::readAdditionalSaveData(CompoundTag* tag) {
    AgableMob::readAdditionalSaveData(tag);
    setProfession(tag->getInt("Profession"));
    riches = tag->getInt("Riches");
    if (tag->contains("Offers")) {
        CompoundTag* compound = tag->getCompound("Offers");
        delete offers;
        offers = compound ? new MerchantRecipeList(compound) : 0;
    }
}

void Villager::setLastHurtByMob(Mob* mob) {
    AgableMob::setLastHurtByMob(mob);
    std::shared_ptr<Village> _village = village.lock();
    if (_village && mob) {
        _village->addAggressor(mob);
        if (mob->getEntityTypeId() == EntityTypes::IdLocalPlayer) {
            int amount = -1;
            if (isBaby()) amount = -3;
            _village->modifyStanding(((Player*)mob)->getName(), amount);
            if (isAlive()) addParticlesAroundSelf(PARTICLE_ANGRY);
        }
    }
}

void Villager::die(const DamageSource& source) {
    std::shared_ptr<Village> _village = village.lock();
    if (_village) {
        Entity* sourceEntity = source.getEntity();
        if (sourceEntity) {
            if (sourceEntity->getEntityTypeId() == EntityTypes::IdLocalPlayer) {
                _village->modifyStanding(((Player*)sourceEntity)->getName(), -2);
            } else if (sourceEntity->getCreatureBaseType() == EntityTypes::BaseEnemy) {
                _village->resetNoBreedTimer();
            }
        } else {

            if (level->getNearestPlayer(this, 16.0f)) _village->resetNoBreedTimer();
        }
    }
    AgableMob::die(source);
}

void Villager::thunderHit() {
    if (removed || !Entity::hasFreeSlot()) return;
    Mob* witch = MobFactory::createMob(EntityTypes::IdWitch, level);
    if (!witch) return;
    witch->moveTo(x, y, z, yRot, xRot);
    level->addEntity(witch);
    remove();
}

void Villager::notifyTrade(MerchantRecipe* activeRecipe) {
    activeRecipe->increaseUses();
    ambientSoundTime = -getAmbientSoundInterval();
    level->playSound(this, "mob.villager.yes", getSoundVolume(), getVoicePitch());

    if (activeRecipe->isSame(offers->at(offers->size() - 1))) {
        updateMerchantTimer = 20 * 2;
        addRecipeOnUpdate = true;
        Player* p = getTradingPlayer();
        lastPlayerTradeName = p ? p->getName() : "";
    }

    if (activeRecipe->getBuyAItem().id == ITEM_EMERALD) riches += activeRecipe->getBuyAItem().count;
}

void Villager::notifyTradeUpdated(const ItemInstance* item) {
    if (!level->isClientSide && (ambientSoundTime > (-getAmbientSoundInterval() + 20))) {
        ambientSoundTime = -getAmbientSoundInterval();
        level->playSound(this, item ? "mob.villager.yes" : "mob.villager.no", getSoundVolume(), getVoicePitch());
    }
}

MerchantRecipeList* Villager::getOffers(Player* ) {
    if (!offers) addOffers(1);
    return offers;
}

float Villager::getRecipeChance(float baseChance) const {
    float newChance = baseChance + baseRecipeChanceMod;
    if (newChance > .9f) return .9f - (newChance - .9f);
    return newChance;
}

void Villager::addOffers(int addCount) {
    Random* random = &sharedRandom;
    MerchantRecipeList* newOffers = new MerchantRecipeList();
    switch (getProfession()) {
    case PROFESSION_FARMER:
        addItemForTradeIn(newOffers, ITEM_WHEAT, random, getRecipeChance(.9f));
        addItemForTradeIn(newOffers, BLOCK_WOOL, random, getRecipeChance(.5f));
        addItemForTradeIn(newOffers, ITEM_CHICKEN_RAW, random, getRecipeChance(.5f));
        addItemForTradeIn(newOffers, ITEM_FISH_COOKED, random, getRecipeChance(.4f));
        addItemForPurchase(newOffers, ITEM_BREAD, random, getRecipeChance(.9f));
        addItemForPurchase(newOffers, ITEM_MELON, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_APPLE, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_COOKIE, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_SHEARS, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_FLINT_AND_STEEL, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_CHICKEN_COOKED, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_ARROW, random, getRecipeChance(.5f));
        if (random->nextFloat() < .5f)
            newOffers->push_back(new MerchantRecipe(ItemInstance(BLOCK_GRAVEL, 10, 0), ItemInstance(ITEM_EMERALD, 1, 0),
                                                    ItemInstance(ITEM_FLINT, (short)(2 + random->nextInt(2)), 0)));
        break;
    case PROFESSION_BUTCHER:
        addItemForTradeIn(newOffers, ITEM_COAL, random, getRecipeChance(.7f));
        addItemForTradeIn(newOffers, ITEM_PORKCHOP_RAW, random, getRecipeChance(.5f));
        addItemForTradeIn(newOffers, ITEM_BEEF_RAW, random, getRecipeChance(.5f));
        addItemForPurchase(newOffers, ITEM_SADDLE, random, getRecipeChance(.1f));
        addItemForPurchase(newOffers, ITEM_CHESTPLATE_CLOTH, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_BOOTS_CLOTH, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_HELMET_CLOTH, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_LEGGINGS_CLOTH, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_PORKCHOP_COOKED, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_BEEF_COOKED, random, getRecipeChance(.3f));
        break;
    case PROFESSION_SMITH:
        addItemForTradeIn(newOffers, ITEM_COAL, random, getRecipeChance(.7f));
        addItemForTradeIn(newOffers, ITEM_IRON_INGOT, random, getRecipeChance(.5f));
        addItemForTradeIn(newOffers, ITEM_GOLD_INGOT, random, getRecipeChance(.5f));
        addItemForTradeIn(newOffers, ITEM_DIAMOND, random, getRecipeChance(.5f));

        addItemForPurchase(newOffers, ITEM_SWORD_IRON, random, getRecipeChance(.5f));
        addItemForPurchase(newOffers, ITEM_SWORD_DIAMOND, random, getRecipeChance(.5f));
        addItemForPurchase(newOffers, ITEM_HATCHET_IRON, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_HATCHET_DIAMOND, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_PICKAXE_IRON, random, getRecipeChance(.5f));
        addItemForPurchase(newOffers, ITEM_PICKAXE_DIAMOND, random, getRecipeChance(.5f));
        addItemForPurchase(newOffers, ITEM_SHOVEL_IRON, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_SHOVEL_DIAMOND, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_HOE_IRON, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_HOE_DIAMOND, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_BOOTS_IRON, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_BOOTS_DIAMOND, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_HELMET_IRON, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_HELMET_DIAMOND, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_CHESTPLATE_IRON, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_CHESTPLATE_DIAMOND, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_LEGGINGS_IRON, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_LEGGINGS_DIAMOND, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_BOOTS_CHAIN, random, getRecipeChance(.1f));
        addItemForPurchase(newOffers, ITEM_HELMET_CHAIN, random, getRecipeChance(.1f));
        addItemForPurchase(newOffers, ITEM_CHESTPLATE_CHAIN, random, getRecipeChance(.1f));
        addItemForPurchase(newOffers, ITEM_LEGGINGS_CHAIN, random, getRecipeChance(.1f));
        break;
    case PROFESSION_LIBRARIAN:
        addItemForTradeIn(newOffers, ITEM_PAPER, random, getRecipeChance(.8f));
        addItemForTradeIn(newOffers, ITEM_BOOK, random, getRecipeChance(.8f));
        addItemForTradeIn(newOffers, ITEM_WRITTEN_BOOK, random, getRecipeChance(0.3f));
        addItemForPurchase(newOffers, BLOCK_BOOKSHELF, random, getRecipeChance(.8f));
        addItemForPurchase(newOffers, BLOCK_GLASS, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_COMPASS, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_CLOCK, random, getRecipeChance(.2f));

        if (random->nextFloat() < getRecipeChance(0.07f)) {
            Enchantment* enchantment = Enchantment::validEnchantments[random->nextInt(Enchantment::validEnchantmentCount)];
            int lo = enchantment->getMinLevel(), hi = enchantment->getMaxLevel();
            int level = lo >= hi ? lo : random->nextInt(hi - lo + 1) + lo;
            ItemInstance book = EnchantedBookItem::createForEnchantment(EnchantmentInstance(enchantment, level));
            int cost = 2 + random->nextInt(5 + (level * 10)) + 3 * level;
            newOffers->push_back(new MerchantRecipe(ItemInstance(ITEM_BOOK, 1, 0),
                                                    ItemInstance(ITEM_EMERALD, (short)cost, 0), book));
        }
        break;
    case PROFESSION_PRIEST:
        addItemForPurchase(newOffers, ITEM_EYE_OF_ENDER, random, getRecipeChance(.3f));
        addItemForPurchase(newOffers, ITEM_EXP_BOTTLE, random, getRecipeChance(.2f));
        addItemForPurchase(newOffers, ITEM_REDSTONE, random, getRecipeChance(.4f));
        addItemForPurchase(newOffers, BLOCK_GLOWSTONE, random, getRecipeChance(.3f));
        {
            static const int enchantItems[] = {
                ITEM_SWORD_IRON, ITEM_SWORD_DIAMOND, ITEM_CHESTPLATE_IRON, ITEM_CHESTPLATE_DIAMOND,
                ITEM_HATCHET_IRON, ITEM_HATCHET_DIAMOND, ITEM_PICKAXE_IRON, ITEM_PICKAXE_DIAMOND
            };
            for (unsigned int i = 0; i < 8; ++i) {
                int id = enchantItems[i];
                if (random->nextFloat() < getRecipeChance(.05f)) {
                    ItemInstance emeralds(ITEM_EMERALD, (short)(2 + random->nextInt(3)), 0);
                    ItemInstance result((short)id, 1, 0);
                    EnchantmentHelper::enchantItem(*random, result, 5 + random->nextInt(15));
                    newOffers->push_back(new MerchantRecipe(ItemInstance((short)id, 1, 0), emeralds, result));
                }
            }
        }
        break;
    }

    if (newOffers->empty()) addItemForTradeIn(newOffers, ITEM_GOLD_INGOT, random, 1.0f);

    for (size_t i = 1; i < newOffers->size(); i++) {
        size_t j = (size_t)rand() % (i + 1);
        MerchantRecipe* t = newOffers->at(i);
        *(newOffers->begin() + i) = newOffers->at(j);
        *(newOffers->begin() + j) = t;
    }

    if (!offers) offers = new MerchantRecipeList();
    for (int i = 0; i < addCount && i < (int)newOffers->size(); i++) {
        if (offers->addIfNewOrBetter(newOffers->at(i))) {

            newOffers->erase(newOffers->begin() + i);
        }
    }
    delete newOffers;
}

struct MinMax { int id, lo, hi; };
static const MinMax MIN_MAX_VALUES[] = {
    { ITEM_COAL, 16, 24 }, { ITEM_IRON_INGOT, 8, 10 }, { ITEM_GOLD_INGOT, 8, 10 }, { ITEM_DIAMOND, 4, 6 },
    { ITEM_PAPER, 24, 36 }, { ITEM_BOOK, 11, 13 },
    { ITEM_WRITTEN_BOOK, 1, 1 },
    { ITEM_ENDER_PEARL, 3, 4 }, { ITEM_EYE_OF_ENDER, 2, 3 },
    { ITEM_PORKCHOP_RAW, 14, 18 }, { ITEM_BEEF_RAW, 14, 18 }, { ITEM_CHICKEN_RAW, 14, 18 },
    { ITEM_FISH_COOKED, 9, 13 }, { ITEM_SEEDS_WHEAT, 34, 48 }, { ITEM_SEEDS_MELON, 30, 38 },
    { ITEM_SEEDS_PUMPKIN, 30, 38 }, { ITEM_WHEAT, 18, 22 }, { BLOCK_WOOL, 14, 22 },
    { ITEM_ROTTEN_FLESH, 36, 64 },
};
static const MinMax MIN_MAX_PRICES[] = {
    { ITEM_FLINT_AND_STEEL, 3, 4 }, { ITEM_SHEARS, 3, 4 },
    { ITEM_SWORD_IRON, 7, 11 }, { ITEM_SWORD_DIAMOND, 12, 14 },
    { ITEM_HATCHET_IRON, 6, 8 }, { ITEM_HATCHET_DIAMOND, 9, 12 },
    { ITEM_PICKAXE_IRON, 7, 9 }, { ITEM_PICKAXE_DIAMOND, 10, 12 },
    { ITEM_SHOVEL_IRON, 4, 6 }, { ITEM_SHOVEL_DIAMOND, 7, 8 },
    { ITEM_HOE_IRON, 4, 6 }, { ITEM_HOE_DIAMOND, 7, 8 },
    { ITEM_BOOTS_IRON, 4, 6 }, { ITEM_BOOTS_DIAMOND, 7, 8 },
    { ITEM_HELMET_IRON, 4, 6 }, { ITEM_HELMET_DIAMOND, 7, 8 },
    { ITEM_CHESTPLATE_IRON, 10, 14 }, { ITEM_CHESTPLATE_DIAMOND, 16, 19 },
    { ITEM_LEGGINGS_IRON, 8, 10 }, { ITEM_LEGGINGS_DIAMOND, 11, 14 },
    { ITEM_BOOTS_CHAIN, 5, 7 }, { ITEM_HELMET_CHAIN, 5, 7 },
    { ITEM_CHESTPLATE_CHAIN, 11, 15 }, { ITEM_LEGGINGS_CHAIN, 9, 11 },
    { ITEM_BREAD, -4, -2 }, { ITEM_MELON, -8, -4 }, { ITEM_APPLE, -8, -4 }, { ITEM_COOKIE, -10, -7 },
    { BLOCK_GLASS, -5, -3 }, { BLOCK_BOOKSHELF, 3, 4 },
    { ITEM_CHESTPLATE_CLOTH, 4, 5 }, { ITEM_BOOTS_CLOTH, 2, 4 }, { ITEM_HELMET_CLOTH, 2, 4 }, { ITEM_LEGGINGS_CLOTH, 2, 4 },
    { ITEM_SADDLE, 6, 8 }, { ITEM_EXP_BOTTLE, -4, -1 }, { ITEM_REDSTONE, -4, -1 },
    { ITEM_COMPASS, 10, 12 }, { ITEM_CLOCK, 10, 12 }, { BLOCK_GLOWSTONE, -3, -1 },
    { ITEM_PORKCHOP_COOKED, -7, -5 }, { ITEM_BEEF_COOKED, -7, -5 }, { ITEM_CHICKEN_COOKED, -8, -6 },
    { ITEM_EYE_OF_ENDER, 7, 11 }, { ITEM_ARROW, -12, -8 },
};

static int rollMinMax(const MinMax* table, int n, int itemId, Random* random) {
    for (int i = 0; i < n; i++) {
        if (table[i].id != itemId) continue;
        if (table[i].lo >= table[i].hi) return table[i].lo;
        return table[i].lo + random->nextInt(table[i].hi - table[i].lo);
    }
    return 1;
}

int Villager::getTradeInValue(int itemId, Random* random) {
    return rollMinMax(MIN_MAX_VALUES, sizeof(MIN_MAX_VALUES) / sizeof(MIN_MAX_VALUES[0]), itemId, random);
}

int Villager::getPurchaseCost(int itemId, Random* random) {
    return rollMinMax(MIN_MAX_PRICES, sizeof(MIN_MAX_PRICES) / sizeof(MIN_MAX_PRICES[0]), itemId, random);
}

void Villager::addItemForTradeIn(MerchantRecipeList* list, int itemId, Random* random, float likelyHood) {
    if (random->nextFloat() < likelyHood)
        list->push_back(new MerchantRecipe(ItemInstance((short)itemId, (short)getTradeInValue(itemId, random), 0),
                                           ItemInstance(ITEM_EMERALD, 1, 0)));
}

void Villager::addItemForPurchase(MerchantRecipeList* list, int itemId, Random* random, float likelyHood) {
    if (random->nextFloat() < likelyHood) {
        int purchaseCost = getPurchaseCost(itemId, random);
        ItemInstance rubyItem, resultItem;
        if (purchaseCost < 0) {
            rubyItem = ItemInstance(ITEM_EMERALD, 1, 0);
            resultItem = ItemInstance((short)itemId, (short)-purchaseCost, 0);
        } else {
            rubyItem = ItemInstance(ITEM_EMERALD, (short)purchaseCost, 0);
            resultItem = ItemInstance((short)itemId, 1, 0);
        }
        list->push_back(new MerchantRecipe(rubyItem, resultItem));
    }
}

void Villager::addParticlesAroundSelf(int particle) {
    for (int i = 0; i < 5; i++) {
        float xa = sharedRandom.nextGaussian() * 0.02f;
        float ya = sharedRandom.nextGaussian() * 0.02f;
        float za = sharedRandom.nextGaussian() * 0.02f;
        float px = x + sharedRandom.nextFloat() * bbWidth * 2 - bbWidth;
        float py = y + 1.0f + sharedRandom.nextFloat() * bbHeight;
        float pz = z + sharedRandom.nextFloat() * bbWidth * 2 - bbWidth;
        switch (particle) {
            case PARTICLE_HEART: particlesHeart(px, py, pz, xa, ya, za); break;
            case PARTICLE_ANGRY: particlesAngryVillager(px, py, pz, xa, ya, za); break;
            case PARTICLE_HAPPY: particlesHappyVillager(px, py, pz, xa, ya, za); break;
        }
    }
}

void Villager::finalizeMobSpawn() {
    setProfession(sharedRandom.nextInt(Villager::PROFESSION_MAX));
}

AgableMob* Villager::getBreedOffspring(AgableMob* ) {
    if (!level->canCreateMore(EntityTypes::IdVillager, Level::SPAWN_BREED)) return 0;
    Villager* villager = (Villager*)MobFactory::createMob(EntityTypes::IdVillager, level);
    if (!villager) return 0;
    villager->finalizeMobSpawn();
    return villager;
}

int Villager::getDisplayName() const {
    switch (getProfession()) {
        case PROFESSION_FARMER:    return IDS_VILLAGER_FARMER;
        case PROFESSION_LIBRARIAN: return IDS_VILLAGER_LIBRARIAN;
        case PROFESSION_PRIEST:    return IDS_VILLAGER_PRIEST;
        case PROFESSION_SMITH:     return IDS_VILLAGER_SMITH;
        case PROFESSION_BUTCHER:   return IDS_VILLAGER_BUTCHER;
    }
    return IDS_VILLAGER;
}
