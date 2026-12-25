
#pragma once
#include <stddef.h>

class MeshPool {
    struct Block { unsigned size, prev; bool used; };
    enum { H = 64 };
    unsigned char* base; unsigned cap;
    Block* at(unsigned o) const { return (Block*)(base + o); }
public:
    MeshPool(void* mem, unsigned bytes) : base((unsigned char*)mem), cap(bytes & ~63u) {
        Block* b = at(0); b->size = cap; b->prev = 0; b->used = false;
    }
    bool owns(const void* p) const { return (const unsigned char*)p >= base && (const unsigned char*)p < base + cap; }
    void* alloc(size_t n) {
        if (n > cap) return 0;
        const unsigned need = (((unsigned)n + 63) & ~63u) + H;
        Block* best = 0;
        for (unsigned o = 0; o < cap; o += at(o)->size) {
            Block* b = at(o);
            if (b->used || b->size < need || (best && b->size >= best->size)) continue;
            best = b;
            if (b->size == need) break;
        }
        if (!best) return 0;
        const unsigned o = (unsigned)((unsigned char*)best - base), rest = best->size - need;
        if (rest > H) {
            best->size = need;
            Block* r = at(o + need);
            r->size = rest; r->prev = need; r->used = false;
            if (o + need + rest < cap) at(o + need + rest)->prev = rest;
        }
        best->used = true;
        return (unsigned char*)best + H;
    }
    void free(void* p) {
        unsigned o = (unsigned)((unsigned char*)p - base) - H;
        Block* b = at(o);
        b->used = false;
        if (o + b->size < cap && !at(o + b->size)->used) b->size += at(o + b->size)->size;
        if (b->prev && !at(o - b->prev)->used) { o -= b->prev; at(o)->size += b->size; b = at(o); }
        if (o + b->size < cap) at(o + b->size)->prev = b->size;
    }
    void stats(unsigned* used, unsigned* largest) const {
        *used = *largest = 0;
        for (unsigned o = 0; o < cap; o += at(o)->size) {
            if (at(o)->used) *used += at(o)->size;
            else if (at(o)->size > *largest) *largest = at(o)->size;
        }
    }
};
