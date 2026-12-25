
#include "platform/sys.h"
#include "util/sleep_trace.h"

#if SLEEP_TRACE
#include "platform/path.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <malloc.h>
#include <fcntl.h>
#include <unistd.h>
#include <pspthreadman.h>
#include <pspsysmem.h>

static volatile int s_wakes = 0;
static volatile int s_armed = 0;
static volatile int s_window = 0;
static volatile unsigned int s_frame = 0;

void sleepTrace(const char* fmt, ...) {
    char line[256];
#ifdef __psp__
    SceKernelThreadInfo ti;
    memset(&ti, 0, sizeof(ti));
    ti.size = sizeof(ti);
    const char* who = sceKernelReferThreadStatus(sysThreadId(), &ti) >= 0 ? ti.name : "?";
#else
    const char* who = "?";
#endif
    int n = snprintf(line, sizeof(line), "w%d f%u %s: ", s_wakes, s_frame, who);
    va_list ap;
    va_start(ap, fmt);
    n += vsnprintf(line + n, sizeof(line) - n - 2, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(line) - 2) n = sizeof(line) - 2;
    line[n++] = '\n';

    int fd = open(savePath("sleep_trace.txt"), O_WRONLY | O_CREAT | O_APPEND, 0777);
    if (fd < 0) return;
    if (write(fd, line, n) < 0) {}
    close(fd);
}

void sleepTraceWake() {
    s_wakes++;
    s_armed = 1;
    struct mallinfo mi = mallinfo();
    sleepTrace("WAKE heap used %d free-in-arena %d kernel free %d max %d",
               mi.uordblks, mi.fordblks, (int)sysFreeMem(), (int)sysMaxFreeMem());
}

void sleepTraceFrame(bool inWorldPlaying) {
    s_frame++;
    if (s_window > 0 && --s_window == 0) sleepTrace("window end");
    if (s_armed && inWorldPlaying) {
        s_armed = 0;
        s_window = SLEEP_TRACE_FRAMES;
        sleepTrace("UNPAUSE -- tracing every phase for %d frames", SLEEP_TRACE_FRAMES);
    }
}

bool sleepTraceWindow() { return s_window > 0; }
#endif
