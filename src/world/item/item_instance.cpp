#include "world/item/item_instance.h"
#include "world/item/item.h"
#include "world/item/bucket_item.h"
#include "world/level/tile/tile.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"
#include "world/entity/mob.h"
#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/item/enchantment/dig_durability_enchantment.h"
#include "client/gamemode/gamemode.h"
#include <cstdlib>
#include <cstring>
#include <string>

void ItemExtra::clear() {
    if (p && --p->refs == 0) free(p);
    p = 0;
}
void ItemExtra::set(const void* bytes, int size) {
    Block* b = 0;
    if (size > 0 && size <= 32 * 1024 && (b = (Block*)malloc(sizeof(Block) + size))) {
        b->refs = 1; b->size = size;
        memcpy(b->b, bytes, size);
        b->b[size] = 0;
    }
    clear();
    p = b;
}
bool ItemExtra::operator==(const ItemExtra& o) const {
    return p == o.p || (size() == o.size() && size() && !memcmp(p->b, o.p->b, p->size));
}

int dyeRgb(int aux) {
    static const int kRgb[16] = { 0x1E1B1B, 0xB3312C, 0x3B511A, 0x51301A, 0x253192, 0x7B2FBE, 0x287697, 0xABABAB,
                                  0x434343, 0xD88198, 0x41CD34, 0xDECF2A, 0x6689D3, 0xC354CD, 0xEB8844, 0xF0F0F0 };
    return kRgb[aux & 15];
}

bool fireworkGet(const ItemExtra& e, Firework* out) {
    const unsigned char* b = e.data();
    if (e.size() < 2 || b[1] > Firework::MAX_STARS || e.size() != 2 + b[1] * (int)sizeof(FireworkStar)) return false;
    memset(out, 0, sizeof *out);
    out->flight = b[0]; out->n = b[1];
    memcpy(out->star, b + 2, e.size() - 2);
    for (int i = 0; i < out->n; i++) {
        FireworkStar& s = out->star[i];
        if (s.nColors < 1 || s.nColors > FireworkStar::MAX_COLORS || s.nFade > FireworkStar::MAX_COLORS) return false;
    }
    return true;
}
void fireworkSet(ItemInstance* item, const Firework& f) {
    unsigned char b[2 + sizeof f.star];
    b[0] = f.flight; b[1] = f.n;
    memcpy(b + 2, f.star, f.n * sizeof(FireworkStar));
    item->extra.set(b, 2 + f.n * sizeof(FireworkStar));
    if (item->id != ITEM_FIREWORKS_CHARGE || !f.n) return;
    int r = 0, g = 0, bl = 0;
    const FireworkStar& s = f.star[0];
    for (int i = 0; i < s.nColors; i++) { int c = dyeRgb(s.color[i]); r += c >> 16; g += (c >> 8) & 255; bl += c & 255; }
    item->customColor = (r / s.nColors) << 16 | (g / s.nColors) << 8 | (bl / s.nColors);
}

void bookGet(const ItemInstance& item, Book* out) {
    *out = Book();
    const char* p = (const char*)item.extra.data(), *end = p + item.extra.size();
    for (int i = 0; p < end && i < 2 + Book::MAX_PAGES; i++) {
        std::string s(p);
        p += s.size() + 1;
        if (i == 0) out->title = s; else if (i == 1) out->author = s; else out->pages.push_back(s);
    }
}
void bookSet(ItemInstance* item, const Book& b) {
    std::string all = b.title + '\0' + b.author + '\0';
    for (size_t i = 0; i < b.pages.size(); i++) all += b.pages[i] + '\0';
    item->extra.set(all.data(), (int)all.size());
}
const char* bookTitle(const ItemInstance& item) { return item.extra.size() ? (const char*)item.extra.data() : ""; }
const char* bookAuthor(const ItemInstance& item) {
    if (!item.extra.size()) return "";
    const char* t = bookTitle(item);
    const int n = (int)strlen(t) + 1;
    return n < item.extra.size() ? t + n : "";
}

void ItemInstance::save(CompoundTag* t) const {
    t->putShort("id", id);
    t->putByte("Count", (char)count);
    t->putShort("Damage", data);
    if (!hasTag()) return;
    CompoundTag* tag = new CompoundTag();
    if (enchCount) {
        ListTag* list = new ListTag();
        for (int i = 0; i < enchCount; i++) {
            CompoundTag* e = new CompoundTag();
            e->putShort("id", ench[i][0]);
            e->putShort("lvl", ench[i][1]);
            list->add(e);
        }
        tag->put(storedEnch ? "StoredEnchantments" : "ench", list);
    }
    if (repairCost) tag->putInt("RepairCost", repairCost);
    if (extra.size()) tag->putByteArray("Extra", extra.data(), extra.size());
    const bool dyed = customColor >= 0 && id != ITEM_FIREWORKS_CHARGE;
    if (dyed || name[0]) {
        CompoundTag* display = new CompoundTag();
        if (dyed) display->putInt("color", customColor);
        if (name[0]) {
            char utf8[MAX_NAME * 3 + 1];
            getCustomNameUtf8(utf8, sizeof(utf8));
            display->putString("Name", utf8);
        }
        tag->putCompound("display", display);
    }
    t->putCompound("tag", tag);
}

static void loadEnchList(ItemInstance& it, const CompoundTag* tag, const char* key, bool stored) {
    if (!tag->contains(key, Tag::TAG_List)) return;
    const ListTag* list = (const ListTag*)tag->get(key);
    for (int i = 0; i < list->size() && it.enchCount < ItemInstance::MAX_ENCHANTMENTS; i++) {
        const Tag* e = list->get(i);
        if (!e || e->getId() != Tag::TAG_Compound) continue;
        it.ench[it.enchCount][0] = (unsigned char)((const CompoundTag*)e)->getShort("id");
        it.ench[it.enchCount][1] = (unsigned char)((const CompoundTag*)e)->getShort("lvl");
        it.enchCount++;
    }
    if (it.enchCount) it.storedEnch = stored;
}

void ItemInstance::load(const CompoundTag* t) {
    popTime = 0;
    id = t->getShort("id");
    count = (unsigned char)t->getByte("Count");
    data = t->getShort("Damage");
    clearTag();
    const CompoundTag* tag = t->getCompound("tag");
    if (!tag) return;
    loadEnchList(*this, tag, "ench", false);
    loadEnchList(*this, tag, "StoredEnchantments", true);
    repairCost = (short)tag->getInt("RepairCost");
    TagMemoryChunk bytes = tag->getByteArray("Extra");
    if (bytes.len > 0) {
        extra.set(bytes.data, bytes.len);
        Firework f;
        if (fireworkGet(extra, &f) && (id == ITEM_FIREWORKS || id == ITEM_FIREWORKS_CHARGE)) fireworkSet(this, f);
    }
    if (const CompoundTag* display = tag->getCompound("display")) {
        if (display->contains("color")) customColor = display->getInt("color");
        if (display->contains("Name", Tag::TAG_String)) {
            std::string n = display->getString("Name");
            unsigned short u[MAX_NAME + 1];
            utf8ToUtf16(n.c_str(), u, MAX_NAME);
            setHoverName(u);
        }
    }
}

bool ItemInstance::tagMatches(const ItemInstance& o) const {
    if (customColor != o.customColor || repairCost != o.repairCost ||
        enchCount != o.enchCount || storedEnch != o.storedEnch || !(extra == o.extra)) return false;
    for (int i = 0; i < enchCount; i++)
        if (ench[i][0] != o.ench[i][0] || ench[i][1] != o.ench[i][1]) return false;
    for (int i = 0; i < MAX_NAME; i++) {
        if (name[i] != o.name[i]) return false;
        if (name[i] == 0) break;
    }
    return true;
}

bool ItemInstance::isFoil() const {
    Item* it = getItem();
    return it && it->isFoil(this);
}

bool ItemInstance::isEnchantable() const {
    Item* it = getItem();
    return it && it->isEnchantable(*this) && !isEnchanted();
}

void ItemInstance::enchant(int enchantmentId, int level) {
    if (enchCount >= MAX_ENCHANTMENTS) return;
    storedEnch = false;
    ench[enchCount][0] = (unsigned char)enchantmentId;
    ench[enchCount][1] = (unsigned char)level;
    enchCount++;
}

int ItemInstance::utf8ToUtf16(const char* in, unsigned short* out, int max) {
    int k = 0;
    const unsigned char* p = (const unsigned char*)in;
    while (*p && k < max) {
        unsigned int c = *p, cp;
        if (c < 0x80)                                   { cp = c; p += 1; }
        else if ((c & 0xE0) == 0xC0 && p[1])            { cp = ((c & 0x1F) << 6) | (p[1] & 0x3F); p += 2; }
        else if ((c & 0xF0) == 0xE0 && p[1] && p[2])    { cp = ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); p += 3; }
        else { p += 1; continue; }
        out[k++] = (unsigned short)cp;
    }
    out[k] = 0;
    return k;
}

void ItemInstance::setHoverName(const unsigned short* utf16) {
    int i = 0;
    for (; i < MAX_NAME && utf16[i]; i++) name[i] = utf16[i];
    if (i < MAX_NAME) name[i] = 0;
}

void ItemInstance::getCustomNameUtf8(char* out, int outSize) const {
    int o = 0;
    for (int i = 0; i < MAX_NAME && name[i]; i++) {
        unsigned int c = name[i];
        char b[3]; int n;
        if (c < 0x80)       { b[0] = (char)c; n = 1; }
        else if (c < 0x800) { b[0] = (char)(0xC0 | (c >> 6)); b[1] = (char)(0x80 | (c & 0x3F)); n = 2; }
        else { b[0] = (char)(0xE0 | (c >> 12)); b[1] = (char)(0x80 | ((c >> 6) & 0x3F)); b[2] = (char)(0x80 | (c & 0x3F)); n = 3; }
        if (o + n >= outSize) break;
        for (int k = 0; k < n; k++) out[o++] = b[k];
    }
    if (outSize > 0) out[o] = 0;
}

Item* ItemInstance::getItem() const {
    if (id >= 0 && id < 4096) return Item::items[id];
    return nullptr;
}

bool ItemInstance::useOn(Player* player, World* world, int x, int y, int z, int face,
                         float clickX, float clickY, float clickZ) {
    Item* it = getItem();
    return it && it->useOn(this, player, world, x, y, z, face, clickX, clickY, clickZ);
}

int ItemInstance::getMaxStackSize() const {
    Item* it = getItem();
    return it ? it->getMaxStackSize(this) : 64;
}

bool ItemInstance::isDamageableItem() const {
    Item* it = getItem();
    return it && it->getMaxDamage() > 0;
}

int ItemInstance::getMaxDamage() const {
    Item* it = getItem();
    return it ? it->getMaxDamage() : 0;
}

void ItemInstance::hurt(int amount, Mob* owner) {
    if (!isDamageableItem()) return;
    const bool player = owner && owner->isPlayer();
    if (amount > 0 && player) {

        int level = EnchantmentHelper::getEnchantmentLevel(Enchantment::DIG_DURABILITY, *this);
        if (level > 0 && DigDurabilityEnchantment::shouldIgnoreDurabilityDrop(*this, level, Entity::sharedRandom))
            return;
    }

    if (!(player && g_gameMode && g_gameMode->isCreative())) data += amount;
    if (data > getMaxDamage()) {
        if (owner) owner->breakItem(*this);
        count--;
        if (count < 0) count = 0;
        data = 0;
    }
}

ItemInstance ItemInstance::remove(int n) {
    if (n > count) n = count;
    ItemInstance out = *this;
    out.count = (short)n;
    out.popTime = 0;
    count -= n;
    if (count <= 0) setNull();
    return out;
}

void ItemInstance::useAsFuel() {

    if (count == 1 && id == ITEM_BUCKET && data == BLOCK_LAVA) {
        setNull();
        id = ITEM_BUCKET; count = 1; data = BUCKET_EMPTY;
        return;
    }
    if (--count <= 0) setNull();
}
