#include "tunnel.h"
#ifdef _WIN32
#include <io.h>
#include <timeapi.h>
#else
#include <signal.h>
#include <ctime>
#endif
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

namespace {

#ifdef _WIN32
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
#endif

// Every message: kind (1), flow (4), port (2), then what is carried.
constexpr size_t kHeader = 7;
constexpr size_t kChunk = 16 * 1024;
constexpr size_t kMostWaiting = 16 * 1024 * 1024; // more than the game ever sends at once

#ifdef _WIN32
BOOL WINAPI OnConsole(DWORD event) {
    g_quit = true;
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) {
        Sleep(3000); // Windows ends the program when this returns; let it say goodbye first
    }
    return TRUE;
}
#else
void OnSignal(int) {
    g_quit = true;
}
#endif

} // namespace

std::atomic<bool> g_quit = false;

void PrepareProgram() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCtrlHandler(OnConsole, TRUE);
    timeBeginPeriod(1); // or a wait of 1 ms takes up to 16
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#else
    signal(SIGINT, OnSignal);
    signal(SIGTERM, OnSignal);
    signal(SIGHUP, OnSignal);
    signal(SIGPIPE, SIG_IGN); // a connection that the other program closed is an error of send, not the end of this one
#endif
}

void Say(const std::string& text) {
#ifdef _WIN32
    SYSTEMTIME now;
    GetLocalTime(&now);
    std::printf("%02d:%02d:%02d  %s\n", now.wHour, now.wMinute, now.wSecond, text.c_str());
#else
    const std::time_t time = std::time(nullptr);
    std::tm now{};
    localtime_r(&time, &now);
    std::printf("%02d:%02d:%02d  %s\n", now.tm_hour, now.tm_min, now.tm_sec, text.c_str());
#endif
    std::fflush(stdout);
}

static std::mutex g_answer_mutex;
static std::optional<uint64_t> g_input_answer;

void AskLauncher(const std::string& question, const std::vector<std::pair<uint64_t, std::string>>& choices) {
    std::string line = "ASK\t" + question;
    for (const auto& [number, name] : choices) {
        line += "\t" + std::to_string(number) + "\t" + name;
    }
    TakeAnswer(); // to an earlier question
    Say(line);
}

std::optional<uint64_t> TakeAnswer() {
    std::lock_guard lock(g_answer_mutex);
    return std::exchange(g_input_answer, std::nullopt);
}

void QuitWithInput() {
    std::thread([] {
        std::string line;
#ifdef _WIN32
        const auto next = [] { return std::getchar(); };
#else
        // Not getchar: the end of the program would wait for it, as it keeps stdin locked.
        const auto next = [] {
            char c;
            const ssize_t size = read(STDIN_FILENO, &c, 1);
            return size == 1 ? static_cast<unsigned char>(c) : EOF;
        };
#endif
        for (int c; (c = next()) != EOF;) {
            if (c != '\n') {
                line += static_cast<char>(c);
                continue;
            }
            std::lock_guard lock(g_answer_mutex);
            g_input_answer = std::strtoull(line.c_str(), nullptr, 10);
            line.clear();
        }
        g_quit = true;
    }).detach();
}

bool Hidden() {
    return std::getenv("RB4_ONLINE_HIDDEN") != nullptr;
}

int Fail(const std::string& why) {
    Say(why);
#ifdef _WIN32
    if (!Hidden() && _isatty(_fileno(stdin))) { // its own window, which would close with the program
        std::printf("Press Enter to close this window.\n");
        std::fflush(stdout);
        std::getchar();
    }
#endif
    return 1;
}

sockaddr_in Address(const char* ip, uint16_t port) {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    inet_pton(AF_INET, ip, &address.sin_addr);
    return address;
}

SOCKET OpenSocket(int type) {
#ifndef _WIN32
    const SOCKET socket = ::socket(AF_INET, type | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (type == SOCK_STREAM) {
        const int on = 1;
        setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
    }
    return socket;
#else
    const SOCKET socket = ::socket(AF_INET, type, 0);
    u_long on = 1;
    ioctlsocket(socket, FIONBIO, &on);
    if (type == SOCK_DGRAM) {
        // Without this, a packet nobody took makes the next recvfrom fail.
        BOOL off = FALSE;
        DWORD size = 0;
        WSAIoctl(socket, SIO_UDP_CONNRESET, &off, sizeof(off), nullptr, 0, &size, nullptr, nullptr);
    } else {
        setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof(on));
    }
    return socket;
#endif
}

SOCKET Accept(SOCKET listener) {
#ifdef _WIN32
    return accept(listener, nullptr, nullptr); // it does not block, like its listener
#else
    return accept4(listener, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
#endif
}

bool IsServerPort(int type, uint16_t port) {
    return type == SOCK_DGRAM ? port >= kFirstUdpPort && port <= kLastUdpPort
                              : std::ranges::find(kTcpPorts, port) != std::end(kTcpPorts);
}

void Poller::Clear() {
    sockets.clear();
    found.clear();
}

void Poller::Add(SOCKET socket, bool read, bool write) {
    if (read || write) {
        sockets.push_back({socket, static_cast<short>((read ? POLLRDNORM : 0) | (write ? POLLWRNORM : 0)), 0});
    }
}

void Poller::Wait(int milliseconds) {
    if (sockets.empty()) {
        Sleep(milliseconds);
        return;
    }
    if (WSAPoll(sockets.data(), static_cast<ULONG>(sockets.size()), milliseconds) <= 0) {
        return;
    }
    for (const WSAPOLLFD& s : sockets) {
        if (s.revents) {
            found[s.fd] = s.revents;
        }
    }
}

bool Poller::Readable(SOCKET socket) const { // or over, which reading it tells
    const auto at = found.find(socket);
    return at != found.end() && (at->second & (POLLRDNORM | POLLHUP | POLLERR));
}

bool Poller::Writable(SOCKET socket) const {
    const auto at = found.find(socket);
    return at != found.end() && (at->second & (POLLWRNORM | POLLHUP | POLLERR));
}

Tunnel::Tunnel(Steam& steam_, uint32_t connection_) : steam{steam_}, connection{connection_} {
    Send(Kind::Hello, 0, 0, reinterpret_cast<const uint8_t*>(kTunnelVersion), std::strlen(kTunnelVersion));
}

Tunnel::~Tunnel() {
    for (auto& [flow, stream] : streams) {
        closesocket(stream.socket);
    }
}

void Tunnel::AddStream(uint32_t flow, SOCKET socket, bool connected) {
    streams.emplace(flow, Stream{.socket = socket, .connected = connected});
}

void Tunnel::AddTo(Poller& poller) const {
    for (const auto& [flow, stream] : streams) {
        // What Steam has no room for yet stays with the program that sends it.
        poller.Add(stream.socket, stream.connected && !stream.read_all && waiting.empty(),
                   !stream.connected || !stream.out.empty());
    }
}

void Tunnel::Send(Kind kind, uint32_t flow, uint16_t port, const uint8_t* data, size_t size) {
    std::vector<uint8_t> message(kHeader + size);
    message[0] = static_cast<uint8_t>(kind);
    std::memcpy(&message[1], &flow, sizeof(flow));
    std::memcpy(&message[5], &port, sizeof(port));
    std::copy_n(data, size, message.begin() + kHeader);
    if (kind == Kind::Datagram) {
        steam.Send(connection, message, false); // lost when there is no room, as on any network
        return;
    }
    if (waiting.empty()) {
        if (steam.Send(connection, message, true) != SendResult::Full) {
            return; // sent, or the connection is over, which Steam reports
        }
    }
    waiting.push_back(std::move(message));
}

void Tunnel::Work(const Poller& poller) {
    while (!waiting.empty() && steam.Send(connection, waiting.front(), true) != SendResult::Full) {
        waiting.pop_front();
    }
    for (std::vector<std::vector<uint8_t>> messages; !(messages = steam.Receive(connection)).empty();) {
        for (const auto& message : messages) {
            OnMessage(message);
        }
    }
    std::erase_if(streams, [&](auto& entry) {
        if (WorkOn(entry.first, entry.second, poller)) {
            return false;
        }
        closesocket(entry.second.socket);
        return true;
    });
}

void Tunnel::OnMessage(const std::vector<uint8_t>& message) {
    if (message.size() < kHeader) {
        broken = true;
        return;
    }
    const auto kind = static_cast<Kind>(message[0]);
    uint32_t flow;
    uint16_t port;
    std::memcpy(&flow, &message[1], sizeof(flow));
    std::memcpy(&port, &message[5], sizeof(port));
    const uint8_t* const data = message.data() + kHeader;
    const size_t size = message.size() - kHeader;
    if (kind == Kind::Hello) {
        greeted = std::string_view{reinterpret_cast<const char*>(data), size} == kTunnelVersion;
        broken |= !greeted;
        return;
    }
    if (!greeted) {
        return;
    }
    if (kind == Kind::Datagram) {
        OnDatagram(flow, port, data, size);
        return;
    }
    const auto at = streams.find(flow);
    if (kind == Kind::Open) {
        if (at == streams.end()) {
            OnOpen(flow, port);
        }
    } else if (at == streams.end()) {
        return; // it ended here at the same time
    } else if (kind == Kind::Data && at->second.out.size() + size <= kMostWaiting) {
        at->second.out.insert(at->second.out.end(), data, data + size);
    } else if (kind == Kind::End) {
        at->second.other_ended = true;
    } else {
        // Closed at once instead of properly, as it was on the other PC.
        const linger abort{1, 0};
        setsockopt(at->second.socket, SOL_SOCKET, SO_LINGER, reinterpret_cast<const char*>(&abort), sizeof(abort));
        closesocket(at->second.socket);
        streams.erase(at);
    }
}

bool Tunnel::WorkOn(uint32_t flow, Stream& stream, const Poller& poller) {
    const auto lost = [&] {
        Send(Kind::Reset, flow, 0);
        return false;
    };
    if (!stream.connected) {
        if (!poller.Writable(stream.socket)) {
            return true;
        }
        int error = 0;
        socklen_t size = sizeof(error);
        getsockopt(stream.socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size);
        if (error) {
            return lost();
        }
        stream.connected = true;
    }
    if (!stream.out.empty()) {
        const int sent = send(stream.socket, reinterpret_cast<const char*>(stream.out.data()),
                              static_cast<int>(stream.out.size()), 0);
        if (sent > 0) {
            stream.out.erase(stream.out.begin(), stream.out.begin() + sent);
        } else if (WSAGetLastError() != WSAEWOULDBLOCK) {
            return lost();
        }
    }
    if (stream.other_ended && stream.out.empty() && !stream.told) {
        stream.told = true;
        shutdown(stream.socket, SD_SEND);
    }
    if (!stream.read_all && waiting.empty() && poller.Readable(stream.socket)) {
        uint8_t data[kChunk];
        const int size = recv(stream.socket, reinterpret_cast<char*>(data), sizeof(data), 0);
        if (size > 0) {
            Send(Kind::Data, flow, 0, data, size);
        } else if (size == 0) {
            stream.read_all = true;
            Send(Kind::End, flow, 0);
        } else if (WSAGetLastError() != WSAEWOULDBLOCK) {
            return lost();
        }
    }
    return !(stream.read_all && stream.told);
}
