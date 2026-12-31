#include "play_stats.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iterator>
#include <set>

namespace launcher::web {

namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr int kVersion = 1;
constexpr double kLongestStep = 10'000;  // ms: more between two states is a jump, not time played
constexpr double kStart = 5'000;         // back before this from kLongestStep further: the song starts again
constexpr size_t kMostWaiting = 1000;

double Number(const json& object, const char* key) {
  if (!object.is_object()) return 0.0;
  const auto it = object.find(key);
  return it != object.end() && it->is_number() ? it->get<double>() : 0.0;
}

bool IsTrue(const json& object, const char* key) {
  if (!object.is_object()) return false;
  const auto it = object.find(key);
  return it != object.end() && it->is_boolean() && it->get<bool>();
}

std::string Text(const json& object, const char* key) {
  if (!object.is_object()) return {};
  const auto it = object.find(key);
  return it != object.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// An object of an object, made when it is not there.
json& Object(json& object, const std::string& key) {
  json& value = object[key];
  if (!value.is_object()) value = json::object();
  return value;
}

enum class Found { kNothing, kSongs, kDamaged, kNotRead };

Found Read(const fs::path& file, json* out) {
  std::error_code ec;
  if (!fs::exists(file, ec)) return ec ? Found::kNotRead : Found::kNothing;
  std::ifstream in(file, std::ios::binary);
  if (!in) return Found::kNotRead;
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (in.bad()) return Found::kNotRead;
  json read = json::parse(text, nullptr, false);
  if (!read.is_object()) return Found::kDamaged;
  if (Number(read, "version") > kVersion) return Found::kNotRead;  // a newer launcher's: left as it is
  if (!read.contains("songs") || !read["songs"].is_object()) return Found::kDamaged;
  *out = std::move(read);
  return Found::kSongs;
}

}  // namespace

PlayStats::~PlayStats() {
  EndRun();
  Write();
}

void PlayStats::SetPeople(const People& people) {
  std::lock_guard lock(people_mutex_);
  people_ = people;
}

void PlayStats::OnState(const GameLink::State& state, const Library& songs) {
  // Silent for a moment: the song may still be on. Closed: it is not.
  if (state.running && !state.linked) return;
  json song, places;
  if (state.linked && state.game.is_object()) {
    song = state.game.value("song", json());
    places = state.game.value("places", json());
  }
  const std::string name = Text(song, "name");
  if (name.empty()) {
    EndRun();
    song_.clear();
    Write();
    return;
  }
  const double position = std::max(Number(song, "position"), 0.0), progress = Number(song, "progress");
  const bool over = IsTrue(song, "over");
  if (name != song_ || (over_ && !over) || (position < kStart && furthest_ > position + kLongestStep)) {
    EndRun();
    song_ = name;
    const Song* const known = songs.Find(name);
    title_ = known ? known->title : name;
    artist_ = known ? known->artist : std::string();
    length_ = known ? double(known->length_ms) : 0.0;
    position_ = furthest_ = position;
    over_ = over;
  }
  // The game's own idea of the length, when it has gone far enough to tell.
  if (progress > 0.02 && position > 0.0) length_ = position / progress;
  const double step = position - position_;
  position_ = position;
  furthest_ = std::max(furthest_, position);
  if (!over_ && step > 0.0 && step <= kLongestStep && places.is_array()) {
    homes_.clear();
    for (const json& place : places) {
      const int player = int(Number(place, "player"));
      if (IsTrue(place, "playing")) homes_[player] = Text(place, "home");
      const std::string instrument = Text(place, "instrument");
      if (player < 1 || player > 4 || !IsTrue(place, "playing") || !IsTrue(place, "track")) continue;
      if (instrument.empty() || instrument == "unknown") continue;
      played_[{player, instrument}] += step;
    }
  }
  if (over && !over_) EndRun();  // the results are shown: no need to wait for the menus
  over_ = over;
  Write();
}

void PlayStats::EndRun() {
  if (played_.empty()) return;
  std::lock_guard lock(people_mutex_);
  std::vector<std::string> homes;
  for (const auto& [player, home] : homes_) homes.push_back(home);
  for (const auto& [part, ms] : played_) {
    const Profile* const profile = people_.Find(people_.Who(part.first, homes_[part.first], homes).profile);
    if (!profile || profile->stats.empty() || waiting_.size() >= kMostWaiting) continue;
    waiting_.push_back({profile->stats, song_, title_, artist_, part.second, std::llround(ms), int64_t(std::time(nullptr)),
                        length_ > 0.0 && ms * 2 >= length_});
  }
  played_.clear();
}

void PlayStats::Write() {
  if (waiting_.empty()) return;
  std::set<fs::path> files;
  for (const Line& line : waiting_) files.insert(line.file);
  std::vector<Line> left;
  for (const fs::path& file : files) {
    std::lock_guard lock(files_mutex_);
    std::error_code ec;
    if (!fs::is_directory(file.parent_path().parent_path(), ec)) continue;  // the profile was deleted
    json all;
    const Found found = Read(file, &all);
    bool done = found != Found::kNotRead;
    if (found == Found::kDamaged) {
      fs::path aside = file;
      aside += L".damaged-" + std::to_wstring(std::time(nullptr));
      fs::rename(file, aside, ec);
      done = !ec;
      if (done) log_("a profile's songs could not be read: the file was set aside, beside the new one");
    }
    if (done) {
      if (found != Found::kSongs) all = {{"version", kVersion}, {"songs", json::object()}};
      for (const Line& line : waiting_) {
        if (line.file != file) continue;
        json& song = Object(all["songs"], line.song);
        song["title"] = line.title;
        song["artist"] = line.artist;
        json& part = Object(Object(song, "parts"), line.instrument);
        part["count"] = int64_t(Number(part, "count")) + (line.played ? 1 : 0);
        part["ms"] = int64_t(Number(part, "ms")) + line.ms;
        part["last"] = line.last;
      }
      fs::create_directory(file.parent_path(), ec);
      done = WriteWhole(file, all.dump(1, ' ', false, json::error_handler_t::replace) + "\n");
    }
    if (done) {
      ++revision_;
      continue;
    }
    if (!failed_) log_("a profile's songs could not be written; it is tried again");
    failed_ = true;
    std::copy_if(waiting_.begin(), waiting_.end(), std::back_inserter(left), [&](const Line& line) { return line.file == file; });
  }
  if (left.empty()) failed_ = false;
  waiting_ = std::move(left);
}

json PlayStats::SongsOf(const fs::path& file) const {
  json all;
  {
    std::lock_guard lock(files_mutex_);
    if (Read(file, &all) != Found::kSongs) return json::array();
  }
  std::vector<std::pair<double, json>> songs;
  for (const auto& [name, song] : all["songs"].items()) {
    const json parts = song.is_object() ? song.value("parts", json()) : json();
    if (!parts.is_object()) continue;
    json own = json::object();
    double last = 0;
    for (const auto& [instrument, part] : parts.items()) {
      last = std::max(last, Number(part, "last"));
      own[instrument] = {{"count", int64_t(Number(part, "count"))}, {"ms", int64_t(Number(part, "ms"))}};
    }
    const std::string title = Text(song, "title");
    json one = {{"name", name}, {"title", title.empty() ? name : title}, {"artist", Text(song, "artist")}};
    one["parts"] = std::move(own);
    songs.push_back({last, std::move(one)});
  }
  std::stable_sort(songs.begin(), songs.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  json out = json::array();
  for (auto& [last, song] : songs) out.push_back(std::move(song));
  return out;
}

}  // namespace launcher::web
