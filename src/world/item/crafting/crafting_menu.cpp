#include "world/item/crafting/crafting_menu.h"
#include "world/item/crafting/recipes.h"
#include "world/inventory/filling_container.h"
#include "world/item/bucket_item.h"
#include "world/item/item.h"

const LceCraftEntry* lceCraftEntry(const ItemInstance& r) {
    for (unsigned i = 0; i < sizeof kLceCraft / sizeof kLceCraft[0]; ++i)
        if (kLceCraft[i].id == r.id && kLceCraft[i].aux == r.data) return &kLceCraft[i];
    return 0;
}

static void buildRequires(LceRecipeInfo& info) {
    info.recipe->getGrid(info.grid);
    info.n = 0;
    for (int c = 0; c < 9; ++c) {
        const ItemInstance& e = info.grid[c];
        if (e.isNull()) continue;
        int j = 0;
        for (; j < info.n; ++j)
            if (info.id[j] == e.id && (e.data == Recipe::ANY_AUX_VALUE || info.aux[j] == e.data)) break;
        if (j == info.n) { info.id[j] = e.id; info.aux[j] = e.data; info.need[j] = 0; ++info.n; }
        ++info.need[j];
    }
}

std::vector<LceRecipeInfo>& lceRecipes() {
    static std::vector<LceRecipeInfo> all;
    if (!all.empty()) return all;
    const std::vector<Recipe*>& rs = Recipes::getInstance()->getRecipes();
    all.resize(rs.size());
    for (unsigned i = 0; i < rs.size(); ++i) {
        LceRecipeInfo& info = all[i];
        info.recipe = rs[i];
        info.size = rs[i]->getCraftingSize();
        const LceCraftEntry* e = lceCraftEntry(rs[i]->getResultItem());

        info.group = e ? e->group : LCE_GROUP_DECORATION;
        info.base  = e ? e->base  : LCE_BASE_UNDEFINED;
        info.order = e ? e->order : 9999;
        buildRequires(info);
        info.canMake = false;
        info.missing = 0;
    }
    return all;
}

int lceTabGroups(int size, int out[LCE_GROUP_COUNT]) {
    int n = 0;
    for (int g = 0; g < LCE_GROUP_COUNT; ++g)
        if (size == Recipe::SIZE_3X3 || g != LCE_GROUP_ARMOUR) out[n++] = g;
    return n;
}

void lceBuildTab(int size, int group, LceCraftTab& out) {
    std::vector<LceRecipeInfo>& all = lceRecipes();
    std::vector<int> list;
    for (unsigned i = 0; i < all.size(); ++i) {
        if (all[i].group != group) continue;
        if (size == Recipe::SIZE_2X2 && all[i].size != Recipe::SIZE_2X2) continue;

        unsigned k = list.size();
        list.push_back((int)i);
        while (k > 0 && all[list[k - 1]].order > all[i].order) { list[k] = list[k - 1]; --k; }
        list[k] = (int)i;
    }
    const int maxH = size == Recipe::SIZE_3X3 ? LCE_MAX_HSLOTS_3X3 : LCE_MAX_HSLOTS_2X2;
    out.group = group; out.nSlots = 0; out.dropped = 0;
    for (unsigned k = 0; k < list.size(); ++k) {
        const LceRecipeInfo& info = all[list[k]];
        int s = -1;
        if (info.base != LCE_BASE_UNDEFINED)
            for (int j = 0; j < out.nSlots; ++j)
                if (out.slot[j].base == info.base) { s = j; break; }
        if (s < 0) {
            if (out.nSlots >= maxH) { ++out.dropped; continue; }
            s = out.nSlots++;
            out.slot[s].base = info.base;
            out.slot[s].n = 0;
        }
        if (out.slot[s].n >= LCE_MAX_VSLOTS) { ++out.dropped; continue; }
        out.slot[s].recipe[out.slot[s].n++] = (short)list[k];
    }
}

static int countOf(FillingContainer& inv, short id, short aux) {
    int total = 0;
    for (int i = inv.numLinkedSlots; i < inv.getContainerSize(); ++i) {
        ItemInstance* it = inv.getItem(i);
        if (it && !it->isNull() && it->id == id && (aux == Recipe::ANY_AUX_VALUE || it->data == aux))
            total += it->count;
    }
    return total;
}

void lceRecheck(FillingContainer& inv) {
    std::vector<LceRecipeInfo>& all = lceRecipes();
    for (unsigned i = 0; i < all.size(); ++i) {
        LceRecipeInfo& info = all[i];
        info.canMake = true;
        info.missing = 0;
        for (int j = 0; j < info.n; ++j) {
            int have = countOf(inv, info.id[j], info.aux[j]);
            if (have >= info.need[j]) continue;
            info.canMake = false;
            int short_ = info.need[j] - have;
            for (int c = 0; c < 9 && short_ > 0; ++c) {
                const ItemInstance& g = info.grid[c];
                if (g.isNull() || g.id != info.id[j]) continue;
                if (info.aux[j] != Recipe::ANY_AUX_VALUE && g.data != info.aux[j]) continue;
                info.missing |= (unsigned short)(1u << c);
                --short_;
            }
        }
    }
}

bool lceCraft(int r, FillingContainer& inv, ItemInstance drop[2], int* nDrop, Level* level, Player* crafter) {
    *nDrop = 0;
    std::vector<LceRecipeInfo>& all = lceRecipes();
    if (r < 0 || r >= (int)all.size()) return false;
    lceRecheck(inv);
    const LceRecipeInfo& info = all[r];
    if (!info.canMake) return false;
    for (int j = 0; j < info.n; ++j) {
        ItemInstance take(info.id[j], info.need[j], info.aux[j]);
        inv.removeResource(take, info.aux[j] != Recipe::ANY_AUX_VALUE);
        if (info.id[j] == ITEM_BUCKET && info.aux[j] != BUCKET_EMPTY) {
            ItemInstance back(ITEM_BUCKET, info.need[j], BUCKET_EMPTY);
            if (!inv.add(back)) drop[(*nDrop)++] = back;
        }
    }
    ItemInstance res = info.recipe->getResultItem();

    if (crafter) {
        if (Item* item = res.getItem()) item->onCraftedBy(&res, level, crafter);
    }
    if (!inv.add(res)) drop[(*nDrop)++] = res;
    lceRecheck(inv);
    return true;
}
