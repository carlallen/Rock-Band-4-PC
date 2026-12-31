#include "song_queue.h"

#include <algorithm>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include "posix.h"
#endif

namespace launcher::web {

namespace {

// Screens of the game with no song to come after (theRBMetaState's layouts: the song list, the main menu).
constexpr int kSongSelect = 1, kMainMenu = 4;

bool IsTrue(const nlohmann::json& object, const char* key) {
  const auto it = object.find(key);
  return it != object.end() && it->is_boolean() && it->get<bool>();
}

}  // namespace

SongQueue::View SongQueue::ReadLocked() const {
  View view{live_ ? game_ : std::vector<std::string>(), coming_, live_, {}};
  view.songs.insert(view.songs.end(), waiting_.begin(), waiting_.end());
  uint64_t hash = live_ ? 0xCBF29CE484222325 : 0x84222325CBF29CE4;
  for (const std::string& song : view.songs) {
    for (const unsigned char c : song + "\n") hash = (hash ^ c) * 0x100000001B3;
  }
  view.revision = std::to_string(hash);
  return view;
}

SongQueue::View SongQueue::Read() const {
  std::lock_guard lock(mutex_);
  return ReadLocked();
}

Outcome SongQueue::Replace(const std::vector<std::string>& songs, const std::string& revision) {
  if (songs.size() > kMost) return {"too-many"};
  std::lock_guard one(change_);
  {
    std::lock_guard lock(mutex_);
    if (ReadLocked().revision != revision) return {"changed"};
    if (!live_) {
      waiting_ = songs;
      return {};
    }
  }
  std::string command = "queue set";
  for (const std::string& song : songs) command += " " + song;
  const Outcome outcome = link_.Send(command);
  if (outcome.ok()) {
    std::lock_guard lock(mutex_);
    waiting_.clear();  // those that waited are among them
  }
  return outcome;
}

Outcome SongQueue::Add(const std::string& song, bool next) {
  std::lock_guard one(change_);
  {
    std::lock_guard lock(mutex_);
    if ((live_ ? game_.size() : 0) + waiting_.size() >= kMost) return {"too-many"};
    if (!live_) {
      waiting_.insert(next ? waiting_.begin() : waiting_.end(), song);
      return {};
    }
  }
  return link_.Send((next ? "queue next " : "queue add ") + song);
}

void SongQueue::OnState() {
  const GameLink::State state = link_.Read();
  std::string give;
  {
    std::lock_guard lock(mutex_);
    std::vector<std::string> after;
    bool live = false;
    int screen = kMainMenu;
    if (state.linked) {
      if (const auto it = state.game.find("screen"); it != state.game.end() && it->is_number_integer()) screen = it->get<int>();
      const auto song = state.game.find("song");
      if (song != state.game.end() && song->is_object()) {
        screen = -1;
        const auto setlist = song->find("setlist"), on = song->find("on");
        if (!IsTrue(*song, "over") && setlist != song->end() && setlist->is_array() && on != song->end() && on->is_number_unsigned()) {
          live = true;
          for (size_t i = on->get<size_t>() + 1; i < setlist->size(); ++i) {
            if ((*setlist)[i].is_string()) after.push_back((*setlist)[i].get<std::string>());
          }
        }
      }
    }
    if (live) {
      coming_.clear();
    } else if (live_) {
      coming_ = game_;
    }
    if (screen == kSongSelect || screen == kMainMenu) coming_.clear();
    live_ = live;
    game_ = std::move(after);
    if (live_ && !waiting_.empty() && !giving_ && GetTickCount64() >= retry_at_) {
      giving_ = true;
      give = waiting_.front();
    }
  }
  if (give.empty()) return;
  link_.Post("queue add " + give, [this, give](const Outcome& outcome) {
    std::lock_guard lock(mutex_);
    giving_ = false;
    if (outcome.ok() || outcome.why == "unknown-song") {
      if (!waiting_.empty() && waiting_.front() == give) waiting_.erase(waiting_.begin());
    } else {
      retry_at_ = GetTickCount64() + 2000;
    }
  });
}

}  // namespace launcher::web
