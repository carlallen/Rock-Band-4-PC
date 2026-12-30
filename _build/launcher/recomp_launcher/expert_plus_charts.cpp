// The original drum charts of converted Clone Hero songs: see expert_plus_charts.h.

#include "expert_plus_charts.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "clone_hero_library.h"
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
