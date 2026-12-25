
#ifndef MCPSP_LEVELGEN_GEN_LAYER_H
#define MCPSP_LEVELGEN_GEN_LAYER_H

namespace gen {

class IntArena {
public:
    IntArena() : buf(0), cap(0), used(0), peak(0), nOverflow(0), overflowInts(0) {}
    ~IntArena();
    int* allocate(int n);
    void releaseAll();
    int peakInts() const { return peak; }
private:
    enum { MAX_OVERFLOW = 64 };
    int* buf;
    int cap, used, peak;
    int* overflow[MAX_OVERFLOW];
    int nOverflow, overflowInts;
};

class Layer {
public:
    explicit Layer(long long seedMixup);
    virtual ~Layer();
    virtual void init(long long seed);
    virtual int* getArea(int xo, int yo, int w, int h) = 0;
    static IntArena* arena;
protected:
    Layer* parent;
    void initRandom(long long x, long long y);
    int nextRandom(int max);
private:
    long long seed, rval, seedMixup;
};

void getDefaultLayers(long long seed, Layer** biomeLayer, Layer** zoomedLayer);
void deleteLayers(Layer* biomeLayer, Layer* zoomedLayer);

}

#endif
