
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#include "minimp3.h"
#include "mpg123.h"

struct mpg123_handle {
    mp3dec_t dec;
    const unsigned char* p = 0; size_t left = 0;
    short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    int n = 0, ch = 2, hz = 44100;
    double at = 0;
    short last[2] = { 0, 0 };
};
mpg123_handle* mpg123_new(const char*, int*) { return new mpg123_handle; }
void mpg123_delete(mpg123_handle* h) { delete h; }
int mpg123_open_feed(mpg123_handle* h) {
    mp3dec_init(&h->dec);
    h->p = 0; h->left = 0; h->n = 0; h->at = 0; h->last[0] = h->last[1] = 0;
    return MPG123_OK;
}
int mpg123_feed(mpg123_handle* h, const unsigned char* d, size_t n) { h->p = d; h->left = n; return MPG123_OK; }

static bool nextFrame(mpg123_handle* h) {
    if (h->n) for (int c = 0; c < 2; c++) h->last[c] = h->pcm[(h->n - 1) * h->ch + (h->ch == 2 ? c : 0)];
    h->at -= h->n;
    h->n = 0;
    while (h->left > 0) {
        mp3dec_frame_info_t i;
        const int got = mp3dec_decode_frame(&h->dec, h->p, h->left > 16384 ? 16384 : (int)h->left, h->pcm, &i);
        if (i.frame_bytes <= 0) return false;
        h->p += i.frame_bytes; h->left -= i.frame_bytes;
        if (got > 0) { h->n = got; h->ch = i.channels; h->hz = i.hz; return true; }
    }
    return false;
}
int mpg123_read(mpg123_handle* h, unsigned char* out, size_t cap, size_t* done) {
    short* o = (short*)out;
    size_t n = 0;
    for (; n + 4 <= cap; n += 4) {
        while (h->at >= h->n) if (!nextFrame(h)) { *done = n; return MPG123_DONE; }
        const int i = (int)(h->at + 1) - 1;
        const float f = (float)(h->at - i);
        for (int c = 0; c < 2; c++) {
            const int k = h->ch == 2 ? c : 0;
            const float a = i < 0 ? h->last[c] : h->pcm[i * h->ch + k];
            const float b = i + 1 < h->n ? h->pcm[(i + 1) * h->ch + k] : a;
            *o++ = (short)(a + (b - a) * f);
        }
        h->at += h->hz / 44100.0;
    }
    *done = n;
    return MPG123_OK;
}
