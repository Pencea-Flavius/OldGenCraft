
#pragma once
#include <cstring>

struct NetStream {
    enum { HEAD = 13, DATA = 1400, RING = 8 * 1024, RESEND_US = 60 * 1000 };
    enum Kind { SYN = 1, ACK, SAY, FIN };
    unsigned short call;
    bool caller, talking, gone;
    bool owe;
    unsigned int una, next, end;
    unsigned int got, read;
    unsigned int room;
    unsigned int sentAt;
    unsigned char out[RING], in[RING];

    void start(bool calls, unsigned short id) { memset(this, 0, sizeof *this); caller = calls; call = id; room = RING; sentAt = 0u - RESEND_US; }
    static void copyIn(unsigned char* ring, unsigned int at, const unsigned char* d, int n) { for (int i = 0; i < n; i++) ring[(at + i) & (RING - 1)] = d[i]; }
    int send(const void* d, int n) {
        const int free = RING - (int)(end - una);
        if (n > free) n = free;
        copyIn(out, end, (const unsigned char*)d, n);
        end += n;
        return n;
    }
    int recv(void* d, int n) {
        const int there = (int)(got - read);
        if (n > there) n = there;
        for (int i = 0; i < n; i++) ((unsigned char*)d)[i] = in[(read + i) & (RING - 1)];
        if (n && RING - there < DATA * 2) owe = true;
        read += n;
        return n;
    }
    int pack(unsigned char* b, int kind, unsigned int seq, int n) {
        const unsigned int space = RING - (got - read);
        const unsigned int v[2] = { seq, got };
        b[0] = (unsigned char)kind; b[1] = (unsigned char)call; b[2] = (unsigned char)(call >> 8);
        for (int k = 0; k < 2; k++) for (int i = 0; i < 4; i++) b[3 + k * 4 + i] = (unsigned char)(v[k] >> (8 * i));
        b[11] = (unsigned char)space; b[12] = (unsigned char)(space >> 8);
        for (int i = 0; i < n; i++) b[HEAD + i] = out[(seq + i) & (RING - 1)];
        owe = false;
        return HEAD + n;
    }

    bool heard(const unsigned char* b, int n, unsigned int now) {
        if (n < HEAD || n > HEAD + DATA) return false;
        const unsigned short id = (unsigned short)(b[1] | b[2] << 8);
        unsigned int v[2] = { 0, 0 };
        for (int k = 0; k < 2; k++) for (int i = 0; i < 4; i++) v[k] |= (unsigned int)b[3 + k * 4 + i] << (8 * i);
        if (b[0] == SYN) {
            if (caller) return false;
            const bool fresh = !talking || gone || id != call;
            if (fresh) { start(false, id); talking = true; }
            owe = true;
            return fresh;
        }
        if (id != call || gone || (!caller && !talking)) return false;
        if (b[0] == FIN) { gone = true; return false; }
        if (b[0] != ACK && b[0] != SAY) return false;
        talking = true;
        if (v[1] - una <= end - una) {
            if (v[1] != una) { una = v[1]; sentAt = now; }
            if ((int)(next - una) < 0) next = una;
            room = b[11] | b[12] << 8;
        }
        const int len = n - HEAD;
        if (len) {
            owe = true;
            const unsigned int skip = got - v[0];
            if (skip < (unsigned int)len && len - skip <= RING - (got - read)) { copyIn(in, got, b + HEAD + skip, len - (int)skip); got += len - skip; }
        }
        return false;
    }

    int toSend(unsigned char* b, unsigned int now) {
        if (gone) return 0;
        if (caller && !talking) {
            if (now - sentAt < RESEND_US) return 0;
            sentAt = now;
            return pack(b, SYN, 0, 0);
        }
        if (!talking) return 0;
        if (next != una && now - sentAt >= RESEND_US) { next = una; sentAt = now; }
        const unsigned int most = room ? room : una != end && next == una && now - sentAt >= RESEND_US ? 1 : 0;
        int n = (int)(end - next);
        if (n > (int)(una + most - next)) n = (int)(una + most - next);
        if (n > DATA) n = DATA;
        if (n > 0) {
            if (next == una) sentAt = now;
            const int len = pack(b, SAY, next, n);
            next += n;
            return len;
        }
        return owe ? pack(b, ACK, next, 0) : 0;
    }
};
