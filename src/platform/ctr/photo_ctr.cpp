
#include "platform/ctr/photo_ctr.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>

namespace {

const unsigned char ZIG[64] = {
    0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63 };
const unsigned char QUANT[2][64] = { {
    16,11,10,16,24,40,51,61,12,12,14,19,26,58,60,55,14,13,16,24,40,57,69,56,14,17,22,29,51,87,80,62,
    18,22,37,56,68,109,103,77,24,35,55,64,81,104,113,92,49,64,78,87,103,121,120,101,72,92,95,98,112,100,103,99 }, {
    17,18,24,47,99,99,99,99,18,21,26,66,99,99,99,99,24,26,56,99,99,99,99,99,47,66,99,99,99,99,99,99,
    99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99 } };
struct Huff { unsigned char count[16]; const unsigned char* sym; int n; };
const unsigned char DC_SYM[12] = { 0,1,2,3,4,5,6,7,8,9,10,11 };
const unsigned char AC_Y[162] = {
    0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,
    0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
    0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,
    0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
    0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,
    0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
    0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa };
const unsigned char AC_C[162] = {
    0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,
    0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
    0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,
    0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
    0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,
    0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
    0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa };
const Huff HUFF[4] = {
    { { 0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0 }, DC_SYM, 12 }, { { 0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d }, AC_Y, 162 },
    { { 0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0 }, DC_SYM, 12 }, { { 0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77 }, AC_C, 162 } };

struct Writer {
    FILE* f;
    unsigned short code[4][256];
    unsigned char len[4][256], q[2][64];
    float cosT[8][8];
    unsigned int acc; int bits;
    void put(int b) { fputc(b, f); }
    void put2(int v) { put(v >> 8 & 255); put(v & 255); }
    void emit(unsigned int v, int n) {
        acc = acc << n | (v & ((1u << n) - 1)); bits += n;
        while (bits >= 8) { const int b = acc >> (bits - 8) & 255; put(b); if (b == 255) put(0); bits -= 8; }
    }
    void value(int table, int run, int v) {
        int n = 0;
        for (int a = v < 0 ? -v : v; a; a >>= 1) n++;
        emit(code[table][run << 4 | n], len[table][run << 4 | n]);
        if (n) emit(v < 0 ? v - 1 : v, n);
    }
    void block(const float* in, int kind, int& dc) {
        float t[64];
        int out[64];
        for (int y = 0; y < 8; y++) for (int u = 0; u < 8; u++) {
            float s = 0;
            for (int x = 0; x < 8; x++) s += in[y * 8 + x] * cosT[u][x];
            t[y * 8 + u] = s;
        }
        for (int i = 0; i < 64; i++) {
            const int u = ZIG[i] & 7, v = ZIG[i] >> 3;
            float s = 0;
            for (int y = 0; y < 8; y++) s += t[y * 8 + u] * cosT[v][y];
            out[i] = (int)floorf(s / q[kind][ZIG[i]] + 0.5f);
        }
        value(kind * 2, 0, out[0] - dc); dc = out[0];
        int last = 63, run = 0;
        while (last > 0 && !out[last]) last--;
        for (int i = 1; i <= last; i++) {
            if (!out[i]) { run++; continue; }
            for (; run > 15; run -= 16) emit(code[kind * 2 + 1][0xF0], len[kind * 2 + 1][0xF0]);
            value(kind * 2 + 1, run, out[i]); run = 0;
        }
        if (last < 63) emit(code[kind * 2 + 1][0], len[kind * 2 + 1][0]);
    }
};

int exif(unsigned char* e, int w, int h) {
    char when[20] = "2001:01:01 00:00:00";
    const time_t now = time(0);
    if (const tm* t = localtime(&now)) strftime(when, sizeof when, "%Y:%m:%d %H:%M:%S", t);
    int n = 0;
    auto p2 = [&](int v) { e[n++] = (unsigned char)(v >> 8); e[n++] = (unsigned char)v; };
    auto p4 = [&](int v) { p2(v >> 16); p2(v & 0xFFFF); };
    const struct { int tag; const char* s; int len; } text[4] = { { 0x010F, "Nintendo", 10 }, { 0x0110, "Nintendo 3DS", 14 }, { 0x0131, "00204", 6 }, { 0x0132, when, 20 } };
    memcpy(e, "Exif\0\0MM\0\x2a\0\0\0\x08", 14); n = 14;
    int at = 8 + 2 + 5 * 12 + 4;
    p2(5);
    for (auto& t : text) { p2(t.tag); p2(2); p4(t.len); p4(at); at += t.len; }
    p2(0x8769); p2(4); p4(1); p4(at);
    p4(0);
    for (auto& t : text) { memset(e + n, 0, t.len); memcpy(e + n, t.s, strlen(t.s)); n += t.len; }
    p2(4);
    p2(0x9000); p2(7); p4(4); memcpy(e + n, "0220", 4); n += 4;
    p2(0x9003); p2(2); p4(20); p4(at + 2 + 4 * 12 + 4);
    p2(0xA002); p2(4); p4(1); p4(w);
    p2(0xA003); p2(4); p4(1); p4(h);
    p4(0);
    memcpy(e + n, when, 20);
    return n + 20;
}

bool nextName(char* path, int cap) {
    int folder = 100, number = 0, a, b;
    char ext[8], dir[32];
    mkdir("sdmc:/DCIM", 0777);
    if (DIR* d = opendir("sdmc:/DCIM")) {
        while (dirent* e = readdir(d)) if (sscanf(e->d_name, "%3dNIN%2d", &a, &b) == 2 && b == 3 && a > folder && a <= 999) folder = a;
        closedir(d);
    } else return false;
    snprintf(dir, sizeof dir, "sdmc:/DCIM/%03dNIN03", folder);
    if (DIR* d = opendir(dir)) {
        while (dirent* e = readdir(d)) if (sscanf(e->d_name, "HNI_%4d.%3s", &a, ext) == 2 && a > number) number = a;
        closedir(d);
    }
    if (number >= 100) {
        if (folder == 999) return false;
        number = 0;
        snprintf(dir, sizeof dir, "sdmc:/DCIM/%03dNIN03", folder + 1);
    }
    mkdir(dir, 0777);
    snprintf(path, cap, "%s/HNI_%04d.JPG", dir, number + 1);
    return true;
}
}

bool photoJpeg(const char* path, const unsigned char* px, int w, int h) {
    static Writer j;
    j.f = fopen(path, "wb");
    if (!j.f) return false;
    j.acc = 0; j.bits = 0;
    for (int t = 0; t < 4; t++)
        for (int n = 0, code = 0, k = 0; n < 16; n++, code <<= 1)
            for (int i = 0; i < HUFF[t].count[n]; i++, k++) { j.code[t][HUFF[t].sym[k]] = (unsigned short)code++; j.len[t][HUFF[t].sym[k]] = (unsigned char)(n + 1); }
    for (int u = 0; u < 8; u++) for (int x = 0; x < 8; x++) j.cosT[u][x] = cosf((2 * x + 1) * u * 3.14159265f / 16) * (u ? 0.5f : 0.35355339f);

    unsigned char e[256];
    const int en = exif(e, w, h);
    j.put2(0xFFD8);
    j.put2(0xFFE1); j.put2(en + 2); fwrite(e, 1, en, j.f);
    for (int t = 0; t < 2; t++) {
        j.put2(0xFFDB); j.put2(67); j.put(t);
        for (int i = 0; i < 64; i++) { const int v = (QUANT[t][i] * 20 + 50) / 100; j.q[t][i] = (unsigned char)(v < 1 ? 1 : v); }
        for (int i = 0; i < 64; i++) j.put(j.q[t][ZIG[i]]);
    }
    j.put2(0xFFC0); j.put2(17); j.put(8); j.put2(h); j.put2(w); j.put(3);
    j.put(1); j.put(0x22); j.put(0); j.put(2); j.put(0x11); j.put(1); j.put(3); j.put(0x11); j.put(1);
    for (int t = 0; t < 4; t++) {
        j.put2(0xFFC4); j.put2(19 + HUFF[t].n); j.put((t & 1) << 4 | t >> 1);
        fwrite(HUFF[t].count, 1, 16, j.f); fwrite(HUFF[t].sym, 1, HUFF[t].n, j.f);
    }
    j.put2(0xFFDA); j.put2(12); j.put(3); j.put(1); j.put(0); j.put(2); j.put(0x11); j.put(3); j.put(0x11); j.put(0); j.put(63); j.put(0);

    int dc[3] = { 0, 0, 0 };
    for (int my = 0; my < h; my += 16) for (int mx = 0; mx < w; mx += 16) {
        float lum[4][64], col[2][64];
        memset(col, 0, sizeof col);
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            const unsigned char* p = px + ((my + y < h ? my + y : h - 1) * w + (mx + x < w ? mx + x : w - 1)) * 3;
            const float r = p[0], g = p[1], b = p[2];
            lum[(y >> 3) * 2 + (x >> 3)][(y & 7) * 8 + (x & 7)] = 0.299f * r + 0.587f * g + 0.114f * b - 128;
            const int c = (y >> 1) * 8 + (x >> 1);
            col[0][c] += (-0.168736f * r - 0.331264f * g + 0.5f * b) * 0.25f;
            col[1][c] += (0.5f * r - 0.418688f * g - 0.081312f * b) * 0.25f;
        }
        for (int i = 0; i < 4; i++) j.block(lum[i], 0, dc[0]);
        j.block(col[0], 1, dc[1]);
        j.block(col[1], 1, dc[2]);
    }
    j.emit(0x7F, 7);
    j.put2(0xFFD9);
    const bool ok = !ferror(j.f);
    if (fclose(j.f) == 0 && ok) return true;
    remove(path);
    return false;
}

bool photoToAlbum(const unsigned char* px, int w, int h) {
    char path[64];
    return nextName(path, sizeof path) && photoJpeg(path, px, w, h);
}
