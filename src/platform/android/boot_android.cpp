
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <unwind.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include <zlib.h>
#include "platform/boot.h"
#include "platform/android/android.h"
#include "client/gui/screens/menu.h"
#include "platform/dialog.h"
#include "platform/pc/pc_window.h"
#include "client/player/player.h"
#include "client/gamemode/gamemode.h"
#include "world/level/level.h"
#include "world/level/game_options.h"
#include <SDL2/SDL.h>
#include <android/log.h>
#include <jni.h>
#include <pthread.h>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>

int gameMain(int argc, char* argv[]);
extern bool g_paused, g_optionsOpen, g_worldBuilt;
extern char g_userBase[256];

static JavaVM* s_vm = 0;
static JNIEnv* s_env = 0;
static jclass s_main = 0;
static jmethodID s_mSwap, s_mKeyboard, s_mPaste, s_mExit, s_mPhoto, s_mVibrate;
static std::atomic<int> s_w(960), s_h(544), s_visible(0);
static float s_dpi = 160;
static std::atomic<bool> s_lost(false);
static bool s_saveAsked = false;
static int s_memMb = 0;

void androidScreen(int* w, int* h) { *w = s_w; *h = s_h; }
float androidDpi() { return s_dpi; }
bool androidContextLost() { return s_lost.exchange(false); }

int g_vibrate = 1;
void androidVibrate(int ms) { if (g_vibrate) s_env->CallStaticVoidMethod(s_main, s_mVibrate, ms); }
void androidPhotoShare(const char* path) {
    jstring p = s_env->NewStringUTF(path);
    s_env->CallStaticVoidMethod(s_main, s_mPhoto, p);
    s_env->DeleteLocalRef(p);
}
void androidSwap(bool half) { s_env->CallStaticVoidMethod(s_main, s_mSwap, (jboolean)half); }

static jboolean nBackground(JNIEnv*, jclass) {
    if (!s_saveAsked) {
        s_saveAsked = true;
        optionsFlush();
        if (g_worldBuilt && !g_saveRequested && g_dimHopTarget == DIM_NO_HOP && !gameOption(HOST_DISABLE_SAVING)) {
            g_saveRequested = true;
            g_saveIsAuto = true;
        }
    }
    if (g_worldBuilt && g_saveRequested) return JNI_TRUE;
    if (g_worldBuilt && !g_optionsOpen) g_paused = true;
    return JNI_FALSE;
}
static void nForeground(JNIEnv*, jclass) { s_saveAsked = false; }

static bool s_typing = false;
static std::mutex s_evLock;
static std::vector<SDL_Event> s_events;
static void push(const SDL_Event& e) { std::lock_guard<std::mutex> l(s_evLock); s_events.push_back(e); }

void SDL_StartTextInput() { s_typing = true; s_env->CallStaticVoidMethod(s_main, s_mKeyboard, JNI_TRUE); }
void SDL_StopTextInput() { s_typing = false; if (s_env) s_env->CallStaticVoidMethod(s_main, s_mKeyboard, JNI_FALSE); }

void androidPaste() { s_env->CallStaticVoidMethod(s_main, s_mPaste); }
int androidVisibleHeight() { const int v = s_visible; return v > 0 && v < s_h ? v : (int)s_h; }

void bookTouchField(float* top, float* bottom, float* caret);
void signTouchBoard(float* top, float* bottom);
int androidKeyboardPan(int oy, float k) {
    const int vis = s_visible;
    if (!s_typing || vis <= 0 || vis >= s_h) return 0;
    if (g_pcKeyboardKind != KEYBOARD_FIELD) {
        float top, bottom, caret;
        if (g_pcKeyboardKind == KEYBOARD_PAGE) bookTouchField(&top, &bottom, &caret);
        else {
            signTouchBoard(&top, &bottom);
            if (!androidFocusedField(&caret, &caret)) caret = bottom;
        }
        const int all = (int)(oy + (bottom + 4) * k) - vis, line = (int)(oy + (caret + 4) * k) - vis, head = (int)(oy + top * k);
        const int pan = all < head ? all : head;
        return pan > line ? (pan > 0 ? pan : 0) : line > 0 ? line : 0;
    }
    float top = 0, bottom = 160;
    androidFocusedField(&top, &bottom);
    const int over = (int)(oy + (bottom + 6) * k) - vis;
    return over > 0 ? over : 0;
}

static void nText(JNIEnv* env, jclass, jbyteArray utf8) {
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = SDL_TEXTINPUT;
    const int n = env->GetArrayLength(utf8);

    std::vector<char> b(n + 1);
    env->GetByteArrayRegion(utf8, 0, n, (jbyte*)b.data());
    for (int i = 0; i < n;) {
        int m = n - i > 240 ? 240 : n - i;
        while (m > 1 && i + m < n && ((unsigned char)b[i + m] & 0xC0) == 0x80) m--;
        memcpy(e.text.text, &b[i], m);
        e.text.text[m] = 0;
        push(e);
        i += m;
    }
}
static void nTypeKey(JNIEnv*, jclass, jint sym) {
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = SDL_KEYDOWN;
    if (sym == 100) sym = g_pcKeyboardKind == KEYBOARD_FIELD ? SDLK_RETURN : SDLK_ESCAPE;
    e.key.keysym.sym = sym;
    push(e);
}

void platformBoot() {}
static void (*s_onExit)() = 0;
void platformSetupCallbacks(void (*onExit)(), void (*)(), void (*)()) { s_onExit = onExit; }
void platformDetect(int*, int*) {}
void platformKeepAwake() {
    std::vector<SDL_Event> ev;
    { std::lock_guard<std::mutex> l(s_evLock); ev.swap(s_events); }
    for (const SDL_Event& e : ev) pcKeyboardEvent(e);
}
bool platformStorageReady(const char*) { return true; }
void platformExit() {
    s_env->CallStaticVoidMethod(s_main, s_mExit);
    for (;;) sleep(1);
}

bool androidLowMemory() { return s_memMb > 0 && s_memMb < 900; }
int netGuestsHere() { return s_memMb >= 1700 ? 3 : 1; }

struct MemFile { const char* p; size_t n, at; bool own; };
static FILE* memOpen(const void* p, size_t n, bool own) {
    return funopen(new MemFile{ (const char*)p, n, 0, own },
        [](void* c, char* out, int k) -> int {
            MemFile* m = (MemFile*)c;
            if ((size_t)k > m->n - m->at) k = (int)(m->n - m->at);
            memcpy(out, m->p + m->at, k);
            m->at += k;
            return k;
        }, 0,
        [](void* c, fpos_t off, int from) -> fpos_t {
            MemFile* m = (MemFile*)c;
            const long long to = (long long)off + (from == SEEK_CUR ? (long long)m->at : from == SEEK_END ? (long long)m->n : 0);
            if (to < 0 || to > (long long)m->n) return -1;
            m->at = (size_t)to;
            return (fpos_t)to;
        },
        [](void* c) -> int { MemFile* m = (MemFile*)c; if (m->own) free((void*)m->p); delete m; return 0; });
}
FILE* androidMemOpen(const void* p, size_t n) { return memOpen(p, n, false); }

#undef fopen
struct Packed { unsigned at, size, packed; bool deflated; };
static int s_apk = -1;

static ssize_t apkRead(void* to, size_t n, off_t at) {
    static std::mutex lock;
    std::lock_guard<std::mutex> l(lock);
    return lseek(s_apk, at, SEEK_SET) == at ? read(s_apk, to, n) : -1;
}
static std::map<std::string, Packed> s_files;
static unsigned le(const unsigned char* p, int n) { unsigned v = 0; while (n--) v = v << 8 | p[n]; return v; }

static bool apkOpen(const char* path) {
    s_apk = open(path, O_RDONLY);
    if (s_apk < 0) return false;
    const off_t len = lseek(s_apk, 0, SEEK_END);
    unsigned char e[22];
    if (len < 22 || apkRead(e, 22, len - 22) != 22 || le(e, 4) != 0x06054b50) return false;
    std::vector<unsigned char> dir(le(e + 12, 4));
    if (apkRead(dir.data(), dir.size(), le(e + 16, 4)) != (ssize_t)dir.size()) return false;
    for (size_t i = 0; i + 46 <= dir.size() && le(&dir[i], 4) == 0x02014b50;) {
        const unsigned char* h = &dir[i];
        const unsigned name = le(h + 28, 2);
        if (i + 46 + name > dir.size()) break;
        if (name > 12 && !memcmp(h + 46, "assets/data/", 12))
            s_files[std::string((const char*)h + 46 + 7, name - 7)] = { le(h + 42, 4), le(h + 24, 4), le(h + 20, 4), le(h + 10, 2) != 0 };
        i += 46 + name + le(h + 30, 2) + le(h + 32, 2);
    }
    return !s_files.empty();
}

struct Part { off_t start; unsigned n, at; };
FILE* androidOpen(const char* path, const char* mode) {
    const char* rel = !strncmp(path, "./", 2) ? path + 2 : path;
    if (strncmp(rel, "data/", 5)) return fopen(path, mode);
    const std::map<std::string, Packed>::const_iterator it = s_files.find(rel);
    unsigned char h[30];
    if (mode[0] != 'r') { errno = ENOENT; return 0; }

    if (it == s_files.end()) return fopen((std::string(g_userBase) + rel).c_str(), mode);
    if (apkRead(h, 30, it->second.at) != 30) { errno = EIO; return 0; }
    const Packed& f = it->second;
    const off_t start = (off_t)f.at + 30 + le(h + 26, 2) + le(h + 28, 2);
    if (!f.deflated) {
        FILE* out = funopen(new Part{ start, f.size, 0 },
            [](void* c, char* to, int k) -> int {
                Part* p = (Part*)c;
                if ((unsigned)k > p->n - p->at) k = (int)(p->n - p->at);
                const int got = k > 0 ? (int)apkRead(to, k, p->start + p->at) : 0;
                if (got > 0) p->at += got;
                return got;
            }, 0,
            [](void* c, fpos_t off, int from) -> fpos_t {
                Part* p = (Part*)c;
                const long long to = (long long)off + (from == SEEK_CUR ? (long long)p->at : from == SEEK_END ? (long long)p->n : 0);
                if (to < 0 || to > (long long)p->n) return -1;
                p->at = (unsigned)to;
                return (fpos_t)to;
            },
            [](void* c) -> int { delete (Part*)c; return 0; });
        if (out) setvbuf(out, 0, _IOFBF, 8192);
        return out;
    }
    std::vector<unsigned char> in(f.packed);
    unsigned char* mem = (unsigned char*)malloc(f.size + 1);
    z_stream z;
    memset(&z, 0, sizeof z);
    bool ok = mem && apkRead(in.data(), f.packed, start) == (ssize_t)f.packed && inflateInit2(&z, -15) == Z_OK;
    if (ok) {
        z.next_in = in.data(); z.avail_in = f.packed;
        z.next_out = mem; z.avail_out = f.size;
        ok = inflate(&z, Z_FINISH) == Z_STREAM_END && z.total_out == f.size;
        inflateEnd(&z);
    }
    if (!ok) { free(mem); errno = EIO; return 0; }
    return memOpen(mem, f.size, true);
}

Uint32 SDL_GetTicks() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (Uint32)(t.tv_sec * 1000ull + t.tv_nsec / 1000000);
}
void SDL_Delay(Uint32 ms) { usleep(ms * 1000); }
struct SDL_Thread { std::thread t; };
SDL_Thread* SDL_CreateThread(int (*fn)(void*), const char*, void* a) { SDL_Thread* t = new SDL_Thread; t->t = std::thread(fn, a); return t; }
void SDL_WaitThread(SDL_Thread* t, int*) { t->t.join(); delete t; }

static std::recursive_mutex s_audioLock;
static void (*s_mix)(void*, Uint8*, int) = 0;
static bool s_audioPaused = true;
SDL_AudioDeviceID SDL_OpenAudioDevice(const char*, int, const SDL_AudioSpec* w, SDL_AudioSpec*, int) {
    std::lock_guard<std::recursive_mutex> l(s_audioLock);
    s_mix = w->callback;
    return 1;
}
void SDL_PauseAudioDevice(SDL_AudioDeviceID, int p) { s_audioPaused = p != 0; }
void SDL_LockAudioDevice(SDL_AudioDeviceID) { s_audioLock.lock(); }
void SDL_UnlockAudioDevice(SDL_AudioDeviceID) { s_audioLock.unlock(); }
void SDL_CloseAudioDevice(SDL_AudioDeviceID) { std::lock_guard<std::recursive_mutex> l(s_audioLock); s_mix = 0; }
static void nAudio(JNIEnv* env, jclass, jshortArray out) {
    static std::vector<short> buf;
    const int n = env->GetArrayLength(out);
    buf.assign(n, 0);
    {
        std::lock_guard<std::recursive_mutex> l(s_audioLock);
        if (s_mix && !s_audioPaused) s_mix(0, (Uint8*)buf.data(), n * 2);
    }
    env->SetShortArrayRegion(out, 0, n, buf.data());
}

static char s_log[24][160];
static volatile unsigned s_logN = 0;
static void* logThread(void* fd) {
    FILE* f = fdopen((int)(intptr_t)fd, "r");
    char line[512];
    while (f && fgets(line, sizeof line, f)) {
        __android_log_write(ANDROID_LOG_INFO, "mcoldgen", line);
        strncpy(s_log[s_logN % 24], line, sizeof s_log[0] - 1);
        s_logN++;
    }
    return 0;
}

static char s_crashPath[340];
static struct sigaction s_oldSig[32];
struct CrashWalk { int fd, n; };
static void crashWrite(int fd, const char* text) { if (write(fd, text, strlen(text)) < 0) {} }
static void crashFrame(int fd, uintptr_t pc) {
    char line[256];
    Dl_info in;
    if (dladdr((void*)pc, &in) && in.dli_fname) {
        const char* f = strrchr(in.dli_fname, '/');
        snprintf(line, sizeof line, "%s +0x%lx\n", f ? f + 1 : in.dli_fname, (unsigned long)(pc - (uintptr_t)in.dli_fbase));
    } else snprintf(line, sizeof line, "? 0x%lx\n", (unsigned long)pc);
    crashWrite(fd, line);
}
static _Unwind_Reason_Code crashStep(struct _Unwind_Context* c, void* arg) {
    CrashWalk* w = (CrashWalk*)arg;
    if (const uintptr_t pc = _Unwind_GetIP(c)) crashFrame(w->fd, pc);
    return ++w->n < 40 ? _URC_NO_REASON : _URC_END_OF_STACK;
}
#if defined(__arm__)

static char s_maps[128 * 1024];
static bool crashPlace(int fd, const char* what, unsigned long at) {
    for (const char* l = s_maps; *l; ) {
        const char* end = strchr(l, '\n');
        if (!end) return false;
        unsigned long a = 0, b = 0;
        char perm[8] = "";
        if (sscanf(l, "%lx-%lx %7s", &a, &b, perm) == 3 && at >= a && at < b && perm[2] == 'x') {
            const char* name = end;
            while (name > l && name[-1] != '/' && name[-1] != ' ') name--;

            if (*what == ' ' && (end - l < 3 || strncmp(end - 3, ".so", 3))) return false;
            char line[160];
            snprintf(line, sizeof line, "%s %.*s 0x%lx (+0x%lx)\n", what, (int)(end - name), name, at, at - a);
            crashWrite(fd, line);
            return true;
        }
        l = end + 1;
    }
    return false;
}
static void crashRegisters(int fd, const void* context) {
    const int m = open("/proc/self/maps", O_RDONLY);
    if (m >= 0) {
        size_t n = 0;
        for (ssize_t k; n < sizeof s_maps - 1 && (k = read(m, s_maps + n, sizeof s_maps - 1 - n)) > 0; ) n += k;
        close(m);
    }
    const unsigned long* reg = (const unsigned long*)context + 8;
    char line[96];
    for (int i = 0; i < 16; i += 4) {
        snprintf(line, sizeof line, "r%d %08lx %08lx %08lx %08lx\n", i, reg[i], reg[i + 1], reg[i + 2], reg[i + 3]);
        crashWrite(fd, line);
    }
    crashPlace(fd, "pc", reg[15]);
    crashPlace(fd, "lr", reg[14]);

    unsigned long top = 0;
    for (const char* l = s_maps; *l; ) {
        unsigned long a = 0, b = 0;
        if (sscanf(l, "%lx-%lx", &a, &b) == 2 && reg[13] >= a && reg[13] < b) top = b;
        if (!(l = strchr(l, '\n'))) break;
        l++;
    }
    int found = 0;
    for (unsigned long at = reg[13] & ~3ul; at < top && at < reg[13] + 16384 && found < 40; at += 4)
        if (crashPlace(fd, " ", *(const unsigned long*)at)) found++;
}
#endif
static void onCrash(int sig, siginfo_t* info, void* context) {
    sigaction(sig, &s_oldSig[sig], 0);
    const int fd = open(s_crashPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    char line[96];
    snprintf(line, sizeof line, "signal %d code %d address 0x%lx, " __DATE__ " " __TIME__ "\n", sig, info->si_code, (unsigned long)info->si_addr);
    crashWrite(fd, line);
    usleep(100000);
    for (unsigned i = s_logN > 24 ? s_logN - 24 : 0; i < s_logN; i++) crashWrite(fd, s_log[i % 24]);
#if defined(__arm__)
    crashRegisters(fd, context);
#else
    (void)context;
#endif
    CrashWalk w = { fd, 0 };
    _Unwind_Backtrace(crashStep, &w);
    close(fd);
    if (info->si_code <= 0) raise(sig);
}
static void crashLogInit() {
    snprintf(s_crashPath, sizeof s_crashPath, "%scrash.txt", g_userBase);
    static char stack[64 * 1024];
    stack_t ss;
    memset(&ss, 0, sizeof ss);
    ss.ss_sp = stack; ss.ss_size = sizeof stack;
    if (int (*alt)(const stack_t*, stack_t*) = (int (*)(const stack_t*, stack_t*))dlsym(RTLD_DEFAULT, "sigaltstack")) alt(&ss, 0);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = onCrash;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    for (int sig : { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT }) sigaction(sig, &sa, &s_oldSig[sig]);
}

static void nMain(JNIEnv* env, jclass, jstring dir, jstring user, jstring apk, jfloat dpi, jint memMb) {
    s_env = env;
    s_dpi = dpi;
    s_memMb = memMb;
    const char* d = env->GetStringUTFChars(dir, 0);
    if (chdir(d) != 0) __android_log_print(ANDROID_LOG_ERROR, "mcoldgen", "no folder %s", d);
    env->ReleaseStringUTFChars(dir, d);
    d = env->GetStringUTFChars(user, 0);
    snprintf(g_userBase, sizeof g_userBase, "%s/", d);
    env->ReleaseStringUTFChars(user, d);
    crashLogInit();
    d = env->GetStringUTFChars(apk, 0);
    if (!apkOpen(d)) __android_log_print(ANDROID_LOG_ERROR, "mcoldgen", "cannot read %s", d);
    env->ReleaseStringUTFChars(apk, d);
    int p[2];
    if (pipe(p) == 0) {
        dup2(p[1], 1); dup2(p[1], 2);
        setvbuf(stdout, 0, _IOLBF, 256);
        pthread_t t;
        pthread_create(&t, 0, logThread, (void*)(intptr_t)p[0]);
    }
    char name[] = "mcoldgen";
    char* argv[] = { name, 0 };
    gameMain(1, argv);
    platformExit();
}
static void nSize(JNIEnv*, jclass, jint w, jint h) { s_w = w; s_h = h; }
static void nVisible(JNIEnv*, jclass, jint h) { s_visible = h; }
static void nContextLost(JNIEnv*, jclass) { s_lost = true; }
static void nTouch(JNIEnv*, jclass, jint id, jint action, jfloat x, jfloat y) {
    if (action == 0 && s_typing) {
        SDL_Event e;
        memset(&e, 0, sizeof e);
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.x = (int)x; e.button.y = (int)y;
        push(e);
        if (g_pcKeyboardKind != KEYBOARD_FIELD) return;
    }
    androidTouch(id, action, x, y);
}
static void nPad(JNIEnv*, jclass, jint bit, jboolean down) { androidPadButton((unsigned)bit, down); }
static void nAxes(JNIEnv*, jclass, jfloat lx, jfloat ly, jfloat rx, jfloat ry, jfloat lt, jfloat rt, jfloat hx, jfloat hy) {
    androidPadAxes(lx, ly, rx, ry, lt, rt, hx, hy);
}

static void nLook(JNIEnv*, jclass, jfloat dx, jfloat dy) { androidLook(dx, dy); }
static void nXperiaPlay(JNIEnv*, jclass) { g_androidXperiaPlay = true; }

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    s_vm = vm;
    JNIEnv* env = 0;
    if (vm->GetEnv((void**)&env, JNI_VERSION_1_4) != JNI_OK) return -1;
    jclass c = env->FindClass("com/mcoldgen/Main");
    s_main = (jclass)env->NewGlobalRef(c);
    s_mSwap = env->GetStaticMethodID(c, "swap", "(Z)V");
    s_mKeyboard = env->GetStaticMethodID(c, "keyboard", "(Z)V");
    s_mPaste = env->GetStaticMethodID(c, "paste", "()V");
    s_mVibrate = env->GetStaticMethodID(c, "vibrate", "(I)V");
    s_mPhoto = env->GetStaticMethodID(c, "photo", "(Ljava/lang/String;)V");
    s_mExit = env->GetStaticMethodID(c, "exitGame", "()V");
    static const JNINativeMethod k[] = {
        { (char*)"nMain", (char*)"(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;FI)V", (void*)nMain },
        { (char*)"nSize", (char*)"(II)V", (void*)nSize },
        { (char*)"nVisible", (char*)"(I)V", (void*)nVisible },
        { (char*)"nContextLost", (char*)"()V", (void*)nContextLost },
        { (char*)"nTouch", (char*)"(IIFF)V", (void*)nTouch },
        { (char*)"nPad", (char*)"(IZ)V", (void*)nPad },
        { (char*)"nAxes", (char*)"(FFFFFFFF)V", (void*)nAxes },
        { (char*)"nLook", (char*)"(FF)V", (void*)nLook },
        { (char*)"nXperiaPlay", (char*)"()V", (void*)nXperiaPlay },
        { (char*)"nText", (char*)"([B)V", (void*)nText },
        { (char*)"nTypeKey", (char*)"(I)V", (void*)nTypeKey },
        { (char*)"nAudio", (char*)"([S)V", (void*)nAudio },
        { (char*)"nBackground", (char*)"()Z", (void*)nBackground },
        { (char*)"nForeground", (char*)"()V", (void*)nForeground },
    };
    if (env->RegisterNatives(c, k, sizeof k / sizeof k[0]) != 0) return -1;
    return JNI_VERSION_1_4;
}

#if defined(__arm__)

#include <dlfcn.h>
extern "C" __attribute__((visibility("hidden"))) int dladdr(const void*, Dl_info*) { return 0; }
#endif
