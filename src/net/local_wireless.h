
#pragma once
#include "net/socket.h"
#if NET_LOCAL
namespace netlocal {
int  up();
void down();
net::Sock listen(int port);
net::Sock accept(net::Sock l);
net::Sock connect(unsigned int who, int port);
int  connected(net::Sock s);
int  send(net::Sock s, const void* d, int n);
int  recv(net::Sock s, void* d, int n);
void close(net::Sock s);
net::Sock udpOpen(int port);
void udpSend(net::Sock s, unsigned int who, int port, const void* d, int n);
int  udpRecv(net::Sock s, void* d, int n, unsigned int* who, int* port);
}
#endif
