// Rock Band 3's keys as a chart of the bass or the guitar: see keys_chart.h.

#include "keys_chart.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

#include "dlc.h"
#include "launcher_log.h"

namespace launcher {
namespace {

namespace fs = std::filesystem;

// Reads in order; past the end it throws, so a damaged file is only left out.
struct Reader {
  const std::string& data;
  size_t at = 0;
  size_t end = data.size();

  std::string_view Take(uint64_t n) {
    if (n > end - at) throw std::runtime_error("the file ends too soon");
    at += size_t(n);
    return std::string_view(data).substr(at - size_t(n), size_t(n));
  }
  uint8_t Byte() { return uint8_t(Take(1)[0]); }
  uint32_t Big32() {
    uint32_t value = 0;
    for (const char c : Take(4)) value = value << 8 | uint8_t(c);
    return value;
  }
  uint32_t Little32() {
    uint32_t value;
    std::memcpy(&value, Take(4).data(), 4);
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

// ---- MIDI ----

struct Event {
  uint32_t tick;
  int order;  // at one tick: names and texts, then ends of notes, then their starts
  std::string bytes;
};
struct Note {
  uint32_t start, end;
  uint8_t key, velocity;
};
struct Track {
  size_t at = 0, end = 0;  // the chunk in the file, its head included
  std::string name;
  std::vector<Event> others;  // everything but notes and the track's end
  std::vector<Note> notes;
};

Track ReadTrack(Reader& r) {
  Track track;
  track.at = r.at;
  const bool is_track = r.Take(4) == "MTrk";
  const uint32_t length = r.Big32();
  if (length > r.end - r.at) throw std::runtime_error("the file ends too soon");
  track.end = r.at + length;
  if (!is_track) {
    r.at = track.end;
    return track;
  }
  Reader t{r.data, r.at, track.end};
  r.at = track.end;
  uint32_t tick = 0;
  uint8_t running = 0;
  std::array<int, 128> open;
  open.fill(-1);
  while (t.at < t.end) {
    tick += t.VarLen();
    uint8_t status = t.Byte();
    if (status < 0x80) {
      if (!running) throw std::runtime_error("a MIDI event without its kind");
      --t.at;
      status = running;
    }
    if (status == 0xFF || status == 0xF0 || status == 0xF7) {
      const size_t from = t.at;
      const uint8_t type = status == 0xFF ? t.Byte() : 0;
      const std::string_view text = t.Take(t.VarLen());
      if (status == 0xFF && type == 0x2F) break;
      if (status == 0xFF && type == 0x03 && track.name.empty()) {
        track.name = text;
        while (!track.name.empty() && std::isspace(uint8_t(track.name.back()))) track.name.pop_back();
      }
      track.others.push_back({tick, 0, std::string(1, char(status)) + r.data.substr(from, t.at - from)});
      if (status != 0xFF) running = 0;
      continue;
    }
    running = status;
    const int kind = status >> 4;
    const std::string_view data = t.Take(kind == 0xC || kind == 0xD ? 1 : 2);
    if (kind != 8 && kind != 9) {
      track.others.push_back({tick, 0, std::string(1, char(status)) + std::string(data)});
      continue;
    }
    const uint8_t key = uint8_t(data[0]) & 0x7F, velocity = uint8_t(data[1]);
    if (open[key] >= 0) track.notes[size_t(open[key])].end = tick;
    open[key] = -1;
    if (kind == 9 && velocity) {
      open[key] = int(track.notes.size());
      track.notes.push_back({tick, tick, key, velocity});
    }
  }
  return track;
}

void PutVarLen(std::string& out, uint32_t value) {
  char bytes[5];
  int n = 0;
  do bytes[n++] = char(value & 0x7F);
  while (value >>= 7);
  while (n--) out += char(bytes[n] | (n ? 0x80 : 0));
}

std::string WriteTrack(const Track& track) {
  std::vector<Event> events = track.others;
  for (const Note& note : track.notes) {
    if (note.end <= note.start) continue;
    events.push_back({note.start, 2, {char(0x90), char(note.key), char(note.velocity)}});
    events.push_back({note.end, 1, {char(0x80), char(note.key), 0}});
  }
  std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
    return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
  });
  std::string body;
  uint32_t tick = 0;
  for (const Event& event : events) {
    PutVarLen(body, event.tick - tick);
    body += event.bytes;
    tick = event.tick;
  }
  body.append("\0\xFF\x2F\0", 4);
  std::string out = "MTrk";
  for (int shift = 24; shift >= 0; shift -= 8) out += char(body.size() >> shift);
  return out + body;
}

// The five keys of a difficulty: 60 to 64 Easy's, an octave up each of the others.
bool IsGem(uint8_t key) { return key >= 60 && key < 108 && key % 12 < 5; }

// Keys can hold a note while others are hit, and the notes of a chord for different times: a guitar cannot. A held note
// ends before the next one, and a chord's all with its shortest.
void MakeStrummable(std::vector<Note>& notes) {
  constexpr uint32_t kTogether = 5;  // ForgeTool's: closer than this is a chord
  constexpr uint32_t kGap = 60;      // a 32nd: 480 to a beat
  for (int octave = 5; octave < 9; ++octave) {
    std::vector<Note*> gems;
    for (Note& note : notes) {
      if (note.key / 12 == octave) gems.push_back(&note);
    }
    std::stable_sort(gems.begin(), gems.end(), [](const Note* a, const Note* b) { return a->start < b->start; });
    for (size_t i = 0; i < gems.size();) {
      size_t next = i;
      uint32_t end = gems[i]->end;
      while (next < gems.size() && gems[next]->start - gems[i]->start < kTogether) end = std::min(end, gems[next++]->end);
      if (next < gems.size() && end > gems[next]->start) {
        const uint32_t start = gems[i]->start, after = gems[next]->start;
        end = after - start > 2 * kGap ? after - kGap : start + (after - start) / 2;
      }
      for (; i < next; ++i) gems[i]->end = std::max(end, gems[i]->start + 1);
    }
  }
}

// ---- Charts (.rbmid_ps4) ----

struct Chart {
  std::vector<std::string> tracks;
  std::vector<std::pair<size_t, size_t>> gems;  // each track's gems, from its first byte to past its last
};

// The layout is LibForge's (RBMidReader.cs), as RB4.exe's expert_plus.cpp reads it.
Chart ReadChart(const std::string& data) {
  Reader r{data};
  Chart chart;
  const auto each = [&](auto&& item) {
    for (uint32_t n = r.Little32(); n; --n) item();
  };
  const auto text = [&] { return std::string(r.Take(r.Little32())); };
  // Items of one size, passed over in one step: clang makes a loop of them a 128-bit division, which Windows' libraries
  // have no function for.
  const auto skip = [&](size_t size) { r.Take(uint64_t(r.Little32()) * size); };
  if (r.Little32() != 0x10) throw std::runtime_error("not a Rock Band 4 chart");
  each([&] {  // lyrics
    chart.tracks.push_back(text());
    each([&] { r.Take(4), text(); });
    r.Take(9);
  });
  each([&] { skip(8), skip(9); });                               // drum fills
  each([&] { text(), r.Take(8), skip(22), r.Take(4); });          // animations
  each([&] { skip(8), r.Take(8); });                              // tom markers
  each([&] { each([&] { skip(12); }); });                         // lanes
  each([&] { each([&] { skip(16); }); });                         // trills
  each([&] { each([&] { each([&] { r.Take(4), text(); }); }); });  // drum mixes
  each([&] {
    const size_t from = r.at;
    each([&] { r.Take(4), skip(22); });
    r.Take(4);
    chart.gems.emplace_back(from, r.at);
  });
  if (chart.gems.size() != chart.tracks.size()) throw std::runtime_error("a chart of another layout");
  return chart;
}

std::string ReadWhole(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}

bool WriteWhole(const fs::path& path, const std::string& data) {
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  return bool(file.write(data.data(), std::streamsize(data.size())).flush());
}

std::string LowerName(const fs::path& path) {
  const std::u8string text = path.filename().u8string();
  std::string name(text.begin(), text.end());
  for (char& c : name) c = char(std::tolower(uint8_t(c)));
  return name;
}

}  // namespace

std::string KeysAs(const std::string& midi, const std::string& part) {
  Reader r{midi};
  if (r.Take(4) != "MThd") throw std::runtime_error("not a MIDI file");
  r.Take(r.Big32());
  Track keys, target;
  while (r.end - r.at >= 8) {
    Track track = ReadTrack(r);
    if (track.name == "PART KEYS") keys = std::move(track);
    else if (track.name == part) target = std::move(track);
  }
  if (!target.end || std::none_of(keys.notes.begin(), keys.notes.end(), [](const Note& n) { return n.key >= 96 && n.key <= 100; })) {
    return {};
  }
  // Below 60 are the player's hands; from there on the notes, solos (103), overdrive (116), endings (120) and rolls.
  std::erase_if(target.notes, [](const Note& note) { return note.key >= 60; });
  std::vector<Note> notes;
  for (const Note& note : keys.notes) {
    if (IsGem(note.key) || note.key == 103 || note.key == 116 || (note.key >= 120 && note.key <= 124)) notes.push_back(note);
  }
  MakeStrummable(notes);
  target.notes.insert(target.notes.end(), notes.begin(), notes.end());
  return midi.substr(0, target.at) + WriteTrack(target) + midi.substr(target.end);
}

std::string WithOwnParts(const std::string& own, const std::string& made, const std::string& part) {
  const Chart from = ReadChart(own), to = ReadChart(made);
  if (from.tracks != to.tracks) return {};
  std::string out = made.substr(0, to.gems.empty() ? made.size() : to.gems.front().first);
  for (size_t i = 0; i < to.gems.size(); ++i) {
    const bool keys = to.tracks[i] == part;
    const auto [begin, end] = keys ? to.gems[i] : from.gems[i];
    out += (keys ? made : own).substr(begin, end - begin);
  }
  if (!to.gems.empty()) out += made.substr(to.gems.back().second);
  return out;
}

int AddKeysCharts(const fs::path& con, const fs::path& addon, const fs::path& work,
                  const std::function<bool(const fs::path&, const fs::path&)>& convert) {
  std::error_code ec;
  std::vector<fs::path> songs;
  for (const auto& entry : fs::directory_iterator(addon / "songs", ec)) {
    if (entry.is_directory(ec)) songs.push_back(entry.path());
  }
  const std::vector<PackageFile> midis = ReadPackageFiles(con, ".mid");
  int with_keys = 0;
  for (const fs::path& song : songs) {
    const std::string name = LowerName(song);
    auto midi = std::find_if(midis.begin(), midis.end(), [&](const PackageFile& file) { return file.name == name + ".mid"; });
    if (midi == midis.end() && songs.size() == 1 && midis.size() == 1) midi = midis.begin();
    if (midi == midis.end()) continue;
    bool made_one = false;
    for (const auto& [folder, part] : {std::pair("bass", "PART BASS"), std::pair("guitar", "PART GUITAR")}) {
      try {
        const std::string as = KeysAs(midi->data, part);
        if (as.empty()) continue;
        const fs::path in = work / "keys.mid", out = work / "keys.rbmid";
        fs::remove(out, ec);
        if (!WriteWhole(in, as) || !convert(in, out)) throw std::runtime_error("ForgeTool made no chart of it");
        const fs::path file = song.filename().concat(".rbmid_ps4");
        const std::string chart = WithOwnParts(ReadWhole(song / file), ReadWhole(out), part);
        if (chart.empty()) throw std::runtime_error("its chart has other parts");
        fs::create_directories(addon / kKeysFolder / folder, ec);
        if (!WriteWhole(addon / kKeysFolder / folder / file, chart)) throw std::runtime_error("it could not be written");
        made_one = true;
      } catch (const std::exception& e) {
        // The song is there without them.
        Log("keys: %s, in the %s's place: %s", name.c_str(), folder, e.what());
      }
    }
    with_keys += made_one;
  }
  return with_keys;
}

}  // namespace launcher
