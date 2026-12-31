// A vote for the next song, by the devices that have the web page open: a few songs, one vote for each device, a time.
// The song that wins goes first in the queue (song_queue.h). The game knows nothing of it.
//
// A device is a browser: the server gives it a name of its own in a cookie. It is there while its page asks for the
// state, which it does each second when it is on the screen.

#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "game_link.h"

namespace launcher::web {

class Vote {
 public:
  static constexpr size_t kFewest = 2, kMost = 6;  // songs
  static constexpr uint64_t kThere = 10000;        // ms without a question: the device has left
  static constexpr uint64_t kLast = 5000;          // ms left once every device has voted
  static constexpr uint64_t kTold = 30000;         // ms the result is shown

  // `give` puts the song that won first in the queue. Called on the vote's own thread.
  explicit Vote(std::function<Outcome(const std::string&)> give);
  ~Vote();

  // The device asked for the state.
  void Seen(const std::string& device);

  // Each gives "" when done, else one word.
  Outcome Start(const std::vector<std::string>& songs, uint64_t ms);
  // One vote for each device: a second one replaces the first, "" takes it back.
  Outcome Choose(uint64_t id, const std::string& song, const std::string& device);
  // One more song, with the vote of the device that proposes it.
  Outcome Propose(uint64_t id, const std::string& song, const std::string& device);
  // Before its time: the votes count, or not.
  Outcome End(uint64_t id, bool count);

  struct View {
    size_t devices = 0;  // there
    // The vote that is on; id 0: none.
    uint64_t id = 0, left = 0;  // ms
    std::vector<std::pair<std::string, int>> songs;  // and their votes, in the order they were proposed
    int voters = 0;
    std::string mine;  // what this device chose
    // The last one, for a while; id 0: none.
    struct Result {
      uint64_t id = 0;
      std::string song;  // "" when nobody voted
      int votes = 0;
      bool drawn = false;  // several had as many votes
      std::string why;     // "" when it is in the queue; "cancelled"; else why it is not
    } result;
  };
  View Read(const std::string& device) const;

 private:
  void Run();
  void Count(std::unique_lock<std::mutex>& lock);
  size_t There(uint64_t now) const;
  bool AllVoted(uint64_t now) const;

  std::function<Outcome(const std::string&)> give_;
  mutable std::mutex mutex_;
  std::condition_variable wake_;
  bool closing_ = false;
  std::map<std::string, uint64_t> seen_;  // each device, and when
  bool open_ = false;
  uint64_t id_ = 0, until_ = 0;
  std::vector<std::string> songs_;
  std::map<std::string, std::string> votes_;  // each device's song
  View::Result result_;
  uint64_t result_at_ = 0;
  std::thread thread_;
};

}  // namespace launcher::web
