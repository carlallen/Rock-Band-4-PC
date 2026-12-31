// The original drum charts of converted Clone Hero songs: see expert_plus_charts.h.

#include "expert_plus_charts.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "clone_hero_library.h"
#include "convert.h"
#include "dlc.h"
#include "launcher_log.h"

namespace launcher {
namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr uint64_t kMaxChart = 64u << 20;

std::string Utf8(const fs::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}
fs::path PathOfUtf8(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

std::string Lower(std::string text) {
  for (char& c : text) c = char(std::tolower(static_cast<unsigned char>(c)));
  return text;
}

// Reads in order; past the end it gives zeros and `bad` is set.
struct Reader {
  const uint8_t* data;
  size_t size;
  size_t at = 0;
  bool bad = false;

  const uint8_t* Take(uint64_t n) {
    if (bad || n > size - at) {
      bad = true;
      return nullptr;
    }
    const uint8_t* p = data + at;
    at += size_t(n);
    return p;
  }
  uint8_t Byte() {
    const uint8_t* p = Take(1);
    return p ? *p : 0;
  }
  uint32_t Big(int bytes) {
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value = value << 8 | Byte();
    return value;
  }
  uint32_t VarLen() {
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
      const uint8_t b = Byte();
      value = value << 7 | (b & 0x7F);
      if (!(b & 0x80)) break;
    }
    return value;
  }
};

// Calls `note` with the place in the file of each drum note's number, where it starts (its velocity not 0) and ends.
template <class Note>
void EachDrumNote(const Bytes& file, Note&& note_at) {
  Reader r{file.data(), file.size()};
  if (r.Big(4) != 0x4D546864) return;
  r.Take(r.Big(4));
  while (!r.bad && r.size - r.at >= 8) {
    const uint32_t kind = r.Big(4);
    const uint32_t stated = r.Big(4);
    const size_t length = std::min<size_t>(stated, r.size - r.at);
    Reader t{r.Take(length), length};
    if (kind != 0x4D54726B) continue;
    std::string name;
    std::vector<std::pair<size_t, bool>> notes;
    uint8_t running = 0;
    while (!t.bad && t.at < t.size) {
      t.VarLen();
      uint8_t status = t.Byte();
      if (status < 0x80) {
        if (!running) break;
        --t.at;
        status = running;
      }
      if (status == 0xFF) {
        const uint8_t type = t.Byte();
        const uint32_t bytes = t.VarLen();
        const uint8_t* text = t.Take(bytes);
        if (type == 0x03 && name.empty() && text) name.assign(reinterpret_cast<const char*>(text), bytes);
        if (type == 0x2F) break;
      } else if (status == 0xF0 || status == 0xF7) {
        t.Take(t.VarLen());
        running = 0;
      } else {
        running = status;
        const uint8_t* note = t.Take(status >> 4 == 0xC || status >> 4 == 0xD ? 1 : 2);
        if (note && (status >> 4 == 9 || status >> 4 == 8)) {
          notes.emplace_back(size_t(note - file.data()), status >> 4 == 9 && note[1]);
        }
      }
    }
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) name.pop_back();
    if (name != "PART DRUMS" && name != "PART DRUM" && name != "PART DRUMS_2X") continue;
    for (const auto& [at, start] : notes) note_at(at, start);
  }
}

// A note 95 in PART DRUMS.
bool MidiHasSecondKicks(const Bytes& file) {
  bool found = false;
  EachDrumNote(file, [&](size_t at, bool start) { found |= start && file[at] == 95; });
  return found;
}

// Easy to Expert: whether its drums have notes in a fifth lane (after the kick and four).
using Difficulties = std::array<bool, 4>;
Difficulties MidiFifthLane(const Bytes& file) {
  Difficulties has{};
  EachDrumNote(file, [&](size_t at, bool start) {
    const int note = file[at] - 60;
    if (start && note >= 0 && note < 48 && note % 12 == 5) has[size_t(note / 12)] = true;
  });
  return has;
}

// "<tick> = N 32 <length>" in [ExpertDrums].
bool ChartHasSecondKicks(const Bytes& file) {
  const std::string text(file.begin(), file.end());
  const size_t section = text.find("[ExpertDrums]");
  if (section == std::string::npos) return false;
  const size_t end = std::min(text.find('}', section), text.size());
  for (size_t at = section; (at = text.find('=', at)) != std::string::npos && at < end;) {
    ++at;
    while (at < end && (text[at] == ' ' || text[at] == '\t')) ++at;
    if (at >= end || text[at] != 'N') continue;
    ++at;
    while (at < end && (text[at] == ' ' || text[at] == '\t')) ++at;
    if (text.compare(at, 2, "32") == 0 && (at + 2 >= end || !std::isdigit(static_cast<unsigned char>(text[at + 2])))) {
      return true;
    }
  }
  return false;
}

// "<tick> = N 5 <length>" in [EasyDrums] to [ExpertDrums].
Difficulties ChartFifthLane(const Bytes& file) {
  Difficulties has{};
  const std::string text(file.begin(), file.end());
  size_t difficulty = 0;
  for (const char* name : {"[EasyDrums]", "[MediumDrums]", "[HardDrums]", "[ExpertDrums]"}) {
    static const std::regex kNote(R"(=\s*N\s+5\s)");
    const size_t section = text.find(name);
    if (section != std::string::npos) {
      const auto from = text.begin() + ptrdiff_t(section);
      has[difficulty] = std::regex_search(from, std::find(from, text.end(), '}'), kNote);
    }
    ++difficulty;
  }
  return has;
}

using Chart = std::pair<std::string, Bytes>;  // notes.mid or notes.chart

// A .sng file's charts (its sound left unread): after the 26 bytes of its head, 16 of them its mask, its metadata, its
// files' index and their data, each part's length before it.
std::vector<Chart> SngCharts(const fs::path& path, std::string* ini = nullptr) {
  std::vector<Chart> out;
  std::ifstream file(path, std::ios::binary);
  const auto read = [&](uint64_t n) {
    Bytes bytes(n <= kMaxChart ? size_t(n) : 0);
    if (n > kMaxChart || !file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(n))) bytes.clear();
    return bytes;
  };
  const auto number = [](const uint8_t* p) {
    uint64_t value = 0;
    for (int i = 7; p && i >= 0; --i) value = value << 8 | p[i];
    return value;
  };
  const Bytes head = read(26);
  if (head.size() != 26 || std::memcmp(head.data(), "SNGPKG", 6) != 0) return out;
  const Bytes metadata = read(8);
  if (metadata.empty() || number(metadata.data()) > kMaxChart) return out;
  // Its song.ini: how many, then each name and value, each one's length before it.
  if (ini) {
    const Bytes data = read(number(metadata.data()));
    Reader m{data.data(), data.size()};
    const auto text = [&m] {
      uint32_t length = 0;
      for (int i = 0; i < 4; ++i) length |= uint32_t(m.Byte()) << (8 * i);
      const uint8_t* p = m.Take(length);
      return p ? std::string(reinterpret_cast<const char*>(p), length) : std::string();
    };
    for (uint64_t left = number(m.Take(8)); left && !m.bad; --left) {
      const std::string name = text();
      *ini += name + " = " + text() + "\n";
    }
  } else {
    file.seekg(std::streamoff(number(metadata.data())), std::ios::cur);
  }
  const Bytes length = read(8);
  const Bytes index = length.empty() ? Bytes() : read(number(length.data()));
  Reader r{index.data(), index.size()};
  for (uint64_t left = number(r.Take(8)); left && !r.bad; --left) {
    const uint8_t characters = r.Byte();
    const uint8_t* text = r.Take(characters);
    const std::string name = Lower(text ? std::string(reinterpret_cast<const char*>(text), characters) : std::string());
    const uint64_t bytes = number(r.Take(8)), at = number(r.Take(8));
    if (r.bad || (name != "notes.mid" && name != "notes.chart")) continue;
    file.clear();
    file.seekg(std::streamoff(at));
    Bytes data = read(bytes);
    for (size_t i = 0; i < data.size(); ++i) data[i] ^= head[10 + (i & 15)] ^ uint8_t(i);
    out.emplace_back(name, std::move(data));
  }
  return out;
}

std::vector<Chart> ChartsOf(const fs::path& song) {
  std::error_code ec;
  if (!fs::is_directory(song, ec)) return SngCharts(song);
  std::vector<Chart> out;
  for (const char* name : {"notes.mid", "notes.chart"}) {
    const uint64_t size = fs::file_size(song / name, ec);
    if (ec || size > kMaxChart) continue;
    std::ifstream file(song / name, std::ios::binary);
    out.emplace_back(name, Bytes(std::istreambuf_iterator<char>(file), {}));
  }
  return out;
}

// The songs looked at (clone_hero\expert_plus.txt): an add-on folder's name a line.
fs::path DonePath(const fs::path& exe_dir) { return CloneHeroData(exe_dir) / "expert_plus.txt"; }

void KeepAll(const fs::path& exe_dir, const std::atomic<bool>& stop) {
  std::error_code ec;
  std::vector<std::pair<std::string, std::string>> made = CloneHeroMadeSongs(exe_dir);
  std::set<std::string> done;
  {
    std::ifstream in(DonePath(exe_dir), std::ios::binary);
    for (std::string line; std::getline(in, line);) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      done.insert(line);
    }
  }
  std::erase_if(made, [&](const auto& song) { return done.count(song.first) != 0; });
  if (made.empty()) return;
  // Where the add-ons are: in the game's folders, or one folder down (their source's).
  std::map<std::string, fs::path> addons;
  for (const fs::path& top : AddOnFolders(exe_dir)) {
    for (fs::directory_iterator it(top, ec), end; !ec && it != end && !stop; it.increment(ec)) {
      std::error_code inner;
      if (!it->is_directory(inner)) continue;
      if (fs::exists(it->path() / "sce_sys" / "param.sfo", inner)) {
        addons.emplace(Utf8(it->path().filename()), it->path());
        continue;
      }
      for (fs::directory_iterator in(it->path(), inner), last; !inner && in != last; in.increment(inner)) {
        addons.emplace(Utf8(in->path().filename()), in->path());
      }
    }
  }
  int kept = 0, looked = 0;
  std::ofstream out(DonePath(exe_dir), std::ios::binary | std::ios::app);
  for (const auto& [folder, song] : made) {
    if (stop) break;
    const auto addon = addons.find(folder);
    if (addon == addons.end()) continue;
    bool read = true;
    if (!fs::is_directory(addon->second / kExpertPlusFolder, ec)) {
      kept += KeepExpertPlusChart(PathOfUtf8(song), addon->second, &read);
    }
    if (!read) continue;  // its drive may be back at the next start
    ++looked;
    out << folder << '\n';
  }
  Log("expert+: %d converted songs looked at, %d given their original chart%s", looked, kept,
      stop ? " (stopped: the rest at the next start)" : "");
}

}  // namespace

size_t FixFiveLaneDrums(const fs::path& song, const fs::path& project_midi) {
  std::error_code ec;
  std::string ini;
  const bool folder = fs::is_directory(song, ec);
  std::vector<Chart> charts = folder ? ChartsOf(song) : SngCharts(song, &ini);
  if (folder) {
    std::ifstream file(song / "song.ini", std::ios::binary);
    ini.assign(std::istreambuf_iterator<char>(file), {});
  }
  // Onyx reads notes.mid before notes.chart; without a song.ini, only the latter.
  std::sort(charts.begin(), charts.end(), [](const Chart& a, const Chart& b) { return a.first > b.first; });
  if (ini.empty()) std::erase_if(charts, [](const Chart& chart) { return chart.first != "notes.chart"; });
  if (charts.empty()) return 0;
  static const std::regex kTag(R"((^|\n)\s*five_lane_drums\s*=\s*(true|1)\b)", std::regex::icase);
  const bool tag = std::regex_search(ini, kTag);
  const bool midi = charts.front().first == "notes.mid";
  const Difficulties fifth = midi ? MidiFifthLane(charts.front().second) : ChartFifthLane(charts.front().second);
  if (std::none_of(fifth.begin(), fifth.end(), [](bool has) { return has; })) return 0;  // four lanes, or read as they are
  // From a MIDI file Onyx turns every difficulty round for the tag alone. From a .chart it turns those with a fifth lane
  // round by itself, and all of them once more for the tag.
  Difficulties wrong;
  for (size_t i = 0; i < wrong.size(); ++i) wrong[i] = midi ? !tag : tag == fifth[i];
  Bytes data;
  {
    std::ifstream file(project_midi, std::ios::binary);
    data.assign(std::istreambuf_iterator<char>(file), {});
  }
  size_t fixed = 0;
  std::vector<size_t> places;
  EachDrumNote(data, [&](size_t at, bool start) {
    const int note = data[at] - 60;
    if (note < 0 || note >= 48 || note % 12 < 4 || note % 12 > 5 || !wrong[size_t(note / 12)]) return;
    places.push_back(at);
    fixed += start;
  });
  if (!fixed) return 0;
  for (const size_t at : places) data[at] = uint8_t(data[at] % 12 == 4 ? data[at] + 1 : data[at] - 1);
  std::ofstream file(project_midi, std::ios::binary | std::ios::trunc);
  file.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
  return file.flush() ? fixed : 0;
}

namespace {

// The value of a key of a song.ini; nothing where it is not there.
std::optional<std::string> IniValue(const std::string& ini, const std::string& key) {
  for (size_t at = 0; at < ini.size();) {
    const size_t end = std::min(ini.find('\n', at), ini.size());
    const std::string line = ini.substr(at, end - at);
    at = end + 1;
    const size_t equals = line.find('=');
    if (equals == std::string::npos) continue;
    const auto trimmed = [](std::string text) {
      const char* space = " \t\r\"";
      const size_t from = text.find_first_not_of(space);
      return from == std::string::npos ? std::string() : text.substr(from, text.find_last_not_of(space) - from + 1);
    };
    if (Lower(trimmed(line.substr(0, equals))) == key) return Lower(trimmed(line.substr(equals + 1)));
  }
  return std::nullopt;
}

// The notes of all difficulties: in the lanes after the snare, in the fifth alone, and the marks of Rock Band's cymbals
// (a MIDI file's of the toms, a .chart's of the cymbals).
struct LaneCount {
  size_t pads = 0, fifth = 0, marks = 0;
};
LaneCount CountLanes(const Chart& chart) {
  LaneCount count;
  const auto lane = [&count](int n) {
    count.pads += n >= 2 && n <= 5;
    count.fifth += n == 5;
  };
  const Bytes& file = chart.second;
  if (chart.first == "notes.mid") {
    EachDrumNote(file, [&](size_t at, bool start) {
      if (!start) return;
      const int note = file[at];
      if (note >= 60 && note < 108) lane(note % 12);
      count.marks += note >= 110 && note <= 112;
    });
    return count;
  }
  const std::string text(file.begin(), file.end());
  for (const char* name : {"[EasyDrums]", "[MediumDrums]", "[HardDrums]", "[ExpertDrums]"}) {
    const size_t section = text.find(name);
    if (section == std::string::npos) continue;
    const size_t end = std::min(text.find('}', section), text.size());
    for (size_t at = section; (at = text.find('=', at)) != std::string::npos && at < end;) {
      at = text.find_first_not_of(" \t", at + 1);
      if (at == std::string::npos || at >= end) break;
      if (text[at] != 'N') continue;
      const int note = std::atoi(text.c_str() + at + 1);
      lane(note);
      count.marks += note >= 66 && note <= 68;
    }
  }
  return count;
}

// The games with a five-lane kit, by the icon of their songs: Guitar Hero World Tour and those after it.
bool FiveLaneGame(const std::string& icon) {
  static const std::set<std::string> kGames = {"ghwt", "ghwtdlc", "ghm", "ghmdlc", "ghsh", "ghvh", "gh5", "gh5dlc",
                                               "ghwor", "ghwordlc", "bh", "bh2"};
  return kGames.count(icon) != 0;
}

struct Drums {
  DrumLanes lanes = DrumLanes::kNone;
  LaneCount count;
};
Drums DrumsOf(const fs::path& song) {
  Drums drums;
  std::error_code ec;
  std::string ini;
  const bool folder = fs::is_directory(song, ec);
  std::vector<Chart> charts = folder ? ChartsOf(song) : SngCharts(song, &ini);
  if (folder) {
    std::ifstream file(song / "song.ini", std::ios::binary);
    ini.assign(std::istreambuf_iterator<char>(file), {});
  }
  if (charts.empty() || ini.empty()) return drums;
  std::sort(charts.begin(), charts.end(), [](const Chart& a, const Chart& b) { return a.first > b.first; });
  drums.count = CountLanes(charts.front());
  const auto [pads, fifth, marks] = drums.count;
  if (IniValue(ini, "five_lane_drums")) {
    drums.lanes = DrumLanes::kTold;
    return drums;
  }
  if (!pads) return drums;
  const std::string pro = IniValue(ini, "pro_drums").value_or("");
  const bool rock_band = marks || pro == "true" || pro == "1";
  const bool game = FiveLaneGame(IniValue(ini, "icon").value_or(""));
  const bool stray = fifth < 8 || fifth * 200 < pads;
  if (rock_band) {
    drums.lanes = fifth || game ? DrumLanes::kUnsure : DrumLanes::kNone;
  } else if (game || (fifth && !stray)) {
    drums.lanes = DrumLanes::kFive;
  } else if (fifth) {
    drums.lanes = DrumLanes::kUnsure;
  }
  return drums;
}

Bytes ReadAll(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(file), {});
}
// All of it or nothing: written beside it first.
bool WriteAll(const fs::path& path, const Bytes& data) {
  fs::path part = path;
  part += ".part";
  std::error_code ec, ignored;
  {
    std::ofstream file(part, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    if (!file.flush()) ec = std::make_error_code(std::errc::io_error);
  }
  if (!ec) fs::rename(part, path, ec);
  if (ec) fs::remove(part, ignored);
  return !ec;
}

constexpr const char* kFiveLaneTag = "five_lane_drums = True";

// A song.ini with the tag, on a line of its own under its [song]; empty where it has none (or is no plain text).
Bytes WithFiveLaneTag(const Bytes& ini) {
  const std::string text(ini.begin(), ini.end());
  for (size_t at = 0; at < text.size();) {
    const size_t end = text.find('\n', at);
    std::string line = text.substr(at, end == std::string::npos ? end : end - at);
    if (at == 0 && line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
    const bool returns = !line.empty() && line.back() == '\r';
    while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
    while (!line.empty() && std::isspace(static_cast<unsigned char>(line.front()))) line.erase(0, 1);
    if (end == std::string::npos) return {};
    if (Lower(line) == "[song]") {
      const std::string added = std::string(kFiveLaneTag) + (returns ? "\r\n" : "\n");
      Bytes out = ini;
      out.insert(out.begin() + ptrdiff_t(end + 1), added.begin(), added.end());
      return out;
    }
    at = end + 1;
  }
  return {};
}

fs::path FiveLaneFolder(const fs::path& exe_dir) { return CloneHeroData(exe_dir) / "five_lane"; }
fs::path FiveLaneList(const fs::path& exe_dir) { return FiveLaneFolder(exe_dir) / "changed.txt"; }  // a song's folder a line
std::vector<std::string> FiveLaneChanged(const fs::path& exe_dir) {
  std::vector<std::string> songs;
  std::ifstream in(FiveLaneList(exe_dir), std::ios::binary);
  for (std::string line; std::getline(in, line);) {
    if (!line.empty() && std::find(songs.begin(), songs.end(), line) == songs.end()) songs.push_back(line);
  }
  return songs;
}
fs::path FiveLaneKept(const fs::path& exe_dir, const std::string& song) {
  return FiveLaneFolder(exe_dir) / (CloneHeroKey(PathOfUtf8(song)) + ".ini");
}

}  // namespace

DrumLanes DrumLanesOf(const fs::path& song) { return DrumsOf(song).lanes; }

size_t MakeFiveLaneProject(const fs::path& song, const fs::path& project) {
  const Drums drums = DrumsOf(song);
  if (drums.lanes != DrumLanes::kFive || drums.count.fifth) return 0;  // with the fifth lane Onyx sees it by itself
  const Bytes yaml = ReadAll(project / "song.yml");
  std::string text(yaml.begin(), yaml.end());
  static const std::regex kMode(R"((\n[ \t]+mode:[ \t]*)4([ \t]*\r?\n))");
  if (std::distance(std::sregex_iterator(text.begin(), text.end(), kMode), std::sregex_iterator()) != 1) return 0;
  text = std::regex_replace(text, kMode, "$015$2");
  Bytes midi = ReadAll(project / "notes.mid");
  size_t changed = 0;
  std::vector<size_t> places;
  EachDrumNote(midi, [&](size_t at, bool start) {
    if (midi[at] < 60 || midi[at] >= 108 || midi[at] % 12 != 4) return;
    places.push_back(at);
    changed += start;
  });
  for (const size_t at : places) ++midi[at];  // the green lane to the orange
  if (!WriteAll(project / "notes.mid", midi) || !WriteAll(project / "song.yml", Bytes(text.begin(), text.end()))) return 0;
  return std::max<size_t>(changed, 1);
}

bool MakeCrashesGreen(const fs::path& project) {
  const Bytes yaml = ReadAll(project / "song.yml");
  const std::string text(yaml.begin(), yaml.end());
  static const std::regex kFallback(R"((\n[ \t]+fallback:[ \t]*)["']?blue["']?([ \t]*\r?\n))");
  const std::string green = std::regex_replace(text, kFallback, "$01green$2");
  return green != text && WriteAll(project / "song.yml", Bytes(green.begin(), green.end()));
}

namespace {

// A MIDI track's events in their order, each with its own status byte.
struct MidiEvent {
  uint64_t tick;
  Bytes data;
};
struct MidiTrack {
  size_t at = 0, size = 0;  // in the file, its head included
  std::string name;
  std::vector<MidiEvent> events;
  bool whole = false;  // read to its end
};
std::vector<MidiTrack> MidiTracks(const Bytes& file) {
  std::vector<MidiTrack> tracks;
  Reader r{file.data(), file.size()};
  if (r.Big(4) != 0x4D546864) return tracks;
  r.Take(r.Big(4));
  while (!r.bad && r.size - r.at >= 8) {
    MidiTrack track;
    track.at = r.at;
    const uint32_t kind = r.Big(4);
    const uint32_t length = r.Big(4);
    Reader t{r.Take(length), length};
    if (r.bad) break;
    if (kind != 0x4D54726B) continue;
    track.size = r.at - track.at;
    uint8_t running = 0;
    uint64_t tick = 0;
    while (!t.bad && t.at < t.size) {
      tick += t.VarLen();
      uint8_t status = t.Byte();
      if (status < 0x80) {
        if (!running) break;
        --t.at;
        status = running;
      }
      const size_t from = t.at;
      uint8_t type = 0;
      if (status == 0xFF) type = t.Byte();
      if (status == 0xFF || status == 0xF0 || status == 0xF7) {
        const uint32_t bytes = t.VarLen();
        const uint8_t* text = t.Take(bytes);
        if (status == 0xFF && type == 0x03 && track.name.empty() && text) {
          track.name.assign(reinterpret_cast<const char*>(text), bytes);
        }
      } else {
        running = status;
        t.Take(status >> 4 == 0xC || status >> 4 == 0xD ? 1 : 2);
      }
      if (t.bad) break;
      Bytes data{status};
      data.insert(data.end(), t.data + from, t.data + t.at);
      track.events.push_back({tick, std::move(data)});
      if (status == 0xFF && type == 0x2F) {
        track.whole = true;
        break;
      }
    }
    tracks.push_back(std::move(track));
  }
  return tracks;
}

Bytes MidiTrackBytes(const std::vector<MidiEvent>& events) {
  Bytes body;
  uint64_t before = 0;
  for (const MidiEvent& event : events) {
    const uint32_t delta = uint32_t(event.tick - before);
    before = event.tick;
    for (int shift = 21; shift > 0; shift -= 7) {
      if (delta >> shift) body.push_back(uint8_t(0x80 | (delta >> shift & 0x7F)));
    }
    body.push_back(uint8_t(delta & 0x7F));
    body.insert(body.end(), event.data.begin(), event.data.end());
  }
  Bytes out = {'M', 'T', 'r', 'k'};
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back(uint8_t(body.size() >> shift));
  out.insert(out.end(), body.begin(), body.end());
  return out;
}

struct Ticks {
  uint64_t from, to;
};

// Where a track's fills go: each ends on a measure's first beat, where the drums play, a crash there first.
std::vector<Ticks> FillsFor(const MidiTrack& track, const std::vector<MidiEvent>& tempos, const std::vector<MidiEvent>& meters,
                            uint32_t beat) {
  std::map<uint64_t, uint32_t> hits;  // Expert's, a bit a lane
  std::vector<Ticks> overdrive, taken;
  std::map<int, uint64_t> open;
  for (const MidiEvent& event : track.events) {
    const int kind = event.data[0] >> 4;
    if (kind != 8 && kind != 9) continue;
    const int note = event.data[1];
    const bool on = kind == 9 && event.data[2];
    if (note >= 120 && note <= 124) return {};  // it has its own
    if (on && note >= 96 && note <= 101) hits[event.tick] |= 1u << (note - 96);
    if (note != 116 && note != 103 && note != 126 && note != 127) continue;  // Overdrive, a solo, rolls
    if (on) {
      open.emplace(note, event.tick);
    } else if (const auto it = open.find(note); it != open.end()) {
      (note == 116 ? overdrive : taken).push_back({it->second, event.tick});
      open.erase(it);
    }
  }
  if (hits.empty() || overdrive.empty()) return {};
  const uint64_t last = hits.rbegin()->first;
  const uint64_t near = beat / 8;
  const auto lanes_at = [&](uint64_t tick) {
    uint32_t lanes = 0;
    for (auto it = hits.lower_bound(tick - std::min(tick, near)); it != hits.end() && it->first <= tick + near; ++it) lanes |= it->second;
    return lanes;
  };
  const auto seconds = [&](uint64_t from, uint64_t to) {
    double micros = 0, tempo = 500000;
    uint64_t at = from;
    for (const MidiEvent& event : tempos) {
      if (event.tick >= to) break;
      if (event.tick > at) {
        micros += double(event.tick - at) * tempo;
        at = event.tick;
      }
      tempo = double(event.data[3] << 16 | event.data[4] << 8 | event.data[5]);
    }
    return (micros + double(to - at) * tempo) / beat / 1e6;
  };
  // The measures' first beats.
  std::vector<uint64_t> measures;
  uint64_t length = uint64_t(beat) * 4;
  size_t meter = 0;
  for (uint64_t tick = 0; tick <= last; tick += length) {
    for (; meter < meters.size() && meters[meter].tick <= tick; ++meter) {
      const auto& data = meters[meter].data;
      length = std::max<uint64_t>((uint64_t(beat) * 4 * data[3]) >> std::min<int>(data[4], 6), beat);
    }
    measures.push_back(tick);
  }
  std::vector<Ticks> fills;
  const auto fill_to = [&](size_t i, Ticks& fill) {
    fill = {measures[i - 1], measures[i]};
    if (seconds(fill.from, fill.to) > 3.0) fill.from += (fill.to - fill.from) / 2;
    const auto over = [&](const Ticks& part) { return part.from <= fill.to && part.to > fill.from; };
    const auto inside = hits.lower_bound(fill.from);
    return lanes_at(fill.to) && inside != hits.end() && inside->first + near < fill.to && fill.from >= overdrive.front().to &&
           std::none_of(overdrive.begin(), overdrive.end(), over) && std::none_of(taken.begin(), taken.end(), over) &&
           (fills.empty() || seconds(fills.back().to, fill.from) >= 3.0);  // Onyx takes those out that are under 2.5
  };
  constexpr size_t kEvery = 4;
  size_t next = 1;
  while (next + 1 < measures.size()) {
    // The best of the next measures: one with a crash, else the first that can.
    size_t best = 0;
    Ticks chosen{};
    for (size_t i = next; i < std::min(next + kEvery, measures.size() - 1); ++i) {
      Ticks fill;
      if (!fill_to(i, fill)) continue;
      const bool crash = (lanes_at(fill.to) & (1u << 4 | 1u << 5)) != 0;
      if (best && !crash) continue;
      best = i;
      chosen = fill;
      if (crash) break;
    }
    if (best) fills.push_back(chosen);
    next = best ? best + kEvery : next + kEvery;
  }
  return fills;
}

}  // namespace

size_t AddDrumFills(const fs::path& project_midi) {
  const Bytes file = ReadAll(project_midi);
  if (file.size() < 14) return 0;
  const uint32_t beat = uint32_t(file[12]) << 8 | file[13];
  if (!beat || beat & 0x8000) return 0;
  std::vector<MidiTrack> tracks = MidiTracks(file);
  std::vector<MidiEvent> tempos, meters;
  if (tracks.empty()) return 0;
  for (const MidiEvent& event : tracks.front().events) {
    if (event.data[0] != 0xFF) continue;
    if (event.data[1] == 0x51 && event.data.size() == 6) tempos.push_back(event);
    if (event.data[1] == 0x58 && event.data.size() >= 5) meters.push_back(event);
  }
  Bytes out;
  size_t copied = 0, added = 0;
  for (MidiTrack& track : tracks) {
    if (!track.whole || (track.name != "PART DRUMS" && track.name != "PART DRUMS_2X")) continue;
    const std::vector<Ticks> fills = FillsFor(track, tempos, meters, beat);
    if (fills.empty()) continue;
    std::vector<MidiEvent> notes;
    for (const Ticks& fill : fills) {
      for (uint8_t note = 120; note <= 124; ++note) notes.push_back({fill.from, {0x90, note, 100}});
      for (uint8_t note = 120; note <= 124; ++note) notes.push_back({fill.to, {0x80, note, 0}});
    }
    const MidiEvent end = track.events.back();
    track.events.pop_back();
    std::vector<MidiEvent> all;
    std::merge(track.events.begin(), track.events.end(), notes.begin(), notes.end(), std::back_inserter(all),
               [](const MidiEvent& a, const MidiEvent& b) { return a.tick < b.tick; });
    all.push_back(end);
    const Bytes made = MidiTrackBytes(all);
    out.insert(out.end(), file.begin() + ptrdiff_t(copied), file.begin() + ptrdiff_t(track.at));
    out.insert(out.end(), made.begin(), made.end());
    copied = track.at + track.size;
    added = std::max(added, fills.size());
  }
  if (!added) return 0;
  out.insert(out.end(), file.begin() + ptrdiff_t(copied), file.end());
  return WriteAll(project_midi, out) ? added : 0;
}

FiveLaneSearch FindFiveLaneSongs(const fs::path& folder, const std::atomic<bool>& stop) {
  FiveLaneSearch search;
  for (const ConvertSource& source : FindConvertSources(folder)) {
    if (stop) break;
    if (source.con) continue;
    ++search.looked;
    const DrumLanes lanes = DrumLanesOf(source.path);
    search.told += lanes == DrumLanes::kTold;
    if (lanes == DrumLanes::kUnsure) {
      ++search.unsure;
      Log("five lanes: not sure of %s", Utf8(source.path).c_str());
    }
    if (lanes != DrumLanes::kFive) continue;
    if (source.sng) {
      ++search.packed;
    } else {
      search.songs.push_back(source.path);
    }
  }
  Log("five lanes: %s: %d songs, %d need the line, %d have it, not sure of %d, %d in .sng files%s", Utf8(folder).c_str(),
      search.looked, int(search.songs.size()), search.told, search.unsure, search.packed, stop ? " (stopped)" : "");
  return search;
}

FiveLaneResult AddFiveLaneTag(const fs::path& exe_dir, const std::vector<fs::path>& songs, const std::atomic<bool>& stop) {
  FiveLaneResult result;
  std::error_code ec;
  fs::create_directories(FiveLaneFolder(exe_dir), ec);
  std::ofstream list(FiveLaneList(exe_dir), std::ios::binary | std::ios::app);
  for (const fs::path& song : songs) {
    if (stop) break;
    const std::string name = Utf8(song);
    const Bytes ini = ReadAll(song / "song.ini");
    const Bytes tagged = WithFiveLaneTag(ini);
    // The copy and the list first: what is changed can always be undone.
    if (tagged.empty() || !WriteAll(FiveLaneKept(exe_dir, name), ini) || !(list << name << '\n' << std::flush) ||
        !WriteAll(song / "song.ini", tagged)) {
      ++result.failed;
      Log("five lanes: %s could not be changed", Utf8(song / "song.ini").c_str());
      continue;
    }
    ++result.changed;
  }
  Log("five lanes: %d songs changed, %d could not be", result.changed, result.failed);
  return result;
}

int FiveLaneTagsAdded(const fs::path& exe_dir) { return int(FiveLaneChanged(exe_dir).size()); }

FiveLaneResult UndoFiveLaneTags(const fs::path& exe_dir, const std::atomic<bool>& stop) {
  FiveLaneResult result;
  std::vector<std::string> left;
  for (const std::string& song : FiveLaneChanged(exe_dir)) {
    const fs::path path = PathOfUtf8(song) / "song.ini";
    const Bytes kept = ReadAll(FiveLaneKept(exe_dir, song));
    const Bytes now = ReadAll(path);
    if (stop) {
      left.push_back(song);
      continue;
    }
    Bytes before = kept;
    if (now != WithFiveLaneTag(kept)) {  // changed since: only the line goes
      std::string text(now.begin(), now.end());
      const size_t at = text.find(kFiveLaneTag);
      if (at != std::string::npos) text.erase(at, std::min(text.find('\n', at), text.size() - 1) + 1 - at);
      before.assign(text.begin(), text.end());
    }
    if (now.empty() || before.empty() || (before != now && !WriteAll(path, before))) {
      ++result.failed;
      left.push_back(song);
      Log("five lanes: %s could not be put back", Utf8(path).c_str());
      continue;
    }
    std::error_code ec;
    fs::remove(FiveLaneKept(exe_dir, song), ec);
    ++result.changed;
  }
  std::ofstream list(FiveLaneList(exe_dir), std::ios::binary | std::ios::trunc);
  for (const std::string& song : left) list << song << '\n';
  Log("five lanes: %d songs put back, %d could not be", result.changed, result.failed);
  return result;
}

bool KeepExpertPlusChart(const fs::path& song, const fs::path& addon, bool* read) {
  const std::vector<Chart> charts = ChartsOf(song);
  if (read) *read = !charts.empty();
  bool kept = false;
  for (const auto& [name, data] : charts) {
    if (!(name == "notes.mid" ? MidiHasSecondKicks(data) : ChartHasSecondKicks(data))) continue;
    std::error_code ec;
    const fs::path folder = addon / kExpertPlusFolder;
    fs::create_directory(folder, ec);  // not the add-on itself, which may just have been removed
    fs::path part = folder / name;
    part += ".part";
    {
      std::ofstream file(part, std::ios::binary | std::ios::trunc);
      file.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
      if (!file.flush()) ec = std::make_error_code(std::errc::io_error);
    }
    if (!ec) fs::rename(part, folder / name, ec);
    if (ec) {
      Log("expert+: %s could not be written: %s", Utf8(folder / name).c_str(), ec.message().c_str());
      std::error_code ignored;
      fs::remove(part, ignored);
      fs::remove(folder, ignored);  // when empty
      if (read) *read = false;
      continue;
    }
    kept = true;
  }
  return kept;
}

void ExpertPlusCharts::Start(const fs::path& exe_dir) {
  Stop();
  stop_ = false;
  thread_ = std::thread([this, exe_dir] {
    try {
      KeepAll(exe_dir, stop_);
    } catch (const std::exception& e) {
      Log("expert+: the songs' original charts were not looked at: %s", e.what());
    }
  });
}

void ExpertPlusCharts::Stop() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
}

}  // namespace launcher
