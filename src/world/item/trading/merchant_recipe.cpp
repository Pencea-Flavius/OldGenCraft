
#include "world/item/trading/merchant_recipe.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"

static CompoundTag* saveItem(const ItemInstance& it, const char* name) {
    CompoundTag* t = new CompoundTag(name);
    it.save(t);
    return t;
}

static ItemInstance loadItem(const CompoundTag* t) {
    return t ? ItemInstance::fromTag(t) : ItemInstance();
}

MerchantRecipe::MerchantRecipe(CompoundTag* tag) { load(tag); }

MerchantRecipe::MerchantRecipe(const ItemInstance& buyA, const ItemInstance& buyB, const ItemInstance& sell,
                               int uses, int maxUses)
:   buyA(buyA), buyB(buyB), sell(sell), uses(uses), maxUses(maxUses) {}

MerchantRecipe::MerchantRecipe(const ItemInstance& buy, const ItemInstance& sell)
:   buyA(buy), sell(sell) {}

bool MerchantRecipe::isSame(const MerchantRecipe* other) const {
    if (buyA.id != other->buyA.id || sell.id != other->sell.id) return false;
    return (buyB.isNull() && other->buyB.isNull()) ||
           (!buyB.isNull() && !other->buyB.isNull() && buyB.id == other->buyB.id);
}

bool MerchantRecipe::isSameSameButBetter(const MerchantRecipe* other) const {
    return isSame(other) && (buyA.count < other->buyA.count || (!buyB.isNull() && buyB.count < other->buyB.count));
}

void MerchantRecipe::load(CompoundTag* tag) {
    buyA = loadItem(tag->getCompound("buy"));
    sell = loadItem(tag->getCompound("sell"));
    if (tag->contains("buyB")) buyB = loadItem(tag->getCompound("buyB"));
    if (tag->contains("uses")) uses = tag->getInt("uses");
    maxUses = tag->contains("maxUses") ? tag->getInt("maxUses") : 7;
}

CompoundTag* MerchantRecipe::createTag() const {
    CompoundTag* tag = new CompoundTag();
    tag->putCompound("buy", saveItem(buyA, "buy"));
    tag->putCompound("sell", saveItem(sell, "sell"));
    if (!buyB.isNull()) tag->putCompound("buyB", saveItem(buyB, "buyB"));
    tag->putInt("uses", uses);
    tag->putInt("maxUses", maxUses);
    return tag;
}

MerchantRecipeList::~MerchantRecipeList() {
    for (size_t i = 0; i < recipes.size(); i++) delete recipes[i];
}

MerchantRecipe* MerchantRecipeList::getRecipeFor(const ItemInstance& buyA, const ItemInstance* buyB, int selectionHint) {
    if (selectionHint > 0 && selectionHint < (int)recipes.size()) {

        MerchantRecipe* r = recipes.at(selectionHint);
        if (buyA.id == r->getBuyAItem().id &&
            ((!buyB && !r->hasSecondaryBuyItem()) ||
             (r->hasSecondaryBuyItem() && buyB && r->getBuyBItem().id == buyB->id))) {
            if (buyA.count >= r->getBuyAItem().count &&
                (!r->hasSecondaryBuyItem() || buyB->count >= r->getBuyBItem().count))
                return r;
        }
        return 0;
    }
    for (size_t i = 0; i < recipes.size(); i++) {
        MerchantRecipe* r = recipes.at(i);
        if (buyA.id == r->getBuyAItem().id && buyA.count >= r->getBuyAItem().count &&
            ((!r->hasSecondaryBuyItem() && !buyB) ||
             (r->hasSecondaryBuyItem() && buyB && r->getBuyBItem().id == buyB->id && buyB->count >= r->getBuyBItem().count)))
            return r;
    }
    return 0;
}

bool MerchantRecipeList::addIfNewOrBetter(MerchantRecipe* recipe) {
    for (size_t i = 0; i < recipes.size(); i++) {
        MerchantRecipe* r = recipes.at(i);
        if (recipe->isSame(r)) {
            if (recipe->isSameSameButBetter(r)) {
                delete recipes[i];
                recipes[i] = recipe;
                return true;
            }
            return false;
        }
    }
    recipes.push_back(recipe);
    return true;
}

MerchantRecipe* MerchantRecipeList::getMatchingRecipeFor(const ItemInstance& buy, const ItemInstance* buyB, const ItemInstance& sell) {
    for (size_t i = 0; i < recipes.size(); i++) {
        MerchantRecipe* r = recipes.at(i);
        if (buy.id == r->getBuyAItem().id && buy.count >= r->getBuyAItem().count && sell.id == r->getSellItem().id) {
            if (!r->hasSecondaryBuyItem() ||
                (buyB && buyB->id == r->getBuyBItem().id && buyB->count >= r->getBuyBItem().count))
                return r;
        }
    }
    return 0;
}

void MerchantRecipeList::load(CompoundTag* tag) {
    ListTag* list = tag->getList("Recipes");
    for (int i = 0; i < list->size(); i++) {
        Tag* t = list->get(i);
        if (t && t->getId() == Tag::TAG_Compound) recipes.push_back(new MerchantRecipe((CompoundTag*)t));
    }
}

CompoundTag* MerchantRecipeList::createTag() const {
    CompoundTag* tag = new CompoundTag();
    ListTag* list = new ListTag("Recipes");
    for (size_t i = 0; i < recipes.size(); i++) list->add(recipes[i]->createTag());
    tag->put("Recipes", list);
    return tag;
}
