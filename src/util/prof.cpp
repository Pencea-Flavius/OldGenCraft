#if defined(PLATFORM_3DS)
extern "C" unsigned long ndspGetDroppedFrames(void);
#endif
#include "platform/sys.h"
#include "util/sleep_trace.h"
#include "util/prof.h"
#if PROF
#if defined(PLATFORM_3DS)
char g_profText[CTR_PROF_LINES][64];
extern volatile unsigned int g_profMeshUs, g_profMeshN;
extern unsigned int g_profMissing;
extern int g_profWaiting;
extern int g_ctrCore[2];
int g_ctrCpuLimit = 0;
#endif

#include <stdio.h>
#include <malloc.h>
#include <unistd.h>
extern int g_lowMemPsp;
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
extern World g_world;

static void writeMemLine(FILE* fp) {
    enum { PIECE = 64 * 1024, MAXB = 256 };
    static void* blk[MAXB];
    struct mallinfo before = mallinfo();
    int nb = 0;
    while (nb < MAXB && (blk[nb] = malloc(PIECE)) != 0) nb++;

    const unsigned int brk = (unsigned int)sbrk(0);
    unsigned int bigAt = 0, bigOk = 0;
    if (unsigned char* p8 = (unsigned char*)malloc(8u << 20)) {
        bigAt = (unsigned int)p8;
        p8[0] = 0x5A; p8[(8u << 20) - 1] = 0xA5;
        bigOk = (p8[0] == 0x5A && p8[(8u << 20) - 1] == 0xA5);
        free(p8);
    }
    static void* sm[256];
    int ns = 0;
    while (ns < 256 && (sm[ns] = malloc(4096)) != 0) ns++;
    for (int i = 0; i < ns; i++) free(sm[i]);
    for (int i = 0; i < nb; i++) free(blk[i]);
    fprintf(fp, "   heap: arena %uKB (taken from sbrk) free-in-arena %uKB in %d chunks, top %uKB | with 64KB pieces held: 4KB x%d%s, 8MB at %08X (brk %08X, a 64KB piece at %08X) readback %s | kernel free %uKB (max %uKB)\n",
            (unsigned int)before.arena / 1024u, (unsigned int)before.fordblks / 1024u, before.ordblks,
            (unsigned int)before.keepcost / 1024u, ns, ns == 256 ? "+" : "",
            bigAt, brk, nb ? (unsigned int)blk[0] : 0u, bigAt ? (bigOk ? "ok" : "BAD") : "-",
            (unsigned int)sysFreeMem() / 1024u, (unsigned int)sysMaxFreeMem() / 1024u);
    unsigned long long meshVerts[4] = { 0, 0, 0, 0 };
    unsigned int held = 0;
    for (int i = 0; i < g_world.slotN * g_world.slotN; i++) {
        const ChunkMesh* c = &g_world.chunks[i];
        for (int si = 0; si < N_SECTIONS; si++) {
            held += chunkSectionBytes(&c->sec[si]);
            meshVerts[0] += c->sec[si].vertexCount; meshVerts[1] += c->sec[si].waterCount;
            meshVerts[2] += c->sec[si].leavesCount; meshVerts[3] += c->sec[si].noMipCount;
        }
    }
    struct mallinfo mi = mallinfo();
    const unsigned int vb = sizeof(DrawVertex);
    for (int L = 0; L < 4; L++) meshVerts[L] = meshVerts[L] / 6 * 4;
    fprintf(fp, "   mem: used %uKB mallocable %s%uKB | world %uKB | meshes held %uKB, drawn %uKB (opaque %u water %u leaves %u cutout %u KB)\n",
            (unsigned int)mi.uordblks / 1024u, nb == MAXB ? ">=" : "", (unsigned int)nb * 64u,
            worldMemBytes(&g_world) / 1024u, held / 1024u,
            (unsigned int)((meshVerts[0] + meshVerts[1] + meshVerts[2] + meshVerts[3]) * vb / 1024u),
            (unsigned int)(meshVerts[0] * vb / 1024u), (unsigned int)(meshVerts[1] * vb / 1024u),
            (unsigned int)(meshVerts[2] * vb / 1024u), (unsigned int)(meshVerts[3] * vb / 1024u));
}
#include "platform/path.h"

extern bool g_worldBuilt;

extern unsigned int g_meshFallbacks;
extern unsigned int g_meshFallbackLayer[4];

static FILE* s_fp = 0;

static void profSync(FILE** fp, const char* name) {
#if defined(PLATFORM_PS2)
    if (!*fp) return;
    fclose(*fp);
    *fp = fopen(savePath(name), "r+");
    if (*fp) fseek(*fp, 0, SEEK_END);
#else
    (void)fp; (void)name;
#endif
}
int g_profLines = -1;

static unsigned int s_cnt[PROFC_N];
static unsigned int s_t0[PROF_N];
static unsigned char s_open[PROF_N];
static unsigned int s_acc[PROF_N];
static unsigned int s_frames;
static unsigned int s_flushT0;
static unsigned int s_lastFrame;
static unsigned int s_maxFrame;

static unsigned int s_maxList;

static unsigned int s_minList;

static const unsigned int SPIKE_US = 20000;
enum { MAX_SPIKES = 40 };
static unsigned int s_fr[PROF_N], s_frCnt[PROFC_N];
struct Spike { unsigned int t, dt; unsigned int us[PROF_N]; unsigned int cnt[PROFC_N]; };
static Spike s_spikes[MAX_SPIKES];
static int s_nSpikes, s_lostSpikes;
static unsigned int s_worldT0;
static FILE* s_spikeFp = 0;
volatile unsigned int g_profWorkerUs = 0, g_profWorkerChunks = 0;

static unsigned int s_entUs[128], s_entN[128], s_pathUs, s_pathN;
unsigned int profNow(void) { return sysTimeUs(); }
void profEntityAdd(int typeId, unsigned int us) {
    const int i = typeId & 127;
    s_entUs[i] += us; s_entN[i]++;
}
void profPathAdd(unsigned int us) { s_pathUs += us; s_pathN++; }
static unsigned int s_mobUs[PMOB_N];
void profMobPart(int part, unsigned int us) { s_mobUs[part] += us; }
static unsigned long long s_erUs[128];
static unsigned int s_erN[128];
static unsigned long long s_mrUs[PMR_N];
void profRenderPart(int part, unsigned int us) { s_mrUs[part] += us; }
static unsigned long long s_msUs[PMS_N];
void profMeshPart(int part, unsigned int us) { s_msUs[part] += us; }
void profEntityRenderAdd(int typeId, unsigned int us) { const int i = typeId & 127; s_erUs[i] += us; s_erN[i]++; }

static const char* const kProfNames[PROF_N] = {
    "tick", "t.player", "t.world", "t.rand", "t.pend", "t.ent", "t.te", "t.part",
    "world", "stream", "s.gen", "s.decor", "s.light", "s.disk", "s.evict", "s.misc",
    "light", "rebuild", "cull", "r.scan", "r.build", "m.emit", "m.gather", "m.pack", "m.alloc", "m.conv",
    "sky", "entity", "water", "part", "rain", "rain.build", "hud", "gesync", "vblank",
    "dec.start", "dec.lakes", "dec.ores", "dec.ores2", "dec.ores3", "dec.soil", "dec.trees", "dec.plants1", "dec.plants2", "dec.liquids",
    "misc.afterlight", "misc.ticks", "light.neighbours",
    "load.gen", "load.light", "save", "load.disk", "load.mesh",
    "x.hints", "x.input", "x.tips", "x.vill", "x.cave", "x.ach", "x.emob", "x.etile", "x.sign", "x.chest",
    "x.ebody", "x.outline", "x.hand", "x.hotbar", "x.over", "x.popup", "x.toast", "x.text",
    "x.update", "x.start", "x.render", "x.pre", "x.anim", "x.cloud", "x.fire",
    "x.spring", "x.extra", "x.topen", "x.tread", "x.twrite", "x.tent", "x.tact", "x.nearp", "x.daycol",
    "x.hdoll", "x.hbar", "x.hrows", "x.hchat",
    "x.dpose", "x.dbody", "x.darmor", "x.dcape", "x.dhead", "x.dheld",
    "x.elight",
};
static_assert(sizeof(kProfNames) / sizeof(kProfNames[0]) == PROF_N, "a PROF_ slot without a name");
static const char* const kCntNames[PROFC_N] = {
    "particles", "sections", "pendlist", "streamin", "drawlive", "packverts", "marked", "meshevict", "raincols", "raindrops",
    "mblocks", "mcube", "mfaces", "entlist", "entdrawn", "telist", "tedrawn", "signs",
    "lightq", "lheld",
};
static_assert(sizeof(kCntNames) / sizeof(kCntNames[0]) == PROFC_N, "a PROFC_ count without a name");

void profAdd(int slot, int n) { s_cnt[slot] += (unsigned int)n; s_frCnt[slot] += (unsigned int)n; }

static void writeSlots(FILE* fp, const unsigned int* us, unsigned int minUs) {
    for (int i = 0; i < PROF_N; i++)
        if (us[i] >= minUs && i != PROF_VBLANK) fprintf(fp, " %s=%u", kProfNames[i], us[i]);
}

void profLoadMark(const char* stage) {
    static unsigned int t0 = 0;
    static FILE* fp = 0;
    unsigned int now = sysTimeUs();
    if (!fp) fp = fopen(savePath("prof_load.txt"), "w");
    if (fp) {

        enum { PROBE = 64 * 1024, MAXB = 512 };
        static void* blk[MAXB];
        int nb = 0;
        while (nb < MAXB && (blk[nb] = malloc(PROBE)) != 0) nb++;
        for (int i = 0; i < nb; i++) free(blk[i]);
        struct mallinfo mi = mallinfo();
        fprintf(fp, "%s: %u ms | mallocable %s%uKB, heap used %uKB, lowmem %d |",
                stage ? stage : "start", stage ? (now - t0) / 1000u : 0u,
                nb == MAXB ? ">=" : "", (unsigned int)nb * 64u,
                (unsigned int)mi.uordblks / 1024u, g_lowMemPsp);
        if (stage) {
            unsigned int ms[PROF_N];
            for (int i = 0; i < PROF_N; i++) ms[i] = s_acc[i] / 1000u;
            writeSlots(fp, ms, 1);
            fprintf(fp, " (ms)");
        }
        fprintf(fp, "\n");
        fflush(fp);
        profSync(&fp, "prof_load.txt");
    }
    for (int i = 0; i < PROF_N; i++) s_acc[i] = 0;
    t0 = sysTimeUs();
}

void profListBytes(unsigned bytes) {
    if (bytes > s_maxList) s_maxList = bytes;
    if (!s_minList || bytes < s_minList) s_minList = bytes;
}

void profBegin(int slot) {
    if (sleepTraceWindow()) sleepTrace("%s", kProfNames[slot]);

    s_t0[slot] = sysTimeUs();
    s_open[slot] = 1;
}

void profEnd(int slot) {

    if (!s_open[slot]) return;
    unsigned int d = sysTimeUs() - s_t0[slot];
    s_acc[slot] += d;
    s_fr[slot] += d;
    s_open[slot] = 0;
}

void profFrameEnd(void) {
    unsigned int now = sysTimeUs();
    if (!g_worldBuilt) {
        s_flushT0 = 0;
        for (int i = 0; i < PROF_N; i++) s_fr[i] = 0;
        for (int i = 0; i < PROFC_N; i++) s_frCnt[i] = 0;
        return;
    }
    if (!s_flushT0) {
        s_flushT0 = now; s_lastFrame = now; s_frames = 0; s_maxFrame = 0; s_maxList = 0; s_minList = 0;
        s_worldT0 = now; s_nSpikes = 0; s_lostSpikes = 0;
        g_profWorkerUs = 0; g_profWorkerChunks = 0;
        for (int i = 0; i < PROF_N; i++) s_acc[i] = s_fr[i] = 0;
        for (int i = 0; i < PROFC_N; i++) s_frCnt[i] = 0;
        return;
    }
    unsigned int dt = now - s_lastFrame;
    s_lastFrame = now;
    if (dt > s_maxFrame) s_maxFrame = dt;
    ++s_frames;
    if (dt > SPIKE_US) {
        if (s_nSpikes < MAX_SPIKES) {
            Spike& sp = s_spikes[s_nSpikes++];
            sp.t = now - s_worldT0; sp.dt = dt;
            for (int i = 0; i < PROF_N; i++) sp.us[i] = s_fr[i];
            for (int i = 0; i < PROFC_N; i++) sp.cnt[i] = s_frCnt[i];
        } else s_lostSpikes++;
    }
    for (int i = 0; i < PROF_N; i++) s_fr[i] = 0;
    for (int i = 0; i < PROFC_N; i++) s_frCnt[i] = 0;

    unsigned int elapsed = now - s_flushT0;
    if (elapsed < 1000000u) return;

    float f = (float)s_frames;
    unsigned int avg[PROF_N];
    for (int i = 0; i < PROF_N; i++) avg[i] = (unsigned int)(s_acc[i] / f);
    unsigned int frame = (unsigned int)(elapsed / f);
    int accounted = (int)(avg[PROF_TICK] + avg[PROF_WORLD] + avg[PROF_SKY] +
                          avg[PROF_ENTITY] + avg[PROF_WATER] + avg[PROF_PART] + avg[PROF_RAIN] +
                          avg[PROF_HUD] + avg[PROF_GESYNC] + avg[PROF_VBLANK]);

    if (!s_fp) {
        s_fp = fopen(savePath("prof.txt"), "w");

        if (!s_fp) s_fp = fopen("ms0:/prof.txt", "w");
        if (s_fp) g_profLines = 0;
    }
    FILE* fp = s_fp;
    if (fp) {
        ++g_profLines;
        fprintf(fp, "fps %.1f frame %u max %u list %u lmin %u | tick %u (plr %u wtick %u [rand %u pend %u] ent %u te %u part %u) "
                    "world %u (stream %u [gen %u dec %u lit %u disk %u evict %u misc %u] light %u rebuild %u [scan %u build %u (emit %u [gather %u] pack %u [alloc %u conv %u])] cull %u) "
                    "sky %u ent %u water %u part %u rain %u [build %u] hud %u gesync %u vblank %u | other %d "
                    "| n(part %.0f sect %.1f pend %.0f strm %.2f live %.2f fb %u vert %.0f mark %.1f rcol %.0f rdrop %.1f mblk %.0f mcube %.0f mface %.0f)\n",
                f * 1000000.0f / (float)elapsed, frame, s_maxFrame, s_maxList, s_minList,
                avg[PROF_TICK], avg[PROF_TPLAYER], avg[PROF_TWORLD],
                avg[PROF_TRAND], avg[PROF_TPEND], avg[PROF_TENT],
                avg[PROF_TTE], avg[PROF_TPART],
                avg[PROF_WORLD], avg[PROF_STREAM], avg[PROF_SGEN], avg[PROF_SDECOR],
                avg[PROF_SLIGHT], avg[PROF_SDISK], avg[PROF_SEVICT], avg[PROF_SMISC],
                avg[PROF_LIGHT], avg[PROF_REBUILD],
                avg[PROF_RSCAN], avg[PROF_RBUILD], avg[PROF_MEMIT], avg[PROF_MGATHER], avg[PROF_MPACK],
                avg[PROF_MALLOC], avg[PROF_MCONV], avg[PROF_CULL],
                avg[PROF_SKY], avg[PROF_ENTITY], avg[PROF_WATER], avg[PROF_PART], avg[PROF_RAIN], avg[PROF_RAINBUILD],
                avg[PROF_HUD], avg[PROF_GESYNC], avg[PROF_VBLANK],
                (int)frame - accounted,
                s_cnt[PROFC_PARTICLES] / f, s_cnt[PROFC_SECTIONS] / f, s_cnt[PROFC_PENDLIST] / f,
                s_cnt[PROFC_STREAMIN] / f, s_cnt[PROFC_DRAWLIVE] / f, g_meshFallbacks,
                s_cnt[PROFC_PACKVERTS] / f, s_cnt[PROFC_MARKED] / f,
                s_cnt[PROFC_RAINCOLS] / f, s_cnt[PROFC_RAINDROPS] / f,
                s_cnt[PROFC_MBLOCKS] / f, s_cnt[PROFC_MCUBE] / f, s_cnt[PROFC_MFACES] / f);
#if defined(PLATFORM_3DS)
        {
            unsigned c[CTRS_N];
            for (int i = 0; i < CTRS_N; i++) { c[i] = (unsigned)(g_ctrStat[i] / f); g_ctrStat[i] = 0; }
            int n = 0;
            #define L(...) snprintf(g_profText[n++], sizeof g_profText[0], __VA_ARGS__)
            L("fps %.1f  max %u  GPU %u  end %u", f * 1000000.0f / (float)elapsed, s_maxFrame, c[CTRS_GPU_US], c[CTRS_END_US]);
            L("waits: gpu %u screen %u", avg[PROF_GESYNC], avg[PROF_VBLANK]);
            L("tick %u: pl %u rnd %u ent %u te %u part %u", avg[PROF_TICK], avg[PROF_TPLAYER], avg[PROF_TWORLD], avg[PROF_TENT], avg[PROF_TTE], avg[PROF_TPART]);
            L("world %u: str %u lit %u reb %u cull %u", avg[PROF_WORLD], avg[PROF_STREAM], avg[PROF_LIGHT], avg[PROF_REBUILD], avg[PROF_CULL]);
            L("sky %u cloud %u ent %u wat %u part %u anim %u", avg[PROF_SKY], avg[PROF_XCLOUD], avg[PROF_ENTITY], avg[PROF_WATER], avg[PROF_PART], avg[PROF_XANIM]);
            L("hud %u: hand %u tips %u over %u text %u", avg[PROF_HUD], avg[PROF_XHAND], avg[PROF_XTIPS], avg[PROF_XOVER], avg[PROF_XTEXT]);
            L("other %d  gen %u ms/s, %u chunks", (int)frame - accounted, (unsigned)((unsigned long long)g_profWorkerUs * 1000u / elapsed), g_profWorkerChunks);
            L("upd %u pre %u start %u bar %u toast %u fire %u", avg[PROF_XUPDATE], avg[PROF_XPRE], avg[PROF_XSTART], avg[PROF_XHOTBAR], avg[PROF_XTOAST], avg[PROF_XFIRE]);
            L("faces %u verts %u draws %u states %u", c[CTRS_FACES], c[CTRS_VERTS], c[CTRS_DRAWS], c[CTRS_STATES]);
            const float in = s_cnt[PROFC_STREAMIN], per = in > 0 ? 1.0f / (in * 1000.0f) : 0.0f;
            L("cores: gen %d mesh %d limit %d  %u missing, %.1f chunks/s, evict %u", g_ctrCore[0], g_ctrCore[1], g_ctrCpuLimit, g_profMissing, in * 1000000.0f / elapsed, avg[PROF_SEVICT]);
            L("chunk ms: gen %u decor %.0f light %.0f misc %.0f", g_profWorkerChunks ? g_profWorkerUs / g_profWorkerChunks / 1000 : 0,
              s_acc[PROF_SDECOR] * per, s_acc[PROF_SLIGHT] * per, s_acc[PROF_SMISC] * per);
            L("mesh %.1f/s, %u ms, %d waiting, held %.0f%%", g_profMeshN * 1000000.0f / elapsed, g_profMeshN ? g_profMeshUs / g_profMeshN / 1000 : 0,
              g_profWaiting, s_cnt[PROFC_LHELD] * 100.0f / f);
            g_profMeshUs = g_profMeshN = 0;
            { extern unsigned int g_profSndEmpty, g_profSndWorst;
              L("sound: dry %u, slowest music %u us, dsp late %lu", g_profSndEmpty, g_profSndWorst, ndspGetDroppedFrames()); g_profSndWorst = 0; }
            #undef L
            for (int i = 0; i < n; i++) fprintf(fp, "   3ds: %s\n", g_profText[i]);
        }
#endif

        fprintf(fp, "   + dec(start %u lakes %u ores %u+%u+%u soil %u trees %u pl1 %u pl2 %u liq %u) afterlight %u ticks %u relightN %u"
                    " | worker %u us/s over %u chunks | fb by layer %u/%u/%u/%u\n",
                avg[PROF_DP0], avg[PROF_DP0 + 1], avg[PROF_DP0 + 2], avg[PROF_DP0 + 3],
                avg[PROF_DP0 + 4], avg[PROF_DP0 + 5], avg[PROF_DP0 + 6], avg[PROF_DP0 + 7],
                avg[PROF_DP0 + 8], avg[PROF_DP0 + 9],
                avg[PROF_SAFTER], avg[PROF_STICKS], avg[PROF_SRELIGHT],
                (unsigned int)((unsigned long long)g_profWorkerUs * 1000000u / elapsed), g_profWorkerChunks,
                g_meshFallbackLayer[0], g_meshFallbackLayer[1], g_meshFallbackLayer[2], g_meshFallbackLayer[3]);

        {
            fprintf(fp, "   + ent:");
            bool used[128] = { false };
            for (int k = 0; k < 8; k++) {
                int best = -1;
                for (int i = 0; i < 128; i++)
                    if (!used[i] && s_entN[i] && (best < 0 || s_entUs[i] > s_entUs[best])) best = i;
                if (best < 0) break;
                used[best] = true;
                fprintf(fp, " %d=%u(%.1f)", best, (unsigned int)(s_entUs[best] / f), s_entN[best] / f);
            }
            fprintf(fp, " | path %u us/frame over %.2f searches/frame\n",
                    (unsigned int)(s_pathUs / f), s_pathN / f);

            fprintf(fp, "   + mob: base %u ai %u [goals %u nav %u] travel %u push %u\n",
                    (unsigned int)(s_mobUs[PMOB_BASE] / f), (unsigned int)(s_mobUs[PMOB_AI] / f),
                    (unsigned int)(s_mobUs[PMOB_GOALS] / f), (unsigned int)(s_mobUs[PMOB_NAV] / f),
                    (unsigned int)(s_mobUs[PMOB_TRAVEL] / f), (unsigned int)(s_mobUs[PMOB_PUSH] / f));
        }

        fprintf(fp, "   + more: hints %u input %u tips %u | vill %u cave %u ach %u | emob %u etile %u [sign %u chest %u] ebody %u outline %u hand %u"
                    " | hotbar %u over %u popup %u toast %u text %u | update %u start %u render %u [pre %u (nearp %u daycol %u) anim %u cloud %u fire %u] | n(ent %.0f/%.1f te %.0f/%.1f signs %.1f)\n",
                avg[PROF_XHINTS], avg[PROF_XINPUT], avg[PROF_XTIPS], avg[PROF_XVILL], avg[PROF_XCAVE], avg[PROF_XACH],
                avg[PROF_XEMOB], avg[PROF_XETILE], avg[PROF_XSIGN], avg[PROF_XCHEST], avg[PROF_XEBODY],
                avg[PROF_XOUTLINE], avg[PROF_XHAND], avg[PROF_XHOTBAR], avg[PROF_XOVER], avg[PROF_XPOPUP],
                avg[PROF_XTOAST], avg[PROF_XTEXT], avg[PROF_XUPDATE], avg[PROF_XSTART], avg[PROF_XRENDER],
                avg[PROF_XPRE], avg[PROF_XNEARP], avg[PROF_XDAYCOL], avg[PROF_XANIM], avg[PROF_XCLOUD], avg[PROF_XFIRE],
                s_cnt[PROFC_ENTLIST] / f, s_cnt[PROFC_ENTDRAWN] / f, s_cnt[PROFC_TELIST] / f,
                s_cnt[PROFC_TEDRAWN] / f, s_cnt[PROFC_SIGNS] / f);
        fprintf(fp, "   + hud: doll %u bar %u rows %u chat %u\n",
                avg[PROF_XHDOLL], avg[PROF_XHBAR], avg[PROF_XHROWS], avg[PROF_XHCHAT]);
        fprintf(fp, "   + model: pose %u body %u armor %u cape %u head %u held %u\n",
                avg[PROF_XDPOSE], avg[PROF_XDBODY], avg[PROF_XDARMOR], avg[PROF_XDCAPE],
                avg[PROF_XDHEAD], avg[PROF_XDHELD]);
        fprintf(fp, "   + tut: spring %u extra %u | apply: open %u read %u write %u ent %u act %u\n",
                avg[PROF_XSPRING], avg[PROF_XEXTRA], avg[PROF_XTOPEN], avg[PROF_XTREAD],
                avg[PROF_XTWRITE], avg[PROF_XTENT], avg[PROF_XTACT]);

        {
            fprintf(fp, "   + erender:");
            bool used[128] = { false };
            for (int k = 0; k < 8; k++) {
                int best = -1;
                for (int i = 0; i < 128; i++)
                    if (!used[i] && s_erN[i] && (best < 0 || s_erUs[i] > s_erUs[best])) best = i;
                if (best < 0) break;
                used[best] = true;
                fprintf(fp, " %d=%u(%.1f)", best, (unsigned int)(s_erUs[best] / f), s_erN[best] / f);
            }
            fprintf(fp, "\n");
        }

        fprintf(fp, "   + mrender: render %u [mobparts %u (light %u setup %u parts %u held %u tail %u)] shadow %u | litbox near %u lit %u draw %u\n",
                (unsigned int)(s_mrUs[PMR_RENDER] / f), (unsigned int)(s_mrUs[PMR_MOBPARTS] / f),
                (unsigned int)(s_mrUs[PMR_LIGHT] / f), (unsigned int)(s_mrUs[PMR_SETUP] / f),
                (unsigned int)(s_mrUs[PMR_PARTS] / f), (unsigned int)(s_mrUs[PMR_HELD] / f),
                (unsigned int)(s_mrUs[PMR_TAIL] / f), (unsigned int)(s_mrUs[PMR_SHADOW] / f),
                (unsigned int)(s_mrUs[PMR_PNEAR] / f), (unsigned int)(s_mrUs[PMR_PLIT] / f), (unsigned int)(s_mrUs[PMR_PDRAW] / f));
        fprintf(fp, "   + mesh: shape %u cube %u [tex %u light %u vtx %u] tail %u\n",
                (unsigned int)(s_msUs[PMS_SHAPE] / f), (unsigned int)(s_msUs[PMS_CUBE] / f),
                (unsigned int)(s_msUs[PMS_TEX] / f), (unsigned int)(s_msUs[PMS_LIGHT] / f),
                (unsigned int)(s_msUs[PMS_VTX] / f), (unsigned int)(s_msUs[PMS_TAIL] / f));
#if !defined(PLATFORM_3DS)
        writeMemLine(fp);
#endif
        fflush(fp);
    }
    g_profWorkerUs = 0; g_profWorkerChunks = 0;
    memset(s_entUs, 0, sizeof(s_entUs)); memset(s_entN, 0, sizeof(s_entN));
    s_pathUs = 0; s_pathN = 0;
    memset(s_mobUs, 0, sizeof(s_mobUs));
    memset(s_erUs, 0, sizeof(s_erUs)); memset(s_erN, 0, sizeof(s_erN));
    memset(s_mrUs, 0, sizeof(s_mrUs));
    memset(s_msUs, 0, sizeof(s_msUs));

    if (s_nSpikes || s_lostSpikes) {
        if (!s_spikeFp) s_spikeFp = fopen(savePath("prof_spikes.txt"), "w");
        if (s_spikeFp) {
            for (int k = 0; k < s_nSpikes; k++) {
                const Spike& sp = s_spikes[k];
                fprintf(s_spikeFp, "t=%u.%03u frame=%uus |", sp.t / 1000000u, (sp.t / 1000u) % 1000u, sp.dt);
                writeSlots(s_spikeFp, sp.us, 300);
                fprintf(s_spikeFp, " |");
                for (int i = 0; i < PROFC_N; i++)
                    if (sp.cnt[i]) fprintf(s_spikeFp, " %s=%u", kCntNames[i], sp.cnt[i]);
                fprintf(s_spikeFp, "\n");
            }
            if (s_lostSpikes) fprintf(s_spikeFp, "  (+%d more slow frames this second)\n", s_lostSpikes);
            fflush(s_spikeFp);
        }
        s_nSpikes = 0; s_lostSpikes = 0;
    }
    if (g_profLines % 10 == 9) { profSync(&s_fp, "prof.txt"); profSync(&s_spikeFp, "prof_spikes.txt"); }

    for (int i = 0; i < PROF_N; i++) s_acc[i] = 0;
    for (int i = 0; i < PROFC_N; i++) s_cnt[i] = 0;
    s_frames = 0;
    s_maxFrame = 0;
    s_maxList = 0;
    s_minList = 0;

    s_flushT0 = sysTimeUs();
    s_lastFrame = s_flushT0;
}

#endif
