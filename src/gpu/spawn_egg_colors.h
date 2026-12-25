
#ifndef MCPSP_GPU_SPAWN_EGG_COLORS_H
#define MCPSP_GPU_SPAWN_EGG_COLORS_H

static inline unsigned int eggAbgr(unsigned int rgb) {
    unsigned int r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static inline bool spawnEggColors(short data, unsigned int* base, unsigned int* spot) {
    unsigned int c1, c2;
    switch (data) {
        case 10: c1 = 0xa1a1a1; c2 = 0xff0000; break;
        case 11: c1 = 0x443626; c2 = 0xa1a1a1; break;
        case 12: c1 = 0xf0a5a2; c2 = 0xdb635f; break;
        case 13: c1 = 0xe7e7e7; c2 = 0xffb5b5; break;
        case 14: c1 = 0xd7d3d3; c2 = 0xceaf96; break;
        case 22: c1 = 0xefde7d; c2 = 0x564434; break;
        case 15: c1 = 0x563c33; c2 = 0xbd8b72; break;
        case 16: c1 = 0xa00f10; c2 = 0xb7b7b7; break;
        case 17: c1 = 0x223b4d; c2 = 0x708899; break;
        case 32: c1 = 0x00afaf; c2 = 0x799c65; break;
        case 33: c1 = 0x0da70b; c2 = 0x000000; break;
        case 34: c1 = 0xc1c1c1; c2 = 0x494949; break;
        case 35: c1 = 0x342d27; c2 = 0xa80e0e; break;
        case 36: c1 = 0xea9393; c2 = 0x4c7129; break;
        case 37: c1 = 0x51a03e; c2 = 0x7ebf6e; break;
        case 38: c1 = 0x161616; c2 = 0x000000; break;
        case 39: c1 = 0x6e6e6e; c2 = 0x303030; break;
        case 40: c1 = 0x0c424e; c2 = 0xa80e0e; break;
        case 41: c1 = 0xf9f9f9; c2 = 0xbcbcbc; break;
        case 42: c1 = 0x340000; c2 = 0xfcfc00; break;
        case 43: c1 = 0xf6b201; c2 = 0xfff87e; break;
        case 19: c1 = 0x4c3e30; c2 = 0x0f0f0f; break;
        case 45: c1 = 0x340000; c2 = 0x51a03e; break;
        case 48: c1 = 0x141414; c2 = 0x474d4d; break;
        default: *base = *spot = 0xFFFFFFFFu; return false;
    }
    *base = eggAbgr(c1);
    *spot = eggAbgr(c2);
    return true;
}

static inline unsigned int eggMul(unsigned int a, unsigned int b) {
    unsigned int r = ((a & 0xFF) * (b & 0xFF)) / 255;
    unsigned int g = (((a >> 8) & 0xFF) * ((b >> 8) & 0xFF)) / 255;
    unsigned int bl = (((a >> 16) & 0xFF) * ((b >> 16) & 0xFF)) / 255;
    unsigned int al = (((a >> 24) & 0xFF) * ((b >> 24) & 0xFF)) / 255;
    return (al << 24) | (bl << 16) | (g << 8) | r;
}

#endif
