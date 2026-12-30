// A stand-in for Valve's libsteam_api.so, for tests: see README.md. Only what src/steam.cpp asks for.
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include "steam_abi.h"

#define API extern "C" __attribute__((visibility("default")))

namespace {

struct Connection {
    int socket;
    uint64_t other;
    uint32_t listener;
    bool accepted;
};

uint64_t g_me = 0;
std::filesystem::path g_folder;
std::set<uint64_t> g_friends;
int g_listener = -1;
uint32_t g_last = 0;
std::map<uint32_t, Connection> g_connections;
std::deque<SteamConnectionChanged> g_events;
SteamConnectionChanged g_event;
int g_self;

std::filesystem::path File(uint64_t id, const std::string& what) { return g_folder / (std::to_string(id) + "." + what); }

sockaddr_un SocketOf(uint64_t id) {
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    File(id, "socket").string().copy(address.sun_path, sizeof(address.sun_path) - 1);
    return address;
}

void Event(uint32_t id, ConnectionState state, const char* reason = "") {
    const Connection& connection = g_connections[id];
    SteamConnectionChanged event{};
    event.connection = id;
    event.info.remote.type = 16;
    event.info.remote.size = 8;
    event.info.remote.steam_id = connection.other;
    event.info.listen_socket = connection.listener;
    event.info.state = static_cast<int>(state);
    std::strncpy(event.info.end_debug, reason, 127);
    g_events.push_back(event);
}

int Transfer(uint32_t id, const void* data, size_t size) {
    const auto at = g_connections.find(id);
    if (at == g_connections.end()) {
        return 3; // k_EResultNoConnection
    }
    if (send(at->second.socket, data, size, MSG_DONTWAIT | MSG_NOSIGNAL) >= 0) {
        return kResultOk;
    }
    return errno == EAGAIN ? kResultLimitExceeded : 3;
}

} // namespace

API int SteamAPI_InitFlat(char* error) {
    const char* const folder = std::getenv("FAKE_STEAM_DIR");
    const char* const id = std::getenv("FAKE_STEAM_ID");
    if (!folder || !id) {
        std::strcpy(error, "The stand-in needs FAKE_STEAM_DIR and FAKE_STEAM_ID.");
        return 1;
    }
    g_folder = folder;
    g_me = std::strtoull(id, nullptr, 10);
    const char* const friends = std::getenv("FAKE_STEAM_FRIENDS");
    std::istringstream list(friends ? friends : "");
    for (std::string number; std::getline(list, number, ',');) {
        g_friends.insert(std::strtoull(number.c_str(), nullptr, 10));
    }
    return 0;
}
API void SteamAPI_ISteamFriends_ClearRichPresence(void*) {
    std::error_code ec;
    std::filesystem::remove(File(g_me, "rb4pc_online"), ec);
    std::filesystem::remove(File(g_me, "rb4pc_guests"), ec);
}
API void SteamAPI_Shutdown() {}
API int SteamAPI_GetHSteamPipe() { return 1; }
API void SteamAPI_ManualDispatch_Init() {}
API void SteamAPI_ManualDispatch_RunFrame(int) {
    if (g_listener >= 0) {
        for (int client; (client = accept4(g_listener, nullptr, nullptr, SOCK_CLOEXEC)) >= 0;) {
            uint64_t other = 0;
            recv(client, &other, sizeof(other), 0); // the one who connects says who they are
            g_connections[++g_last] = {client, other, 1, false};
            Event(g_last, ConnectionState::Connecting);
        }
    }
    for (auto& [id, connection] : g_connections) {
        char byte;
        const ssize_t size = recv(connection.socket, &byte, 1, MSG_PEEK | MSG_DONTWAIT);
        if (!connection.accepted && !connection.listener && size > 0) { // the host's yes
            recv(connection.socket, &byte, 1, 0);
            connection.accepted = true;
            Event(id, ConnectionState::Connected);
        } else if ((size == 0 || (size < 0 && errno != EAGAIN)) && connection.other) {
            Event(id, ConnectionState::ClosedByPeer, "The other side closed it.");
            connection.other = 0; // once
        }
    }
}
API bool SteamAPI_ManualDispatch_GetNextCallback(int, SteamCallback* callback) {
    if (g_events.empty()) {
        return false;
    }
    g_event = g_events.front();
    g_events.pop_front();
    *callback = {1, kConnectionStatusChanged, reinterpret_cast<uint8_t*>(&g_event), sizeof(g_event)};
    return true;
}
API void SteamAPI_ManualDispatch_FreeLastCallback(int) {}

API void* SteamAPI_SteamUser_v023() { return &g_self; }
API void* SteamAPI_SteamFriends_v017() { return &g_self; }
API void* SteamAPI_SteamNetworkingSockets_SteamAPI_v012() { return &g_self; }
API void* SteamAPI_SteamNetworkingUtils_SteamAPI_v004() { return &g_self; }

API uint64_t SteamAPI_ISteamUser_GetSteamID(void*) { return g_me; }
API bool SteamAPI_ISteamUser_BLoggedOn(void*) { return true; }
API int SteamAPI_ISteamFriends_GetFriendCount(void*, int) { return static_cast<int>(g_friends.size()); }
API uint64_t SteamAPI_ISteamFriends_GetFriendByIndex(void*, int index, int) { return *std::next(g_friends.begin(), index); }
API bool SteamAPI_ISteamFriends_HasFriend(void*, uint64_t id, int) { return g_friends.contains(id); }
API const char* SteamAPI_ISteamFriends_GetFriendPersonaName(void*, uint64_t id) {
    static std::string name;
    name = "Player" + std::to_string(id);
    return name.c_str();
}
API int SteamAPI_ISteamFriends_GetPersonaState(void*) { return std::getenv("FAKE_STEAM_INVISIBLE") ? 7 : 1; }
API bool SteamAPI_ISteamFriends_GetFriendGamePlayed(void*, uint64_t, SteamFriendGame* game) {
    *game = {480, 0, 0, 0, 0};
    return true;
}
API bool SteamAPI_ISteamFriends_SetRichPresence(void*, const char* key, const char* value) {
    if (std::getenv("FAKE_STEAM_INVISIBLE")) {
        return true; // nobody sees it
    }
    std::error_code ec;
    if (*value) {
        std::ofstream(File(g_me, key)) << value;
    } else {
        std::filesystem::remove(File(g_me, key), ec);
    }
    return true;
}
API const char* SteamAPI_ISteamFriends_GetFriendRichPresence(void*, uint64_t id, const char* key) {
    static std::string value;
    value.clear();
    // Only of one who is there: a killed program leaves its files.
    const sockaddr_un address = SocketOf(id);
    const int probe = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    const bool there = bind(probe, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0;
    close(probe);
    if (!there) {
        std::error_code ec;
        std::filesystem::remove(address.sun_path, ec);
        return "";
    }
    std::ifstream(File(id, key)) >> value;
    return value.c_str();
}
API void SteamAPI_ISteamFriends_RequestFriendRichPresence(void*, uint64_t) {}
API void SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess(void*) {}

API uint32_t SteamAPI_ISteamNetworkingSockets_CreateListenSocketP2P(void*, int, int, const void*) {
    const sockaddr_un address = SocketOf(g_me);
    unlink(address.sun_path);
    g_listener = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return bind(g_listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0 && listen(g_listener, 8) == 0;
}
API uint32_t SteamAPI_ISteamNetworkingSockets_ConnectP2P(void*, const SteamIdentity& identity, int, int, const void*) {
    const sockaddr_un address = SocketOf(identity.steam_id);
    const int client = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (identity.type != 16 || identity.size != 8 ||
        connect(client, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        close(client);
        return 0;
    }
    send(client, &g_me, sizeof(g_me), MSG_NOSIGNAL);
    g_connections[++g_last] = {client, identity.steam_id, 0, false};
    return g_last;
}
API int SteamAPI_ISteamNetworkingSockets_AcceptConnection(void*, uint32_t id) {
    g_connections[id].accepted = true;
    const int result = Transfer(id, "y", 1);
    Event(id, ConnectionState::Connected);
    return result;
}
API bool SteamAPI_ISteamNetworkingSockets_CloseConnection(void*, uint32_t id, int, const char*, bool) {
    const auto at = g_connections.find(id);
    if (at == g_connections.end()) {
        return false;
    }
    close(at->second.socket);
    g_connections.erase(at);
    return true;
}
API int SteamAPI_ISteamNetworkingSockets_SendMessageToConnection(void*, uint32_t id, const void* data, uint32_t size, int, int64_t*) {
    return Transfer(id, data, size);
}
API int SteamAPI_ISteamNetworkingSockets_ReceiveMessagesOnConnection(void*, uint32_t id, SteamMessage** messages, int most) {
    const auto at = g_connections.find(id);
    int count = 0;
    while (at != g_connections.end() && at->second.accepted && count < most) {
        static char data[1 << 20];
        const ssize_t size = recv(at->second.socket, data, sizeof(data), MSG_DONTWAIT);
        if (size <= 0) {
            break;
        }
        auto* const message = new SteamMessage{};
        message->data = std::malloc(static_cast<size_t>(size));
        std::memcpy(message->data, data, static_cast<size_t>(size));
        message->size = static_cast<int>(size);
        message->connection = id;
        messages[count++] = message;
    }
    return count;
}
API void SteamAPI_SteamNetworkingMessage_t_Release(SteamMessage* message) {
    std::free(message->data);
    delete message;
}
