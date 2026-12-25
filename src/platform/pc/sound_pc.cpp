
#include "platform/audio/sound.h"
#include "platform/path.h"
#include "world/level/dimension.h"
#include <SDL2/SDL.h>
#include <mpg123.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

unsigned int g_musCutShort, g_musCutLeftMs, g_musLoopStops;
extern bool g_worldBuilt;

namespace {
const int RATE = 44100, MAX_VOICES = 16, MAX_SAME = 3 , MAX_HITS = 8 ;
const unsigned int PACK_MAGIC = 0x4753434DU, MUSIC_MAGIC = 0x34554D4DU;

struct Entry { char name[24]; unsigned int offset, frames; };
struct Pack {
    std::vector<Entry> index;
    std::vector<signed char> pcm;
    unsigned int rate = 0, pcmBase = 0;
    char path[320] = "";
};
Pack s_sfx, s_cave, s_music, s_cds;

std::vector<std::string> s_musFiles;
std::vector<int> s_musFileOf;

struct Voice {
    const signed char* frames;
    unsigned int count;
    double pos, step;
    float vol;
    int cat, entry;
    bool playing, loop;
};
Voice s_voices[MAX_VOICES];
SDL_AudioDeviceID s_dev = 0;
float s_master = 1.0f, s_catVol[SND_CAT_COUNT];

mpg123_handle* s_mh = 0;
std::vector<unsigned char> s_musBytes;
bool s_musPlaying = false, s_musOpen = false;
std::vector<bool> s_heard;
int s_musLast = -1, s_cdPlaying = -1, s_cdPending = -1;
float s_cdGain = 1.0f, s_cdX, s_cdY, s_cdZ;
unsigned int s_musNextAt = 0;

SDL_Thread* s_musThread = 0;
SDL_atomic_t s_musRun;
int musicThread(void*) {
    while (SDL_AtomicGet(&s_musRun)) { soundMusicUpdate(); SDL_Delay(250); }
    return 0;
}

bool readHeader(const char* path, unsigned int magic, Pack& p, bool loadPcm) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    unsigned int h[4];
    bool ok = fread(h, sizeof h, 1, f) == 1 && h[0] == magic && h[1] && h[3];
    if (ok) {
        p.index.resize(h[1]);
        ok = fread(p.index.data(), sizeof(Entry), h[1], f) == h[1];
    }
    if (ok && loadPcm) {
        p.pcm.resize(h[2]);
        ok = fread(p.pcm.data(), 1, h[2], f) == h[2];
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

void mixCallback(void*, Uint8* stream, int len) {
    short* out = (short*)stream;
    const int n = len / 4;
    static std::vector<float> mix;
    static std::vector<short> mus;
    mix.assign(n, 0.0f);
    for (Voice& v : s_voices) {
        if (!v.playing) continue;
        for (int i = 0; i < n; i++) {
            const unsigned int f = (unsigned int)v.pos;
            if (f >= v.count) { if (v.loop) { v.pos -= v.count; i--; continue; } v.playing = false; break; }
            const float a = v.frames[f], b = f + 1 < v.count ? v.frames[f + 1] : a;
            mix[i] += (a + (b - a) * (float)(v.pos - f)) * 256.0f * v.vol;
            v.pos += v.step;
        }
    }
    if (s_musPlaying && s_mh) {
        mus.resize((size_t)n * 2);
        size_t have = 0;
        int r = MPG123_OK;
        while (have < mus.size() * sizeof(short) && (r == MPG123_OK || r == MPG123_NEW_FORMAT)) {
            size_t done = 0;
            r = mpg123_read(s_mh, (unsigned char*)mus.data() + have, mus.size() * sizeof(short) - have, &done);
            have += done;
        }
        const float vol = s_catVol[SND_CAT_MUSIC] * (s_cdPlaying >= 0 ? s_cdGain : 1.0f);
        const int got = (int)(have / 4);
        for (int i = 0; i < got; i++) mix[i] += 0.5f * (mus[2 * i] + mus[2 * i + 1]) * vol;
        if (got < n) s_musPlaying = false;
    }
    for (int i = 0; i < n; i++) {
        float s = mix[i] * s_master;
        if (s > 32767.0f) s = 32767.0f;
        if (s < -32768.0f) s = -32768.0f;
        out[2 * i] = out[2 * i + 1] = (short)s;
    }
}

struct Lock {
    Lock() { if (s_dev) SDL_LockAudioDevice(s_dev); }
    ~Lock() { if (s_dev) SDL_UnlockAudioDevice(s_dev); }
};

void startVoice(const Pack& p, int e, int cat, float volume, float pitch, bool loop = false) {
    for (Voice& v : s_voices) {
        if (v.playing) continue;
        v.frames = p.pcm.data() + p.index[e].offset;
        v.count = p.index[e].frames;
        v.pos = 0;
        v.step = (double)p.rate / RATE * pitch;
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
    if (s_mh) { mpg123_close(s_mh); }
    s_musBytes.clear();
}

void armGap() {
    if (!g_worldBuilt) { s_musNextAt = 0; return; }
    s_musNextAt = SDL_GetTicks() + (unsigned int)(rand() % (20 * 60 * 3)) * 50u;
    if (!s_musNextAt) s_musNextAt = 1;
}

void musicStart() {
    const int disc = s_cdPending;
    const Pack& p = disc >= 0 ? s_cds : s_music;
    if (disc >= (int)p.index.size() || (disc < 0 && p.index.empty())) { s_cdPending = -1; return; }
    const int idx = disc >= 0 ? disc : pickTrack();
    const Entry& e = p.index[idx];
    std::vector<unsigned char> bytes(e.frames);
    FILE* f = fopen(disc >= 0 ? p.path : s_musFiles[s_musFileOf[idx]].c_str(), "rb");
    const bool ok = f && fseek(f, (long)(p.pcmBase + e.offset), SEEK_SET) == 0 &&
                    fread(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f) fclose(f);
    if (!ok || !s_mh) { armGap(); return; }
    Lock lock;
    s_musBytes.swap(bytes);
    if (mpg123_open_feed(s_mh) != MPG123_OK ||
        mpg123_feed(s_mh, s_musBytes.data(), s_musBytes.size()) != MPG123_OK) { musicClose(); armGap(); return; }
    s_cdPlaying = disc;
    s_cdPending = -1;
    s_musOpen = s_musPlaying = true;
}
}

void soundInit(void) {
    srand((unsigned)time(0) * 2654435761u);
    for (float& v : s_catVol) v = 1.0f;
    if (!load("data/sound/sounds.bin", PACK_MAGIC, s_sfx, true)) {
        fprintf(stderr, "sound: no data/sound/sounds.bin -- silent\n");
        return;
    }
    load("data/sound/caves.bin", PACK_MAGIC, s_cave, true);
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
        mpg123_param(s_mh, MPG123_FLAGS, MPG123_FORCE_STEREO | MPG123_QUIET, 0);
        mpg123_format_none(s_mh);
        mpg123_format(s_mh, RATE, MPG123_STEREO, MPG123_ENC_SIGNED_16);
    }

    SDL_InitSubSystem(SDL_INIT_AUDIO);
    SDL_AudioSpec want = {}, have;
    want.freq = RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = mixCallback;
    s_dev = SDL_OpenAudioDevice(0, 0, &want, &have, 0);
    if (!s_dev) { fprintf(stderr, "sound: SDL audio: %s\n", SDL_GetError()); return; }
    SDL_PauseAudioDevice(s_dev, 0);
    SDL_AtomicSet(&s_musRun, 1);
    s_musThread = SDL_CreateThread(musicThread, "music", 0);
}

void soundShutdown(void) {
    if (s_musThread) { SDL_AtomicSet(&s_musRun, 0); SDL_WaitThread(s_musThread, 0); s_musThread = 0; }
    if (s_dev) { SDL_CloseAudioDevice(s_dev); s_dev = 0; }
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
    v->step = (double)s_sfx.rate / RATE * pitch;
    v->vol = volume;
}

void uiSound(int sfx) {
    static const char* const kNames[] = { "ui.press", "ui.back", "ui.focus", "ui.scroll", "ui.craft", "ui.craftfail" };
#if defined(PLATFORM_ANDROID)
    extern bool androidMenuJump();
    if (androidMenuJump()) return;
#endif
    if (sfx < 0 || sfx >= (int)(sizeof kNames / sizeof *kNames)) return;
    float pitch = 1.0f;
    if (sfx == UI_SFX_FOCUS) pitch = 0.943874f + (1.059463f - 0.943874f) * ((float)rand() / (float)RAND_MAX);
    soundPlay(kNames[sfx], 1.0f, pitch);
}

void soundStopAll(void) { Lock lock; for (Voice& v : s_voices) v.playing = false; }
void soundStopWorld(void) { Lock lock; for (Voice& v : s_voices) if (v.cat != SND_CAT_UI) v.playing = false; }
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
    if (s_musNextAt && (int)(SDL_GetTicks() - s_musNextAt) < 0) return;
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
