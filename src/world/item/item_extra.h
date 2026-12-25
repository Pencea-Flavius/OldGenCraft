
#ifndef MCPSP_WORLD_ITEM_EXTRA_H
#define MCPSP_WORLD_ITEM_EXTRA_H

#include <string>
#include <vector>

struct ItemInstance;

class ItemExtra {
public:
    ItemExtra() : p(0) {}
    ItemExtra(const ItemExtra& o) : p(o.p) { if (p) p->refs++; }
    ~ItemExtra() { clear(); }
    ItemExtra& operator=(const ItemExtra& o) {
        if (o.p) o.p->refs++;
        clear();
        p = o.p;
        return *this;
    }
    void clear();
    void set(const void* bytes, int size);
    int  size() const { return p ? p->size : 0; }
    const unsigned char* data() const { return p ? p->b : 0; }
    bool operator==(const ItemExtra& o) const;

private:
    struct Block { int refs, size; unsigned char b[4]; };
    Block* p;
};

struct FireworkStar {
    enum { MAX_COLORS = 8 };
    unsigned char type, flicker, trail, nColors, nFade;
    unsigned char color[MAX_COLORS], fade[MAX_COLORS];
};
struct Firework {
    enum { MAX_STARS = 7 };
    unsigned char flight, n;
    FireworkStar  star[MAX_STARS];
};
int  dyeRgb(int aux);
bool fireworkGet(const ItemExtra& e, Firework* out);
void fireworkSet(ItemInstance* item, const Firework& f);

struct Book {
    enum { MAX_PAGES = 50, MAX_PAGE = 255, MAX_TITLE = 16 };
    std::string title, author;
    std::vector<std::string> pages;
};
void bookGet(const ItemInstance& item, Book* out);
void bookSet(ItemInstance* item, const Book& b);
const char* bookTitle(const ItemInstance& item);
const char* bookAuthor(const ItemInstance& item);

#endif
