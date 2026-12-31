#include "song_library.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>

#include <nlohmann/json.hpp>

namespace launcher::web {

namespace {

namespace fs = std::filesystem;

constexpr size_t kSource = 0x0A, kTitle = 0x24, kArtist = 0x124, kAlbum = 0x224, kYear = 0x32C, kGenre = 0x330;
constexpr size_t kLength = 0x370, kCover = 0x392, kShortName = 0x3B1;
constexpr size_t kRecord = kShortName + 64;
// Each part's number in the record, and its steps (4133ccf0).
constexpr size_t kRank[kPartCount] = {0x374, 0x378, 0x380, 0x37C};
constexpr float kSteps[kPartCount][6] = {{138, 175, 220, 266, 332, 408},
                                         {134, 180, 227, 292, 363, 435},
                                         {123, 150, 177, 241, 344, 447},
                                         {131, 174, 217, 278, 352, 426}};

std::string TextAt(const std::string& record, size_t at, size_t size) {
  if (at + size > record.size()) return {};
  std::string text(record.data() + at, strnlen(record.data() + at, size));
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
  return ValidUtf8(text);
}

template <typename T>
T NumberAt(const std::string& record, size_t at) {
  T value{};
  if (at + sizeof(T) <= record.size()) std::memcpy(&value, record.data() + at, sizeof(T));
  return value;
}

std::string Utf8Of(const fs::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}

std::string ReadStart(const fs::path& file, size_t size) {
  std::string data(size, '\0');
  std::ifstream in(file, std::ios::binary);
  in.read(data.data(), std::streamsize(size));
  data.resize(size_t(std::max<std::streamsize>(in.gcount(), 0)));
  return data;
}

// A param.sfo's TITLE (its key table, entries of 16 bytes after the 20-byte header).
std::string SfoTitle(const fs::path& sfo) {
  const std::string data = ReadStart(sfo, 0x10000);
  const auto u16 = [&](size_t at) { return size_t(NumberAt<uint16_t>(data, at)); };
  const auto u32 = [&](size_t at) { return size_t(NumberAt<uint32_t>(data, at)); };
  if (data.size() < 20 || data.compare(0, 4, std::string("\0PSF", 4)) != 0) return {};
  const size_t keys = u32(8), values = u32(12), count = std::min<size_t>(u32(16), 64);
  for (size_t i = 0; i < count; ++i) {
    const size_t entry = 20 + i * 16, key = keys + u16(entry);
    if (key >= data.size() || std::strcmp(data.c_str() + key, "TITLE") != 0) continue;
    return TextAt(data, values + u32(entry + 12), u32(entry + 4));
  }
  return {};
}

// A folder of songs: a folder for each.
void AddSongs(const fs::path& songs, const std::string& pack,
              const std::function<std::string(const std::string&)>& source_name, const std::atomic<bool>& stop,
              Library& library) {
  std::error_code ec;
  for (fs::directory_iterator dir(songs, ec), end; !ec && dir != end && !stop; dir.increment(ec)) {
    std::error_code inner;
    if (!dir->is_directory(inner)) continue;
    for (fs::directory_iterator file(dir->path(), inner), last; !inner && file != last; file.increment(inner)) {
      if (file->path().extension() != ".songdta_ps4") continue;
      Song song;
      std::string code;
      if (!ParseSong(ReadStart(file->path(), kRecord), Utf8Of(file->path().stem()), &song, &code)) continue;
      // The same song twice: the first one read stays.
      if (!library.by_name.emplace(song.name, library.songs.size()).second) continue;
      song.source = ValidUtf8(source_name(code));
      song.pack = pack;
      library.songs.push_back(std::move(song));
    }
  }
}

size_t CountFolders(const fs::path& folder) {
  size_t count = 0;
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code inner;
    count += it->is_directory(inner) ? 1 : 0;
  }
  return count;
}

std::string Lower(std::string text) {
  for (char& c : text) c = char(std::tolower(static_cast<unsigned char>(c)));
  return text;
}

}  // namespace

std::string ValidUtf8(const std::string& text) {
  const auto* at = reinterpret_cast<const unsigned char*>(text.data());
  const auto* const end = at + text.size();
  bool valid = true;
  while (valid && at < end) {
    const int more = *at < 0x80 ? 0 : (*at & 0xE0) == 0xC0 && *at >= 0xC2 ? 1 : (*at & 0xF0) == 0xE0 ? 2 : (*at & 0xF8) == 0xF0 && *at < 0xF5 ? 3 : -1;
    valid = more >= 0 && end - at > more;
    for (int i = 1; valid && i <= more; ++i) valid = (at[i] & 0xC0) == 0x80;
    if (valid && more == 2) valid = !(at[0] == 0xE0 && at[1] < 0xA0) && !(at[0] == 0xED && at[1] >= 0xA0);
    if (valid && more == 3) valid = !(at[0] == 0xF0 && at[1] < 0x90) && !(at[0] == 0xF4 && at[1] >= 0x90);
    at += more + 1;
  }
  if (valid) return text;
  std::string out;
  for (const unsigned char c : text) {
    if (c < 0x80) {
      out += char(c);
    } else {
      out += char(0xC0 | (c >> 6));
      out += char(0x80 | (c & 0x3F));
    }
  }
  return out;
}

bool ParseSong(const std::string& record, const std::string& file_name, Song* song, std::string* source_code) {
  if (record.size() < kRecord) return false;
  song->title = TextAt(record, kTitle, 256);
  song->artist = TextAt(record, kArtist, 256);
  song->album = TextAt(record, kAlbum, 256);
  song->genre = TextAt(record, kGenre, 64);
  *source_code = TextAt(record, kSource, 18);
  // The name goes on a command's line: a word.
  const auto word = [](const std::string& text) {
    return !text.empty() && text.size() <= 64 &&
           std::all_of(text.begin(), text.end(), [](char c) { return c > ' ' && c < 0x7F; });
  };
  song->name = TextAt(record, kShortName, 64);
  if (!word(song->name)) song->name = file_name;
  if (!word(song->name)) return false;
  if (song->title.empty()) song->title = song->name;
  const int year = NumberAt<int32_t>(record, kYear);
  song->year = year >= 1000 && year <= 9999 ? year : 0;
  // Milliseconds or seconds: no song lasts three seconds, nor an hour.
  const float length = NumberAt<float>(record, kLength);
  song->length_ms = length > 3600.0f && length < 3.6e7f ? double(length) : length > 0.0f && length <= 3600.0f ? length * 1000.0 : 0.0;
  song->cover = record[kCover] != 0;
  for (int part = 0; part < kPartCount; ++part) {
    const float rank = NumberAt<float>(record, kRank[part]);
    if (!(rank > 0.0f)) continue;  // no such part
    song->level[size_t(part)] = int(std::count_if(std::begin(kSteps[part]), std::end(kSteps[part]), [&](float step) { return rank > step; }));
  }
  return true;
}

std::shared_ptr<const Library> ReadLibrary(const fs::path& exe_dir, const std::string& title_id,
                                           const std::function<std::string(const std::string&)>& source_name,
                                           const std::atomic<bool>& stop) {
  auto library = std::make_shared<Library>();
  // The game's own: a songs folder of its files, three folders down at most.
  {
    std::error_code ec;
    for (fs::recursive_directory_iterator it(exe_dir / "assets", fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end && !stop; it.increment(ec)) {
      std::error_code inner;
      if (!it->is_directory(inner)) continue;
      const bool songs = Lower(Utf8Of(it->path().filename())) == "songs";
      if (songs) AddSongs(it->path(), "", source_name, stop, *library);
      if (songs || it.depth() >= 2) it.disable_recursion_pending();
    }
  }
  // The add-ons: a param.sfo each, in the folder or in a source's folder of it; then those of the player's folder.
  std::vector<fs::path> addons;
  {
    std::error_code ec;
    for (fs::directory_iterator it(exe_dir / "addcont" / title_id, ec), end; !ec && it != end; it.increment(ec)) {
      std::error_code inner;
      if (!it->is_directory(inner)) continue;
      if (fs::exists(it->path() / "sce_sys" / "param.sfo", inner)) {
        addons.push_back(it->path());
        continue;
      }
      for (fs::directory_iterator sub(it->path(), inner), last; !inner && sub != last; sub.increment(inner)) {
        std::error_code deeper;
        if (fs::exists(sub->path() / "sce_sys" / "param.sfo", deeper)) addons.push_back(sub->path());
      }
    }
    std::ifstream list(exe_dir / "rb4_addons.txt", std::ios::binary);
    for (std::string line; std::getline(list, line);) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
      if (line.empty() || line[0] == '#') continue;
      addons.push_back(fs::path(std::u8string(line.begin(), line.end())));
    }
  }
  for (const fs::path& addon : addons) {
    if (stop) break;
    const fs::path songs = addon / "songs";
    AddSongs(songs, CountFolders(songs) > 1 ? SfoTitle(addon / "sce_sys" / "param.sfo") : std::string(), source_name,
             stop, *library);
  }

  std::stable_sort(library->songs.begin(), library->songs.end(), [](const Song& a, const Song& b) {
    const std::string x = Lower(a.title), y = Lower(b.title);
    return x != y ? x < y : Lower(a.artist) < Lower(b.artist);
  });
  library->by_name.clear();
  // A song on the page: an array, in this order, for a list of thousands to stay small.
  nlohmann::json list = nlohmann::json::array();
  for (size_t i = 0; i < library->songs.size(); ++i) {
    const Song& s = library->songs[i];
    library->by_name[s.name] = i;
    list.push_back({s.name, s.title, s.artist, s.album, s.year, s.genre, int64_t(s.length_ms), s.level, s.source, s.pack, s.cover ? 1 : 0});
  }
  const std::string body = list.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
  uint64_t hash = 0xCBF29CE484222325;
  for (const unsigned char c : body) hash = (hash ^ c) * 0x100000001B3;
  char revision[24];
  std::snprintf(revision, sizeof(revision), "%016llx", static_cast<unsigned long long>(hash));
  library->revision = revision;
  library->json = "{\"revision\":\"" + library->revision + "\",\"songs\":" + body + "}";
  return library;
}

}  // namespace launcher::web
