#include "net/socket.h"
#include "net/local_wireless.h"
#include "platform/platform.h"
#include "platform/sys.h"

#include <cerrno>
#include <cstdio>
#include <cstring>

#if defined(PLATFORM_PSP)
#include <netinet/in.h>
#include <pspkernel.h>
#include <pspnet.h>
#include <pspnet_apctl.h>
#include <pspnet_inet.h>
#include <psputility.h>
#include <pspwlan.h>
#include <sys/socket.h>
typedef socklen_t Len;
static int N_socket(int a, int b, int c) { return sceNetInetSocket(a, b, c); }
static int N_close(int s) { return sceNetInetClose(s); }
#define N(f) sceNetInet_##f
#define sceNetInet_connect    sceNetInetConnect
#define sceNetInet_bind       sceNetInetBind
#define sceNetInet_listen     sceNetInetListen
#define sceNetInet_accept     sceNetInetAccept
#define sceNetInet_send       sceNetInetSend
#define sceNetInet_recv       sceNetInetRecv
#define sceNetInet_sendto     sceNetInetSendto
#define sceNetInet_recvfrom   sceNetInetRecvfrom
#define sceNetInet_setsockopt sceNetInetSetsockopt
static int why(int) { return sceNetInetGetErrno(); }
static void noWait(int s) { int on = 1; sceNetInetSetsockopt(s, SOL_SOCKET, SO_NONBLOCK, &on, sizeof on); }
static bool s_loaded = false;
static int netStart() {
    if (!s_loaded) {
        if (sceUtilityLoadModule(PSP_MODULE_NET_COMMON) < 0) sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
        if (sceUtilityLoadModule(PSP_MODULE_NET_INET) < 0) sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
        s_loaded = true;
    }

    if (sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024) < 0 && sceNetInit(64 * 1024, 42, 4 * 1024, 42, 4 * 1024) < 0) return -1;
    if (sceNetInetInit() < 0) { sceNetTerm(); return -1; }
    if (sceNetApctlInit(0x1800, 48) < 0) { sceNetInetTerm(); sceNetTerm(); return -1; }
    return 0;
}
static bool netConnect(int conn) {
    int state = 0;
    if (sceNetApctlConnect(conn) < 0) return false;
    for (int i = 0; i < 600; i++) {
        sysSleepUs(50 * 1000);
        if (sceNetApctlGetState(&state) < 0) break;
        if (state == PSP_NET_APCTL_STATE_GOT_IP) return true;
        if (state == PSP_NET_APCTL_STATE_DISCONNECTED && i > 20) break;
    }
    sceNetApctlDisconnect();
    sysSleepUs(200 * 1000);
    return false;
}
static void netStop() { sceNetApctlDisconnect(); sceNetApctlTerm(); sceNetInetTerm(); sceNetTerm(); }

#elif defined(PLATFORM_WII) || defined(PLATFORM_GC)
#include <network.h>
typedef u32 Len;
static int N_socket(int a, int b, int c) { return net_socket(a, b, c); }
static int N_close(int s) { return net_close(s); }
#define N(f) net_##f
static int why(int r) { return -r; }
static void noWait(int s) { u32 on = 1; net_ioctl(s, FIONBIO, &on); }
#if !defined(PLATFORM_GC)
static int netStart() {
    for (int i = 0; i < 20; i++) {
        const int r = net_init();
        if (r == 0) return 1;
        if (r != -EAGAIN) return -1;
        sysSleepUs(100 * 1000);
    }
    return -1;
}
#else
static int netStart() {
    char ip[16] = {}, mask[16] = {}, gate[16] = {};
    return if_config(ip, mask, gate, true, 20) >= 0 ? 1 : -1;
}
#endif

#elif defined(PLATFORM_XBOX)
#include <lwip/sockets.h>
#include <lwip/netif.h>
#include <nxdk/net.h>
typedef socklen_t Len;
static int N_socket(int a, int b, int c) { return lwip_socket(a, b, c); }
static int N_close(int s) { return lwip_close(s); }
#define N(f) lwip_##f
static int why(int) { return errno; }
static void noWait(int s) { int on = 1; lwip_ioctl(s, FIONBIO, &on); }
static int netStart() {

    static int was = 1;
    if (was == 1) was = nxNetInit(0);
    if (!was) return 1;
    for (int i = 0; was == -2 && i < 100; i++) { if (netif_default && !ip4_addr_isany_val(*netif_ip4_addr(netif_default))) return 1; sysSleepUs(100 * 1000); }
    return -1;
}

#elif defined(PLATFORM_PS2)
#include <kernel.h>
#include <loadfile.h>
extern "C" {
#include <netman.h>
#include <ps2ip.h>
}
#include <fcntl.h>
typedef socklen_t Len;
static int N_socket(int a, int b, int c) { return lwip_socket(a, b, c); }
static int N_close(int s) { return lwip_close(s); }
#define N(f) lwip_##f
static int why(int) { return errno; }
static void noWait(int s) { fcntl(s, F_SETFL, 1); }
#define IRX(n) extern "C" unsigned char n##_irx[]; extern "C" unsigned int size_##n##_irx;
IRX(ps2dev9) IRX(netman) IRX(smap)
static bool s_stack = false, s_noAdapter = false;
static int netStart() {
    t_ip_info info;
    if (!s_stack) {
    int ret = 0;
#define LOAD(n) SifExecModuleBuffer(n##_irx, size_##n##_irx, 0, 0, &ret)
    if (!s_noAdapter) LOAD(ps2dev9);
    if (s_noAdapter) return -1;
    if (LOAD(netman) < 0 || LOAD(smap) < 0 || ret == 1) { s_noAdapter = true; return -1; }
    if (NetManInit() != 0) return -1;
    ip4_addr_t none;
    ip4_addr_set_zero(&none);
    if (ps2ipInit(&none, &none, &none) != 0) return -1;
    if (ps2ip_getconfig("sm0", &info) < 0) return -1;
    info.dhcp_enabled = 1;
    ps2ip_setconfig(&info);
    s_stack = true;
    }
    for (int i = 0; i < 300; i++) {
        sysSleepUs(50 * 1000);
        if (ps2ip_getconfig("sm0", &info) >= 0 && info.dhcp_status == DHCP_STATE_BOUND) return 1;
    }
    return -1;
}

#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#if !defined(PLATFORM_3DS)
#include <net/if.h>
#include <sys/ioctl.h>
#endif
#include <sys/socket.h>
#include <unistd.h>
typedef socklen_t Len;
static int N_socket(int a, int b, int c) { return socket(a, b, c); }
static int N_close(int s) { return close(s); }
#define N(f) ::f
static int why(int) { return errno; }
static void noWait(int s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
#if defined(PLATFORM_3DS)
#include <3ds.h>
#include <malloc.h>
static void* s_soc = 0;
static int netStart() {
    enum { ROOM = 0x40000 };
    if (!(s_soc = memalign(0x1000, ROOM))) return -1;
    if (R_FAILED(socInit((u32*)s_soc, ROOM))) { free(s_soc); s_soc = 0; return -1; }
    for (int i = 0; i < 300; i++) { if (gethostid()) return 1; sysSleepUs(50 * 1000); }
    socExit(); free(s_soc); s_soc = 0;
    return -1;
}
static void netStop() { socExit(); free(s_soc); s_soc = 0; }
#else
static int netStart() { return 1; }
#endif
#endif

#ifndef TCP_NODELAY
#define TCP_NODELAY 1
#endif
#if !defined(PLATFORM_PC)
#undef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#if defined(PLATFORM_WII) && !defined(PLATFORM_GC)
#undef TCP_NODELAY
#define TCP_NODELAY 0x2001
enum { ADDRESS = 8 };
#else
enum { ADDRESS = sizeof(sockaddr_in) };
#endif

namespace net {
#if defined(PLATFORM_PSP)
static volatile bool s_asks = false;
#endif
static volatile int s_up = -2;
#if NET_LOCAL
static bool s_local = false;
#define LOCAL(call) if (s_local) return netlocal::call;
bool sockLocal(bool on) { if (s_local != on && s_up == -2) s_local = on; return s_local == on; }
#else
#define LOCAL(call)
bool sockLocal(bool on) { return !on; }
#endif

int sockUp() {
    if (s_up != -2) return s_up;
#if defined(PLATFORM_PC)
    return s_up = netStart();
#else
    s_up = 0;
    SysThread t = sysThreadCreate("net_up", [](unsigned int, void*) -> int {
#if NET_LOCAL
        const int r = s_local ? netlocal::up() : netStart();
#if defined(PLATFORM_PSP)
        if (!r) s_asks = true; else
#endif
        s_up = r;
#else
        s_up = netStart();
#endif
        sysThreadExitDelete(); return 0; }, 0x20, 16 * 1024, 0);
    if (t < 0) s_up = -1;
    else sysThreadStart(t, 0, 0);
    return s_up;
#endif
}
int sockState() { return s_up; }
bool sockSwitchOff() {
#if defined(PLATFORM_PSP)
    return !sceWlanGetSwitchState();
#elif defined(PLATFORM_3DS)
    return OS_SharedConfig->network_state == 7;
#else
    return false;
#endif
}
#if defined(PLATFORM_PC)

static bool connected() {
    static unsigned int asked = 0;
    static bool is = true;
    const unsigned int now = sysTimeUs();
    if (asked && now - asked < 1000000) return is;
    asked = now | 1;
    const int s = socket(AF_INET, SOCK_DGRAM, 0);
    ifreq r[16];
    ifconf c;
    c.ifc_len = sizeof r; c.ifc_req = r;
    if (s < 0) return is;
    if (ioctl(s, SIOCGIFCONF, &c) == 0) {
        is = false;
        const int want = IFF_UP | IFF_RUNNING | IFF_BROADCAST;
        for (int i = 0; i < c.ifc_len / (int)sizeof(ifreq); i++) is |= ioctl(s, SIOCGIFFLAGS, &r[i]) == 0 && (r[i].ifr_flags & want) == want;
    }
    close(s);
    return is;
}
#endif
const char* sockOff() {
#if defined(PLATFORM_PSP)
    if (sockSwitchOff()) return "Wireless is off. Turn on the WLAN switch of the PSP.";
    return s_up == -1 && s_local ? "Ad Hoc could not start." : 0;
#elif defined(PLATFORM_3DS)
    if (sockSwitchOff()) return "Wireless is off. Turn it on with the switch or in the HOME Menu.";
    return s_up != -1 ? 0 : s_local ? "Local Play could not start." : "Not connected to Wi-Fi. Check Internet Settings.";
#elif defined(PLATFORM_ANDROID)
    return connected() ? 0 : "Not connected to Wi-Fi.";
#elif defined(PLATFORM_PC)
    return connected() ? 0 : "Not connected to a network.";
#elif defined(PLATFORM_GC)
    return s_up == -1 ? "No network. It takes a Broadband Adapter and a cable." : 0;
#elif defined(PLATFORM_WII)
    return s_up == -1 ? "Not connected to a network. Check Internet in Wii Settings." : 0;
#elif defined(PLATFORM_PS2)
    return s_up == -1 ? "No network. Check the network adapter and its cable." : 0;
#else
    return s_up == -1 ? "No network. Check the network cable." : 0;
#endif
}
#if defined(PLATFORM_PSP)
bool sockAsks() { return s_asks; }
bool sockConnection(int id, char* name, int cap) {
    netData d;
    if (sceUtilityCheckNetParam(id) != 0 || sceUtilityGetNetParam(id, PSP_NETPARAM_NAME, &d) < 0) return false;
    snprintf(name, cap, "%.*s", (int)sizeof d.asString, d.asString);
    return true;
}
void sockChoose(int id) {
    static int s_id;
    s_id = id;
    s_asks = false;
    SysThread t = !id ? -1 : sysThreadCreate("net_ap", [](unsigned int, void*) -> int {
        if (netConnect(s_id)) s_up = 1; else s_asks = true;
        sysThreadExitDelete(); return 0; }, 0x20, 16 * 1024, 0);
    if (t < 0) { netStop(); s_up = -1; }
    else sysThreadStart(t, 0, 0);
}
#endif
bool sockDown() {
#if defined(PLATFORM_PSP)
    if (s_asks) sockChoose(0);
#endif
    if (!s_up) return false;
#if defined(PLATFORM_PSP) || defined(PLATFORM_3DS)
    if (s_up == 1) { if (s_local) netlocal::down(); else netStop(); s_up = -2; }
#endif
    if (s_up == -1) s_up = -2;
    return true;
}

static sockaddr_in where(unsigned int ip, int port) {
    sockaddr_in a;
    memset(&a, 0, sizeof a);
#if defined(PLATFORM_WII) || defined(PLATFORM_GC)
    a.sin_len = 8;
#endif
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
    a.sin_addr.s_addr = htonl(ip);
    return a;
}
static Sock tune(Sock s) {
    if (s < 0) return -1;
    int on = 1;
    noWait(s);
    N(setsockopt)(s, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    return s;
}
static bool later(int r) { const int e = why(r); return e == EAGAIN || e == EWOULDBLOCK || e == EINTR; }

Sock sockListen(int port) {
    LOCAL(listen(port))
    Sock s = tune(N_socket(AF_INET, SOCK_STREAM, IPPROTO_IP));
    if (s < 0) return -1;
    int on = 1;
    N(setsockopt)(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    sockaddr_in a = where(0, port);
    if (N(bind)(s, (sockaddr*)&a, sizeof a) < 0 || N(listen)(s, 2) < 0) sockClose(s);
    return s;
}
Sock sockAccept(Sock l) {
    LOCAL(accept(l))
#if defined(PLATFORM_GC)
    fd_set there;
    FD_ZERO(&there);
    FD_SET(l, &there);
    timeval none = { 0, 0 };
    if (net_select(l + 1, &there, 0, 0, &none) <= 0) return -1;
#endif
    alignas(32) static sockaddr_in a;
    Len n = ADDRESS;
    return tune(N(accept)(l, (sockaddr*)&a, &n));
}
unsigned int ipFrom(const char* text) {
    unsigned int a, b, c, d;
    char rest;
    if (sscanf(text, "%u.%u.%u.%u%c", &a, &b, &c, &d, &rest) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return 0;
    return a << 24 | b << 16 | c << 8 | d;
}
static sockaddr_in s_to;
static bool s_reached = false;
Sock sockConnect(unsigned int ip, int port) {
    LOCAL(connect(ip, port))
    s_reached = false;
    s_to = where(ip, port);
    Sock s = tune(N_socket(AF_INET, SOCK_STREAM, IPPROTO_IP));
    if (s >= 0 && sockConnected(s) < 0) sockClose(s);
    return s;
}

int sockConnected(Sock s) {
    LOCAL(connected(s))
    if (s_reached) return 1;
#if defined(PLATFORM_PC)
    pollfd p = { s, POLLOUT, 0 };
    if (poll(&p, 1, 0) > 0 && (p.revents & (POLLERR | POLLHUP)) && !(p.revents & POLLOUT)) return -1;
#endif
    const int r = N(connect)(s, (sockaddr*)&s_to, sizeof s_to);
    const int e = r < 0 ? why(r) : EISCONN;
    return (s_reached = e == EISCONN) ? 1 : e == EINPROGRESS || e == EALREADY || e == EAGAIN || e == EWOULDBLOCK || e == EINTR ? 0 : -1;
}
#if defined(PLATFORM_WII) && !defined(PLATFORM_GC)

static int s_left = 0;
extern "C" s32 __real__net_convert_error(s32 r);
extern "C" s32 __wrap__net_convert_error(s32 r) { if (r > 0) s_left += r; return __real__net_convert_error(r); }
#endif
int sockSend(Sock s, const void* d, int len) {
    LOCAL(send(s, d, len))
#if defined(PLATFORM_WII) && !defined(PLATFORM_GC)
    s_left = 0;
    const int r = net_send(s, d, len, MSG_NOSIGNAL), n = r < 0 && s_left ? s_left : r;
#else
    const int n = (int)N(send)(s, d, len, MSG_NOSIGNAL);
#endif
    return n >= 0 ? n : later(n) ? 0 : -1;
}
int sockRecv(Sock s, void* d, int len) {
    LOCAL(recv(s, d, len))
#if defined(PLATFORM_PSP)
    unsigned int there[8] = {};
    there[(s >> 5) & 7] = 1u << (s & 31);
    SceNetInetTimeval none = { 0, 0 };
    if (!sceNetInetSelect(s + 1, (fd_set*)there, 0, 0, &none)) return 0;
#endif
    const int n = (int)N(recv)(s, d, len, 0);
    return n > 0 ? n : n < 0 && later(n) ? 0 : -1;
}
void sockWait(Sock s, int ms) {
#if defined(PLATFORM_PC)
    pollfd p = { s, POLLIN, 0 };
    poll(&p, 1, ms);
#else
    (void)s; (void)ms;
    sysSleepUs(1000);
#endif
}
void sockClose(Sock& s) {
    const Sock was = s;
    s = -1;
    if (was < 0) return;
    LOCAL(close(was))
    N_close(was);
}

Sock udpOpen(int port) {
    LOCAL(udpOpen(port))
    Sock s = N_socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (s < 0) return -1;
    noWait(s);
    int on = 1;
    N(setsockopt)(s, SOL_SOCKET, SO_BROADCAST, &on, sizeof on);
    sockaddr_in a = where(0, port);
    if (port && N(bind)(s, (sockaddr*)&a, sizeof a) < 0) sockClose(s);
    return s;
}
void udpSend(Sock s, unsigned int ip, int port, const void* d, int len) {
    LOCAL(udpSend(s, ip, port, d, len))
#if defined(PLATFORM_PC)

    if (ip == ~0u) {
        ifreq r[16];
        ifconf c;
        c.ifc_len = sizeof r; c.ifc_req = r;
        if (ioctl(s, SIOCGIFCONF, &c) == 0) for (int i = 0; i < c.ifc_len / (int)sizeof(ifreq); i++) {
            if (ioctl(s, SIOCGIFFLAGS, &r[i]) < 0 || (r[i].ifr_flags & (IFF_UP | IFF_BROADCAST)) != (IFF_UP | IFF_BROADCAST)) continue;
            if (ioctl(s, SIOCGIFBRDADDR, &r[i]) < 0) continue;
            sockaddr_in to;
            memcpy(&to, &r[i].ifr_broadaddr, sizeof to);
            to.sin_port = htons((unsigned short)port);
            sendto(s, d, len, 0, (sockaddr*)&to, sizeof to);
        }
    }
#endif
    sockaddr_in a = where(ip, port);
    N(sendto)(s, d, len, 0, (sockaddr*)&a, ADDRESS);
}
int udpRecv(Sock s, void* d, int len, unsigned int* ip, int* port) {
    LOCAL(udpRecv(s, d, len, ip, port))
    alignas(32) static sockaddr_in a;
    Len n = ADDRESS;
    const int got = (int)N(recvfrom)(s, d, len, 0, (sockaddr*)&a, &n);
    if (got <= 0) return 0;
    *ip = ntohl(a.sin_addr.s_addr);
    *port = ntohs(a.sin_port);
    return got;
}
}
