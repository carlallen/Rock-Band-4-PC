// The web page's queue: the songs after the one being played.
//
// During a quickplay song the queue is the game's own setlist: a change goes to the game at once, and plays when the
// song ends. Without such a song there is no setlist to change: the songs chosen wait here, and go after the next song
// that starts.

#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "game_link.h"

namespace launcher::web {

class SongQueue {
 public:
  static constexpr size_t kMost = 200;

  explicit SongQueue(GameLink& link) : link_(link) {}

  struct View {
    std::vector<std::string> songs;   // short names, the next one first
    std::vector<std::string> coming;  // between two songs: what the game still has to play before those (read only)
    bool live = false;                // the game has them
    std::string revision;             // changes with them
  };
  View Read() const;

  // The whole queue, as changed from the one of `revision`: "changed" when it is no longer that one. Not from the
  // link's thread, nor Add.
  Outcome Replace(const std::vector<std::string>& songs, const std::string& revision);
  // One more: the last, or right after this song.
  Outcome Add(const std::string& song, bool next);

  // The link has a new state (its own thread).
  void OnState();

 private:
  View ReadLocked() const;

  GameLink& link_;
  std::mutex change_;  // one change at a time, until the game has it: two phones at once, and the second is told
  mutable std::mutex mutex_;
  std::vector<std::string> game_, waiting_, coming_;
  bool live_ = false;
  bool giving_ = false;  // a waiting song is on its way to the game
  uint64_t retry_at_ = 0;
};

}  // namespace launcher::web
