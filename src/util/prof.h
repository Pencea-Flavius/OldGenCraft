#pragma once

#ifndef PROF
#define PROF 0
#endif

enum {
    PROF_TICK,
    PROF_TPLAYER,
    PROF_TWORLD,
    PROF_TRAND,
    PROF_TPEND,
    PROF_TENT,
    PROF_TTE,
    PROF_TPART,
    PROF_WORLD,
    PROF_STREAM,
    PROF_SGEN,
    PROF_SDECOR,
    PROF_SLIGHT,
    PROF_SDISK,
    PROF_SEVICT,
    PROF_SMISC,
    PROF_LIGHT,
    PROF_REBUILD,
    PROF_CULL,
    PROF_RSCAN,
    PROF_RBUILD,

    PROF_MEMIT,
    PROF_MGATHER,
    PROF_MPACK,
    PROF_MALLOC,
    PROF_MCONV,

    PROF_SKY,
    PROF_ENTITY,
    PROF_WATER,
    PROF_PART,
    PROF_RAIN,
    PROF_RAINBUILD,
    PROF_HUD,
    PROF_GESYNC,
    PROF_VBLANK,

    PROF_DP0,
    PROF_DP9 = PROF_DP0 + 9,
    PROF_SAFTER,
    PROF_STICKS,
    PROF_SRELIGHT,
    PROF_LGEN,
    PROF_LLIGHT,
    PROF_LSAVE,
    PROF_LLOAD,
    PROF_LMESH,

    PROF_XHINTS,
    PROF_XINPUT,
    PROF_XTIPS,
    PROF_XVILL,
    PROF_XCAVE,
    PROF_XACH,
    PROF_XEMOB,
    PROF_XETILE,
    PROF_XSIGN,
    PROF_XCHEST,
    PROF_XEBODY,
    PROF_XOUTLINE,
    PROF_XHAND,
    PROF_XHOTBAR,
    PROF_XOVER,
    PROF_XPOPUP,
    PROF_XTOAST,
    PROF_XTEXT,
    PROF_XUPDATE,
    PROF_XSTART,
    PROF_XRENDER,
    PROF_XPRE,
    PROF_XANIM,
    PROF_XCLOUD,
    PROF_XFIRE,
    PROF_XSPRING,
    PROF_XEXTRA,
    PROF_XTOPEN,
    PROF_XTREAD,
    PROF_XTWRITE,
    PROF_XTENT,
    PROF_XTACT,
    PROF_XNEARP,
    PROF_XDAYCOL,
    PROF_XHDOLL,
    PROF_XHBAR,
    PROF_XHROWS,
    PROF_XHCHAT,
    PROF_XDPOSE,
    PROF_XDBODY,
    PROF_XDARMOR,
    PROF_XDCAPE,
    PROF_XDHEAD,
    PROF_XDHELD,
    PROF_XELIGHT,
    PROF_N
};

enum { PROFC_PARTICLES, PROFC_SECTIONS, PROFC_PENDLIST, PROFC_STREAMIN,
       PROFC_DRAWLIVE, PROFC_PACKVERTS,

       PROFC_MARKED,

       PROFC_MESHEVICT,

       PROFC_RAINCOLS, PROFC_RAINDROPS,

       PROFC_MBLOCKS, PROFC_MCUBE, PROFC_MFACES,

       PROFC_ENTLIST, PROFC_ENTDRAWN, PROFC_TELIST, PROFC_TEDRAWN, PROFC_SIGNS,
       PROFC_LIGHTQ,
       PROFC_LHELD,
       PROFC_N };

struct ProfScope {
    int slot;
    explicit ProfScope(int s);
    ~ProfScope();
};

enum { PMS_SHAPE, PMS_CUBE, PMS_TEX, PMS_LIGHT, PMS_VTX, PMS_TAIL, PMS_N };
enum { PMR_RENDER, PMR_SHADOW, PMR_MOBPARTS, PMR_LIGHT, PMR_SETUP, PMR_PARTS, PMR_HELD, PMR_TAIL,
       PMR_PNEAR, PMR_PLIT, PMR_PDRAW, PMR_N };

#if PROF
#if defined(PLATFORM_3DS)

enum { CTRS_GPU_US, CTRS_END_US, CTRS_FACES, CTRS_VERTS, CTRS_DRAWS, CTRS_STATES, CTRS_N };
extern unsigned g_ctrStat[CTRS_N];
enum { CTR_PROF_LINES = 14 };
extern char g_profText[CTR_PROF_LINES][64];
#endif
void profListBytes(unsigned bytes);
void profAdd(int slot, int n);
void profBegin(int slot);
void profEnd(int slot);
void profFrameEnd(void);

void profLoadMark(const char* stage);

extern volatile unsigned int g_profWorkerUs, g_profWorkerChunks;

unsigned int profNow(void);
void profEntityAdd(int typeId, unsigned int us);
void profPathAdd(unsigned int us);

enum { PMOB_BASE, PMOB_AI, PMOB_GOALS, PMOB_NAV, PMOB_TRAVEL, PMOB_PUSH, PMOB_N };
void profMobPart(int part, unsigned int us);

void profEntityRenderAdd(int typeId, unsigned int us);
void profRenderPart(int part, unsigned int us);
void profMeshPart(int part, unsigned int us);
#define PROF_MOB_PART(part, stmt) \
    do { const unsigned int profMobT0 = profNow(); stmt; profMobPart(part, profNow() - profMobT0); } while (0)
#else
#define PROF_MOB_PART(part, stmt) do { stmt; } while (0)
static inline unsigned int profNow(void) { return 0; }
static inline void profEntityAdd(int, unsigned int) {}
static inline void profPathAdd(unsigned int) {}
static inline void profEntityRenderAdd(int, unsigned int) {}
static inline void profRenderPart(int, unsigned int) {}
static inline void profLoadMark(const char*) {}
static inline void profListBytes(unsigned) {}
static inline void profAdd(int, int) {}
static inline void profBegin(int) {}
static inline void profEnd(int) {}
static inline void profFrameEnd(void) {}
#endif

inline ProfScope::ProfScope(int s) : slot(s) { profBegin(s); }
inline ProfScope::~ProfScope() { profEnd(slot); }
