
#ifndef MCPSP_WORLD_ITEM_TRADING_MERCHANT_RECIPE_H
#define MCPSP_WORLD_ITEM_TRADING_MERCHANT_RECIPE_H

#include "world/item/item_instance.h"
#include <vector>

class CompoundTag;

class MerchantRecipe {
public:
    explicit MerchantRecipe(CompoundTag* tag);
    MerchantRecipe(const ItemInstance& buyA, const ItemInstance& buyB, const ItemInstance& sell,
                   int uses = 0, int maxUses = 7);
    MerchantRecipe(const ItemInstance& buy, const ItemInstance& sell);

    const ItemInstance& getBuyAItem() const { return buyA; }
    const ItemInstance& getBuyBItem() const { return buyB; }
    bool hasSecondaryBuyItem() const { return !buyB.isNull(); }
    const ItemInstance& getSellItem() const { return sell; }
    bool isSame(const MerchantRecipe* other) const;
    bool isSameSameButBetter(const MerchantRecipe* other) const;
    int  getUses() const { return uses; }
    int  getMaxUses() const { return maxUses; }
    void increaseUses() { uses++; }
    void increaseMaxUses(int amount) { maxUses += amount; }
    bool isDeprecated() const { return uses >= maxUses; }
    void enforceDeprecated() { uses = maxUses; }
    void load(CompoundTag* tag);
    CompoundTag* createTag() const;

private:
    ItemInstance buyA, buyB, sell;
    int uses = 0;
    int maxUses = 7;
};

class MerchantRecipeList {
public:
    MerchantRecipeList() {}
    explicit MerchantRecipeList(CompoundTag* tag) { load(tag); }
    ~MerchantRecipeList();

    MerchantRecipe* getRecipeFor(const ItemInstance& buyA, const ItemInstance* buyB, int selectionHint);

    bool addIfNewOrBetter(MerchantRecipe* recipe);
    MerchantRecipe* getMatchingRecipeFor(const ItemInstance& buy, const ItemInstance* buyB, const ItemInstance& sell);
    void load(CompoundTag* tag);
    CompoundTag* createTag() const;

    void push_back(MerchantRecipe* r) { recipes.push_back(r); }
    MerchantRecipe* at(size_t i) const { return recipes.at(i); }
    std::vector<MerchantRecipe*>::iterator begin() { return recipes.begin(); }
    std::vector<MerchantRecipe*>::iterator end() { return recipes.end(); }
    std::vector<MerchantRecipe*>::iterator erase(std::vector<MerchantRecipe*>::iterator it) { return recipes.erase(it); }
    size_t size() const { return recipes.size(); }
    bool empty() const { return recipes.empty(); }

private:
    MerchantRecipeList(const MerchantRecipeList&);
    MerchantRecipeList& operator=(const MerchantRecipeList&);
    std::vector<MerchantRecipe*> recipes;
};

#endif
