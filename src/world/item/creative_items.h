
#ifndef MCPSP_WORLD_ITEM_CREATIVE_ITEMS_H
#define MCPSP_WORLD_ITEM_CREATIVE_ITEMS_H

struct ItemInstance;
struct CreativeEntry {
    short         id;
    unsigned char count;
    short         aux;
    unsigned char ench;
};

enum {
    CREATIVE_TAB_BUILDING = 0, CREATIVE_TAB_DECORATIONS, CREATIVE_TAB_REDSTONE_TRANSPORT,
    CREATIVE_TAB_MATERIALS, CREATIVE_TAB_FOOD, CREATIVE_TAB_TOOLS, CREATIVE_TAB_BREWING,
    CREATIVE_TAB_MISC, CREATIVE_TABS
};

#if defined(PLATFORM_3DS)
enum { CREATIVE_COLS = 8, CREATIVE_ROWS = 3 };
#else
enum { CREATIVE_COLS = 10, CREATIVE_ROWS = 4 };
#endif
enum { CREATIVE_PAGE = CREATIVE_COLS * CREATIVE_ROWS };

namespace CreativeItems {

int                  tabCount(int tab);
const CreativeEntry* at(int tab, int i);

int                  pageCount(int tab);

const char*          tabName(int tab);

int                  count();
const CreativeEntry* entry(int i);

}

#endif
