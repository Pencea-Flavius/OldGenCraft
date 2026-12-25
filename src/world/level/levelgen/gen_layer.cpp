#include "world/level/levelgen/gen_layer.h"
#include "world/level/levelgen/gen_biome.h"

#include <stdlib.h>
#include <string.h>
#include <vector>

namespace gen {

IntArena* Layer::arena = 0;

IntArena::~IntArena() { releaseAll(); free(buf); }

int* IntArena::allocate(int n) {
    if (used + n > cap) {
        if (used == 0) {
            int ncap = cap ? cap : 16384;
            while (ncap < n) ncap *= 2;
            int* nb = (int*)malloc((size_t)ncap * sizeof(int));
            if (!nb) return 0;
            free(buf);
            buf = nb;
            cap = ncap;
        } else {
            int* o = (int*)malloc((size_t)n * sizeof(int));
            if (!o) return 0;
            if (nOverflow < MAX_OVERFLOW) overflow[nOverflow++] = o;
            overflowInts += n;
            if (used + overflowInts > peak) peak = used + overflowInts;
            return o;
        }
    }
    int* r = buf + used;
    used += n;
    if (used + overflowInts > peak) peak = used + overflowInts;
    return r;
}

void IntArena::releaseAll() {
    for (int i = 0; i < nOverflow; i++) free(overflow[i]);
    nOverflow = 0;
    overflowInts = 0;
    used = 0;

    if (peak > cap) {
        free(buf);
        buf = (int*)malloc((size_t)peak * sizeof(int));
        cap = buf ? peak : 0;
    }
}

static inline int* alloc(int n) { return Layer::arena->allocate(n); }

static inline long long step(long long s, long long add) {
    unsigned long long u = (unsigned long long)s;
    u *= u * 6364136223846793005ULL + 1442695040888963407ULL;
    u += (unsigned long long)add;
    return (long long)u;
}

Layer::Layer(long long mixup) : parent(0), seed(0), rval(0) {
    seedMixup = mixup;
    seedMixup = step(seedMixup, mixup);
    seedMixup = step(seedMixup, mixup);
    seedMixup = step(seedMixup, mixup);
}

Layer::~Layer() {}

void Layer::init(long long s) {
    seed = s;
    if (parent) parent->init(s);
    seed = step(seed, seedMixup);
    seed = step(seed, seedMixup);
    seed = step(seed, seedMixup);
}

void Layer::initRandom(long long x, long long y) {
    rval = seed;
    rval = step(rval, x);
    rval = step(rval, y);
    rval = step(rval, x);
    rval = step(rval, y);
}

int Layer::nextRandom(int max) {
    int result = (int)((rval >> 24) % max);
    if (result < 0) result += max;
    rval = step(rval, seed);
    return result;
}

namespace {

struct IslandLayer : Layer {
    explicit IslandLayer(long long s) : Layer(s) {}
    int* getArea(int xo, int yo, int w, int h) {
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                initRandom(xo + x, yo + y);
                result[x + y * w] = (nextRandom(10) == 0) ? 1 : 0;
            }

        if (xo > -w && xo <= 0 && yo > -h && yo <= 0) result[-xo + -yo * w] = 1;
        return result;
    }
};

struct ZoomBase : Layer {
    ZoomBase(long long s, Layer* p) : Layer(s) { parent = p; }
    virtual int pick4(int a, int b, int c, int d) = 0;
    int pick2(int a, int b) { return nextRandom(2) == 0 ? a : b; }
    int* getArea(int xo, int yo, int w, int h) {
        int px = xo >> 1, py = yo >> 1;
        int pw = (w >> 1) + 3, ph = (h >> 1) + 3;
        int* p = parent->getArea(px, py, pw, ph);
        int* tmp = alloc((pw * 2) * (ph * 2));
        int ww = (pw << 1);
        for (int y = 0; y < ph - 1; y++) {
            int ry = y << 1;
            int pp = ry * ww;
            int ul = p[(0 + 0) + (y + 0) * pw];
            int dl = p[(0 + 0) + (y + 1) * pw];
            for (int x = 0; x < pw - 1; x++) {
                initRandom((long long)((x + px) << 1), (long long)((y + py) << 1));
                int ur = p[(x + 1) + (y + 0) * pw];
                int dr = p[(x + 1) + (y + 1) * pw];
                tmp[pp] = ul;
                tmp[pp++ + ww] = pick2(ul, dl);
                tmp[pp] = pick2(ul, ur);
                tmp[pp++ + ww] = pick4(ul, ur, dl, dr);
                ul = ur;
                dl = dr;
            }
        }
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            memcpy(result + y * w, tmp + (y + (yo & 1)) * (pw << 1) + (xo & 1), (size_t)w * sizeof(int));
        return result;
    }
};

struct FuzzyZoomLayer : ZoomBase {
    FuzzyZoomLayer(long long s, Layer* p) : ZoomBase(s, p) {}
    int pick4(int a, int b, int c, int d) {
        int s = nextRandom(4);
        if (s == 0) return a;
        if (s == 1) return b;
        if (s == 2) return c;
        return d;
    }
};

struct ZoomLayer : ZoomBase {
    ZoomLayer(long long s, Layer* p) : ZoomBase(s, p) {}
    int pick4(int a, int b, int c, int d) {
        if (b == c && c == d) return b;
        if (a == b && a == c) return a;
        if (a == b && a == d) return a;
        if (a == c && a == d) return a;
        if (a == b && c != d) return a;
        if (a == c && b != d) return a;
        if (a == d && b != c) return a;
        if (b == a && c != d) return b;
        if (b == c && a != d) return b;
        if (b == d && a != c) return b;
        if (c == a && b != d) return c;
        if (c == b && a != d) return c;
        if (c == d && a != b) return c;
        if (d == a && b != c) return c;
        if (d == b && a != c) return c;
        if (d == c && a != b) return c;
        int s = nextRandom(4);
        if (s == 0) return a;
        if (s == 1) return b;
        if (s == 2) return c;
        return d;
    }
};

std::vector<Layer*>* s_owned = 0;
template <class T> T* own(T* l) { if (s_owned) s_owned->push_back(l); return l; }

Layer* zoom(long long seed, Layer* sup, int count) {
    Layer* result = sup;
    for (int i = 0; i < count; i++) result = own(new ZoomLayer(seed + i, result));
    return result;
}

struct AddIslandLayer : Layer {
    AddIslandLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int px = xo - 1, py = yo - 1, pw = w + 2, ph = h + 2;
        int* p = parent->getArea(px, py, pw, ph);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int n1 = p[(x + 0) + (y + 0) * pw];
                int n2 = p[(x + 2) + (y + 0) * pw];
                int n3 = p[(x + 0) + (y + 2) * pw];
                int n4 = p[(x + 2) + (y + 2) * pw];
                int c = p[(x + 1) + (y + 1) * pw];
                initRandom(x + xo, y + yo);
                if (c == 0 && (n1 != 0 || n2 != 0 || n3 != 0 || n4 != 0)) {
                    int odds = 1;
                    int swap = 1;
                    if (n1 != 0 && nextRandom(odds++) == 0) swap = n1;
                    if (n2 != 0 && nextRandom(odds++) == 0) swap = n2;
                    if (n3 != 0 && nextRandom(odds++) == 0) swap = n3;
                    if (n4 != 0 && nextRandom(odds++) == 0) swap = n4;
                    if (nextRandom(3) == 0) result[x + y * w] = swap;
                    else if (swap == BIOME_ICE_FLATS) result[x + y * w] = BIOME_FROZEN_OCEAN;
                    else result[x + y * w] = 0;
                } else if (c > 0 && (n1 == 0 || n2 == 0 || n3 == 0 || n4 == 0)) {
                    if (nextRandom(5) == 0) {
                        if (c == BIOME_ICE_FLATS) result[x + y * w] = BIOME_FROZEN_OCEAN;
                        else result[x + y * w] = 0;
                    } else {
                        result[x + y * w] = c;
                    }
                } else {
                    result[x + y * w] = c;
                }
            }
        return result;
    }
};

struct AddSnowLayer : Layer {
    AddSnowLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int pw = w + 2;
        int* p = parent->getArea(xo - 1, yo - 1, pw, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int c = p[(x + 1) + (y + 1) * pw];
                initRandom(x + xo, y + yo);
                if (c == 0) {
                    result[x + y * w] = 0;
                } else {
                    int r = nextRandom(5);
                    result[x + y * w] = (r == 0) ? BIOME_ICE_FLATS : 1;
                }
            }
        return result;
    }
};

struct AddMushroomIslandLayer : Layer {
    AddMushroomIslandLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int pw = w + 2;
        int* p = parent->getArea(xo - 1, yo - 1, pw, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int n1 = p[(x + 0) + (y + 0) * pw];
                int n2 = p[(x + 2) + (y + 0) * pw];
                int n3 = p[(x + 0) + (y + 2) * pw];
                int n4 = p[(x + 2) + (y + 2) * pw];
                int c = p[(x + 1) + (y + 1) * pw];
                initRandom(x + xo, y + yo);
                if (c == 0 && (n1 == 0 && n2 == 0 && n3 == 0 && n4 == 0) && nextRandom(100) == 0)
                    result[x + y * w] = BIOME_MUSHROOM_ISLAND;
                else
                    result[x + y * w] = c;
            }
        return result;
    }
};

struct GrowMushroomIslandLayer : Layer {
    GrowMushroomIslandLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int pw = w + 2;
        int* p = parent->getArea(xo - 1, yo - 1, pw, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int n1 = p[(x + 0) + (y + 0) * pw];
                int n2 = p[(x + 2) + (y + 0) * pw];
                int n3 = p[(x + 0) + (y + 2) * pw];
                int n4 = p[(x + 2) + (y + 2) * pw];
                int c = p[(x + 1) + (y + 1) * pw];
                if (n1 == BIOME_MUSHROOM_ISLAND || n2 == BIOME_MUSHROOM_ISLAND ||
                    n3 == BIOME_MUSHROOM_ISLAND || n4 == BIOME_MUSHROOM_ISLAND)
                    result[x + y * w] = BIOME_MUSHROOM_ISLAND;
                else
                    result[x + y * w] = c;
            }
        return result;
    }
};

struct RiverInitLayer : Layer {
    RiverInitLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int* b = parent->getArea(xo, yo, w, h);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                initRandom(x + xo, y + yo);
                result[x + y * w] = b[x + y * w] > 0 ? nextRandom(2) + 2 : 0;
            }
        return result;
    }
};

struct RiverLayer : Layer {
    RiverLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int pw = w + 2;
        int* p = parent->getArea(xo - 1, yo - 1, pw, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int l = p[(x + 0) + (y + 1) * pw];
                int r = p[(x + 2) + (y + 1) * pw];
                int u = p[(x + 1) + (y + 0) * pw];
                int d = p[(x + 1) + (y + 2) * pw];
                int c = p[(x + 1) + (y + 1) * pw];
                if (c == 0 || (l == 0 || r == 0 || u == 0 || d == 0) || c != l || c != u || c != r || c != d)
                    result[x + y * w] = BIOME_RIVER;
                else
                    result[x + y * w] = -1;
            }
        return result;
    }
};

struct SmoothLayer : Layer {
    SmoothLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int pw = w + 2;
        int* p = parent->getArea(xo - 1, yo - 1, pw, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int l = p[(x + 0) + (y + 1) * pw];
                int r = p[(x + 2) + (y + 1) * pw];
                int u = p[(x + 1) + (y + 0) * pw];
                int d = p[(x + 1) + (y + 2) * pw];
                int c = p[(x + 1) + (y + 1) * pw];
                if (l == r && u == d) {
                    initRandom((x + xo), (y + yo));
                    if (nextRandom(2) == 0) c = l;
                    else c = u;
                } else {
                    if (l == r) c = l;
                    if (u == d) c = u;
                }
                result[x + y * w] = c;
            }
        return result;
    }
};

struct BiomeInitLayer : Layer {
    BiomeInitLayer(long long s, Layer* p) : Layer(s) { parent = p; }

    int* getArea(int xo, int yo, int w, int h) {
        static const int kStart[7] = { BIOME_DESERT, BIOME_FOREST, BIOME_EXTREME_HILLS,
                                       BIOME_SWAMPLAND, BIOME_PLAINS, BIOME_TAIGA, BIOME_JUNGLE };
        int* b = parent->getArea(xo, yo, w, h);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                initRandom(x + xo, y + yo);
                int old = b[x + y * w];
                if (old == 0) {
                    result[x + y * w] = 0;
                } else if (old == BIOME_MUSHROOM_ISLAND) {
                    result[x + y * w] = old;
                } else if (old == 1) {
                    result[x + y * w] = kStart[nextRandom(7)];
                } else {
                    int isTaiga = kStart[nextRandom(7)];
                    result[x + y * w] = (isTaiga == BIOME_TAIGA) ? isTaiga : BIOME_ICE_FLATS;
                }
            }
        return result;
    }
};

struct RegionHillsLayer : Layer {
    RegionHillsLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int* b = parent->getArea(xo - 1, yo - 1, w + 2, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                initRandom(x + xo, y + yo);
                int old = b[(x + 1) + (y + 1) * (w + 2)];
                if (nextRandom(3) == 0) {
                    int next = old;
                    if (old == BIOME_DESERT) next = BIOME_DESERT_HILLS;
                    else if (old == BIOME_FOREST) next = BIOME_FOREST_HILLS;
                    else if (old == BIOME_TAIGA) next = BIOME_TAIGA_HILLS;
                    else if (old == BIOME_PLAINS) next = BIOME_FOREST;
                    else if (old == BIOME_ICE_FLATS) next = BIOME_ICE_MOUNTAINS;
                    else if (old == BIOME_JUNGLE) next = BIOME_JUNGLE_HILLS;
                    if (next == old) {
                        result[x + y * w] = old;
                    } else {
                        int _n = b[(x + 1) + (y + 1 - 1) * (w + 2)];
                        int _e = b[(x + 1 + 1) + (y + 1) * (w + 2)];
                        int _w = b[(x + 1 - 1) + (y + 1) * (w + 2)];
                        int _s = b[(x + 1) + (y + 1 + 1) * (w + 2)];
                        result[x + y * w] = (_n == old && _e == old && _w == old && _s == old) ? next : old;
                    }
                } else {
                    result[x + y * w] = old;
                }
            }
        return result;
    }
};

struct ShoreLayer : Layer {
    ShoreLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int* b = parent->getArea(xo - 1, yo - 1, w + 2, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                initRandom(x + xo, y + yo);
                int old = b[(x + 1) + (y + 1) * (w + 2)];
                int _n = b[(x + 1) + (y + 1 - 1) * (w + 2)];
                int _e = b[(x + 1 + 1) + (y + 1) * (w + 2)];
                int _w = b[(x + 1 - 1) + (y + 1) * (w + 2)];
                int _s = b[(x + 1) + (y + 1 + 1) * (w + 2)];
                bool oceanNext = _n == BIOME_OCEAN || _e == BIOME_OCEAN || _w == BIOME_OCEAN || _s == BIOME_OCEAN;
                if (old == BIOME_MUSHROOM_ISLAND) {
                    result[x + y * w] = oceanNext ? BIOME_MUSHROOM_SHORE : old;
                } else if (old != BIOME_OCEAN && old != BIOME_RIVER && old != BIOME_SWAMPLAND && old != BIOME_EXTREME_HILLS) {
                    result[x + y * w] = oceanNext ? BIOME_BEACH : old;
                } else if (old == BIOME_EXTREME_HILLS) {
                    bool edge = _n != BIOME_EXTREME_HILLS || _e != BIOME_EXTREME_HILLS ||
                                _w != BIOME_EXTREME_HILLS || _s != BIOME_EXTREME_HILLS;
                    result[x + y * w] = edge ? BIOME_EXTREME_HILLS_EDGE : old;
                } else {
                    result[x + y * w] = old;
                }
            }
        return result;
    }
};

struct SwampRiversLayer : Layer {
    SwampRiversLayer(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        int* b = parent->getArea(xo - 1, yo - 1, w + 2, h + 2);
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                initRandom(x + xo, y + yo);
                int old = b[(x + 1) + (y + 1) * (w + 2)];
                if ((old == BIOME_SWAMPLAND && nextRandom(6) == 0) ||
                    ((old == BIOME_JUNGLE || old == BIOME_JUNGLE_HILLS) && nextRandom(8) == 0))
                    result[x + y * w] = BIOME_RIVER;
                else
                    result[x + y * w] = old;
            }
        return result;
    }
};

struct RiverMixerLayer : Layer {
    Layer* biomes;
    Layer* rivers;
    RiverMixerLayer(long long s, Layer* b, Layer* r) : Layer(s), biomes(b), rivers(r) {}
    void init(long long seed) {
        biomes->init(seed);
        rivers->init(seed);
        Layer::init(seed);
    }
    int* getArea(int xo, int yo, int w, int h) {
        int* b = biomes->getArea(xo, yo, w, h);
        int* r = rivers->getArea(xo, yo, w, h);
        int* result = alloc(w * h);
        for (int i = 0; i < w * h; i++) {
            if (b[i] == BIOME_OCEAN) {
                result[i] = b[i];
            } else if (r[i] >= 0) {
                if (b[i] == BIOME_ICE_FLATS) result[i] = BIOME_FROZEN_RIVER;

                else if (b[i] == BIOME_MUSHROOM_ISLAND || b[i] == BIOME_MUSHROOM_SHORE) result[i] = BIOME_MUSHROOM_ISLAND;
                else result[i] = r[i];
            } else {
                result[i] = b[i];
            }
        }
        return result;
    }
};

struct VoronoiZoom : Layer {
    VoronoiZoom(long long s, Layer* p) : Layer(s) { parent = p; }
    int* getArea(int xo, int yo, int w, int h) {
        xo -= 2;
        yo -= 2;
        const int bits = 2, ss = 1 << bits;
        const int PX = 2560, CELL = ss * PX;
        int px = xo >> bits, py = yo >> bits;
        int pw = (w >> bits) + 3, ph = (h >> bits) + 3;
        int* p = parent->getArea(px, py, pw, ph);
        int ww = pw << bits, hh = ph << bits;
        int* tmp = alloc(ww * hh);
        for (int y = 0; y < ph - 1; y++) {
            int ul = p[(0 + 0) + (y + 0) * pw];
            int dl = p[(0 + 0) + (y + 1) * pw];
            for (int x = 0; x < pw - 1; x++) {
                initRandom((long long)((x + px) << bits), (long long)((y + py) << bits));
                const int x0 = 9 * (nextRandom(1024) - 512);
                const int y0 = 9 * (nextRandom(1024) - 512);
                initRandom((long long)((x + px + 1) << bits), (long long)((y + py) << bits));
                const int x1 = 9 * (nextRandom(1024) - 512) + CELL;
                const int y1 = 9 * (nextRandom(1024) - 512);
                initRandom((long long)((x + px) << bits), (long long)((y + py + 1) << bits));
                const int x2 = 9 * (nextRandom(1024) - 512);
                const int y2 = 9 * (nextRandom(1024) - 512) + CELL;
                initRandom((long long)((x + px + 1) << bits), (long long)((y + py + 1) << bits));
                const int x3 = 9 * (nextRandom(1024) - 512) + CELL;
                const int y3 = 9 * (nextRandom(1024) - 512) + CELL;
                int ur = p[(x + 1) + (y + 0) * pw];
                int dr = p[(x + 1) + (y + 1) * pw];
                for (int yy = 0; yy < ss; yy++) {
                    int pp = ((y << bits) + yy) * ww + ((x << bits));
                    const int Y = yy * PX;
                    for (int xx = 0; xx < ss; xx++) {
                        const int X = xx * PX;
                        const int d0 = (Y - y0) * (Y - y0) + (X - x0) * (X - x0);
                        const int d1 = (Y - y1) * (Y - y1) + (X - x1) * (X - x1);
                        const int d2 = (Y - y2) * (Y - y2) + (X - x2) * (X - x2);
                        const int d3 = (Y - y3) * (Y - y3) + (X - x3) * (X - x3);
                        if (d0 < d1 && d0 < d2 && d0 < d3) tmp[pp++] = ul;
                        else if (d1 < d0 && d1 < d2 && d1 < d3) tmp[pp++] = ur;
                        else if (d2 < d0 && d2 < d1 && d2 < d3) tmp[pp++] = dl;
                        else tmp[pp++] = dr;
                    }
                }
                ul = ur;
                dl = dr;
            }
        }
        int* result = alloc(w * h);
        for (int y = 0; y < h; y++)
            memcpy(result + y * w, tmp + (y + (yo & (ss - 1))) * (pw << bits) + (xo & (ss - 1)),
                   (size_t)w * sizeof(int));
        return result;
    }
};

}

void getDefaultLayers(long long seed, Layer** biomeOut, Layer** zoomedOut) {
    s_owned = new std::vector<Layer*>();
    Layer* islandLayer = own(new IslandLayer(1));
    islandLayer = own(new FuzzyZoomLayer(2000, islandLayer));
    islandLayer = own(new AddIslandLayer(1, islandLayer));
    islandLayer = own(new ZoomLayer(2001, islandLayer));
    islandLayer = own(new AddIslandLayer(2, islandLayer));
    islandLayer = own(new AddSnowLayer(2, islandLayer));
    islandLayer = own(new ZoomLayer(2002, islandLayer));
    islandLayer = own(new AddIslandLayer(3, islandLayer));
    islandLayer = own(new ZoomLayer(2003, islandLayer));
    islandLayer = own(new AddIslandLayer(4, islandLayer));

    const int zoomLevel = 4;

    Layer* riverLayer = islandLayer;
    riverLayer = zoom(1000, riverLayer, 0);
    riverLayer = own(new RiverInitLayer(100, riverLayer));
    riverLayer = zoom(1000, riverLayer, zoomLevel + 2);
    riverLayer = own(new RiverLayer(1, riverLayer));
    riverLayer = own(new SmoothLayer(1000, riverLayer));

    Layer* biomeLayer = islandLayer;
    biomeLayer = zoom(1000, biomeLayer, 0);
    biomeLayer = own(new BiomeInitLayer(200, biomeLayer));
    biomeLayer = zoom(1000, biomeLayer, 2);
    biomeLayer = own(new RegionHillsLayer(1000, biomeLayer));
    for (int i = 0; i < zoomLevel; i++) {
        biomeLayer = own(new ZoomLayer(1000 + i, biomeLayer));
        if (i == 0) biomeLayer = own(new AddIslandLayer(3, biomeLayer));
        if (i == 0) biomeLayer = own(new AddMushroomIslandLayer(5, biomeLayer));
        if (i == 1) {
            biomeLayer = own(new GrowMushroomIslandLayer(5, biomeLayer));
            biomeLayer = own(new ShoreLayer(1000, biomeLayer));
            biomeLayer = own(new SwampRiversLayer(1000, biomeLayer));
        }
    }
    biomeLayer = own(new SmoothLayer(1000, biomeLayer));
    biomeLayer = own(new RiverMixerLayer(100, biomeLayer, riverLayer));
    Layer* zoomedLayer = own(new VoronoiZoom(10, biomeLayer));

    biomeLayer->init(seed);
    zoomedLayer->init(seed);
    *biomeOut = biomeLayer;
    *zoomedOut = zoomedLayer;
}

void deleteLayers(Layer*, Layer*) {
    if (!s_owned) return;
    for (size_t i = 0; i < s_owned->size(); i++) delete (*s_owned)[i];
    delete s_owned;
    s_owned = 0;
}

}
