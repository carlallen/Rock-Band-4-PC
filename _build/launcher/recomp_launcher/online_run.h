#pragma once

// Online play (online\online.cmd, on Linux online/online.sh; client/online.mjs) runs without a window while the Online tab's switch is on: what it
// and the programs it starts say goes to logs\online.log, which the tab shows. RB4_ONLINE_HIDDEN tells them that nobody
// can see or answer them. It ends with the launcher, or when Stop() makes userdata\online\stop.

#include <chrono>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include "posix.h"
#endif

namespace launcher {

// The Online switch's script in online\.
#ifdef _WIN32
inline constexpr const wchar_t* kOnlineScript = L"online.cmd";
#else
inline constexpr const wchar_t* kOnlineScript = L"online.sh";
#endif

class OnlineRun {
 public:
  // Runs a script of `exe_dir`'s online\ (one at a time). False, with why in Lines(), when it cannot be started.
  bool Start(const std::filesystem::path& exe_dir, const wchar_t* script);
  void Stop();
  // Ends it now, and waits for that: the launcher closes, or a new version takes its place in the same process, whose
  // number tells online.mjs that the launcher is still there. On Windows it sees the launcher's end by itself.
  void End();
  bool Running();
  bool Stopping() const { return stopping_; }
  // What the last one has said, the newest last; read again at most twice a second.
  const std::vector<std::string>& Lines();
  // What Steam's programs ask the player (client/online.mjs's `ask`): the question, and the choices with their numbers.
  // Empty when nothing is asked; read again at most twice a second.
  struct Question {
    std::string text;
    std::vector<std::pair<std::string, std::string>> choices;  // number, name
  };
  const Question& Asked();
  void Answer(const std::string& number);  // a choice's, or "0" for none
  // The user folder the game goes online with (RB4_USER_DIR), once this PC is online; else empty.
  std::filesystem::path Ready();

 private:
#ifdef _WIN32
  void* process_ = nullptr;  // a HANDLE; kept until it has ended
#else
  posix::Child process_;
  bool running_ = false;
#endif
  bool stopping_ = false;
  std::filesystem::path log_, stop_file_, ready_file_;
  std::vector<std::string> lines_;
  std::chrono::steady_clock::time_point read_at_{}, asked_at_{};
  Question question_;
};

}  // namespace launcher
