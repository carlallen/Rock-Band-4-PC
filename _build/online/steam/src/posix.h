// The Windows names that the tunnel and its two programs use, for Linux. Not included on Windows.
#pragma once
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

using SOCKET = int;
using WSAPOLLFD = pollfd;
using ULONG = uint32_t;
using USHORT = uint16_t;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int WSAEWOULDBLOCK = EAGAIN;
constexpr int SD_SEND = SHUT_WR;

inline int closesocket(SOCKET socket) { return close(socket); }
inline int WSAGetLastError() { return errno; }
inline int WSAPoll(WSAPOLLFD* sockets, ULONG count, int milliseconds) { return poll(sockets, count, milliseconds); }
inline void Sleep(int milliseconds) { usleep(static_cast<useconds_t>(milliseconds) * 1000); }
