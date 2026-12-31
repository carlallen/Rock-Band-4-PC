#include "game_link.h"

#include <chrono>
#include <memory>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fstream>

#include "posix.h"
#endif

namespace launcher::web {

namespace {

namespace fs = std::filesystem;

constexpr const wchar_t* kCommands = L"RB4Native_commands.txt";
constexpr const wchar_t* kState = L"RB4Native_state.json";
constexpr uint64_t kSilentMs = 4000;  // the game writes at least once a second

// A small file whole, while another program may be putting a new one in its place; "" when it is not there.
std::string ReadWhole(const fs::path& file) {
#ifdef _WIN32
  const HANDLE handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, 0, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return {};
  std::string text(0x20000, '\0');
  DWORD read = 0;
  if (!ReadFile(handle, text.data(), DWORD(text.size()), &read, nullptr)) read = 0;
  CloseHandle(handle);
  text.resize(read);
#else
  // The one that was there when it was opened, whole: a new one is renamed over it.
  std::ifstream in(file, std::ios::binary);
  if (!in) return {};
  std::string text(0x20000, '\0');
  in.read(text.data(), std::streamsize(text.size()));
  text.resize(size_t(in.gcount()));
#endif
  return text;
}

// A number of an object; 0 when it has none there.
uint64_t NumberIn(const nlohmann::json& object, const char* key) {
  if (!object.is_object()) return 0;
  const auto it = object.find(key);
  return it != object.end() && it->is_number_unsigned() ? it->get<uint64_t>() : 0;
}

}  // namespace

bool WriteWhole(const fs::path& file, const std::string& text) {
  fs::path beside = file;
  beside += L".new";
#ifdef _WIN32
  const HANDLE handle = CreateFileW(beside.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  const bool whole = WriteFile(handle, text.data(), DWORD(text.size()), &written, nullptr) && written == text.size();
  CloseHandle(handle);
  // The game may be reading the old one: a few tries.
  for (int i = 0; whole && i < 10; ++i) {
    if (MoveFileExW(beside.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    Sleep(10);
  }
  DeleteFileW(beside.c_str());
#else
  std::ofstream out(beside, std::ios::binary | std::ios::trunc);
  out.write(text.data(), std::streamsize(text.size()));
  out.close();
  if (out && posix::Replace(beside, file)) return true;
  std::error_code ec;
  fs::remove(beside, ec);
#endif
  return false;
}

GameLink::GameLink(std::function<void()> changed) : changed_(std::move(changed)) {
  // Numbers this program never gave before: the game may have been given some by the launcher before this one.
  next_id_ = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::system_clock::now().time_since_epoch()).count());
  thread_ = std::thread([this] { Run(); });
}

GameLink::~GameLink() {
  {
    std::lock_guard lock(mutex_);
    closing_ = true;
  }
  wake_.notify_all();
  thread_.join();
}

void GameLink::SetGame(bool running, const fs::path& folder) {
  std::lock_guard lock(mutex_);
  if (running == state_.running && folder == folder_) return;
  std::error_code ec;
  // The files of the game before, whether it is gone or this one starts.
  for (const fs::path& at : {folder_, folder}) {
    if (at.empty()) continue;
    fs::remove(at / kState, ec);
    fs::remove(at / kCommands, ec);
  }
  folder_ = folder;
  state_ = State{};
  state_.running = running;
  beat_ = 0;
  commands_changed_ = false;
  for (auto& [id, pending] : pending_) pending.until = 0;
  game_changed_ = true;
  wake_.notify_all();
}

GameLink::State GameLink::Read() const {
  std::lock_guard lock(mutex_);
  return state_;
}

void GameLink::Post(const std::string& command, std::function<void(const Outcome&)> done, int timeout_ms) {
  std::lock_guard lock(mutex_);
  pending_[++next_id_] = {command, GetTickCount64() + uint64_t(timeout_ms), std::move(done)};
  commands_changed_ = true;
  wake_.notify_all();
}

Outcome GameLink::Send(const std::string& command, int timeout_ms) {
  struct Wait {
    std::mutex mutex;
    std::condition_variable done;
    bool over = false;
    Outcome outcome;
  };
  const auto wait = std::make_shared<Wait>();
  Post(command,
       [wait](const Outcome& outcome) {
         std::lock_guard lock(wait->mutex);
         wait->outcome = outcome;
         wait->over = true;
         wait->done.notify_all();
       },
       timeout_ms);
  std::unique_lock lock(wait->mutex);
  // The link answers by itself when the time is over; a little more, in case it is busy.
  if (!wait->done.wait_for(lock, std::chrono::milliseconds(timeout_ms + 2000), [&] { return wait->over; })) {
    return {"no-answer"};
  }
  return wait->outcome;
}

bool GameLink::WriteCommands() {
  std::string text;
  for (const auto& [id, pending] : pending_) text += "#" + std::to_string(id) + " " + pending.command + "\n";
  return WriteWhole(folder_ / kCommands, text);
}

void GameLink::Finish(std::unique_lock<std::mutex>& lock, uint64_t id, const Outcome& outcome) {
  const auto it = pending_.find(id);
  if (it == pending_.end()) return;
  const auto done = std::move(it->second.done);
  pending_.erase(it);
  commands_changed_ = true;
  lock.unlock();
  if (done) done(outcome);
  lock.lock();
}

void GameLink::Run() {
  std::unique_lock lock(mutex_);
  while (!closing_) {
    // Often while the game is there; else only what comes.
    wake_.wait_for(lock, std::chrono::milliseconds(state_.running ? 100 : 1000), [this] { return closing_ || commands_changed_ || game_changed_; });
    if (closing_) break;
    const uint64_t now = GetTickCount64();
    bool changed = std::exchange(game_changed_, false);

    if (state_.running) {
      nlohmann::json said = nlohmann::json::parse(ReadWhole(folder_ / kState), nullptr, false);
      const uint64_t beat = NumberIn(said, "beat");
      if (beat && beat != beat_) {
        beat_ = beat;
        state_.linked = true;
        state_.game = std::move(said);
        state_.heard_at = now;
        changed = true;
      } else if (state_.linked && now - state_.heard_at > kSilentMs) {
        state_.linked = false;
        state_.game = nullptr;
        changed = true;
      }
    }

    // The answers, then the commands the game did not answer in time, or cannot.
    std::vector<std::pair<uint64_t, Outcome>> over;
    if (state_.linked && !pending_.empty()) {
      const auto results = state_.game.find("results");
      for (const auto& result : results != state_.game.end() ? *results : nlohmann::json::array()) {
        const uint64_t id = NumberIn(result, "id");
        if (!pending_.contains(id)) continue;
        const auto why = result.find("why");
        over.push_back({id, {why != result.end() && why->is_string() ? why->get<std::string>() : std::string()}});
      }
    }
    for (const auto& [id, pending] : pending_) {
      if (!state_.running) {
        over.push_back({id, {"no-game"}});
      } else if (now >= pending.until) {
        over.push_back({id, {state_.linked ? "no-answer" : "no-game"}});
      }
    }
    if (changed) {
      lock.unlock();
      if (changed_) changed_();
      lock.lock();
    }
    for (const auto& [id, outcome] : over) Finish(lock, id, outcome);
    if (commands_changed_ && state_.running) {
      commands_changed_ = false;
      if (!WriteCommands()) {
        std::vector<uint64_t> ids;
        for (const auto& [id, pending] : pending_) ids.push_back(id);
        for (const uint64_t id : ids) Finish(lock, id, {"not-written"});
        commands_changed_ = false;
      }
    } else {
      commands_changed_ = commands_changed_ && !pending_.empty();
    }
  }
  // Closing: nobody waits for ever.
  std::vector<uint64_t> ids;
  for (const auto& [id, pending] : pending_) ids.push_back(id);
  for (const uint64_t id : ids) Finish(lock, id, {"no-game"});
}

}  // namespace launcher::web
