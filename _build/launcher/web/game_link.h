// The web page and the running game: two files in the folder of RB4.log, one each way (RB4.exe's game_actions.cpp).
//
//   RB4Native_commands.txt   the commands not answered yet, a line each: "#17 pause". The game runs each number once.
//   RB4Native_state.json     what the game says, written again when it changes and at least once a second: its screen,
//                            the song, the four places, the setlist, and what became of the last commands.
//
// The game says nothing when it was started with the web page off. Both files go with the game.

#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

namespace launcher::web {

// What became of a command: `why` is "" when the game did it, else one word (the game's, or "no-game", "no-answer",
// "not-written").
struct Outcome {
  std::string why;
  bool ok() const { return why.empty(); }
};

class GameLink {
 public:
  // `changed`: called after each new state, on the link's own thread.
  explicit GameLink(std::function<void()> changed);
  ~GameLink();

  // The game runs, with its log in `folder`; or it does not.
  void SetGame(bool running, const std::filesystem::path& folder);

  struct State {
    bool running = false;   // the game's program runs
    bool linked = false;    // and it answers
    nlohmann::json game;    // what it said last, when linked; else null
    uint64_t heard_at = 0;  // GetTickCount64
  };
  State Read() const;

  // Gives the game a command and waits for its answer. Any thread but the link's own.
  Outcome Send(const std::string& command, int timeout_ms = 5000);
  // The same without waiting: `done` is called with the outcome, on the link's own thread.
  void Post(const std::string& command, std::function<void(const Outcome&)> done, int timeout_ms = 5000);

 private:
  struct Pending {
    std::string command;
    uint64_t until = 0;
    std::function<void(const Outcome&)> done;
  };

  void Run();
  // With the lock held.
  bool WriteCommands();
  void Finish(std::unique_lock<std::mutex>& lock, uint64_t id, const Outcome& outcome);

  std::function<void()> changed_;
  mutable std::mutex mutex_;
  std::condition_variable wake_;
  bool closing_ = false;
  std::filesystem::path folder_;
  State state_;
  uint64_t beat_ = 0;
  uint64_t next_id_ = 0;
  std::map<uint64_t, Pending> pending_;
  bool commands_changed_ = false;
  bool game_changed_ = false;  // SetGame: told of by the link's own thread
  std::thread thread_;
};

// Writes a whole file: beside it first, then in its place, so that nobody reads half of it. False when it could not.
bool WriteWhole(const std::filesystem::path& file, const std::string& text);

}  // namespace launcher::web
