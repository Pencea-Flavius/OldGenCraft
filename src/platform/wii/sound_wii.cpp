
#include "platform/audio/sound.h"
#include "platform/path.h"
#include "world/level/dimension.h"
#include "platform/sys.h"
#include <gccore.h>
#include <mpg123.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#if defined(PLATFORM_GC)

#include "platform/gc/gc.h"
#include <malloc.h>
#endif

unsigned int g_musCutShort, g_musCutLeftMs, g_musLoopStops;
extern bool g_worldBuilt;

namespace {
const int RATE = 48000, MAX_VOICES = 16, MAX_SAME = 3 , MAX_HITS = 8 ;
#if defined(PLATFORM_GC)
const unsigned int PACK_MAGIC = 0x4D434741U;
#else
const unsigned int PACK_MAGIC = 0x4D435753U;
#endif
const unsigned int MUSIC_MAGIC = 0x4D43574DU;

struct Entry { char name[24]; unsigned int offset, frames; };
struct Pack {
    std::vector<Entry> index;
    std::vector<short> pcm;
    unsigned int rate = 0, pcmBase = 0;
#if defined(PLATFORM_GC)
    unsigned int aram = 0;
#endif
    char path[320] = "";
};
Pack s_sfx, s_cave, s_music, s_cds;

std::vector<std::string> s_musFiles;
std::vector<int> s_musFileOf;

#if defined(PLATFORM_GC)

struct Clip {
    static const unsigned int KEEP = 512;
    short pcm[KEEP];
    unsigned int aram, made;
    int pred, index;
    alignas(32) unsigned char in[128];
    void open(unsigned int at) { aram = at; made = 0; pred = index = 0; }
    void refill();
    short operator[](unsigned int i) { while (i >= made) refill(); return pcm[i % KEEP]; }
};
void Clip::refill() {
    static const short kStep[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55,
        60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544,
        598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
        4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
        22385, 24623, 27086, 29794, 32767 };
    static const signed char kIndex[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    aramRead(in, aram + made / 2, sizeof in);
    for (unsigned int i = 0; i < 2 * sizeof in; i++, made++) {
        const int n = i & 1 ? in[i / 2] >> 4 : in[i / 2] & 15, step = kStep[index];
        int d = step >> 3;
        if (n & 1) d += step >> 2;
        if (n & 2) d += step >> 1;
        if (n & 4) d += step;
        pred += n & 8 ? -d : d;
        if (pred > 32767) pred = 32767;
        if (pred < -32768) pred = -32768;
        index += kIndex[n & 7];
        if (index < 0) index = 0;
        if (index > 88) index = 88;
        pcm[made % KEEP] = (short)pred;
    }
}
#endif

struct Voice {
#if defined(PLATFORM_GC)
    Clip frames;
#else
    const short* frames;
#endif
    unsigned int count;
    unsigned int pos, frac, step;
    float vol;
    int cat, entry;
    bool playing, loop;
};
Voice s_voices[MAX_VOICES];
bool s_dev = false;
float s_master = 1.0f, s_catVol[SND_CAT_COUNT];

mpg123_handle* s_mh = 0;
FILE* s_musFile = 0;
unsigned int s_musLeft = 0;
unsigned int s_musGen = 0;
bool s_musEof = false;
bool s_musPlaying = false, s_musOpen = false;
std::vector<bool> s_heard;
int s_musLast = -1, s_cdPlaying = -1, s_cdPending = -1;
float s_cdGain = 1.0f, s_cdX, s_cdY, s_cdZ;
unsigned int s_musNextAt = 0;
mutex_t s_mutex = LWP_MUTEX_NULL;
unsigned int ticksMs() { return (unsigned int)(sysTimeUs64() / 1000); }

struct Lock {
    Lock() { if (s_mutex != LWP_MUTEX_NULL) LWP_MutexLock(s_mutex); }
    ~Lock() { if (s_mutex != LWP_MUTEX_NULL) LWP_MutexUnlock(s_mutex); }
};

bool readHeader(const char* path, unsigned int magic, Pack& p, bool loadPcm) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    unsigned int h[4];
    bool ok = fread(h, sizeof h, 1, f) == 1;
    ok = ok && h[0] == magic && h[1] && h[3];
    if (ok) {
        p.index.resize(h[1]);
        ok = fread(p.index.data(), sizeof(Entry), h[1], f) == h[1];
    }
#if defined(PLATFORM_GC)
    if (ok && loadPcm) {
        const unsigned int N = 32768;
        unsigned char* buf = (unsigned char*)memalign(32, N);
        ok = buf && (p.aram = aramAlloc(h[2])) != 0;
        for (unsigned int at = 0; ok && at < h[2]; at += N) {
            const unsigned int n = h[2] - at < N ? h[2] - at : N;
            ok = fread(buf, 1, n, f) == n;
            if (ok) aramWrite(buf, p.aram + at, (n + 31) & ~31u);
        }
        free(buf);
        loadPcm = false;
    }
#endif
    if (ok && loadPcm) {
        p.pcm.resize(h[2] / 2);
        ok = fread(p.pcm.data(), 2, h[2] / 2, f) == h[2] / 2;
    }
    fclose(f);
    if (!ok) { p.index.clear(); p.pcm.clear(); return false; }
    p.rate = h[3];
    p.pcmBase = sizeof h + sizeof(Entry) * h[1];
    snprintf(p.path, sizeof p.path, "%s", path);
    return true;
}
bool load(const char* rel, unsigned int magic, Pack& p, bool pcm) {
    return readHeader(assetPath(rel), magic, p, pcm) || readHeader(rel, magic, p, pcm);
}

const int BLOCK = 512;
void mixBlock(short* out) {
    const int n = BLOCK;
    static std::vector<float> mix;
    static std::vector<short> mus;
    mix.assign(n, 0.0f);
    for (Voice& v : s_voices) {
        if (!v.playing) continue;
        const float vol = v.vol, fvol = v.vol / 65536.0f;
        for (int i = 0; i < n; i++) {
            if (v.pos >= v.count) {
                if (!v.loop) { v.playing = false; break; }
                v.pos = 0;
#if defined(PLATFORM_GC)
                v.frames.open(v.frames.aram);
#endif
            }
            const int a = v.frames[v.pos], b = v.pos + 1 < v.count ? v.frames[v.pos + 1] : a;
            mix[i] += (float)a * vol + (float)((b - a) * (int)(v.frac >> 1)) * 2.0f * fvol;
            v.frac += v.step;
            v.pos += v.frac >> 16;
            v.frac &= 0xFFFF;
        }
    }
    if (s_musPlaying && s_mh) {
        mus.resize(n);
        size_t have = 0;
        const size_t want = n * sizeof(short);
        int r = MPG123_OK;
        while (have < want && (r == MPG123_OK || r == MPG123_NEW_FORMAT)) {
            size_t done = 0;
            r = mpg123_read(s_mh, (unsigned char*)mus.data() + have, want - have, &done);
            have += done;
        }
        const float vol = s_catVol[SND_CAT_MUSIC] * (s_cdPlaying >= 0 ? s_cdGain : 1.0f);
        const int got = (int)(have / sizeof(short));
        for (int i = 0; i < got; i++) mix[i] += mus[i] * vol;
        if (got < n && s_musEof) s_musPlaying = false;
    }
    for (int i = 0; i < n; i++) {
        float s = mix[i] * s_master;
        if (s > 32767.0f) s = 32767.0f;
        if (s < -32768.0f) s = -32768.0f;
        out[2 * i] = out[2 * i + 1] = (short)s;
    }
}

const unsigned int RING = 6;
alignas(32) short s_blocks[RING][BLOCK * 2], s_silence[BLOCK * 2];
volatile unsigned int s_mixed = 0, s_handed = 0;
SysThread s_mixThread = -1, s_musThread = -1;
volatile bool s_run = false;
void onDma() {
    short* b = s_silence;
    if (s_handed != s_mixed) { b = s_blocks[s_handed % RING]; s_handed = s_handed + 1; }
    AUDIO_InitDMA((u32)b, sizeof s_silence);
}
int mixThread(unsigned int, void*) {
    while (s_run) {
        if (s_mixed - s_handed >= RING - 2) { sysSleepUs(4000); continue; }
        short* b = s_blocks[s_mixed % RING];
#if defined(WII_LOG_FRAMES)
        static unsigned long long s_us; static int s_n;
        const unsigned long long t0 = sysTimeUs64();
#endif
        { Lock lock; mixBlock(b); }
#if defined(WII_LOG_FRAMES)
        s_us += sysTimeUs64() - t0;
        if (++s_n == 188) { printf("sound: mix %u us a block of 10.7 ms, music %d\n", (unsigned)(s_us / 188), (int)s_musPlaying); s_us = 0; s_n = 0; }
#endif
        DCFlushRange(b, sizeof s_blocks[0]);
        s_mixed = s_mixed + 1;
    }
    return 0;
}

void musicFeed() {
    static unsigned char buf[16384];
    unsigned int gen;
    {
        Lock lock;
        if (!s_musOpen || s_musEof) return;
        long fill = 0;
        mpg123_getstate(s_mh, MPG123_BUFFERFILL, &fill, 0);
        if (fill >= 65536) return;
        gen = s_musGen;
    }
    const unsigned int want = s_musLeft < sizeof buf ? s_musLeft : sizeof buf;
    const unsigned int got = want ? (unsigned int)fread(buf, 1, want, s_musFile) : 0;
    s_musLeft -= got;
    Lock lock;
    if (gen != s_musGen) return;
    if (got) mpg123_feed(s_mh, buf, got);
    if (got < want || !s_musLeft) s_musEof = true;
}
void startVoice(const Pack& p, int e, int cat, float volume, float pitch, bool loop = false);

volatile int s_cavePending = -1;
float s_caveVol, s_cavePitch;
void caveFeed() {
    const int i = s_cavePending;
    if (i < 0) return;
#if defined(PLATFORM_GC)
    Lock now;
    startVoice(s_cave, i, SND_CAT_AMBIENT, s_caveVol, s_cavePitch);
    s_cavePending = -1;
    return;
#endif
    Entry& e = s_cave.index[i];
    std::vector<short> pcm(e.frames);
    FILE* f = fopen(s_cave.path, "rb");
    const bool ok = f && fseek(f, (long)(s_cave.pcmBase + e.offset * 2), SEEK_SET) == 0 &&
                    fread(pcm.data(), 2, e.frames, f) == e.frames;
    if (f) fclose(f);
    Lock lock;
    if (ok && s_cavePending == i) {
        s_cave.pcm.swap(pcm);
        startVoice(s_cave, i, SND_CAT_AMBIENT, s_caveVol, s_cavePitch);
    }
    s_cavePending = -1;
}
int musicThread(unsigned int, void*) {
    while (s_run) { soundMusicUpdate(); musicFeed(); caveFeed(); sysSleepUs(20000); }
    if (s_musFile) { fclose(s_musFile); s_musFile = 0; }
    return 0;
}

void startVoice(const Pack& p, int e, int cat, float volume, float pitch, bool loop) {
    for (Voice& v : s_voices) {
        if (v.playing) continue;
#if defined(PLATFORM_GC)
        v.frames.open(p.aram + p.index[e].offset);
#else
        v.frames = p.pcm.data() + (&p == &s_cave ? 0 : p.index[e].offset);
#endif
        v.count = p.index[e].frames;
        v.pos = v.frac = 0;
        v.step = (unsigned int)((float)p.rate / RATE * pitch * 65536.0f);
        v.vol = volume;
        v.cat = cat;
        v.entry = &p == &s_sfx ? e : -1;
        v.loop = loop;
        v.playing = true;
        return;
    }
}

const struct { const char* prefix; int cat; } kCatPrefix[] = {
    { "step.", SND_CAT_BLOCK }, { "fire.", SND_CAT_BLOCK },
    { "liquid.swim", SND_CAT_PLAYER }, { "liquid.", SND_CAT_BLOCK }, { "random.levelup", SND_CAT_PLAYER },
    { "mob.witch.", SND_CAT_HOSTILE }, { "mob.wither.", SND_CAT_HOSTILE }, { "mob.bat.", SND_CAT_AMBIENT },
    { "random.fizz", SND_CAT_BLOCK },
    { "mob.zombie", SND_CAT_HOSTILE }, { "mob.skeleton", SND_CAT_HOSTILE }, { "mob.spider", SND_CAT_HOSTILE },
    { "mob.creeper", SND_CAT_HOSTILE }, { "mob.slime", SND_CAT_HOSTILE }, { "mob.ghast.", SND_CAT_HOSTILE },
    { "mob.blaze.", SND_CAT_HOSTILE }, { "mob.magmacube.", SND_CAT_HOSTILE },
    { "mob.silverfish.", SND_CAT_HOSTILE }, { "mob.endermen.", SND_CAT_HOSTILE },
    { "mob.", SND_CAT_FRIENDLY }, { "random.bowhit", SND_CAT_FRIENDLY },
    { "damage.", SND_CAT_PLAYER }, { "random.eat", SND_CAT_PLAYER }, { "random.burp", SND_CAT_PLAYER },
    { "random.splash", SND_CAT_PLAYER }, { "random.bow", SND_CAT_PLAYER }, { "random.pop", SND_CAT_PLAYER },
    { "random.orb", SND_CAT_PLAYER },
    { "ambient.cave", SND_CAT_AMBIENT }, { "ambient.weather", SND_CAT_WEATHER },
    { "ui.", SND_CAT_UI }, { "random.click", SND_CAT_UI },
};
int categoryOfName(const char* name) {
    for (const auto& c : kCatPrefix)
        if (strncmp(name, c.prefix, strlen(c.prefix)) == 0) return c.cat;
    return SND_CAT_BLOCK;
}

int findFirst(const char* name) {
    int lo = 0, hi = (int)s_sfx.index.size() - 1, hit = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2, c = strcmp(s_sfx.index[mid].name, name);
        if (c < 0) lo = mid + 1;
        else if (c > 0) hi = mid - 1;
        else { hit = mid; hi = mid - 1; }
    }
    return hit;
}

enum { MUS_OVERWORLD, MUS_NETHER, MUS_END };
int trackDomain(int i) {
    const char* n = s_music.index[i].name;
    return strncmp(n, "nether", 6) == 0 ? MUS_NETHER : strncmp(n, "the_end", 7) == 0 ? MUS_END : MUS_OVERWORLD;
}
int wantedDomain() { return dimIsEnd() ? MUS_END : dimIsNether() ? MUS_NETHER : MUS_OVERWORLD; }

int pickTrack() {
    const int n = (int)s_music.index.size(), domain = wantedDomain();
    if (domain == MUS_END)
        for (int i = 0; i < n; i++) if (trackDomain(i) == MUS_END) return s_musLast = i;
    int unheard = 0, total = 0;
    for (int i = 0; i < n; i++)
        if (trackDomain(i) == domain) { total++; if (!s_heard[i]) unheard++; }
    if (!total) return 0;
    if (!unheard) {
        for (int i = 0; i < n; i++) if (trackDomain(i) == domain) s_heard[i] = false;
        unheard = total;
    }
    const bool skipLast = total > 1 && s_musLast >= 0 && trackDomain(s_musLast) == domain && !s_heard[s_musLast];
    int k = rand() % (unheard - (skipLast ? 1 : 0));
    for (int i = 0; i < n; i++) {
        if (trackDomain(i) != domain || s_heard[i] || (skipLast && i == s_musLast)) continue;
        if (k-- == 0) { s_heard[i] = true; return s_musLast = i; }
    }
    return 0;
}

void musicClose() {
    s_musPlaying = false;
    s_musOpen = false;
    s_musGen++;
    if (s_mh) mpg123_close(s_mh);
}

void armGap() {
    if (!g_worldBuilt) { s_musNextAt = 0; return; }
    s_musNextAt = ticksMs() + (unsigned int)(rand() % (20 * 60 * 3)) * 50u;
    if (!s_musNextAt) s_musNextAt = 1;
}

void musicStart() {
    const int disc = s_cdPending;
    const Pack& p = disc >= 0 ? s_cds : s_music;
    if (disc >= (int)p.index.size() || (disc < 0 && p.index.empty())) { s_cdPending = -1; return; }
    const int idx = disc >= 0 ? disc : pickTrack();
    const Entry& e = p.index[idx];
    if (s_musFile) fclose(s_musFile);
    s_musFile = fopen(disc >= 0 ? p.path : s_musFiles[s_musFileOf[idx]].c_str(), "rb");
    if (!s_mh || !s_musFile || fseek(s_musFile, (long)(p.pcmBase + e.offset), SEEK_SET) != 0) { s_cdPending = -1; armGap(); return; }
    s_musLeft = e.frames;
    Lock lock;
    if (disc != s_cdPending) return;
    if (mpg123_open_feed(s_mh) != MPG123_OK) { musicClose(); armGap(); return; }
    s_musGen++;
    s_musEof = false;
    s_cdPlaying = disc;
    s_cdPending = -1;
    s_musOpen = s_musPlaying = true;
}
}

void soundInit(void) {
    srand((unsigned)time(0) * 2654435761u);
    for (float& v : s_catVol) v = 1.0f;
    if (!load("data/sound/sounds.bin", PACK_MAGIC, s_sfx, true)) {
        printf("sound: no data/sound/sounds.bin -- silent\n");
        return;
    }
#if defined(PLATFORM_GC)
    load("data/sound/caves.bin", PACK_MAGIC, s_cave, true);
#else
    load("data/sound/caves.bin", PACK_MAGIC, s_cave, false);
#endif
    for (const char* rel : { "data/sound/music.bin", "data/sound/music_nether.bin", "data/sound/music_end.bin" }) {
        Pack one;
        if (!load(rel, MUSIC_MAGIC, one, false)) continue;
        for (Entry e : one.index) {
            e.offset += one.pcmBase;
            s_music.index.push_back(e);
            s_musFileOf.push_back((int)s_musFiles.size());
        }
        s_musFiles.push_back(one.path);
    }
    s_heard.assign(s_music.index.size(), false);
    load("data/sound/cds.bin", MUSIC_MAGIC, s_cds, false);

    mpg123_init();
    s_mh = mpg123_new(0, 0);
    if (s_mh) {
        mpg123_param(s_mh, MPG123_FLAGS, MPG123_QUIET, 0);
        mpg123_format_none(s_mh);
        mpg123_format(s_mh, RATE, MPG123_MONO, MPG123_ENC_SIGNED_16);
    }

    LWP_MutexInit(&s_mutex, true);
    AUDIO_Init(0);
    AUDIO_SetDSPSampleRate(AI_SAMPLERATE_48KHZ);
    DCFlushRange(s_silence, sizeof s_silence);
    s_run = true;
    s_mixThread = sysThreadCreate("snd_mix", mixThread, 0x18, 0x8000, 0);
    s_dev = s_mixThread >= 0 && sysThreadStart(s_mixThread, 0, 0) >= 0;
    if (!s_dev) { printf("sound: no mixer thread -- silent\n"); return; }
    AUDIO_RegisterDMACallback(onDma);
    AUDIO_InitDMA((u32)s_silence, sizeof s_silence);
    AUDIO_StartDMA();
    s_musThread = sysThreadCreate("music", musicThread, 0x1C, 0x8000, 0);
    if (s_musThread >= 0) sysThreadStart(s_musThread, 0, 0);
}

void soundShutdown(void) {
    if (!s_dev) return;
    s_run = false;
    if (s_musThread >= 0) { sysThreadWaitEnd(s_musThread); sysThreadDelete(s_musThread); }
    sysThreadWaitEnd(s_mixThread);
    sysThreadDelete(s_mixThread);
    AUDIO_StopDMA();
    AUDIO_RegisterDMACallback(0);
    s_dev = false;
    musicClose();
    if (s_mh) { mpg123_delete(s_mh); s_mh = 0; }
}

void soundPlay(const char* name, float volume, float pitch, int catOverride) {
    if (!s_dev || !name || !name[0] || s_master <= 0.0f || volume <= 0.0f) return;
    const int cat = catOverride >= 0 && catOverride < SND_CAT_COUNT ? catOverride : categoryOfName(name);
    volume *= s_catVol[cat];
    if (volume <= 0.0f) return;
    if (volume > 1.0f) volume = 1.0f;
    if (pitch < 0.1f) pitch = 0.1f;
    if (pitch > 4.0f) pitch = 4.0f;
    Lock lock;
    if (strcmp(name, "ambient.cave") == 0) {
        if (s_cave.index.empty()) return;
        for (const Voice& v : s_voices) if (v.playing && v.cat == SND_CAT_AMBIENT && v.entry < 0) return;
        if (s_cavePending < 0) { s_caveVol = volume; s_cavePitch = pitch; s_cavePending = rand() % (int)s_cave.index.size(); }
        return;
    }
    const int first = findFirst(name);
    if (first < 0) return;
    int variants = 1;
    while (first + variants < (int)s_sfx.index.size() && strcmp(s_sfx.index[first + variants].name, name) == 0) variants++;

    const bool spread = strcmp(name, "ambient.weather.rain") == 0;
    int same = 0;
    for (const Voice& v : s_voices) if (v.playing && v.entry >= first && v.entry < first + variants) {
        same++;
        if (spread && v.pos < v.count / MAX_SAME) return;
    }
    if (same >= (spread ? MAX_SAME : MAX_HITS)) return;
    startVoice(s_sfx, first + (variants > 1 ? rand() % variants : 0), cat, volume, pitch);
}

void soundLoop(const char* name, float volume, float pitch) {
    const int e = s_sfx.index.empty() ? -1 : findFirst(name);
    if (e < 0) return;
    volume = s_master > 0.0f ? (volume > 1.0f ? 1.0f : volume) * s_catVol[categoryOfName(name)] : 0.0f;
    if (pitch < 0.1f) pitch = 0.1f;
    Lock lock;
    Voice* v = 0;
    for (Voice& o : s_voices) if (o.playing && o.loop && o.entry == e) v = &o;
    if (volume <= 0.0f) { if (v) v->playing = false; return; }
    if (!v) { startVoice(s_sfx, e, categoryOfName(name), volume, pitch, true); return; }
    v->step = (unsigned int)((float)s_sfx.rate / RATE * pitch * 65536.0f);
    v->vol = volume;
}

void uiSound(int sfx) {
    static const char* const kNames[] = { "ui.press", "ui.back", "ui.focus", "ui.scroll", "ui.craft", "ui.craftfail" };
    if (sfx < 0 || sfx >= (int)(sizeof kNames / sizeof *kNames)) return;
    float pitch = 1.0f;
    if (sfx == UI_SFX_FOCUS) pitch = 0.943874f + (1.059463f - 0.943874f) * ((float)rand() / (float)RAND_MAX);
    soundPlay(kNames[sfx], 1.0f, pitch);
}

void soundStopAll(void) { Lock lock; s_cavePending = -1; for (Voice& v : s_voices) v.playing = false; }
void soundStopWorld(void) { Lock lock; s_cavePending = -1; for (Voice& v : s_voices) if (v.cat != SND_CAT_UI) v.playing = false; }
void soundSetVolume(float v) { s_master = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
void soundSetCategoryVolume(int cat, float v) {
    if (cat < 0 || cat >= SND_CAT_COUNT) return;
    s_catVol[cat] = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    if (cat == SND_CAT_MUSIC && s_catVol[cat] <= 0.0f) { Lock lock; musicClose(); }
}

void soundMusicUpdate(void) {
    if (!s_dev || (s_music.index.empty() && s_cdPending < 0) || s_catVol[SND_CAT_MUSIC] <= 0.0f) return;
    if (s_musPlaying && s_cdPlaying < 0 && s_musLast >= 0 && trackDomain(s_musLast) != wantedDomain()) {
        Lock lock;
        musicClose();
        s_musNextAt = 0;
        return;
    }
    if (s_musPlaying) return;
    if (s_musOpen) {
        { Lock lock; musicClose(); }
        s_cdPlaying = -1;
        armGap();
        return;
    }
    if (s_musNextAt && (int)(ticksMs() - s_musNextAt) < 0) return;
    s_musNextAt = 0;
    musicStart();
}

void soundMusicStop(void) {
    { Lock lock; musicClose(); }
    s_cdPending = s_cdPlaying = -1;
    armGap();
}

void soundPowerResume(void) {}

void soundPlayRecord(int disc, float x, float y, float z) {
    if (disc < 0 && s_cdPending < 0 && s_cdPlaying < 0 && s_musPlaying) return;
    { Lock lock; musicClose(); }
    s_cdPlaying = -1;
    if (disc >= 0) {
        s_cdX = x; s_cdY = y; s_cdZ = z;
        s_cdGain = 1.0f;
        s_cdPending = disc;
        s_musNextAt = 0;
    } else {
        s_cdPending = -1;
        armGap();
    }
}

void soundSetListener(float x, float y, float z) {
    if (s_cdPlaying < 0 && s_cdPending < 0) return;
    const float dx = x - s_cdX, dy = y - s_cdY, dz = z - s_cdZ;
    const float g = 1.0f - sqrtf(dx * dx + dy * dy + dz * dz) / 64.0f;
    s_cdGain = g < 0.0f ? 0.0f : g > 1.0f ? 1.0f : g;
}

const char* soundMusicCurrentTrack(void) {
    if (!s_musPlaying) return 0;
    if (s_cdPlaying >= 0 && s_cdPlaying < (int)s_cds.index.size()) return s_cds.index[s_cdPlaying].name;
    return s_musLast >= 0 && s_musLast < (int)s_music.index.size() ? s_music.index[s_musLast].name : 0;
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
