
#pragma once
#include "platform/platform.h"
#include <dirent.h>
#include <sys/stat.h>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

static inline bool fsIsDir(const struct dirent* e, const char* path) {
    if (e && e->d_type == DT_DIR) return true;
    if (e && e->d_type != DT_UNKNOWN) return false;
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

#if defined(PLATFORM_PS2)
static inline int fsRename(const char* from, const char* to) {
    FILE* in = fopen(from, "rb");
    if (!in) return -1;
    remove(to);
    FILE* out = fopen(to, "wb");
    if (!out) { fclose(in); return -1; }
    static char buf[16384];
    bool ok = true;
    for (size_t n; ok && (n = fread(buf, 1, sizeof buf, in)) > 0;) ok = fwrite(buf, 1, n, out) == n;
    fclose(in);
    if (fclose(out) != 0) ok = false;
    if (!ok) { remove(to); return -1; }
    remove(from);
    return 0;
}
#elif defined(PLATFORM_GC)

static inline int fsRename(const char* from, const char* to) {
    remove(to);
    if (rename(from, to) == 0) return 0;
    FILE* in = fopen(from, "rb");
    FILE* out = in ? fopen(to, "wb") : 0;
    char buf[1024];
    bool ok = out != 0;
    for (size_t n; ok && (n = fread(buf, 1, sizeof buf, in)) > 0;) ok = fwrite(buf, 1, n, out) == n;
    if (in) fclose(in);
    if (out && fclose(out) != 0) ok = false;
    remove(ok ? from : to);
    return ok ? 0 : -1;
}
#elif defined(PLATFORM_WII) || defined(PLATFORM_3DS)

static inline int fsRename(const char* from, const char* to) { remove(to); return rename(from, to); }
#else
static inline int fsRename(const char* from, const char* to) { return rename(from, to); }
#endif

static inline bool fsSync(const char* path) {
    const int fd = open(path, O_RDONLY);
    if (fd < 0) return false;
    const bool ok = fsync(fd) == 0;
    close(fd);
    return ok;
}

static inline bool fsWriteSmall(const char* path, const void* data, int n) {
#if defined(PLATFORM_PC)
    char tmp[680];
    snprintf(tmp, sizeof tmp, "%s_new", path);
#else
    const char* tmp = path;
#endif
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0) return false;
    bool ok = n == 0 || write(fd, data, n) == n;
#if defined(PLATFORM_PC)
    if (fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    if (ok && fsRename(tmp, path) == 0) return true;
    unlink(tmp);
    return false;
#else
    close(fd);
    return ok;
#endif
}
