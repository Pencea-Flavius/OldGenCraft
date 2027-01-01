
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
IRX(ps2hdd) IRX(ps2fs) IRX(mmceman)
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

void usbStop() {
    volatile unsigned int* const hc = (volatile unsigned int*)0xBF801600;
    ee_kmode_enter();
    hc[5] = ~0u;
    hc[1] &= ~0x3Cu;
    for (volatile int i = 0; i < 0x10000; i++) {}
    hc[2] = 1;
    hc[1] = 0;
    for (int i = 0; i < 1000 && (hc[2] & 1); i++) {}
    ee_kmode_exit();
}

void loadMx4sio() { int ret; SifExecModuleBuffer(mx4sio_bd_irx, size_mx4sio_bd_irx, 0, 0, &ret); }

void loadHdd() {
    int ret;
    SifExecModuleBuffer(ps2dev9_irx, size_ps2dev9_irx, 0, 0, &ret);
    SifExecModuleBuffer(ps2atad_irx, size_ps2atad_irx, 0, 0, &ret);
    SifExecModuleBuffer(ata_bd_irx, size_ata_bd_irx, 0, 0, &ret);
}
enum Disk { BLOCK, PFS, MMCE };
void resetIop(Disk disk) {
    usbStop();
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
    LOAD(sio2man);

    static const char padArgs[] = "thpri=14,15";
    SifExecModuleBuffer(padman_irx, size_padman_irx, sizeof padArgs, padArgs, &ret);
    if (disk == MMCE) {
        LOAD(mmceman);
        fileXioInit();
        g_ps2OwnIop = true;
        return;
    }
    LOAD(bdm); LOAD(bdmfs_fatfs);
    LOAD(usbd_mini); LOAD(usbmass_bd_mini);
    if (disk == PFS) {
        LOAD(ps2dev9); LOAD(ps2atad);

        static const char hddArgs[] = "-o\0" "4\0" "-n\0" "20";
        static const char pfsArgs[] = "-m\0" "4\0" "-o\0" "10\0" "-n\0" "40";
        SifExecModuleBuffer(ps2hdd_irx, size_ps2hdd_irx, sizeof hddArgs, hddArgs, &ret);
        SifExecModuleBuffer(ps2fs_irx, size_ps2fs_irx, sizeof pfsArgs, pfsArgs, &ret);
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
        resetIop(PFS);
        fileXioUmount("pfs0:");
        if (fileXioMount("pfs0:", part, FIO_MT_RDWR) < 0) return argv0;
        g_ps2Pfs = true;
        snprintf(path, sizeof path, "pfs0:%s%s", rest[0] == '/' ? "" : "/", rest);
        return path;
    }
    if (argv0 && strncmp(argv0, "mmce", 4) == 0) {
        resetIop(MMCE);
        for (int tries = 0; tries < 60 && !exists(argv0); tries++) DelayThread(100 * 1000);
        return argv0;
    }

    static const char* const kBdm[] = { "mass", "ata", "usb", "sdc", "mx4sio" };
    bool bdm = false;
    for (const char* d : kBdm)
        if (argv0 && strncmp(argv0, d, strlen(d)) == 0) bdm = true;
    if (!bdm) return argv0;
    const char* tail = strchr(argv0, ':');
    if (!tail) return argv0;

    resetIop(BLOCK);
    bool sd = strncmp(argv0, "sdc", 3) == 0 || strncmp(argv0, "mx4sio", 6) == 0;
    if (sd) loadMx4sio();
    const bool hdd = strncmp(argv0, "ata", 3) == 0, mass = strncmp(argv0, "mass", 4) == 0;
    if (hdd) loadHdd();

    static char path[320];
    for (int tries = 0; tries < 90; tries++) {

        if (tries == 40 && mass) loadHdd();
        if (tries == 60 && !sd) loadMx4sio();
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
