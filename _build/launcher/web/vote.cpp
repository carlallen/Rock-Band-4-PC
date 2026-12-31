#include "vote.h"

#include <algorithm>
#include <chrono>
#include <random>
#include <set>
#include <utility>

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

constexpr size_t kMostDevices = 200;  // remembered

}  // namespace

// The first number is not 1: a page left open while the launcher was closed knows a new vote from an old one.
Vote::Vote(std::function<Outcome(const std::string&)> give) : give_(std::move(give)), id_(GetTickCount64()) {
  thread_ = std::thread([this] { Run(); });
}

Vote::~Vote() {
  {
    std::lock_guard lock(mutex_);
    closing_ = true;
  }
  wake_.notify_all();
  thread_.join();
}

size_t Vote::There(uint64_t now) const {
  return size_t(std::count_if(seen_.begin(), seen_.end(), [&](const auto& each) { return now - each.second <= kThere; }));
}

bool Vote::AllVoted(uint64_t now) const {
  return There(now) >= 2 && std::all_of(seen_.begin(), seen_.end(), [&](const auto& each) {
           return now - each.second > kThere || votes_.contains(each.first);
         });
}

void Vote::Seen(const std::string& device) {
  const uint64_t now = GetTickCount64();
  std::lock_guard lock(mutex_);
  if (!seen_.contains(device) && seen_.size() >= kMostDevices) {
    std::erase_if(seen_, [&](const auto& each) { return now - each.second > kThere; });
    if (seen_.size() >= kMostDevices) return;
  }
  seen_[device] = now;
}

Outcome Vote::Start(const std::vector<std::string>& songs, uint64_t ms) {
  const uint64_t now = GetTickCount64();
  if (songs.size() > kMost) return {"vote-full"};
  if (std::set<std::string>(songs.begin(), songs.end()).size() != songs.size() || songs.size() < kFewest) return {"too-few"};
  {
    std::lock_guard lock(mutex_);
    if (open_) return {"vote-open"};
    if (There(now) < 2) return {"alone"};
    open_ = true;
    ++id_;
    until_ = now + ms;
    songs_ = songs;
    votes_.clear();
  }
  wake_.notify_all();
  return {};
}

Outcome Vote::Choose(uint64_t id, const std::string& song, const std::string& device) {
  std::lock_guard lock(mutex_);
  if (!open_ || id != id_) return {"vote-over"};
  if (song.empty()) {
    votes_.erase(device);
    return {};
  }
  if (std::find(songs_.begin(), songs_.end(), song) == songs_.end()) return {"unknown-song"};
  votes_[device] = song;
  return {};
}

Outcome Vote::Propose(uint64_t id, const std::string& song, const std::string& device) {
  std::lock_guard lock(mutex_);
  if (!open_ || id != id_) return {"vote-over"};
  if (std::find(songs_.begin(), songs_.end(), song) == songs_.end()) {
    if (songs_.size() >= kMost) return {"vote-full"};
    songs_.push_back(song);
  }
  votes_[device] = song;
  return {};
}

Outcome Vote::End(uint64_t id, bool count) {
  {
    std::lock_guard lock(mutex_);
    if (!open_ || id != id_) return {"vote-over"};
    if (count) {
      until_ = GetTickCount64();
    } else {
      open_ = false;
      result_ = {id_, "", 0, false, "cancelled"};
      result_at_ = GetTickCount64();
    }
  }
  wake_.notify_all();
  return {};
}

Vote::View Vote::Read(const std::string& device) const {
  const uint64_t now = GetTickCount64();
  std::lock_guard lock(mutex_);
  View view;
  view.devices = There(now);
  if (open_) {
    view.id = id_;
    view.left = until_ > now ? until_ - now : 0;
    for (const std::string& song : songs_) {
      view.songs.emplace_back(song, int(std::count_if(votes_.begin(), votes_.end(), [&](const auto& each) { return each.second == song; })));
    }
    view.voters = int(votes_.size());
    if (const auto mine = votes_.find(device); mine != votes_.end()) view.mine = mine->second;
  }
  if (result_.id && now - result_at_ <= kTold) view.result = result_;
  return view;
}

// The song with the most votes; one of them by chance when several have as many.
void Vote::Count(std::unique_lock<std::mutex>& lock) {
  std::map<std::string, int> count;
  int most = 0;
  for (const auto& [device, song] : votes_) most = std::max(most, ++count[song]);
  std::vector<std::string> first;
  for (const std::string& song : songs_) {
    if (most && count[song] == most) first.push_back(song);
  }
  View::Result result{id_, "", most, first.size() > 1, ""};
  if (!first.empty()) {
    std::random_device random;
    result.song = first[std::uniform_int_distribution<size_t>(0, first.size() - 1)(random)];
  }
  open_ = false;
  if (!result.song.empty()) {
    lock.unlock();  // the game may take seconds to answer
    result.why = give_(result.song).why;
    lock.lock();
  }
  result_ = std::move(result);
  result_at_ = GetTickCount64();
}

void Vote::Run() {
  std::unique_lock lock(mutex_);
  while (!closing_) {
    if (!open_) {
      wake_.wait(lock, [this] { return closing_ || open_; });
      continue;
    }
    const uint64_t now = GetTickCount64();
    if (now >= until_) {
      Count(lock);
      continue;
    }
    if (AllVoted(now)) until_ = std::min(until_, now + kLast);
    wake_.wait_for(lock, std::chrono::milliseconds(std::min<uint64_t>(until_ - now, 250)));
  }
}

}  // namespace launcher::web
