#include "platform/audio/sound.h"

#include <pspkernel.h>
#include <pspaudio.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <ctime>
#include <malloc.h>

#include "platform/path.h"
#include "world/level/dimension.h"
#include <pspmp3.h>
#include <psputility.h>

#define SAMPLE_RATE   44100
#define SAMPLE_COUNT   1024
#define MAX_VOICES       16

#define NAME_LEN         24
#define PACK_MAGIC 0x4753434DU
#define MUSIC_MAGIC 0x34554D4DU

#define SOUND_DIAG 0
#if SOUND_DIAG
#include <cstdarg>
#include <pspiofilemgr.h>
static int g_slogLines = 0;
static char g_slogPath[320];
#define SLOG_MAX 300
static void slog(const char* fmt, ...) {
    if (!g_slogPath[0] || g_slogLines >= SLOG_MAX) return;
    g_slogLines++;
    char line[256];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line) - 2, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof(line) - 2) n = (int)sizeof(line) - 2;
    line[n++] = '\n';
    SceUID fd = sceIoOpen(g_slogPath, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd < 0) return;
    sceIoWrite(fd, line, n);
    sceIoClose(fd);
}
#else
static inline void slog(const char*, ...) {}
#endif

struct Entry {
    char         name[NAME_LEN];
    unsigned int offset;
    unsigned int frames;
};

struct Voice {
    const signed char* frames;
    unsigned int frameCount;

    unsigned int frame;
    unsigned int frac;
    unsigned int step;
    int          vol;
    unsigned char cat;
    short        entry;
    bool         loop;
    volatile int playing;
};

static Entry*             g_index;
static int                g_count;
static unsigned int       g_srcRate = 22050;

static signed char*       g_sfxArena;
static unsigned int       g_sfxArenaBytes;
static unsigned int       g_sfxTop;
static int*               g_sfxAt;
static short*             g_sfxFifo;
static int                g_sfxFifoHead, g_sfxFifoN;
static unsigned int       g_pcmBase;

static char               g_packPath[320];

#ifdef __psp__
#include <pspiofilemgr.h>
#include "world/level/storage/chunk_storage.h"
static SceUID             g_sfxFd = -1;
#else
static FILE*              g_sfxFile;
#endif
static volatile int       g_sfxReopen;

struct SfxReq { short entry; unsigned char cat; float volume, pitch; bool loop; };
#define SFX_QUEUE 32
static SfxReq             g_sfxQ[SFX_QUEUE];
static volatile int       g_sfxQHead, g_sfxQTail;
static SceUID             g_sfxLock = -1, g_sfxWake = -1;
static int                g_sfxThid = -1;
static volatile int       g_sfxQuit;
static void sfxQueue(int entry, int cat, float volume, float pitch, bool loop = false);
static void sfxClose(void);
static Voice              g_voices[MAX_VOICES];
static int                g_channel = -1;

extern volatile bool      g_guDialogActive;
static float              g_master  = 1.0f;

static float              g_catVol[SND_CAT_COUNT];
static struct CatVolDefaults {
    CatVolDefaults() { for (int i = 0; i < SND_CAT_COUNT; i++) g_catVol[i] = 1.0f; }
} g_catVolDefaults;

static Entry*             g_caveIndex;
static int                g_caveCount;
static unsigned int       g_caveRate;
static unsigned int       g_cavePcmBase;
static unsigned int       g_caveMaxFrames;
static signed char*       g_caveBuf;
static char               g_cavePath[320];

#define MUSIC_HALF_SAMPLES 16384
#define MUSIC_IN_BUF       (16 * 1024)
#define MUSIC_PCM_BUF      (9216)
static Entry*             g_musIndex;
static int                g_musCount;
static unsigned int       g_musRate;

enum { MUS_PACKS = 3 };
static unsigned char*     g_musPack;
static char               g_musPaths[MUS_PACKS][320];
static int                g_musPackN;
static bool*              g_musHeard;

static Entry*             g_cdIndex;
static int                g_cdCount;
static unsigned int       g_cdPcmBase;
static char               g_cdPath[320];
static volatile int       g_cdPending = -1;
static volatile int       g_cdPlaying = -1;
static volatile int       g_cdGain = 4096;
static float              g_cdX, g_cdY, g_cdZ;
static bool               g_musResource;

static short*             g_musBuf;
static volatile int       g_musReady[2];
static volatile int       g_musPlaying;
static volatile int       g_musEnded;
static int                g_musHalf;
static unsigned int       g_musPos;
static unsigned int       g_musFilled;

static FILE*              g_musFile;
static unsigned int       g_musNextAt;
static int                g_musHandle = -1;
static unsigned char*     g_musInBuf;
static unsigned char*     g_musPcmBuf;
static short*             g_musPcmPtr;
static int                g_musPcmLeft;

#define MUS_FADE 256
static unsigned int       musFade = MUS_FADE;
static int                g_musPrimed = 0;

static int                g_musLastSample = 0;
static int                g_thid    = -1;
static volatile int       g_mixerQuit = 0;

#define MUS_PRIO_GAME 0x1F
static int                g_musThid = -1;
static volatile int       g_musQuit = 0;

static SceUID             g_musSema = -1;
static inline void musicLock(void)   { if (g_musSema >= 0) sceKernelWaitSema(g_musSema, 1, 0); }
static inline void musicUnlock(void) { if (g_musSema >= 0) sceKernelSignalSema(g_musSema, 1); }

static bool loadPack(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { slog("pack %s: fopen FAILED", path); return false; }

    unsigned int header[4];
    if (fread(header, sizeof(header), 1, f) != 1 || header[0] != PACK_MAGIC) {
        slog("pack %s: bad header magic %08x (want %08x) -- old or broken sounds.bin", path, header[0], PACK_MAGIC);
        fclose(f);
        return false;
    }
    slog("pack %s: magic ok, count %u, pcmBytes %u, rate %u", path, header[1], header[2], header[3]);

    int count = (int)header[1];
    unsigned int pcmBytes = header[2];
    unsigned int rate     = header[3];
    if (count <= 0 || !rate) { fclose(f); return false; }

    (void)pcmBytes;
    Entry* index = (Entry*)malloc(sizeof(Entry) * count);
    int*   at    = (int*)malloc(sizeof(int) * count);
    short* fifo  = (short*)malloc(sizeof(short) * count);
    if (!index || !at || !fifo || fread(index, sizeof(Entry), count, f) != (size_t)count) {
        slog("pack: index alloc/read FAILED (alloc %d)", index && at && fifo);
        free(index); free(at); free(fifo);
        fclose(f);
        return false;
    }
    fclose(f);
    for (int i = 0; i < count; i++) at[i] = -1;

    free(g_index); free(g_sfxAt); free(g_sfxFifo);
    g_index   = index;
    g_count   = count;
    g_sfxAt   = at;
    g_sfxFifo = fifo;
    g_sfxFifoHead = g_sfxFifoN = 0;
    g_sfxTop  = 0;
    g_srcRate = rate;
    g_pcmBase = sizeof(header) + sizeof(Entry) * count;
    snprintf(g_packPath, sizeof(g_packPath), "%s", path);
    sfxClose();
    return true;
}

static bool sfxCacheInit(unsigned int bytes) {
    free(g_sfxArena);
    g_sfxArena = (signed char*)malloc(bytes);
    g_sfxArenaBytes = g_sfxArena ? bytes : 0;
    g_sfxTop = 0;
    g_sfxFifoHead = g_sfxFifoN = 0;
    for (int i = 0; i < g_count; i++) g_sfxAt[i] = -1;
    return g_sfxArena != 0;
}

static bool sfxBusy(unsigned int off, unsigned int n) {
    const signed char* a = g_sfxArena + off;
    for (int v = 0; v < MAX_VOICES; v++)
        if (g_voices[v].playing && g_voices[v].frames >= a && g_voices[v].frames < a + n) return true;
    return false;
}

static unsigned int sfxOldestAt(void) { return (unsigned int)g_sfxAt[g_sfxFifo[g_sfxFifoHead]]; }

static bool sfxPassOldest(void) {
    const int e = g_sfxFifo[g_sfxFifoHead];
    g_sfxFifoHead = (g_sfxFifoHead + 1) % g_count;
    if (sfxBusy((unsigned int)g_sfxAt[e], g_index[e].frames)) {
        g_sfxFifo[(g_sfxFifoHead + g_sfxFifoN - 1) % g_count] = (short)e;
        g_sfxTop = (unsigned int)g_sfxAt[e] + g_index[e].frames;
        return false;
    }
    g_sfxAt[e] = -1;
    g_sfxFifoN--;
    return true;
}

static void sfxClose(void) {
#ifdef __psp__
    if (g_sfxFd >= 0) { sceIoClose(g_sfxFd); g_sfxFd = -1; }
#else
    if (g_sfxFile) { fclose(g_sfxFile); g_sfxFile = 0; }
#endif
}

static bool sfxReadOnce(unsigned int pos, void* dst, unsigned int n) {
    if (g_sfxReopen) { sfxClose(); g_sfxReopen = 0; }
#ifdef __psp__
    if (g_sfxFd < 0) g_sfxFd = sceIoOpen(g_packPath, PSP_O_RDONLY, 0);

    if (g_sfxFd == (int)0x80020320) {
        chunkStorageDropOpenFiles();
        g_sfxFd = sceIoOpen(g_packPath, PSP_O_RDONLY, 0);
    }
#if SOUND_DIAG
    {
        static int logged = 0;
        if (g_sfxFd < 0) { if (logged++ < 10) slog("sfx read: sceIoOpen(%s) = %08x", g_packPath, g_sfxFd); return false; }
        const int sk = sceIoLseek32(g_sfxFd, (int)pos, SEEK_SET);
        const int rd = sk == (int)pos ? sceIoRead(g_sfxFd, dst, n) : -1;
        if (sk != (int)pos || rd != (int)n) {
            if (logged++ < 10) slog("sfx read: pos %u n %u seek %d read %08x FAILED", pos, n, sk, rd);
            return false;
        }
        if (logged++ < 3) slog("sfx read ok: pos %u n %u", pos, n);
        return true;
    }
#endif
    return g_sfxFd >= 0 && sceIoLseek32(g_sfxFd, (int)pos, SEEK_SET) == (int)pos &&
           sceIoRead(g_sfxFd, dst, n) == (int)n;
#else
    if (!g_sfxFile) g_sfxFile = fopen(g_packPath, "rb");
    return g_sfxFile && fseek(g_sfxFile, (long)pos, SEEK_SET) == 0 &&
           fread(dst, 1, n, g_sfxFile) == n;
#endif
}

static bool sfxRead(unsigned int pos, void* dst, unsigned int n) {
    const bool ok = sfxReadOnce(pos, dst, n);
    sfxClose();
    return ok;
}

static const signed char* sfxLoad(int e) {
    if (g_sfxAt[e] >= 0) return g_sfxArena + g_sfxAt[e];
    const unsigned int n = g_index[e].frames;
    if (!n || n > g_sfxArenaBytes) return 0;

    for (int steps = 0; ; ) {
        const bool ahead = g_sfxFifoN && sfxOldestAt() >= g_sfxTop;
        if (g_sfxTop + n > g_sfxArenaBytes) {
            if (!ahead) { g_sfxTop = 0; continue; }
        } else if (!ahead || sfxOldestAt() >= g_sfxTop + n) {
            break;
        }
        if (!sfxPassOldest() && ++steps > 2 * MAX_VOICES) return 0;
    }
    if (!sfxRead(g_pcmBase + g_index[e].offset, g_sfxArena + g_sfxTop, n)) return 0;
    g_sfxAt[e] = (int)g_sfxTop;
    g_sfxFifo[(g_sfxFifoHead + g_sfxFifoN++) % g_count] = (short)e;
    g_sfxTop += n;
    return g_sfxArena + g_sfxAt[e];
}

static int findFirst(const char* name) {
    int lo = 0, hi = g_count - 1, hit = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int cmp = strcmp(g_index[mid].name, name);
        if (cmp < 0)      lo = mid + 1;
        else if (cmp > 0) hi = mid - 1;
        else { hit = mid; hi = mid - 1; }
    }
    return hit;
}

void soundMixBlock(short* out) {
    bool any = g_musPlaying;
    for (int v = 0; v < MAX_VOICES && !any; v++) {
        if (g_voices[v].playing) any = true;
    }
    if (!any) {
        memset(out, 0, SAMPLE_COUNT * 2 * sizeof(short));
        return;
    }

    static int mix[SAMPLE_COUNT];

    memset(mix, 0, sizeof(mix));

    for (int v = 0; v < MAX_VOICES; v++) {
        Voice* s = &g_voices[v];
        if (!s->playing) continue;

        unsigned int frame = s->frame, frac = s->frac;
        for (int i = 0; i < SAMPLE_COUNT; i++) {
            if (frame >= s->frameCount) {
                if (!s->loop) { s->playing = 0; break; }
                frame = 0;
            }

            int sample1 = s->frames[frame] << 8;
            int sample2 = (frame + 1 < s->frameCount) ? (s->frames[frame + 1] << 8) : sample1;
            int interp = sample1 + (((sample2 - sample1) * (int)frac) >> 16);

            mix[i] += (interp * s->vol) >> 12;

            frac += s->step;
            frame += frac >> 16;
            frac  &= 0xFFFF;
        }
        s->frame = frame; s->frac = frac;
    }

    if (g_musPlaying) {
        int vol = (int)(g_catVol[SND_CAT_MUSIC] * 4096.0f);
        if (g_cdPlaying >= 0) vol = (vol * g_cdGain) >> 12;
        unsigned int pos = g_musPos, halfN = MUSIC_HALF_SAMPLES;
        int half = g_musHalf;
        int last = g_musLastSample;
        int i = 0;
        for (; i < SAMPLE_COUNT; i++) {
            if (!g_musReady[half]) {
                if (g_musEnded) g_musPlaying = 0;
                break;
            }
            const short* h = g_musBuf + half * halfN;
            int s1 = h[pos];

            last = (s1 * vol) >> 12;

            if (musFade < MUS_FADE) { last = last * (int)musFade / MUS_FADE; musFade++; }
            mix[i] += last;
            if (++pos >= halfN) {
                pos = 0;
                g_musReady[half] = 0;
                half ^= 1;
            }
        }
        g_musPos = pos; g_musHalf = half;
        g_musLastSample = last;
        if (i >= SAMPLE_COUNT) g_musPrimed = 1;

        if (i < SAMPLE_COUNT) {
            g_musPrimed = 0;
            int n = SAMPLE_COUNT - i;
            if (n > MUS_FADE) n = MUS_FADE;
            for (int k = 0; k < n; k++) mix[i + k] += last * (MUS_FADE - k) / MUS_FADE;
            musFade = 0;
            g_musLastSample = 0;

        }
    } else {

        if (g_musLastSample) {
            int n = (MUS_FADE < SAMPLE_COUNT) ? MUS_FADE : SAMPLE_COUNT;
            for (int k = 0; k < n; k++) mix[k] += g_musLastSample * (MUS_FADE - k) / MUS_FADE;
            g_musLastSample = 0;
        }
        musFade = 0;
    }

    for (int i = 0; i < SAMPLE_COUNT; i++) {
        int sample = mix[i];
        if (sample >  32767) sample =  32767;
        if (sample < -32768) sample = -32768;
        out[i * 2] = out[i * 2 + 1] = (short)sample;
    }
}

static int mixerThread(SceSize , void* ) {

    static short __attribute__((aligned(64))) out[2][SAMPLE_COUNT * 2];
    int buf = 0;

    static const int MIX_PRIO_GAME   = 0x1A;
    static const int MIX_PRIO_DIALOG = 0x10;
    bool raisedForDialog = false;

    while (!g_mixerQuit) {
        if (g_guDialogActive != raisedForDialog) {
            raisedForDialog = g_guDialogActive;
            sceKernelChangeThreadPriority(0, raisedForDialog ? MIX_PRIO_DIALOG : MIX_PRIO_GAME);
        }
        soundMixBlock(out[buf]);

        int vol = (int)(g_master * PSP_AUDIO_VOLUME_MAX);
#if SOUND_DIAG
        {
            static int calls = 0, bad = 0;
            const int r = sceAudioOutputPannedBlocking(g_channel, vol, vol, out[buf]);
            if (calls++ < 3) slog("mixer: output #%d ch %d vol %d -> %08x", calls, g_channel, vol, r);
            if (r < 0 && bad++ < 5) slog("mixer: output FAILED %08x (block %d)", r, calls);
            if (calls == 2000) slog("mixer: still running after 2000 blocks, vol %d", vol);
        }
#else
        sceAudioOutputPannedBlocking(g_channel, vol, vol, out[buf]);
#endif
        buf ^= 1;
    }
    return 0;
}

static bool loadCaveIndex(const char* path);
static bool loadMusicIndex(const char* path);
static bool loadCdIndex(const char* path);
static void musicReleaseResource(void);
static int  musicThread(SceSize, void*);
static int  sfxThread(SceSize, void*);

void soundInit(void) {

    srand((unsigned)time(0) * 2654435761u + sceKernelGetSystemTimeLow());

    extern int g_lowMemPsp;
#if SOUND_DIAG
    snprintf(g_slogPath, sizeof(g_slogPath), "%s", assetPath("sound_log.txt"));
    sceIoRemove(g_slogPath);
#endif
    slog("=== soundInit: base %s, lowMemPsp %d, free heap %u KB ===", assetPath(""), g_lowMemPsp,
         (unsigned)(sceKernelTotalFreeMemSize() >> 10));
    if (!loadPack(assetPath("data/sound/sounds.bin")) && !loadPack("data/sound/sounds.bin")) {
        slog("NO SOUND PACK -> soundInit gives up, the game is silent");
        return;
    }
    if (!sfxCacheInit(g_lowMemPsp ? (768u << 10) : (2u << 20))) { g_count = 0; slog("sfx ring alloc FAILED -> no effects"); }
    else slog("sfx ring %u KB, %d sounds", g_sfxArenaBytes >> 10, g_count);

    if (!loadCaveIndex(assetPath("data/sound/caves.bin")))
        loadCaveIndex("data/sound/caves.bin");

    static const char* const kMusicPacks[MUS_PACKS] = {
        "data/sound/music.bin", "data/sound/music_nether.bin", "data/sound/music_end.bin" };
    for (int i = 0; i < MUS_PACKS; i++)
        if (!loadMusicIndex(assetPath(kMusicPacks[i]))) loadMusicIndex(kMusicPacks[i]);
    if (!loadCdIndex(assetPath("data/sound/cds.bin")))
        loadCdIndex("data/sound/cds.bin");
    slog("music tracks %d, discs %d", g_musCount, g_cdCount);

    g_channel = sceAudioChReserve(0, SAMPLE_COUNT, PSP_AUDIO_FORMAT_STEREO);
    slog("sceAudioChReserve(0) = %08x", g_channel);
    if (g_channel < 0) {
        g_channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, SAMPLE_COUNT, PSP_AUDIO_FORMAT_STEREO);
        slog("sceAudioChReserve(NEXT) = %08x", g_channel);
    }
    if (g_channel < 0) { slog("NO AUDIO CHANNEL -> silent"); return; }

    g_mixerQuit = 0;
    g_thid = sceKernelCreateThread("sound_thread", mixerThread, 0x1A, 0x10000,
                                   PSP_THREAD_ATTR_USER, 0);
    slog("mixer thread = %08x", g_thid);
    if (g_thid < 0) return;
    slog("mixer start = %08x", sceKernelStartThread(g_thid, 0, 0));

    g_sfxLock = sceKernelCreateSema("sfx_lock", 0, 1, 1, 0);
    g_sfxWake = sceKernelCreateSema("sfx_wake", 0, 0, SFX_QUEUE, 0);
    g_sfxQuit = 0;
    g_sfxThid = sceKernelCreateThread("sfx_thread", sfxThread, 0x21, 0x4000,
                                      PSP_THREAD_ATTR_USER, 0);
    if (g_sfxThid >= 0) sceKernelStartThread(g_sfxThid, 0, 0);

    g_musSema = sceKernelCreateSema("music_lock", 0, 1, 1, 0);
    g_musQuit = 0;

    g_musThid = sceKernelCreateThread("music_thread", musicThread, MUS_PRIO_GAME, 0x8000,
                                      PSP_THREAD_ATTR_USER, 0);
    if (g_musThid >= 0) sceKernelStartThread(g_musThid, 0, 0);
    slog("sfx thread %08x, music thread %08x, master vol %.2f", g_sfxThid, g_musThid, g_master);
}

void soundShutdown(void) {

    if (g_musThid >= 0) {
        g_musQuit = 1;
        SceUInt musTimeout = 1000 * 1000;
        sceKernelWaitThreadEnd(g_musThid, &musTimeout);
        sceKernelDeleteThread(g_musThid);
        g_musThid = -1;
    }
    if (g_musSema >= 0) { sceKernelDeleteSema(g_musSema); g_musSema = -1; }
    if (g_sfxThid >= 0) {
        g_sfxQuit = 1;
        sceKernelSignalSema(g_sfxWake, 1);
        SceUInt sfxTimeout = 1000 * 1000;
        sceKernelWaitThreadEnd(g_sfxThid, &sfxTimeout);
        sceKernelDeleteThread(g_sfxThid);
        g_sfxThid = -1;
    }
    if (g_sfxLock >= 0) { sceKernelDeleteSema(g_sfxLock); g_sfxLock = -1; }
    if (g_sfxWake >= 0) { sceKernelDeleteSema(g_sfxWake); g_sfxWake = -1; }

    if (g_thid >= 0) {
        g_mixerQuit = 1;

        SceUInt timeout = 1000 * 1000;
        sceKernelWaitThreadEnd(g_thid, &timeout);
        sceKernelDeleteThread(g_thid);
        g_thid = -1;
    }
    if (g_channel >= 0) { sceAudioChRelease(g_channel); g_channel = -1; }
    sfxClose();
    free(g_sfxArena);    g_sfxArena = 0; g_sfxArenaBytes = 0;
    free(g_sfxAt);       g_sfxAt = 0;
    free(g_sfxFifo);     g_sfxFifo = 0;
    free(g_index);       g_index = 0;
    g_count = 0;
    free(g_caveBuf);     g_caveBuf = 0;
    free(g_caveIndex);   g_caveIndex = 0;
    g_caveCount = 0;
    soundMusicStop();
    musicReleaseResource();
    free(g_musBuf);      g_musBuf = 0;
    free(g_musInBuf);    g_musInBuf = 0;
    free(g_musPcmBuf);   g_musPcmBuf = 0;
    free(g_musIndex);    g_musIndex = 0;
    free(g_musHeard);    g_musHeard = 0;
    free(g_musPack);     g_musPack = 0;
    g_musCount = 0; g_musPackN = 0;
    free(g_cdIndex);     g_cdIndex = 0;
    g_cdCount = 0;
}

void soundSetVolume(float volume) {
    g_master = volume < 0.0f ? 0.0f : (volume > 1.0f ? 1.0f : volume);
    slog("soundSetVolume(%.2f)", volume);
}

void soundSetCategoryVolume(int cat, float volume) {
    if (cat < 0 || cat >= SND_CAT_COUNT) return;
    slog("soundSetCategoryVolume(%d, %.2f)", cat, volume);
    g_catVol[cat] = volume < 0.0f ? 0.0f : (volume > 1.0f ? 1.0f : volume);

    if (cat == SND_CAT_MUSIC && g_catVol[cat] <= 0.0f) {
        musicLock();
        g_musPlaying = 0;
        g_musReady[0] = 0; g_musReady[1] = 0;
        musicReleaseResource();
        musicUnlock();
    }
}

float soundAttenuate(float distSq, float volume) {

    float dd = 16.0f;
    if (volume > 1.0f) dd *= volume;
    if (distSq >= dd * dd) return 0.0f;

    float mult = 1.1f - sqrtf(distSq) / 20.0f;
    if (mult < -1.0f) mult = -1.0f; else if (mult > 1.0f) mult = 1.0f;
    float v = volume * mult;
    if (v <= 0.0f) return 0.0f;
    return v > 1.0f ? 1.0f : v;
}

static bool loadCaveIndex(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;

    unsigned int header[4];
    if (fread(header, sizeof(header), 1, f) != 1 || header[0] != PACK_MAGIC || !header[1] || !header[3]) {
        fclose(f);
        return false;
    }
    int count = (int)header[1];
    Entry* index = (Entry*)malloc(sizeof(Entry) * count);
    if (!index || fread(index, sizeof(Entry), count, f) != (size_t)count) {
        free(index);
        fclose(f);
        return false;
    }
    fclose(f);

    g_caveMaxFrames = 0;
    for (int i = 0; i < count; i++)
        if (index[i].frames > g_caveMaxFrames) g_caveMaxFrames = index[i].frames;

    g_caveIndex   = index;
    g_caveCount   = count;
    g_caveRate    = header[3];
    g_cavePcmBase = sizeof(header) + sizeof(Entry) * count;
    snprintf(g_cavePath, sizeof(g_cavePath), "%s", path);
    return true;
}

static void playCave(float volume, float pitch) {
    if (!g_caveCount) return;

    for (int v = 0; v < MAX_VOICES; v++)
        if (g_voices[v].playing && g_voices[v].frames == g_caveBuf && g_caveBuf) return;

    Voice* s = 0;
    for (int v = 0; v < MAX_VOICES; v++)
        if (!g_voices[v].playing) { s = &g_voices[v]; break; }
    if (!s) return;

    if (!g_caveBuf) {
        g_caveBuf = (signed char*)malloc(g_caveMaxFrames);
        if (!g_caveBuf) return;
    }

    const Entry* e = &g_caveIndex[rand() % g_caveCount];
    FILE* f = fopen(g_cavePath, "rb");
    if (!f) return;
    bool ok = fseek(f, (long)(g_cavePcmBase + e->offset), SEEK_SET) == 0 &&
              fread(g_caveBuf, 1, e->frames, f) == e->frames;
    fclose(f);
    if (!ok) return;

    s->frames     = g_caveBuf;
    s->frameCount = e->frames;
    s->frame      = 0;
    s->frac       = 0;
    s->step       = (unsigned int)(((float)g_caveRate / SAMPLE_RATE) * pitch * 65536.0f);
    s->vol        = (int)(volume * 4096.0f);
    s->loop       = false;
    s->playing    = 1;
}

static int readMusicIndex(const char* path, Entry** out, unsigned int* pcmBase) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    unsigned int header[4];
    if (fread(header, sizeof(header), 1, f) != 1 || header[0] != MUSIC_MAGIC ||
        !header[1] || header[3] != SAMPLE_RATE) {
        fclose(f);
        return 0;
    }
    int count = (int)header[1];
    Entry* index = (Entry*)malloc(sizeof(Entry) * count);
    if (!index || fread(index, sizeof(Entry), count, f) != (size_t)count) {
        free(index);
        fclose(f);
        return 0;
    }
    fclose(f);
    *out = index;
    *pcmBase = sizeof(header) + sizeof(Entry) * count;
    return count;
}

static bool loadCdIndex(const char* path) {
    g_cdCount = readMusicIndex(path, &g_cdIndex, &g_cdPcmBase);
    if (g_cdCount) snprintf(g_cdPath, sizeof(g_cdPath), "%s", path);
    return g_cdCount > 0;
}

static bool loadMusicIndex(const char* path) {
    if (g_musPackN >= MUS_PACKS) return false;
    FILE* f = fopen(path, "rb");
    if (!f) return false;

    unsigned int header[4];
    if (fread(header, sizeof(header), 1, f) != 1 || header[0] != MUSIC_MAGIC ||
        !header[1] || header[3] != SAMPLE_RATE) {
        fclose(f);
        return false;
    }
    const int count = (int)header[1], total = g_musCount + count;
    Entry* index = (Entry*)realloc(g_musIndex, sizeof(Entry) * total);
    if (index) g_musIndex = index;
    bool* heard = (bool*)realloc(g_musHeard, sizeof(bool) * total);
    if (heard) g_musHeard = heard;
    unsigned char* pack = (unsigned char*)realloc(g_musPack, total);
    if (pack) g_musPack = pack;
    if (!index || !heard || !pack ||
        fread(index + g_musCount, sizeof(Entry), count, f) != (size_t)count) {
        fclose(f);
        return false;
    }
    fclose(f);

    const unsigned int base = sizeof(header) + sizeof(Entry) * count;
    for (int i = g_musCount; i < total; i++) {
        index[i].offset += base;
        heard[i] = false;
        pack[i] = (unsigned char)g_musPackN;
    }
    snprintf(g_musPaths[g_musPackN], sizeof(g_musPaths[0]), "%s", path);
    g_musPackN++;
    g_musCount = total;
    g_musRate  = header[3];
    return true;
}

static int g_musLast = -1;

const char* soundMusicCurrentTrack(void) {
    if (g_musPlaying && g_cdPlaying >= 0 && g_cdPlaying < g_cdCount) return g_cdIndex[g_cdPlaying].name;
    if (!g_musPlaying || !g_musIndex || g_musLast < 0 || g_musLast >= g_musCount) return 0;
    return g_musIndex[g_musLast].name;
}

enum { MUS_OVERWORLD, MUS_NETHER, MUS_END };
static int musicTrackDomain(int i) {
    const char* n = g_musIndex[i].name;
    if (strncmp(n, "nether", 6) == 0) return MUS_NETHER;
    if (strncmp(n, "the_end", 7) == 0) return MUS_END;
    return MUS_OVERWORLD;
}
static int musicWantedDomain(void) {
    return dimIsEnd() ? MUS_END : dimIsNether() ? MUS_NETHER : MUS_OVERWORLD;
}

static int musicPickTrack(void) {
    const int domain = musicWantedDomain();

    if (domain == MUS_END) {
        for (int i = 0; i < g_musCount; i++)
            if (musicTrackDomain(i) == MUS_END) { g_musLast = i; return i; }
    }
    int unheard = 0, total = 0;
    for (int i = 0; i < g_musCount; i++) {
        if (musicTrackDomain(i) != domain) continue;
        total++;
        if (!g_musHeard[i]) unheard++;
    }
    if (total == 0) return 0;
    if (unheard == 0) {
        for (int i = 0; i < g_musCount; i++) if (musicTrackDomain(i) == domain) g_musHeard[i] = false;
        unheard = total;
    }

    const bool skipLast = (total > 1 && g_musLast >= 0 && musicTrackDomain(g_musLast) == domain &&
                           !g_musHeard[g_musLast]);
    int avail = unheard - (skipLast ? 1 : 0);
    int k = rand() % avail;
    for (int i = 0; i < g_musCount; i++) {
        if (musicTrackDomain(i) != domain || g_musHeard[i]) continue;
        if (skipLast && i == g_musLast) continue;
        if (k-- == 0) { g_musHeard[i] = true; g_musLast = i; return i; }
    }
    return 0;
}

static unsigned int g_musFeedLo, g_musFeedHi;

static unsigned int g_musSamplesLeft = 0xFFFFFFFFu;

enum { MUS_END_DECODER = 0,
       MUS_END_CAP     = 1 };
static unsigned char g_musEndReason;

unsigned int g_musLoopStops;
unsigned int g_musCutShort;
unsigned int g_musCutLeftMs;

static unsigned int musicSampleCap(unsigned int bytes) {
    unsigned long long n = (unsigned long long)bytes * SAMPLE_RATE / 16000ULL;
    n += 4 * 1152;
    return (unsigned int)(n > 0xFFFFFFFFULL ? 0xFFFFFFFFULL : n);
}

static void musicFeed(void) {
    while (sceMp3CheckStreamDataNeeded(g_musHandle) > 0) {
        unsigned char* dst = 0;
        SceInt32 towrite = 0, srcpos = 0;
        if (sceMp3GetInfoToAddStreamData(g_musHandle, &dst, &towrite, &srcpos) < 0) return;
        if (towrite <= 0) return;

        unsigned int pos = (unsigned int)srcpos;
        if (pos < g_musFeedLo || pos >= g_musFeedHi) {
            sceMp3NotifyAddStreamData(g_musHandle, 0);
            return;
        }
        unsigned int left = g_musFeedHi - pos;
        if ((unsigned int)towrite > left) towrite = (SceInt32)left;

        if (fseek(g_musFile, (long)pos, SEEK_SET) != 0) return;
        int got = (int)fread(dst, 1, towrite, g_musFile);

        sceMp3NotifyAddStreamData(g_musHandle, got > 0 ? got : 0);
        if (got <= 0) return;
    }
}

#define MUSIC_CHUNKS_PER_CALL 4
static int          g_musFillHalf = -1;
static unsigned int g_musFillPos  = 0;

static bool musicFillStep(int half, int chunkBudget) {
    if (g_musFillHalf != half) { g_musFillHalf = half; g_musFillPos = 0; }

    short* out = g_musBuf + half * MUSIC_HALF_SAMPLES;
    int chunks = 0;

    while (g_musFillPos < MUSIC_HALF_SAMPLES) {
        if (g_musPcmLeft <= 0) {
            if (g_musEnded) break;
            if (chunkBudget && chunks >= chunkBudget) return false;
            musicFeed();
            SceShort16* pcm = 0;
            SceInt32 bytes = sceMp3Decode(g_musHandle, &pcm);
            if (bytes <= 0 || !pcm) {
                g_musEnded = 1;
                g_musEndReason = MUS_END_DECODER;

                if (g_musSamplesLeft != 0xFFFFFFFFu &&
                    g_musSamplesLeft > SAMPLE_RATE / 4) {
                    g_musCutShort++;
                    g_musCutLeftMs = g_musSamplesLeft / (SAMPLE_RATE / 1000);
                }
                break;
            }
            g_musPcmPtr  = (short*)pcm;

            g_musPcmLeft = bytes / 4;

            if ((unsigned int)g_musPcmLeft >= g_musSamplesLeft) {
                g_musPcmLeft = (int)g_musSamplesLeft;
                g_musSamplesLeft = 0;
                g_musEnded = 1;
                g_musEndReason = MUS_END_CAP;
                g_musLoopStops++;
                if (g_musPcmLeft <= 0) break;
            } else {
                g_musSamplesLeft -= (unsigned int)g_musPcmLeft;
            }
            chunks++;
        }
        unsigned int take = MUSIC_HALF_SAMPLES - g_musFillPos;
        if (take > (unsigned int)g_musPcmLeft) take = (unsigned int)g_musPcmLeft;
        short* dst = out + g_musFillPos;
        for (unsigned int i = 0; i < take; i++)
            dst[i] = (short)((g_musPcmPtr[i * 2] + g_musPcmPtr[i * 2 + 1]) >> 1);
        g_musPcmPtr  += take * 2;
        g_musPcmLeft -= (int)take;
        g_musFillPos += take;
    }

    if (g_musEnded && g_musFillPos == 0) {
        g_musFillHalf = -1;
        return true;
    }

    if (g_musFillPos < MUSIC_HALF_SAMPLES) {

        unsigned int ramp = g_musFillPos < 512 ? g_musFillPos : 512;
        short* tail = out + g_musFillPos - ramp;
        for (unsigned int i = 0; i < ramp; i++)
            tail[i] = (short)((int)tail[i] * (int)(ramp - i) / (int)ramp);
        memset(out + g_musFillPos, 0, (MUSIC_HALF_SAMPLES - g_musFillPos) * sizeof(short));
    }
    g_musFilled      = g_musFillPos;
    g_musReady[half] = 1;
    g_musFillHalf    = -1;
    return true;
}

static bool musicInitResource(void) {
    if (g_musResource) return true;

    const int ALREADY = (int)0x80111102;
    int r = sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC);
    slog("music: load AVCODEC = %08x", r);
    if (r < 0 && r != ALREADY) return false;
    r = sceUtilityLoadModule(PSP_MODULE_AV_MP3);
    slog("music: load MP3 = %08x", r);
    if (r < 0 && r != ALREADY) return false;
    r = sceMp3InitResource();
    slog("music: sceMp3InitResource = %08x", r);
    if (r < 0) return false;
    g_musResource = true;
    return true;
}

static void musicRelease(void) {
    if (g_musHandle >= 0) { sceMp3ReleaseMp3Handle(g_musHandle); g_musHandle = -1; }
    if (g_musFile) { fclose(g_musFile); g_musFile = 0; }
    g_musPcmPtr = 0; g_musPcmLeft = 0;
}

static void musicReleaseResource(void) {
    musicRelease();
    if (!g_musResource) return;
    sceMp3TermResource();
    sceUtilityUnloadModule(PSP_MODULE_AV_MP3);
    sceUtilityUnloadModule(PSP_MODULE_AV_AVCODEC);
    g_musResource = false;
}

static void musicArmRetry(void) {
    g_musNextAt = sceKernelGetSystemTimeLow() + 2 * 1000 * 1000;
    if (!g_musNextAt) g_musNextAt = 1;
}

static void musicStart(void) {
    const int disc = (g_cdPending >= 0 && g_cdPending < g_cdCount) ? g_cdPending : -1;
    if ((!g_musCount && disc < 0) || g_channel < 0) return;
    if (!musicInitResource()) { g_musCount = 0; g_cdCount = 0; return; }

    if (!g_musBuf) {

        g_musBuf    = (short*)calloc(2 * MUSIC_HALF_SAMPLES, sizeof(short));

        g_musInBuf  = (unsigned char*)memalign(64, MUSIC_IN_BUF);
        g_musPcmBuf = (unsigned char*)memalign(64, MUSIC_PCM_BUF);
        if (!g_musBuf || !g_musInBuf || !g_musPcmBuf) {
            free(g_musBuf);    g_musBuf = 0;
            free(g_musInBuf);  g_musInBuf = 0;
            free(g_musPcmBuf); g_musPcmBuf = 0;
            g_musCount = 0;
            return;
        }
    }

    const int track = disc >= 0 ? -1 : musicPickTrack();
    const Entry* e = disc >= 0 ? &g_cdIndex[disc] : &g_musIndex[track];
    const unsigned int pcmBase = disc >= 0 ? g_cdPcmBase : 0;
    g_musFile = fopen(disc >= 0 ? g_cdPath : g_musPaths[g_musPack[track]], "rb");
    if (!g_musFile) { musicArmRetry(); return; }

    memset(g_musInBuf,  0, MUSIC_IN_BUF);
    memset(g_musPcmBuf, 0, MUSIC_PCM_BUF);

    SceMp3InitArg args;
    memset(&args, 0, sizeof(args));
    args.mp3StreamStart = pcmBase + e->offset;
    args.mp3StreamEnd   = args.mp3StreamStart + e->frames;
    args.mp3Buf         = g_musInBuf;
    args.mp3BufSize     = MUSIC_IN_BUF;
    args.pcmBuf         = g_musPcmBuf;
    args.pcmBufSize     = MUSIC_PCM_BUF;

    g_musFeedLo = (unsigned int)args.mp3StreamStart;
    g_musFeedHi = (unsigned int)args.mp3StreamEnd;
    g_musSamplesLeft = musicSampleCap(e->frames);

    g_musHandle = sceMp3ReserveMp3Handle(&args);
    if (g_musHandle < 0) { musicRelease(); musicArmRetry(); return; }
    musicFeed();
    if (sceMp3Init(g_musHandle) < 0) { musicRelease(); musicArmRetry(); return; }

    g_musEnded = 0;
    g_musHalf = 0; g_musPos = 0;
    g_musReady[0] = 0; g_musReady[1] = 0;
    g_musLastSample = 0;
    g_musFillHalf = -1; g_musFillPos = 0;

    while (!musicFillStep(0, 0)) {}
    while (!musicFillStep(1, 0)) {}
    if (g_musEnded && !g_musFilled) { musicRelease(); musicArmRetry(); return; }
    g_cdPlaying = disc;
    if (disc >= 0) g_cdPending = -1;
    g_musPlaying = 1;
}

static void musicArmGap(void) {
    extern bool g_worldBuilt;
    if (!g_worldBuilt) { g_musNextAt = 0; return; }
    g_musNextAt = sceKernelGetSystemTimeLow() + (unsigned int)(rand() % (20 * 60 * 3)) * 50000u;
    if (!g_musNextAt) g_musNextAt = 1;
}

void soundMusicStop(void) {
    musicLock();
    g_musPlaying = 0;
    g_musReady[0] = 0; g_musReady[1] = 0;
    g_musEnded = 1;
    musicRelease();
    g_cdPending = -1; g_cdPlaying = -1;
    musicArmGap();
    musicUnlock();
}

void soundPlayRecord(int disc, float x, float y, float z) {
    musicLock();
    if (disc < 0 && g_cdPending < 0 && g_cdPlaying < 0 && g_musPlaying) {

        musicUnlock();
        return;
    }
    g_musPlaying = 0;
    g_musReady[0] = 0; g_musReady[1] = 0;
    g_musEnded = 1;
    musicRelease();
    g_cdPlaying = -1;
    if (disc >= 0) {
        g_cdX = x; g_cdY = y; g_cdZ = z;
        g_cdGain = 4096;
        g_cdPending = disc;
        g_musNextAt = 0;
    } else {
        g_cdPending = -1;
        musicArmGap();
    }
    musicUnlock();
}

void soundSetListener(float x, float y, float z) {
    if (g_cdPlaying < 0 && g_cdPending < 0) return;
    const float dx = x - g_cdX, dy = y - g_cdY, dz = z - g_cdZ;
    float g = 1.0f - sqrtf(dx * dx + dy * dy + dz * dz) / 64.0f;
    if (g < 0.0f) g = 0.0f;
    if (g > 1.0f) g = 1.0f;
    g_cdGain = (int)(g * 4096.0f);
}

void soundPowerResume(void) {
    g_sfxReopen = 1;
    soundMusicStop();
}

void soundMusicUpdate(void) {

    extern volatile int g_powerSuspended;
    if (g_powerSuspended) {
        if (g_musHandle >= 0 || g_musFile) {
            g_musPlaying = 0; g_musReady[0] = 0; g_musReady[1] = 0; g_musEnded = 1;
            musicRelease();
            g_cdPlaying = -1;
            musicArmGap();
        }
        return;
    }
    if ((!g_musCount && g_cdPending < 0) || g_channel < 0) return;
    if (g_catVol[SND_CAT_MUSIC] <= 0.0f) return;

    if (g_musPlaying && g_cdPlaying < 0 && g_musLast >= 0 && g_musLast < g_musCount &&
        musicTrackDomain(g_musLast) != musicWantedDomain()) {
        g_musPlaying = 0;
        g_musReady[0] = 0; g_musReady[1] = 0;
        g_musEnded = 1;
        musicRelease();
        g_musNextAt = 0;
        return;
    }

    if (g_musPlaying) {

        bool starving = !g_musReady[g_musHalf] ||
                        (MUSIC_HALF_SAMPLES - g_musPos) < MUSIC_HALF_SAMPLES / 4;
        int budget = starving ? 0 : MUSIC_CHUNKS_PER_CALL;
        if (g_musFillHalf >= 0) { musicFillStep(g_musFillHalf, budget); return; }
        for (int h = 0; h < 2; h++)
            if (!g_musReady[h] && !g_musEnded) { musicFillStep(h, budget); break; }
        return;
    }

    if (g_musHandle >= 0 || g_musFile) {
        musicRelease();
        g_cdPlaying = -1;
        musicArmGap();
        return;
    }

    if (g_musNextAt && (int)(sceKernelGetSystemTimeLow() - g_musNextAt) < 0)
        return;
    g_musNextAt = 0;
    musicStart();
}

static int musicThread(SceSize, void*) {

    bool raisedForDialog = false;
    while (!g_musQuit) {
        if (g_guDialogActive != raisedForDialog) {
            raisedForDialog = g_guDialogActive;
            sceKernelChangeThreadPriority(0, raisedForDialog ? 0x14 : MUS_PRIO_GAME);
        }
        musicLock();
        soundMusicUpdate();
        musicUnlock();
        sceKernelDelayThread(10 * 1000);
    }
    return 0;
}

static const struct { const char* prefix; unsigned char cat; } kCatPrefix[] = {

    { "step.",         SND_CAT_BLOCK    },
    { "fire.",         SND_CAT_BLOCK    },
    { "liquid.swim",   SND_CAT_PLAYER   },
    { "liquid.",       SND_CAT_BLOCK    },
    { "random.fizz",   SND_CAT_BLOCK    },

    { "mob.zombie",    SND_CAT_HOSTILE  },
    { "mob.skeleton",  SND_CAT_HOSTILE  },
    { "mob.spider",    SND_CAT_HOSTILE  },
    { "mob.creeper",   SND_CAT_HOSTILE  },
    { "mob.slime",     SND_CAT_HOSTILE  },
    { "mob.ghast.",    SND_CAT_HOSTILE  },
    { "mob.blaze.",    SND_CAT_HOSTILE  },
    { "mob.magmacube.", SND_CAT_HOSTILE },
    { "mob.silverfish.", SND_CAT_HOSTILE },
    { "mob.witch.",    SND_CAT_HOSTILE  },
    { "mob.wither.",   SND_CAT_HOSTILE  },
    { "mob.bat.",      SND_CAT_AMBIENT  },
    { "mob.endermen.",  SND_CAT_HOSTILE },

    { "mob.",          SND_CAT_FRIENDLY },

    { "random.bowhit", SND_CAT_FRIENDLY },

    { "damage.",       SND_CAT_PLAYER   },
    { "random.eat",    SND_CAT_PLAYER   },
    { "random.burp",   SND_CAT_PLAYER   },
    { "random.splash", SND_CAT_PLAYER   },
    { "random.bow",    SND_CAT_PLAYER   },
    { "random.pop",    SND_CAT_PLAYER   },
    { "random.levelup", SND_CAT_PLAYER  },
    { "random.orb",    SND_CAT_PLAYER   },

    { "ambient.cave",  SND_CAT_AMBIENT  },
    { "ambient.weather", SND_CAT_WEATHER },

    { "ui.",           SND_CAT_UI       },
    { "random.click",  SND_CAT_UI       },
};

int categoryOf(const char* name) {
    for (unsigned i = 0; i < sizeof(kCatPrefix) / sizeof(*kCatPrefix); i++)
        if (strncmp(name, kCatPrefix[i].prefix, strlen(kCatPrefix[i].prefix)) == 0)
            return kCatPrefix[i].cat;
    return SND_CAT_BLOCK;
}

void uiSound(int sfx) {
    static const char* const kNames[] = { "ui.press", "ui.back", "ui.focus", "ui.scroll", "ui.craft", "ui.craftfail" };
    if (sfx < 0 || sfx >= (int)(sizeof(kNames) / sizeof(kNames[0]))) return;
    float pitch = 1.0f;

    if (sfx == UI_SFX_FOCUS) pitch = 0.943874f + (1.059463f - 0.943874f) * ((float)rand() / (float)RAND_MAX);
    soundPlay(kNames[sfx], 1.0f, pitch);
}

void soundPlay(const char* name, float volume, float pitch, int catOverride) {
#if SOUND_DIAG
    {
        static int n = 0;
        if (n++ < 12) slog("play '%s' vol %.2f master %.2f ch %d found %d", name ? name : "(null)", volume,
                           g_master, g_channel, name ? findFirst(name) : -1);
    }
#endif
    if (g_channel < 0 || !name || !name[0] || g_master <= 0.0f) return;
    if (volume <= 0.0f) return;

    const int cat = (catOverride >= 0 && catOverride < SND_CAT_COUNT) ? catOverride
                                                                       : categoryOf(name);
    volume *= g_catVol[cat];
    if (volume <= 0.0f) return;

    if (strcmp(name, "ambient.cave") == 0) { sfxQueue(-1, cat, volume, pitch); return; }

    int first = findFirst(name);
    if (first < 0) return;

    int variants = 1;
    while (first + variants < g_count &&
           strcmp(g_index[first + variants].name, name) == 0)
        variants++;
    const int e = first + (variants > 1 ? rand() % variants : 0);

    const int MAX_SAME = 3, MAX_HITS = 8;
    const bool spread = strcmp(name, "ambient.weather.rain") == 0;
    int freeVoice = 0, same = 0;
    for (int v = 0; v < MAX_VOICES; v++) {
        const Voice& vo = g_voices[v];
        if (!vo.playing) freeVoice = 1;
        else if (vo.entry >= first && vo.entry < first + variants) {
            same++;
            if (spread && vo.frame < vo.frameCount / MAX_SAME) return;
        }
    }
    if (!freeVoice || same >= (spread ? MAX_SAME : MAX_HITS)) return;

    if (volume > 1.0f) volume = 1.0f;
    if (pitch < 0.1f) pitch = 0.1f;
    if (pitch > 4.0f) pitch = 4.0f;
    sfxQueue(e, cat, volume, pitch);
}

static Voice* loopVoice(int e) {
    for (int v = 0; v < MAX_VOICES; v++)
        if (g_voices[v].playing && g_voices[v].loop && g_voices[v].entry == e) return &g_voices[v];
    return 0;
}

void soundLoop(const char* name, float volume, float pitch) {
    if (g_channel < 0) return;
    const int e = findFirst(name);
    if (e < 0) return;
    const int cat = categoryOf(name);
    volume = g_master > 0.0f ? (volume > 1.0f ? 1.0f : volume) * g_catVol[cat] : 0.0f;
    if (pitch < 0.1f) pitch = 0.1f;
    Voice* v = loopVoice(e);
    if (volume <= 0.0f) { if (v) v->playing = 0; return; }
    if (!v) { sfxQueue(e, cat, volume, pitch, true); return; }
    v->step = (unsigned int)(((float)g_srcRate / SAMPLE_RATE) * pitch * 65536.0f);
    v->vol  = (int)(volume * 4096.0f);
}

static void sfxStart(const SfxReq& r) {
    if (r.entry < 0) { playCave(r.volume, r.pitch); return; }
    if (r.loop && loopVoice(r.entry)) return;
    Voice* s = 0;
    for (int v = 0; v < MAX_VOICES; v++) {
        if (!g_voices[v].playing) { s = &g_voices[v]; break; }
    }
    if (!s) return;
    const signed char* pcm = sfxLoad(r.entry);
    if (!pcm) return;
    const float volume = r.volume, pitch = r.pitch;
    const int cat = r.cat;

    s->frames     = pcm;
    s->frameCount = g_index[r.entry].frames;
    s->frame      = 0;
    s->frac       = 0;
    s->step       = (unsigned int)(((float)g_srcRate / SAMPLE_RATE) * pitch * 65536.0f);
    s->vol        = (int)(volume * 4096.0f);
    s->cat        = (unsigned char)cat;
    s->entry      = r.entry;
    s->loop       = r.loop;
    s->playing    = 1;
}

static void sfxServe(void) {
    for (;;) {
        sceKernelWaitSema(g_sfxLock, 1, 0);
        const bool any = g_sfxQTail != g_sfxQHead;
        SfxReq r = g_sfxQ[g_sfxQTail];
        if (any) g_sfxQTail = (g_sfxQTail + 1) % SFX_QUEUE;
        sceKernelSignalSema(g_sfxLock, 1);
        if (!any) return;
        sfxStart(r);
    }
}

static void sfxQueue(int entry, int cat, float volume, float pitch, bool loop) {
    sceKernelWaitSema(g_sfxLock, 1, 0);
    const int next = (g_sfxQHead + 1) % SFX_QUEUE;
    const bool wasEmpty = g_sfxQHead == g_sfxQTail;
    if (next != g_sfxQTail) {
        SfxReq& r = g_sfxQ[g_sfxQHead];
        r.entry = (short)entry; r.cat = (unsigned char)cat; r.loop = loop; r.volume = volume; r.pitch = pitch;
        g_sfxQHead = next;
    }
    sceKernelSignalSema(g_sfxLock, 1);
    if (g_sfxThid < 0) sfxServe();
    else if (wasEmpty) sceKernelSignalSema(g_sfxWake, 1);
}

static void sfxDropQueued(void) {
    sceKernelWaitSema(g_sfxLock, 1, 0);
    g_sfxQTail = g_sfxQHead;
    sceKernelSignalSema(g_sfxLock, 1);
}

static int sfxThread(SceSize, void*) {
    while (!g_sfxQuit) {
        SceUInt timeout = 100 * 1000;
        sceKernelWaitSema(g_sfxWake, 1, &timeout);
        sfxServe();
    }
    return 0;
}

void soundStopWorld(void) {
    sfxDropQueued();
    for (int v = 0; v < MAX_VOICES; v++)
        if (g_voices[v].cat != SND_CAT_UI) g_voices[v].playing = 0;
}

void soundStopAll(void) {

    sfxDropQueued();
    for (int v = 0; v < MAX_VOICES; v++) g_voices[v].playing = 0;
}
