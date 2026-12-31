#include "server.h"

// First: it includes Winsock's header before Windows'.
#include <httplib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <bcrypt.h>
#else
#include <sys/random.h>

#include "posix.h"
#endif
#include <nlohmann/json.hpp>

#include "game_link.h"
#include "play_stats.h"
#include "song_library.h"
#include "song_queue.h"
#include "vote.h"

namespace launcher::web {

namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr const wchar_t* kCompanion = L"RB4Native_companion.txt";
constexpr const char* kLevels[] = {"easy", "medium", "hard", "expert"};
constexpr const char* kInstruments[] = {"drums", "guitar", "bass", "vocals"};
constexpr size_t kKeyLength = 20;
// Letters and digits nobody mistakes for one another.
constexpr const char kKeyLetters[] = "abcdefghjkmnpqrstuvwxyz23456789";
constexpr size_t kKeyLetterCount = sizeof(kKeyLetters) - 1;

std::string Dump(const json& value) { return value.dump(-1, ' ', false, json::error_handler_t::replace); }

void Reply(httplib::Response& response, const json& value, int status = 200) {
  response.status = status;
  response.set_content(Dump(value), "application/json");
}

// {"ok": false, "why": word}; the page has a sentence for each word.
void Answer(httplib::Response& response, const Outcome& outcome) {
  Reply(response, {{"ok", outcome.ok()}, {"why", outcome.why}}, outcome.ok() ? 200 : 409);
}

template <size_t N>
bool OneOf(const std::string& word, const char* const (&words)[N]) {
  return std::any_of(std::begin(words), std::end(words), [&](const char* each) { return word == each; });
}

// A text of an object, "" when it has none there.
std::string TextIn(const json& object, const char* key) {
  if (!object.is_object()) return {};
  const auto it = object.find(key);
  return it != object.end() && it->is_string() ? it->get<std::string>() : std::string();
}

double NumberIn(const json& object, const char* key) {
  const auto it = object.find(key);
  return it != object.end() && it->is_number() ? it->get<double>() : 0.0;
}

bool TrueIn(const json& object, const char* key) {
  const auto it = object.find(key);
  return it != object.end() && it->is_boolean() && it->get<bool>();
}

// This PC, or an address of a private network (RFC 1918, link-local, and 100.64/10, the virtual networks').
bool IsNear(const std::string& address) {
  const std::string text = address.starts_with("::ffff:") ? address.substr(7) : address;
  in_addr ip{};
  if (inet_pton(AF_INET, text.c_str(), &ip) != 1) return text == "::1";
  const uint32_t a = ntohl(ip.s_addr);
  return (a >> 24) == 127 || (a >> 24) == 10 || (a >> 20) == 0xAC1 || (a >> 16) == 0xC0A8 || (a >> 16) == 0xA9FE ||
         (a >> 22) == (0x64400000 >> 22);
}

// Whether the browser asked for this PC by its address or its own name. Another site's name can be made to lead here:
// with the address alone (Setup::open), its page would then pass for this one.
bool IsThisPc(const httplib::Request& request) {
  std::string name = request.get_header_value("Host");
  if (const size_t port = name.rfind(':'); port != std::string::npos) name.resize(port);
  std::transform(name.begin(), name.end(), name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
  in_addr ip{};
  if (name == "localhost" || inet_pton(AF_INET, name.c_str(), &ip) == 1) return true;
  char own[256] = {};
#ifdef _WIN32
  DWORD size = sizeof(own);
  if (!GetComputerNameExA(ComputerNameDnsHostname, own, &size) || !size) return false;
#else
  if (gethostname(own, sizeof(own) - 1) != 0) return false;
  own[std::strcspn(own, ".")] = '\0';  // it may have its domain
  if (!own[0]) return false;
#endif
  std::string pc = own;
  std::transform(pc.begin(), pc.end(), pc.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
  return name == pc || name == pc + ".local";
}

// Without telling by its time how much of the key is right.
bool SameKey(const std::string& a, const std::string& b) {
  if (a.size() != b.size() || a.empty()) return false;
  unsigned char other = 0;
  for (size_t i = 0; i < a.size(); ++i) other |= static_cast<unsigned char>(a[i] ^ b[i]);
  return other == 0;
}

std::string CookieOf(const httplib::Request& request, const std::string& name) {
  const std::string all = request.get_header_value("Cookie");
  for (size_t at = 0; at < all.size();) {
    const size_t end = std::min(all.find(';', at), all.size());
    std::string one = all.substr(at, end - at);
    one.erase(0, std::min(one.find_first_not_of(' '), one.size()));
    if (one.starts_with(name + "=")) return one.substr(name.size() + 1);
    at = end + 1;
  }
  return {};
}

bool IsWord(const std::string& word) {
  return word.size() == kKeyLength && word.find_first_not_of(kKeyLetters) == std::string::npos;
}

// Letters nobody can guess; "" when the system gives no random numbers.
std::string RandomWord() {
  std::string word;
  while (word.size() < kKeyLength) {
    unsigned char bytes[64];
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
#else
    if (getrandom(bytes, sizeof(bytes), 0) != ssize_t(sizeof(bytes))) return {};
#endif
    for (const unsigned char byte : bytes) {
      // The same chance for each letter.
      if (byte < 256 / kKeyLetterCount * kKeyLetterCount && word.size() < kKeyLength) word += kKeyLetters[byte % kKeyLetterCount];
    }
  }
  return word;
}

// The browser's own name (vote.h); "" when it has none yet.
std::string DeviceOf(const httplib::Request& request) {
  const std::string device = CookieOf(request, "rb4_device");
  return IsWord(device) ? device : std::string();
}

const char* TypeOf(const std::string& name) {
  if (name.ends_with(".html")) return "text/html; charset=utf-8";
  if (name.ends_with(".css")) return "text/css; charset=utf-8";
  if (name.ends_with(".js")) return "text/javascript; charset=utf-8";
  if (name.ends_with(".ttf")) return "font/ttf";
  if (name.ends_with(".png")) return "image/png";
  if (name.ends_with(".svg")) return "image/svg+xml";
  return "application/octet-stream";
}

}  // namespace

struct Server::Impl {
  Host host;
  std::string key;

  mutable std::mutex mutex;
  Setup setup;
  bool game_running = false;
  fs::path logs;
  Status status = Status::kOff;
  std::string network;       // this PC's address
  uint64_t network_at = 0;
  uint64_t failed_at = 0;  // the port could not be used
  std::string companion;     // what the companion file says, as this program wrote it
  fs::path companion_file;
  std::shared_ptr<const Library> library = std::make_shared<Library>();
  bool library_read = false;
  People people;
  uint64_t people_at = 0, people_revision = 0;

  // What the page asked for that only the launcher's thread can do.
  std::deque<std::function<void()>> tasks;
  std::atomic<bool> closing{false};

  std::unique_ptr<httplib::Server> http;
  std::thread listening;
  std::thread reading;  // the songs
  std::atomic<bool> stop_reading{false};
  std::unique_ptr<GameLink> link;
  std::unique_ptr<SongQueue> queue;
  std::unique_ptr<PlayStats> stats;
  std::unique_ptr<Vote> vote;

  explicit Impl(Host given) : host(std::move(given)) {}

  ~Impl() {
    StopListening();
    StopReading();
    vote.reset();  // its thread uses the queue and the link
    link.reset();  // its thread calls the two others
    queue.reset();
    stats.reset();
    WriteCompanion({}, {});
  }

  void Log(const std::string& text) const { host.log("web: " + text); }

  // --- The key ---

  void ReadKey() {
    const fs::path file = host.data_dir / "web_key.txt";
    std::ifstream in(file);
    std::string word;
    in >> word;
    in.close();
    if (IsWord(word)) {
      key = word;
      return;
    }
    key = RandomWord();
    if (key.empty()) {
      Log("the system gave no random numbers: no key, the page stays closed");
      return;
    }
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (!WriteWhole(file, key + "\n")) Log("the key could not be kept: the devices will scan the QR code again next time");
  }

  // --- The QR code's file (RB4.exe's companion.cpp) ---

  // Writes it, or deletes the one this program wrote (an empty text).
  void WriteCompanion(const fs::path& file, const std::string& text) {
    if (file == companion_file && text == companion) return;
    std::error_code ec;
    if (!companion.empty() && (text.empty() || file != companion_file)) fs::remove(companion_file, ec);
    companion.clear();
    companion_file = file;
    if (text.empty()) return;
    if (WriteWhole(file, text)) {
      companion = text;
    } else {
      Log("the QR code's file could not be written");
    }
  }

  void KeepCompanion() {
    const bool shown = status == Status::kOn && game_running && setup.qr != "off" && !network.empty() && !logs.empty();
    if (!shown) {
      WriteCompanion({}, {});
      return;
    }
    WriteCompanion(logs / kCompanion, "address http://" + network + ":" + std::to_string(setup.port) + "/?k=" + key +
                                          "\nshow " + (setup.qr == "song" ? "song" : "pause") + "\ncorner " +
                                          setup.corner + "\nsize " + setup.size + "\n");
  }

  // --- Start and stop ---

  void StopListening() {
    closing = true;  // those that wait for the launcher's thread, this one, stop waiting
    if (http) http->stop();
    if (listening.joinable()) listening.join();
    http.reset();
    closing = false;
  }

  void StopReading() {
    stop_reading = true;
    if (reading.joinable()) reading.join();
    stop_reading = false;
  }

  void StartReading() {
    StopReading();
    reading = std::thread([this] {
      const auto start = std::chrono::steady_clock::now();
      auto read = ReadLibrary(host.exe_dir, host.title_id, host.source_name, stop_reading);
      if (stop_reading) return;
      const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
      Log(std::to_string(read->songs.size()) + " songs read in " + std::to_string(ms) + " ms");
      std::lock_guard lock(mutex);
      library = std::move(read);
      library_read = true;
    });
  }

  void Start() {
    if (key.empty()) ReadKey();
    if (!link) {
      stats = std::make_unique<PlayStats>([this](const std::string& text) { Log(text); });
      stats->SetPeople(people);
      queue = nullptr;
      link = std::make_unique<GameLink>([this] {
        if (SongQueue* const songs = queue.get()) songs->OnState();
        stats->OnState(link->Read(), *Songs());
      });
      queue = std::make_unique<SongQueue>(*link);
      vote = std::make_unique<Vote>([this](const std::string& song) { return PutFirst(song); });
      StartReading();
    }
    http = std::make_unique<httplib::Server>();
    http->new_task_queue = [] { return new httplib::ThreadPool(12); };
    http->set_keep_alive_max_count(1);  // a page left open does not hold a thread
    http->set_payload_max_length(256 * 1024);
    // One program a port: Windows would let two share it, and Linux with httplib's own choice (SO_REUSEPORT). There
    // SO_REUSEADDR only takes a port back whose last connections are not forgotten yet.
    http->set_socket_options([](socket_t socket) {
      const int yes = 1;
#ifdef _WIN32
      setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&yes), sizeof(yes));
#else
      setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#endif
    });
    Routes(*http);
    const bool bound = !key.empty() && http->bind_to_port("0.0.0.0", setup.port);
    if (!bound) {
      http.reset();
      if (status != Status::kFailed) Log("port " + std::to_string(setup.port) + " cannot be used");
      status = Status::kFailed;
      failed_at = GetTickCount64();
      return;
    }
    status = Status::kOn;
    Log("on, port " + std::to_string(setup.port));
    listening = std::thread([server = http.get()] { server->listen_after_bind(); });
  }

  // The launcher's profiles, as they are now.
  void ReadPeople() {
    people_at = GetTickCount64();
    People now = host.people();
    std::lock_guard lock(mutex);
    if (now == people) return;
    people = std::move(now);
    ++people_revision;
    if (stats) stats->SetPeople(people);
  }

  void Tick(const Setup& wanted, bool running, const fs::path& folder) {
    if (GetTickCount64() - people_at > 500 || running != game_running) ReadPeople();
    {
      std::unique_lock lock(mutex);
      const bool restart = wanted.on != setup.on || wanted.port != setup.port;
      game_running = running;
      logs = folder;
      setup = wanted;
      if (restart) {
        lock.unlock();
        StopListening();  // its threads take the lock
        lock.lock();
        if (status == Status::kOn) Log("off");
        status = Status::kOff;
        if (setup.on) Start();
        else if (vote) vote->End(vote->Read({}).id, false);  // nobody is left to vote
      }
      const uint64_t now = GetTickCount64();
      if (setup.on && status == Status::kFailed && now - failed_at > 5000) Start();  // the other program may be gone
      if (setup.on && (network.empty() || now - network_at > 15000)) {
        network_at = now;
        network = host.network_address();
      }
      KeepCompanion();
    }
    if (link) link->SetGame(wanted.on && running, folder);
    for (;;) {
      std::function<void()> task;
      {
        std::lock_guard lock(mutex);
        if (tasks.empty()) break;
        task = std::move(tasks.front());
        tasks.pop_front();
      }
      task();
      ReadPeople();  // it may have changed them
    }
  }

  // Runs `work` in the next Tick and waits for it; false when it did not come.
  bool OnLauncher(std::function<void()> work) {
    struct Wait {
      std::mutex mutex;
      std::condition_variable done;
      bool over = false, given_up = false;
    };
    const auto wait = std::make_shared<Wait>();
    {
      std::lock_guard lock(mutex);
      tasks.push_back([wait, work = std::move(work)] {
        std::lock_guard one(wait->mutex);
        if (wait->given_up) return;
        work();
        wait->over = true;
        wait->done.notify_all();
      });
    }
    host.wake();
    std::unique_lock lock(wait->mutex);
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!wait->over && !closing && std::chrono::steady_clock::now() < until) {
      wait->done.wait_for(lock, std::chrono::milliseconds(200));
    }
    wait->given_up = !wait->over;
    return wait->over;
  }

  // --- The page's questions ---

  std::shared_ptr<const Library> Songs() const {
    std::lock_guard lock(mutex);
    return library;
  }

  static json SongJson(const Library& songs, const std::string& name) {
    const Song* const song = songs.Find(name);
    if (!song) return {{"name", name}, {"title", name}, {"artist", ""}, {"length", 0}};
    return {{"name", name}, {"title", song->title}, {"artist", song->artist}, {"length", int64_t(song->length_ms)}};
  }

  json StateJson(const std::string& device) const {
    const auto songs = Songs();
    const GameLink::State state = link->Read();
    const SongQueue::View view = queue->Read();
    json out;
    People now_people;
    {
      std::lock_guard lock(mutex);
      out["game"] = !game_running ? "off" : !state.linked ? "silent" : "menus";
      out["language"] = setup.language;
      out["library"] = library_read ? library->revision : "";
      out["profiles"] = std::to_string(people_revision) + "." + std::to_string(stats->revision());
      now_people = people;
    }
    out["online"] = state.linked && TrueIn(state.game, "online");
    out["song"] = nullptr;
    out["places"] = json::array();
    if (state.linked) {
      if (const auto places = state.game.find("places"); places != state.game.end() && places->is_array()) out["places"] = *places;
      std::vector<std::string> homes;
      for (const json& place : out["places"]) {
        if (place.is_object() && TrueIn(place, "playing")) homes.push_back(TextIn(place, "home"));
      }
      for (json& place : out["places"]) {
        // Who the game's player is.
        const int player = place.is_object() ? int(NumberIn(place, "player")) : 0;
        if (player < 1 || player > 4) continue;
        const std::string home = TextIn(place, "home");
        Player who = now_people.Who(player, home, homes);
        // Whether they have it in the game: the launcher's choice then waits for its next start.
        place["in_game"] = !home.empty() && !who.profile.empty();
        place.erase("home");
        place["name"] = std::move(who.name);
        place["profile"] = std::move(who.profile);
      }
      const auto song = state.game.find("song");
      if (song != state.game.end() && song->is_object()) {
        out["game"] = "song";
        json now = SongJson(*songs, TextIn(*song, "name"));
        const bool paused = TrueIn(*song, "paused");
        double position = NumberIn(*song, "position");
        const double progress = NumberIn(*song, "progress");
        // The game's own idea of the length, when it has gone far enough to tell.
        if (progress > 0.02 && position > 0.0) now["length"] = int64_t(position / progress);
        if (!paused) position += double(GetTickCount64() - state.heard_at);
        now["position"] = int64_t(std::max(position, 0.0));
        now["paused"] = paused;
        now["over"] = TrueIn(*song, "over");
        now["menu_open"] = TrueIn(*song, "menu_open");
        now["quickplay"] = NumberIn(*song, "mode") == 1.0;
        out["song"] = std::move(now);
      }
    }
    json list = json::array(), coming = json::array();
    for (const std::string& name : view.songs) list.push_back(SongJson(*songs, name));
    for (const std::string& name : view.coming) coming.push_back(SongJson(*songs, name));
    out["queue"] = {{"revision", view.revision}, {"live", view.live}, {"songs", std::move(list)}, {"coming", std::move(coming)}};
    const Vote::View now = vote->Read(device);
    out["devices"] = now.devices;
    out["vote"] = nullptr;
    if (now.id) {
      json among = json::array();
      for (const auto& [name, votes] : now.songs) {
        among.push_back(SongJson(*songs, name));
        among.back()["votes"] = votes;
      }
      out["vote"] = {{"id", now.id}, {"left", now.left}, {"songs", std::move(among)}, {"voters", now.voters}, {"mine", now.mine}};
    }
    out["vote_result"] = nullptr;
    if (now.result.id) {
      out["vote_result"] = {{"id", now.result.id}, {"song", nullptr}, {"votes", now.result.votes}, {"drawn", now.result.drawn}, {"why", now.result.why}};
      if (!now.result.song.empty()) out["vote_result"]["song"] = SongJson(*songs, now.result.song);
    }
    return out;
  }

  // The profiles with what each played, who plays, and what a new profile can have.
  json ProfilesJson() const {
    People now;
    json out;
    {
      std::lock_guard lock(mutex);
      now = people;
      out["revision"] = std::to_string(people_revision) + "." + std::to_string(stats->revision());
    }
    const auto color = [](uint32_t value) {
      char text[8];
      std::snprintf(text, sizeof(text), "#%06x", unsigned(value & 0xFFFFFF));
      return std::string(text);
    };
    out["profiles"] = json::array();
    for (const Profile& profile : now.profiles) {
      json one = {{"id", profile.id}, {"name", profile.name}, {"color", color(profile.color)}, {"current", profile.current}};
      one["avatar"] = profile.photo.empty() ? "/web/avatar-" + profile.avatar + ".svg" : "/api/photo/" + profile.id;
      one["player"] = 0;
      for (size_t i = 0; i < now.players.size(); ++i) {
        if (now.players[i].profile == profile.id) one["player"] = i + 1;
      }
      one["songs"] = stats->SongsOf(profile.stats);
      out["profiles"].push_back(std::move(one));
    }
    out["avatars"] = now.avatars;
    out["colors"] = json::array();
    for (const uint32_t each : now.colors) out["colors"].push_back(color(each));
    return out;
  }

  // The places somebody plays from, as the game says.
  static int PlayersIn(const json& game) {
    const auto places = game.find("places");
    if (places == game.end() || !places->is_array()) return 0;
    return int(std::count_if(places->begin(), places->end(), [](const json& place) {
      const auto playing = place.is_object() ? place.find("playing") : place.end();
      return place.is_object() && playing != place.end() && playing->is_boolean() && playing->get<bool>();
    }));
  }

  // A command for the game, as the page asks: {"action", "place", "level", "instrument"}.
  Outcome Command(const json& asked) {
    const std::string action = TextIn(asked, "action"), level = TextIn(asked, "level"), instrument = TextIn(asked, "instrument");
    const int place = int(asked.is_object() ? NumberIn(asked, "place") : 0.0);
    const bool placed = place >= 1 && place <= 4;
    std::string line;
    if (action == "pause" || action == "resume") {
      line = action;
    } else if (action == "skip") {
      line = "paused skip";
    } else if (action == "difficulty" && placed && OneOf(level, kLevels)) {
      line = "paused difficulty " + std::to_string(place) + " " + level;
    } else if (action == "remove" && placed) {
      line = "paused remove " + std::to_string(place);
    } else if (action == "add" && placed && level.empty() && instrument.empty()) {
      line = "add " + std::to_string(place);
    } else if (action == "add" && placed && OneOf(level, kLevels) && OneOf(instrument, kInstruments)) {
      line = "add " + std::to_string(place) + " " + instrument + " " + level;
    } else {
      return {"not-a-command"};
    }
    const GameLink::State state = link->Read();
    if (!state.running) return {"no-game"};
    if (!state.linked) return {"silent"};
    if (const auto song = state.game.find("song"); song == state.game.end() || !song->is_object()) return {"not-in-song"};
    if (action == "remove" && PlayersIn(state.game) < 2) return {"last-player"};  // what the game does then is not known
    return link->Send(line);
  }

  Outcome ChangeQueue(const json& asked, bool whole) {
    const auto songs = Songs();
    if (!whole) {
      const std::string name = TextIn(asked, "song"), where = TextIn(asked, "where");
      if (!songs->Find(name)) return {"unknown-song"};
      if (where != "next" && where != "last") return {"not-a-command"};
      return queue->Add(name, where == "next");
    }
    const auto given = asked.is_object() ? asked.find("songs") : asked.end();
    if (!asked.is_object() || given == asked.end() || !given->is_array()) return {"not-a-command"};
    const SongQueue::View view = queue->Read();
    std::vector<std::string> names;
    for (const json& each : *given) {
      const std::string name = each.is_string() ? each.get<std::string>() : std::string();
      // One the files do not tell of may be there already: the game put it.
      if (!songs->Find(name) && std::find(view.songs.begin(), view.songs.end(), name) == view.songs.end()) return {"unknown-song"};
      names.push_back(name);
    }
    return queue->Replace(names, TextIn(asked, "revision"));
  }

  // The song that won the vote: the next one, whether it was in the queue or not. The vote's thread.
  Outcome PutFirst(const std::string& song) {
    Outcome outcome;
    for (int i = 0; i < 6; ++i) {
      // Between two songs the game takes nothing for a moment.
      if (i) std::this_thread::sleep_for(std::chrono::milliseconds(500));
      const SongQueue::View view = queue->Read();
      std::vector<std::string> names = view.songs;
      const auto at = std::find(names.begin(), names.end(), song);
      if (at == names.end()) {
        outcome = queue->Add(song, true);
      } else if (at == names.begin()) {
        return {};
      } else {
        std::rotate(names.begin(), at, at + 1);
        outcome = queue->Replace(names, view.revision);
      }
      if (outcome.why != "changed" && outcome.why != "setlist" && outcome.why != "song-over" && outcome.why != "not-in-song") break;
    }
    return outcome;
  }

  // {"action": "start", "songs", "seconds"}, "choose" and "propose" (the vote's "id", "song"), "end" ("id", "count").
  Outcome OnVote(const json& asked, const std::string& device) {
    const std::string action = TextIn(asked, "action"), song = TextIn(asked, "song");
    if (device.empty() || !asked.is_object()) return {"not-a-command"};
    const double number = NumberIn(asked, "id");
    const uint64_t id = number >= 1.0 && number < 9e15 ? uint64_t(number) : 0;
    const auto songs = Songs();
    if (action == "start") {
      const double seconds = NumberIn(asked, "seconds");
      const auto given = asked.find("songs");
      if (given == asked.end() || !given->is_array() || !(seconds >= 10.0 && seconds <= 600.0)) return {"not-a-command"};
      std::vector<std::string> names;
      for (const json& each : *given) {
        names.push_back(each.is_string() ? each.get<std::string>() : std::string());
        if (!songs->Find(names.back())) return {"unknown-song"};
      }
      const GameLink::State state = link->Read();
      if (state.linked && TrueIn(state.game, "online")) return {"online"};
      return vote->Start(names, uint64_t(seconds * 1000.0));
    }
    if (action == "choose") return vote->Choose(id, song, device);
    if (action == "propose") return songs->Find(song) ? vote->Propose(id, song, device) : Outcome{"unknown-song"};
    if (action == "end") return vote->End(id, TrueIn(asked, "count"));
    return {"not-a-command"};
  }

  // --- The routes ---

  // With the key, or without it when the player lets the address alone open the page.
  bool Allowed(const httplib::Request& request) const {
    if (SameKey(CookieOf(request, "rb4_key"), key)) return true;
    std::lock_guard lock(mutex);
    return setup.open && IsThisPc(request);
  }

  httplib::Server::HandlerResponse Allow(const httplib::Request& request, httplib::Response& response) {
    using enum httplib::Server::HandlerResponse;
    if (!IsNear(request.remote_addr)) {
      Reply(response, {{"why", "far"}}, 403);
      return Handled;
    }
    if (request.path == "/" && request.method == "GET") return Unhandled;  // the page checks by itself (below)
    if (request.path.starts_with("/web/") && request.method == "GET") return Unhandled;  // nothing of the player's
    if (!Allowed(request)) {
      Reply(response, {{"why", "no-key"}}, 401);
      return Handled;
    }
    // Another site cannot add this header: only the page changes anything.
    if (request.method != "GET" && request.method != "HEAD" && request.get_header_value("X-RB4") != "1") {
      Reply(response, {{"why", "no-key"}}, 403);
      return Handled;
    }
    return Unhandled;
  }

  void Routes(httplib::Server& server) {
    server.set_default_headers({{"X-Content-Type-Options", "nosniff"},
                                {"Referrer-Policy", "no-referrer"},
                                {"X-Frame-Options", "DENY"},
                                {"Cache-Control", "no-store"},
                                {"Content-Security-Policy",
                                 "default-src 'self'; img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'"}});
    server.set_pre_routing_handler([this](const httplib::Request& request, httplib::Response& response) { return Allow(request, response); });
    server.set_exception_handler([this](const httplib::Request& request, httplib::Response& response, std::exception_ptr error) {
      try {
        std::rethrow_exception(error);
      } catch (const std::exception& e) {
        Log(request.method + " " + request.path + ": " + e.what());
      } catch (...) {
        Log(request.method + " " + request.path + ": an error");
      }
      Reply(response, {{"why", "error"}}, 500);
    });

    // The page, with the key in its address the first time; it goes on with a cookie. Without either, a page that says
    // to scan the code, unless the address alone is enough. Both in the launcher's language.
    server.Get("/", [this](const httplib::Request& request, httplib::Response& response) {
      const bool given = SameKey(request.get_param_value("k"), key);
      if (given) {
        response.set_header("Set-Cookie", "rb4_key=" + key + "; Path=/; Max-Age=31536000; HttpOnly; SameSite=Strict");
      }
      const bool known = given || Allowed(request);
      std::string page = host.file(known ? "index.html" : "locked.html");
      constexpr std::string_view kLanguage = "{{language}}";
      if (const size_t at = page.find(kLanguage); at != std::string::npos) {
        std::lock_guard lock(mutex);
        page.replace(at, kLanguage.size(), setup.language);
      }
      response.status = known ? 200 : 401;
      response.set_content(page, TypeOf(".html"));
    });
    server.Get(R"(/web/([A-Za-z0-9_-]+\.[a-z0-9]+))", [this](const httplib::Request& request, httplib::Response& response) {
      const std::string name = request.matches[1];
      const std::string body = host.file(name);
      if (body.empty()) {
        Reply(response, {{"why", "not-found"}}, 404);
        return;
      }
      if (name.ends_with(".ttf")) response.set_header("Cache-Control", "max-age=604800");
      response.set_content(body, TypeOf(name));
    });

    server.Get("/api/state", [this](const httplib::Request& request, httplib::Response& response) {
      std::string device = DeviceOf(request);
      if (!device.empty()) {
        vote->Seen(device);
      } else if (device = RandomWord(); !device.empty()) {
        // It is there once it comes back with its name.
        response.set_header("Set-Cookie", "rb4_device=" + device + "; Path=/; Max-Age=31536000; HttpOnly; SameSite=Strict");
      }
      Reply(response, StateJson(device));
    });
    server.Get("/api/songs", [this](const httplib::Request&, httplib::Response& response) {
      const auto songs = Songs();
      response.set_content(songs->json.empty() ? "{\"revision\":\"\",\"songs\":[]}" : songs->json, "application/json");
    });
    const auto with_body = [this](auto work) {
      return [this, work](const httplib::Request& request, httplib::Response& response) {
        const json asked = json::parse(request.body, nullptr, false);
        if (asked.is_discarded()) {
          Answer(response, {"not-a-command"});
          return;
        }
        work(asked, response);
      };
    };
    server.Post("/api/command", with_body([this](const json& asked, httplib::Response& response) { Answer(response, Command(asked)); }));
    server.Post("/api/queue", with_body([this](const json& asked, httplib::Response& response) { Answer(response, ChangeQueue(asked, false)); }));
    server.Put("/api/queue", with_body([this](const json& asked, httplib::Response& response) { Answer(response, ChangeQueue(asked, true)); }));
    server.Post("/api/vote", [this](const httplib::Request& request, httplib::Response& response) {
      Answer(response, OnVote(json::parse(request.body, nullptr, false), DeviceOf(request)));
    });
    server.Get("/api/players", [this](const httplib::Request&, httplib::Response& response) {
      const auto read = std::make_shared<json>();
      if (!OnLauncher([this, read] { *read = host.read_players(); })) {
        Answer(response, {"busy"});
        return;
      }
      Reply(response, *read);
    });
    server.Put("/api/players", with_body([this](const json& asked, httplib::Response& response) {
      const double number = asked.is_object() ? NumberIn(asked, "player") : 0.0;
      if (!asked.is_object() || !asked.contains("who") || !asked["who"].is_string() ||
          (number != 1.0 && number != 2.0 && number != 3.0 && number != 4.0)) {
        Answer(response, {"not-a-command"});
        return;
      }
      const auto wrong = std::make_shared<std::string>();
      const bool done = OnLauncher([this, player = int(number), who = TextIn(asked, "who"), wrong] { *wrong = host.write_player(player, who); });
      Answer(response, {done ? *wrong : "busy"});
    }));
    server.Get("/api/profiles", [this](const httplib::Request&, httplib::Response& response) { Reply(response, ProfilesJson()); });
    server.Get(R"(/api/photo/([0-9A-Za-z]+))", [this](const httplib::Request& request, httplib::Response& response) {
      fs::path photo;
      {
        std::lock_guard lock(mutex);
        if (const Profile* const profile = people.Find(std::string(request.matches[1]))) photo = profile->photo;
      }
      std::ifstream in(photo, std::ios::binary);
      const std::string bytes = photo.empty() || !in ? std::string() : std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
      if (bytes.empty()) {
        Reply(response, {{"why", "not-found"}}, 404);
        return;
      }
      response.set_content(bytes, "image/png");
    });
    server.Post("/api/profiles", with_body([this](const json& asked, httplib::Response& response) {
      const auto wrong = std::make_shared<std::string>();
      const bool done = OnLauncher([this, asked, wrong] { *wrong = host.create_profile(asked); });
      Answer(response, {done ? *wrong : "busy"});
    }));
    server.Post("/api/songs/read", with_body([this](const json&, httplib::Response& response) {
      const bool done = OnLauncher([this] { StartReading(); });
      Answer(response, {done ? "" : "busy"});
    }));
  }
};

Server::Server(Host host) : impl_(std::make_unique<Impl>(std::move(host))) {}
Server::~Server() = default;

void Server::Tick(const Setup& setup, bool game_running, const std::filesystem::path& logs) {
  impl_->Tick(setup, game_running, logs);
}

void Server::ReadSongsAgain() {
  if (impl_->link) impl_->StartReading();
}

Status Server::status() const {
  std::lock_guard lock(impl_->mutex);
  return impl_->status;
}

std::string Server::Address() const {
  std::lock_guard lock(impl_->mutex);
  return "http://" + (impl_->network.empty() ? "127.0.0.1" : impl_->network) + ":" + std::to_string(impl_->setup.port);
}

std::string Server::LocalAddress() const {
  std::lock_guard lock(impl_->mutex);
  return "http://127.0.0.1:" + std::to_string(impl_->setup.port) + "/?k=" + impl_->key;
}

}  // namespace launcher::web
