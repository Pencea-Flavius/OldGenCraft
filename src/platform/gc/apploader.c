
typedef unsigned int u32;
typedef unsigned char u8;

#define RAM32(a) (*(volatile u32*)(a))
static u32 s_head[8] __attribute__((aligned(32)));
static u32 s_dol[64] __attribute__((aligned(32)));
static int s_step = 0;

static void flush(u32 at, u32 n) {
    for (u32 a = at & ~31u; a < at + n; a += 32) __asm__ volatile("dcbf 0,%0; sync; icbi 0,%0" : : "r"(a));
    __asm__ volatile("sync; isync");
}
static void init(void (*report)(const char*, ...)) { s_step = 0; (void)report; }
static int next(void** dst, u32* size, u32* offset) {
    for (;;) {
        const int k = s_step++;
        if (k == 0) { *dst = s_head; *size = 32; *offset = 0x420; return 1; }
        if (k == 1) { flush((u32)s_head, 32); *dst = s_dol; *size = 256; *offset = s_head[0]; return 1; }
        if (k == 2) {
            for (u32 a = s_dol[54], e = a + s_dol[55]; a < e; a++) *(u8*)a = 0;
            flush(s_dol[54], s_dol[55]);
        }
        if (k < 2 + 18) {
            const int i = k - 2;
            if (!s_dol[36 + i]) continue;
            *dst = (void*)s_dol[18 + i]; *size = (s_dol[36 + i] + 31) & ~31u; *offset = s_head[0] + s_dol[i];
            return 1;
        }
        if (k == 20) {
            const u32 n = (s_head[2] + 31) & ~31u, at = (0x81800000u - n) & ~31u;
            RAM32(0x80000034) = at; RAM32(0x80000038) = at; RAM32(0x8000003C) = n;
            *dst = (void*)at; *size = n; *offset = s_head[1];
            return 1;
        }
        return 0;
    }
}
static void* entry(void) {
    for (int i = 0; i < 18; i++) if (s_dol[36 + i]) flush(s_dol[18 + i], s_dol[36 + i]);
    return (void*)s_dol[56];
}
__attribute__((section(".text.start"))) void start(void (**i)(void (*)(const char*, ...)), int (**m)(void**, u32*, u32*), void* (**e)(void)) {
    *i = init; *m = next; *e = entry;
}
