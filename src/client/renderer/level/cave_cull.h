#ifndef CAVE_CULL_H
#define CAVE_CULL_H

#include <string.h>

enum { CAVE_ALL_OPEN = 0x3F };

static inline void caveLinks(const unsigned short open[256], unsigned char link[6]) {
    unsigned short left[256];
    unsigned short front[256];
    unsigned char stack[256];
    memcpy(left, open, sizeof left);
    memset(front, 0, sizeof front);
    memset(link, 0, 6);
    for (int s = 0; s < 256; s++) while (left[s]) {
        unsigned faces = 0;
        int sp = 0;
        front[s] = (unsigned short)(left[s] & -left[s]);
        stack[sp++] = (unsigned char)s;
        while (sp) {
            const int r = stack[--sp];
            unsigned b = front[r] & left[r], was;
            front[r] = 0;
            if (!b) continue;
            do { was = b; b |= ((b << 1) | (b >> 1)) & left[r]; } while (b != was);
            left[r] = (unsigned short)(left[r] & ~b);
            const int x = r >> 4, z = r & 15;
            if (b & 1) faces |= 1 << 2;
            if (b & 0x8000) faces |= 1 << 3;
            if (x == 0) faces |= 1 << 0; else if (left[r - 16] & b) { if (!front[r - 16]) stack[sp++] = (unsigned char)(r - 16); front[r - 16] |= (unsigned short)b; }
            if (x == 15) faces |= 1 << 1; else if (left[r + 16] & b) { if (!front[r + 16]) stack[sp++] = (unsigned char)(r + 16); front[r + 16] |= (unsigned short)b; }
            if (z == 0) faces |= 1 << 4; else if (left[r - 1] & b) { if (!front[r - 1]) stack[sp++] = (unsigned char)(r - 1); front[r - 1] |= (unsigned short)b; }
            if (z == 15) faces |= 1 << 5; else if (left[r + 1] & b) { if (!front[r + 1]) stack[sp++] = (unsigned char)(r + 1); front[r + 1] |= (unsigned short)b; }
        }
        for (int f = 0; f < 6; f++) if (faces >> f & 1) link[f] |= (unsigned char)faces;
    }
}

enum { CAVE_R = 8, CAVE_W = 2 * CAVE_R + 1, CAVE_H = 8 };

template <class Links>
static void caveWalk(unsigned char seen[CAVE_W][CAVE_W], int r, int eyeSy, Links links) {
    static unsigned char out[CAVE_W][CAVE_W][CAVE_H];
    memset(seen, 0, CAVE_W * CAVE_W);
    const int maxDy = eyeSy > CAVE_H - 1 - eyeSy ? eyeSy : CAVE_H - 1 - eyeSy;
    for (int ax = 0; ax <= r; ax++) for (int sx = ax ? -1 : 1; sx <= 1; sx += 2)
    for (int az = 0; az <= r; az++) for (int sz = az ? -1 : 1; sz <= 1; sz += 2)
    for (int ay = 0; ay <= maxDy; ay++) for (int s = ay ? -1 : 1; s <= 1; s += 2) {
        const int dx = ax * sx, dz = az * sz, sy = eyeSy + ay * s;
        if (sy < 0 || sy >= CAVE_H) continue;
        const int ix = dx + CAVE_R, iz = dz + CAVE_R;
        unsigned in = 0;
        if (ax && (out[ix - sx][iz][sy] >> (sx > 0 ? 1 : 0) & 1)) in |= 1u << (sx > 0 ? 0 : 1);
        if (az && (out[ix][iz - sz][sy] >> (sz > 0 ? 5 : 4) & 1)) in |= 1u << (sz > 0 ? 4 : 5);
        if (ay) {
            const int from = sy - s;
            if (from < 0 || from >= CAVE_H || (out[ix][iz][from] >> (s > 0 ? 3 : 2) & 1)) in |= 1u << (s > 0 ? 2 : 3);
        }
        unsigned o = 0;
        if (!ax && !az && !ay) { in = CAVE_ALL_OPEN; o = CAVE_ALL_OPEN; }
        else if (in) {
            const unsigned char* l = links(dx, dz, sy);
            if (!l) o = CAVE_ALL_OPEN;
            else for (int f = 0; f < 6; f++) if (in >> f & 1) o |= l[f];
        }
        out[ix][iz][sy] = (unsigned char)o;
        if (in) seen[ix][iz] |= (unsigned char)(1u << sy);
    }
}
#endif
