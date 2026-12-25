
#ifndef PS2_SOUND_DIAG
#define PS2_SOUND_DIAG 0
#endif
#include "platform/audio/sound.h"
#include "platform/path.h"
#include "platform/sys.h"
#include "world/level/dimension.h"
#include <audsrv.h>
#include <kernel.h>
#include <delaythread.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <mad.h>
#include <fcntl.h>
#include <unistd.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

extern "C" {
extern unsigned char libsd_irx[];  extern unsigned int size_libsd_irx;
extern unsigned char audsrv_irx[]; extern unsigned int size_audsrv_irx;
}

unsigned int g_musCutShort, g_musCutLeftMs, g_musLoopStops;
extern bool g_worldBuilt;

namespace {
const int RATE = 44100, MAX_VOICES = 16, MAX_SAME = 3 , MAX_HITS = 8 ;
const unsigned int PACK_MAGIC = 0x4753434DU, MUSIC_MAGIC = 0x34554D4DU;

const unsigned int CACHE_BYTES = 1536u << 10;
const int BLOCK = 1024;

struct Entry { char name[24]; unsigned int offset, frames; };
struct Pack {
    std::vector<Entry> index;
    unsigned int rate = 0, pcmBase = 0;
    char path[320] = "";
    FILE* f = 0;
};
Pack s_sfx, s_cave, s_cds;

std::vector<Entry> s_music;
std::vector<std::string> s_musFiles;
std::vector<int> s_musFileOf;

struct Cached { const Pack* pack; int entry; signed char* pcm; unsigned int bytes, stamp; };
std::vector<Cached> s_cache;
unsigned int s_cacheBytes = 0, s_stamp = 0, s_reads = 0;

struct Voice {
    const signed char* frames;
    unsigned int count;
    unsigned long long pos, step;
    int vol;
    int cat, entry;
    const Pack* pack;
    bool playing, loop;
};
Voice s_voices[MAX_VOICES];
bool s_ok = false;
float s_master = 1.0f, s_catVol[SND_CAT_COUNT];
int s_lock = -1, s_thread = -1;
int s_io = -1, s_wakeReader = -1;
volatile bool s_run = false;
volatile int s_alive = 0;

struct mad_stream s_ms;
struct mad_frame s_mf;
struct mad_synth s_my;
bool s_madOpen = false;
unsigned char s_in[16 * 1024 + MAD_BUFFER_GUARD];
unsigned int s_inLen = 0;
short s_pcm[1152];
int s_pcmAt = 0, s_pcmLen = 0;
int s_musFd = -1;
volatile unsigned int s_musLeft = 0;

unsigned char s_next[14 * 1024];
volatile unsigned int s_nextLen = 0;
bool s_musWait = false;
bool s_musEof = false;
bool s_musPlaying = false, s_musOpen = false;
std::vector<bool> s_heard;
int s_musLast = -1, s_cdPlaying = -1, s_cdPending = -1;
float s_cdGain = 1.0f, s_cdX, s_cdY, s_cdZ;
unsigned int s_musNextAt = 0;

unsigned long long s_mixUs = 0, s_mp3Us = 0, s_diagT0 = 0;

unsigned int nowMs() { return (unsigned int)(sysTimeUs64() / 1000ull); }

struct Lock {
    const int sema;
    Lock(int s = s_lock) : sema(s) { if (sema >= 0) WaitSema(sema); }
    ~Lock() { if (sema >= 0) SignalSema(sema); }
};

bool readHeader(const char* path, unsigned int magic, Pack& p) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    unsigned int h[4];
    bool ok = fread(h, sizeof h, 1, f) == 1 && h[0] == magic && h[1] && h[3];
    if (ok) {
        p.index.resize(h[1]);
        ok = fread(p.index.data(), sizeof(Entry), h[1], f) == h[1];
    }
    fclose(f);
    if (!ok) { p.index.clear(); return false; }
    p.rate = h[3];
    p.pcmBase = sizeof h + sizeof(Entry) * h[1];
    snprintf(p.path, sizeof p.path, "%s", path);
    return true;
}
bool load(const char* rel, unsigned int magic, Pack& p) {
    return readHeader(assetPath(rel), magic, p) || readHeader(rel, magic, p);
}

bool inUse(const signed char* pcm) {
    for (const Voice& v : s_voices) if (v.playing && v.frames == pcm) return true;
    return false;
}

const signed char* cachedPcm(const Pack& p, int e) {
    for (Cached& c : s_cache)
        if (c.pack == &p && c.entry == e) { c.stamp = ++s_stamp; return c.pcm; }
    return 0;
}

struct Wanted { const Pack* pack; int entry, cat; float volume, pitch; bool loop; };
Wanted s_wanted[16];
int s_wantedN = 0;

void loadPcm(Pack& p, int e) {
    const unsigned int bytes = p.index[e].frames;
    if (bytes > CACHE_BYTES) return;
    signed char* pcm = (signed char*)malloc(bytes);
    if (!pcm) return;
    if (!p.f) p.f = fopen(p.path, "rb");
    const bool ok = p.f && fseek(p.f, (long)(p.pcmBase + p.index[e].offset), SEEK_SET) == 0 &&
                    fread(pcm, 1, bytes, p.f) == bytes;
    Lock lock;
    while (ok && s_cacheBytes + bytes > CACHE_BYTES) {
        int old = -1;
        for (int i = 0; i < (int)s_cache.size(); i++)
            if (!inUse(s_cache[i].pcm) && (old < 0 || s_cache[i].stamp < s_cache[old].stamp)) old = i;
        if (old < 0) { free(pcm); return; }
        free(s_cache[old].pcm);
        s_cacheBytes -= s_cache[old].bytes;
        s_cache.erase(s_cache.begin() + old);
    }
    if (!ok) { free(pcm); return; }
    s_reads++;
    s_cache.push_back({ &p, e, pcm, bytes, ++s_stamp });
    s_cacheBytes += bytes;
}

enum { MUS_OVERWORLD, MUS_NETHER, MUS_END };
int trackDomain(int i) {
    const char* n = s_music[i].name;
    return strncmp(n, "nether", 6) == 0 ? MUS_NETHER : strncmp(n, "the_end", 7) == 0 ? MUS_END : MUS_OVERWORLD;
}
int wantedDomain() { return dimIsEnd() ? MUS_END : dimIsNether() ? MUS_NETHER : MUS_OVERWORLD; }

int pickTrack() {
    const int n = (int)s_music.size(), domain = wantedDomain();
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
    Lock io(s_io);
    Lock lock;
    s_nextLen = 0;
    s_musPlaying = false;
    s_musOpen = false;
    if (s_madOpen) { mad_synth_finish(&s_my); mad_frame_finish(&s_mf); mad_stream_finish(&s_ms); s_madOpen = false; }
    s_inLen = 0; s_pcmAt = s_pcmLen = 0; s_musEof = false;
    if (s_musFd >= 0) { close(s_musFd); s_musFd = -1; }
    s_musLeft = 0;
}

void armGap() {
    if (!g_worldBuilt) { s_musNextAt = 0; return; }
    s_musNextAt = nowMs() + (unsigned int)(rand() % (20 * 60 * 3)) * 50u;
    if (!s_musNextAt) s_musNextAt = 1;
}

void musicStart() {
    const int disc = s_cdPending;
    const std::vector<Entry>& idx = disc >= 0 ? s_cds.index : s_music;
    if (disc >= (int)idx.size() || (disc < 0 && idx.empty())) { s_cdPending = -1; return; }
    const int i = disc >= 0 ? disc : pickTrack();
    const Entry& e = idx[i];
    const char* path = disc >= 0 ? s_cds.path : s_musFiles[s_musFileOf[i]].c_str();
    const unsigned int at = disc >= 0 ? s_cds.pcmBase + e.offset : e.offset;
    const int fd = open(path, O_RDONLY);
    if (fd < 0 || lseek(fd, (off_t)at, SEEK_SET) != (off_t)at) {
        printf("[PS2S] music: cannot open %s at %u (fd %d)\n", path, at, fd);
        if (fd >= 0) close(fd);
        armGap();
        return;
    }
    printf("[PS2S] music: %s\n", e.name);
    Lock lock;
    mad_stream_init(&s_ms); mad_frame_init(&s_mf); mad_synth_init(&s_my);
    s_madOpen = true;
    s_inLen = 0; s_pcmAt = s_pcmLen = 0; s_musEof = false;
    s_musFd = fd;
    s_musLeft = e.frames;
    s_cdPlaying = disc;
    s_cdPending = -1;
    s_musOpen = s_musPlaying = true;
}

static inline short madToS16(mad_fixed_t v) {
    v += 1L << (MAD_F_FRACBITS - 16);
    if (v >= MAD_F_ONE) v = MAD_F_ONE - 1;
    if (v < -MAD_F_ONE) v = -MAD_F_ONE;
    return (short)(v >> (MAD_F_FRACBITS + 1 - 16));
}

bool musicFill() {
    s_musWait = !s_musEof && s_musLeft && !s_nextLen;
    if (s_musWait) { SignalSema(s_wakeReader); return false; }
    unsigned int keep = 0;
    if (s_ms.next_frame) {
        keep = (unsigned int)(s_ms.bufend - s_ms.next_frame);
        memmove(s_in, s_ms.next_frame, keep);
    }
    if (s_musEof) return false;
    if (!s_musLeft) {
        memset(s_in + keep, 0, MAD_BUFFER_GUARD);
        s_inLen = keep + MAD_BUFFER_GUARD;
        mad_stream_buffer(&s_ms, s_in, s_inLen);
        s_musEof = true;
        return true;
    }
    const unsigned int got = s_nextLen;
    if (keep + got > 16 * 1024) keep = 0;
    memcpy(s_in + keep, s_next, got);
    s_musLeft = s_musLeft - got;
    s_inLen = keep + got;
    s_nextLen = 0;
    SignalSema(s_wakeReader);
    mad_stream_buffer(&s_ms, s_in, s_inLen);
    return true;
}

int musicDecode(short* out, int n) {
    int have = 0;
    int stuck = 0;
    while (have < n) {
        if (s_pcmAt < s_pcmLen) {
            int k = s_pcmLen - s_pcmAt;
            if (k > n - have) k = n - have;
            memcpy(out + have, s_pcm + s_pcmAt, k * sizeof(short));
            have += k; s_pcmAt += k;
            continue;
        }
        if (mad_frame_decode(&s_mf, &s_ms) != 0) {
            if (s_ms.error == MAD_ERROR_BUFLEN || s_ms.error == MAD_ERROR_BUFPTR) {
                if (!musicFill() || ++stuck > 64) break;
                continue;
            }
            if (MAD_RECOVERABLE(s_ms.error)) continue;
            break;
        }
        stuck = 0;
        mad_synth_frame(&s_my, &s_mf);
        const int len = s_my.pcm.length;
        for (int i = 0; i < len; i++) s_pcm[i] = madToS16(s_my.pcm.samples[0][i]);
        s_pcmAt = 0; s_pcmLen = len;
    }
    return have;
}

void mixBlock(short* out) {
    static int mix[BLOCK];
    static short mus[BLOCK];
    memset(mix, 0, sizeof mix);
    for (Voice& v : s_voices) {
        if (!v.playing) continue;
        for (int i = 0; i < BLOCK; i++) {
            const unsigned int f = (unsigned int)(v.pos >> 16);
            if (f >= v.count) { if (v.loop) { v.pos = 0; i--; continue; } v.playing = false; break; }
            const int a = v.frames[f], b = f + 1 < v.count ? v.frames[f + 1] : a;
            const int s = (a << 8) + (((b - a) * (int)(v.pos & 0xFFFF)) >> 8);
            mix[i] += (s * v.vol) >> 8;
            v.pos += v.step;
        }
    }
    if (s_musPlaying && s_madOpen) {
        const unsigned long long t0 = sysTimeUs64();
        const int got = musicDecode(mus, BLOCK);
        s_mp3Us += sysTimeUs64() - t0;
        const int vol = (int)(s_catVol[SND_CAT_MUSIC] * (s_cdPlaying >= 0 ? s_cdGain : 1.0f) * 256.0f);
        for (int i = 0; i < got; i++) mix[i] += (mus[i] * vol) >> 8;
        if (got < BLOCK && !s_musWait) s_musPlaying = false;
    }
    const int master = (int)(s_master * 256.0f);
    for (int i = 0; i < BLOCK; i++) {
        int s = (mix[i] * master) >> 8;
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        out[2 * i] = out[2 * i + 1] = (short)s;
    }
}

void mixerThread(void*) {
    static short buf[BLOCK * 2] __attribute__((aligned(64)));
    while (s_run) {
        audsrv_wait_audio(sizeof buf);
        const unsigned long long t0 = sysTimeUs64();
        { Lock lock; mixBlock(buf); }
        const unsigned long long t1 = sysTimeUs64();
        s_mixUs += t1 - t0;
        audsrv_play_audio((const char*)buf, sizeof buf);
        static int tick = 0;
        if (++tick >= 10) { tick = 0; SignalSema(s_wakeReader); }
        if (PS2_SOUND_DIAG && t1 - s_diagT0 >= 10000000ull) {
            const double s = (t1 - s_diagT0) / 1000000.0;
            printf("[PS2S] mix %.2f ms/s (of which mp3 %.2f) | sfx cache %u KB, %u reads\n",
                   s_mixUs / 1000.0 / s, s_mp3Us / 1000.0 / s, s_cacheBytes >> 10, s_reads);
            s_mixUs = s_mp3Us = 0; s_reads = 0; s_diagT0 = t1;
        }
    }
    s_alive = s_alive - 1;
    ExitThread();
}

void startVoice(const Pack& p, int e, int cat, float volume, float pitch, bool loop = false);
void loadWanted() {
    for (;;) {
        Wanted w;
        { Lock lock; if (!s_wantedN) return; w = s_wanted[0]; }
        loadPcm(const_cast<Pack&>(*w.pack), w.entry);
        Lock lock;
        if (!s_wantedN || s_wanted[0].pack != w.pack || s_wanted[0].entry != w.entry) continue;
        for (int i = 1; i < s_wantedN; i++) s_wanted[i - 1] = s_wanted[i];
        s_wantedN--;
        if (cachedPcm(*w.pack, w.entry)) startVoice(*w.pack, w.entry, w.cat, w.volume, w.pitch, w.loop);
    }
}

void readerThread(void*) {
    for (;;) {
        WaitSema(s_wakeReader);
        if (!s_run) break;
        loadWanted();
        soundMusicUpdate();
        Lock io(s_io);
        if (s_musFd < 0 || s_nextLen || !s_musLeft) continue;
        const int got = (int)read(s_musFd, s_next, s_musLeft < sizeof s_next ? s_musLeft : sizeof s_next);
        if (got > 0) s_nextLen = (unsigned int)got;
        else s_musLeft = 0;
    }
    s_alive = s_alive - 1;
    ExitThread();
}

void startVoice(const Pack& p, int e, int cat, float volume, float pitch, bool loop) {
    for (Voice& v : s_voices) {
        if (v.playing) continue;
        const signed char* pcm = cachedPcm(p, e);
        if (!pcm) {
            for (int i = 0; i < s_wantedN; i++) if (s_wanted[i].pack == &p && s_wanted[i].entry == e) return;
            if (s_wantedN < 16) s_wanted[s_wantedN++] = { &p, e, cat, volume, pitch, loop };
            SignalSema(s_wakeReader);
            return;
        }
        v.frames = pcm;
        v.count = p.index[e].frames;
        v.pos = 0;
        v.step = (unsigned long long)((float)p.rate / RATE * pitch * 65536.0f);
        v.vol = (int)(volume * 256.0f);
        v.cat = cat;
        v.entry = &p == &s_sfx ? e : -1;
        v.pack = &p;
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
}

void soundInit(void) {
    srand((unsigned)time(0) * 2654435761u);
    for (float& v : s_catVol) v = 1.0f;
    if (!load("data/sound/sounds.bin", PACK_MAGIC, s_sfx)) { printf("[PS2S] no sounds.bin -- silent\n"); return; }
    load("data/sound/caves.bin", PACK_MAGIC, s_cave);
    for (const char* rel : { "data/sound/music.bin", "data/sound/music_nether.bin", "data/sound/music_end.bin" }) {
        Pack one;
        if (!load(rel, MUSIC_MAGIC, one)) continue;
        for (Entry e : one.index) {
            e.offset += one.pcmBase;
            s_music.push_back(e);
            s_musFileOf.push_back((int)s_musFiles.size());
        }
        s_musFiles.push_back(one.path);
    }
    s_heard.assign(s_music.size(), false);
    load("data/sound/cds.bin", MUSIC_MAGIC, s_cds);

    extern bool g_ps2OwnIop;
    if (!g_ps2OwnIop) sbv_patch_enable_lmb();
    int ret = 0;
    if (SifExecModuleBuffer(libsd_irx, size_libsd_irx, 0, 0, &ret) < 0 ||
        SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, 0, &ret) < 0 || audsrv_init() != 0) {
        printf("[PS2S] audsrv failed to start -- silent\n");
        return;
    }
    audsrv_fmt_t fmt = { RATE, 16, 2 };
    if (audsrv_set_format(&fmt) != 0) { printf("[PS2S] audsrv_set_format failed -- silent\n"); return; }
    audsrv_set_volume(MAX_VOLUME);

    ee_sema_t sema = {};
    sema.init_count = 1; sema.max_count = 1;
    s_lock = CreateSema(&sema);
    static unsigned char stack[0x8000] __attribute__((aligned(16)));
    ee_thread_t td = {};
    td.func = (void*)mixerThread;
    td.stack = stack;
    td.stack_size = sizeof stack;
    td.gp_reg = &_gp;
    td.initial_priority = 0x18;
    s_io = CreateSema(&sema);
    sema.init_count = 0;
    s_wakeReader = CreateSema(&sema);
    static unsigned char readerStack[0x4000] __attribute__((aligned(16)));
    ee_thread_t rd = td;
    rd.func = (void*)readerThread;
    rd.stack = readerStack;
    rd.stack_size = sizeof readerStack;
    rd.initial_priority = 0x19;
    s_run = true;
    s_alive = 2;
    s_diagT0 = sysTimeUs64();
    s_thread = CreateThread(&td);
    const int reader = CreateThread(&rd);
    if (s_lock < 0 || s_io < 0 || s_wakeReader < 0 || s_thread < 0 || reader < 0 ||
        StartThread(reader, 0) < 0 || StartThread(s_thread, 0) < 0) {
        s_run = false;
        printf("[PS2S] mixer thread failed -- silent\n");
        return;
    }
    s_ok = true;
    printf("[PS2S] sound up: %d sfx, %d cave, %d music tracks, %d discs\n",
           (int)s_sfx.index.size(), (int)s_cave.index.size(), (int)s_music.size(), (int)s_cds.index.size());
}

void soundShutdown(void) {
    if (!s_ok) return;
    s_run = false;
    SignalSema(s_wakeReader);

    for (int i = 0; s_alive > 0 && i < 200; i++) DelayThread(10 * 1000);
    audsrv_stop_audio();
    musicClose();
    for (Voice& v : s_voices) v.playing = false;
    s_ok = false;
}

void soundPlay(const char* name, float volume, float pitch, int catOverride) {
    if (!s_ok || !name || !name[0] || s_master <= 0.0f || volume <= 0.0f) return;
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
        startVoice(s_cave, rand() % (int)s_cave.index.size(), cat, volume, pitch);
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
        if (spread && (v.pos >> 16) < v.count / MAX_SAME) return;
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
    v->step = (unsigned long long)((float)s_sfx.rate / RATE * pitch * 65536.0f);
    v->vol = (int)(volume * 256.0f);
}

void uiSound(int sfx) {
    static const char* const kNames[] = { "ui.press", "ui.back", "ui.focus", "ui.scroll", "ui.craft", "ui.craftfail" };
    if (sfx < 0 || sfx >= (int)(sizeof kNames / sizeof *kNames)) return;
    float pitch = 1.0f;
    if (sfx == UI_SFX_FOCUS) pitch = 0.943874f + (1.059463f - 0.943874f) * ((float)rand() / (float)RAND_MAX);
    soundPlay(kNames[sfx], 1.0f, pitch);
}

void soundStopAll(void) { Lock lock; s_wantedN = 0; for (Voice& v : s_voices) v.playing = false; }
void soundStopWorld(void) {
    Lock lock;
    int n = 0;
    for (int i = 0; i < s_wantedN; i++) if (s_wanted[i].cat == SND_CAT_UI) s_wanted[n++] = s_wanted[i];
    s_wantedN = n;
    for (Voice& v : s_voices) if (v.cat != SND_CAT_UI) v.playing = false;
}
void soundSetVolume(float v) { s_master = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
void soundSetCategoryVolume(int cat, float v) {
    if (cat < 0 || cat >= SND_CAT_COUNT) return;
    s_catVol[cat] = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    if (cat == SND_CAT_MUSIC && s_catVol[cat] <= 0.0f) musicClose();
}

void soundMusicUpdate(void) {
    if (!s_ok || (s_music.empty() && s_cdPending < 0) || s_catVol[SND_CAT_MUSIC] <= 0.0f) return;
    if (s_musPlaying && s_cdPlaying < 0 && s_musLast >= 0 && trackDomain(s_musLast) != wantedDomain()) {
        musicClose();
        s_musNextAt = 0;
        return;
    }
    if (s_musPlaying) return;
    if (s_musOpen) {
        musicClose();
        s_cdPlaying = -1;
        armGap();
        return;
    }
    if (s_musNextAt && (int)(nowMs() - s_musNextAt) < 0) return;
    s_musNextAt = 0;
    musicStart();
}

void soundMusicStop(void) {
    musicClose();
    s_cdPending = s_cdPlaying = -1;
    armGap();
}

void soundPowerResume(void) {}

void soundPlayRecord(int disc, float x, float y, float z) {
    if (disc < 0 && s_cdPending < 0 && s_cdPlaying < 0 && s_musPlaying) return;
    musicClose();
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
    return s_musLast >= 0 && s_musLast < (int)s_music.size() ? s_music[s_musLast].name : 0;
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
