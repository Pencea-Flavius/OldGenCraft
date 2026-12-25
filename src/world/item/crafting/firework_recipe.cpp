#include "world/item/crafting/firework_recipe.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"

static int shapeOf(int id) {
    switch (id) {
        case ITEM_FIRE_CHARGE: return 1;
        case ITEM_GOLD_NUGGET: return 2;
        case ITEM_SKULL:       return 3;
        case ITEM_FEATHER:     return 4;
    }
    return 0;
}

bool fireworkIngredient(const ItemInstance& it) {
    switch (it.id) {
        case ITEM_GUNPOWDER: case ITEM_PAPER: case ITEM_DYE_POWDER: case ITEM_FIREWORKS_CHARGE:
        case ITEM_GLOWSTONE_DUST: case ITEM_DIAMOND: return true;
    }
    return shapeOf(it.id) != 0;
}

bool fireworkAssemble(const ItemInstance grid[9], ItemInstance* out) {
    out->setNull();
    int powder = 0, paper = 0, dyes = 0, stars = 0, glow = 0, diamond = 0, shapes = 0, shape = 0;
    const ItemInstance* star = 0;
    unsigned char dye[9];
    for (int i = 0; i < 9; i++) {
        const ItemInstance& it = grid[i];
        if (it.isNull()) continue;
        if (!fireworkIngredient(it)) return false;
        if (it.id == ITEM_GUNPOWDER) powder++;
        else if (it.id == ITEM_PAPER) paper++;
        else if (it.id == ITEM_DYE_POWDER) dye[dyes++] = (unsigned char)(it.data & 15);
        else if (it.id == ITEM_FIREWORKS_CHARGE) { stars++; star = &it; }
        else if (it.id == ITEM_GLOWSTONE_DUST) glow++;
        else if (it.id == ITEM_DIAMOND) diamond++;
        else { shapes++; shape = shapeOf(it.id); }
    }
    const int extras = glow + diamond + dyes + shapes;
    if (powder > 3 || paper > 1) return false;
    if (powder >= 1 && paper == 1 && extras == 0) {
        *out = ItemInstance(ITEM_FIREWORKS, 1, 0);
        if (!stars) return true;
        Firework f = Firework();
        f.flight = (unsigned char)powder;
        for (int i = 0; i < 9; i++) {
            Firework s;
            if (grid[i].isNull() || grid[i].id != ITEM_FIREWORKS_CHARGE || !fireworkGet(grid[i].extra, &s) || !s.n) continue;
            f.star[f.n++] = s.star[0];
        }
        fireworkSet(out, f);
        return true;
    }
    if (powder == 1 && !paper && !stars && dyes > 0 && shapes <= 1) {
        *out = ItemInstance(ITEM_FIREWORKS_CHARGE, 1, 0);
        Firework f = Firework();
        f.n = 1;
        FireworkStar& s = f.star[0];
        s.type = (unsigned char)shape;
        s.flicker = glow > 0; s.trail = diamond > 0;
        s.nColors = (unsigned char)dyes;
        for (int i = 0; i < dyes; i++) s.color[i] = dye[i];
        fireworkSet(out, f);
        return true;
    }
    if (!powder && !paper && stars == 1 && dyes > 0 && dyes == extras) {
        Firework f;
        if (!fireworkGet(star->extra, &f) || !f.n) return false;
        *out = *star;
        out->count = 1;
        f.star[0].nFade = (unsigned char)dyes;
        for (int i = 0; i < dyes; i++) f.star[0].fade[i] = dye[i];
        fireworkSet(out, f);
        return true;
    }
    return false;
}
