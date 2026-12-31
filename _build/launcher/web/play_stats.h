// What each profile played: for each song and each instrument, how many times and how long. No score: where the game
// keeps it is not known.
//
// Counted from what the game says of its song (game_link.h), so only with the web page on, and not online. The time is
// the song's own as it goes on, from one state to the next: a pause, a menu or a loading screen count for nothing.
// A song is played once more with an instrument when its player was there for at least half of it. It is written when
// the song ends, for the profile the player has then, in the game or else in the launcher (people.h); a player with no
// profile is not counted.
//
// A profile's file is beside its playtime, in its own folder (games\<TITLEID>.songs.json), and goes with it:
//   {"version": 1, "songs": {"<short name>": {"title", "artist", "parts": {"guitar": {"count", "ms", "last"}}}}}

#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "game_link.h"
#include "people.h"
#include "song_library.h"

namespace launcher::web {

class PlayStats {
 public:
  explicit PlayStats(std::function<void(const std::string&)> log) : log_(std::move(log)) {}
  // The song being played is written as far as it went. Not while OnState may run.
  ~PlayStats();

  void SetPeople(const People& people);
  // The link's thread, after each new state.
  void OnState(const GameLink::State& state, const Library& songs);

  // The songs of a profile's file, the last played first: [{"name", "title", "artist", "parts"}].
  nlohmann::json SongsOf(const std::filesystem::path& file) const;
  // Changes when a file does.
  uint64_t revision() const { return revision_; }

 private:
  // A player with an instrument, during the song that is on.
  using Part = std::pair<int, std::string>;
  // One line to add to a profile's file.
  struct Line {
    std::filesystem::path file;
    std::string song, title, artist, instrument;
    int64_t ms = 0, last = 0;
    bool played = false;
  };

  void EndRun();  // what was played goes to its profiles; the song may go on
  void Write();

  std::function<void(const std::string&)> log_;

  mutable std::mutex people_mutex_;
  People people_;

  // The song that is on. The link's thread only.
  std::string song_, title_, artist_;
  double length_ = 0, position_ = 0, furthest_ = 0;
  bool over_ = false;
  std::map<Part, double> played_;  // ms
  std::map<int, std::string> homes_;  // the profile each player has in the game (people.h), as last said
  std::vector<Line> waiting_;      // not written yet
  bool failed_ = false;

  mutable std::mutex files_mutex_;
  std::atomic<uint64_t> revision_{0};
};

}  // namespace launcher::web
