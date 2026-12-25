
#include "platform/boot.h"
#include <kernel.h>
#include <delaythread.h>
#include <sifrpc.h>
#include <iopcontrol.h>
#include <loadfile.h>
#include <sbv_patches.h>
#define NEWLIB_PORT_AWARE
#include <fileXio_rpc.h>
#include <io_common.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define IRX(n) extern "C" unsigned char n##_irx[]; extern "C" unsigned int size_##n##_irx;
IRX(iomanX) IRX(fileXio) IRX(sio2man) IRX(padman) IRX(bdm) IRX(bdmfs_fatfs)
IRX(usbd_mini) IRX(usbmass_bd_mini) IRX(mx4sio_bd) IRX(ps2dev9) IRX(ps2atad) IRX(ata_bd)
IRX(ps2hdd) IRX(ps2fs)
#undef IRX

bool g_ps2OwnIop = false;
bool g_ps2Pfs = false;

void platformBoot() {
    SifInitRpc(0);

    sbv_patch_fileio();

    ChangeThreadPriority(GetThreadId(), 0x20);
}

namespace {
bool exists(const char* p) {
    const int fd = open(p, O_RDONLY);
    if (fd < 0) return false;
    close(fd);
    return true;
}
}

namespace {

void resetIop(bool pfs) {
    while (!SifIopReset("", 0)) {}
    while (!SifIopSync()) {}
    SifInitRpc(0);
    SifLoadFileInit();
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    sbv_patch_fileio();

    int ret;
#define LOAD(n) SifExecModuleBuffer(n##_irx, size_##n##_irx, 0, 0, &ret)
    LOAD(iomanX); LOAD(fileXio);
    LOAD(sio2man); LOAD(padman);
    LOAD(bdm); LOAD(bdmfs_fatfs);
    LOAD(usbd_mini); LOAD(usbmass_bd_mini);
    LOAD(mx4sio_bd);
    LOAD(ps2dev9); LOAD(ps2atad);
    if (pfs) {

        static const char hddArgs[] = "-o\0" "4\0" "-n\0" "20";
        static const char pfsArgs[] = "-m\0" "4\0" "-o\0" "10\0" "-n\0" "40";
        SifExecModuleBuffer(ps2hdd_irx, size_ps2hdd_irx, sizeof hddArgs, hddArgs, &ret);
        SifExecModuleBuffer(ps2fs_irx, size_ps2fs_irx, sizeof pfsArgs, pfsArgs, &ret);
    } else {
        LOAD(ata_bd);
    }
#undef LOAD
    fileXioInit();
    g_ps2OwnIop = true;
}
}

const char* ps2StorageBoot(const char* argv0) {

    if (argv0 && strncmp(argv0, "hdd0:", 5) == 0) {
        static char part[64], path[320];
        const char* p = argv0 + 5;
        const char* colon = strchr(p, ':');
        if (!colon || colon - p >= (int)sizeof part - 6) return argv0;
        snprintf(part, sizeof part, "hdd0:%.*s", (int)(colon - p), p);
        const char* rest = colon + 1;
        if (strncmp(rest, "pfs:", 4) == 0) rest += 4;
        resetIop(true);
        fileXioUmount("pfs0:");
        if (fileXioMount("pfs0:", part, FIO_MT_RDWR) < 0) return argv0;
        g_ps2Pfs = true;
        snprintf(path, sizeof path, "pfs0:%s%s", rest[0] == '/' ? "" : "/", rest);
        return path;
    }

    static const char* const kBdm[] = { "mass", "ata", "usb", "sdc", "mx4sio" };
    bool bdm = false;
    for (const char* d : kBdm)
        if (argv0 && strncmp(argv0, d, strlen(d)) == 0) bdm = true;
    if (!bdm) return argv0;
    const char* tail = strchr(argv0, ':');
    if (!tail) return argv0;

    resetIop(false);

    static char path[320];
    for (int tries = 0; tries < 60; tries++) {
        snprintf(path, sizeof path, "%s", argv0);
        if (exists(path)) return path;
        for (int u = 0; u < 5; u++) {
            snprintf(path, sizeof path, "mass%d%s", u, tail);
            if (exists(path)) return path;
        }
        DelayThread(100 * 1000);
    }
    return argv0;
}

void platformSetupCallbacks(void (*)(), void (*)(), void (*)()) {}
void platformDetect(int*, int*) {}
void platformKeepAwake() {}
bool platformStorageReady(const char*) { return true; }
void ps2InputStop();
void platformExit() {
    ps2InputStop();
    if (g_ps2Pfs) { fileXioSync("pfs0:", FXIO_WAIT); fileXioUmount("pfs0:"); }
    exit(0);
}
