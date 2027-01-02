
#pragma once
#include "platform/platform.h"
#if defined(PLATFORM_PSP) || defined(PLATFORM_3DS)
#define NET_LOCAL 1
#if defined(PLATFORM_PSP)
#define NET_LOCAL_NAME "Ad Hoc"
#else
#define NET_LOCAL_NAME "Local Play"
#endif
#else
#define NET_LOCAL 0
#define NET_LOCAL_NAME ""
#endif

namespace net {
typedef int Sock;
int  sockUp();
int  sockState();
#if defined(PLATFORM_PSP)
bool sockAsks();
bool sockConnection(int id, char* name, int cap);
void sockChoose(int id);
#endif
bool sockSwitchOff();
const char* sockOff();
bool sockLocal(bool on);
bool sockDown();
Sock sockListen(int port);
Sock sockAccept(Sock listening);
unsigned int ipFrom(const char* text);
Sock sockConnect(unsigned int ip, int port);
int  sockConnected(Sock s);
int  sockSend(Sock s, const void* data, int len);
int  sockRecv(Sock s, void* data, int len);
void sockWait(Sock s, int ms);
void sockClose(Sock& s);

Sock udpOpen(int port);
void udpSend(Sock s, unsigned int ip, int port, const void* data, int len);
int  udpRecv(Sock s, void* data, int len, unsigned int* ip, int* port);
}
