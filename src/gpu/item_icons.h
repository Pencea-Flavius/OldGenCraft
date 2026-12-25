
#ifndef MCPSP_GPU_ITEM_ICONS_H
#define MCPSP_GPU_ITEM_ICONS_H

static inline void flatIconCell(int i, float* sx, float* sy) {
    *sx = (i & 31) * 16.0f; *sy = (16 + (i >> 5)) * 16.0f;
}

#define II_BOW_PULL_0          65
#define II_BOW_PULL_1          66
#define II_BOW_PULL_2          67
#define II_BUCKET_EMPTY       102
#define II_BUCKET_LAVA        104
#define II_BUCKET_MILK        105
#define II_BUCKET_WATER       103
#define II_DRAGON_FIREBALL    229
#define II_FIREWORK_STAR_OVERLAY  80
#define II_FISHING_ROD_EMPTY   70
#define II_LEATHER_BOOTS_OVERLAY  22
#define II_LEATHER_HELMET_OVERLAY  20
#define II_LEATHER_LEGGINGS_OVERLAY  21
#define II_POTION_BOTTLE      230
#define II_POTION_CONTENTS    231
#define II_POTION_SPLASH      232
#define II_SPAWN_EGG_BASE     272
#define II_SPAWN_EGG_OVERLAY  273

#define II_TILE_ACTIVATOR_RAIL 308
#define II_TILE_BED           291
#define II_TILE_DEAD_SHRUB    169
#define II_TILE_DETECTOR_RAIL 307
#define II_TILE_DOOR_IRON     290
#define II_TILE_DOOR_WOOD     289
#define II_TILE_FERN          168
#define II_TILE_FLOWER        170
#define II_TILE_GLASS_PANE    294
#define II_TILE_GOLDEN_RAIL   306
#define II_TILE_HOPPER        304
#define II_TILE_IRON_BARS     295
#define II_TILE_LADDER        298
#define II_TILE_LEVER         302
#define II_TILE_MUSHROOM_BROWN 172
#define II_TILE_MUSHROOM_RED  173
#define II_TILE_RAIL          305
#define II_TILE_REDSTONE_TORCH 299
#define II_TILE_REEDS         165
#define II_TILE_ROSE          171
#define II_TILE_SAPLING_BIRCH 176
#define II_TILE_SAPLING_JUNGLE 177
#define II_TILE_SAPLING_OAK   174
#define II_TILE_SAPLING_SPRUCE 175
#define II_TILE_TALL_GRASS    167
#define II_TILE_TORCH         297
#define II_TILE_TRIPWIRE_HOOK 303
#define II_TILE_VINE          178
#define II_TILE_WATERLILY     179
#define II_TILE_WEB           296

static const short kItemIcon[256] = {
      43,   44,   45,   73,  128,   64,   68,   -1,
     197,  194,  195,   42,   32,   33,   34,   35,
      37,   38,   39,   40,   52,   53,   54,   55,
     205,  133,  132,   47,   48,   49,   50,  206,
     207,  210,   36,   41,   46,   56,   51,  161,
     160,  130,    0,    1,    2,    3,    4,    5,
       6,    7,    8,    9,   10,   11,   12,   13,
      14,   15,   16,   17,   18,   19,  211,  136,
     137,  292,  129,  288,  289,   -1,   -1,   -1,
      96,   75,  290,  199,  213,  101,  208,   -1,
     203,  202,  165,  214,  215,  212,   97,   98,
     155,   -1,   69,   -1,  200,  142,  143,   -1,
     209,  154,  134,  291,  300,  131,   74,   72,
     144,  163,  162,  138,  139,  140,  141,  150,
     219,  224,  226,  196,  166,  230,  230,  151,
     233,  225,  227,  237,  236,  220,  234,   -1,
     235,  228,  216,  217,  198,   77,  293,  145,
     147,  148,  149,   -1,  146,   -1,   71,  221,
     135,   78,   79,  218,  301,  204,  201,   99,
     100,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      76,  152,  164,  153,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
      -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,
};

static const short kItemIconCoal[16] = { 192, 193, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static const short kItemIconDye[16] = { 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271 };
static const short kItemIconSkull[5] = { 320, 321, 322, 323, 324 };
static const short kItemIconRecord[12] = { 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 335, 336 };

#endif
