// The host's side of playing through Steam: lets Steam friends reach the RB4PC Online server on this PC,
// and nothing else on it.
//     steam_host [--check | --yield[=<seconds>]] [--until-input-closes]
// --check only says whether Steam can be used. --yield: ends when a friend hosts too and is the one to join
// (looked for only after that many seconds). While this PC's game runs or friends are connected, the player is asked.
#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>
#include <string_view>
#include <thread>
#include "tunnel.h"
#ifdef _WIN32
#include <tlhelp32.h>
#else
#include <sys/un.h>
#include <filesystem>
#endif

namespace {

// The server sees friends at this address. It is this PC, but not the address its own games use, so the
// server can tell them apart (isThisPc in server/network.mjs).
constexpr const char* kFriendsAddress = "127.0.0.4";
constexpr const char* kServerAddress = "127.0.0.1";
constexpr auto kIdle = std::chrono::minutes{2};

SOCKET ToServer(int type, uint16_t port) {
    const SOCKET socket = OpenSocket(type);
    const sockaddr_in from = Address(kFriendsAddress, 0);
    const sockaddr_in to = Address(kServerAddress, port);
    bind(socket, reinterpret_cast<const sockaddr*>(&from), sizeof(from));
    connect(socket, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
    return socket;
}

class HostTunnel final : public Tunnel {
public:
    using Tunnel::Tunnel;
    ~HostTunnel() override {
        for (auto& [flow, game] : games) {
            closesocket(game.socket);
        }
    }

    void AddTo(Poller& poller) const override {
        Tunnel::AddTo(poller);
        for (const auto& [flow, game] : games) {
            poller.Add(game.socket, true, false);
        }
    }

    void Work(const Poller& poller) override {
        Tunnel::Work(poller);
        const auto now = Clock::now();
        std::erase_if(games, [&](auto& entry) {
            auto& [flow, game] = entry;
            uint8_t data[2048];
            for (int size; poller.Readable(game.socket) &&
                           (size = recv(game.socket, reinterpret_cast<char*>(data), sizeof(data), 0)) >= 0;) {
                game.used = now;
                Send(Kind::Datagram, flow, game.port, data, size);
            }
            if (now - game.used < kIdle) {
                return false;
            }
            closesocket(game.socket);
            return true;
        });
    }

private:
    struct Game {
        SOCKET socket;
        uint16_t port;
        Clock::time_point used;
    };
    std::map<uint32_t, Game> games;

    void OnOpen(uint32_t flow, uint16_t port) override {
        if (IsServerPort(SOCK_STREAM, port)) {
            AddStream(flow, ToServer(SOCK_STREAM, port), false);
        } else {
            Send(Kind::Reset, flow, 0);
        }
    }

    void OnDatagram(uint32_t flow, uint16_t port, const uint8_t* data, size_t size) override {
        auto at = games.find(flow);
        if (at == games.end()) {
            if (!IsServerPort(SOCK_DGRAM, port) || games.size() >= 32) {
                return;
            }
            at = games.emplace(flow, Game{ToServer(SOCK_DGRAM, port), port, {}}).first;
        }
        at->second.used = Clock::now();
        send(at->second.socket, reinterpret_cast<const char*>(data), static_cast<int>(size), 0);
    }
};

#ifdef _WIN32
bool GameRuns() {
    PROCESSENTRY32 program{};
    program.dwSize = sizeof(program);
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    bool runs = false;
    for (BOOL more = Process32First(all, &program); more && !runs; more = Process32Next(all, &program)) {
        runs = _stricmp(program.szExeFile, "RB4.exe") == 0;
    }
    CloseHandle(all);
    return runs;
}

// Whether another steam_host hosts for this Steam account. This one is marked until it ends.
bool HostsAlready(uint64_t id) {
    CreateMutexA(nullptr, FALSE, ("Local\\rb4pc_steam_host_" + std::to_string(id)).c_str());
    return GetLastError() == ERROR_ALREADY_EXISTS;
}
#else
constexpr int IDYES = 6, IDNO = 7;

bool GameRuns() {
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator("/proc", ec)) {
        const std::string name = entry.path().filename().string();
        if (name.find_first_not_of("0123456789") != std::string::npos) {
            continue;
        }
        const std::string program = std::filesystem::read_symlink(entry.path() / "exe", ec).filename().string();
        if (!ec && (program == "RB4" || program == "RB4 (deleted)")) { // the latter: replaced by an update while it runs
            return true;
        }
    }
    return false;
}

// Whether another steam_host hosts for this Steam account. This one is marked until it ends, however it ends: the
// name is not a file (it starts with a zero).
bool HostsAlready(uint64_t id) {
    const std::string name = "rb4pc_steam_host_" + std::to_string(id);
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    name.copy(address.sun_path + 1, sizeof(address.sun_path) - 1);
    const int mark = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    return bind(mark, reinterpret_cast<const sockaddr*>(&address),
                static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + 1 + name.size())) != 0 && errno == EADDRINUSE;
}
#endif

struct OtherHost {
    uint64_t id;
    bool better; // this PC is the one to move
};

// The friends who host too. Of two hosts the one without guests moves, else the one whose SteamID is higher: the same
// rule on both PCs, so one of them stays. A player who is invisible in Steam always moves: the friends do not see them.
std::vector<OtherHost> OtherHosts(const Steam& steam, bool guests) {
    std::vector<OtherHost> hosts;
    const bool invisible = steam.Invisible();
    for (const uint64_t id : steam.Friends()) {
        if (steam.AnnouncedBy(id, kPresenceKey).empty()) {
            continue;
        }
        const bool theirs = !steam.AnnouncedBy(id, kGuestsKey).empty();
        hosts.push_back({id, invisible || (theirs == guests ? id < steam.MyId() : theirs)});
    }
    return hosts;
}

// Asks in the launcher; in a box when it does not run this. Friends' connections do not wait for it.
constexpr int kAsking = -1, kNobodyAsked = 0;
std::atomic<int> g_answer = kNobodyAsked; // IDYES or IDNO

void Ask(const std::string& question, uint64_t host, const std::string& name) {
    g_answer = kAsking;
#ifndef _WIN32
    AskLauncher(question, {{host, "Join " + name}}); // the launcher only: there is no box
#else
    if (Hidden()) {
        AskLauncher(question, {{host, "Join " + name}});
        return;
    }
    std::thread([text = Wide(question)] {
        g_answer = MessageBoxW(nullptr, text.c_str(), L"Rock Band 4 online", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) == IDYES ? IDYES : IDNO;
    }).detach();
#endif
}

} // namespace

int main(int count, char** args) {
    PrepareProgram();
    const auto given = [&](std::string_view option) { return std::find(args + 1, args + count, option) != args + count; };
    if (given("--until-input-closes")) {
        QuitWithInput();
    }
    std::string why;
    const auto steam = Steam::Start(why);
    const bool check = given("--check");
    const auto option = std::find_if(args + 1, args + count, [](std::string_view arg) { return arg.starts_with("--yield"); });
    const bool yield = option != args + count;
    const int yield_after = yield && (*option)[7] == '=' ? std::atoi(*option + 8) : 0;
    if (check) {
        Say(steam ? "Steam works: signed in as " + steam->NameOf(steam->MyId()) + "." : why);
        return steam ? 0 : 1;
    }
    if (!steam) {
        return Fail(why);
    }
    if (HostsAlready(steam->MyId())) {
        return Fail("This PC is hosting through Steam already.");
    }
    if (!steam->Listen() || !steam->Announce(kPresenceKey, kTunnelVersion)) {
        return Fail("Steam did not let this PC host.");
    }
    Say("Hosting through Steam as " + steam->NameOf(steam->MyId()) +
        ". Your Steam friends can join, and nobody else." + (Hidden() ? "" : " Keep this window open."));

    std::map<uint32_t, std::unique_ptr<HostTunnel>> players;
    Poller poller;
    Clock::time_point look_at = Clock::now() + std::chrono::seconds{yield_after};
    bool guests = false;
    std::set<uint64_t> told; // the hosts that the player knows of
    uint64_t asked = 0;      // the one the box is about, or that was said yes to
    bool leaving = false;    // to them, once the game is closed
    bool invisible = false;
    while (!g_quit) {
        if (guests == players.empty()) {
            guests = !guests;
            steam->Announce(kGuestsKey, guests ? "1" : "");
        }
        if (yield && Clock::now() >= look_at) {
            look_at = Clock::now() + std::chrono::seconds{1};
            if (const bool before = std::exchange(invisible, steam->Invisible()); invisible && !before) {
                Say("You are invisible in Steam: friends cannot find you, but this PC joins them when they go online.");
            }
            if (Hidden() && g_answer == kAsking && !leaving) {
                if (const auto given_answer = TakeAnswer()) {
                    g_answer = *given_answer == asked ? IDYES : IDNO;
                }
            }
            const std::vector<OtherHost> others = OtherHosts(*steam, guests);
            std::erase_if(told, [&](uint64_t id) { // gone: said again when they are back
                return std::none_of(others.begin(), others.end(), [&](const OtherHost& other) { return other.id == id; });
            });
            if (Hidden() && g_answer == kAsking && !leaving && !told.contains(asked)) { // whom it is about is gone
                AskLauncher("", {});
                g_answer = kNobodyAsked;
            }
            const auto join = [&](uint64_t id) {
                Say(steam->NameOf(id) + " is online too. Joining them (" + std::to_string(id) + ").");
                return kGoOn;
            };
            const int answer = g_answer;
            if (answer == IDYES) {
                if (!GameRuns()) {
                    return join(asked);
                }
                g_answer = kAsking; // no other question until then
                Say("Close Rock Band 4, wait for \"You are online with\" here, then press Play again.");
                Notice("Close Rock Band 4 to join " + steam->NameOf(asked) + ". Then press Play again in the launcher.");
                leaving = true;
            } else if (answer == IDNO) {
                g_answer = kNobodyAsked;
            }
            if (leaving && !GameRuns()) {
                return join(asked);
            }
            for (const OtherHost& other : others) {
                const std::string name = steam->NameOf(other.id);
                if (!other.better) {
                    if (told.insert(other.id).second) {
                        Say(name + " is online too. Their PC joins yours, or asks them to.");
                        Notice(name + " is online too. Their PC joins yours, or asks them to.");
                    }
                } else if (!guests && !GameRuns() && g_answer == kNobodyAsked) {
                    return join(other.id);
                } else if (g_answer == kNobodyAsked && told.insert(other.id).second) {
                    asked = other.id;
                    Say(name + " is online too, but not with you.");
                    const bool playing = GameRuns(); // the launcher is behind the game: it asks once that is closed
                    if (playing && Hidden()) {
                        Notice(name + " is online too, but not with you. Close Rock Band 4 to join them: the launcher asks.");
                    }
                    Ask(name + " is playing online too, but not with you. Join them?" +
                            (playing && !Hidden() ? " Yes: close Rock Band 4 when it suits you. This PC then joins them, and you press Play again." : "") +
                            (guests ? " Friends who are with you now come along only if " + name + " is their Steam friend too." : ""),
                        other.id, name);
                }
            }
        }
        for (const ConnectionEvent& event : steam->Poll()) {
            const std::string name = steam->NameOf(event.steam_id);
            if (event.state == ConnectionState::Connecting && event.incoming) {
                if (!steam->IsFriend(event.steam_id)) {
                    Say(name + " is not your Steam friend, so they were not let in.");
                    steam->Close(event.connection, "The host is not your Steam friend.");
                } else if (!steam->Accept(event.connection)) {
                    steam->Close(event.connection, "The connection could not be accepted.");
                }
            } else if (event.state == ConnectionState::Connected) {
                players.emplace(event.connection, std::make_unique<HostTunnel>(*steam, event.connection));
                Say(name + " is connected through Steam.");
                Notice(name + " is online with you. Open the online menu in the game to play together.");
            } else if (event.state == ConnectionState::ClosedByPeer ||
                       event.state == ConnectionState::ProblemDetectedLocally) {
                if (players.erase(event.connection)) {
                    Say(name + " is no longer connected. " + event.reason);
                }
                steam->Close(event.connection, "");
            }
        }
        poller.Clear();
        for (const auto& [connection, player] : players) {
            player->AddTo(poller);
        }
        poller.Wait(players.empty() ? 50 : 1);
        std::erase_if(players, [&](const auto& entry) {
            entry.second->Work(poller);
            if (!entry.second->Broken()) {
                return false;
            }
            Say("A friend's connection was closed: their package may be of another version.");
            steam->Close(entry.first, "The two sides do not understand each other. Get a new package from your friend.");
            return true;
        });
    }
    for (const auto& [connection, player] : players) {
        steam->Close(connection, "The host stopped hosting.");
    }
    return 0;
}
