#include "net/local_wireless.h"
#if NET_LOCAL
#include <cstdlib>
#include <cstring>
#include "platform/sys.h"

using net::Sock;

#if defined(PLATFORM_PSP)
#include <pspkernel.h>
#include <pspnet.h>
#include <pspnet_adhoc.h>
#include <pspnet_adhocctl.h>
#include <psputility.h>
#include <pspwlan.h>

namespace netlocal {
enum { UDP = 0x10000, BUF = 8 * 1024, WAIT = (int)0x80410709, THERE = (int)0x8041070A };
static unsigned char s_mac[6], s_known[16][6];
static int s_nKnown = 0;
static bool s_loaded = false;
static unsigned int idOf(const unsigned char* mac) {
    for (int i = 0; i < s_nKnown; i++) if (!memcmp(s_known[i], mac, 6)) return i + 1;
    if (s_nKnown == 16) s_nKnown = 0;
    memcpy(s_known[s_nKnown++], mac, 6);
    return s_nKnown;
}
int up() {
    if (!sceWlanGetSwitchState()) return -1;
    if (!s_loaded) {
        if (sceUtilityLoadModule(PSP_MODULE_NET_COMMON) < 0) sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
        if (sceUtilityLoadModule(PSP_MODULE_NET_ADHOC) < 0) sceUtilityLoadNetModule(PSP_NET_MODULE_ADHOC);
        s_loaded = true;
    }
    if (sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024) < 0 && sceNetInit(64 * 1024, 42, 4 * 1024, 42, 4 * 1024) < 0) return -1;
    if (sceNetAdhocInit() < 0) { sceNetTerm(); return -1; }
    productStruct product;
    memset(&product, 0, sizeof product);
    memcpy(product.product, "OGEN00001", 9);
    if (sceNetAdhocctlInit(0x2000, 0x30, &product) < 0) { sceNetAdhocTerm(); sceNetTerm(); return -1; }
    sceWlanGetEtherAddr(s_mac);
    s_nKnown = 0;
    int state = 0;
    if (sceNetAdhocctlConnect("OGEN") >= 0)
        for (int i = 0; i < 300; i++) {
            sysSleepUs(50 * 1000);
            if (sceNetAdhocctlGetState(&state) < 0) break;
            if (state == 1) return 1;
        }
    down();
    return -1;
}
void down() { sceNetAdhocctlDisconnect(); sceNetAdhocctlTerm(); sceNetAdhocTerm(); sceNetTerm(); }
static Sock orNone(int r) { return r < 0 ? -1 : r; }
Sock listen(int port) { return orNone(sceNetAdhocPtpListen(s_mac, (unsigned short)port, BUF, 200 * 1000, 300, 2, 0)); }
Sock accept(Sock l) {
    unsigned char mac[6];
    unsigned short port;
    return orNone(sceNetAdhocPtpAccept(l, mac, &port, 0, 1));
}
static bool s_reached = false;
Sock connect(unsigned int who, int port) {
    s_reached = false;
    if (!who || who > (unsigned)s_nKnown) return -1;
    Sock s = orNone(sceNetAdhocPtpOpen(s_mac, 0, s_known[who - 1], (unsigned short)port, BUF, 200 * 1000, 300, 0));
    if (s >= 0 && connected(s) < 0) { close(s); return -1; }
    return s;
}
int connected(Sock s) {
    if (s_reached) return 1;
    const int r = sceNetAdhocPtpConnect(s, 0, 1);
    return (s_reached = r >= 0 || r == THERE) ? 1 : r == WAIT ? 0 : -1;
}
int send(Sock s, const void* d, int n) {
    if (n > 1400) n = 1400;
    const int r = sceNetAdhocPtpSend(s, (void*)d, &n, 0, 1);
    return r >= 0 ? n : r == WAIT ? 0 : -1;
}
int recv(Sock s, void* d, int n) {
    const int r = sceNetAdhocPtpRecv(s, d, &n, 0, 1);
    return r >= 0 ? n : r == WAIT ? 0 : -1;
}
void close(Sock s) {
    if (s & UDP) sceNetAdhocPdpDelete(s & ~UDP, 0);
    else { sceNetAdhocPtpFlush(s, 100 * 1000, 0); sceNetAdhocPtpClose(s, 0); }
}
Sock udpOpen(int port) {
    const int s = sceNetAdhocPdpCreate(s_mac, (unsigned short)port, 2048, 0);
    return s < 0 ? -1 : s | UDP;
}
void udpSend(Sock s, unsigned int who, int port, const void* d, int n) {
    unsigned char all[6];
    memset(all, 0xFF, 6);
    if (who != ~0u && (!who || who > (unsigned)s_nKnown)) return;
    sceNetAdhocPdpSend(s & ~UDP, who == ~0u ? all : s_known[who - 1], (unsigned short)port, (void*)d, n, 0, 1);
}
int udpRecv(Sock s, void* d, int n, unsigned int* who, int* port) {
    unsigned char mac[6];
    unsigned short from = 0;
    if (sceNetAdhocPdpRecv(s & ~UDP, mac, &from, d, &n, 0, 1) < 0 || n <= 0) return 0;
    *who = idOf(mac); *port = from;
    return n;
}
}

#else
#include <3ds.h>
#include <malloc.h>
#include "net/stream.h"

namespace netlocal {
enum { LISTEN = 1, TALK, UDP, ID = 0x4F47454E, CHANNEL = 1, NETS = 8, SCAN = 0x4000 };
static const char PASS[] = "old generation edition";
static udsBindContext s_bind;
static NetStream* s_stream = 0;
static bool s_host = false, s_in = false, s_taken = false;
static unsigned int s_looked = 0;
struct Net { udsNetworkStruct net; unsigned char told[128]; int n; bool fresh; };
static Net* s_nets = 0;
static int s_nNets = 0;
static volatile int s_job = 0;
static volatile int s_joined = 0;
static int s_want = -1;
static unsigned int s_scanned = 0;

static bool job(int what, int (*run)(unsigned int, void*)) {
    s_job = what;
    SysThread t = sysThreadCreate("net_local", run, 0x20, 16 * 1024, 0);
    if (t < 0) { s_job = 0; return false; }
    sysThreadStart(t, 0, 0);
    return true;
}
static void endJob() { sysBarrier(); s_job = 0; sysThreadExitDelete(); }
int up() {
    if (R_FAILED(udsInit(0x4000, 0))) return -1;
    s_nets = (Net*)calloc(NETS, sizeof(Net));
    s_stream = (NetStream*)calloc(1, sizeof(NetStream));
    s_nNets = 0;
    if (s_nets && s_stream) return 1;
    down();
    return -1;
}
void down() {
    while (s_job) sysSleepUs(5000);
    udsExit();
    free(s_nets); free(s_stream);
    s_nets = 0; s_stream = 0;
}
static u32 s_pkt[(NetStream::HEAD + NetStream::DATA + 64) / 4];
static void pump() {
    const unsigned int now = sysTimeUs();
    unsigned char* b = (unsigned char*)s_pkt;
    for (int i = 0; i < 16; i++) {
        size_t n = 0;
        u16 from = 0;
        if (R_FAILED(udsPullPacket(&s_bind, b, sizeof s_pkt, &n, &from)) || !n) break;
        if (s_stream->heard(b, (int)n, now)) s_taken = false;
    }
    for (int i = 0, n; i < 8 && (n = s_stream->toSend(b, now)) > 0; i++)
        udsSendTo(s_host ? UDS_BROADCAST_NETWORKNODEID : UDS_HOST_NETWORKNODEID, CHANNEL, UDS_SENDFLAG_Default, b, n);
    if (now - s_looked > 500000) {
        s_looked = now;
        udsConnectionStatus st;
        if (R_SUCCEEDED(udsGetConnectionStatus(&st)) && !(s_host ? st.node_bitmask & ~1 : st.node_bitmask & 1)) s_stream->gone = true;
    }
}
Sock listen(int) {
    while (s_job) sysSleepUs(5000);
    udsNetworkStruct net;
    udsGenerateDefaultNetworkStruct(&net, ID, 0, 2);
    if (R_FAILED(udsCreateNetwork(&net, PASS, sizeof PASS, &s_bind, CHANNEL, UDS_DEFAULT_RECVBUFSIZE))) return -1;
    s_host = true; s_taken = true;
    s_stream->start(false, 0);
    return LISTEN;
}
Sock accept(Sock) {
    pump();
    if (s_taken || !s_stream->talking) return -1;
    s_taken = true;
    return TALK;
}
Sock connect(unsigned int who, int) {
    if (!who || who > (unsigned)s_nNets || s_in) return -1;
    s_want = (int)who - 1;
    s_joined = 0;
    return TALK;
}
int connected(Sock) {
    if (s_want >= 0) {
        if (s_job) return 0;
        static udsNetworkStruct to;
        to = s_nets[s_want].net;
        s_want = -1;
        return job(2, [](unsigned int, void*) -> int {
            s_joined = R_SUCCEEDED(udsConnectNetwork(&to, PASS, sizeof PASS, &s_bind, UDS_BROADCAST_NETWORKNODEID, UDSCONTYPE_Client, CHANNEL, UDS_DEFAULT_RECVBUFSIZE)) ? 1 : -1;
            endJob();
            return 0;
        }) ? 0 : -1;
    }
    if (s_job || !s_joined) return 0;
    if (s_joined < 0) return -1;
    if (!s_in) {
        s_in = true; s_host = false;
        s_looked = sysTimeUs();
        s_stream->start(true, (unsigned short)sysTimeUs());
    }
    pump();
    return s_stream->gone ? -1 : s_stream->talking;
}
int send(Sock, const void* d, int n) {
    n = s_stream->send(d, n);
    pump();
    return s_stream->gone ? -1 : n;
}
int recv(Sock, void* d, int n) {
    pump();
    n = s_stream->recv(d, n);
    return n ? n : s_stream->gone ? -1 : 0;
}
static void leave() {
    if (s_in) udsDisconnectNetwork(); else udsDestroyNetwork();
    udsUnbind(&s_bind);
    s_in = s_host = false;
}
void close(Sock s) {
    if (s == UDP) return;
    if (s == TALK) {
        while (s_job) sysSleepUs(5000);
        if (s_joined > 0 && !s_in && !s_host) s_in = true;
        if (s_in || s_host) {
            const unsigned int t0 = sysTimeUs();
            while (!s_stream->gone && s_stream->talking && s_stream->una != s_stream->end && sysTimeUs() - t0 < 200000) { pump(); sysSleepUs(2000); }
            unsigned char* b = (unsigned char*)s_pkt;
            const int n = s_stream->pack(b, NetStream::FIN, s_stream->next, 0);
            for (int i = 0; i < 3; i++) udsSendTo(s_host ? UDS_BROADCAST_NETWORKNODEID : UDS_HOST_NETWORKNODEID, CHANNEL, UDS_SENDFLAG_Default, b, n);
        }
        s_want = -1; s_joined = 0;
        s_stream->gone = true; s_taken = true;
        if (s_in) leave();
    } else if (s_host) leave();
}
Sock udpOpen(int) { return UDP; }
void udpSend(Sock, unsigned int who, int, const void* d, int n) {
    if (s_host && who == ~0u) udsSetApplicationData(d, n);
}
static void scan() {
    u32* buf = (u32*)malloc(SCAN);
    udsNetworkScanInfo* found = 0;
    size_t n = 0;
    if (buf && R_SUCCEEDED(udsScanBeacons(buf, SCAN, &found, &n, ID, 0, 0, false)))
        for (size_t k = 0; k < n; k++) {
            const udsNetworkStruct& net = found[k].network;
            int i = 0;
            while (i < s_nNets && memcmp(s_nets[i].net.host_macaddress, net.host_macaddress, 6)) i++;
            if (i == NETS) continue;
            Net& to = s_nets[i];
            size_t len = 0;
            if (R_FAILED(udsGetNetworkStructApplicationData(&net, to.told, sizeof to.told, &len)) || !len) continue;
            to.net = net; to.n = (int)len;
            to.fresh = net.total_nodes < net.max_nodes;
            if (i == s_nNets) s_nNets = i + 1;
        }
    free(found); free(buf);
}
int udpRecv(Sock, void* d, int n, unsigned int* who, int* port) {
    if (s_host || s_job || s_in || s_want >= 0) return 0;
    for (int i = 0; i < s_nNets; i++) if (s_nets[i].fresh) {
        s_nets[i].fresh = false;
        if (n > s_nets[i].n) n = s_nets[i].n;
        memcpy(d, s_nets[i].told, n);
        *who = i + 1; *port = 0;
        return n;
    }
    if (sysTimeUs() - s_scanned > 1000000 && s_joined != 1) {
        s_scanned = sysTimeUs();
        job(1, [](unsigned int, void*) -> int { scan(); endJob(); return 0; });
    }
    return 0;
}
}
#endif
#endif
