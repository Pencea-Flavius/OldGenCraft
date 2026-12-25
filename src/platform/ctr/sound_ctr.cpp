
#include "platform/audio/sound.h"
#include "render/c3d/ctr_screens.h"
#include "platform/path.h"
#include "world/level/dimension.h"
#include "platform/sys.h"
#include <3ds.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <utility>
#include <vector>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"

unsigned int g_musCutShort, g_musCutLeftMs, g_musLoopStops;
#if PROF
unsigned int g_profSndEmpty = 0, g_profSndWorst = 0;
#endif
extern bool g_worldBuilt;

namespace {
const int RATE = 22050, MAX_VOICES = 16, MAX_SAME = 3 , MAX_HITS = 8 ;
const unsigned int PACK_MAGIC = 0x4753434DU;
const unsigned int MUSIC_MAGIC = 0x34554D4DU;

struct Entry { char name[24]; unsigned int offset, frames; };
struct Pack {
    std::vector<Entry> index;
    std::vector<unsigned char> adpcm;
    std::vector<unsigned int> at;
    unsigned int rate = 0, pcmBase = 0;
    char path[320] = "";
};
Pack s_sfx, s_cave, s_music, s_cds;

std::vector<std::string> s_musFiles;
std::vector<int> s_musFileOf;

struct Ima {
    static const short kStep[89];
    int pred, index;
    int step(int n) {
        static const signed char kIndex[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
        const int st = kStep[index];
        int d = st >> 3;
        if (n & 1) d += st >> 2;
        if (n & 2) d += st >> 1;
        if (n & 4) d += st;
        pred += n & 8 ? -d : d;
        if (pred > 32767) pred = 32767;
        if (pred < -32768) pred = -32768;
        index += kIndex[n & 7];
        if (index < 0) index = 0;
        if (index > 88) index = 88;
        return pred;
    }
    int encode(int sample) {
        int d = sample - pred, st = kStep[index], n = 0;
        if (d < 0) { n = 8; d = -d; }
        if (d >= st) { n |= 4; d -= st; }
        if (d >= st >> 1) { n |= 2; d -= st >> 1; }
        if (d >= st >> 2) n |= 1;
        step(n);
        return n;
    }
};
const short Ima::kStep[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55,
    60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544,
    598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767 };

bool rawClip(const char* name) { return strncmp(name, "ui.", 3) == 0 || strcmp(name, "random.click") == 0; }

bool packClip(FILE* f, unsigned int count, std::vector<unsigned char>& out, bool raw = false) {
    if (raw) {
        const size_t o = out.size();
        out.resize(o + count);
        return fread(&out[o], 1, count, f) == count;
    }
    static signed char in[4096];
    Ima c = { 0, 0 };
    size_t o = out.size();
    out.resize(o + (count + 1) / 2);
    for (unsigned int i = 0; i < count;) {
        const unsigned int n = count - i < 4096 ? count - i : 4096;
        if (fread(in, 1, n, f) != n) return false;
        for (unsigned int k = 0; k < n; k++, i++) {
            const int q = c.encode(in[k] * 256);
            if (i & 1) out[o++] |= (unsigned char)(q << 4); else out[o] = (unsigned char)q;
        }
    }
    return true;
}

struct Clip {
    static const unsigned int KEEP = 64;
    short pcm[KEEP];
    const unsigned char* from;
    unsigned int made;
    Ima c;
    bool raw;
    void open(const unsigned char* p, bool r) { from = p; raw = r; made = 0; c.pred = c.index = 0; }
    short operator[](unsigned int i) {
        if (raw) return (short)((signed char)from[i] * 256);
        for (; i >= made; made++) pcm[made % KEEP] = (short)c.step(from[made / 2] >> (made & 1 ? 4 : 0) & 15);
        return pcm[i % KEEP];
    }
};

struct Voice {
    Clip frames;
    unsigned int count;
    unsigned int pos, frac, step;
    float vol;
    int cat, entry;
    bool playing, loop;
};
Voice s_voices[MAX_VOICES];
bool s_dev = false;
float s_master = 1.0f, s_catVol[SND_CAT_COUNT];

const int MP3_KEEP = 98304;
struct Mp3 {
    mp3dec_t dec;
    unsigned char in[MP3_KEEP];
    int at, fill;
} s_mp3;
FILE* s_musFile = 0;
unsigned int s_musLeft = 0;
unsigned int s_musGen = 0;
bool s_musEof = false;
bool s_musPlaying = false, s_musOpen = false;
std::vector<bool> s_heard;
int s_musLast = -1, s_cdPlaying = -1, s_cdPending = -1;
float s_cdGain = 1.0f, s_cdX, s_cdY, s_cdZ;
unsigned int s_musNextAt = 0;
RecursiveLock s_mutex, s_musMutex;
unsigned int ticksMs() { return (unsigned int)(sysTimeUs64() / 1000); }

struct Lock {
    Lock() { RecursiveLock_Lock(&s_mutex); }
    ~Lock() { RecursiveLock_Unlock(&s_mutex); }
};

struct MusicLock {
    MusicLock() { RecursiveLock_Lock(&s_musMutex); }
    ~MusicLock() { RecursiveLock_Unlock(&s_musMutex); }
};

bool readHeader(const char* path, unsigned int magic, Pack& p, bool loadPcm, bool uiOnly = false) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    setvbuf(f, 0, _IOFBF, 32768);
    unsigned int h[4];
    bool ok = fread(h, sizeof h, 1, f) == 1;
    ok = ok && h[0] == magic && h[1] && h[3];
    if (ok) {
        p.index.resize(h[1]);
        ok = fread(p.index.data(), sizeof(Entry), h[1], f) == h[1];
    }
    if (ok && loadPcm) {
        if (uiOnly) {
            std::vector<Entry> ui;
            for (const Entry& e : p.index) if (rawClip(e.name)) ui.push_back(e);
            p.index.swap(ui);
        } else p.adpcm.reserve(h[2] / 2 + h[1] + 32768);
        p.at.resize(p.index.size());
        for (unsigned int i = 0; ok && i < p.index.size(); i++) {
            const long want = (long)(sizeof h + sizeof(Entry) * h[1] + p.index[i].offset);
            p.at[i] = p.adpcm.size();
            ok = (ftell(f) == want || fseek(f, want, SEEK_SET) == 0) && packClip(f, p.index[i].frames, p.adpcm, rawClip(p.index[i].name));
        }
    }
    fclose(f);
    if (!ok) { p.index.clear(); p.adpcm.clear(); return false; }
    p.rate = h[3];
    p.pcmBase = sizeof h + sizeof(Entry) * h[1];
    snprintf(p.path, sizeof p.path, "%s", path);
    return true;
}
bool load(const char* rel, unsigned int magic, Pack& p, bool pcm) {
    return readHeader(assetPath(rel), magic, p, pcm) || readHeader(rel, magic, p, pcm);
}

const int BLOCK = 256;
void mixBlock(short* out) {
    const int n = BLOCK;
    static std::vector<float> mix;
    mix.assign(n, 0.0f);
    for (Voice& v : s_voices) {
        if (!v.playing) continue;
        const float vol = v.vol, fvol = v.vol / 65536.0f;
        for (int i = 0; i < n; i++) {
            if (v.pos >= v.count) {
                if (!v.loop) { v.playing = false; break; }
                v.pos = 0;
                v.frames.open(v.frames.from, v.frames.raw);
            }
            const int a = v.frames[v.pos], b = v.pos + 1 < v.count ? v.frames[v.pos + 1] : a;
            mix[i] += (float)a * vol + (float)((b - a) * (int)(v.frac >> 1)) * 2.0f * fvol;
            v.frac += v.step;
            v.pos += v.frac >> 16;
            v.frac &= 0xFFFF;
        }
    }

    static float gain = 1.0f;
    const float ROOM = 26000.0f;
    float peak = 0.0f;
    for (int i = 0; i < n; i++) if (fabsf(mix[i]) > peak) peak = fabsf(mix[i]);
    peak *= s_master;
    const float loud = peak > ROOM ? ROOM / peak : 1.0f, to = loud < gain ? loud : gain + (loud - gain) * 0.1f;
    const float ramp = (to - gain) / 32.0f;
    for (int i = 0; i < n; i++) {
        if (i < 32) gain += ramp;
        float s = mix[i] * s_master * gain;
        if (s > 32767.0f) s = 32767.0f;
        if (s < -32768.0f) s = -32768.0f;
        out[i] = (short)s;
    }
}

bool musicBlock(short* out) {
    if (!s_musPlaying) return false;
    mp3dec_frame_info_t info;
    int n = 0;
    while (n <= 0) {
        if (s_mp3.fill < 4096 && !s_musEof) return false;
        static short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
        n = mp3dec_decode_frame(&s_mp3.dec, s_mp3.in + s_mp3.at, s_mp3.fill, pcm, &info);
        if (info.frame_bytes <= 0) {
            if (s_musEof) s_musPlaying = false; else s_mp3.fill = 0;
            return false;
        }
        s_mp3.fill -= info.frame_bytes;
        s_mp3.at += info.frame_bytes;

        for (int i = 0; i < n; i++) out[i] = pcm[i * info.channels];
    }
    for (int i = n; i < 1152; i++) out[i] = 0;
    return true;
}

const int RING = 7, MUS_RING = 6;
ndspWaveBuf s_blocks[RING], s_musBlocks[MUS_RING];
LightEvent s_played;
SysThread s_musThread = -1;
Thread s_mixThread = 0;
volatile bool s_run = false;
void setGain(int ch, float g) {
    float m[12] = { g, g };
    ndspChnSetMix(ch, m);
}
void mixThread(void*) {
    while (s_run) {
        LightEvent_Wait(&s_played);
#if PROF
        { int left = 0; for (ndspWaveBuf& b : s_blocks) left += b.status == NDSP_WBUF_QUEUED || b.status == NDSP_WBUF_PLAYING; if (!left) g_profSndEmpty++; }
#endif
        for (ndspWaveBuf& b : s_blocks) {
            if (b.status != NDSP_WBUF_DONE && b.status != NDSP_WBUF_FREE) continue;
            { Lock lock; mixBlock(b.data_pcm16); }
            DSP_FlushDataCache(b.data_pcm16, BLOCK * 2);
            ndspChnWaveBufAdd(0, &b);
        }
        static float was = -1;
        const float gain = s_master * s_catVol[SND_CAT_MUSIC] * (s_cdPlaying >= 0 ? s_cdGain : 1.0f);
        if (gain != was) setGain(1, was = gain);
        static unsigned int gen = 0;
        if (gen != s_musGen) { gen = s_musGen; ndspChnWaveBufClear(1); }
        for (ndspWaveBuf& b : s_musBlocks) {
            if (b.status == NDSP_WBUF_QUEUED || b.status == NDSP_WBUF_PLAYING) continue;
            MusicLock lock;
#if PROF
            const unsigned int t0 = sysTimeUs();
#endif
            if (!musicBlock(b.data_pcm16)) break;
#if PROF
            if (sysTimeUs() - t0 > g_profSndWorst) g_profSndWorst = sysTimeUs() - t0;
#endif
            DSP_FlushDataCache(b.data_pcm16, 1152 * 2);
            ndspChnWaveBufAdd(1, &b);
            LightEvent_Signal(&s_played);
            break;
        }
    }
}

void musicFeed() {
    static unsigned char buf[8192];
    unsigned int gen;
    {
        MusicLock lock;
        if (!s_musOpen || s_musEof || s_mp3.fill > MP3_KEEP - (int)sizeof buf) return;
        gen = s_musGen;
    }
    const unsigned int want = s_musLeft < sizeof buf ? s_musLeft : sizeof buf;
    const unsigned int got = want ? (unsigned int)fread(buf, 1, want, s_musFile) : 0;
    s_musLeft -= got;
    MusicLock lock;
    if (gen != s_musGen) return;
    if (s_mp3.at + s_mp3.fill + (int)got > MP3_KEEP) {
        memmove(s_mp3.in, s_mp3.in + s_mp3.at, s_mp3.fill);
        s_mp3.at = 0;
    }
    memcpy(s_mp3.in + s_mp3.at + s_mp3.fill, buf, got);
    s_mp3.fill += got;
    if (got < want || !s_musLeft) s_musEof = true;
}
void startVoice(const Pack& p, int e, int cat, float volume, float pitch, bool loop = false);

volatile int s_cavePending = -1;
float s_caveVol, s_cavePitch;
void caveFeed() {
    const int i = s_cavePending;
    if (i < 0) return;
    const Entry& e = s_cave.index[i];
    std::vector<unsigned char> clip;
    FILE* f = fopen(s_cave.path, "rb");
    const bool ok = f && fseek(f, (long)(s_cave.pcmBase + e.offset), SEEK_SET) == 0 && packClip(f, e.frames, clip);
    if (f) fclose(f);
    Lock lock;
    if (ok && s_cavePending == i) {
        s_cave.adpcm.swap(clip);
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
        v.frames.open(p.adpcm.data() + (&p == &s_cave ? 0 : p.at[e]), &p == &s_sfx && rawClip(p.index[e].name));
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
    if (!s_musFile || fseek(s_musFile, (long)(p.pcmBase + e.offset), SEEK_SET) != 0) { s_cdPending = -1; armGap(); return; }
    s_musLeft = e.frames;
    MusicLock lock;
    if (disc != s_cdPending) return;
    mp3dec_init(&s_mp3.dec);
    s_mp3.at = s_mp3.fill = 0;
    s_musGen++;
    s_musEof = false;
    s_cdPlaying = disc;
    s_cdPending = -1;
    s_musOpen = s_musPlaying = true;
}
}

static Thread s_loadThread = 0;
static char s_sfxPath[320];
static void loadSounds(void*) {
    static Pack p;
    if (!readHeader(s_sfxPath, PACK_MAGIC, p, true)) { printf("sound: no data/sound/sounds.bin -- no effects\n"); return; }
    Lock lock;
    std::swap(s_sfx, p);
}

void soundInit(void) {
    RecursiveLock_Init(&s_mutex);
    RecursiveLock_Init(&s_musMutex);
    srand((unsigned)time(0) * 2654435761u);
    for (float& v : s_catVol) v = 1.0f;
    load("data/sound/caves.bin", PACK_MAGIC, s_cave, false);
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

    if (R_FAILED(ndspInit())) { printf("sound: no sdmc:/3ds/dspfirm.cdc -- silent\n"); return; }
    short* mem = (short*)linearAlloc(RING * BLOCK * 2 + MUS_RING * 1152 * 2);
    if (!mem) { ndspExit(); return; }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    for (int ch = 0; ch < 2; ch++) {
        ndspChnReset(ch);
        ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
        ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
        ndspChnSetRate(ch, ch ? 44100.0f : (float)RATE);
        setGain(ch, 1.0f);
    }
    for (ndspWaveBuf& b : s_blocks) { b.data_pcm16 = mem; b.nsamples = BLOCK; mem += BLOCK; }
    for (ndspWaveBuf& b : s_musBlocks) { b.data_pcm16 = mem; b.nsamples = 1152; mem += 1152; }
    LightEvent_Init(&s_played, RESET_ONESHOT);
    s_run = true;

    if (R_FAILED(APT_SetAppCpuTimeLimit(80)) && R_FAILED(APT_SetAppCpuTimeLimit(60))) APT_SetAppCpuTimeLimit(30);
    s_mixThread = threadCreate(mixThread, 0, 40 * 1024, 0x18, 1, false);
    if (!s_mixThread) s_mixThread = threadCreate(mixThread, 0, 40 * 1024, 0x20, -2, false);
    s_dev = s_mixThread != 0;
    if (!s_dev) { s_run = false; printf("sound: no mixer thread -- silent\n"); return; }
    ndspSetCallback([](void*) { LightEvent_Signal(&s_played); }, 0);
    s_musThread = sysThreadCreate("music", musicThread, 0x1C, 0x8000, 0);
    snprintf(s_sfxPath, sizeof s_sfxPath, "%s", assetPath("data/sound/sounds.bin"));
    readHeader(s_sfxPath, PACK_MAGIC, s_sfx, true, true);
    if (s_musThread >= 0) sysThreadStart(s_musThread, 0, 0);
    s_loadThread = threadCreate(loadSounds, 0, 32 * 1024, 0x30, 1, false);
    if (!s_loadThread) s_loadThread = threadCreate(loadSounds, 0, 32 * 1024, 0x31, -2, false);
    if (!s_loadThread) loadSounds(0);
}

void soundShutdown(void) {
    if (!s_dev) return;
    s_run = false;
    if (s_loadThread) { threadJoin(s_loadThread, U64_MAX); threadFree(s_loadThread); s_loadThread = 0; }
    if (s_musThread >= 0) { sysThreadWaitEnd(s_musThread); sysThreadDelete(s_musThread); }
    LightEvent_Signal(&s_played);
    threadJoin(s_mixThread, U64_MAX);
    threadFree(s_mixThread);
    ndspSetCallback(0, 0);
    ndspExit();
    s_dev = false;
    musicClose();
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
    Lock lock;
    const int e = findFirst(name);
    if (e < 0) return;
    volume = s_master > 0.0f ? (volume > 1.0f ? 1.0f : volume) * s_catVol[categoryOfName(name)] : 0.0f;
    if (pitch < 0.1f) pitch = 0.1f;
    Voice* v = 0;
    for (Voice& o : s_voices) if (o.playing && o.loop && o.entry == e) v = &o;
    if (volume <= 0.0f) { if (v) v->playing = false; return; }
    if (!v) { startVoice(s_sfx, e, categoryOfName(name), volume, pitch, true); return; }
    v->step = (unsigned int)((float)s_sfx.rate / RATE * pitch * 65536.0f);
    v->vol = volume;
}

void uiSound(int sfx) {
    if (ctrMenuJump()) return;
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
    if (cat == SND_CAT_MUSIC && s_catVol[cat] <= 0.0f) { MusicLock lock; musicClose(); }
}

void soundMusicUpdate(void) {
    if (!s_dev || (s_music.index.empty() && s_cdPending < 0) || s_catVol[SND_CAT_MUSIC] <= 0.0f) return;
    if (s_musPlaying && s_cdPlaying < 0 && s_musLast >= 0 && trackDomain(s_musLast) != wantedDomain()) {
        MusicLock lock;
        musicClose();
        s_musNextAt = 0;
        return;
    }
    if (s_musPlaying) return;
    if (s_musOpen) {
        { MusicLock lock; musicClose(); }
        s_cdPlaying = -1;
        armGap();
        return;
    }
    if (s_musNextAt && (int)(ticksMs() - s_musNextAt) < 0) return;
    s_musNextAt = 0;
    musicStart();
}

void soundMusicStop(void) {
    { MusicLock lock; musicClose(); }
    s_cdPending = s_cdPlaying = -1;
    armGap();
}

void soundPowerResume(void) {}

void soundPlayRecord(int disc, float x, float y, float z) {
    if (disc < 0 && s_cdPending < 0 && s_cdPlaying < 0 && s_musPlaying) return;
    { MusicLock lock; musicClose(); }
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
